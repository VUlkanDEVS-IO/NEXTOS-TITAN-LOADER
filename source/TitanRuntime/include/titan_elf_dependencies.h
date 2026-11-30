#ifndef TITAN_ELF_DEPENDENCIES_H
#define TITAN_ELF_DEPENDENCIES_H
#include <stddef.h>
#define TITAN_ELF_MAX_NEEDED 16
#define TITAN_ELF_SONAME_MAX 128
typedef struct TitanElfDependencies {
    size_t count;
    char names[TITAN_ELF_MAX_NEEDED][TITAN_ELF_SONAME_MAX];
} TitanElfDependencies;
/* Read DT_NEEDED entries from a 32-bit little-endian ARM ET_DYN ELF.
 * Returns 0 on success, -1 for malformed/unsupported ELF, -2 for I/O. */
int titan_elf_read_needed(const char *path, TitanElfDependencies *out);
#endif
