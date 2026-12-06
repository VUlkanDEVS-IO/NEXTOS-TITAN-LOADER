#define _GNU_SOURCE
#define _FILE_OFFSET_BITS 64
#include "titan_native_loader.h"
#include <elf.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#ifndef MAP_ANONYMOUS
#define MAP_ANONYMOUS MAP_ANON
#endif
static const char *const k_titan_modules[3] = {
    "libfmod.so", "libg.so", "liboffline.so"
};
/* so_util maps each PT_LOAD at base + p_vaddr and sizes through the final
 * non-executable segment. Calculate that span from the actual ELF. */
static int titan_elf32_mapping_size(const char *path, size_t *out_size) {
    FILE *fp = NULL;
    Elf32_Ehdr eh;
    Elf32_Phdr *ph = NULL;
    long file_size;
    uint64_t max_end = 0;
    int load_count = 0, text_seen = 0, data_seen = 0, result = -1;
    if (!path || !out_size) return -1;
    fp = fopen(path, "rb");
    if (!fp) return -2;
    if (fseek(fp, 0, SEEK_END) != 0 || (file_size = ftell(fp)) < 0 ||
        fseek(fp, 0, SEEK_SET) != 0) goto done;
    if ((size_t)file_size < sizeof(eh) || fread(&eh, sizeof(eh), 1, fp) != 1)
        goto done;
    if (memcmp(eh.e_ident, ELFMAG, SELFMAG) != 0 ||
        eh.e_ident[EI_CLASS] != ELFCLASS32 ||
        eh.e_ident[EI_DATA] != ELFDATA2LSB || eh.e_machine != EM_ARM ||
        eh.e_phentsize != sizeof(Elf32_Phdr) || eh.e_phnum == 0) goto done;
    if ((uint64_t)eh.e_phoff + (uint64_t)eh.e_phnum * sizeof(Elf32_Phdr) >
        (uint64_t)file_size) goto done;
    ph = (Elf32_Phdr *)calloc(eh.e_phnum, sizeof(*ph));
    if (!ph) goto done;
    if (fseek(fp, (long)eh.e_phoff, SEEK_SET) != 0 ||
        fread(ph, sizeof(*ph), eh.e_phnum, fp) != eh.e_phnum) goto done;
    for (unsigned i = 0; i < eh.e_phnum; ++i) {
        uint64_t end, align, memsz;
        if (ph[i].p_type != PT_LOAD) continue;
        load_count++;
        if (ph[i].p_flags & PF_X) text_seen = 1; else data_seen = 1;
        align = ph[i].p_align;
        if (align < 1) align = 1;
        if ((align & (align - 1)) != 0) goto done;
        memsz = ((uint64_t)ph[i].p_memsz + align - 1) & ~(align - 1);
        end = (uint64_t)ph[i].p_vaddr + memsz;
        if (end > max_end) max_end = end;
    }
    /* Matches this so_util's two-segment text/data assumptions. */
    if (load_count < 2 || !text_seen || !data_seen || max_end == 0 ||
        max_end > SIZE_MAX - 4095) goto done;
    max_end = (max_end + 4095) & ~(uint64_t)4095;
    *out_size = (size_t)max_end;
    result = 0;
done:
    free(ph);
    fclose(fp);
    return result;
}
static int append_module_symbols(TitanNativeLoader *loader) {
    int count = 0;
    DynLibFunction *snapshot = so_snapshot_symbols(&count);
    if (!snapshot || count <= 0) { free(snapshot); return 0; }
    if ((size_t)loader->symbol_count + (size_t)count >
        (size_t)INT32_MAX / sizeof(DynLibFunction)) {
        free(snapshot); return -1;
    }
    DynLibFunction *grown = (DynLibFunction *)realloc(loader->symbols,
        sizeof(DynLibFunction) * (size_t)(loader->symbol_count + count));
    if (!grown) { free(snapshot); return -1; }
    loader->symbols = grown;
    memcpy(loader->symbols + loader->symbol_count, snapshot,
           sizeof(DynLibFunction) * (size_t)count);
    loader->symbol_count += count;
    free(snapshot);
    return count;
}
static int load_one(TitanNativeLoader *loader, const char *directory,
                    const char *soname, int run_constructors) {
    char path[1024];
    size_t map_size = 0;
    void *mapping;
    TitanNativeModule *module;
    int written;
    if (loader->module_count >= TITAN_NATIVE_MAX_MODULES) return -1;
    written = snprintf(path, sizeof(path), "%s/%s", directory, soname);
    if (written < 0 || (size_t)written >= sizeof(path)) return -1;
    if (titan_elf32_mapping_size(path, &map_size) != 0) {
        fprintf(stderr, "[TitanLoader] invalid/unsupported ELF: %s\n", path);
        return -1;
    }
    mapping = mmap(NULL, map_size, PROT_READ | PROT_WRITE | PROT_EXEC,
                   MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (mapping == MAP_FAILED) {
        fprintf(stderr, "[TitanLoader] mmap %s (%zu): %s\n",
                soname, map_size, strerror(errno));
        return -1;
    }
    fprintf(stderr, "[TitanLoader] loading %s (%zu-byte image span)\n",
            soname, map_size);
    if (so_load(path, mapping, map_size) < 0) {
        fprintf(stderr, "[TitanLoader] so_load failed: %s\n", soname);
        munmap(mapping, map_size);
        return -1;
    }
    if (so_relocate() < 0) {
        fprintf(stderr, "[TitanLoader] relocation failed: %s\n", soname);
        so_free_temp(); munmap(mapping, map_size); return -1;
    }
    if (so_resolve(loader->symbols, loader->symbol_count, 0) < 0) {
        fprintf(stderr, "[TitanLoader] resolver failed: %s\n", soname);
        so_free_temp(); munmap(mapping, map_size); return -1;
    }
    int missing = so_unresolved_import_count();
    if (missing != 0) {
        fprintf(stderr, "[TitanLoader] %s has %d unresolved imports; stopping before constructors\n", soname, missing);
        so_free_temp(); munmap(mapping, map_size); return -1;
    }
    so_finalize();
    so_flush_caches();
    if (run_constructors) so_execute_init_array();
    if (append_module_symbols(loader) < 0) {
        fprintf(stderr, "[TitanLoader] export snapshot failed: %s\n", soname);
        so_free_temp(); munmap(mapping, map_size); return -1;
    }
    so_free_temp();
    module = &loader->modules[loader->module_count];
    module->soname = strdup(soname);
    if (!module->soname) {
        munmap(mapping, map_size);
        return -1;
    }
    loader->module_count++;
    module->mapping = mapping;
    module->mapping_size = map_size;
    module->loaded = 1;
    module->constructors_ran = !!run_constructors;
    fprintf(stderr, "[TitanLoader] ready: %s (%d symbols available)\n",
            soname, loader->symbol_count);
    return 0;
}
static int titan_native_loader_init_names(TitanNativeLoader *loader,
                                         DynLibFunction *base_symbols,
                                         size_t base_symbol_count,
                                         const char *native_lib_dir,
                                         const char *const *names,
                                         size_t name_count,
                                         int run_elf_constructors) {
    if (!loader || !base_symbols || base_symbol_count == 0 ||
        !native_lib_dir || !native_lib_dir[0] || !names || name_count == 0 ||
        name_count > TITAN_NATIVE_MAX_MODULES || base_symbol_count > INT32_MAX)
        return -1;
    memset(loader, 0, sizeof(*loader));
    loader->symbols = (DynLibFunction *)malloc(
        sizeof(DynLibFunction) * base_symbol_count);
    if (!loader->symbols) return -1;
    memcpy(loader->symbols, base_symbols,
           sizeof(DynLibFunction) * base_symbol_count);
    loader->symbol_count = (int)base_symbol_count;
    for (size_t i = 0; i < name_count; ++i) {
        if (!names[i] || !names[i][0] ||
            load_one(loader, native_lib_dir, names[i],
                     run_elf_constructors) != 0) {
            fprintf(stderr, "[TitanLoader] dependency-order load failed at index %zu", i);
            fputc(10, stderr);
            titan_native_loader_dispose(loader);
            return -1;
        }
    }
    loader->initialized = 1;
    return 0;
}

int titan_native_loader_init(TitanNativeLoader *loader,
                             DynLibFunction *base_symbols,
                             size_t base_symbol_count,
                             const char *native_lib_dir,
                             int run_elf_constructors) {
    static const char *const legacy_order[] = {
        "libfmod.so", "libg.so", "liboffline.so"
    };
    return titan_native_loader_init_names(loader, base_symbols,
        base_symbol_count, native_lib_dir, legacy_order,
        sizeof(legacy_order) / sizeof(legacy_order[0]),
        run_elf_constructors);
}

static int valid_manifest_name(const char *name) {
    if (!name || !name[0] || strstr(name, "..") || !strstr(name, ".so"))
        return 0;
    for (const unsigned char *p = (const unsigned char *)name; *p; ++p) {
        if (!( (*p >= 'a' && *p <= 'z') ||
               (*p >= 'A' && *p <= 'Z') ||
               (*p >= '0' && *p <= '9') ||
               *p == '_' || *p == '-' || *p == '.' || *p == '+' ))
            return 0;
    }
    return 1;
}

int titan_native_loader_init_from_manifest(TitanNativeLoader *loader,
                                           DynLibFunction *base_symbols,
                                           size_t base_symbol_count,
                                           const char *native_lib_dir,
                                           const char *manifest_path,
                                           int run_elf_constructors) {
    FILE *fp;
    char line[256];
    char *names[TITAN_NATIVE_MAX_MODULES] = {0};
    size_t count = 0;
    int result = -1;
    if (!manifest_path || !manifest_path[0]) return -1;
    fp = fopen(manifest_path, "r");
    if (!fp) {
        fprintf(stderr, "[TitanLoader] cannot open dependency manifest: %s",
                manifest_path);
        fputc(10, stderr);
        return -1;
    }
    while (fgets(line, sizeof(line), fp)) {
        size_t length = strlen(line);
        if (length == sizeof(line) - 1 && !feof(fp)) {
            fputs("[TitanLoader] overlong dependency manifest line", stderr);
            fputc(10, stderr);
            goto done;
        }
        while (length > 0 && (line[length - 1] == 10 || line[length - 1] == 13))
            line[--length] = 0;
        if (!line[0] || line[0] == '#') continue;
        if (!valid_manifest_name(line) || count >= TITAN_NATIVE_MAX_MODULES) {
            fprintf(stderr, "[TitanLoader] invalid/oversized manifest entry: %s",
                    line);
            fputc(10, stderr);
            goto done;
        }
        for (size_t i = 0; i < count; ++i) {
            if (strcmp(names[i], line) == 0) {
                fprintf(stderr, "[TitanLoader] duplicate manifest entry: %s",
                        line);
                fputc(10, stderr);
                goto done;
            }
        }
        names[count] = strdup(line);
        if (!names[count]) goto done;
        count++;
    }
    if (ferror(fp) || count == 0) {
        fputs("[TitanLoader] empty or unreadable dependency manifest", stderr);
        fputc(10, stderr);
        goto done;
    }
    result = titan_native_loader_init_names(loader, base_symbols,
        base_symbol_count, native_lib_dir, (const char *const *)names,
        count, run_elf_constructors);
done:
    fclose(fp);
    for (size_t i = 0; i < count; ++i) free(names[i]);
    return result;
}
uintptr_t titan_native_loader_find(TitanNativeLoader *loader,
                                   const char *symbol_name) {
    if (!loader || !symbol_name) return 0;
    for (int i = loader->symbol_count - 1; i >= 0; --i)
        if (loader->symbols[i].symbol &&
            strcmp(loader->symbols[i].symbol, symbol_name) == 0)
            return loader->symbols[i].func;
    return 0;
}
void titan_native_loader_dispose(TitanNativeLoader *loader) {
    if (!loader) return;
    /* The current so_util implementation has single-module global state.
     * Mappings stay resident until teardown to keep snapshot strings valid. */
    for (size_t i = 0; i < loader->module_count; ++i) {
        if (loader->modules[i].mapping &&
            loader->modules[i].mapping != MAP_FAILED)
            munmap(loader->modules[i].mapping, loader->modules[i].mapping_size);
        free((void *)loader->modules[i].soname);
    }
    free(loader->symbols);
    memset(loader, 0, sizeof(*loader));
}