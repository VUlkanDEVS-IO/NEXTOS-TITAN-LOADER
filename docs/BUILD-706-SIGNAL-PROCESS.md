# Build 706 — Bionic signals, process control and guest environment

**Status:** CI-approved  
**Validation workflow:** [Run #884](https://github.com/VUlkanDEVS-IO/NEXTOS-TITAN-LOADER/actions/runs/46775294194)  
**Validation ref:** `build706-ci-20261201b`, based on the Build 706 source already committed to `main)  
**ARMHF package artifact:** [darklauncher-r36s-armhf.zip](https://api.github.com/repos/VUlkanDEVS-IO/NEXTOS-TITAN-LOADER/actions/artifacts/15552974051/zip)  
**Screenshot artifact:** [nextos-launcher-screenshots.zip](https://api.github.com/repos/VUlkanDEVS-IO/NEXTOS-TITAN-LOADER/actions/artifacts/15553038773/zip)  
**Provider table:** 602 unique ARM32 exports (566 + 30 signal/process + 6 environment)

## Implemented provider groups

### Bionic signal ABI and process control — 30 exports

- Signal sets and actions: `sigaction`, `sigemptyset`, `sigfillset`, `sigaddset`, `sigdelset`, `sigismember`, `sigprocmask`, `pthread_sigmask`, `sigaltstack`.
- Delivery and RT range: `raise`, `kill`, `tgkill`, `pause`, `__libc_current_sigrtmin`, `__libc_current_sigrtmax`.
- Process lifecycle: `fork`, `wait`, `waitpid`, `setsid`, `exit`, `_exit`, `abort`.
- At-fork/assertion APIs: `pthread_atfork`, `__register_atfork`, `__assert2`, `android_set_abort_message`.
- Other imported primitives: `select`, `sched_setaffinity`, `prctl`, `setpriority`.

The ARM32 bridge checks Bionic `sigset_t` (4 bytes), Bionic `sigaction` (16 bytes), kernel `sigaction` (20 bytes), `stack_t` (12 bytes), `timeval` (8 bytes), `fd_set` (128 bytes), `cpu_set_t` (128 bytes), and `siginfo_t` (128 bytes). The ARM path translates the Bionic action to the kernel layout and uses the appropriate signal-return trampoline. RTMIN is 40 for the selected API-29 Bionic baseline; signals 32–39 are reserved and are not forwarded into the host glibc signal namespace. The legacy 32-bit signal-set API cannot mask RT signals above 32.

`__register_atfork` currently forwards callbacks to the host pthread implementation and ignores the DSO handle because guest DSOs are pinned for the runtime lifetime; unloading a registered DSO is not supported.

### Guest environment — 6 exports

`getenv`, `setenv`, `unsetenv`, `getprogname`, `environ`, and `__progname`. The environment is guest-owned and does not expose arbitrary host environment values.

## Validation

The full workflow passed on the isolated validation ref based on the same Build 706 source snapshot:

- Host provider tests, including actual signal delivery, signal masks, alternate signal stack, RT signal handling, process lifecycle, at-fork callbacks, `select`, affinity, `prctl`, and environment operations.
- Platform provider table and native-loader provider link tests: **602 exports, no duplicate symbol names**.
- ARMHF cross-compilation and QEMU tests for the signal and environment providers, plus the existing linker, filesystem, pthread, process and zlib test suite.
- SDL screenshot rendering, DarkLauncher package assembly and SD-package validation.

## Re-audit of the official XAPK

The original XAPK was rechecked from the ARM32 split `config.armeabi_v7a.apk` (14 ELF libraries, no parser errors). The Build 706 provider list was extracted from the ARMHF artifact itself and compared against all imports after resolving sibling-APK exports.

| Measure | Build 705 | Build 706 |
|---|---:|---:|
| Provider exports | 566 | 602 |
| Total import occurrences | 2,022 | 2,022 |
| Resolved by sibling APK libraries | 520 | 520 |
| Provider-name matches after peer resolution | 1,226 | 1,294 |
| Unmatched occurrences | 276 | 208 |
| Unique unmatched names | 207 | 175 |

That is **68 fewer unmatched import occurrences and 32 fewer unique unresolved names**. Full per-library report: [build706-provider-coverage.json](audits/build706-provider-coverage.json).

The remaining unresolved names are now concentrated in:
- Filesystem/process: `chdir`, `fdopendir`, `getcwd`, `openat`, `pathconf`, `realpath`, `remove`, `statvfs`, `utimensat`, `utimes`, `fchown`, `close_range`, `sendfile`/`sendfile64`.
- Graphics/window: EGL, GLES, `ANativeWindow_*`, and AndroidBitmap APIs.
- Runtime/library gaps: Bionic `setjmp`/`longjmp` variants, `fscanf`, `malloc_usable_size`, OpenSSL memory hooks, and Zstd trace hooks.
- Deliberately unsupported until a guest implementation exists: `execv`/`execvp`, `popen`/`pclose`, `ptrace`, and generic `syscall`.

The coverage report is still a static name comparison and does not classify strong versus weak imports. It does not prove ABI compatibility for every matched symbol.

**Important:** this build does not execute the Clash Royale APK. The 14 ELF files have not yet been loaded and relocated together, ART/Framework services are incomplete, and no physical R36S game launch has been confirmed.

## Next

Build 707 focuses on the remaining sandboxed filesystem APIs. Build 708 is reserved for the ARM32 Bionic jump-buffer ABI (`setjmp`, `longjmp`, `sigsetjmp`, `siglongjmp`) and any process semantics needed by the real loader.
