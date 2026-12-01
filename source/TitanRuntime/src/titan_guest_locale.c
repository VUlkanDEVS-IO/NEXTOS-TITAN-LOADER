#define _GNU_SOURCE
#include "titan_guest_locale.h"
#include "titan_abi_bridge.h"

#include <errno.h>
#include <limits.h>
#include <locale.h>
#include <pthread.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <wchar.h>
#include <wctype.h>

typedef struct TitanGuestLocale {
    size_t mb_cur_max;
} TitanGuestLocale;

typedef struct TitanBionicMbState {
    uint8_t seq[4];
} TitanBionicMbState;

#if UINTPTR_MAX == UINT32_MAX
_Static_assert(sizeof(TitanGuestLocale) == 4, "Bionic ARM32 locale_t object is one size_t");
_Static_assert(sizeof(TitanBionicMbState) == 4, "Bionic ARM32 mbstate_t is four bytes");
_Static_assert(sizeof(struct lconv) == 56, "Bionic ARM32 lconv layout size");
_Static_assert(offsetof(struct lconv, int_p_cs_precedes) == 48, "Bionic lconv international fields offset");
_Static_assert(offsetof(struct lconv, int_n_sign_posn) == 53, "Bionic lconv final field offset");
#endif

#define TITAN_BIONIC_LC_ALL_MASK 0x1fbf
#define TITAN_BIONIC_MB_ERR_ILLEGAL ((size_t)-1)
#define TITAN_BIONIC_MB_ERR_INCOMPLETE ((size_t)-2)
#define TITAN_BIONIC_MB_LEN_MAX 4u
#define TITAN_BIONIC_GLOBAL_LOCALE ((TitanGuestLocale *)(intptr_t)-1)

static int g_global_utf8 = 1;
static pthread_mutex_t g_locale_lock = PTHREAD_MUTEX_INITIALIZER;
static __thread TitanGuestLocale *g_thread_locale;
static __thread TitanBionicMbState g_private_mbrtowc_state;
static __thread TitanBionicMbState g_private_wcrtomb_state;
static __thread TitanBionicMbState g_private_mbsrtowcs_state;
static __thread TitanBionicMbState g_private_wcsnrtombs_state;
static locale_t g_host_utf8_locale;
static locale_t g_host_c_locale;
static pthread_once_t g_host_locale_once = PTHREAD_ONCE_INIT;

static size_t current_mb_cur_max(void);

static void initialize_host_locale(void) {
    g_host_c_locale = newlocale(LC_ALL_MASK, "C", (locale_t)0);
    g_host_utf8_locale = newlocale(LC_ALL_MASK, "C.UTF-8", (locale_t)0);
    if (!g_host_utf8_locale) g_host_utf8_locale = g_host_c_locale;
    if (!g_host_c_locale) g_host_c_locale = g_host_utf8_locale;
}

static locale_t host_locale_for_guest(TitanGuestLocale *locale) {
    (void)pthread_once(&g_host_locale_once, initialize_host_locale);
    size_t max_bytes = locale && locale != TITAN_BIONIC_GLOBAL_LOCALE
        ? locale->mb_cur_max : current_mb_cur_max();
    return max_bytes == 1u ? g_host_c_locale : g_host_utf8_locale;
}

static size_t current_mb_cur_max(void) {
    TitanGuestLocale *locale = g_thread_locale;
    if (locale == TITAN_BIONIC_GLOBAL_LOCALE) locale = NULL;
    if (locale) return locale->mb_cur_max;
    (void)pthread_mutex_lock(&g_locale_lock);
    size_t result = g_global_utf8 ? 4u : 1u;
    (void)pthread_mutex_unlock(&g_locale_lock);
    return result;
}

static size_t state_bytes_so_far(const TitanBionicMbState *state) {
    if (state->seq[3] != 0) return 4u;
    if (state->seq[2] != 0) return 3u;
    if (state->seq[1] != 0) return 2u;
    if (state->seq[0] != 0) return 1u;
    return 0u;
}

static int state_is_initial(const TitanBionicMbState *state) {
    return state->seq[0] == 0 && state->seq[1] == 0 &&
           state->seq[2] == 0 && state->seq[3] == 0;
}

static size_t state_reset_return(TitanBionicMbState *state, size_t result) {
    memset(state, 0, sizeof(*state));
    return result;
}

