#ifndef TITAN_ABI_BRIDGE_H
#define TITAN_ABI_BRIDGE_H

#include <stdint.h>

#if defined(__arm__) && defined(__GNUC__)
/* AAPCS base PCS: floating-point arguments/results use core registers/stack. */
#define TITAN_GUEST_ABI __attribute__((pcs("aapcs")))
#else
#define TITAN_GUEST_ABI
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef int32_t (TITAN_GUEST_ABI *TitanGuestI32Fn)(int32_t, int32_t);
typedef uintptr_t (TITAN_GUEST_ABI *TitanGuestPtrFn)(uintptr_t, int32_t);
typedef float (TITAN_GUEST_ABI *TitanGuestF32Fn)(float, float);
typedef double (TITAN_GUEST_ABI *TitanGuestF64Fn)(double, double);

/*
 * These wrappers establish a typed call boundary from the ARMHF host PCS to
 * ARM Android's AAPCS base PCS. They do not translate pointers, structs,
 * varargs, JNI handles, callbacks, TLS, or Bionic state.
 */
int32_t titan_abi_call_i32(TitanGuestI32Fn fn, int32_t a, int32_t b);
uintptr_t titan_abi_call_ptr(TitanGuestPtrFn fn, uintptr_t p, int32_t n);
float titan_abi_call_f32(TitanGuestF32Fn fn, float a, float b);
double titan_abi_call_f64(TitanGuestF64Fn fn, double a, double b);

#ifdef __cplusplus
}
#endif
#endif
