# Build 709 — recursive ELF dependency audit

**Target:** NEXTOS Titan Loader / R36S RK3326  
**Input:** official Clash Royale XAPK 160402017, native ABI split `armeabi-v7a`  
**Mode:** static metadata inspection only; no native library was loaded or executed

## Input provenance

The connected PC contained `clash-royale-160402017.xapk`.

- XAPK SHA-256: `70db418561456645851825db676153f71e4de417ab3cff5c99cd6cc96d2d3d35`
- Nested native split: `config.armeabi_v7a.apk`
- Split SHA-256: `96759c00c5ec4818afcd70da28bc183f6a945f80ac2aa150877fc7f3874d11fd`
- The nested split hash matched the separately extracted split.
- All 14 extracted `.so` files were compared with the entries in that split; all 14 SHA-256 values matched.

The proprietary XAPK and shared objects are not included in this repository. The sanitized metadata graph is available at [audits/build709-clash-royale-160402017-dependencies.json](audits/build709-clash-royale-160402017-dependencies.json).

## Analyzer changes

`scripts/resolve-elf-dependencies.py` is a read-only ELF32/ELF64 dependency auditor. It validates `ET_DYN`, ELF header/program-header sizes, segment bounds and the dynamic section, then reads:

- `DT_NEEDED` and `DT_SONAME`
- `DT_RPATH` and `DT_RUNPATH`
- package-owned shared objects recursively by filename/SONAME

The graph pass reports missing dependencies, ambiguous SONAMEs, parse errors and cycles. It computes a package-only dependency-first order for diagnosis. **It only emits `load_order` when the graph is complete**; when an external dependency is unresolved, `load_order` is empty.

`--platform-dir` can point to a supplied, verified Android system library tree. `--platform-lib` only declares that a SONAME is expected from the platform; it is an assumption, not proof that the binary, ABI or required exports are present.

## Results from the exact XAPK

| Measurement | Result |
|---|---:|
| ELF modules found and parsed | 14 / 14 |
| Unique `DT_NEEDED` graph edges | 70 |
| Package-internal dependency edges resolved | 9 |
| External dependency occurrences unresolved | 61 |
| Distinct unresolved external SONAMEs | 10 |
| Cycles | 0 |
| Ambiguous dependencies | 0 |
| Parse/scan errors | 0 |
| Diagnostic package order entries | 14 |
| Safe `load_order` entries | 0 |
| Overall result | **BLOCKED** |

### Unresolved external SONAME occurrences

| SONAME | Occurrences |
|---|---:|
| `libc.so` | 13 |
| `libdl.so` | 13 |
| `libm.so` | 13 |
| `liblog.so` | 9 |
| `libandroid.so` | 5 |
| `libEGL.so` | 2 |
| `libjnigraphics.so` | 2 |
| `libstdc++.so` | 2 |
| `libGLESv2.so` | 1 |
| `libz.so` | 1 |

These are platform dependency references from the APK's native libraries. They are **not evidence that the libraries are absent from the R36S**. A matching Android ARM32 system image/library directory was not supplied to this audit, so their presence and exports remain unverified.

## Tests

The following passed on the connected Windows PC with Python 3.12.6:

- Python syntax compilation (`py_compile`)
- Analyzer self-test: ELF32 ARM ET_DYN parsing
- Recursive `DT_NEEDED` traversal
- Dependency-first package ordering
- Safe `load_order` suppression when dependencies are missing
- Explicit platform-name assumptions
- Missing dependency and cycle detection
- Full scan of the 14 exact native libraries from the verified split

The new self-test is also added to GitHub Actions and to SD-package validation. ARMHF/QEMU validation of the existing C runtime remains part of the workflow.

## Integration boundary

The experimental C path `titan_native_loader_init_clash_royale_elf32()` calls `titan_elf_build_load_plan()` before mapping the package ELF objects. This is an opt-in experimental loader path, not proof of a complete Bionic linker or a complete Android runtime. The static Python report does not feed addresses into that loader and does not implement symbol resolution.

This build does **not** implement or validate:

- Bionic symbol providers and ABI semantics for all 61 external dependency occurrences;
- complete JNI, ART, DEX/class loading, Zygote or Android Framework services;
- Binder service-manager transactions or `system_server`;
- EGL/GLES window surfaces, `ANativeWindow`, touch, audio/FM​​OD or game lifecycle;
- execution of Clash Royale or Brawl Stars on the R36S.

The launcher Launch action must remain blocked.

## Next required gate

Supply a compatible Android ARM32 system image/root for the target. Run the analyzer against the exact platform library directories, then validate actual exports, symbol versions, ABI signatures and relocations. A SONAME match alone must never be counted as a functioning provider. Only after those checks can the runtime move toward ART/Framework startup and a physical R36S acceptance test.
