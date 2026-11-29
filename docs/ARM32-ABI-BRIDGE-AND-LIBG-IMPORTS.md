# ARM32 guest ABI bridge and import-resolution plan

## Scope and safety boundary

The Clash Royale ARM32 native split is ELF32/ARM EABI5 with the base AAPCS floating-point calling convention (soft-float ABI flag). The R36S launcher is built for ARMHF/VFP. A shared process must not call guest entrypoints through ordinary hard-float function pointers.

This milestone adds a typed AAPCS call boundary and a QEMU execution test. It is a proof of the calling-convention boundary only; it is not an Android linker, Bionic implementation, JNI runtime, or proof that the official game can run.

## ABI bridge API

- `TITAN_GUEST_ABI` annotates guest function-pointer types and test functions with GCC's `pcs("aapcs")` on ARM32.
- The current wrappers cover only fixed-arity scalar signatures: two 32-bit integers, pointer-plus-integer, two floats, and two doubles.
- They do not translate structs, variadic calls, callbacks, thread-local storage, JNI references, C++ exceptions, or Android/Bionic state.
- Any guest callback into host code needs a separately declared host-PCS trampoline. Do not cast arbitrary function pointers between the two PCS variants.

## Validation

The ARMHF CI compiles the host bridge and caller with hard-float PCS, compiles the guest functions in a separate softfp object, checks their ELF ABI attributes, links the mixed-PCS test, and executes it under QEMU ARM with the ARMHF sysroot. The test covers integer, pointer, float and double argument/return paths and a null function pointer. The disassembly is retained in the job workspace for inspection.

A passing QEMU test establishes only that these typed scalar calls cross the selected PCS boundary in the emulator. Hardware validation on the R36S remains required.

## Real import inventory for libg.so

The static ELF auditor emits every unique undefined dynamic symbol in `undefined_symbols`. Run:

```sh
python3 scripts/audit-native-libs.py clash-royale-160402017.xapk --abi armeabi-v7a --json > clash-audit.json
python3 scripts/classify-native-imports.py clash-audit.json --library libg.so > libg-import-groups.json
python3 scripts/resolve-native-imports.py clash-audit.json --library libg.so > libg-import-providers.json
```

The classifier groups symbols into review buckets (JNI, Android native/asset, EGL/GLES, logging, pthread, dynamic loader, C++ ABI, compiler runtime, libc, math, network, time, file I/O, and unknown). The provider report identifies exact exports found in sibling APK libraries. Imports not exported by sibling APKs may still be provided by Android/Bionic; they are not automatically missing. These are triage labels, not claims that a shim is implemented.

## Import-resolution policy

1. Preserve exact symbol spelling, symbol version, binding, visibility, and originating SONAME.
2. Resolve internal dependencies only after the dependency graph and DEX load sequence are verified.
3. Treat Android platform imports as Android API contracts, not as missing files to stub indiscriminately.
4. Implement a shim only after its semantics and call signature are known. Return safe errors for unsupported services; never fabricate successful authentication, billing, push, Google sign-in, or network responses.
5. Do not run ELF constructors, `JNI_OnLoad`, or game entrypoints while auditing imports. No official game module is loaded by this milestone.

## Current blocker

The ARM AAPCS boundary is only one requirement. The guest still needs a compatible dynamic linker/Bionic symbol surface, Android framework services, JNI/ART, EGL/GLES, audio, threading, and lifecycle support. Import classification must precede implementation of individual shims.

## Results from the official XAPK static audit

The ARM32 `libg.so` has 499 unique undefined dynamic symbols. Comparing symbol names against global/weak exports from the other native libraries in the same official XAPK found 225 imports with sibling APK providers:

| Provider library | `libg.so` imports matched |
|---|---:|
| `libc++_shared.so` | 143 |
| `libfmod.so` | 29 |
| `libfmodstudio.so` | 27 |
| `libsentry.so` | 25 |
| `libscid_sdk.so` | 1 |
| **Total** | **225** |

The remaining 274 names were not found among sibling APK exports. This is expected for Android platform imports such as `AAsset*`, `ANativeWindow_*`, EGL, Bionic/libc, pthread, and dynamic-loader functions; it does not mean that all 274 are missing. Some names need individual verification against the Android API level and symbol versions.

The comparison is name-based and static. It does not yet verify symbol versions, relocation types, calling conventions of every function, or whether a provider is initialized at the correct time. It must not be used to start constructors or `JNI_OnLoad`.

## ABI bridge validation result

CI run #67 successfully compiled a hard-float ARMHF host object and a separate freestanding ARM32 softfp guest object, checked their ARM ELF attributes, linked the mixed-PCS test, and executed it under QEMU ARM. The test printed:

`ARMHF host <-> ARM32 softfp guest ABI test: PASS`

It exercised integer, pointer, float, and double arguments/results. The guest probe is freestanding so it does not accidentally select the host's hard-float glibc headers. This validates the tested scalar PCS boundary under QEMU; it does not prove all Android JNI signatures, callbacks, structs, varargs, TLS, C++ exceptions, or hardware behavior.

The JNI table callbacks and JavaVM callbacks in `titan_jni_runtime.c` are now explicitly marked with `TITAN_GUEST_ABI`. The ARMHF CI also builds and runs the JNI self-test under QEMU to validate calls through those guest-PCS function pointers.

## Internal provider loading implementation

The new opt-in API `titan_native_loader_init_clash_royale()` maps and relocates these exact APK modules in dependency order:

1. `libc++_shared.so` — provides 143 of the imports referenced by `libg.so`
2. `libfmod.so` — provides 29
3. `libfmodstudio.so` — provides 27 and depends on FMOD
4. `libsentry.so` — provides 25
5. `libsentry-android.so` — depends on Sentry core
6. `libscid_sdk.so` — provides 1 and depends on libc++
7. `libg.so` — target library

The loader stores exports from each completed module in its symbol table so later modules can resolve exact imported symbol names against earlier providers. The API is intentionally constructor-deferred: it always passes `run_elf_constructors=0`, and it does not call `JNI_OnLoad`. If any import remains unresolved, loading stops before guest initialization code runs. Platform/Bionic symbols still must be supplied by the caller as base symbols.

This is a mapping/relocation and symbol-resolution implementation path, not a claim that these modules currently load successfully on the R36S. The existing `so_util` backend, Android platform import table, memory protections, and real device execution still need validation. The legacy three-module API remains separate.

The Clash Royale-specific loader path additionally validates each module's ELF flags before mapping: EABI version 5, `EF_ARM_ABI_FLOAT_SOFT` set, and `EF_ARM_ABI_FLOAT_HARD` clear. The synthetic-loader CI test checks the seven-module dependency order, verifies that no constructor callback is invoked, and injects a hard-float ELF header to ensure the guest path rejects it before passing that file to the ELF backend.
