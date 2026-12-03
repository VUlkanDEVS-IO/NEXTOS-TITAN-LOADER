#ifndef TITAN_EHABI_H
#define TITAN_EHABI_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Validate an ARM EHABI .ARM.exidx table inside one mapped ELF image.
 * PREL31 function starts must be strictly increasing and lie in executable
 * text. Compact descriptors and CANTUNWIND are accepted; external extab
 * references must point to a word inside the mapped image.
 * This validates the index only; it does not execute unwind bytecode. */
int titan_ehabi_validate_exidx(const uint32_t *exidx, size_t count,
                               uintptr_t image_start, uintptr_t image_end,
                               uintptr_t text_start, uintptr_t text_end,
                               size_t *bad_index);

/* Find the greatest function-start entry not greater than pc.
 * Caller must validate the table first. Returns NULL when pc is outside
 * executable text or no entry precedes it. */
const uint32_t *titan_ehabi_find_exidx(const uint32_t *exidx, size_t count,
                                      uintptr_t image_start, uintptr_t image_end,
                                      uintptr_t text_start, uintptr_t text_end,
                                      uintptr_t pc, uintptr_t *function_start);

#ifdef __cplusplus
}
#endif
#endif
