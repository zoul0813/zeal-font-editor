#ifndef ZFONT_DOCUMENT_H
#define ZFONT_DOCUMENT_H
#include "format.h"

/* depth zero is F12, not a ZTS depth. The caller owns a zero-initialized
 * descriptor. Loaded palettes include defaults, but only entries below
 * palette_size originated in the file or may be serialized. */
typedef struct {
    uint8_t pages[4], used, depth;
    uint16_t slots, palette_size;
    uint16_t rgb[ZTP_ENTRIES];
} FontDoc;

void doc_drop(FontDoc *doc);
const char *doc_text(FontDoc *active, const uint8_t *vram_copy, const char *path);
const char *doc_text_from_vram(FontDoc *active, const char *path, uint8_t page, uint16_t offset);
const char *doc_game(FontDoc *active, uint8_t depth, const char *zts, const char *ztp);
uint16_t doc_stride(const FontDoc *doc);
void doc_read(const FontDoc *doc, uint16_t slot, uint8_t *raw);
void doc_write(const FontDoc *doc, uint16_t slot, const uint8_t *raw);
void doc_patch(const FontDoc *doc, uint16_t slot, uint8_t index, uint8_t value);
const char *doc_append(FontDoc *doc);
#endif
