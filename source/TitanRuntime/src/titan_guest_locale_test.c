#define _GNU_SOURCE
#include "titan_guest_locale.h"
#include "titan_abi_bridge.h"

#include <errno.h>
#include <locale.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <wchar.h>
#include <wctype.h>

#define TEST_BIONIC_LC_ALL_MASK 0x1fbf

typedef struct TestGuestLocale { size_t mb_cur_max; } TestGuestLocale;
typedef struct TestMbState { unsigned char seq[4]; } TestMbState;
typedef char *(TITAN_GUEST_ABI *GuestSetlocale)(int, const char *);
typedef TestGuestLocale *(TITAN_GUEST_ABI *GuestNewlocale)(int, const char *, TestGuestLocale *);
typedef void (TITAN_GUEST_ABI *GuestFreelocale)(TestGuestLocale *);
typedef TestGuestLocale *(TITAN_GUEST_ABI *GuestUselocale)(TestGuestLocale *);
typedef struct lconv *(TITAN_GUEST_ABI *GuestLocaleconv)(void);
typedef size_t (TITAN_GUEST_ABI *GuestSizeFn)(void);
typedef size_t (TITAN_GUEST_ABI *GuestMbrtowc)(wchar_t *, const char *, size_t, TestMbState *);
typedef size_t (TITAN_GUEST_ABI *GuestMbrlen)(const char *, size_t, TestMbState *);
typedef size_t (TITAN_GUEST_ABI *GuestWcrtomb)(char *, wchar_t, TestMbState *);
typedef size_t (TITAN_GUEST_ABI *GuestMbsrtowcs)(wchar_t *, const char **, size_t, TestMbState *);
typedef size_t (TITAN_GUEST_ABI *GuestMbsnrtowcs)(wchar_t *, const char **, size_t, size_t, TestMbState *);
typedef size_t (TITAN_GUEST_ABI *GuestWcsnrtombs)(char *, const wchar_t **, size_t, size_t, TestMbState *);
typedef int (TITAN_GUEST_ABI *GuestMbtowc)(wchar_t *, const char *, size_t);
typedef int (TITAN_GUEST_ABI *GuestMbsinit)(const TestMbState *);
typedef wint_t (TITAN_GUEST_ABI *GuestBtowc)(int);
typedef int (TITAN_GUEST_ABI *GuestWctob)(wint_t);
typedef int (TITAN_GUEST_ABI *GuestIswFn)(wint_t, TestGuestLocale *);
typedef wint_t (TITAN_GUEST_ABI *GuestTowFn)(wint_t, TestGuestLocale *);
typedef int (TITAN_GUEST_ABI *GuestStrcollL)(const char *, const char *, TestGuestLocale *);
typedef size_t (TITAN_GUEST_ABI *GuestStrxfrmL)(char *, const char *, size_t, TestGuestLocale *);
typedef size_t (TITAN_GUEST_ABI *GuestStrftimeL)(char *, size_t, const char *, const struct tm *, TestGuestLocale *);
typedef long double (TITAN_GUEST_ABI *GuestStrtoldL)(const char *, char **, TestGuestLocale *);
typedef long long (TITAN_GUEST_ABI *GuestStrtollL)(const char *, char **, int, TestGuestLocale *);
typedef unsigned long long (TITAN_GUEST_ABI *GuestStrtoullL)(const char *, char **, int, TestGuestLocale *);
typedef int (TITAN_GUEST_ABI *GuestWcscollL)(const wchar_t *, const wchar_t *, TestGuestLocale *);
typedef size_t (TITAN_GUEST_ABI *GuestWcsxfrmL)(wchar_t *, const wchar_t *, size_t, TestGuestLocale *);
typedef size_t (TITAN_GUEST_ABI *GuestWcslen)(const wchar_t *);
typedef int (TITAN_GUEST_ABI *GuestWmemcmp)(const wchar_t *, const wchar_t *, size_t);
typedef double (TITAN_GUEST_ABI *GuestWcstod)(const wchar_t *, wchar_t **);
typedef float (TITAN_GUEST_ABI *GuestWcstof)(const wchar_t *, wchar_t **);
typedef long (TITAN_GUEST_ABI *GuestWcstol)(const wchar_t *, wchar_t **, int);
typedef long double (TITAN_GUEST_ABI *GuestWcstold)(const wchar_t *, wchar_t **);
typedef long long (TITAN_GUEST_ABI *GuestWcstoll)(const wchar_t *, wchar_t **, int);
typedef unsigned long (TITAN_GUEST_ABI *GuestWcstoul)(const wchar_t *, wchar_t **, int);
typedef unsigned long long (TITAN_GUEST_ABI *GuestWcstoull)(const wchar_t *, wchar_t **, int);

