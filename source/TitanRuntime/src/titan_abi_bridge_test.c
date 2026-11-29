#include "titan_abi_bridge.h"
#include <math.h>
#include <stdio.h>

static int32_t TITAN_GUEST_ABI guest_i32(int32_t a, int32_t b) {
    return a * 3 + b;
}
static uintptr_t TITAN_GUEST_ABI guest_ptr(uintptr_t p, int32_t n) {
    return p + (uintptr_t)n;
}
static float TITAN_GUEST_ABI guest_f32(float a, float b) {
    return a * 1.5f + b;
}
static double TITAN_GUEST_ABI guest_f64(double a, double b) {
    return a * 2.0 + b;
}

int main(void) {
    if (titan_abi_call_i32(guest_i32, 7, 5) != 26) return 1;
    if (titan_abi_call_ptr(guest_ptr, (uintptr_t)0x1000, 32) != (uintptr_t)0x1020) return 2;
    if (fabsf(titan_abi_call_f32(guest_f32, 2.0f, 1.0f) - 4.0f) > 0.0001f) return 3;
    if (fabs(titan_abi_call_f64(guest_f64, 2.0, 1.0) - 5.0) > 0.000001) return 4;
    if (titan_abi_call_i32(0, 1, 2) != INT32_MIN) return 5;
    puts("ARM AAPCS guest-call boundary test: PASS");
    return 0;
}
