# Build 710 — Bionic ARM32 TLS foundation (checkpoint)

**Target:** Android 10 / API 29, ARM32 EABI, NEXTOS Titan on R36S  
**Scope:** guest TLS slot image, per-host-thread guest state and errno storage  
**Status:** implementation added; host and ARMHF/QEMU CI validation pending

## Implemented

- Adds an explicit API-29 ARM32 Bionic TLS slot map: `TLS_SLOT_BIONIC_TLS=-1`, DTV 0, thread identity 1, app 2, OpenGL 3/4, stack guard 5, sanitizer 6 and ART thread-self 7.
- Allocates a thread-local guest slot image with the ARM Variant-I relative layout: slot -1 is immediately before the thread pointer; slots 0–7 follow it.
- Implements the guest TLS state and accessors alongside the guest pthread provider in `titan_guest_pthread.c`: checked slot access, guest-thread attach/detach, a per-thread guest errno cell synchronized with the host libc errno accessor, and a stack-guard slot.
- Integrates guest errno storage with the platform `__errno` provider path.
- Attaches Titan-created guest threads to a separate guest TLS context and detaches it in the common cleanup path.
- Extends the existing platform-import test with host and ARMHF/QEMU checks for slot offsets, invalid-slot rejection, errno isolation, thread identity and simultaneous thread isolation.

## Important ABI boundary

The R36S runtime is an ARMHF Linux process. Titan must not overwrite the host GLIBC thread pointer or TPIDR register: doing so would corrupt the host C runtime. The new structure is a **guest-side software TLS image**, not a hardware Bionic thread pointer installation.

`TLS_SLOT_THREAD_ID` points to Titan's opaque per-thread state; it is not a binary-compatible `pthread_internal_t`. The private Bionic TLS object, full pthread layout, DTV allocation, ELF TLS relocations, `__tls_get_addr`, dynamic TLS modules and direct ARM TPIDR access are not implemented by this checkpoint. Slots without a real provider remain zero. The implementation must not be treated as complete Bionic TLS or sufficient to run arbitrary Android `.so` files.

## Validation gates

- Host self-test: compile with C11, warnings-as-errors and pthreads.
- ARMHF/QEMU self-test: same tests compiled for ARMv7 hard-float and run under QEMU.
- Platform import and pthread suites: rebuild with the new TLS provider linked in.
- Confirm the platform symbol table still contains exactly 604 unique exports; the TLS module is internal and adds no fake public imports.

A passing CI run validates only this software TLS image and its tests. It does not prove that ARM guest code can read Bionic TLS directly, nor that the official APK can load.

## Next

Implement and verify the API-29 ARM32 `jmp_buf`/`sigjmp_buf` ABI and register-preserving `setjmp`/`longjmp` assembly. In parallel, continue toward a real Bionic TCB/DTV and loader-managed ELF TLS rather than exposing the software slot image as a hardware thread pointer.
