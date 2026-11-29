#ifndef TITAN_GUEST_PTHREAD_H
#define TITAN_GUEST_PTHREAD_H

#include <stddef.h>
#include "nextos_so_util_api.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Bionic pthread objects are opaque guest memory keys. Host pthread objects
 * live in private registries and are never overlaid on guest structures. */
size_t titan_guest_pthread_append_symbols(DynLibFunction *out,
                                         size_t capacity,
                                         size_t offset);
void titan_guest_pthread_reset(void);

#ifdef __cplusplus
}
#endif
#endif
