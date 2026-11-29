#include "titan_abi_bridge.h"

int32_t titan_abi_call_i32(TitanGuestI32Fn fn, int32_t a, int32_t b) {
    return fn ? fn(a, b) : INT32_MIN;
}

uintptr_t titan_abi_call_ptr(TitanGuestPtrFn fn, uintptr_t p, int32_t n) {
    return fn ? fn(p, n) : (uintptr_t)0;
}

float titan_abi_call_f32(TitanGuestF32Fn fn, float a, float b) {
    return fn ? fn(a, b) : 0.0f;
}

double titan_abi_call_f64(TitanGuestF64Fn fn, double a, double b) {
    return fn ? fn(a, b) : 0.0;
}
