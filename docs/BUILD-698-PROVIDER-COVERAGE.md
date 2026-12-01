# Build 698 — fresh ARM32 provider coverage audit

Date: 2026-12-01  
Input: official `clash-royale-160402017.xapk`, split `config.armeabi_v7a.apk`  
Runtime export source: Build 697 ARMHF/QEMU-generated `titan-platform-symbols-arm32.txt` (422 unique names).

## Method

The 14 ARM32 ELF shared libraries were re-audited directly from the supplied XAPK split using `scripts/audit-native-libs.py`. The auditor now preserves both the unique undefined-symbol list and the full undefined-symbol occurrence list.

`scripts/compare-native-provider-coverage.py` then performs a two-stage static comparison:
1. Remove imports that can be resolved by exports from the other native libraries bundled in the same APK split.
2. Compare the remaining imports against the actual 422-name Build 697 Titan provider table.

The comparison is deliberately name-only. It does not prove symbol-version compatibility, ABI/layout compatibility, correct function semantics, relocation success, constructors, JNI registration, or runtime execution. Version requirements must still be checked by the version-aware linker/audit path.

## Aggregate results

| Metric | Result |
|---|---:|
| ARM32 shared libraries | 14 |
| Undefined import occurrences | 2,022 |
| Unique imported names across the split | 1,092 |
| Peer-library resolved occurrences | 520 |
| Build 697 provider name matches after peer resolution | 902 |
| Still unmatched occurrences | 600 |
| Still unmatched unique names | 346 |
| Build 697 provider exports | 422 |

The 902 provider matches are static name matches only, not a claim that those imports are safely callable yet.

## Per-library results

| Library | Undefined occurrences | Peer resolved | Provider name matches | Still unmatched |
|---|---:|---:|---:|---:|
| `libQuagoTool.so` | 7 | 0 | 5 | 2 |
| `libandroidx.graphics.path.so` | 8 | 0 | 7 | 1 |
| `libapp.so` | 0 | 0 | 0 | 0 |
| `libc++_shared.so` | 161 | 0 | 74 | 87 |
| `libdatastore_shared_counter.so` | 8 | 0 | 8 | 0 |
| `libflutter.so` | 492 | 0 | 243 | 249 |
| `libfmod.so` | 115 | 4 | 93 | 18 |
| `libfmodstudio.so` | 208 | 139 | 53 | 16 |
| `libg.so` | 499 | 225 | 195 | 79 |
| `libimage_processing_util_jni.so` | 23 | 0 | 13 | 10 |
| `libscid_sdk.so` | 138 | 99 | 29 | 10 |
| `libsentry-android.so` | 62 | 53 | 7 | 2 |
| `libsentry.so` | 129 | 0 | 87 | 42 |
| `libsupercell_clashroyale.so` | 172 | 0 | 88 | 84 |
| **Total** | **2,022** | **520** | **902** | **600** |

## Main remaining groups

The following buckets are heuristic classifications of the 600 per-library unmatched import appearances; they are useful for prioritization, not an ABI classification:

- EGL/OpenGL ES: 138
- Bionic stdio/FILE and locale: 135
- Bionic libc, process and fortified APIs: 56
- Android NDK assets, ALooper, ANativeWindow and bitmap: 41
- Android logging and system properties: 7
- Thread/synchronization APIs: 7
- Zstandard trace hooks: 4
- Other native/platform APIs: 212

The largest remaining consumers are `libflutter.so` (249), `libc++_shared.so` (87), `libsupercell_clashroyale.so` (84), `libg.so` (79), and `libsentry.so` (42).

## Build 701 coverage refresh

The provider table was expanded after this baseline with Android logging/properties, APK-backed NDK assets and ALooper. Re-running the name-only comparator against the same 14-library audit now gives:

| Metric | Build 701 result |
|---|---:|
| Provider exports | 444 |
| Peer-library resolved occurrences | 520 |
| Provider name matches after peer resolution | 931 |
| Still unmatched occurrences | 571 |
| Still unmatched unique names | 324 |

