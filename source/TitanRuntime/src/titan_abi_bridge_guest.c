#include "titan_abi_bridge.h"

/* Compiled as a separate softfp object to model the APK's base AAPCS ABI. */
int32_t TITAN_GUEST_ABI guest_i32(int32_t a, int32_t b) {
    return a * 3 + b;
}
uintptr_t TITAN_GUEST_ABI guest_ptr(uintptr_t p, int32_t n) {
    return p + (uintptr_t)n;
}
float TITAN_GUEST_ABI guest_f32(float a, float b) {
    return a * 1.5f + b;
}
double TITAN_GUEST_ABI guest_f64(double a, double b) {
    return a * 2.0 + b;
}
