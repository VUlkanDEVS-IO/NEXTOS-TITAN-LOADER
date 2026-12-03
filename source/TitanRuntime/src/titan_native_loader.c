#define _GNU_SOURCE
#define _FILE_OFFSET_BITS 64
#include "titan_native_loader.h"
#include "titan_platform_imports.h"
#include "titan_elf_dependency_graph.h"
#include "titan_elf_relocations.h"
#include "titan_guest_tls.h"

/* The standalone ELF-linker unit test intentionally omits the pthread layer.
 * In the full runtime these weak imports resolve to Titan guest TLS providers. */
#if defined(__GNUC__)
extern int titan_guest_tls_configure_elf_tls(void *, TitanGuestTlsContextCreate,
        TitanGuestTlsContextDestroy, TitanGuestTlsAddressResolver,
        TitanGuestTlsDtvResolver) __attribute__((weak));
extern void titan_guest_tls_unconfigure_elf_tls(void) __attribute__((weak));
#endif
#include <elf.h>
#include <dlfcn.h>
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
#ifndef PT_ARM_EXIDX
#define PT_ARM_EXIDX 0x70000001
#endif
static const char *const k_legacy_modules[3] = {
    "libfmod.so", "libg.so", "liboffline.so"
};
static const char *const k_clash_royale_modules[7] = {
    "libc++_shared.so",
    "libfmod.so",
    "libfmodstudio.so",
    "libsentry.so",
    "libsentry-android.so",
    "libscid_sdk.so",
    "libg.so"
};
static void *native_tls_context_create(void *opaque) {
    TitanElf32TlsBlock *block = (TitanElf32TlsBlock *)calloc(1, sizeof(*block));
    if (!block) return NULL;
    if (titan_elf32_tls_static_block_init((TitanElf32Namespace *)opaque, block, 8u * sizeof(uint32_t), 8u * sizeof(uint32_t)) != 0) {
        free(block);
        return NULL;
    }
    return block;
}
static void native_tls_context_destroy(void *opaque) {
    TitanElf32TlsBlock *block = (TitanElf32TlsBlock *)opaque;
    if (!block) return;
    titan_elf32_tls_block_destroy(block);
    free(block);
}
static void *native_tls_address(void *opaque, uint32_t module_id, uint32_t offset) {
    return titan_elf32_tls_get_addr((TitanElf32TlsBlock *)opaque, module_id, offset);
}
static void *native_tls_dtv(void *opaque) {
    return titan_elf32_tls_dtv((TitanElf32TlsBlock *)opaque);
}

static const char *const k_clash_royale_all_modules[] = {
    "libQuagoTool.so",
    "libandroidx.graphics.path.so",
    "libapp.so",
    "libc++_shared.so",
    "libdatastore_shared_counter.so",
    "libflutter.so",
    "libfmod.so",
    "libfmodstudio.so",
    "libg.so",
    "libimage_processing_util_jni.so",
    "libscid_sdk.so",
    "libsentry-android.so",
    "libsentry.so",
    "libsupercell_clashroyale.so"
};

/* so_util maps each PT_LOAD at base + p_vaddr and sizes through the final
 * non-executable segment. Calculate that span from the actual ELF. */
