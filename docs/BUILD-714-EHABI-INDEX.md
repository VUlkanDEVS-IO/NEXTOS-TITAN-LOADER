# Build 714 — ARM EHABI .ARM.exidx index validation

**Scope:** structural validation and safe lookup of ARM EHABI exception index tables  
**Target:** ARM32 / ARMHF and Android ARM32 ELF modules

## Implemented

- Decode signed PREL31 offsets without undefined signed shifts or integer overflow.
- Validate the exidx table itself is aligned and fully inside the mapped ELF image.
- Require function starts to be strictly increasing and inside the executable text range, while the exidx table and extab pointers remain bounded by the full mapped image.
- Accept EXIDX_CANTUNWIND and inline compact descriptors.
- Validate external PREL31 .ARM.extab pointers for alignment and in-image bounds.
- Binary-search the greatest function start not greater than a supplied PC, and reject PCs outside executable text (including data-segment addresses).
- Keep lookup bounded to a supplied image range; never pass guest metadata to the host unwinder.

## Validation

Host and ARMHF/QEMU self-tests exercise valid mixed tables, PC lookup, before-first-entry behavior, null/empty tables, duplicate or unsorted function starts, out-of-image extab references and truncated image bounds.

## Explicit limitations

This build does not interpret EHABI unwind bytecode, execute personality routines, implement `_Unwind_*`/`__aeabi_unwind_cpp_pr*`, propagate C++ exceptions across shared libraries, or complete the ARM32 C++ ABI. It does not prove `libc++_shared.so` can run. The existing native loader's per-module exidx exposure is still only table discovery; full guest unwinding remains a later task.
