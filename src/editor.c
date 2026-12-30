#include "editor.h"
#include <string.h>
#include <zvb_hardware.h>

FontDoc font;
uint16_t glyph;
uint8_t pixels[ZTS_PIXELS];
static uint8_t raw[ZTS_PIXELS];

typedef struct {
    uint16_t slot, old, next, old_size, next_size;
    uint8_t pos, palette;
} Edit;
#define EDIT_LIMIT 20
#define UNREACHABLE 255
static Edit edits[EDIT_LIMIT];
static uint8_t tip, used, saved;

static void decode(uint16_t slot, uint8_t *out) {
    if (slot >= font.slots) { memset(out, 0, ZTS_PIXELS); return; }
    doc_read(&font, slot, raw);
    if (font.depth) zts_unpack(font.depth, raw, out);
    else {
        for (uint8_t y = 0; y < F12_ROWS; ++y)
            for (uint8_t x = 0; x < 8; ++x) out[(uint16_t)y * 8 + x] = (raw[y] >> (7 - x)) & 1;
    }
}

static void encode_pixel(uint8_t pos) {
    uint8_t bits = font.depth ? font.depth : 1;
    uint8_t group = 8 / bits, base = pos & ~(group - 1), packed = 0;
    for (uint8_t i = 0; i < group; ++i) packed = (packed << bits) | pixels[base + i];
    doc_patch(&font, glyph, pos / group, packed);
}

void editor_select(uint16_t slot) {
    if (slot >= font.slots) return;
    decode(slot, pixels);
    glyph = slot;
}

void editor_pixels(uint16_t slot, uint8_t *out) {
    if (slot == glyph) memcpy(out, pixels, font.depth ? ZTS_PIXELS : 8 * F12_ROWS);
    else decode(slot, out);
}

const char *editor_open(uint8_t depth, const char *font_path, const char *palette_path) {
    /* Bitmap editing leaves the VideoBoard's text font in place. */
    const char *error = depth ? doc_game(&font, depth, font_path, palette_path) :
        doc_text_from_vram(&font, font_path, VID_MEM_PHYS_ADDR_START >> 14, VID_MEM_FONT_OFFSET);
    if (!error) {
        tip = used = saved = 0;
        editor_select(font.slots > 65 ? 65 : 0);
    }
    return error;
}

const char *editor_new(uint8_t depth) { return editor_open(depth, 0, 0); }

static Edit *record(void) {
    if (saved > tip) saved = UNREACHABLE;
    if (tip == EDIT_LIMIT) {
        memmove(edits, edits + 1, (EDIT_LIMIT - 1) * sizeof(Edit));
        --tip;
        if (saved != UNREACHABLE) saved = saved ? saved - 1 : UNREACHABLE;
    }
    used = tip + 1;
    return &edits[tip++];
}

uint8_t editor_paint(uint8_t x, uint8_t y, uint8_t value) {
    uint8_t pos = font.depth ? y * 16 + x : y * 8 + x;
    Edit *e;
    if (pixels[pos] == value) return 0;
    e = record();
    e->palette = 0;
    e->slot = glyph;
    e->pos = pos;
    e->old = pixels[pos];
    e->next = value;
    pixels[pos] = value;
    encode_pixel(pos);
    return 1;
}

uint8_t editor_color(uint8_t index, uint16_t value) {
    Edit *e;
    if (!font.depth || (font.rgb[index] == value && index < font.palette_size)) return 0;
    e = record();
    e->palette = 1;
    e->pos = index;
    e->old = font.rgb[index];
    e->next = value;
    e->old_size = font.palette_size;
    if (index >= font.palette_size) font.palette_size = (uint16_t)index + 1;
    e->next_size = font.palette_size;
    font.rgb[index] = value;
    return 1;
}

uint8_t editor_history(uint8_t redo, uint8_t *absolute_ink) {
    Edit *e;
    if (redo ? tip == used : !tip) return 0;
    e = redo ? &edits[tip++] : &edits[--tip];
    if (e->palette) {
        *absolute_ink = e->pos;
        font.rgb[e->pos] = redo ? e->next : e->old;
        font.palette_size = redo ? e->next_size : e->old_size;
        return 2;
    }
    editor_select(e->slot);
    pixels[e->pos] = redo ? e->next : e->old;
    encode_pixel(e->pos);
    return 1;
}

uint8_t editor_dirty(void) { return tip != saved; }
void editor_saved(void) { saved = tip; }

const char *editor_append(void) {
    const char *err = doc_append(&font);
    if (!err) { saved = UNREACHABLE; editor_select(font.slots - 1); }
    return err;
}
