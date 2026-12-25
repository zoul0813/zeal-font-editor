/* Native layout preview. Fixture data and file stubs are not release features. */
#include "video.h"
#include <zos_keyboard.h>
#include <zos_vfs.h>

static byte vram_font[3072], fixture[256];
static word colors[256];
static byte game, cx, cy, bank, grid = 1, dirty, focus;
static byte started, browsing, notice, running = 1;
static byte ink = 1;
static word glyph = 65, candidate;
enum { LEFT, RIGHT, UP, DOWN, PREV, NEXT, FIRST, LAST, BROWSE, PICK, CANCEL, QUIT, START,
       PAINT, CLEAR, TOGGLE_GRID, PAGE_COLORS, SWAP_FOCUS, FILE_STUB, HELP,
       TEXT_FIXTURE, GAME_FIXTURE };
static char digits[4];
static byte side(void) { return game ? 16 : 8; }
static byte height(void) { return game ? 16 : 12; }
static byte pitch(void) { return game ? 9 : 12; }
static word px(byte x) { return (game ? 8 : 32) + (word)x * pitch(); }
static byte py(byte y) { return 28 + y * pitch(); }

static byte pixel(word id, byte x, byte y) {
    if (!game) return (vram_font[id * 12 + y] >> (7 - x)) & 1;
    if (id == 65) return fixture[y * 16 + x];
    if (x == (id & 15) || y == (id >> 4)) return (byte)id;
    return 0;
}
static byte color(word id, byte x, byte y) {
    return display_index[pixel(id, x, y)];
}
static void cell(byte x, byte y, byte cursor) {
    byte p = pitch();
    box(px(x), py(y), p, p, grid ? EDGE : color(glyph, x, y));
    if (grid) box(px(x) + 1, py(y) + 1, p - 1, p - 1, color(glyph, x, y));
    if (cursor && !focus) outline(px(x), py(y), p, p, GOLD);
}
static void thumbnail(word id, word x, byte y) {
    byte pixels[16], w = side();
    for (byte j = 0; j < height(); ++j) {
        for (byte i = 0; i < w; ++i) pixels[i] = color(id, i, j);
        span(x, y + j, pixels, w);
    }
}
static void id_label(word id, word x, byte y, byte paper) {
    char name[] = "[ ]";
    label(x, y, "GLYPH", MINT, paper);
    label(x + 36, y, decimal(digits, id), WHITE, paper);
    if (id > 32 && id < 127) {
        name[1] = id;
        label(x + 60, y, name, WHITE, paper);
    }
}
static void samples(void) {
    thumbnail(glyph, 174, 64);
    for (byte i = 0; i < 5; ++i) thumbnail(i == 2 ? glyph : "AB CD"[i], 202 + 19 * i, 64);
}
static void swatch(byte i) {
    word x = 174 + (i & 15) * 8;
    byte y = 100 + ((i & 127) >> 4) * 8;
    box(x, y, 8, 8, PANEL);
    box(x + 1, y + 1, 6, 6, display_index[i]);
    if (i == ink) outline(x, y, 8, 8, focus ? GOLD : MINT);
}
static void palette_panel(void) {
    if (!game) { label(174, 93, "1BPP / 256 GLYPHS", MINT, PANEL); return; }
    label(174, 88, bank ? "PALETTE 2/2  [128-255]" : "PALETTE 1/2  [000-127]", MINT, PANEL);
    for (word i = (word)bank * 128, end = i + 128; i < end; ++i) swatch(i);
}
static void footer(void) {
    box(0, 180, 320, 20, PANEL);
    label(8, 181, game ? "NEW GAME / PREVIEW FIXTURE" : "CURRENT VRAM / PREVIEW COPY", MINT, PANEL);
    label(190, 181, "INK", WHITE, PANEL);
    label(213, 181, decimal(digits, ink), WHITE, PANEL);
    if (dirty) label(270, 181, "EDITED", GOLD, PANEL);
    label(8, 191, "F3 GLYPHS   SPACE PAINT   F1 HELP   N START", WHITE, PANEL);
}
static void canvas(void) {
    box(0, 0, 320, 200, BG);
    box(0, 0, 320, 18, PANEL);
    label(8, 5, "FILE   EDIT   GLYPH   PALETTE   VIEW", MINT, PANEL);
    label(248, 5, "PREVIEW", WHITE, PANEL);
    if (dirty) label(304, 5, "*", GOLD, PANEL);
    box(164, 28, 148, 144, PANEL);
    id_label(glyph, 174, 35, PANEL);
    label(174, 48, game ? "16X16 GAME / 8BPP" : "8X12 TEXT / 1BPP", WHITE, PANEL);
    for (byte y = 0; y < height(); ++y)
        for (byte x = 0; x < side(); ++x) cell(x, y, x == cx && y == cy);
    samples();
    palette_panel();
    footer();
}
static void browser_item(word id, byte selected) {
    byte i = id & 127;
    word x = 16 + (i & 15) * 18;
    byte y = 22 + (i >> 4) * 18;
    outline(x, y, 18, 18, selected ? GOLD : PANEL);
}
static void browser_footer(void) {
    word base = candidate & 128;
    box(0, 173, 320, 27, PANEL);
    id_label(candidate, 16, 177, PANEL);
    label(238, 177, base ? "PAGE 2/2" : "PAGE 1/2", MINT, PANEL);
    label(16, 189, "ARROWS MOVE   ENTER SELECT   ESC CANCEL", WHITE, PANEL);
}
static void browser(void) {
    word base = candidate & 128;
    box(0, 18, 320, 182, BG);
    box(16, 22, 288, 144, PANEL);
    for (word i = 0; i < 128; ++i) {
        word x = 16 + (i & 15) * 18;
        byte y = 22 + (i >> 4) * 18;
        thumbnail(i + base, x + (game ? 1 : 5), y + (game ? 1 : 3));
    }
    browser_item(candidate, 1);
    browser_footer();
}
static void launch(void) {
    box(0, 0, 320, 200, BG);
    box(0, 0, 320, 18, PANEL);
    label(8, 5, "ZEAL FONT EDITOR", MINT, PANEL);
    box(32, 44, 256, 94, PANEL);
    label(48, 59, "1  CURRENT VRAM FONT", GOLD, PANEL);
    label(48, 76, "2  NEW GAME FONT [8BPP FIXTURE]", MINT, PANEL);
    label(48, 93, "O  OPEN FILE [STUB]", WHITE, PANEL);
    label(48, 115, "NATIVE PREVIEW / FILES DISABLED", WHITE, PANEL);
    label(32, 155, "Q EXIT TO SHELL", WHITE, BG);
}
static void message(byte kind) {
    notice = kind;
    box(28, 63, 264, 63, PANEL);
    outline(28, 63, 264, 63, EDGE);
    if (kind == 1) label(39, 79, "FILE CONTROLS ARE PREVIEW STUBS", GOLD, PANEL);
    else {
        label(39, 72, "ARROWS MOVE / SPACE PAINTS", MINT, PANEL);
        label(39, 84, "TAB PALETTE / P PAGE / G GRID", WHITE, PANEL);
        label(39, 96, "F3 GLYPHS / PGUP PGDN STEP", WHITE, PANEL);
    }
    label(39, 111, "ESC RETURN", WHITE, PANEL);
}
static void start(byte mode) {
    game = mode;
    glyph = 65;
    cx = cy = bank = focus = dirty = 0;
    ink = game ? 127 : 1;
    for (word i = 0; i < 256; ++i) {
        byte r = (i >> 5) * 4, g = ((i >> 2) & 7) * 9, b = (i & 3) * 10;
        colors[i] = ((word)r << 11) | ((word)g << 5) | b;
    }
    colors[0] = 0x0022;
    if (!game) colors[1] = 0xffdf;
    for (byte y = 0; y < 16; ++y)
        for (byte x = 0; x < 16; ++x) {
            byte left = y < 5 ? 6 - (y >> 1) : 3;
            fixture[(word)y * 16 + x] = y && y < 15 &&
                ((x >= left && x < left + 3) || (x <= 15 - left && x > 12 - left) ||
                 (y >= 8 && y <= 10 && x > left && x < 15 - left)) ? (byte)(24 + y * 12 + x) : 0;
        }
    video_palette(colors, 0);
    started = 1;
    canvas();
}
static void move(int dx, int dy) {
    int x = cx + dx, y = cy + dy;
    if (focus) {
        byte old = ink;
        int n = (ink & 127) + dx + dy * 16;
        if (n < 0 || n > 127) return;
        ink = n + bank * 128;
        swatch(old);
        swatch(ink);
        footer();
    } else if (x >= 0 && x < side() && y >= 0 && y < height()) {
        cell(cx, cy, 0);
        cx = x;
        cy = y;
        cell(cx, cy, 1);
    }
}
static void edit_pixel(byte value) {
    if (game && glyph != 65) return;
    if (pixel(glyph, cx, cy) == value) return;
    if (game) fixture[(word)cy * 16 + cx] = value;
    else {
        byte *row = &vram_font[glyph * 12 + cy];
        byte mask = 128 >> cx;
        *row = value ? *row | mask : *row & ~mask;
    }
    dirty = 1;
    cell(cx, cy, 1);
    samples();
    footer();
    label(304, 5, "*", GOLD, PANEL);
}
static void action(byte cmd) {
    int n;
    if (notice) {
        if (cmd == CANCEL) { notice = 0; if (started) canvas(); else launch(); }
        return;
    }
    if (cmd == FILE_STUB || cmd == HELP) { message(cmd == FILE_STUB ? 1 : 2); return; }
    if (!started) {
        if (cmd == TEXT_FIXTURE || cmd == GAME_FIXTURE) start(cmd == GAME_FIXTURE);
        else if (cmd == QUIT) running = 0;
        return;
    }
    if (browsing) {
        n = candidate;
        if (cmd == PICK || cmd == CANCEL) {
            if (cmd == PICK) glyph = candidate;
            browsing = 0;
            canvas();
        } else {
            if (cmd == LEFT) --n;
            if (cmd == RIGHT) ++n;
            if (cmd == UP) n -= 16;
            if (cmd == DOWN) n += 16;
            if (cmd == PREV) n -= 128;
            if (cmd == NEXT) n += 128;
            if (n >= 0 && n < 256 && n != candidate) {
                word before = candidate;
                candidate = n;
                if ((before ^ candidate) & 128) browser();
                else {
                    browser_item(before, 0);
                    browser_item(candidate, 1);
                    browser_footer();
                }
            }
        }
        return;
    }
    switch (cmd) {
    case LEFT: move(-1, 0); break;
    case RIGHT: move(1, 0); break;
    case UP: move(0, -1); break;
    case DOWN: move(0, 1); break;
    case PREV: if (glyph) { --glyph; canvas(); } break;
    case NEXT: if (glyph < 255) { ++glyph; canvas(); } break;
    case FIRST: glyph = 0; canvas(); break;
    case LAST: glyph = 255; canvas(); break;
    case BROWSE: candidate = glyph; browsing = 1; browser(); break;
    case START: started = 0; launch(); break;
    case PAINT: if (!focus) edit_pixel(ink); break;
    case CLEAR: if (!focus) edit_pixel(0); break;
    case TOGGLE_GRID: grid ^= 1; canvas(); break;
    case SWAP_FOCUS: if (game) { focus ^= 1; canvas(); } break;
    case PAGE_COLORS: if (game) { bank ^= 1; ink ^= 128; palette_panel(); footer(); } break;
    }
}
static const byte bindings[][2] = {
    {KB_LEFT_ARROW, LEFT}, {KB_RIGHT_ARROW, RIGHT}, {KB_UP_ARROW, UP}, {KB_DOWN_ARROW, DOWN},
    {KB_PG_UP, PREV}, {KB_PG_DOWN, NEXT}, {KB_HOME, FIRST}, {KB_END, LAST},
    {KB_F3, BROWSE}, {'\n', PICK}, {KB_ESC, CANCEL}, {' ', PAINT}, {'\b', CLEAR},
    {'g', TOGGLE_GRID}, {'p', PAGE_COLORS}, {'\t', SWAP_FOCUS},
    {'o', FILE_STUB}, {'a', FILE_STUB}, {KB_F2, FILE_STUB}, {KB_F1, HELP},
    {'n', START}, {'q', QUIT}, {'1', TEXT_FIXTURE}, {'2', GAME_FIXTURE}
};
int main(void) {
    byte keys[16], release = 0;
    capture_font(vram_font);
    if (ioctl(DEV_STDIN, KB_CMD_SET_MODE, (void *)(KB_MODE_RAW | KB_READ_NON_BLOCK))) return 1;
    video_start();
    for (word i = 0; i < 256; ++i) colors[i] = 0;
    video_palette(colors, 0);
    launch();
    while (running) {
        word n = sizeof(keys);
        if (read(DEV_STDIN, keys, &n)) break;
        for (word i = 0; i < n && running; ++i) {
            if (release) { release = 0; continue; }
            if (keys[i] == KB_RELEASED) { release = 1; continue; }
            for (byte j = 0; j < sizeof(bindings) / sizeof(bindings[0]); ++j)
                if (keys[i] == bindings[j][0]) { action(bindings[j][1]); break; }
        }
    }
    ioctl(DEV_STDIN, KB_CMD_SET_MODE, (void *)KB_MODE_COOKED);
    video_stop();
    return 0;
}
