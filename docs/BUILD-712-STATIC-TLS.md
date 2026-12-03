# Build 712 — ARM32 static TLS layout and per-thread image

**Target:** Android 10 / API 29, ARM32 EABI, NEXTOS Titan on R36S  
**Status:** host and ARMHF/QEMU CI passed in GitHub Actions run 47017940916; DarkLauncher package validation passed  
**Scope:** initial-namespace Variant-I static TLS layout, TP-relative offsets, per-thread static image

## Implemented

- Add an ARM32 Variant-I static TLS layout pass over the complete initially mapped ELF namespace.
- Reserve the API-29 ARM32 eight-word TLS slot area before static TLS modules. Module offsets are positive relative to the guest thread-pointer image and respect each PT_TLS.p_align.
- Assign bounded tls_static_tp_offset values before relocations, allowing the existing R_ARM_TLS_TPOFF32 relocation path to consume offsets produced by the layout pass instead of requiring a hand-supplied value.
- Allocate a separately aligned static TLS image per Titan thread context, copy each module's p_filesz initializer and preserve zero-fill through p_memsz.
- Expose software-only accessors for the guest TP image and module/offset lookup. Reject out-of-range access and reject a static image after the namespace TLS generation changes rather than silently using stale offsets.
- Add tests for API-29 slot reservation, 32-byte TP alignment, positive module offset, initializer copy, zero-fill, bounds and per-thread isolation.

## Explicit limits — TLS is still not complete

- The 8-word region is reserved storage, not a binary-compatible private bionic_tcb / pthread_internal_t implementation. Private Bionic structures are not a public ABI and must be matched to the exact API-29 source before use.
- The guest TP is a software image only. No ARM TPIDR register is installed, and host GLIBC TLS remains untouched. Direct LE/IE machine instructions in APK code therefore cannot use this image yet.
- TLSDESC relocations/resolvers are not implemented.
- Static layout currently covers the initially linked namespace. A real dlopen/dlclose lifecycle, static TLS reservation for future modules, module-ID reuse, thread-stop protocol and signal-safe reclamation are not implemented.
- Dynamic/general-dynamic DTV support remains the Build 711 path. This build does not make arbitrary Android native libraries executable, does not start ART, and does not launch Clash Royale.

A passing CI run validates the layout and software image tests only. It does not prove TPIDR access, private Bionic ABI compatibility, Android framework startup or physical R36S execution.

## Next

Complete the isolated guest execution context, private API-29 Bionic TCB/thread state, TLSDESC and full dynamic-module lifecycle before calling TLS complete. Keep host GLIBC's thread pointer isolated.

## Primary ABI references

- AOSP API-29 Bionic TLS slot definitions: https://android.googlesource.com/platform/bionic/+/08a43426a0bcbc53cd2a33b3624bc6b3f7176117/libc/platform/bionic/tls_defines.h
- AOSP Bionic ELF TLS design: https://android.googlesource.com/platform/bionic/+/b48087f8054372437748f21f86a63e9c077d4ede/docs/elf-tls.md

## CI result

Host linker/TLS tests, Android audit tests, host JNI tests, ARMHF cross-compilation and QEMU tests passed. Screenshot rendering and DarkLauncher SD-package assembly/validation also passed. This confirms the implemented software static-TLS path only; it does not validate TPIDR execution or a physical R36S.
