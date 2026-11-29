/* Freestanding guest object: intentionally no host libc/system headers. */
typedef signed int titan_i32;
typedef unsigned int titan_uptr;
#define TITAN_GUEST_ABI __attribute__((pcs("aapcs")))

titan_i32 TITAN_GUEST_ABI guest_i32(titan_i32 a, titan_i32 b) {
    return a * 3 + b;
}
titan_uptr TITAN_GUEST_ABI guest_ptr(titan_uptr p, titan_i32 n) {
    return p + (titan_uptr)n;
}
float TITAN_GUEST_ABI guest_f32(float a, float b) {
    return a * 1.5f + b;
}
double TITAN_GUEST_ABI guest_f64(double a, double b) {
    return a * 2.0 + b;
}
