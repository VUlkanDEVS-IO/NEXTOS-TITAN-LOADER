#include "titan_ehabi.h"

#include <limits.h>

static int range_contains(uintptr_t start, uintptr_t end,
                          uintptr_t address, size_t length) {
    if (end < start || address < start || address > end) return 0;
    return length <= (size_t)(end - address);
}

/* Decode a signed PREL31 word relative to the address of that word. */
static int decode_prel31(uint32_t word, uintptr_t place, uintptr_t *out) {
    int64_t offset = (int64_t)(word & 0x7fffffffu);
    if (word & 0x40000000u) offset -= 0x80000000LL;
    if (offset < 0) {
        uint64_t magnitude = (uint64_t)(-offset);
        if (magnitude > place) return -1;
        *out = place - (uintptr_t)magnitude;
    } else {
        if ((uint64_t)offset > (uint64_t)(UINTPTR_MAX - place)) return -1;
        *out = place + (uintptr_t)offset;
    }
    return 0;
}

static int table_bounds(const uint32_t *exidx, size_t count,
                        uintptr_t image_start, uintptr_t image_end,
                        uintptr_t *table_start, size_t *table_bytes) {
    uintptr_t address;
    if (!exidx || !count || image_end <= image_start) return -1;
    if (count > SIZE_MAX / (2u * sizeof(uint32_t))) return -1;
    *table_bytes = count * 2u * sizeof(uint32_t);
    address = (uintptr_t)exidx;
    if ((address & 3u) != 0 ||
        !range_contains(image_start, image_end, address, *table_bytes))
        return -1;
    *table_start = address;
    return 0;
}

int titan_ehabi_validate_exidx(const uint32_t *exidx, size_t count,
                               uintptr_t image_start, uintptr_t image_end,
                               uintptr_t text_start, uintptr_t text_end,
                               size_t *bad_index) {
    uintptr_t table_start;
    size_t table_bytes;
    uintptr_t previous = 0;
    if (bad_index) *bad_index = SIZE_MAX;
    if (text_end <= text_start ||
        table_bounds(exidx, count, image_start, image_end,
                     &table_start, &table_bytes) != 0) return -1;
    (void)table_bytes;
    for (size_t i = 0; i < count; ++i) {
        const uint32_t *entry = exidx + i * 2u;
        uintptr_t function;
        uintptr_t word_place = table_start + i * 2u * sizeof(uint32_t);
        if (decode_prel31(entry[0], word_place, &function) != 0 ||
            function < text_start || function >= text_end ||
            (i != 0 && function <= previous)) {
            if (bad_index) *bad_index = i;
            return -2;
        }
        previous = function;

        /* 1 is EXIDX_CANTUNWIND. Bit 31 denotes inline compact data.
         * Otherwise word 1 is a PREL31 pointer to an external .ARM.extab. */
        if (entry[1] != 1u && (entry[1] & 0x80000000u) == 0) {
            uintptr_t extab;
            uintptr_t extab_place = word_place + sizeof(uint32_t);
            if (decode_prel31(entry[1], extab_place, &extab) != 0 ||
                (extab & 3u) != 0 ||
                !range_contains(image_start, image_end, extab,
                                sizeof(uint32_t))) {
                if (bad_index) *bad_index = i;
                return -3;
            }
        }
    }
    return 0;
}

const uint32_t *titan_ehabi_find_exidx(const uint32_t *exidx, size_t count,
                                      uintptr_t image_start, uintptr_t image_end,
                                      uintptr_t text_start, uintptr_t text_end,
                                      uintptr_t pc, uintptr_t *function_start) {
    uintptr_t table_start;
    size_t table_bytes;
    size_t low = 0, high = count;
    if (function_start) *function_start = 0;
    if (text_end <= text_start ||
        table_bounds(exidx, count, image_start, image_end,
                     &table_start, &table_bytes) != 0 ||
        pc < text_start || pc >= text_end) return NULL;
    (void)table_bytes;
    while (low < high) {
        size_t middle = low + (high - low) / 2u;
        uintptr_t function;
        uintptr_t place = table_start + middle * 2u * sizeof(uint32_t);
        if (decode_prel31(exidx[middle * 2u], place, &function) != 0)
            return NULL;
        if (function <= pc) low = middle + 1u;
        else high = middle;
    }
    if (low == 0) return NULL;
    size_t index = low - 1u;
    uintptr_t function;
    if (decode_prel31(exidx[index * 2u],
                      table_start + index * 2u * sizeof(uint32_t),
                      &function) != 0) return NULL;
    if (function_start) *function_start = function;
    return exidx + index * 2u;
}
