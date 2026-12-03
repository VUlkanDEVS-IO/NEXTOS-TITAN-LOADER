# Build 711 — ARM32 ELF TLS DTV and dynamic resolver

**Target:** Android 10 / API 29, ARM32 EABI, NEXTOS Titan on R36S
**Status:** host and ARMHF/QEMU CI passed in GitHub Actions run 47014687746; DarkLauncher ARMHF artifact assembled
**Scope:** PT_TLS templates, per-thread DTV, lazy module allocation, `__tls_get_addr` provider

## Implemented

- `TitanElf32TlsBlock` now creates a per-thread DTV with the API-29 ARM32 layout: a 32-bit generation word immediately followed by the module-pointer array. The Bionic `TLS_SLOT_DTV` value points at the generation field.
- Initial TLS module entries are created lazily. First access allocates an alignment-correct block, copies `PT_TLS.p_filesz`, and leaves the remaining `p_memsz` bytes zero-filled.
- DTV refresh follows the namespace generation, grows the module vector, preserves live module blocks and adds newly registered TLS modules without sharing per-thread storage.
- Superseded DTV allocations and removed module blocks are retained until thread teardown so a signal handler cannot observe freed storage after a generation change.
- The guest `__tls_get_addr` provider accepts the ARM32 `{module, offset}` index and resolves it against the current thread's TLS block.
- The ELF32 native-loader path configures a TLS context factory. Titan-created guest threads receive independent DTVs on attach and release them during thread cleanup.
- Tests cover lazy allocation, PT_TLS initialization, zero-fill, alignment, per-thread isolation, DTV generation changes, newly added modules, invalid module/offset rejection, and preservation of an old DTV during refresh.
- The platform export table now contains 605 unique entries, including `__tls_get_addr`.

## Explicit ABI limits — not complete Bionic TLS

- This build implements the **dynamic/general-dynamic TLS access path** through Titan's `__tls_get_addr` provider. It does not make arbitrary Android machine code's TP-relative loads work.
- Titan still runs inside a Linux ARMHF/GLIBC host process. It does not install Android's TPIDR thread pointer, because replacing the host thread pointer would corrupt GLIBC TLS. Direct ARM TLS instructions therefore remain unsupported until guest execution is isolated or translated.
- The private Bionic `bionic_tcb`, `bionic_tls`, and binary-compatible `pthread_internal_t` are not implemented.
- Static TLS layout is not automatically assigned. `R_ARM_TLS_TPOFF32` remains accepted only when a caller supplies a verified static TP offset. TLSDESC relocations/resolvers are not implemented.
- The current namespace has generation-aware DTV refresh, but a complete `dlopen`/`dlclose` lifecycle, module ID reuse policy, static TLS reservation and Android linker signal/lock protocol are still pending.

A passing CI run proves these software DTV and resolver tests only. It does not prove direct TPIDR access, full Bionic ABI compatibility, ART startup or Clash Royale execution.

## Next

Implement the API-29 ARM32 Bionic TCB and static TLS layout in an isolated guest execution context, then add verified `R_ARM_TLS_TPOFF32` placement and TLSDESC handling. Do not set the host TPIDR or claim full TLS before that isolation exists.

## Primary ABI references

- AOSP Bionic `tls_defines.h`: ARM32 TLS slots and TCB reservation.
- AOSP Bionic `docs/elf-tls.md`: DTV, module IDs and general-dynamic access model.
- AOSP Bionic `linker_tls.cpp` / `bionic_elf_tls.cpp`: module registration, generation updates and per-thread TLS allocation.