static int titan_elf32_mapping_size(const char *path, size_t *out_size,
                                    uintptr_t *out_min_vaddr,
                                    uint32_t *out_exidx_vaddr,
                                    int *out_exidx_count,
                                    int require_android_soft_abi) {
    FILE *fp = NULL;
    Elf32_Ehdr eh;
    Elf32_Phdr *ph = NULL;
    long file_size;
    uint64_t max_end = 0, min_start = UINT64_MAX;
    uint32_t exidx_vaddr = 0;
    int exidx_count = 0;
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
    if (require_android_soft_abi &&
        ((eh.e_flags & EF_ARM_EABIMASK) != EF_ARM_EABI_VER5 ||
         !(eh.e_flags & EF_ARM_ABI_FLOAT_SOFT) ||
         (eh.e_flags & EF_ARM_ABI_FLOAT_HARD))) goto done;
    if ((uint64_t)eh.e_phoff + (uint64_t)eh.e_phnum * sizeof(Elf32_Phdr) >
        (uint64_t)file_size) goto done;
    ph = (Elf32_Phdr *)calloc(eh.e_phnum, sizeof(*ph));
    if (!ph) goto done;
    if (fseek(fp, (long)eh.e_phoff, SEEK_SET) != 0 ||
        fread(ph, sizeof(*ph), eh.e_phnum, fp) != eh.e_phnum) goto done;
    for (unsigned i = 0; i < eh.e_phnum; ++i) {
        uint64_t end, align, memsz;
        if (ph[i].p_type == PT_ARM_EXIDX) {
            if (exidx_count || ph[i].p_memsz == 0 ||
                (ph[i].p_memsz % 8u) != 0 || (ph[i].p_vaddr & 3u) != 0 ||
                ph[i].p_memsz / 8u > INT32_MAX ||
                ph[i].p_filesz > ph[i].p_memsz ||
                (uint64_t)ph[i].p_offset + ph[i].p_filesz > (uint64_t)file_size) goto done;
            exidx_vaddr = ph[i].p_vaddr;
            exidx_count = (int)(ph[i].p_memsz / 8u);
            continue;
        }
        if (ph[i].p_type != PT_LOAD) continue;
        load_count++;
        if (ph[i].p_vaddr < min_start) min_start = ph[i].p_vaddr;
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
        min_start == UINT64_MAX || max_end > SIZE_MAX - 4095) goto done;
    if (exidx_count) {
        uint64_t exidx_end = (uint64_t)exidx_vaddr + (uint64_t)exidx_count * 8u;
        int covered = 0;
        for (unsigned i = 0; i < eh.e_phnum; ++i) {
            uint64_t seg_end = (uint64_t)ph[i].p_vaddr + ph[i].p_memsz;
            if (ph[i].p_type == PT_LOAD && (ph[i].p_flags & PF_R) &&
                exidx_vaddr >= ph[i].p_vaddr && exidx_end <= seg_end) {
                covered = 1; break;
            }
        }
        if (!covered || exidx_end > max_end) goto done;
    }
    max_end = (max_end + 4095) & ~(uint64_t)4095;
    *out_size = (size_t)max_end;
    if (out_min_vaddr) *out_min_vaddr = (uintptr_t)min_start;
    if (out_exidx_vaddr) *out_exidx_vaddr = exidx_vaddr;
    if (out_exidx_count) *out_exidx_count = exidx_count;
    result = 0;
done:
    free(ph);
    fclose(fp);
    return result;
}
static int append_module_symbols(TitanNativeLoader *loader,
                                 size_t *out_start, size_t *out_count) {
    int count = 0;
    DynLibFunction *snapshot = so_snapshot_symbols(&count);
    if (!snapshot || count <= 0) { free(snapshot); if(out_start)*out_start=(size_t)loader->symbol_count; if(out_count)*out_count=0; return 0; }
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
    if(out_start)*out_start=(size_t)loader->symbol_count;
    if(out_count)*out_count=(size_t)count;
    loader->symbol_count += count;
    free(snapshot);
    return count;
}
static int load_one(TitanNativeLoader *loader, const char *directory,
                    const char *soname, int run_constructors,
                    int require_android_soft_abi) {
    char path[1024];
    size_t map_size = 0;
    uintptr_t min_vaddr = 0;
    uint32_t exidx_vaddr = 0;
    int exidx_count = 0;
    size_t symbol_start = 0, symbol_count = 0;
    void *mapping;
    TitanNativeModule *module;
    int written;
    TitanElfRelocationSummary relocation_summary;
    if (loader->module_count >= sizeof(loader->modules) / sizeof(loader->modules[0])) return -1;
    written = snprintf(path, sizeof(path), "%s/%s", directory, soname);
    if (written < 0 || (size_t)written >= sizeof(path)) return -1;
    if (titan_elf32_mapping_size(path, &map_size, &min_vaddr,
                                &exidx_vaddr, &exidx_count,
                                require_android_soft_abi) != 0) {
        fprintf(stderr, "[TitanLoader] invalid/unsupported ELF: %s\n", path);
        return -1;
    }
    /* Validate ARM relocation tables before so_util maps or mutates the ELF.
     * Actual relocation application remains in the patched so_util backend. */
    if (titan_elf_inspect_relocations(path, &relocation_summary) != 0) {
        fprintf(stderr, "[TitanLoader] malformed ARM relocation tables: %s\\n", path);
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
    if (append_module_symbols(loader, &symbol_start, &symbol_count) < 0) {
        fprintf(stderr, "[TitanLoader] export snapshot failed: %s\n", soname);
        so_free_temp(); munmap(mapping, map_size); return -1;
    }
    so_free_temp();
    module = &loader->modules[loader->module_count++];
    memcpy(module->soname_storage, soname, strlen(soname) + 1);
    module->soname = module->soname_storage;
    module->mapping = mapping;
    module->mapping_size = map_size;
    module->loaded = 1;
    module->constructors_ran = !!run_constructors;
    module->load_start = (uintptr_t)mapping + min_vaddr;
    module->load_end = (uintptr_t)mapping + map_size;
    module->symbol_start = symbol_start;
    module->symbol_count = symbol_count;
    module->arm_exidx = exidx_count ? (const uint32_t *)((uintptr_t)mapping + exidx_vaddr) : NULL;
    module->arm_exidx_count = exidx_count;
    fprintf(stderr, "[TitanLoader] ready: %s (%d symbols available)\n",
            soname, loader->symbol_count);
    return 0;
}
static int titan_dl_addr_backend(void *opaque, const void *address,
                                  TitanGuestDlInfo *info) {
    return titan_native_loader_dladdr((TitanNativeLoader *)opaque, address, info);
}
static const uint32_t *titan_dl_exidx_backend(void *opaque, const void *pc,
                                              int *count) {
    return titan_native_loader_dl_unwind_find_exidx((TitanNativeLoader *)opaque,
                                                     pc, count);
}
static int titan_dl_valid_handle(TitanNativeLoader *loader, void *handle) {
    if (!loader) return 0;
    if (!handle || handle == (void *)loader || handle == RTLD_NEXT) return 1;
    for (size_t i = 0; i < loader->module_count; ++i)
        if (handle == (void *)&loader->modules[i]) return 1;
    if (loader->elf32_namespace) {
        for (size_t i = 0; i < loader->elf32_namespace->object_count; ++i)
            if (handle == (void *)loader->elf32_namespace->objects[i]) return 1;
    }
    return 0;
}
static void *titan_dl_open_backend(void *opaque, const char *name, int flags) {
    TitanNativeLoader *loader = (TitanNativeLoader *)opaque;
    (void)flags; /* All accepted modules are already mapped and relocated. */
    if (!loader || !loader->initialized) return NULL;
    if (!name || !name[0]) return loader;
    if (loader->elf32_namespace) {
        for (size_t i = 0; i < loader->elf32_namespace->object_count; ++i) {
            TitanElf32Object *object = loader->elf32_namespace->objects[i];
            if (object && strcmp(name, object->soname) == 0) return object;
        }
    }
    if (!strcmp(name, "libc.so") || !strcmp(name, "libm.so") ||
        !strcmp(name, "libdl.so") || !strcmp(name, "liblog.so") ||
        !strcmp(name, "libandroid.so") || !strcmp(name, "libEGL.so") ||
        !strcmp(name, "libGLESv1_CM.so") || !strcmp(name, "libGLESv2.so") ||
        !strcmp(name, "libOpenSLES.so") || !strcmp(name, "libz.so") ||
        !strcmp(name, "libjnigraphics.so"))
        return loader; /* built-in Android platform provider namespace */
    for (size_t i = 0; i < loader->module_count; ++i)
        if (strcmp(name, loader->modules[i].soname) == 0)
            return (void *)&loader->modules[i];
    return NULL; /* never ask the host dynamic linker to load guest ELF */
}
static uintptr_t titan_dl_sym_backend(void *opaque, void *handle,
                                      const char *symbol) {
    TitanNativeLoader *loader = (TitanNativeLoader *)opaque;
    if (!loader || !loader->initialized ||
        !titan_dl_valid_handle(loader, handle) || !symbol) return 0;
    return titan_native_loader_find(loader, symbol);
}
static int titan_dl_close_backend(void *opaque, void *handle) {
    TitanNativeLoader *loader = (TitanNativeLoader *)opaque;
    if (!loader || !loader->initialized || !handle || handle == RTLD_NEXT ||
        !titan_dl_valid_handle(loader, handle)) return -1;
    /* Titan owns mappings until process teardown; dlclose only releases the
     * guest handle reference and never unmaps code under live guest pointers. */
    return 0;
}
static int titan_native_loader_init_list(TitanNativeLoader *loader,
                                           DynLibFunction *base_symbols,
                                           size_t base_symbol_count,
                                           const char *native_lib_dir,
                                           const char *const *modules,
                                           size_t module_count,
                                           int run_elf_constructors,
                                           int require_android_soft_abi) {
    TitanElfLoadPlan plan;
    int plan_result;
    if (!loader || !base_symbols || base_symbol_count == 0 ||
        !native_lib_dir || !native_lib_dir[0] || base_symbol_count > INT32_MAX ||
        !modules || module_count == 0 ||
        module_count > TITAN_NATIVE_MAX_MODULES)
        return -1;
    /* Resolve and validate the complete closure before mapping any guest ELF.
     * DFS postorder guarantees each dependency is available before its user. */
    plan_result = titan_elf_build_load_plan(native_lib_dir, modules,
                                             module_count, &plan);
    if (plan_result != 0) {
        fprintf(stderr, "[TitanLoader] dependency graph rejected (code %d)\\n",
                plan_result);
        return -1;
    }
    memset(loader, 0, sizeof(*loader));
    loader->symbols = (DynLibFunction *)malloc(
        sizeof(DynLibFunction) * base_symbol_count);
    if (!loader->symbols) return -1;
    memcpy(loader->symbols, base_symbols,
           sizeof(DynLibFunction) * base_symbol_count);
    loader->symbol_count = (int)base_symbol_count;
    for (size_t i = 0; i < plan.count; ++i) {
        if (load_one(loader, native_lib_dir, plan.order[i],
                     run_elf_constructors, require_android_soft_abi) != 0) {
            titan_native_loader_dispose(loader);
            return -1;
        }
    }
    loader->initialized = 1;
    return 0;
}


int titan_native_loader_init_elf32(TitanNativeLoader *loader,
                                   const char *native_lib_dir,
                                   const char *const *roots,
                                   size_t root_count,
                                   const DynLibFunction *providers,
                                   size_t provider_count,
                                   int require_android_soft_abi) {
    TitanElf32Namespace *ns;
    int rc;
    if (!loader || !native_lib_dir || !roots || !root_count ||
        (provider_count && !providers) || root_count > TITAN_NATIVE_MAX_MODULES)
        return -1;
    memset(loader, 0, sizeof(*loader));
    ns = (TitanElf32Namespace *)calloc(1, sizeof(*ns));
    if (!ns) return -1;
    rc = titan_elf32_namespace_link(ns, native_lib_dir, roots, root_count,
                                    providers, provider_count,
                                    require_android_soft_abi);
    if (rc != 0) {
        free(ns);
        fprintf(stderr, "[TitanLoader] ARM32 ELF linker rejected namespace (code %d)\\n", rc);
        return rc;
    }
    loader->elf32_namespace = ns;
    loader->initialized = 1;
    if (titan_guest_tls_configure_elf_tls &&
        titan_guest_tls_configure_elf_tls(ns, native_tls_context_create,
            native_tls_context_destroy, native_tls_address, native_tls_dtv) != 0) {
        if (titan_guest_tls_unconfigure_elf_tls)
            titan_guest_tls_unconfigure_elf_tls();
        titan_elf32_namespace_unload(ns);
        free(ns);
        memset(loader, 0, sizeof(*loader));
        return -1;
    }
    titan_platform_set_dl_backend(loader, titan_dl_open_backend,
                                  titan_dl_sym_backend, titan_dl_close_backend);
    titan_platform_set_dl_addr_backend(titan_dl_addr_backend,
                                       titan_dl_exidx_backend);
    return 0;
}

int titan_native_loader_init_clash_royale_elf32(
    TitanNativeLoader *loader, const char *native_lib_dir,
    const DynLibFunction *providers, size_t provider_count) {
    return titan_native_loader_init_elf32(
        loader, native_lib_dir, k_clash_royale_all_modules,
        sizeof(k_clash_royale_all_modules) / sizeof(k_clash_royale_all_modules[0]),
        providers, provider_count, 1);
}

int titan_native_loader_init(TitanNativeLoader *loader,
                             DynLibFunction *base_symbols,
                             size_t base_symbol_count,
                             const char *native_lib_dir,
                             int run_elf_constructors) {
    return titan_native_loader_init_list(loader, base_symbols,
        base_symbol_count, native_lib_dir, k_legacy_modules, 3,
        run_elf_constructors, 0);
}

int titan_native_loader_init_clash_royale(TitanNativeLoader *loader,
                                         DynLibFunction *base_symbols,
                                         size_t base_symbol_count,
                                         const char *native_lib_dir) {
    /* Strictly map/relocate/resolve only. No constructors or JNI_OnLoad. */
    int result = titan_native_loader_init_list(loader, base_symbols,
        base_symbol_count, native_lib_dir, k_clash_royale_modules, 7, 0, 1);
    if (result == 0) {
        titan_platform_set_dl_backend(loader, titan_dl_open_backend,
                                      titan_dl_sym_backend,
                                      titan_dl_close_backend);
        titan_platform_set_dl_addr_backend(
            titan_dl_addr_backend, titan_dl_exidx_backend);
    }
    return result;
}
int titan_native_loader_init_clash_royale_platform(TitanNativeLoader *loader,
                                                  const char *native_lib_dir) {
    size_t count = 0;
    DynLibFunction *symbols = titan_platform_base_symbols(&count);
    if (!symbols || count == 0) return -1;
    return titan_native_loader_init_clash_royale(loader, symbols, count,
                                                  native_lib_dir);
}
int titan_native_loader_init_clash_royale_with_backend(
    TitanNativeLoader *loader, const char *native_lib_dir,
    const DynLibFunction *backend_symbols, size_t backend_symbol_count) {
    DynLibFunction *combined = NULL;
    size_t combined_count = 0;
    if (titan_platform_compose_symbols(backend_symbols, backend_symbol_count,
                                       &combined, &combined_count) != 0)
        return -1;
    int result = titan_native_loader_init_clash_royale(loader, combined,
                                                        combined_count,
                                                        native_lib_dir);
    titan_platform_free_symbols(combined);
    return result;
}
uintptr_t titan_native_loader_find(TitanNativeLoader *loader,
                                   const char *symbol_name) {
    if (!loader || !symbol_name) return 0;
    if (loader->elf32_namespace)
        return titan_elf32_namespace_find(loader->elf32_namespace, symbol_name);
    for (int i = loader->symbol_count - 1; i >= 0; --i)
        if (loader->symbols[i].symbol &&
            strcmp(loader->symbols[i].symbol, symbol_name) == 0)
            return loader->symbols[i].func;
    return 0;
}
int titan_native_loader_dladdr(TitanNativeLoader *loader, const void *address,
                               TitanGuestDlInfo *info) {
    if (!loader || !address || !info) return 0;
    memset(info, 0, sizeof(*info));
    if (loader->elf32_namespace) {
        TitanElf32Namespace *ns = loader->elf32_namespace;
        uintptr_t pc_guest = (uintptr_t)address & ~(uintptr_t)1u;
        for (size_t i = 0; i < ns->object_count; ++i) {
            TitanElf32Object *object = ns->objects[i];
            if (!object || pc_guest < object->load_bias + object->min_vaddr ||
                pc_guest >= object->load_bias + object->max_vaddr) continue;
            uint32_t guest_pc = (uint32_t)(pc_guest - object->load_bias);
            int executable = 0;
            for (size_t seg = 0; seg < object->segment_count; ++seg) {
                TitanElf32Segment *segment = &object->segments[seg];
                uint64_t end = (uint64_t)segment->vaddr + segment->memsz;
                if ((segment->flags & PF_X) && guest_pc >= segment->vaddr &&
                    (uint64_t)guest_pc < end) { executable = 1; break; }
            }
            if (!executable) continue;
            info->dli_fname = object->soname;
            info->dli_fbase = object->mapping;
            uintptr_t best = 0;
            for (size_t j = 1; j < object->dynsym_count; ++j) {
                const Elf32_Sym *symbol = &object->dynsym[j];
                unsigned bind = ELF32_ST_BIND(symbol->st_info);
                unsigned type = ELF32_ST_TYPE(symbol->st_info);
                unsigned visibility = ELF32_ST_VISIBILITY(symbol->st_other);
                uintptr_t value;
                if (symbol->st_shndx == SHN_UNDEF ||
                    (bind != STB_GLOBAL && bind != STB_WEAK && bind != STB_GNU_UNIQUE) ||
                    (type != STT_FUNC && type != STT_NOTYPE) ||
                    visibility == STV_HIDDEN || visibility == STV_INTERNAL ||
                    symbol->st_name >= object->dynstr_size ||
                    !memchr(object->dynstr + symbol->st_name, 0,
                            object->dynstr_size - symbol->st_name)) continue;
                value = symbol->st_shndx == SHN_ABS
                    ? symbol->st_value
                    : object->load_bias + symbol->st_value;
                if ((value & ~(uintptr_t)1u) <= pc_guest &&
                    (value & ~(uintptr_t)1u) >= best) {
                    best = value & ~(uintptr_t)1u;
                    info->dli_sname = object->dynstr + symbol->st_name;
                    info->dli_saddr = (void *)value;
                }
            }
            return 1;
        }
        return 0;
    }
    uintptr_t pc = (uintptr_t)address & ~(uintptr_t)1u;
    for (size_t i = 0; i < loader->module_count; ++i) {
        TitanNativeModule *module = &loader->modules[i];
        if (!module->loaded || pc < module->load_start || pc >= module->load_end)
            continue;
        info->dli_fname = module->soname;
        info->dli_fbase = module->mapping;
        uintptr_t best = 0;
        for (size_t j = 0; j < module->symbol_count; ++j) {
            size_t index = module->symbol_start + j;
            if (index >= (size_t)loader->symbol_count) break;
            uintptr_t symbol = loader->symbols[index].func & ~(uintptr_t)1u;
            if (symbol >= module->load_start && symbol <= pc && symbol >= best) {
                best = symbol;
                info->dli_sname = loader->symbols[index].symbol;
                info->dli_saddr = (void *)loader->symbols[index].func;
            }
        }
        return 1;
    }
    return 0;
}
const uint32_t *titan_native_loader_dl_unwind_find_exidx(
    TitanNativeLoader *loader, const void *pc, int *count) {
    if (count) *count = 0;
    if (!loader || !pc || !count) return NULL;
    if (loader->elf32_namespace)
        return titan_elf32_namespace_find_exidx(loader->elf32_namespace, pc, count);
    uintptr_t address = (uintptr_t)pc & ~(uintptr_t)1u;
    for (size_t i = 0; i < loader->module_count; ++i) {
        TitanNativeModule *module = &loader->modules[i];
        if (module->loaded && address >= module->load_start &&
            address < module->load_end) {
            *count = module->arm_exidx_count;
            return module->arm_exidx;
        }
    }
    return NULL;
}
void titan_native_loader_dispose(TitanNativeLoader *loader) {
    if (!loader) return;
    titan_platform_set_dl_backend(NULL, NULL, NULL, NULL);
    if (loader->elf32_namespace) {
        /* Caller must stop/join guest threads before disposing their DTVs. */
        if (titan_guest_tls_unconfigure_elf_tls)
            titan_guest_tls_unconfigure_elf_tls();
        titan_platform_set_dl_addr_backend(NULL, NULL);
        titan_elf32_namespace_unload(loader->elf32_namespace);
        free(loader->elf32_namespace);
        free(loader->symbols);
        memset(loader, 0, sizeof(*loader));
        return;
    }
    titan_platform_set_dl_addr_backend(NULL, NULL);
    /* The current so_util implementation has single-module global state.
     * Mappings stay resident until teardown to keep snapshot strings valid. */
    for (size_t i = 0; i < loader->module_count; ++i)
        if (loader->modules[i].mapping &&
            loader->modules[i].mapping != MAP_FAILED)
            munmap(loader->modules[i].mapping, loader->modules[i].mapping_size);
    free(loader->symbols);
    memset(loader, 0, sizeof(*loader));
}