static size_t state_reset_illegal(TitanBionicMbState *state, int error) {
    errno = error;
    memset(state, 0, sizeof(*state));
    return TITAN_BIONIC_MB_ERR_ILLEGAL;
}

static size_t guest_mbrtowc_impl(wchar_t *output, const char *input,
                                  size_t input_size, TitanBionicMbState *state) {
    if (!state) state = &g_private_mbrtowc_state;
    if (state->seq[3] != 0) return state_reset_illegal(state, EINVAL);
    if (!input) {
        input = "";
        input_size = 1u;
        output = NULL;
    }
    if (input_size == 0) return TITAN_BIONIC_MB_ERR_INCOMPLETE;

    uint8_t first;
    if (state_is_initial(state) &&
        (((first = (uint8_t)input[0]) & 0x80u) == 0)) {
        if (output) *output = (wchar_t)first;
        return first != 0 ? 1u : 0u;
    }

    size_t length;
    uint32_t mask;
    uint32_t lower_bound;
    size_t have = state_bytes_so_far(state);
    first = have > 0 ? state->seq[0] : (uint8_t)input[0];
    if (current_mb_cur_max() == 1u && first >= 0x80u)
        return state_reset_illegal(state, EILSEQ);
    if ((first & 0x80u) == 0) {
        mask = 0x7fu; length = 1u; lower_bound = 0u;
    } else if ((first & 0xe0u) == 0xc0u) {
        mask = 0x1fu; length = 2u; lower_bound = 0x80u;
    } else if ((first & 0xf0u) == 0xe0u) {
        mask = 0x0fu; length = 3u; lower_bound = 0x800u;
    } else if ((first & 0xf8u) == 0xf0u) {
        mask = 0x07u; length = 4u; lower_bound = 0x10000u;
    } else {
        return state_reset_illegal(state, EILSEQ);
    }

    size_t wanted = length - have;
    size_t copied = 0;
    size_t limit = wanted < input_size ? wanted : input_size;
    for (; copied < limit; ++copied) {
        uint8_t byte = (uint8_t)input[copied];
        if (!state_is_initial(state) && (byte & 0xc0u) != 0x80u)
            return state_reset_illegal(state, EILSEQ);
        state->seq[have + copied] = byte;
    }
    if (copied < wanted) return TITAN_BIONIC_MB_ERR_INCOMPLETE;

    uint32_t codepoint = state->seq[0] & mask;
    for (size_t i = 1; i < length; ++i)
        codepoint = (codepoint << 6) | (state->seq[i] & 0x3fu);
    if (codepoint < lower_bound ||
        (codepoint >= 0xd800u && codepoint <= 0xdfffu) ||
        codepoint == 0xfffeu || codepoint == 0xffffu)
        return state_reset_illegal(state, EILSEQ);
    if (output) *output = (wchar_t)codepoint;
    return state_reset_return(state, codepoint == 0 ? 0u : wanted);
}

static size_t guest_wcrtomb_impl(char *output, wchar_t value,
                                  TitanBionicMbState *state) {
    if (!state) state = &g_private_wcrtomb_state;
    if (!output) return state_reset_return(state, 1u);
    if (value == L'\0') {
        output[0] = '\0';
        return state_reset_return(state, 1u);
    }
    if (!state_is_initial(state)) return state_reset_illegal(state, EILSEQ);

    uint32_t codepoint = (uint32_t)value;
    if (codepoint > 0x10ffffu ||
        (codepoint >= 0xd800u && codepoint <= 0xdfffu) ||
        (current_mb_cur_max() == 1u && codepoint > 0x7fu))
        return state_reset_illegal(state, EILSEQ);
    uint8_t lead;
    size_t length;
    if ((codepoint & ~0x7fu) == 0) { output[0] = (char)codepoint; return 1u; }
    if ((codepoint & ~0x7ffu) == 0) { lead = 0xc0u; length = 2u; }
    else if ((codepoint & ~0xffffu) == 0) { lead = 0xe0u; length = 3u; }
    else if ((codepoint & ~0x1fffffu) == 0) { lead = 0xf0u; length = 4u; }
    else { errno = EILSEQ; return TITAN_BIONIC_MB_ERR_ILLEGAL; }

    for (size_t i = length - 1u; i > 0; --i) {
        output[i] = (char)((codepoint & 0x3fu) | 0x80u);
        codepoint >>= 6;
    }
    output[0] = (char)((codepoint & 0xffu) | lead);
    return length;
}

