#ifndef TITAN_GUEST_PROCESS_H
#define TITAN_GUEST_PROCESS_H

#include <stddef.h>
#include "nextos_so_util_api.h"

#ifdef __cplusplus
extern "C" {
#endif

size_t titan_guest_process_append_symbols(DynLibFunction *symbols,
                                          size_t capacity,
                                          size_t current_count);

#ifdef __cplusplus
}
#endif
#endif
