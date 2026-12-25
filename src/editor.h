#ifndef ZFONT_EDITOR_H
#define ZFONT_EDITOR_H
#include "document.h"

extern FontDoc font;
extern uint16_t glyph;
extern uint8_t pixels[ZTS_PIXELS];
void editor_capture(void);
const char *editor_new(uint8_t depth);
const char *editor_open(uint8_t depth, const char *font_path, const char *palette_path);
void editor_select(uint16_t slot);
void editor_pixels(uint16_t slot, uint8_t *out);
uint8_t editor_paint(uint8_t x, uint8_t y, uint8_t value);
uint8_t editor_color(uint8_t index, uint16_t value);
uint8_t editor_history(uint8_t redo, uint8_t *absolute_ink);
uint8_t editor_dirty(void);
void editor_saved(void);
const char *editor_append(void);
#endif