size_t titan_guest_locale_mbrtowc(wchar_t *output, const char *input,
                                  size_t input_size, void *state) {
    return guest_mbrtowc_impl(output, input, input_size,
                              (TitanBionicMbState *)state);
}
size_t titan_guest_locale_wcrtomb(char *output, wchar_t value, void *state) {
    return guest_wcrtomb_impl(output, value, (TitanBionicMbState *)state);
}
size_t titan_guest_locale_mb_cur_max(void) {
    return current_mb_cur_max();
}

static char *TITAN_GUEST_ABI guest_setlocale(int category, const char *name) {
    if (category < LC_CTYPE || (category > LC_IDENTIFICATION && category != LC_ALL)) {
        errno = EINVAL;
        return NULL;
    }
    (void)pthread_mutex_lock(&g_locale_lock);
    if (!name) {
        char *result = g_global_utf8 ? (char *)"C.UTF-8" : (char *)"C";
        (void)pthread_mutex_unlock(&g_locale_lock);
        return result;
    }
    if (name[0] == '\0' || strcmp(name, "C.UTF-8") == 0) g_global_utf8 = 1;
    else if (strcmp(name, "C") == 0 || strcmp(name, "POSIX") == 0) g_global_utf8 = 0;
    else {
        (void)pthread_mutex_unlock(&g_locale_lock);
        errno = EINVAL;
        return NULL;
    }
    char *result = g_global_utf8 ? (char *)"C.UTF-8" : (char *)"C";
    (void)pthread_mutex_unlock(&g_locale_lock);
    return result;
}

static TitanGuestLocale *TITAN_GUEST_ABI guest_newlocale(int category_mask,
                                                          const char *name,
                                                          TitanGuestLocale *base) {
    (void)base;  /* Bionic's locale implementation intentionally ignores base. */
    if ((category_mask & ~TITAN_BIONIC_LC_ALL_MASK) != 0 || !name) {
        errno = EINVAL;
        return NULL;
    }
    size_t max;
    if (name[0] == '\0' || strcmp(name, "C.UTF-8") == 0) max = 4u;
    else if (strcmp(name, "C") == 0 || strcmp(name, "POSIX") == 0) max = 1u;
    else { errno = ENOENT; return NULL; }
    TitanGuestLocale *locale = (TitanGuestLocale *)malloc(sizeof(*locale));
    if (!locale) return NULL;
    locale->mb_cur_max = max;
    return locale;
}

static void TITAN_GUEST_ABI guest_freelocale(TitanGuestLocale *locale) {
    if (locale && locale != TITAN_BIONIC_GLOBAL_LOCALE) free(locale);
}

static TitanGuestLocale *TITAN_GUEST_ABI guest_uselocale(TitanGuestLocale *new_locale) {
    TitanGuestLocale *old = g_thread_locale ? g_thread_locale : TITAN_BIONIC_GLOBAL_LOCALE;
    if (new_locale) g_thread_locale = new_locale;
    return old;
}

static struct lconv g_c_localeconv = {
    .decimal_point = ".",
    .thousands_sep = "",
    .grouping = "",
    .int_curr_symbol = "",
    .currency_symbol = "",
    .mon_decimal_point = "",
    .mon_thousands_sep = "",
    .mon_grouping = "",
    .positive_sign = "",
    .negative_sign = "",
    .int_frac_digits = CHAR_MAX,
    .frac_digits = CHAR_MAX,
    .p_cs_precedes = CHAR_MAX,
    .p_sep_by_space = CHAR_MAX,
    .n_cs_precedes = CHAR_MAX,
    .n_sep_by_space = CHAR_MAX,
    .p_sign_posn = CHAR_MAX,
    .n_sign_posn = CHAR_MAX,
    .int_p_cs_precedes = CHAR_MAX,
    .int_p_sep_by_space = CHAR_MAX,
    .int_n_cs_precedes = CHAR_MAX,
    .int_n_sep_by_space = CHAR_MAX,
    .int_p_sign_posn = CHAR_MAX,
    .int_n_sign_posn = CHAR_MAX
};
static struct lconv *TITAN_GUEST_ABI guest_localeconv(void) {
    return &g_c_localeconv;
}
static size_t TITAN_GUEST_ABI guest_ctype_get_mb_cur_max(void) {
    return current_mb_cur_max();
}

