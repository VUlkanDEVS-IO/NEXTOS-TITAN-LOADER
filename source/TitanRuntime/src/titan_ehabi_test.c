#include "titan_ehabi.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

static uint32_t image[128];

static uint32_t prel31(uintptr_t place, uintptr_t target) {
    int64_t delta = (int64_t)target - (int64_t)place;
    return (uint32_t)delta & 0x7fffffffu;
}

static void make_valid(void) {
    memset(image, 0, sizeof(image));
    uint32_t *table = &image[16];
    table[0] = prel31((uintptr_t)&table[0], (uintptr_t)&image[4]);
    table[1] = 0x80000000u; /* inline compact model */
    table[2] = prel31((uintptr_t)&table[2], (uintptr_t)&image[8]);
    table[3] = 1u;           /* CANTUNWIND */
    table[4] = prel31((uintptr_t)&table[4], (uintptr_t)&image[12]);
    table[5] = prel31((uintptr_t)&table[5], (uintptr_t)&image[40]);
    image[40] = 0x00000000u; /* extab first word */
}

int main(void) {
    uint32_t *table;
    size_t bad = 0;
    uintptr_t start = (uintptr_t)image;
    uintptr_t end = start + sizeof(image);
    uintptr_t function = 0;
    const uint32_t *found;

    make_valid();
    table = &image[16];
    if (titan_ehabi_validate_exidx(table, 3, start, end, &bad) != 0) return 1;
    found = titan_ehabi_find_exidx(table, 3, start, end,
                                   (uintptr_t)&image[9], &function);
    if (found != &table[2] || function != (uintptr_t)&image[8]) return 2;
    found = titan_ehabi_find_exidx(table, 3, start, end,
                                   (uintptr_t)&image[13], &function);
    if (found != &table[4] || function != (uintptr_t)&image[12]) return 3;
    if (titan_ehabi_find_exidx(table, 3, start, end,
                               (uintptr_t)&image[3], NULL) != NULL) return 4;
    if (titan_ehabi_validate_exidx(NULL, 3, start, end, &bad) == 0) return 5;
    if (titan_ehabi_validate_exidx(table, 0, start, end, &bad) == 0) return 6;

    /* Duplicate/out-of-order function starts are rejected at exact index. */
    table[2] = prel31((uintptr_t)&table[2], (uintptr_t)&image[4]);
    if (titan_ehabi_validate_exidx(table, 3, start, end, &bad) != -2 ||
        bad != 1u) return 7;

    make_valid();
    table[5] = prel31((uintptr_t)&table[5], end + 16u);
    if (titan_ehabi_validate_exidx(table, 3, start, end, &bad) != -3 ||
        bad != 2u) return 8;

    make_valid();
    if (titan_ehabi_validate_exidx(table, 3, start,
                                   (uintptr_t)table + 8u, &bad) == 0) return 9;
    puts("ARM EHABI exidx validation and binary lookup: PASS");
    return 0;
}
