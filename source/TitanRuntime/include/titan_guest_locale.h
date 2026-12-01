#ifndef TITAN_GUEST_LOCALE_H
#define TITAN_GUEST_LOCALE_H

#include <stddef.h>
#include <stdint.h>
#include <wchar.h>
#include "nextos_so_util_api.h"

#ifdef __cplusplus
extern "C" {
#endif

size_t titan_guest_locale_append_symbols(DynLibFunction *symbols,
                                         size_t capacity,
                                         size_t current_count);

/* Host-side bridge used by the Bionic FILE wide-character routines.
 * state points to the four-byte Android/Bionic mbstate_t representation. */
size_t titan_guest_locale_mbrtowc(wchar_t *out, const char *input,
                                  size_t input_size, void *state);
size_t titan_guest_locale_wcrtomb(char *output, wchar_t value, void *state);
size_t titan_guest_locale_mb_cur_max(void);

#ifdef __cplusplus
}
#endif
#endif
