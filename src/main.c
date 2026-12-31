#include "suite_ui.h"
#include "video.h"
#include "zeal_ui_mouse.h"
#include "zeal_ui_form.h"
#include <zvb_hardware.h>
#include "editor.h"
#include "save.h"
#include <string.h>
#include <zos_errors.h>
#include <zos_keyboard.h>
#include <zos_vfs.h>

static byte cy, grid = 1, focus, eraser, running = 1;
byte mode, bits, field, palette_page, cx; /* Link-visible for native workflow assertions. */
byte startup_choice; /* Native keyboard regression checkpoint. */
zui_dropdown dropdown;
static zui_mouse mouse;
static byte ink = 1, pending, shift, ctrl;
static byte rgb_channel, last_press, idle_polls, mode_changed_on_press;
static word rgb_draft, candidate;
static const char *message;
static char digits[4];
static char filename[PATH_MAX], palname[PATH_MAX], path[PATH_MAX], palpath[PATH_MAX];
static zui_text_dialog path_dialog;
static zui_form_state path_state;
static byte path_dirty, path_submit, path_warning, caps_lock, caps_down;
static byte thumb[ZTS_PIXELS];

enum { START, EDIT, BROWSER, EXACT, RGB, MENU, HELP, FILE_PATH, DEPTH, NOTICE, DISCARD, OVERWRITE };
enum { LEFT, RIGHT, UP, DOWN, PREV, NEXT, FIRST, LAST, BROWSE, ACCEPT, CANCEL,
       PAINT, CLEAR, GRID, PALPAGE, FOCUS, OPEN, SAVE, SAVE_AS, GUIDE, LIVE,
       NEW_GAME, MENUS, COLOR, EXACT_VIEW, ERASE, SAMPLE, UNDO, REDO, APPEND, QUIT };
static void command(byte cmd);
void dispatch_key(byte k);
static void menu_restore(const zui_rect *r);
static byte side(void) { return font.depth ? 16 : 8; }
static byte height(void) { return font.depth ? 16 : 12; }
static byte pitch(void) { return font.depth ? 9 : 12; }
static word px(byte x) { return (font.depth ? 8 : 32) + (word)x * pitch(); }
static byte py(byte y) { return 28 + y * pitch(); }
static byte absolute_ink(void) { return font.depth == 4 ? palette_page * 16 + ink : ink; }
static byte pixel_color(byte value) {
    return display_index[font.depth == 4 ? palette_page * 16 + value : value];
}
static void cell(byte x, byte y, byte cursor) {
    byte p = pitch(), color = pixel_color(pixels[(word)y * side() + x]);
    box(px(x), py(y), p, p, grid ? EDGE : color);
    if (grid) box(px(x) + 1, py(y) + 1, p - 1, p - 1, color);
    if (cursor && !focus) outline(px(x), py(y), p, p, GOLD);
}
/* Canvas is composited one scanline at a time. A paint or cursor key only
 * replaces affected cells; no buffer for the 64,000-byte bitmap is needed. */
