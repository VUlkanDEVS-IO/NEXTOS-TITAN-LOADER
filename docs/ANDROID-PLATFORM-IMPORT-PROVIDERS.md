# Android platform import providers — first implementation

## What is implemented

`titan_platform_imports.c` exposes a guest AAPCS symbol table. Each exported function has an explicit `TITAN_GUEST_ABI` entrypoint and calls the normal ARMHF host libc/libm internally.

Build 697 is CI-approved: the validated 392-entry base/filesystem/pthread table is extended by 30 real zlib guest-PCS exports, for 422 uniquely named entries when the ARM32 zlib 1.2.11 ABI gate passes. The table capacity remains 448.

- libc memory/string: existing memory and common string operations plus `strdup`, `strndup`, `memmem`, `strcasestr`, `strsep` and `strtok_r`
- allocation: `malloc`, `calloc`, `realloc`, `free`, `posix_memalign`
- ARM EABI compiler helpers: `__aeabi_memclr*`, `__aeabi_memcpy*`, `__aeabi_memmove*`, and `__aeabi_memset*`, including the correct length/value argument order for `__aeabi_memset`
- Bionic fortify subset: checked memory/string operations; overflow aborts instead of being reported as success
- stack protector: `__stack_chk_fail` plus a process-global 32-bit `__stack_chk_guard` initialized from `getrandom(GRND_NONBLOCK)`, with a fallback entropy mix
- C++ process-wide destructor registration: `__cxa_atexit` and `__cxa_finalize`, using guest-PCS callbacks and the synchronized LIFO registry owned by the pthread provider
- conversions: `atoi`, `atof`, `atoll`, `strtod`, `strtof`, `strtol`, `strtoll`, `strtoul`
- time/random/process basics: `time`, `difftime`, `rand`, `srand`, `getpid`
- scalar libm: expanded double/float wrappers including `acosf`, `acosh`, `asinh`, `atanh`, `cbrt`, `erff`, `exp2`, `fma`, `fmax`, `hypot`, `modf`, `remainder`, `sincos`, `sqrtf` and `truncf`
- Android logging: `__android_log_write` and `__android_log_print`, routed to stderr with Android priority labels
- process/search helpers: `gettid`, `qsort` and `bsearch`; sort/search callbacks are invoked through a thread-local AAPCS trampoline
- locale probe: `__ctype_get_mb_cur_max` currently reports host `MB_CUR_MAX`; locale object/state APIs remain unsupported
- errno accessor: `__errno`, mapped to the host thread's errno slot
- zlib: 30 wrappers call the real host zlib implementation for version queries, DEFLATE/INFLATE streams, one-shot compression/decompression, CRC32 and Adler32. Initialization validates the zlib major version and `sizeof(z_stream)`; ARM32 builds statically test against zlib 1.2.11 and assert the 56-byte 32-bit structure offsets. The ARM32 provider is omitted if the linked zlib version is not exactly 1.2.11, leaving imports unresolved instead of pretending compatibility.

The loader convenience entrypoint `titan_native_loader_init_clash_royale_platform()` now supplies this table automatically. Additional verified guest-PCS platform functions can still be passed through the lower-level API.
The backend hook is `titan_platform_compose_symbols()` plus `titan_native_loader_init_clash_royale_with_backend()`. It merges the built-in table with an explicitly supplied guest-PCS backend table and rejects duplicate symbol names. This is the extension point for a future Android Native, EGL, or GLES backend; it does not itself provide those APIs.


## Deliberately not implemented

These are not safe to forward by name alone:

- sandboxed filesystem/descriptor subset: virtual descriptors, file and directory I/O, Android ARM32 `stat` conversion, mmap/protection, poll/epoll, inotify, timerfd/eventfd, sockets and DNS are bridged. Build 707 adds sandboxed `openat` and `openat64`; the existing fortified `__openat_2` now delegates to the same sandbox API; cwd APIs, `select`/`pselect`, complete procfs behavior and full ancillary-data translation remain unresolved

