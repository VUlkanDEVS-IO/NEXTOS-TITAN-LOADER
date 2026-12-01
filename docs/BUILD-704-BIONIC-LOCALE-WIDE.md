# Build 704 — Bionic locale, multibyte conversion and wide stdio

Date: 2026-12-01  
CI, ARMHF/QEMU and final package validation: passed in [Actions run 46771467443](https://github.com/VUlkanDEVS-IO/NEXTOS-TITAN-LOADER/actions/runs/46771467443).

## Implemented

The provider table adds 44 locale/multibyte exports and four wide-character FILE exports. The existing base \`__ctype_get_mb_cur_max\` entry is retained and now reads Titan's Bionic locale state; it is not duplicated.

Locale API:
- \`setlocale\`, \`newlocale\`, \`freelocale\`, \`uselocale\`, \`localeconv\`.
- Wide classification and case conversion: \`iswalpha_l\`, \`iswblank_l\`, \`iswcntrl_l\`, \`iswdigit_l\`, \`iswlower_l\`, \`iswprint_l\`, \`iswpunct_l\`, \`iswspace_l\`, \`iswupper_l\`, \`iswxdigit_l\`, \`towlower_l\`, \`towupper_l\`.
- Locale-aware wrappers: \`strcoll_l\`, \`strxfrm_l\`, \`strftime_l\`, \`strtold_l\`, \`strtoll_l\`, \`strtoull_l\`, \`wcscoll_l\`, \`wcsxfrm_l\`.

Multibyte/wide APIs:
- \`mbrlen\`, \`mbrtowc\`, \`mbsnrtowcs\`, \`mbsrtowcs\`, \`mbtowc\`, \`wcrtomb\`, \`wcsnrtombs\`, \`mbsinit\`, \`btowc\`, \`wctob\`.
- \`wcslen\`, \`wmemcmp\`, \`wcstod\`, \`wcstof\`, \`wcstol\`, \`wcstold\`, \`wcstoll\`, \`wcstoul\`, \`wcstoull\`.
- FILE wide I/O: \`fgetwc\`, \`fputwc\`, \`getwc\`, \`ungetwc\`. Wide pushback is encoded as UTF-8 bytes in the private stream extension so byte-oriented reads can consume it correctly too.

## ABI and supported locale behavior

- Bionic ARM32 \`locale_t\` object: one 32-bit \`size_t\` field (\`mb_cur_max\`).
- Bionic ARM32 \`mbstate_t\`: exactly four bytes, using the four-byte sequence state representation.
- Bionic ARM32 \`struct lconv\`: 56 bytes; compile-time assertions validate the international fields' offsets against the ARMHF target.
- The supported locale names are Bionic's \`C\`, \`POSIX\` and \`C.UTF-8\` (empty locale name selects UTF-8). Unsupported names fail rather than silently claiming compatibility.
- Guest locale objects are not passed as host GLIBC \`locale_t\` objects. Host locale objects are mapped internally for wide-character classification; guest locale state remains Bionic-layout.
- UTF-8 conversion validates continuation bytes, overlong encodings, surrogate code points and Bionic's invalid terminal code points. Incomplete sequences preserve the four-byte guest state.
- \`__ctype_get_mb_cur_max\` in the shared base table now reads the current Titan locale (global or thread-local).

## Validation

- Host locale tests passed: locale creation/query/switch/free, full Bionic \`LC_ALL_MASK\`, multibyte partial sequences, invalid UTF-8, bounded and unbounded conversions, wide classification, case conversion, numeric parsing, collation/transform and \`strftime_l\`.
- Host stdio tests passed for UTF-8 \`fputwc\`, \`fgetwc\`, \`getwc\` and \`ungetwc\`.
- ARMHF compile-time assertions passed for \`locale_t\`, \`mbstate_t\`, \`struct lconv\` and the existing Bionic FILE ABI.
- ARMHF/QEMU locale and wide-stdio tests passed.
- Native loader provider test passed with 537 unique exports.
- SDL screenshots, DarkLauncher ZIP assembly and SD-package validation passed.

Artifact \`darklauncher-r36s-armhf\`: ID \`15552532116\`, 164,741 bytes. Screenshot artifact ID \`15552467293\`. Both expire 2027-03-01.

## Updated official APK import audit

The 14-library ARM32 audit was rerun against 537 provider names after removing peer-library exports first:

| Metric | Result |
|---|---:|
| ELF import occurrences | 2,022 |
| Peer-resolved occurrences | 520 |
| Provider name matches after peer resolution | 1,175 |
| Unmatched occurrences | 327 |
| Unique import names | 1,092 |
| Unmatched unique names | 236 |

The exact per-library report is archived at [build704-provider-coverage.json](audits/build704-provider-coverage.json). This is a name-only static comparison: it does not prove symbol-version, ABI, type, semantic, relocation or runtime compatibility.

Largest remaining groups are \`libflutter.so\` (181 unmatched), \`libg.so\` (40), \`libsupercell_clashroyale.so\` (38), \`libsentry.so\` (28) and \`libc++_shared.so\` (22). The unresolved set is now dominated by EGL/GLES, ANativeWindow/AndroidBitmap, process/time/signal APIs, OpenSSL memory hooks and Zstandard trace hooks. \`popen/pclose\` and \`fscanf\` also remain unresolved.

## Still not complete

This build does not provide ART, DEX execution, Android Framework/Binder services, a real EGL/GLES surface, Mali GPU acceleration, full Android process services, FMOD integration or physical R36S game execution. The official 14 ELF files have not yet been loaded and relocated as a complete app. DarkLauncher still blocks Launch.

Next: Build 705 — imported Bionic process, time and signal APIs, implemented only where real host/sandbox semantics can be provided.