No unresolved names beginning with \`_Z\`, \`__cxa\`, \`__gxx\` or \`__cxx\` remain in this comparison; those imports are supplied by peer libraries in the APK split. This is not proof that every C++ path is correct at runtime, but it means a speculative C++ ABI stub provider is not the next priority.

Build 702's eight fortified-libc exports are being tested separately. The next major unresolved groups are Bionic \`FILE\`/stdio and locale/wide-character APIs, followed by EGL/GLES and Android window/bitmap integration.

## Build 702 coverage refresh

After adding eight fortified-libc exports, the same name-only comparison against the 14 ARM32 libraries now reports 452 provider exports, 952 provider name matches after peer resolution, and 550 unmatched occurrences across 316 unique names. The eight new providers account for 21 additional import occurrences.

The remaining high-priority cluster is Bionic \`FILE\`/stdio (including the \`__sF\` data symbol) and locale/wide-character APIs. EGL/GLES, ANativeWindow, AndroidBitmap, process/signal and additional platform imports remain. The next build therefore targets the Bionic FILE ABI rather than adding C++ ABI stubs; the post-peer audit contains no unresolved \`_Z\`, \`__cxa\`, \`__gxx\` or \`__cxx\` names.

Report: [Build 702 — Bionic fortify](BUILD-702-BIONIC-FORTIFY.md).

## Build 703 coverage refresh

The 37 Bionic FILE/stdio exports (including four data symbols) bring the table to 489 exports. The same 14-library comparison now reports 1,085 provider name matches after peer resolution and 417 unmatched occurrences across 282 unique names. This removes a further 133 import occurrences from the Build 702 residual.

The remaining high-priority work is now locale/wide-character and process/time/signal APIs, plus the large EGL/GLES and ANativeWindow/AndroidBitmap surface. The C++ ABI names remain peer-resolved in the static audit.

Report: [Build 703 — Bionic FILE/stdio](BUILD-703-BIONIC-STDIO.md).

## Build 704 coverage refresh

Build 704 adds 44 locale/multibyte exports and four wide-character FILE exports. The shared base \`__ctype_get_mb_cur_max\` symbol was connected to Titan's locale state instead of being duplicated. The table now has 537 unique exports.

The 14-library audit reports 1,175 provider name matches after peer resolution and 327 unmatched import occurrences across 236 unique names. Per-library unresolved occurrences: \`libflutter.so\` 181, \`libg.so\` 40, \`libsupercell_clashroyale.so\` 38, \`libsentry.so\` 28, \`libc++_shared.so\` 22, \`libimage_processing_util_jni.so\` 7, \`libfmod.so\` 6, \`libfmodstudio.so\` 3, and \`libscid_sdk.so\` 2. The remaining libraries have no unmatched imports by this name-only comparison.

The unresolved imports are now dominated by EGL/GLES, ANativeWindow/AndroidBitmap, process/time/signal APIs, OpenSSL memory hooks and Zstandard trace hooks. This comparison does not validate ABI, versions, semantics or actual relocations.

Exact report: [Build 704 provider coverage](audits/build704-provider-coverage.json). Implementation details: [Build 704 — Bionic locale and wide stdio](BUILD-704-BIONIC-LOCALE-WIDE.md).

## Next implementation order

1. **Build 699 — Android logging and system properties:** implement the actually imported Android log/property entry points with correct data structures and behavior.
2. **Build 700 — NDK assets:** implement APK ZIP-backed asset reads, seeks, buffers and file descriptors; keep Java AssetManager binding explicit.
3. **Build 701 — ALooper:** implement per-thread epoll/eventfd, wake, callback and descriptor lifecycle with guest-PCS callback tests.
4. **Build 702 — Bionic fortify/formatting:** implement exact imported `__*_chk` wrappers and route checked read/write/openat through the sandbox virtual-FD layer.
5. **Build 703 — Bionic FILE/stdio ABI:** implement the real ARM32 Bionic FILE layout and a sandbox-backed stream subset; never forward guest FILE pointers to host GLIBC.
6. **Build 705 — process, time and signals:** add only the imported Bionic process/time/signal functions with real sandbox-aware behavior; do not fake fork/exec success.
7. **Build 706 — external native dependencies:** address exact FMOD, Sentry, Zstandard, OpenSSL and other imports based on official exports and versions.
8. **Build 707 — provider-to-loader integration:** load the 14 official ARM32 ELF files, validate symbol versions and relocation behavior, and report exact failures.
9. Continue with Android services/ART, EGL/GLES, ANativeWindow, audio, input and physical-device execution as documented in the project roadmap.

## Build 698 safety boundary

No fake success stubs were added for EGL/GLES, ANativeWindow, FILE streams, Binder, or ART. Assets and ALooper now have partial real providers, but their JNI/ART startup integration is still pending. The launcher still blocks game launch. CI and static import coverage do not establish that Clash Royale runs on the R36S.
