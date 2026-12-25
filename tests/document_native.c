#include "document.h"
#include <string.h>
#include <zos_sys.h>

static FontDoc font;
static uint8_t baseline[F12_BYTES], tile[ZTS_PIXELS];
volatile uint8_t doc_test_result;

static uint8_t check(void) {
    baseline[0] = 0x81;
    baseline[255u * 12 + 11] = 0x46;
    if (doc_text(&font, baseline, 0) || font.used != 1 || font.slots != 256) return 1;
    doc_read(&font, 0, tile);
    if (tile[0] != 0x81 || !doc_append(&font)) return 2;
    doc_read(&font, 255, tile);
    if (tile[11] != 0x46) return 3;
    /* Consume every remaining RAM page so a candidate cannot replace font. */
    uint8_t pages[32], allocated = 0;
    while (allocated < sizeof(pages) && !palloc(&pages[allocated])) ++allocated;
    if (!doc_game(&font, 8, 0, 0)) return 4;
    while (allocated) pfree(pages[--allocated]);
    doc_read(&font, 255, tile);
    if (font.depth || font.used != 1 || tile[11] != 0x46) return 5;
    /* A 64 KiB 8bpp document reaches the last slot of the fourth bank. */
    if (doc_game(&font, 8, 0, 0) || font.used != 4 || font.palette_size != 256) return 6;
    for (uint8_t bank = 0; bank < 4; ++bank) {
        for (uint16_t i = 0; i < sizeof(tile); ++i) tile[i] = i ^ bank;
        doc_write(&font, 63 + (uint16_t)bank * 64, tile);
    }
    for (uint8_t bank = 0; bank < 4; ++bank) {
        memset(tile, 0, sizeof(tile));
        doc_read(&font, 63 + (uint16_t)bank * 64, tile);
        for (uint16_t i = 0; i < sizeof(tile); ++i)
            if (tile[i] != (i ^ bank)) return 7;
    }
    if (!doc_append(&font)) return 8;
    /* Replacing it with a 4bpp document and growing crosses a page boundary. */
    if (doc_game(&font, 4, 0, 0) || font.used != 2 || font.palette_size != 16) return 9;
    memset(tile, 0x54, sizeof(tile));
    doc_write(&font, 255, tile);
    if (doc_append(&font) || font.slots != 257 || font.used != 3) return 10;
    doc_read(&font, 255, tile);
    if (tile[127] != 0x54) return 11;
    doc_read(&font, 256, tile);
    for (uint16_t i = 0; i < 128; ++i) if (tile[i]) return 12;
    return 0;
}

void doc_test_done(void) { }

int main(void) {
    doc_test_result = check();
    doc_drop(&font);
    doc_test_done();
    return doc_test_result;
}