static int TITAN_GUEST_ABI guest_iswalpha_l(wint_t wc, TitanGuestLocale *locale) {
    locale_t host = host_locale_for_guest(locale);
    return host ? iswalpha_l(wc, host) : iswalpha(wc);
}
static int TITAN_GUEST_ABI guest_iswblank_l(wint_t wc, TitanGuestLocale *locale) {
    locale_t host = host_locale_for_guest(locale);
    return host ? iswblank_l(wc, host) : iswblank(wc);
}
static int TITAN_GUEST_ABI guest_iswcntrl_l(wint_t wc, TitanGuestLocale *locale) {
    locale_t host = host_locale_for_guest(locale);
    return host ? iswcntrl_l(wc, host) : iswcntrl(wc);
}
static int TITAN_GUEST_ABI guest_iswdigit_l(wint_t wc, TitanGuestLocale *locale) {
    locale_t host = host_locale_for_guest(locale);
    return host ? iswdigit_l(wc, host) : iswdigit(wc);
}
static int TITAN_GUEST_ABI guest_iswlower_l(wint_t wc, TitanGuestLocale *locale) {
    locale_t host = host_locale_for_guest(locale);
    return host ? iswlower_l(wc, host) : iswlower(wc);
}
static int TITAN_GUEST_ABI guest_iswprint_l(wint_t wc, TitanGuestLocale *locale) {
    locale_t host = host_locale_for_guest(locale);
    return host ? iswprint_l(wc, host) : iswprint(wc);
}
static int TITAN_GUEST_ABI guest_iswpunct_l(wint_t wc, TitanGuestLocale *locale) {
    locale_t host = host_locale_for_guest(locale);
    return host ? iswpunct_l(wc, host) : iswpunct(wc);
}
static int TITAN_GUEST_ABI guest_iswspace_l(wint_t wc, TitanGuestLocale *locale) {
    locale_t host = host_locale_for_guest(locale);
    return host ? iswspace_l(wc, host) : iswspace(wc);
}
static int TITAN_GUEST_ABI guest_iswupper_l(wint_t wc, TitanGuestLocale *locale) {
    locale_t host = host_locale_for_guest(locale);
    return host ? iswupper_l(wc, host) : iswupper(wc);
}
static int TITAN_GUEST_ABI guest_iswxdigit_l(wint_t wc, TitanGuestLocale *locale) {
    locale_t host = host_locale_for_guest(locale);
    return host ? iswxdigit_l(wc, host) : iswxdigit(wc);
}
static wint_t TITAN_GUEST_ABI guest_towlower_l(wint_t wc, TitanGuestLocale *locale) {
    locale_t host = host_locale_for_guest(locale);
    return host ? towlower_l(wc, host) : towlower(wc);
}
static wint_t TITAN_GUEST_ABI guest_towupper_l(wint_t wc, TitanGuestLocale *locale) {
    locale_t host = host_locale_for_guest(locale);
    return host ? towupper_l(wc, host) : towupper(wc);
}

