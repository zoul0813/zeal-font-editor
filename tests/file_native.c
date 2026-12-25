#include "document.h"
#include "save.h"
#include "video.h"
#include <string.h>
#include <zos_sys.h>
#include <zos_vfs.h>

static FontDoc font;
static uint8_t baseline[F12_BYTES], tile[ZTS_PIXELS], complete, retval;
volatile uint8_t file_test_result;

static uint8_t check(void) {
    zos_stat_t st;
    if (!stat("T:/raw.tag", &st)) {
        zos_dev_t fd = open("T:/raw.bin", O_WRONLY | O_CREAT | O_TRUNC);
        if (fd < 0) return 25;
        /* No font code in this path: reproduce using plain Zeal OS write. */
        for (uint8_t i = 0; i < 12; ++i) {
            uint16_t n = sizeof(tile);
            if (write(fd, tile, &n) || n != sizeof(tile)) return close(fd) ? 26 : 0;
        }
        return close(fd) ? 27 : 0;
    }
    capture_font(baseline);
    if (!stat("T:/fill.bin", &st)) {
        if (doc_text(&font, baseline, 0)) return 21;
        if (!font_save(&font, "T:/full.f12", 0, 0, &complete) || complete) return 22;
        doc_read(&font, 65, tile);
        if (memcmp(tile, baseline + 65u * 12, 12)) return 23;
        return 0;
    }
    if (doc_text(&font, baseline, "T:/short.f12")) return 1;
    doc_read(&font, 0, tile);
    if (tile[0] != 0x81 || tile[11] != 11) return 2;
    doc_read(&font, 2, tile);
    if (memcmp(tile, baseline + 24, 12)) return 3;
    if (!doc_text(&font, baseline, "T:/bad.f12") || !doc_text(&font, baseline, "T:/big.f12")) return 4;
    doc_read(&font, 0, tile);
    if (tile[0] != 0x81) return 5;
    if (!font_save(&font, "A:/unsafe.f12", 0, 0, &complete) || complete) return 6;
    if (!font_save(&font, "T:/keep.f12", 0, 1, &complete) || complete) return 7;
    if (font_save(&font, "T:/new.f12", 0, 0, &complete) || !complete) return 8;
    if (!font_save(&font, "T:/new.f12", 0, 0, &complete) || complete) return 9;
    tile[0] = 0x96;
    doc_write(&font, 0, tile);
    doc_patch(&font, 65, 0, 0x96);
    if (font_save(&font, "T:/new.f12", 0, 1, &complete) || !complete) return 10;
    if (!stat("T:/new.b12", &st)) return 11;
    {
        const char *argv[] = {"T:/new.f12", 0};
        /* The editor and file APIs above did not write font VRAM. Only this
         * explicit disposable-emulator invocation of coreutils may do so. */
        static uint8_t after[F12_BYTES];
        capture_font(after);
        if (memcmp(after, baseline, F12_BYTES)) return 12;
        if (exec(EXEC_PRESERVE_PROGRAM, "A:/setfont", argv, &retval) || retval) return 13;
        capture_font(after);
        if (after[0] != 0x96 || after[12] != 12 || after[24] != baseline[24] || after[65u * 12] != 0x96) return 14;
        {
            uint16_t count = 6;
            if (write(DEV_STDOUT, "\nAAA\n\n", &count)) return 20;
        }
    }
    if (doc_game(&font, 4, "T:/max4.zts", "T:/all.ztp") || font.used != 4 ||
        font.slots != 512 || font.palette_size != 256) return 15;
    doc_read(&font, 511, tile);
    if (tile[127] != 3 || !doc_append(&font)) return 24;
    if (!doc_game(&font, 8, "T:/max8.zts", "T:/bad.ztp") || font.depth != 4) return 16;
    if (font_save(&font, "T:/out4.zts", "T:/out4.ztp", 0, &complete) || !complete) return 17;
    if (doc_game(&font, 8, "T:/max8.zts", "T:/all.ztp") || font.used != 4 ||
        font.slots != 256 || font.palette_size != 256) return 18;
    doc_read(&font, 255, tile);
    if (tile[255] != 255 || !doc_append(&font)) return 28;
    if (font_save(&font, "T:/out8.zts", "T:/out8.ztp", 0, &complete) || !complete) return 19;
    return 0;
}

void file_test_done(void) { }
int main(void) {
    file_test_result = check();
    doc_drop(&font);
    file_test_done();
    return file_test_result;
}
