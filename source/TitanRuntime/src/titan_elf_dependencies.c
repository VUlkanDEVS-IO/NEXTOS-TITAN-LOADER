#define _FILE_OFFSET_BITS 64
#include "titan_elf_dependencies.h"
#include <elf.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int read_at(FILE *fp, uint64_t off, void *dst, size_t size, long file_size) {
    if (off > (uint64_t)file_size || size > (uint64_t)file_size - off ||
        off > LONG_MAX || fseek(fp, (long)off, SEEK_SET) != 0) return -1;
    return fread(dst, 1, size, fp) == size ? 0 : -1;
}
int titan_elf_read_needed(const char *path, TitanElfDependencies *out) {
    FILE *fp = NULL;
    Elf32_Ehdr eh;
    Elf32_Phdr *ph = NULL;
    Elf32_Dyn *dyn = NULL;
    long file_size;
    uint64_t dyn_off = 0, dyn_size = 0, str_off = 0;
    uint32_t str_vaddr = 0, str_size = 0;
    size_t dyn_count = 0;
    int have_dynamic = 0, have_strtab = 0, have_strsz = 0, terminated = 0;
    int result = -1;
    if (!path || !out) return -1;
    memset(out, 0, sizeof(*out));
    fp = fopen(path, "rb");
    if (!fp) return -2;
    if (fseek(fp, 0, SEEK_END) != 0 || (file_size = ftell(fp)) < 0) goto done;
    if (read_at(fp, 0, &eh, sizeof(eh), file_size) != 0 ||
        memcmp(eh.e_ident, ELFMAG, SELFMAG) ||
        eh.e_ident[EI_CLASS] != ELFCLASS32 ||
        eh.e_ident[EI_DATA] != ELFDATA2LSB ||
        eh.e_machine != EM_ARM || eh.e_type != ET_DYN ||
        eh.e_phentsize != sizeof(Elf32_Phdr) || !eh.e_phnum ||
        (uint64_t)eh.e_phoff + (uint64_t)eh.e_phnum * sizeof(Elf32_Phdr) >
            (uint64_t)file_size) goto done;
    ph = (Elf32_Phdr *)calloc(eh.e_phnum, sizeof(*ph));
    if (!ph || read_at(fp, eh.e_phoff, ph,
                       sizeof(*ph) * eh.e_phnum, file_size) != 0) goto done;
    for (unsigned i = 0; i < eh.e_phnum; ++i) {
        if (ph[i].p_type == PT_DYNAMIC) {
            if (have_dynamic || !ph[i].p_filesz ||
                ph[i].p_filesz % sizeof(Elf32_Dyn) ||
                (uint64_t)ph[i].p_offset + ph[i].p_filesz > (uint64_t)file_size)
                goto done;
            have_dynamic = 1;
            dyn_off = ph[i].p_offset;
            dyn_size = ph[i].p_filesz;
        }
    }
    if (!have_dynamic || dyn_size / sizeof(Elf32_Dyn) > SIZE_MAX / sizeof(*dyn))
        goto done;
    dyn_count = (size_t)(dyn_size / sizeof(Elf32_Dyn));
    dyn = (Elf32_Dyn *)calloc(dyn_count, sizeof(*dyn));
    if (!dyn || read_at(fp, dyn_off, dyn, (size_t)dyn_size, file_size) != 0)
        goto done;
    for (size_t i = 0; i < dyn_count; ++i) {
        if (dyn[i].d_tag == DT_NULL) { terminated = 1; break; }
        if (dyn[i].d_tag == DT_STRTAB) {
            if (have_strtab) goto done;
            str_vaddr = dyn[i].d_un.d_ptr; have_strtab = 1;
        } else if (dyn[i].d_tag == DT_STRSZ) {
            if (have_strsz || dyn[i].d_un.d_val == 0) goto done;
            str_size = dyn[i].d_un.d_val; have_strsz = 1;
        }
    }
    if (!terminated || !have_strtab || !have_strsz) goto done;
    for (unsigned i = 0; i < eh.e_phnum; ++i) {
        uint64_t start = ph[i].p_vaddr, end = start + ph[i].p_filesz;
        if (ph[i].p_type == PT_LOAD && str_vaddr >= start &&
            (uint64_t)str_vaddr + str_size <= end) {
            str_off = (uint64_t)ph[i].p_offset + (str_vaddr - ph[i].p_vaddr);
            have_strtab = 2;
            break;
        }
    }
    if (have_strtab != 2 || str_off + str_size > (uint64_t)file_size) goto done;
    char *strings = (char *)malloc(str_size);
    if (!strings) goto done;
    if (read_at(fp, str_off, strings, str_size, file_size) != 0) {
        free(strings); goto done;
    }
    for (size_t i = 0; i < dyn_count; ++i) {
        if (dyn[i].d_tag == DT_NULL) break;
        if (dyn[i].d_tag != DT_NEEDED) continue;
        uint32_t offset = dyn[i].d_un.d_val;
        if (out->count >= TITAN_ELF_MAX_NEEDED || offset >= str_size) {
            free(strings); goto done;
        }
        const char *name = strings + offset;
        size_t remaining = str_size - offset;
        const char *end = (const char *)memchr(name, '\0', remaining);
        if (!end || end == name || (size_t)(end - name) >= TITAN_ELF_SONAME_MAX ||
            strchr(name, '/') || !strcmp(name, ".") || !strcmp(name, "..")) {
            free(strings); goto done;
        }
        for (size_t j = 0; j < out->count; ++j)
            if (!strcmp(out->names[j], name)) { free(strings); goto done; }
        memcpy(out->names[out->count], name, (size_t)(end - name) + 1);
        ++out->count;
    }
    free(strings);
    result = 0;
done:
    free(dyn);
    free(ph);
    fclose(fp);
    if (result != 0) memset(out, 0, sizeof(*out));
    return result;
}