- pthread subset: guest objects are opaque and never receive host pthread layouts. The provider includes thread lifecycle, attributes, mutexes/conditions and timed operations, cancellation, TLS keys, C++ guards and destructors, semaphores, barriers, spinlocks and rwlocks. Process-shared objects are rejected, and complete Bionic lifecycle/ABI parity is not established
- `dlopen`, `dlsym`, `dlclose`, `dlerror`: a limited guest dispatcher is implemented. It accepts only already-mapped Titan modules and built-in libc/libm/libdl/liblog namespaces; `dlsym` currently uses the process-global Titan symbol table, and `dlclose` does not unmap modules. `dladdr` and `dl_unwind_find_exidx` now have a first module-aware implementation; `dl_unwind_find_exidx` locates the ARM EXIDX table but does not perform the actual stack unwind. The host dynamic linker is never asked to load guest ARM softfp modules
- `AAsset*`, `ANativeWindow_*`: require JNI object conversion, Android asset-manager semantics and a real window/surface backend
- EGL/GLES: require a verified guest-compatible EGL/GLES implementation and surface lifecycle; do not alias arbitrary host symbols
- remaining Bionic process/TLS services: guest pthread cleanup now provides `__cxa_thread_atexit_impl` for Titan-managed guest threads, but Android Bionic TCB/thread-pointer integration is absent. `__stack_chk_guard`, `__register_atfork`, `__system_property_get` and broader system-property APIs remain unresolved
- structures such as `stat`, `pollfd`, `addrinfo`, `pthread_mutex_t`, and `ANativeWindow` are not passed through to host APIs unless their layouts are proven compatible

Unsupported imports remain unresolved and the loader stops before constructors or `JNI_OnLoad`. There are no success-returning placeholder functions for missing Android services.

## Validation

CI compiles and runs the provider self-test on the host and as ARMHF under QEMU. The test calls exported entries through guest-PCS function pointers, including double/float math return paths and Android logging; it also checks that all 353 merged exports have valid addresses and unique names, and that extra backend tables cannot shadow an existing provider. This verifies the tested call boundary and wrappers only; it does not mean the full Bionic, Android framework, network, audio or graphics APIs are implemented.

## Next implementation order

1. Re-run the exact official ARM32 import resolution audit against the Build 697 table; do not infer coverage from names alone.
2. Continue Android NDK work from exact imports and signatures. `AAsset*` requires a real JNI-to-asset-manager handle bridge; `ANativeWindow_*` requires the surface lifecycle. Keep both unresolved until those backends exist.
3. Complete Bionic TLS/TCB, process/signal and locale semantics only with verified layouts and lifecycle tests.
4. Expand C++ ABI providers needed by libc++/FMOD and validate against the actual official ELF modules.
5. Add EGL/GLES only after the R36S GPU driver and surface path are measured on device.
6. Integrate the provider catalog into the real ARM32 guest loader and test all 14 official modules before any constructors or JNI_OnLoad.

## Additional official-XAPK import classification

A second static classification was run against the same official ARM32 split for every internal provider library. These are unique undefined-symbol counts by library, not runtime-resolved counts:

| Library | Undefined symbols | Largest groups |
|---|---:|---|
| `libc++_shared.so` | 161 | 66 other review, 31 libc/string, 21 pthread, 10 filesystem, 8 ARM EABI |
| `libfmod.so` | 115 | 20 math, 20 other review, 18 pthread, 12 network |
| `libfmodstudio.so` | 208 | 125 C++ ABI, 25 ARM EABI, 17 pthread |
| `libscid_sdk.so` | 138 | 101 C++ ABI, 9 Android fortify, 13 libc/string |
| `libsentry-android.so` | 62 | 53 Sentry SDK, 4 Android fortify |
| `libsentry.so` | 129 | 39 other review, 22 pthread, 22 libc/string, 11 Android fortify |

This confirms that libc++/FMOD cannot be made loadable by adding only a handful of `libc` names. The next substantial blockers are C++ ABI completeness, pthread/TLS, stdio/filesystem layout, ARM unwind support, and network semantics. The current provider table is a deliberately small verified subset; the synthetic loader test does not load any of these official ELF files.

## CI result

CI run #136 passed the host provider self-test, ARMHF cross-compilation, and QEMU execution. The test exercised guest-PCS libc/libm/log calls, checked fortify routines, ARM EABI memory helpers, C++ destructor callbacks, external backend table composition, duplicate rejection, and the limited Titan-backed libdl dispatcher. The loader-order test still uses synthetic ELF fixtures and a stubbed `so_util` backend; no official APK library was loaded or relocated by this test.

