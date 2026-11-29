# Android platform import providers — first implementation

## What is implemented

`titan_platform_imports.c` exposes a guest AAPCS symbol table. Each exported function has an explicit `TITAN_GUEST_ABI` entrypoint and calls the normal ARMHF host libc/libm internally.

Current supported subset:

- libc memory/string: `memchr`, `memcmp`, `memcpy`, `memmove`, `memset`, common string comparison/search/copy functions, `wmemchr`
- allocation: `malloc`, `calloc`, `realloc`, `free`, `posix_memalign`
- ARM EABI compiler helpers: `__aeabi_memclr*`, `__aeabi_memcpy*`, `__aeabi_memmove*`, and `__aeabi_memset` with the correct EABI argument order
- C++ process-wide destructor registration: `__cxa_atexit` and `__cxa_finalize`, using guest-PCS callbacks and a bounded, synchronized registry
- conversions: `atoi`, `atof`, `atoll`, `strtod`, `strtof`, `strtol`, `strtoll`, `strtoul`
- basic host-backed I/O: `read`, `write`, `close`, `access`, `unlink`, `rename`, `rmdir`, `getcwd`
- time/random/process basics: `time`, `difftime`, `rand`, `srand`, `getpid`
- scalar libm: the implemented double and float math wrappers listed in the source symbol table, including `pow`, `sqrt`, `sinf`, `cosf`, `fmaf`, and `sincosf`
- Android logging: `__android_log_write` and `__android_log_print`, routed to stderr with Android priority labels
- errno accessor: `__errno`, mapped to the host thread's errno slot

The loader convenience entrypoint `titan_native_loader_init_clash_royale_platform()` now supplies this table automatically. Additional verified guest-PCS platform functions can still be passed through the lower-level API.

## Deliberately not implemented

These are not safe to forward by name alone:

- pthread APIs: Bionic and host pthread object layouts/TLS and callback PCS must be reconciled first
- `dlopen`, `dlsym`, `dlclose`: the host dynamic linker must never load guest ARM softfp modules as if they were host libraries; route through Titan's guest module registry
- `AAsset*`, `ANativeWindow_*`: require JNI object conversion, Android asset-manager semantics and a real window/surface backend
- EGL/GLES: require a verified guest-compatible EGL/GLES implementation and surface lifecycle; do not alias arbitrary host symbols
- Bionic fortify, system properties, TLS and process-control APIs: exact Android ABI/semantics still need implementation; `__cxa_thread_atexit_impl` is not implemented
- structures such as `stat`, `pollfd`, `addrinfo`, `pthread_mutex_t`, and `ANativeWindow` are not passed through to host APIs unless their layouts are proven compatible

Unsupported imports remain unresolved and the loader stops before constructors or `JNI_OnLoad`. There are no success-returning placeholder functions for missing Android services.

## Validation

CI compiles and runs the provider self-test on the host and as ARMHF under QEMU. The test calls exported entries through guest-PCS function pointers, including double/float math return paths and Android logging. This verifies the tested call boundary and wrappers only; it does not mean the full Bionic, Android framework, network, audio or graphics APIs are implemented.

## Next implementation order

1. Add checked-memory/fortify routines and exact ARM EABI helper implementations where needed.
2. Add a guest dynamic-loader registry so `dlsym` resolves only known Titan guest modules and never host dlopen.
3. Implement pthread only after defining guest thread/TLS and callback trampolines.
4. Connect Android assets and native window calls to a real JNI/surface bridge.
5. Add EGL/GLES only after the R36S GPU driver and surface path are measured on device.
