#include "video.h"
#include "window.h"
#include <string.h>
#include <zos_vfs.h>
#include <zos_video.h>
#include <zvb_gfx.h>
#include <zvb_hardware.h>

#define VIDEO_PAGE (VID_MEM_PHYS_ADDR_START >> 14)
#define BITMAP_PAGE (VID_MEM_TILESET_ADDR >> 14)
#define PAGE_BYTES 16384u
static word original[256];
static gfx_context gfx;
byte display_index[256];

void capture_font(byte *dst) {
    for (word n = 0; n < 3072; n += 256)
        window_copy(VIDEO_PAGE, VID_MEM_FONT_OFFSET + n, dst + n, 256, 0);
}
static word clip_left, clip_right;
static byte clip_top, clip_bottom;
void video_clip(word x, byte y, word w, byte h) {
    clip_left = x; clip_right = x + w; clip_top = y; clip_bottom = y + h;
}
byte video_visible(word x, byte y, word w, byte h) {
    return !clip_bottom || (y < clip_bottom && y + h > clip_top &&
        x < clip_right && x + w > clip_left);
}
void span(word x, byte y, const byte *pixels, word width) {
    if (clip_bottom) {
        if (!video_visible(x, y, width, 1)) return;
        if (x < clip_left) { pixels += clip_left - x; width -= clip_left - x; x = clip_left; }
        if (x + width > clip_right) width = clip_right - x;
    }
    word address = (word)y * 320u + x;
    word offset = address & (PAGE_BYTES - 1), first = PAGE_BYTES - offset;
    byte page = BITMAP_PAGE + (address >> 14);
    if (first < width) {
        window_copy(page++, offset, (void *)pixels, first, 1);
        width -= first;
        pixels += first;
        offset = 0;
    }
    window_copy(page, offset, (void *)pixels, width, 1);
}
static byte line[320];
void box(word x, byte y, word w, byte h, byte ink) {
    if (!video_visible(x, y, w, h)) return;
    memset(line, ink, w);
    while (h--) span(x, y++, line, w);
}
void outline(word x, byte y, word w, byte h, byte ink) {
    box(x, y, w, 1, ink);
    box(x, y + h - 1, w, 1, ink);
    box(x, y + 1, 1, h - 2, ink);
    box(x + w - 1, y + 1, 1, h - 2, ink);
}
void video_palette(const word *colors, byte exact) {
    static const word theme[] = {0x10c5, 0x21a9, 0x42ae, 0xef9e, 0x46f7, 0xfe67};
    window_copy(VIDEO_PAGE, VID_MEM_PALETTE_OFFSET, (void *)colors, 512, 1);
    for (word i = 0; i < 256; ++i) display_index[i] = i;
    if (exact) return;
    window_copy(VIDEO_PAGE, VID_MEM_PALETTE_OFFSET + 2 * BG, (void *)theme, sizeof(theme), 1);
    for (word i = BG; i < 256; ++i) {
        word best = 65535;
        for (word j = 0; j < BG; ++j) {
            int r = (colors[i] >> 11) - (colors[j] >> 11);
            int g = ((colors[i] >> 5) & 63) - ((colors[j] >> 5) & 63);
            int b = (colors[i] & 31) - (colors[j] & 31);
            word d = 4 * (r * r + b * b) + g * g;
            if (d < best) { best = d; display_index[i] = j; }
        }
    }
}
void video_start(void) {
    byte border = BG;
    window_copy(VIDEO_PAGE, VID_MEM_PALETTE_OFFSET, original, 512, 0);
    gfx_enable_screen(0);
    gfx_initialize(ZVB_CTRL_VID_MODE_BITMAP_320_MODE, &gfx);
    window_copy(BITMAP_PAGE + 3, PAGE_BYTES - 1, &border, 1, 1);
    box(0, 0, 320, 200, BG);
    gfx_enable_screen(1);
}
void video_stop(void) {
    ioctl(DEV_STDOUT, CMD_RESET_SCREEN, 0);
    window_copy(VIDEO_PAGE, VID_MEM_PALETTE_OFFSET, original, 512, 1);
}
/* Original 5x7 UI lettering. Row masks, high bit on the left. */
static const char letters[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-+./:*[]?<>=";
static const byte font[][7] = {
 {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{15,16,16,16,16,16,15},
 {28,18,17,17,17,18,28},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
 {14,17,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},
 {7,2,2,2,2,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
 {17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},
 {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
 {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
 {17,17,17,17,10,10,4},{17,17,17,21,21,27,17},{17,17,10,4,10,17,17},
 {17,17,10,4,4,4,4},{31,1,2,4,8,16,31},
 {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,6,8,16,31},
 {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
 {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
 {14,17,17,15,1,1,14},{0,0,0,31,0,0,0},{0,4,4,31,4,4,0},
 {0,0,0,0,0,12,12},{1,2,2,4,8,8,16},{0,12,12,0,12,12,0},
 {0,21,14,31,14,21,0},{14,8,8,8,8,8,14},{14,2,2,2,2,2,14},
 {14,17,1,6,4,0,4},{2,4,8,16,8,4,2},{8,4,2,1,2,4,8},{0,0,31,0,31,0,0}
};
void label(word x, byte y, const char *s, byte ink, byte paper) {
    byte ids[53], count = 0;
    if (!video_visible(x, y, strlen(s) * 6, 7)) return;
    while (*s && x + (word)(count + 1) * 6 <= 320) {
        char c = *s++;
        const char *p;
        if (c >= 'a' && c <= 'z') c -= 32;
        p = strchr(letters, c);
        ids[count++] = p ? p - letters : 255;
    }
    for (byte row = 0; row < 7 && count; ++row) {
        word n = 0;
        for (byte i = 0; i < count; ++i) {
            byte flags = ids[i] == 255 ? 0 : font[ids[i]][row];
            for (byte mask = 16; mask; mask >>= 1) line[n++] = flags & mask ? ink : paper;
            line[n++] = paper;
        }
        span(x, y + row, line, n);
    }
}
char *decimal(char *s, word n) {
    s[3] = 0;
    for (byte i = 3; i;) { s[--i] = '0' + n % 10; n /= 10; }
    return s;
}