## Sandboxed guest filesystem — first slice

Added `titan_guest_fs.c` with a host-configured private root and a virtual descriptor table (guest descriptors 3–258). The initial guest imports are `open`, `open64`, `__open_2`, `read`, `write`, `close`, `lseek`, `lseek64`, `fsync`, `ftruncate`, `unlink`, `rmdir`, `mkdir`, and `rename`. File operations resolve paths beneath the configured root using directory descriptors and `openat`; parent traversal is rejected and every path component is opened with `O_NOFOLLOW`. Guest code receives virtual descriptors, not host descriptors. Standard descriptors 0–2 remain the host standard streams.

The root must be created and configured by the host before guest execution; no APK can select or change it. The root is immutable while guest threads run. The first test exercises create/write/seek/read/close, invalid virtual descriptors, parent traversal rejection, and a symlink escape attempt. This is not yet a complete Android filesystem: stat/fstat translation, directory enumeration, cwd, mmap, poll/select, sockets, openat, and Android app-data mount mapping remain pending. Host and QEMU ARMHF tests are included in CI; the current run will validate this implementation.

## Filesystem sandbox CI result

CI run #159 passed both the native host filesystem test and the ARMHF/QEMU filesystem test, including the guest AAPCS wrappers. The same run passed ARMHF cross-compilation and assembled the DarkLauncher artifact. The test proves the sandbox helper's tested path/FD behavior under QEMU; it does not mean the launcher currently starts an Android runtime or configures a per-game root automatically. The host runtime must call `titan_guest_fs_init()` with a trusted, pre-created game directory before any guest code runs.


## Bionic pthread compatibility — first slice

Added `titan_guest_pthread.c` and `titan_guest_pthread.h`. Android guest synchronization objects are treated as opaque guest-memory addresses and mapped to private host `pthread_mutex_t`, `pthread_cond_t`, and once-state records; host pthread layouts are never written into guest objects.

The first exported guest-PCS surface includes:

- `pthread_mutex_init/destroy/lock/trylock/unlock`
- `pthread_cond_init/destroy/wait/timedwait/signal/broadcast`
- `pthread_create/join/detach/self/equal`
- `pthread_once`
- `pthread_key_create/delete`, `pthread_setspecific`, `pthread_getspecific`

Thread start routines, once callbacks and TLS destructors are called through explicitly typed `TITAN_GUEST_ABI` function pointers. Guest thread IDs are 32-bit opaque IDs, not host `pthread_t` values. Thread attributes and mutex/condition attributes are accepted only when NULL; non-NULL attributes return `ENOTSUP` rather than being misinterpreted. Registry capacities are bounded (64 mutexes, 64 conditions, 64 once objects, 32 tracked threads and 64 TLS keys).

The host and ARMHF/QEMU self-test checks symbol registration, guest callback PCS, mutex/condition hand-off, timed condition timeout, thread create/join and return values, TLS destructor execution, and once-only callback execution. This is a first compatibility slice, not full Bionic pthread parity. Non-NULL attributes, cancellation/cleanup handlers, robust and priority protocols, fork behavior, contention stress, and integration with an actual guest ELF remain outstanding. `pthread_cond_timedwait` is now bridged using the ARM32 `timespec` layout (same 32-bit `time_t`/`long` representation on this target) and is covered by a timeout test; this does not imply support for other guest time ABIs or clock-selection attributes. The guest runtime must initialize/reset this registry at the correct application lifecycle boundaries; the launcher does not yet invoke it automatically.


TLS storage now tracks each guest thread's value wrapper in a runtime-owned list. Replacing a thread-specific value releases the previous wrapper without incorrectly invoking its destructor (matching POSIX semantics); deleting a key clears and frees tracked wrappers without calling guest destructors. The self-test covers replacement and deletion behavior. The runtime reset operation still requires the host to have quiesced and joined guest threads before teardown.


## Libdl and ARM EHABI — first metadata slice

The guest import table now exposes `dladdr` and `dl_unwind_find_exidx`. The loader records each module's mapped load range and the export-symbol range captured after that module is loaded. `dladdr` identifies the containing loaded module, returns its soname and mapping base, and selects the nearest preceding exported symbol when one is available.

