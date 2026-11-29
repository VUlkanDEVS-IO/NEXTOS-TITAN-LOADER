#ifndef TITAN_PLATFORM_IMPORTS_H
#define TITAN_PLATFORM_IMPORTS_H

#include <stddef.h>
#include "nextos_so_util_api.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Returns the guest-PCS Android-compatible subset implemented by this layer.
 * The table is static and remains valid for the process lifetime. */
DynLibFunction *titan_platform_base_symbols(size_t *count);
size_t titan_platform_base_symbol_count(void);

/* Explicitly report what this layer does NOT emulate yet. */
const char *titan_platform_imports_status(void);

#ifdef __cplusplus
}
#endif
#endif