static void raster_rows(const byte *old) {
    byte row[144], edge[144], w = side(), p = pitch(), n = w * p;
    word x0 = px(0), cursor = (word)cx * p;
    for (byte y = 0; y < height(); ++y) {
        byte y0 = py(y), selected = y == cy && !focus;
        const byte *src = pixels + (word)y * w;
        if (!video_visible(x0, y0, n, p) || (old && !memcmp(src, old + (word)y * w, w))) continue;
        for (byte x = 0; x < w; ++x) {
            word at = (word)x * p;
            memset(row + at, pixel_color(src[x]), p);
            if (grid) row[at] = EDGE;
        }
        if (grid) memset(edge, EDGE, n);
        else if (selected) memcpy(edge, row, n);
        if (selected) {
            memset(edge + cursor, GOLD, p);
            if (!grid) span(x0, y0, edge, n);
            row[cursor] = row[cursor + p - 1] = GOLD;
        }
        if (grid) span(x0, y0, edge, n);
        for (byte r = grid || selected ? 1 : 0; r < p - selected; ++r)
            span(x0, y0 + r, row, n);
        if (selected) {
            if (grid) {
                memset(row + cursor, GOLD, p);
                span(x0, y0 + p - 1, row, n);
            } else span(x0, y0 + p - 1, edge, n);
        }
    }
}
static void raster_canvas(void) { raster_rows(0); }
static void thumbnail(word id, word x, byte y) {
    byte row[16], w = side(), h = height();
    const byte *source = thumb;
    const byte *table = display_index + (font.depth == 4 ? palette_page * 16 : 0);
    if (id >= font.slots || !video_visible(x, y, w, h)) return;
    editor_pixels(id, thumb);
    for (byte j = 0; j < h; ++j) {
        byte *dest = row;
        for (byte i = w; i; --i) *dest++ = table[*source++];
        span(x, y + j, row, w);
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
static void samples(word x, byte y) {
    thumbnail(glyph, x, y);
    for (byte i = 0; i < 5; ++i) thumbnail(i == 2 ? glyph : (byte)"AB CD"[i], x + 28 + 19 * i, y);
}
static byte swatch_start(void) {
    return font.depth == 8 ? palette_page * 128 : font.depth == 4 ? palette_page * 16 : 0;
}
static word swatch_count(void) { return font.depth == 8 ? 128 : 1u << font.depth; }
static void swatch(byte i) {
    word x = 174 + (i & 15) * 8;
    byte y = 100 + (i >> 4) * 8;
    byte absolute = swatch_start() + i;
    box(x, y, 8, 8, PANEL);
    zui_rect inner = {x+1,y+1,6,6};
    zui_swatch(&editor_ui,inner,display_index[absolute],0,0);
    if (absolute == absolute_ink()) outline(x, y, 8, 8, focus ? GOLD : MINT);
}
static void palette_panel(void) {
    if (!font.depth) { label(174, 93, "1BPP / 256 GLYPHS", MINT, PANEL); return; }
    box(174, 86, 132, 79, PANEL);
    label(174, 88, font.depth == 4 ? "PALETTE BANK" : "PALETTE PAGE", MINT, PANEL);
    label(252, 88, decimal(digits, font.depth >= 4 ? palette_page + 1 : 1), WHITE, PANEL);
    for (word i = 0; i < swatch_count(); ++i) swatch(i);
}
static const char *tail(const char *s, word chars) {
    word length = strlen(s);
    return length > chars ? s + length - chars : s;
}
static void dirty_mark(void) {
    byte dirty = editor_dirty();
    label(270, 181, dirty ? "EDITED" : "      ", GOLD, PANEL);
    label(304, 2, dirty ? "*" : " ", GOLD, PANEL);
}
static void footer(void) {
    zui_fill(&editor_ui, editor_ui.layout->strip, PANEL);
    zui_status(&editor_ui);
    label(8, 181, filename[0] ? tail(filename, 28) : font.depth ? "NEW GAME FONT" : "CURRENT VRAM FONT", MINT, PANEL);
    label(185, 181, eraser ? "ERASE" : "INK", WHITE, PANEL);
    label(220, 181, decimal(digits, absolute_ink()), WHITE, PANEL);
    label(8, 193, "F3 GLYPHS   SPACE PAINT   F2 SAVE   F1 HELP", WHITE, PANEL);
    dirty_mark();
}
static void glyph_info(void) {
    box(174, 35, 84, 7, PANEL);
    id_label(glyph, 174, 35, PANEL);
}
static const zui_dropdown_tab tabs[] = {
    {"FILE",27,28,0,6}, {"EDIT",69,28,6,4}, {"GLYPH",111,34,10,2},
    {"PALETTE",159,46,12,3}, {"VIEW",219,28,15,3}
};
static void menu_item(byte index, zui_dropdown_item *item);
static const zui_dropdown_bar editor_menu = {&editor_ui, tabs, menu_item, menu_restore, 5, 120};
static void canvas_content(void) {
    box(164, 28, 148, 144, PANEL);
    glyph_info();
    label(174, 48, font.depth ? "16X16 GAME" : "8X12 TEXT", WHITE, PANEL);
    if (font.depth) {
        char title[] = "1BPP";
        title[0] = '0' + font.depth;
        label(258, 48, title, WHITE, PANEL);
    }
    raster_canvas();
    samples(174, 64);
}
static void canvas(void) {
    box(0, 0, 320, 200, BG);
    zui_fill(&editor_ui, editor_ui.layout->header, PANEL);
    label(2, 2, "ZFE", MINT, PANEL);
    zui_dropdown_tabs(&editor_menu);
    canvas_content();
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
    box(0, 173, 320, 27, PANEL);
    id_label(candidate, 16, 177, PANEL);
    label(208, 177, "PAGE", MINT, PANEL);
    label(238, 177, decimal(digits, (candidate >> 7) + 1), WHITE, PANEL);
    label(262, 177, "/", MINT, PANEL);
    label(273, 177, decimal(digits, ((font.slots - 1) >> 7) + 1), WHITE, PANEL);
    label(16, 189, "ARROWS MOVE   ENTER SELECT   ESC CANCEL", WHITE, PANEL);
}
static void browser(void) {
    word base = candidate & 0xff80u;
    box(0, 18, 320, 182, BG);
    box(16, 22, 288, 144, PANEL);
    for (word i = 0; i < 128 && i + base < font.slots; ++i) {
        word x = 16 + (i & 15) * 18;
        byte y = 22 + (i >> 4) * 18;
        thumbnail(i + base, x + (font.depth ? 1 : 5), y + (font.depth ? 1 : 3));
    }
    browser_item(candidate, 1);
    browser_footer();
}
static const byte startup_actions[] = {LIVE, NEW_GAME, OPEN, QUIT};
static const char *const startup_labels[] = {"CURRENT VRAM FONT", "NEW GAME FONT", "OPEN FONT FILE...", "EXIT TO SHELL"};
static void choice_row(word x, byte y, word width, const char *name, byte active) {
    box(x, y, width, 11, active ? EDGE : PANEL);
    label(x + 4, y + 2, name, active ? GOLD : WHITE, active ? EDGE : PANEL);
}
static void startup_row(byte i) {
    choice_row(44, 56 + i * 16, 232, startup_labels[i], i == startup_choice);
}
static void start_screen(void) {
    mode = START;
    box(0, 0, 320, 200, BG);
    box(0, 0, 320, 18, PANEL);
    label(8, 5, "ZEAL FONT EDITOR", MINT, PANEL);
    box(32, 44, 256, 84, PANEL);
    outline(32, 44, 256, 84, EDGE);
    for (byte i = 0; i < sizeof(startup_actions); ++i) startup_row(i);
    box(0, 180, 320, 20, PANEL);
    label(8, 189, "UP/DOWN MOVE   ENTER SELECT   ESC EXIT", WHITE, PANEL);
}
static const zui_rect modal_area = {20, 54, 280, 100};
static const zui_rect modal_ok = {30,129,84,12}, modal_cancel = {190,129,88,12};
static const zui_rect confirm_cancel = {180,129,112,12}, help_close = {226,129,62,12};
static void modal_button(const zui_rect *area, const char *label, byte selected) {
    zui_button(&editor_ui, *area, label, selected);
}
static void frame(const char *title) {
    zui_dialog(&editor_ui, modal_area, title);
}
static void back(void) {
    video_palette(font.rgb, 0);
    if (!font.used) start_screen();
    else { mode = EDIT; canvas(); }
}
static void dismiss(void) {
    zui_rect area;
    if (!font.used) { start_screen(); return; }
    area = modal_area;
    area.w += 2;
    area.h += 2;
    mode = EDIT;
    menu_restore(&area);
}
static void notice(const char *s) {
    message = s;
    mode = NOTICE;
    frame("FONT EDITOR");
    char short_message[45];
    byte n = strlen(message);
    if (n > 44) {
        byte split = 44;
        while (split && message[split] != ' ') --split;
        if (!split) split = 44;
        memcpy(short_message, message, split);
        short_message[split] = 0;
        label(30, 80, short_message, GOLD, PANEL);
        label(30, 92, message + split, GOLD, PANEL);
    } else label(30, 80, message, GOLD, PANEL);
    if ((pending == SAVE || pending == SAVE_AS) && *path) {
        label(30, 105, tail(path, 44), WHITE, PANEL);
        if (font.depth && *palpath) label(30, 116, tail(palpath, 44), WHITE, PANEL);
    }
    modal_button(&modal_ok,"OK [ENTER]",1);
}
static void chosen(const char *err) {
    if (err) { notice(err); return; }
    cx = cy = focus = eraser = palette_page = 0;
    ink = 1;
    if (pending == OPEN) {
        strcpy(filename, path);
        strcpy(palname, palpath);
    } else filename[0] = palname[0] = 0;
    back();
}
static void draw_depth(void) {
    char s[] = "1BPP";
    s[0] = '0' + bits;
    frame(pending == OPEN ? "OPEN RAW ZTS: CHOOSE DEPTH" : "NEW GAME FONT: CHOOSE DEPTH");
    label(30, 86, s, GOLD, PANEL);
    label(30, 109, "ARROWS OR 1/2/4/8   ENTER SELECT", WHITE, PANEL);
    modal_button(&modal_ok,"OK [ENTER]",1);
    modal_button(&modal_cancel,"CANCEL [ESC]",0);
}
static void path_message(const char *error) {
    box(30, 112, 258, 7, PANEL);
    label(30, 112, error ? error : "DEL CLEAR", error ? GOLD : WHITE, PANEL);
    path_warning = !!error;
}
static void draw_path(void) {
    zui_path_dialog_init(&path_dialog, &modal_area, pending != OPEN,
        field ? "PALETTE PATH / BLANK FOR SAME STEM" : "FONT PATH / .F12 OR .ZTS",
        field ? palpath : path, PATH_MAX);
    path_dialog.form.title = pending == OPEN ? "OPEN FONT" : pending == SAVE_AS ? "SAVE A COPY" : "SAVE FONT";
    path_dialog.form.hint = 0;
    memset(&path_state, 0, sizeof path_state);
    path_dirty = path_submit = 0;
    zui_form_draw(&editor_ui, &path_dialog.form, &path_state);
    path_message(0);
    modal_button(&modal_ok,"OK [ENTER]",1);
    modal_button(&modal_cancel,"CANCEL [ESC]",0);
}
static byte has_ext(const char *p, const char *ext) {
    word n = strlen(p);
    return n >= 5 && p[n - 4] == '.' && (p[n - 3] | 32) == ext[0] &&
        (p[n - 2] | 32) == ext[1] && (p[n - 1] | 32) == ext[2];
}
static void default_ztp(void) {
    if (!*palpath) {
        word n = strlen(path);
        strcpy(palpath, path);
        palpath[n - 1] = (path[n - 1] == 'S') ? 'P' : 'p';
    }
}
static void saved(byte overwrite) {
    byte complete;
    const char *err = font_save(&font, path, palpath, overwrite, &complete);
    if (complete) {
        if (pending != SAVE_AS || !*filename) {
            strcpy(filename, path);
            strcpy(palname, palpath);
            editor_saved();
        }
    }
    if (err) {
        if (complete) footer();
        notice(err);
    } else back();
}
static void save_ready(void) {
    zos_stat_t st;
    if (!stat(path, &st) || (font.depth && !stat(palpath, &st))) {
        mode = OVERWRITE;
        frame("OVERWRITE EXISTING FILES?");
        label(30, 84, tail(path, 44), GOLD, PANEL);
        if (font.depth) label(30, 96, tail(palpath, 44), WHITE, PANEL);
        modal_button(&modal_ok,"YES [Y]",1);
        modal_button(&confirm_cancel,"CANCEL [N/ESC]",0);
    } else saved(0);
}
static void path_enter(void) {
    if (!field) {
        if (*path == '#' || (!has_ext(path, "f12") && !has_ext(path, "zts"))) {
            path_message("USE A .F12 OR .ZTS PATH");
            return;
        }
        if (pending != OPEN && !has_ext(path, font.depth ? "zts" : "f12")) {
            path_message("PATH EXTENSION DOES NOT MATCH THE FONT");
            return;
        }
        if (has_ext(path, "f12")) {
            if (pending == OPEN) {
                const char *error = editor_open(0, path, 0);
                if (error) path_message(error); else chosen(0);
            }
            else save_ready();
        } else {
            field = 1;
            draw_path();
        }
    } else {
        if (*palpath == '#' || (*palpath && !has_ext(palpath, "ztp"))) {
            path_message("USE A .ZTP PALETTE PATH");
            return;
        }
        if (pending == OPEN) { draw_depth(); mode = DEPTH; }
        else { default_ztp(); save_ready(); }
    }
}
static void suggest_path(byte cmd) {
    zos_stat_t st;
    char prefix[] = "T:/";
    if (stat(prefix, &st)) { prefix[0] = '/'; prefix[1] = 0; }
    if (cmd == OPEN) { strcpy(path, *filename ? filename : prefix); return; }
    for (word i = 0; i < 1000; ++i) {
        strcpy(path, prefix);
        strcat(path, "font");
        strcat(path, decimal(digits, i));
        strcat(path, font.depth ? ".zts" : ".f12");
        if (stat(path, &st) == ERR_NO_SUCH_ENTRY) {
            if (!font.depth) return;
            default_ztp();
            if (stat(palpath, &st) == ERR_NO_SUCH_ENTRY) { *palpath = 0; return; }
            *palpath = 0;
        }
    }
    strcpy(path, prefix);
}
static void begin(byte cmd) {
    pending = cmd;
    if (cmd == QUIT) { running = 0; return; }
    if (cmd == LIVE) { chosen(editor_new(0)); return; }
    if (cmd == NEW_GAME) {
        bits = 1;
        mode = DEPTH;
        draw_depth();
        return;
    }
    field = 0;
    if (cmd == OPEN) bits = font.depth ? font.depth : 1;
    if (cmd == SAVE && *filename) {
        strcpy(path, filename);
        strcpy(palpath, palname);
        save_ready();
        return;
    }
    path[0] = palpath[0] = 0;
    suggest_path(cmd);
    mode = FILE_PATH;
    shift = 0;
    draw_path();
}
static void guarded(byte cmd) {
    if (editor_dirty()) {
        pending = cmd;
        mode = DISCARD;
        frame("DISCARD UNSAVED EDITS?");
        label(30, 91, "USE F2 FIRST TO KEEP THESE CHANGES", GOLD, PANEL);
        modal_button(&modal_ok,"YES [Y]",1);
        modal_button(&confirm_cancel,"CANCEL [N/ESC]",0);
    } else begin(cmd);
}
static void depth_enter(void) {
    const char *error;
    zos_stat_t st;
    if (pending == NEW_GAME) { chosen(editor_new(bits)); return; }
    byte implicit = !*palpath;
    default_ztp();
    error = editor_open(bits, path, implicit && stat(palpath, &st) == ERR_NO_SUCH_ENTRY ? 0 : palpath);
    chosen(error);
}
static void rgb_draw(void) {
    static const char *const channels[] = {"R", "G", "B"};
    frame("EDIT RGB565");
    for (byte i = 0; i < 3; ++i) {
        byte value = i == 0 ? rgb_draft >> 11 : i == 1 ? (rgb_draft >> 5) & 63 : rgb_draft & 31;
        byte y = 76 + i * 13;
        zui_rect meter = {48,y,174,7};
        label(30, y, channels[i], rgb_channel == i ? GOLD : WHITE, PANEL);
        zui_meter(&editor_ui, meter, (word)value * 174 / (i == 1 ? 63 : 31), rgb_channel == i);
        label(231, y, decimal(digits, value), WHITE, PANEL);
    }
    label(30, 116, "UP/DOWN CHANNEL   LEFT/RIGHT VALUE", WHITE, PANEL);
    modal_button(&modal_ok,"OK [ENTER]",1);
    modal_button(&modal_cancel,"CANCEL [ESC]",0);
}
static void exact(void) {
    mode = EXACT;
    video_palette(font.rgb, 1);
    box(0, 0, 320, 200, 0);
    for (byte y = 0; y < height(); ++y)
        for (byte x = 0; x < side(); ++x)
            box(px(x), py(y), pitch(), pitch(), pixel_color(pixels[(word)y * side() + x]));
    samples(174, 64);
    if (font.depth) for (word i = 0; i < swatch_count(); ++i)
        box(174 + (i & 15) * 8, 100 + (i >> 4) * 8, 8, 8, swatch_start() + i);
}
static void help(void) {
    mode = HELP;
    frame("KEYBOARD HELP");
    label(30, 77, "ARROWS MOVE   SPACE PAINT   E ERASE", WHITE, PANEL);
    label(30, 88, "BACKSPACE CLEAR   I SAMPLE   TAB PALETTE", WHITE, PANEL);
    label(30, 99, "P BANK/PAGE   F4 RGB   F5 EXACT   G GRID", WHITE, PANEL);
    label(30, 110, "F3 GLYPHS   PGUP/PGDN STEP   F10 MENUS", WHITE, PANEL);
    label(30, 121, "CTRL-Z UNDO   CTRL-Y REDO", WHITE, PANEL);
    label(30, 132, "O OPEN   F2 SAVE   A SAVE AS", WHITE, PANEL);
    modal_button(&help_close,"CLOSE",1);
}
static const byte menu_actions[] = {LIVE, NEW_GAME, OPEN, SAVE, SAVE_AS, QUIT,
    ERASE, SAMPLE, UNDO, REDO, BROWSE, APPEND, COLOR, PALPAGE, FOCUS,
    GRID, EXACT_VIEW, GUIDE};
static const char *const menu_labels[] = {"CURRENT VRAM FONT", "NEW GAME FONT", "OPEN...", "SAVE",
    "SAVE A COPY...", "QUIT", "PEN / ERASER", "SAMPLE INK", "UNDO", "REDO", "BROWSE",
    "APPEND BLANK", "RGB565", "NEXT BANK / PAGE", "SWITCH FOCUS", "SHOW GRID", "EXACT COLOR", "HELP"};
static const char *const menu_shortcuts[] = {
    0, 0, "O", "F2", "A", "Q", "E", "I", "U", "R",
    "F3", 0, "F4", "P", "Tab", "G", "F5", "F1"
};
static void menu_item(byte index, zui_dropdown_item *item) {
    byte cmd = menu_actions[index];
    item->command = cmd;
    item->label = menu_labels[index];
    item->shortcut = menu_shortcuts[index];
    item->checked = cmd == GRID ? grid : cmd == ERASE ? eraser : cmd == FOCUS && focus;
}
static void menu_restore(const zui_rect *r) {
    video_clip(r->x,r->y,r->w,r->h);
    box(0, 12, 320, 188, BG);
    canvas_content();
    palette_panel();
    video_clip(0, 0, 0, 0);
}
static void menu_result(byte result) {
    if (result == ZUI_MENU_OPEN) return;
    mode = EDIT;
    if (result != ZUI_MENU_CLOSED) command(result);
}
static byte paint_pixel(byte x, byte y, byte value, byte cursor) {
    byte dirty = editor_dirty();
    if (editor_paint(x, y, value)) {
        byte color = pixel_color(value);
        cell(x, y, cursor);
        span(174 + x, 64 + y, &color, 1);
        for (byte i = 0; i < 5; ++i)
            if (i == 2 || glyph == (byte)"AB CD"[i]) span(202 + i * 19 + x, 64 + y, &color, 1);
        if (dirty != editor_dirty()) dirty_mark();
        return 1;
    }
    return 0;
}

static void paint_stroke(byte nx, byte ny, byte value) {
    int x = cx, y = cy;
    int sx = nx < x ? -1 : 1, sy = ny < y ? -1 : 1;
    int dx = (nx - x) * sx, dy = -(ny - y) * sy, error = dx + dy;
    cell(cx, cy, 0);
    while (x != nx || y != ny) {
        int step = 2 * error;
        if (step >= dy) { error += dy; x += sx; }
        if (step <= dx) { error += dx; y += sy; }
        if (x != nx || y != ny) paint_pixel(x, y, value, 0);
    }
}

static byte mouse_canvas(byte press) {
    static byte stroke, linked;
    word x = mouse.x, y = mouse.y;
    byte next_x, next_y, value;
    if (press || !mouse.buttons || mode != EDIT) stroke = linked = 0;
    if (x < px(0) || x >= px(side()) || y < py(0) || y >= py(height()) || mode != EDIT) {
        linked = 0;
        return 0;
    }
    if (press) stroke = mouse.buttons & MOUSE_BTN_RIGHT ? CLEAR : PAINT;
    if (!stroke) return 0;
    next_x = (x - px(0)) / pitch();
    next_y = (y - py(0)) / pitch();
    value = stroke == CLEAR || eraser ? 0 : ink;
    if (focus) {
        focus = 0;
        swatch(absolute_ink() - swatch_start());
    }
    if (cx != next_x || cy != next_y) {
        if (linked) paint_stroke(next_x, next_y, value);
        else cell(cx, cy, 0);
        cx = next_x;
        cy = next_y;
    } else if (linked) return 1;
    linked = 1;
    if (!paint_pixel(cx, cy, value, 1)) cell(cx, cy, 1);
    return 1;
}

static void mouse_poll(void) {
    byte pressed, previous = mouse.buttons;
    if (!zui_mouse_poll(&mouse)) return;
    pressed = mouse.buttons & ~previous;
    if (!mouse_canvas(pressed) && (pressed & MOUSE_BTN_LEFT)) {
        word x = mouse.x, y = mouse.y;
        if (mode == MENU)
            menu_result(zui_dropdown_click(&editor_menu, &dropdown, x, y));
        else if (mode == EXACT || (mode == HELP && zui_hit(help_close, x, y)))
            dispatch_key(KB_ESC);
        else if (mode == FILE_PATH || mode == DEPTH || mode == NOTICE || mode == RGB ||
                 mode == DISCARD || mode == OVERWRITE) {
            byte confirm = mode == DISCARD || mode == OVERWRITE;
            if (zui_hit(modal_ok, x, y)) dispatch_key(confirm ? 'y' : '\n');
            else if (mode != NOTICE &&
                     zui_hit(confirm ? confirm_cancel : modal_cancel, x, y)) dispatch_key(KB_ESC);
        } else if (mode == START && x >= 44 && x < 276 && y >= 56 && y < 120) {
            startup_choice = (y - 56) / 16;
            command(ACCEPT);
        } else if (mode == BROWSER && x >= 16 && x < 304 && y >= 22 && y < 166) {
            word id = (candidate & 0xff80u) + (y - 22) / 18 * 16 + (x - 16) / 18;
            if (id < font.slots) { candidate = id; command(ACCEPT); }
        } else if (mode == EDIT) {
            byte tab = zui_dropdown_tab_at(&editor_menu, x, y);
            if (tab != ZUI_MENU_CLOSED) {
                mode = MENU;
                zui_dropdown_open(&editor_menu, &dropdown, tab);
            } else if (font.depth && x >= 174 && x < 302 && y >= 100 && y < 164) {
                byte i = (y - 100) / 8 * 16 + (x - 174) / 8;
                if (i < swatch_count()) {
                    byte old = absolute_ink() - swatch_start();
                    ink = font.depth == 4 ? i : swatch_start() + i;
                    eraser = 0;
                    swatch(old);
                    swatch(i);
                    footer();
                }
            }
        }
    }
    if (mode != EXACT) zui_mouse_show(&mouse);
}
static void go(word slot) {
    if (slot >= font.slots || slot == glyph) return;
    memcpy(thumb, pixels, (word)side() * height());
    editor_select(slot);
    raster_rows(thumb);
    glyph_info();
    thumbnail(glyph, 174, 64);
    thumbnail(glyph, 240, 64);
}
static void move(int dx, int dy) {
    int x = cx + dx, y = cy + dy;
    if (focus && font.depth) {
        byte start = swatch_start(), old = absolute_ink() - start;
        int n = old + dx + dy * 16;
        if (n < 0 || n >= (int)swatch_count()) return;
        ink = font.depth == 4 ? n : start + n;
        swatch(old);
        swatch(n);
        footer();
    } else if (x >= 0 && x < side() && y >= 0 && y < height()) {
        cell(cx, cy, 0);
        cx = x;
        cy = y;
        cell(cx, cy, 1);
    }
}
static void command(byte cmd) {
    int n;
    if (mode == NOTICE || mode == HELP || mode == EXACT) {
        if (cmd == CANCEL || cmd == ACCEPT || (mode == EXACT && cmd == EXACT_VIEW)) {
            if (mode == EXACT) back();
            else dismiss();
        }
        return;
    }
    if (mode == FILE_PATH || mode == DEPTH || mode == DISCARD || mode == OVERWRITE) {
        if (cmd == CANCEL) dismiss();
        return;
    }
    if (mode == RGB) {
        if (cmd == CANCEL) dismiss();
        else if (cmd == ACCEPT) { editor_color(absolute_ink(), rgb_draft); back(); }
        else if (cmd == UP || cmd == DOWN) { rgb_channel = (rgb_channel + (cmd == DOWN ? 1 : 2)) % 3; rgb_draw(); }
        else if (cmd == RIGHT || cmd == LEFT) {
            byte offset = rgb_channel == 0 ? 11 : rgb_channel == 1 ? 5 : 0;
            word mask = rgb_channel == 1 ? 63 : 31;
            n = ((rgb_draft >> offset) & mask) + (cmd == RIGHT ? 1 : -1);
            if (n >= 0 && n <= (int)mask) rgb_draft = (rgb_draft & ~(mask << offset)) | ((word)n << offset);
            rgb_draw();
        }
        return;
    }
    if (mode == BROWSER) {
        n = candidate;
        if (cmd == ACCEPT || cmd == CANCEL) {
            if (cmd == ACCEPT) editor_select(candidate);
            mode = EDIT;
            canvas();
        } else {
            if (cmd == LEFT) --n;
            if (cmd == RIGHT) ++n;
            if (cmd == UP) n -= 16;
            if (cmd == DOWN) n += 16;
            if (cmd == PREV) n -= 128;
            if (cmd == NEXT) n += 128;
            if (n >= (int)font.slots && cmd == NEXT) n = font.slots - 1;
            if (n >= 0 && n < (int)font.slots && n != candidate) {
                word before = candidate;
                candidate = n;
                if ((before ^ candidate) & 0xff80u) browser();
                else { browser_item(before, 0); browser_item(candidate, 1); browser_footer(); }
            }
        }
        return;
    }
    if (mode == MENU) {
        static const byte keys[] = {ZUI_MENU_LEFT, ZUI_MENU_RIGHT, ZUI_MENU_UP, ZUI_MENU_DOWN};
        byte result;
        if (cmd > DOWN && cmd != CANCEL && cmd != ACCEPT && cmd != MENUS) return;
        result = zui_dropdown_key(&editor_menu, &dropdown, cmd <= DOWN ? keys[cmd] :
            cmd == ACCEPT ? ZUI_MENU_ACCEPT : ZUI_MENU_CANCEL);
        menu_result(result);
        return;
    }
    if (mode == START && (cmd == UP || cmd == DOWN || cmd == ACCEPT)) {
        if (cmd == ACCEPT) begin(startup_actions[startup_choice]);
        else {
            byte old = startup_choice;
            startup_choice = (startup_choice + (cmd == DOWN ? 1 : 3)) & 3;
            startup_row(old);
            startup_row(startup_choice);
        }
        return;
    }
    if (cmd == LIVE || cmd == NEW_GAME || cmd == OPEN || cmd == QUIT || (mode == START && cmd == CANCEL)) {
        guarded(cmd == CANCEL ? QUIT : cmd);
        return;
    }
    if (cmd == GUIDE) { help(); return; }
    if (mode != EDIT) return;
    switch (cmd) {
    case SAVE: case SAVE_AS: begin(cmd); break;
    case LEFT: move(-1, 0); break;
    case RIGHT: move(1, 0); break;
    case UP: move(0, -1); break;
    case DOWN: move(0, 1); break;
    case PREV: if (glyph) go(glyph - 1); break;
    case NEXT: go(glyph + 1); break;
    case FIRST: go(0); break;
    case LAST: go(font.slots - 1); break;
    case BROWSE: candidate = glyph; mode = BROWSER; browser(); break;
    case CANCEL: if (focus) { focus = 0; canvas(); } break;
    case PAINT: case CLEAR:
        if (!focus) paint_pixel(cx, cy, cmd == CLEAR || eraser ? 0 : ink, 1);
        break;
    case GRID: grid ^= 1; raster_canvas(); break;
    case FOCUS: if (font.depth) { focus ^= 1; cell(cx, cy, 1); palette_panel(); } break;
    case PALPAGE:
        if (font.depth == 4) { palette_page = (palette_page + 1) & 15; canvas(); }
        if (font.depth == 8) { palette_page ^= 1; ink ^= 128; palette_panel(); footer(); }
        break;
    case SAMPLE:
        if (font.depth) {
            ink = pixels[(word)cy * 16 + cx];
            if (font.depth == 8) palette_page = ink >> 7;
            eraser = 0;
            palette_panel(); footer();
        }
        break;
    case ERASE: eraser ^= 1; footer(); break;
    case EXACT_VIEW: exact(); break;
    case COLOR:
        if (font.depth) { mode = RGB; rgb_channel = 0; rgb_draft = font.rgb[absolute_ink()]; rgb_draw(); }
        break;
    case MENUS: mode = MENU; zui_dropdown_open(&editor_menu, &dropdown, 0); break;
    case APPEND: {
        const char *err = editor_append();
        if (err) notice(err);
        else canvas();
        break;
    }
    case UNDO: case REDO: {
        byte absolute, changed = editor_history(cmd == REDO, &absolute);
        if (changed == 2) {
            if (font.depth == 4) { palette_page = absolute >> 4; ink = absolute & 15; }
            else { ink = absolute; if (font.depth == 8) palette_page = ink >> 7; }
            video_palette(font.rgb, 0);
        }
        if (changed) canvas();
        break;
    }
    }
}
static const byte bindings[][2] = {
    {KB_LEFT_ARROW, LEFT}, {KB_RIGHT_ARROW, RIGHT}, {KB_UP_ARROW, UP}, {KB_DOWN_ARROW, DOWN},
    {KB_PG_UP, PREV}, {KB_PG_DOWN, NEXT}, {KB_HOME, FIRST}, {KB_END, LAST},
    {KB_F3, BROWSE}, {'\n', ACCEPT}, {KB_ESC, CANCEL}, {' ', PAINT}, {'\b', CLEAR},
    {'g', GRID}, {'p', PALPAGE}, {'\t', FOCUS}, {'i', SAMPLE}, {'e', ERASE}, {'q', QUIT},
    {'s', SAVE}, {'u', UNDO}, {'r', REDO}, {'o', OPEN}, {'a', SAVE_AS}, {KB_F2, SAVE}, {KB_F1, GUIDE}, {KB_F4, COLOR},
    {KB_F5, EXACT_VIEW}, {KB_F10, MENUS}
};
void dispatch_key(byte k) {
    if (k == KB_ESC) { command(CANCEL); return; }
    if (mode == DISCARD || mode == OVERWRITE) {
        if (k == 'n') dismiss();
        else if (k == 'y') { if (mode == DISCARD) begin(pending); else saved(1); }
        return;
    }
    if (mode == FILE_PATH) {
        byte event, result;
        if (path_submit) return;
        if (k == '\n') event = ZUI_FORM_ENTER;
        else if (k == KB_DELETE || (k == 'u' && ctrl)) event = ZUI_FORM_CLEAR;
        else if (k == '\b') event = ZUI_FORM_BACKSPACE;
        else {
            if (ctrl) return;
            event = ZUI_FORM_TYPE;
            if (k >= 'a' && k <= 'z' && (!!shift != caps_lock)) k -= 'a' - 'A';
            else if (shift && k == ';') k = ':';
            else if (shift && k == '-') k = '_';
        }
        result = zui_form_key(&path_dialog.form, &path_state, event, k);
        if (result == ZUI_FORM_ACCEPT) path_submit = 1;
        else if (result == ZUI_FORM_FIELD_CHANGED) path_dirty = 1;
        return;
    }
    if (mode == DEPTH) {
        if (k == '\n') { depth_enter(); return; }
        if (k == '1' || k == '2' || k == '4' || k == '8') bits = k - '0';
        else if (k == KB_RIGHT_ARROW || k == KB_DOWN_ARROW) bits = bits == 8 ? 1 : bits << 1;
        else if (k == KB_LEFT_ARROW || k == KB_UP_ARROW) bits = bits == 1 ? 8 : bits >> 1;
        else return;
        draw_depth();
        return;
    }
    if (ctrl) {
        if (k == 'z' || k == 'y') command(k == 'z' ? UNDO : REDO);
        return;
    }
    for (byte j = 0; j < sizeof(bindings) / sizeof(bindings[0]); ++j)
        if (k == bindings[j][0]) { command(bindings[j][1]); return; }
}

/* Keep raw keyboard decoding out of both action and hit-coordinate code. */
static byte repeats(byte keycode) {
    return (keycode >= KB_UP_ARROW && keycode <= KB_RIGHT_ARROW) ||
           keycode == ' ' || keycode == '\b';
}
static void flush_path(byte input) {
    static byte quiet, was_blank;
    byte blank;
    if (mode != FILE_PATH || !(path_submit || path_dirty)) return;
    blank = (zvb_ctrl_status & (1u << ZVB_CTRL_STATUS_VBLANK_BIT)) != 0;
    if (input) quiet = 0;
    else if (blank && !was_blank) ++quiet;
    was_blank = blank;
    if (quiet < (shift ? 4 : 2)) return;
    byte show = mouse.visible;
    zui_mouse_hide(&mouse);
    if (path_submit) { path_submit = 0; path_enter(); }
    else {
        path_dirty = 0;
        if (path_warning) path_message(0);
        zui_form_draw_field(&editor_ui, &path_dialog.form, &path_state, 0);
    }
    if (show && mode != EXACT && running) zui_mouse_show(&mouse);
}
void editor_poll(void) {
    static byte release, enter_down;
    byte keys[64], input = 0;
    word n;
    do {
        n = sizeof keys;
        if (read(DEV_STDIN, keys, &n)) { running = 0; return; }
        if (n) input = 1;
        for (word i = 0; i < n && running; ++i) {
            byte k = keys[i];
            if (k == KB_RELEASED) { release = 1; continue; }
            if (k == KB_NUMPAD_ENTER) k = '\n';
            if (k == '\n') {
                if (!release && enter_down) continue;
                enter_down = !release;
            }
            if (k == KB_LEFT_SHIFT || k == KB_RIGHT_SHIFT) {
                byte mask = k == KB_LEFT_SHIFT ? 1 : 2;
                if (release) shift &= ~mask; else shift |= mask;
            } else if (k == KB_LEFT_CTRL || k == KB_RIGHT_CTRL) ctrl = !release;
            else if (k == KB_CAPS_LOCK) {
                if (!release && !caps_down) caps_lock ^= 1;
                caps_down = !release;
            } else if (release) { if (k == last_press) last_press = 0; }
            else {
                /* A held confirmation must not become text or accept a second prompt. */
                byte deliver = k != last_press || (mode != FILE_PATH && idle_polls == 255) ||
                               (!mode_changed_on_press && repeats(k));
                last_press = k;
                idle_polls = 0;
                if (deliver) {
                    byte before = mode;
                    zui_mouse_hide(&mouse);
                    if (mode == FILE_PATH || mode == DEPTH) {
                        if (k == KB_NUMPAD_DOT) k = '.';
                        else if (k >= KB_NUMPAD_0 && k <= KB_NUMPAD_9) k = '0' + k - KB_NUMPAD_0;
                    }
                    dispatch_key(k);
                    mode_changed_on_press = before != mode;
                }
            }
            release = 0;
        }
    } while (n && running && mode == FILE_PATH);
    if (!input && idle_polls < 255) ++idle_polls;
    flush_path(input);
    if (running) mouse_poll();
}
int main(int argc, char **argv) {
    if (ioctl(DEV_STDIN, KB_CMD_SET_MODE, (void *)(KB_MODE_RAW | KB_READ_NON_BLOCK))) return 1;
    video_start();
    zui_mouse_open(&mouse, &editor_ui, cursor_transfer);
    video_palette(font.rgb, 0);
    start_screen();
    if (argc && argv && argv[0] && *argv[0]) {
        if (strlen(argv[0]) >= sizeof path) notice("PATH TOO LONG");
        else {
            strcpy(path, argv[0]);
            pending = OPEN;
            bits = 1;
            mode = FILE_PATH;
            draw_path();
            path_enter();
        }
    }
    while (running) editor_poll();
    zui_mouse_close(&mouse);
    doc_drop(&font);
    ioctl(DEV_STDIN, KB_CMD_SET_MODE, (void *)KB_MODE_COOKED);
    video_stop();
    return 0;
}