static size_t TITAN_GUEST_ABI guest_mbrtowc(wchar_t *out, const char *s,
                                             size_t n, TitanBionicMbState *state) {
    return guest_mbrtowc_impl(out, s, n, state);
}
static size_t TITAN_GUEST_ABI guest_mbrlen(const char *s, size_t n,
                                            TitanBionicMbState *state) {
    return guest_mbrtowc_impl(NULL, s, n, state);
}
static size_t TITAN_GUEST_ABI guest_mbsnrtowcs(wchar_t *dst, const char **src,
                                                size_t nmc, size_t len,
                                                TitanBionicMbState *state) {
    if (!state) state = &g_private_mbsrtowcs_state;
    if (!src || !*src) { errno = EINVAL; return TITAN_BIONIC_MB_ERR_ILLEGAL; }
    if (nmc > 0 && state_bytes_so_far(state) > 0 && (uint8_t)(*src)[0] < 0x80u)
        return state_reset_illegal(state, EILSEQ);

    size_t i, out, consumed;
    if (!dst) {
        for (i = out = 0; i < nmc; i += consumed, ++out) {
            if ((uint8_t)(*src)[i] < 0x80u) {
                if ((*src)[i] == '\0') return state_reset_return(state, out);
                consumed = 1u;
            } else {
                consumed = guest_mbrtowc_impl(NULL, *src + i, nmc - i, state);
                if (consumed == TITAN_BIONIC_MB_ERR_ILLEGAL)
                    return state_reset_illegal(state, EILSEQ);
                if (consumed == TITAN_BIONIC_MB_ERR_INCOMPLETE)
                    return state_reset_illegal(state, EILSEQ);
                if (consumed == 0) return state_reset_return(state, out);
            }
        }
        return state_reset_return(state, out);
    }

    for (i = out = 0; i < nmc && out < len; i += consumed, ++out) {
        if ((uint8_t)(*src)[i] < 0x80u) {
            dst[out] = (wchar_t)(uint8_t)(*src)[i];
            consumed = 1u;
            if ((*src)[i] == '\0') {
                *src = NULL;
                return state_reset_return(state, out);
            }
        } else {
            consumed = guest_mbrtowc_impl(dst + out, *src + i, nmc - i, state);
            if (consumed == TITAN_BIONIC_MB_ERR_ILLEGAL) {
                *src += i;
                return state_reset_illegal(state, EILSEQ);
            }
            if (consumed == TITAN_BIONIC_MB_ERR_INCOMPLETE) {
                *src += nmc;
                return state_reset_illegal(state, EILSEQ);
            }
            if (consumed == 0) {
                *src = NULL;
                return state_reset_return(state, out);
            }
        }
    }
    *src += i;
    return state_reset_return(state, out);
}
static size_t TITAN_GUEST_ABI guest_mbsrtowcs(wchar_t *dst, const char **src,
                                               size_t len, TitanBionicMbState *state) {
    return guest_mbsnrtowcs(dst, src, SIZE_MAX, len, state);
}
static int TITAN_GUEST_ABI guest_mbtowc(wchar_t *out, const char *s, size_t n) {
    static __thread TitanBionicMbState state;
    if (!s) { memset(&state, 0, sizeof(state)); return 0; }
    size_t result = guest_mbrtowc_impl(out, s, n, &state);
    if (result == TITAN_BIONIC_MB_ERR_ILLEGAL ||
        result == TITAN_BIONIC_MB_ERR_INCOMPLETE) return -1;
    return (int)result;
}
static size_t TITAN_GUEST_ABI guest_wcrtomb(char *s, wchar_t wc,
                                             TitanBionicMbState *state) {
    return guest_wcrtomb_impl(s, wc, state);
}
static size_t TITAN_GUEST_ABI guest_wcsnrtombs(char *dst, const wchar_t **src,
                                                size_t nwc, size_t len,
                                                TitanBionicMbState *state) {
    if (!state) state = &g_private_wcsnrtombs_state;
    if (!src || !*src) { errno = EINVAL; return TITAN_BIONIC_MB_ERR_ILLEGAL; }
    if (!state_is_initial(state)) return state_reset_illegal(state, EILSEQ);
    char temporary[TITAN_BIONIC_MB_LEN_MAX];
    size_t i, out, count;
    if (!dst) {
        for (i = out = 0; i < nwc; ++i, out += count) {
            wchar_t wc = (*src)[i];
            if ((uint32_t)wc < 0x80u) {
                if (wc == L'\0') return out;
                count = 1u;
            } else {
                count = guest_wcrtomb_impl(temporary, wc, state);
                if (count == TITAN_BIONIC_MB_ERR_ILLEGAL) return count;
            }
        }
        return out;
    }

    for (i = out = 0; i < nwc && out < len; ++i, out += count) {
        wchar_t wc = (*src)[i];
        if ((uint32_t)wc < 0x80u) {
            dst[out] = (char)wc;
            if (wc == L'\0') { *src = NULL; return out; }
            count = 1u;
        } else if (len - out >= sizeof(temporary)) {
            count = guest_wcrtomb_impl(dst + out, wc, state);
            if (count == TITAN_BIONIC_MB_ERR_ILLEGAL) {
                *src += i;
                return count;
            }
        } else {
            count = guest_wcrtomb_impl(temporary, wc, state);
            if (count == TITAN_BIONIC_MB_ERR_ILLEGAL) {
                *src += i;
                return count;
            }
            if (count > len - out) break;
            memcpy(dst + out, temporary, count);
        }
    }
    *src += i;
    return out;
}

