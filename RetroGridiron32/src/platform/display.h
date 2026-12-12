// Frame buffer (320x240 RGB565, the format lcd_blit(SCR_320x240_565) expects),
// 16-bit depth buffer and 2D drawing primitives + bitmap font.
#pragma once
#include "../common.h"

namespace gfx {

extern uint16_t* fb;     // 320*240 colour buffer
extern uint16_t* zb;     // 320*240 depth (larger = closer)
bool init();
void shutdown();
size_t memory_bytes();

void clear(uint16_t c);
void clear_depth();
static inline void pset(int x, int y, uint16_t c) {
    if ((unsigned)x < SCREEN_W && (unsigned)y < SCREEN_H) fb[y * SCREEN_W + x] = c;
}
void fill_rect(int x, int y, int w, int h, uint16_t c);
void rect(int x, int y, int w, int h, uint16_t c);
void darken_rect(int x, int y, int w, int h);      // 50% darken (HUD panels)
void tint_rect(int x, int y, int w, int h, uint16_t c, int alpha /*0..256*/);
void hline(int x0, int x1, int y, uint16_t c);
void vline(int x, int y0, int y1, uint16_t c);
void line(int x0, int y0, int x1, int y1, uint16_t c);
void fill_circle(int cx, int cy, int r, uint16_t c);
void fill_tri2d(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t c);
void gradient_v(int x, int y, int w, int h, uint16_t top, uint16_t bottom);

// Text (5x7 uppercase pixel font, 6px advance). scale 1..4.
int text(int x, int y, const char* s, uint16_t c, int scale = 1);
int text_shadow(int x, int y, const char* s, uint16_t c, int scale = 1, uint16_t sh = 0);
int text_width(const char* s, int scale = 1);
void text_center(int cx, int y, const char* s, uint16_t c, int scale = 1, bool shadow = true);
void text_right(int rx, int y, const char* s, uint16_t c, int scale = 1);

const uint8_t* glyph_bits(int ch);   // 7 rows, bit4 = left column
// Glyph codes for special icons
enum { GLYPH_UP = 128, GLYPH_DOWN, GLYPH_LEFT, GLYPH_RIGHT, GLYPH_BALL, GLYPH_BLOCK, GLYPH_STAR };

// Common palette
namespace col {
static const uint16_t black = 0x0000, white = 0xFFFF;
extern uint16_t yellow, red, green, blue, gray, dgray, lgray, orange, gold, navy, panel, panel2, cyan;
}
} // namespace gfx