For ARM EHABI, the ELF reader recognizes `PT_ARM_EXIDX` (0x70000001), validates its entry size/alignment/file bounds, verifies that the table is contained in a readable `PT_LOAD` segment, and records its address and entry count. `dl_unwind_find_exidx` returns that table and its count for a PC inside the module. The count is the number of 8-byte EXIDX entries, matching Bionic's ARM linker contract. This is table discovery only: it does not decode PREL31 entries, interpret unwind opcodes, or execute a full unwinder. Bionic's public ARM libdl wrapper forwards this lookup to the dynamic linker ([AOSP libdl source](https://android.googlesource.com/platform/bionic/+/refs/heads/android14-security-release/libdl/libdl.cpp)).

The synthetic provider test creates ELF fixtures with a PT_ARM_EXIDX segment and checks module lookup, symbol metadata, guest `dladdr` dispatch, and EXIDX pointer/count through both direct APIs and guest-PCS imports. Host and ARMHF/QEMU CI pass. The test does not load the official Clash Royale ELF files and has not been run on the R36S itself. Per-handle `dlsym` visibility, reference-counted `dlclose`, and a complete EHABI unwinder remain future work.


## JNI per-thread attachment — first slice

The partial JNI runtime now keeps the `JNIEnv` handle in thread-local storage instead of sharing one global handle across all native threads. The thread that initializes this partial VM starts attached. `AttachCurrentThread` attaches the calling thread and returns its own environment handle; `GetEnv` returns `JNI_EDETACHED` when the caller has not attached; `DetachCurrentThread` clears only the calling thread's attachment state. The JNI invocation table retains the guest AAPCS calling convention.

The host test creates a second native thread, verifies that it initially receives `JNI_EDETACHED`, attaches it, verifies its environment handle is distinct from the VM-creating thread, and then detaches it. Host and ARMHF/QEMU tests, ARMHF cross-compilation, and package assembly passed in [CI run #211](https://github.com/VUlkanDEVS-IO/NEXTOS-TITAN-LOADER/actions/runs/46295055494).

This does not add ART, Java execution, class loading, Android activity lifecycle, or a complete JNI function table. The runtime still does not load or execute the official Clash Royale native libraries, and no R36S hardware test has been performed.


## Additional Bionic identity and time imports

The guest-PCS provider now includes `getuid`, `getgid`, `geteuid`, `getegid`, `clock_gettime`, `gettimeofday`, `nanosleep`, and `sched_yield`. These wrappers rely on the matching 32-bit ARM Linux scalar and time-structure layouts; host and ARMHF/QEMU tests validate the clock, time-of-day, identity and scheduler paths. This is still a subset of Bionic and does not provide Android properties, Binder, sockets/TLS, or full process semantics.

## ART system-image preflight

`titan_art_runtime_probe` checks the presence of the ARM32 `app_process32`, linker, ART/Bionic shared libraries and core framework JARs in a separately supplied Android root. A ready result means only that those files are present. It does not start ART, load DEX, mount Android partitions, or provide Android framework services. The R36S package does not include an Android system image. A real guest-process bootstrap and dependency-closure validation remain future work.


## Build 696 — conservative libc/libm expansion (CI pending)

The new target names come from the real unresolved-symbol inventory for the official `config.armeabi_v7a.apk`:
- 39 of the 392 unique names flagged by the prior static name-crosswalk were selected for implementation.
- The selected names account for 70 import occurrences in the audited split.
- New exports are string helpers, ARM EABI byte helpers, `gettid`, `qsort/bsearch` with a guest-PCS callback trampoline, scalar libm wrappers and the stack canary data symbol.
- `TITAN_PLATFORM_MAX_SYMBOLS` increases from 384 to 448 to provide headroom.
- The remaining 353 unique names (607 occurrences in the earlier crosswalk) include stdio/Bionic `FILE` ABI, Android assets/windows, EGL/GLES, locale state and process/signal interfaces. They are intentionally not forwarded to host APIs until their ABI and semantics can be bridged.
- Host provider test now exercises AEABI memory calls, string duplication, sorting/search, scalar math and canary initialization. CI is pending; do not count the additional exports as validated until it passes.