static wint_t TITAN_GUEST_ABI guest_btowc(int character) {
    if (character == EOF || character < 0 || character > UCHAR_MAX || character >= 0x80)
        return WEOF;
    return (wint_t)character;
}
static int TITAN_GUEST_ABI guest_wctob(wint_t wc) {
    if (wc > 0x7fu) return EOF;
    return (int)wc;
}
static int TITAN_GUEST_ABI guest_mbsinit(const TitanBionicMbState *state) {
    return !state || state_is_initial(state);
}
static size_t TITAN_GUEST_ABI guest_wcslen(const wchar_t *s) {
    return wcslen(s);
}
static int TITAN_GUEST_ABI guest_wmemcmp(const wchar_t *a, const wchar_t *b, size_t n) {
    return wmemcmp(a, b, n);
}

static int TITAN_GUEST_ABI guest_strcoll_l(const char *a, const char *b,
                                            TitanGuestLocale *locale) {
    locale_t host = host_locale_for_guest(locale); return host ? strcoll_l(a, b, host) : strcoll(a, b);
}
static size_t TITAN_GUEST_ABI guest_strftime_l(char *dst, size_t size,
                                                const char *format,
                                                const struct tm *time_value,
                                                TitanGuestLocale *locale) {
    locale_t host = host_locale_for_guest(locale); return host ? strftime_l(dst, size, format, time_value, host) : strftime(dst, size, format, time_value);
}
static long double TITAN_GUEST_ABI guest_strtold_l(const char *s, char **end,
                                                    TitanGuestLocale *locale) {
    locale_t host = host_locale_for_guest(locale); return host ? strtold_l(s, end, host) : strtold(s, end);
}
static long long TITAN_GUEST_ABI guest_strtoll_l(const char *s, char **end,
                                                  int base, TitanGuestLocale *locale) {
    locale_t host = host_locale_for_guest(locale); return host ? strtoll_l(s, end, base, host) : strtoll(s, end, base);
}
static unsigned long long TITAN_GUEST_ABI guest_strtoull_l(const char *s, char **end,
                                                            int base, TitanGuestLocale *locale) {
    locale_t host = host_locale_for_guest(locale); return host ? strtoull_l(s, end, base, host) : strtoull(s, end, base);
}
static size_t TITAN_GUEST_ABI guest_strxfrm_l(char *dst, const char *src,
                                               size_t n, TitanGuestLocale *locale) {
    locale_t host = host_locale_for_guest(locale); return host ? strxfrm_l(dst, src, n, host) : strxfrm(dst, src, n);
}
static int TITAN_GUEST_ABI guest_wcscoll_l(const wchar_t *a, const wchar_t *b,
                                            TitanGuestLocale *locale) {
    locale_t host = host_locale_for_guest(locale); return host ? wcscoll_l(a, b, host) : wcscoll(a, b);
}
static size_t TITAN_GUEST_ABI guest_wcsxfrm_l(wchar_t *dst, const wchar_t *src,
                                               size_t n, TitanGuestLocale *locale) {
    locale_t host = host_locale_for_guest(locale); return host ? wcsxfrm_l(dst, src, n, host) : wcsxfrm(dst, src, n);
}
static double TITAN_GUEST_ABI guest_wcstod(const wchar_t *s, wchar_t **end) {
    return wcstod(s, end);
}
static float TITAN_GUEST_ABI guest_wcstof(const wchar_t *s, wchar_t **end) {
    return wcstof(s, end);
}
static long TITAN_GUEST_ABI guest_wcstol(const wchar_t *s, wchar_t **end, int base) {
    return wcstol(s, end, base);
}
static long double TITAN_GUEST_ABI guest_wcstold(const wchar_t *s, wchar_t **end) {
    return wcstold(s, end);
}
static long long TITAN_GUEST_ABI guest_wcstoll(const wchar_t *s, wchar_t **end, int base) {
    return wcstoll(s, end, base);
}
static unsigned long TITAN_GUEST_ABI guest_wcstoul(const wchar_t *s, wchar_t **end, int base) {
    return wcstoul(s, end, base);
}
static unsigned long long TITAN_GUEST_ABI guest_wcstoull(const wchar_t *s, wchar_t **end, int base) {
    return wcstoull(s, end, base);
}

