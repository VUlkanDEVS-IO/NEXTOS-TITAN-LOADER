#ifndef TITAN_ELF_DEPENDENCY_GRAPH_H
#define TITAN_ELF_DEPENDENCY_GRAPH_H
#include <stddef.h>
#include "titan_elf_dependencies.h"
#define TITAN_ELF_GRAPH_MAX_MODULES 64
typedef struct TitanElfLoadPlan {
    size_t count;
    char order[TITAN_ELF_GRAPH_MAX_MODULES][TITAN_ELF_SONAME_MAX];
} TitanElfLoadPlan;
/* Returns 0 on success, -1 malformed input/ELF, -2 missing dependency,
 * -3 dependency cycle, -4 graph capacity exceeded. Dependencies precede users. */
int titan_elf_build_load_plan(const char *directory,
                              const char *const *roots, size_t root_count,
                              TitanElfLoadPlan *out);
#endif
