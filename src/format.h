#ifndef ZFONT_FORMAT_H
#define ZFONT_FORMAT_H
#include <stdint.h>

#define F12_GLYPHS 256u
#define F12_ROWS 12u
#define F12_BYTES (F12_GLYPHS * F12_ROWS)
#define ZTS_PIXELS 256u
#define ZTP_ENTRIES 256u
#define DOC_PAGE_BYTES 16384u

uint16_t zts_stride(uint8_t depth);
uint16_t zts_limit(uint8_t depth);
uint16_t zts_slots(uint8_t depth, uint32_t size);
uint8_t zts_pages(uint8_t depth, uint16_t slots);
uint8_t f12_size_valid(uint32_t size);
uint16_t ztp_entries(uint32_t size);
void zts_pack(uint8_t depth, const uint8_t *pixels, uint8_t *raw);
void zts_unpack(uint8_t depth, const uint8_t *raw, uint8_t *pixels);
#endif
