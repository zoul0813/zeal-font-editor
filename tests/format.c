#include "format.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    static const uint8_t depths[] = {1, 2, 4, 8};
    uint8_t original[256], packed[256], decoded[256];
    assert(!zts_stride(0) && !zts_limit(3) && !zts_slots(5, 100));
    assert(!f12_size_valid(0) && !f12_size_valid(1) && !f12_size_valid(3084));
    assert(f12_size_valid(12) && f12_size_valid(3060) && f12_size_valid(3072));
    assert(ztp_entries(2) == 1 && ztp_entries(18) == 9 && ztp_entries(512) == 256);
    assert(!ztp_entries(0) && !ztp_entries(513) && !ztp_entries(514));
    for (int i = 0; i != 4; ++i) {
        uint8_t depth = depths[i];
        uint16_t stride = zts_stride(depth), limit = zts_limit(depth);
        uint32_t max = (uint32_t)stride * limit;
        memset(packed, 0xbd, sizeof packed);
        for (int j = 0; j < 256; ++j) original[j] = j & ((1 << depth) - 1);
        zts_pack(depth, original, packed);
        switch (depth) {
        case 1: assert(packed[0] == 0x55); break;
        case 2: assert(packed[0] == 0x1b); break;
        case 4: assert(packed[0] == 0x01 && packed[7] == 0xef); break;
        case 8: assert(!memcmp(original, packed, sizeof packed)); break;
        }
        if (stride < 256) assert(packed[stride] == 0xbd);
        zts_unpack(depth, packed, decoded);
        assert(!memcmp(original, decoded, sizeof original));
        assert(zts_slots(depth, stride) == 1);
        assert(zts_slots(depth, max) == limit);
        assert(!zts_slots(depth, 0) && !zts_slots(depth, max - 1) && !zts_slots(depth, max + stride));
        assert(zts_pages(depth, 1) == 1);
        assert(zts_pages(depth, limit) == max / DOC_PAGE_BYTES);
        assert(!zts_pages(depth, limit + 1));
    }
    puts("PASS: SDK packing, 64 KiB boundaries, F12 and RGB565 sizes");
    return 0;
}
