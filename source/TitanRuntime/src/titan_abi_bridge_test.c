#include "titan_abi_bridge.h"
#include <stdio.h>

extern int32_t TITAN_GUEST_ABI guest_i32(int32_t, int32_t);
extern uintptr_t TITAN_GUEST_ABI guest_ptr(uintptr_t, int32_t);
extern float TITAN_GUEST_ABI guest_f32(float, float);
extern double TITAN_GUEST_ABI guest_f64(double, double);

int main(void) {
    if (titan_abi_call_i32(guest_i32, 7, 5) != 26) return 1;
    if (titan_abi_call_ptr(guest_ptr, (uintptr_t)0x1000, 32) != (uintptr_t)0x1020) return 2;
    if (titan_abi_call_f32(guest_f32, 2.0f, 1.0f) != 4.0f) return 3;
    if (titan_abi_call_f64(guest_f64, 2.0, 1.0) != 5.0) return 4;
    if (titan_abi_call_i32(0, 1, 2) != INT32_MIN) return 5;
    puts("ARMHF host <-> ARM32 softfp guest ABI test: PASS");
    return 0;
}
