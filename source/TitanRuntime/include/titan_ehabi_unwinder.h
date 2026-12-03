#ifndef TITAN_EHABI_UNWINDER_H
#define TITAN_EHABI_UNWINDER_H
#include <stddef.h>
#include <stdint.h>
typedef struct TitanEhabiContext { uint32_t r[16]; uintptr_t vsp; } TitanEhabiContext;
typedef enum TitanEhabiUnwindResult {
 TITAN_EHABI_UNWIND_OK=0, TITAN_EHABI_UNWIND_BAD_ARGUMENT=-1,
 TITAN_EHABI_UNWIND_UNSUPPORTED=-2, TITAN_EHABI_UNWIND_STACK_BOUNDS=-3,
 TITAN_EHABI_UNWIND_MALFORMED=-4, TITAN_EHABI_UNWIND_NO_FINISH=-5
} TitanEhabiUnwindResult;
/* Bounded integer/core subset of EHABI compact-model-0. */
TitanEhabiUnwindResult titan_ehabi_unwind_opcodes(const uint8_t*,size_t,uintptr_t,uintptr_t,TitanEhabiContext*);
TitanEhabiUnwindResult titan_ehabi_unwind_compact0(uint32_t,uintptr_t,uintptr_t,TitanEhabiContext*);
#endif
