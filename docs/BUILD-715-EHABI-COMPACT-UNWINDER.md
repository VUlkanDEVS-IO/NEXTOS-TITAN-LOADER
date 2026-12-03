# Build 715 — EHABI compact model-0 integer unwinder

- Added bounded interpretation of core integer unwind opcodes: VSP adjustment, VSP from register, integer register masks, r4-rN/LR pops, r0-r3 mask, ULEB128 stack adjustment and finish.
- Added inline compact descriptor decoding for personality index zero.
- Stack reads are restricted to a caller-supplied mapped stack interval. Unsupported VFP, WMMX and generic-personality opcodes fail explicitly.
- Register state is transactional: failures do not partially update the caller's context.
- Host and ARMHF/QEMU CI exercise restoration, return-PC selection, unsupported instructions and bounds failures.

Limits: not a complete EHABI implementation. External extab personalities, VFP state, search/cleanup phases, _Unwind APIs, __aeabi_unwind_cpp_pr* and cross-DSO C++ exceptions remain missing. Not integrated with loader frame walking; no libc++ compatibility or physical R36S test is claimed.