static DynLibFunction *find_symbol(DynLibFunction *table, size_t count, const char *name) {
    for (size_t i = 0; i < count; ++i)
        if (table[i].symbol && strcmp(table[i].symbol, name) == 0) return &table[i];
    return NULL;
}

int main(void) {
    DynLibFunction table[45] = {{0}};
    if (titan_guest_locale_append_symbols(table, 45u, 0u) != 45u) return 1;
#define FN(name, type) ((type)find_symbol(table, 45u, name)->func)
    GuestSetlocale setlocale_guest = FN("setlocale", GuestSetlocale);
    GuestNewlocale newlocale_guest = FN("newlocale", GuestNewlocale);
    GuestFreelocale freelocale_guest = FN("freelocale", GuestFreelocale);
    GuestUselocale uselocale_guest = FN("uselocale", GuestUselocale);
    GuestLocaleconv localeconv_guest = FN("localeconv", GuestLocaleconv);
    GuestSizeFn mb_cur_max_guest = FN("__ctype_get_mb_cur_max", GuestSizeFn);
    GuestMbrtowc mbrtowc_guest = FN("mbrtowc", GuestMbrtowc);
    GuestMbrlen mbrlen_guest = FN("mbrlen", GuestMbrlen);
    GuestWcrtomb wcrtomb_guest = FN("wcrtomb", GuestWcrtomb);
    GuestMbsrtowcs mbsrtowcs_guest = FN("mbsrtowcs", GuestMbsrtowcs);
    GuestMbsnrtowcs mbsnrtowcs_guest = FN("mbsnrtowcs", GuestMbsnrtowcs);
    GuestWcsnrtombs wcsnrtombs_guest = FN("wcsnrtombs", GuestWcsnrtombs);
    GuestMbtowc mbtowc_guest = FN("mbtowc", GuestMbtowc);
    GuestMbsinit mbsinit_guest = FN("mbsinit", GuestMbsinit);
    GuestBtowc btowc_guest = FN("btowc", GuestBtowc);
    GuestWctob wctob_guest = FN("wctob", GuestWctob);
    GuestIswFn iswalpha_guest = FN("iswalpha_l", GuestIswFn);
    GuestIswFn iswblank_guest = FN("iswblank_l", GuestIswFn);
    GuestIswFn iswcntrl_guest = FN("iswcntrl_l", GuestIswFn);
    GuestIswFn iswdigit_guest = FN("iswdigit_l", GuestIswFn);
    GuestIswFn iswlower_guest = FN("iswlower_l", GuestIswFn);
    GuestIswFn iswprint_guest = FN("iswprint_l", GuestIswFn);
    GuestIswFn iswpunct_guest = FN("iswpunct_l", GuestIswFn);
    GuestIswFn iswspace_guest = FN("iswspace_l", GuestIswFn);
    GuestIswFn iswupper_guest = FN("iswupper_l", GuestIswFn);
    GuestIswFn iswxdigit_guest = FN("iswxdigit_l", GuestIswFn);
    GuestTowFn towlower_guest = FN("towlower_l", GuestTowFn);
    GuestTowFn towupper_guest = FN("towupper_l", GuestTowFn);
    GuestStrcollL strcoll_guest = FN("strcoll_l", GuestStrcollL);
    GuestStrxfrmL strxfrm_guest = FN("strxfrm_l", GuestStrxfrmL);
    GuestStrftimeL strftime_guest = FN("strftime_l", GuestStrftimeL);
    GuestStrtoldL strtold_guest = FN("strtold_l", GuestStrtoldL);
    GuestStrtollL strtoll_guest = FN("strtoll_l", GuestStrtollL);
    GuestStrtoullL strtoull_guest = FN("strtoull_l", GuestStrtoullL);
    GuestWcscollL wcscoll_guest = FN("wcscoll_l", GuestWcscollL);
    GuestWcsxfrmL wcsxfrm_guest = FN("wcsxfrm_l", GuestWcsxfrmL);
    GuestWcslen wcslen_guest = FN("wcslen", GuestWcslen);
    GuestWmemcmp wmemcmp_guest = FN("wmemcmp", GuestWmemcmp);
    GuestWcstod wcstod_guest = FN("wcstod", GuestWcstod);
    GuestWcstof wcstof_guest = FN("wcstof", GuestWcstof);
    GuestWcstol wcstol_guest = FN("wcstol", GuestWcstol);
    GuestWcstold wcstold_guest = FN("wcstold", GuestWcstold);
    GuestWcstoll wcstoll_guest = FN("wcstoll", GuestWcstoll);
    GuestWcstoul wcstoul_guest = FN("wcstoul", GuestWcstoul);
    GuestWcstoull wcstoull_guest = FN("wcstoull", GuestWcstoull);
#undef FN

    if (!setlocale_guest(LC_CTYPE, "C.UTF-8") || mb_cur_max_guest() != 4u) return 2;
    TestGuestLocale *locale = newlocale_guest(TEST_BIONIC_LC_ALL_MASK, "C.UTF-8", NULL);
    if (!locale || locale->mb_cur_max != 4u) return 3;
    TestGuestLocale *old = uselocale_guest(locale);
    if (old != (TestGuestLocale *)(intptr_t)-1 || mb_cur_max_guest() != 4u) return 4;
    if (uselocale_guest(old) != locale) return 5;

    TestMbState state = {{0,0,0,0}};
    wchar_t wc = 0;
    if (mbrtowc_guest(&wc, "\xe2", 1u, &state) != (size_t)-2 ||
        mbsinit_guest(&state)) return 6;
    if (mbrtowc_guest(&wc, "\x82", 1u, &state) != (size_t)-2) return 7;
    if (mbrtowc_guest(&wc, "\xac", 1u, &state) != 1u ||
        wc != (wchar_t)0x20acu || !mbsinit_guest(&state)) return 8;
    errno = 0;
    if (mbrtowc_guest(&wc, "\xc0\x80", 2u, &state) != (size_t)-1 ||
        errno != EILSEQ) return 9;

    char encoded[8] = {0};
    if (wcrtomb_guest(encoded, (wchar_t)0x20acu, &state) != 3u ||
        memcmp(encoded, "\xe2\x82\xac", 3u) != 0) return 10;
    if (mbrlen_guest("A", 1u, &state) != 1u ||
        mbtowc_guest(&wc, "\xe2\x82\xac", 3u) != 3 || wc != (wchar_t)0x20acu)
        return 11;
    if (btowc_guest('A') != (wint_t)'A' || btowc_guest(0xc2) != WEOF ||
        wctob_guest((wint_t)0x20acu) != EOF) return 12;

    const char bounded_input[] = "ok";
    const char *bounded_source = bounded_input;
    wchar_t bounded_wide[4] = {0};
    state = (TestMbState){{0,0,0,0}};
    if (mbsnrtowcs_guest(bounded_wide, &bounded_source, sizeof(bounded_input),
                         4u, &state) != 2u || bounded_source != NULL ||
        bounded_wide[0] != L'o' || bounded_wide[1] != L'k') return 30;

    const char *source = "hi\xe2\x82\xac";
    wchar_t wide[8] = {0};
    state = (TestMbState){{0,0,0,0}};
    if (mbsrtowcs_guest(wide, &source, 8u, &state) != 3u || source != NULL ||
        wide[0] != L'h' || wide[1] != L'i' || wide[2] != (wchar_t)0x20acu)
        return 13;
    const char *limited_source = "A\\xe2\\x82\\xacZ";
    wchar_t limited_wide[4] = {0};
    state = (TestMbState){{0,0,0,0}};
    if (mbsnrtowcs_guest(limited_wide, &limited_source, 4u, 4u, &state) != 2u ||
        limited_source == NULL || *limited_source != 'Z' ||
        limited_wide[0] != L'A' || limited_wide[1] != (wchar_t)0x20acu)
        return 14;

    const wchar_t *wide_source = wide;
    char roundtrip[16] = {0};
    state = (TestMbState){{0,0,0,0}};
    if (wcsnrtombs_guest(roundtrip, &wide_source, 4u, sizeof(roundtrip), &state) != 5u ||
        wide_source != NULL || memcmp(roundtrip, "hi\xe2\x82\xac", 5u) != 0)
        return 14;

    if (!iswalpha_guest(L'A', locale) || !iswblank_guest(L' ', locale) ||
        !iswcntrl_guest(L'\n', locale) || !iswdigit_guest(L'7', locale) ||
        !iswlower_guest(L'a', locale) || !iswprint_guest(L'A', locale) ||
        !iswpunct_guest(L'!', locale) || !iswspace_guest(L' ', locale) ||
        !iswupper_guest(L'A', locale) || !iswxdigit_guest(L'f', locale) ||
        towlower_guest(L'A', locale) != L'a' || towupper_guest(L'a', locale) != L'A')
        return 15;
    if (strcoll_guest("a", "b", locale) >= 0 ||
        strxfrm_guest(encoded, "abc", sizeof(encoded), locale) != 3u ||
        wcscoll_guest(L"a", L"b", locale) >= 0 ||
        wcsxfrm_guest(wide, L"abc", 8u, locale) != 3u ||
        wcslen_guest(L"abc") != 3u || wmemcmp_guest(L"abc", L"abd", 3u) >= 0)
        return 16;

    char *end = NULL;
    if (strtold_guest("12.5", &end, locale) != 12.5L || !end || *end != '\0' ||
        strtoll_guest("42", &end, 10, locale) != 42 ||
        strtoull_guest("43", &end, 10, locale) != 43u) return 17;
    if (wcstod_guest(L"1.5", NULL) != 1.5 ||
        wcstof_guest(L"2.5", NULL) != 2.5f ||
        wcstol_guest(L"12", NULL, 10) != 12 ||
        wcstold_guest(L"3.5", NULL) != 3.5L ||
        wcstoll_guest(L"13", NULL, 10) != 13 ||
        wcstoul_guest(L"14", NULL, 10) != 14u ||
        wcstoull_guest(L"15", NULL, 10) != 15u) return 18;

    struct lconv *lc = localeconv_guest();
    if (!lc || strcmp(lc->decimal_point, ".") != 0) return 19;
    struct tm tm_value = {0};
    tm_value.tm_year = 124; tm_value.tm_mon = 0; tm_value.tm_mday = 2;
    char date[16] = {0};
    if (strftime_guest(date, sizeof(date), "%Y", &tm_value, locale) != 4u ||
        strcmp(date, "2024") != 0) return 20;

    freelocale_guest(locale);
    if (!setlocale_guest(LC_CTYPE, "C") || mb_cur_max_guest() != 1u) return 21;
    errno = 0;
    if (mbrtowc_guest(&wc, "\xc2\xa3", 2u, &state) != (size_t)-1 ||
        errno != EILSEQ) return 22;
    errno = 0;
    if (wcrtomb_guest(encoded, (wchar_t)0x20acu, &state) != (size_t)-1 ||
        errno != EILSEQ) return 23;
    if (newlocale_guest(TEST_BIONIC_LC_ALL_MASK, "xx_YY", NULL) != NULL) return 24;
    puts("Titan Bionic locale/UTF-8 provider test: PASS");
    return 0;
}
