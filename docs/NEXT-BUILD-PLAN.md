# NEXTOS TITAN — roadmap from Build 706 to the R36S port

## Verified baseline

- **Build 705 is CI-approved.** The guest provider table contains 566 unique exports.
- The official Clash Royale ARM32 audit covers 14 ELF libraries and 2,022 undefined import occurrences. After peer-library resolution, 1,226 occurrences match provider names; 276 occurrences across 207 unique names remain unmatched.
- The coverage report is a static name comparison. A name match is not proof of ABI or behavior.
- Build 705 host and ARMHF/QEMU tests and the DarkLauncher package validation passed.
- **No official ELF set has been loaded and relocated as a complete game dependency graph. No APK has been executed and no physical R36S game test has passed.** Launch stays blocked until the actual Android guest runtime is ready.

Detailed baseline: [Build 705 report](BUILD-705-BIONIC-PROCESS-TIME.md) and [provider coverage JSON](audits/build705-provider-coverage.json).

## Build 706 — Bionic signals, process control and guest environment

Implementation in progress; target is 602 provider exports (566 + 30 signal/process + 6 environment exports).

- Bionic ARM32 `sigset_t` and `sigaction` layouts, kernel signal-mask conversion, signal restorers, `sigaltstack`, `sigprocmask`, `pthread_sigmask`, set operations, `raise`, `kill`, `tgkill` and `pause`.
- RT signal range and reserved-signal behavior must match the selected Bionic API baseline; host glibc's reserved signals must not be disturbed.
- Process control: `fork`, `wait`, `waitpid`, `setsid`, `exit`, `_exit`, `abort`, Bionic assertion/abort-message functions, and at-fork callbacks.
- Additional verified host primitives: `select`, `sched_setaffinity`, `prctl`, `setpriority`.
- Guest environment: `getenv`, `setenv`, `unsetenv`, `getprogname`, `environ`, `__progname`.
- Tests must run on the host and ARMHF/QEMU, including actual signal delivery/return and alternate-stack behavior.
- `execv`/`execvp`, `popen`/`pclose`, Bionic jump buffers, and `ptrace` remain unresolved until their guest semantics can be implemented. Never forward guest exec requests to arbitrary host executables.

## Build 707 — extended sandbox filesystem

- Re-audit the remaining imports and prioritize `openat`, `faccessat`, `fstatat`, `getcwd`, `chdir`, `realpath`, `remove`, `pathconf`, directory iteration, `statvfs`, `utimensat`, and file-copy APIs only where present in the actual APK imports.
- All paths and descriptors must remain beneath the Titan guest root. Preserve `O_NOFOLLOW` protections and virtual-FD ownership.
- Never pass host `DIR*`, Bionic `FILE*`, or Android object pointers across incompatible ABIs.
- Add traversal, symlink, invalid-FD, permission, and ARMHF/QEMU tests.

## Build 708 — Bionic TLS/TCB and pthread integration

- Verify ARM32 thread-pointer/TCB layout and Bionic TLS slots against the selected API baseline.
- Integrate thread creation, detach/join, cancellation behavior, errno storage, TLS destructors, stack attributes and thread naming.
- Validate interaction between guest threads and host pthreads without colliding with glibc-reserved signals or TLS.
- Keep unsupported pthread attributes explicit rather than silently accepting them.

## Build 709 — ARM EHABI unwinding and C++ ABI

- Implement/verify ARM EHABI unwind tables and exception propagation across guest shared libraries.
- Resolve the actual imported `__cxa_*`, RTTI, new/delete, guard, pure-virtual and libc++ symbols from the audit.
- Test throw/catch across module boundaries, static constructors, destructors and failure paths under ARMHF/QEMU.
- Do not claim `libc++_shared.so` compatibility from symbol-name coverage alone.

## Build 710 — Android guest bootstrap and linker namespaces

- Establish a compatible Bionic guest process image, Android linker configuration and namespace/dependency rules.
- Validate ELF load segments, alignment, protections, REL/RELA handling, versioned symbols, SONAME/DT_NEEDED and dependency cycles.
- Run constructors only after dependencies, relocations, TLS and runtime state are valid.
- Keep guest system paths virtualized and separate from host GLIBC.

## Build 711 — Android properties and Binder/service foundations

- Implement the property service contract used by the APK and its libraries.
- Build the minimum real Binder/service-manager path required by the APK; identify service dependencies from actual calls.
- No success-only Binder or framework placeholders. Unsupported transactions must fail explicitly.

