#ifndef TITAN_ELF_RELOCATIONS_H
#define TITAN_ELF_RELOCATIONS_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define TITAN_ELF_RELOC_MAX_TYPES 64
typedef struct TitanElfRelocationSummary {
    uint32_t rel_count;
    uint32_t plt_rel_count;
    uint32_t type_count;
    uint32_t types[TITAN_ELF_RELOC_MAX_TYPES];
    uint32_t occurrences[TITAN_ELF_RELOC_MAX_TYPES];
} TitanElfRelocationSummary;
/* Validates ARM32 DT_REL and DT_JMPREL metadata and file-backed records.
 * Returns 0 on success, -1 for malformed/unsupported metadata, -2 on I/O. */
int titan_elf_inspect_relocations(const char *path,
                                  TitanElfRelocationSummary *out);
#ifdef __cplusplus
}
#endif
#endif
