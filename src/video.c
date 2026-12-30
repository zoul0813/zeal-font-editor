#include "suite_ui.h"
#include "zeal_ui_suite.h"
static void suite_init(void);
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
void cursor_transfer(void *target, word x, word y, byte w, byte h, byte *data, byte store) {
    word address = y * 320u + x;
    (void)target;
    while (h--) {
        word offset = address & (PAGE_BYTES - 1), room = PAGE_BYTES - offset;
        byte page = BITMAP_PAGE + (address >> 14);
        if (w > room) {
            window_copy(page, offset, data, room, store);
            window_copy(page + 1, 0, data + room, w - room, store);
        } else window_copy(page, offset, data, w, store);
        address += 320;
        data += 8;
    }
}
static byte line[320];
void box(word x, byte y, word w, byte h, byte ink) {
    if (!video_visible(x, y, w, h)) return;
    memset(line, ink, w);
    while (h--) span(x, y++, line, w);
}
void outline(word x, byte y, word w, byte h, byte ink) {
    zui_rect r = {x,y,w,h};
    zui_frame(&editor_ui, r, ink);
}
void video_palette(const word *colors, byte exact) {
    window_copy(VIDEO_PAGE, VID_MEM_PALETTE_OFFSET, (void *)colors, 512, 1);
    for (word i = 0; i < 256; ++i) display_index[i] = i;
    if (exact) return;
    window_copy(VIDEO_PAGE, VID_MEM_PALETTE_OFFSET + 2 * BG, (void *)zui_suite_theme.rgb565, sizeof(zui_suite_theme.rgb565), 1);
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
    suite_init();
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
char *decimal(char *s, word n) {
    s[3] = 0;
    for (byte i = 3; i;) { s[--i] = '0' + n % 10; n /= 10; }
    return s;
}


zui editor_ui;
static void adapter_fill(void *target, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t c) {
    (void)target;
    box(x, y, w, h, c);
}
static void adapter_write(void *target, uint16_t x, uint16_t y, const uint8_t *data, uint16_t w) {
    (void)target;
    span(x, y, data, w);
}
static void adapter_frame(void *target, word x, word y, word w, word h, byte ink) {
    (void)target;
    box(x, y, w, 1, ink);
    if (h < 2) return;
    box(x, y + h - 1, w, 1, ink);
    if (h < 3) return;
    box(x, y + 1, 1, h - 2, ink);
    if (w > 1) box(x + w - 1, y + 1, 1, h - 2, ink);
}
static const zui_renderer adapter = {adapter_fill, adapter_write, adapter_frame};
static void suite_init(void) { zui_init(&editor_ui, &zui_suite_theme, &adapter, 0, 320, 200, line, 320); }
void label(uint16_t x, uint8_t y, const char *s, byte ink, byte paper) {
    zui_label(&editor_ui, x, y, s, ink, paper);
}
void suite_button(uint16_t x, uint8_t y, uint16_t w, const char *text, uint8_t active) {
    zui_rect area = {x, y, w, 12};
    zui_button(&editor_ui, area, text, active);
}
void suite_dialog(uint16_t x, uint8_t y, uint16_t w, uint8_t h, const char *title) {
    zui_rect area = {x, y, w, h};
    zui_dialog(&editor_ui, area, title);
}
