#ifndef TITAN_GUEST_ZLIB_H
#define TITAN_GUEST_ZLIB_H

#include <stddef.h>
#include "nextos_so_util_api.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Appends real zlib API entrypoints. Returns zero when the host zlib ABI
 * cannot safely represent the 32-bit Android z_stream layout. */
size_t titan_guest_zlib_append_symbols(DynLibFunction *out,
                                       size_t capacity,
                                       size_t offset);

#ifdef __cplusplus
}
#endif
#endif
