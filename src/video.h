#ifndef VIDEO_H
#define VIDEO_H
#include <stdint.h>
typedef uint8_t byte;
typedef uint16_t word;
enum { BG = 250, PANEL, EDGE, WHITE, MINT, GOLD };
void capture_font(byte *dst);
void video_start(void);
void video_stop(void);
void video_palette(const word *colors, byte exact);
extern byte display_index[256];
void video_clip(word x, byte y, word w, byte h);
byte video_visible(word x, byte y, word w, byte h);
void span(word x, byte y, const byte *pixels, word width);
void box(word x, byte y, word w, byte h, byte ink);
void outline(word x, byte y, word w, byte h, byte ink);
void label(word x, byte y, const char *s, byte ink, byte paper);
char *decimal(char *s, word n);
void cursor_transfer(void *, word x, word y, byte w, byte h, byte *data, byte store);
#endif
