#include "format.h"
#include <string.h>

uint16_t zts_stride(uint8_t depth) {
    switch (depth) {
    case 1: return 32;
    case 2: return 64;
    case 4: return 128;
    case 8: return 256;
    default: return 0;
    }
}

uint16_t zts_limit(uint8_t depth) {
    return depth == 8 ? 256 : zts_stride(depth) ? 512 : 0;
}

uint16_t zts_slots(uint8_t depth, uint32_t size) {
    uint16_t stride = zts_stride(depth), limit = zts_limit(depth);
    if (!stride || !size || size > (uint32_t)stride * limit ||
        (size & (stride - 1))) return 0;
    return size / stride;
}

uint8_t zts_pages(uint8_t depth, uint16_t slots) {
    uint16_t stride = zts_stride(depth);
    if (!stride || !slots || slots > zts_limit(depth)) return 0;
    /* Byte offset of the last slot always fits in 16 bits, even at 64 KiB. */
    return 1 + (((slots - 1) * stride) >> 14);
}

uint8_t f12_size_valid(uint32_t size) {
    return size && size <= F12_BYTES && !(size % F12_ROWS);
}

uint16_t ztp_entries(uint32_t size) {
    return size && size <= 2 * ZTP_ENTRIES && !(size & 1) ? (uint16_t)(size >> 1) : 0;
}

/* SDK order: leftmost pixel in the most significant bits. Callers provide
 * non-overlapping buffers of at least zts_stride(depth) and 256 bytes. */
void zts_pack(uint8_t depth, const uint8_t *pixels, uint8_t *raw) {
    uint16_t stride = zts_stride(depth);
    if (!stride) return;
    if (depth == 8) { memcpy(raw, pixels, ZTS_PIXELS); return; }
    uint8_t mask = (1u << depth) - 1;
    while (stride--) {
        uint8_t out = 0;
        for (uint8_t bits = 0; bits < 8; bits += depth)
            out = (out << depth) | (*pixels++ & mask);
        *raw++ = out;
    }
}

void zts_unpack(uint8_t depth, const uint8_t *raw, uint8_t *pixels) {
    uint16_t stride = zts_stride(depth);
    if (!stride) return;
    if (depth == 8) { memcpy(pixels, raw, ZTS_PIXELS); return; }
    uint8_t mask = (1u << depth) - 1;
    while (stride--) {
        uint8_t in = *raw++;
        for (uint8_t bits = 0; bits < 8; bits += depth) {
            *pixels++ = (in >> (8 - depth)) & mask;
            in <<= depth;
        }
    }
}
