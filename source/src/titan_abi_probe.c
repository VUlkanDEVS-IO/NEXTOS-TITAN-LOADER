#include <stdint.h>
#include <stdio.h>

#if defined(__arm__)
#define ARCH_NAME "ARM32"
#else
#define ARCH_NAME "host"
#endif

int main(void) {
    const uint16_t endian_test = 1;
    const char *endian = (*(const uint8_t *)&endian_test) ? "little-endian" : "big-endian";

    printf("Royale Offline / NextOS Titan ABI probe\n");
    printf("architecture=%s\n", ARCH_NAME);
    printf("pointer_bits=%u\n", (unsigned)(sizeof(void *) * 8u));
    printf("endianness=%s\n", endian);
#if defined(__ARM_PCS_VFP)
    puts("float_abi=hard-float");
#elif defined(__arm__)
    puts("float_abi=soft-or-softfp");
#else
    puts("float_abi=host-default");
#endif
    puts("status=probe-only; Titan runtime is not integrated");
    return 0;
}

[executed on device: SnyX-PC (cde0589c-0418-41c7-a0c5-371e66fb4eb6)]