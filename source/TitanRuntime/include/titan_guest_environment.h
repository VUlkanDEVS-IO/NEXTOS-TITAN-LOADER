#ifndef TITAN_GUEST_ENVIRONMENT_H
#define TITAN_GUEST_ENVIRONMENT_H
#include <stddef.h>
#include "nextos_so_util_api.h"
#ifdef __cplusplus
extern "C" {
#endif
int titan_guest_environment_init(const char *program_name, const char *home, const char *temporary_directory);
size_t titan_guest_environment_append_symbols(DynLibFunction *symbols, size_t capacity, size_t offset);
#ifdef __cplusplus
}
#endif
#endif