size_t titan_guest_locale_append_symbols(DynLibFunction *symbols,
                                         size_t capacity,
                                         size_t current_count) {
    static const size_t required = 45u;
    if (!symbols || current_count > capacity || capacity - current_count < required)
        return 0;
    DynLibFunction entries[45] = {
        {(char *)"setlocale", (uintptr_t)&guest_setlocale},
        {(char *)"newlocale", (uintptr_t)&guest_newlocale},
        {(char *)"freelocale", (uintptr_t)&guest_freelocale},
        {(char *)"uselocale", (uintptr_t)&guest_uselocale},
        {(char *)"localeconv", (uintptr_t)&guest_localeconv},
        {(char *)"__ctype_get_mb_cur_max", (uintptr_t)&guest_ctype_get_mb_cur_max},
        {(char *)"iswalpha_l", (uintptr_t)&guest_iswalpha_l},
        {(char *)"iswblank_l", (uintptr_t)&guest_iswblank_l},
        {(char *)"iswcntrl_l", (uintptr_t)&guest_iswcntrl_l},
        {(char *)"iswdigit_l", (uintptr_t)&guest_iswdigit_l},
        {(char *)"iswlower_l", (uintptr_t)&guest_iswlower_l},
        {(char *)"iswprint_l", (uintptr_t)&guest_iswprint_l},
        {(char *)"iswpunct_l", (uintptr_t)&guest_iswpunct_l},
        {(char *)"iswspace_l", (uintptr_t)&guest_iswspace_l},
        {(char *)"iswupper_l", (uintptr_t)&guest_iswupper_l},
        {(char *)"iswxdigit_l", (uintptr_t)&guest_iswxdigit_l},
        {(char *)"mbrlen", (uintptr_t)&guest_mbrlen},
        {(char *)"mbrtowc", (uintptr_t)&guest_mbrtowc},
        {(char *)"mbsnrtowcs", (uintptr_t)&guest_mbsnrtowcs},
        {(char *)"mbsrtowcs", (uintptr_t)&guest_mbsrtowcs},
        {(char *)"mbtowc", (uintptr_t)&guest_mbtowc},
        {(char *)"strcoll_l", (uintptr_t)&guest_strcoll_l},
        {(char *)"strftime_l", (uintptr_t)&guest_strftime_l},
        {(char *)"strtold_l", (uintptr_t)&guest_strtold_l},
        {(char *)"strtoll_l", (uintptr_t)&guest_strtoll_l},
        {(char *)"strtoull_l", (uintptr_t)&guest_strtoull_l},
        {(char *)"strxfrm_l", (uintptr_t)&guest_strxfrm_l},
        {(char *)"towlower_l", (uintptr_t)&guest_towlower_l},
        {(char *)"towupper_l", (uintptr_t)&guest_towupper_l},
        {(char *)"wcrtomb", (uintptr_t)&guest_wcrtomb},
        {(char *)"wcscoll_l", (uintptr_t)&guest_wcscoll_l},
        {(char *)"wcslen", (uintptr_t)&guest_wcslen},
        {(char *)"wcsnrtombs", (uintptr_t)&guest_wcsnrtombs},
        {(char *)"wcstod", (uintptr_t)&guest_wcstod},
        {(char *)"wcstof", (uintptr_t)&guest_wcstof},
        {(char *)"wcstol", (uintptr_t)&guest_wcstol},
        {(char *)"wcstold", (uintptr_t)&guest_wcstold},
        {(char *)"wcstoll", (uintptr_t)&guest_wcstoll},
        {(char *)"wcstoul", (uintptr_t)&guest_wcstoul},
        {(char *)"wcstoull", (uintptr_t)&guest_wcstoull},
        {(char *)"wcsxfrm_l", (uintptr_t)&guest_wcsxfrm_l},
        {(char *)"wctob", (uintptr_t)&guest_wctob},
        {(char *)"wmemcmp", (uintptr_t)&guest_wmemcmp},
        {(char *)"btowc", (uintptr_t)&guest_btowc},
        {(char *)"mbsinit", (uintptr_t)&guest_mbsinit}
    };
    memcpy(symbols + current_count, entries, sizeof(entries));
    return required;
}