## Build 712 — ART and DEX execution

- Integrate a real ARM32-compatible ART runtime or a demonstrably compatible runtime build.
- Support DEX loading, class linking, verification, GC/runtime startup and required core libraries.
- Confirm memory/CPU feasibility on RK3326 before attempting full application startup.

## Build 713 — Java class loading and JNI lifecycle

- Implement classloader/bootstrap behavior, JNI_OnLoad, RegisterNatives, callbacks, references, exceptions and thread attachment.
- Connect JNI to actual guest ART objects and the native module loader.
- Test Java-to-native and native-to-Java calls; partial JNI ABI tests are not enough.

## Build 714 — R36S Mali driver and graphics capability audit

- Inspect the actual ArkOS4Clone Mali device, userspace libraries, kernel ABI, EGL/GLES versions and available extensions on the R36S.
- Resolve the known Mali userspace/kernel ABI mismatch before enabling GPU code.
- No software wrapper may claim hardware acceleration without a real rendered surface.

## Build 715 — EGL display, context and surface

- Implement EGL initialization, config selection, context creation, swap and teardown against the actual driver.
- Verify error codes and context lifecycle on the device.

## Build 716 — OpenGL ES rendering

- Implement the GLES functions and extensions actually imported by the 14 libraries.
- Validate shader compilation, buffers, textures, framebuffer formats and synchronization.
- Run real GPU tests on the R36S; QEMU/host tests cannot prove Mali rendering.

## Build 717 — Android NDK window, bitmap and lifecycle

- Connect `ANativeWindow`, AndroidBitmap and surface lifecycle to the EGL/GLES backend.
- Handle 640×480 output, resize, focus, pause/resume and teardown.
- No fake window handles or always-success return values.

## Build 718 — Audio and FMOD

- Implement the audio device/stream contract required by FMOD and FMOD Studio.
- Verify mixer, sample format, latency, pause/resume and device loss on the R36S.
- Resolve native audio imports based on actual module requirements.

## Build 719 — Input, touch, network and Wi-Fi

- Map controls to Android input/touch events and lifecycle focus.
- Verify the R36S USB Wi-Fi adapter through the host networking layer and guest socket APIs.
- Test DNS, TLS and app connectivity only after the guest networking/security libraries are present.

## Build 720 — Load the 14 official ARM32 ELF modules

- Load each official `.so` from the XAPK in dependency order.
- Resolve peer imports, Bionic imports, symbol versions and weak/strong symbol rules.
- Apply relocations and validate memory protections, constructors and failure reporting.
- Produce a per-library load report; no module is marked loaded if imports remain unresolved.

## Build 721 — Constructors, TLS and native initialization

- Execute DT_INIT and init arrays in correct dependency order.
- Validate C++ static initialization, TLS and EHABI state.
- Exercise all 14 libraries in a controlled native harness before starting ART/application code.

## Build 722 — JNI_OnLoad and native registration

- Run each JNI_OnLoad at the correct lifecycle point.
- Register native methods against real ART classes and verify signatures.
- Test callback exceptions, thread attach/detach and reference lifetime.

## Build 723 — APK resources and application initialization

- Connect APK assets/resources, package metadata, files, network, audio, input and lifecycle.
- Follow the actual Clash Royale startup path and log the first failing API or service precisely.

## Build 724 — First integrated Clash Royale attempt on R36S

- Run on the physical R36S with the official ARM32 APK.
- Capture boot/startup logs, memory use, GPU/audio status and crashes.
- A successful launcher screen or APK extraction is not a successful game launch.

## Builds 725–728 — stabilization and final port package

- **725:** Fix startup and hardware compatibility defects found on the R36S.
- **726:** Optimize memory, CPU, load time, frame pacing and long-session stability.
- **727:** Finish DarkLauncher game selection (Clash Royale/Brawl Stars), Wi-Fi handling, one-time extraction and controls.
- **728:** Assemble the final `/ports` ZIP and perform a clean SD-card install/boot/game test on the R36S.

## Acceptance rules

1. No fake exports, empty stubs or success-only wrappers.
2. Validate the exact ARM32 ABI, structure sizes, symbol versions and semantics.
3. Every provider group has host and ARMHF/QEMU tests; hardware-only features also require R36S tests.
4. Unimplemented imports remain visible and block loading when required.
5. CI success proves only the tests that actually ran. It does not prove APK execution or physical-device compatibility.
6. The build numbers are a work plan, not a guarantee. If an API or driver needs more work, split the stage rather than weakening validation.
