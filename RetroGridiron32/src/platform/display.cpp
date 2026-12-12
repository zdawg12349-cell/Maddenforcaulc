#include "display.h"
#include <stdlib.h>

namespace gfx {

uint16_t* fb = 0;
uint16_t* zb = 0;

namespace col {
uint16_t yellow, red, green, blue, gray, dgray, lgray, orange, gold, navy, panel, panel2, cyan;
}

bool init() {
    fb = (uint16_t*)malloc(SCREEN_W * SCREEN_H * 2);
    zb = (uint16_t*)malloc(SCREEN_W * SCREEN_H * 2);
    if (!fb || !zb) return false;
    col::yellow = rgb565(255, 220, 40);
    col::red = rgb565(220, 40, 40);
    col::green = rgb565(40, 200, 70);
    col::blue = rgb565(40, 100, 230);
    col::gray = rgb565(128, 128, 128);
    col::dgray = rgb565(50, 52, 60);
    col::lgray = rgb565(190, 190, 200);
    col::orange = rgb565(255, 140, 20);
    col::gold = rgb565(240, 190, 60);
    col::navy = rgb565(14, 24, 60);
    col::panel = rgb565(18, 26, 48);
    col::panel2 = rgb565(34, 48, 84);
    col::cyan = rgb565(80, 220, 240);
    clear(0);
    clear_depth();
    return true;
}

void shutdown() { free(fb); free(zb); fb = zb = 0; }
size_t memory_bytes() { return SCREEN_W * SCREEN_H * 4; }

void clear(uint16_t c) {
    uint32_t v = c | ((uint32_t)c << 16);
    uint32_t* p = (uint32_t*)fb;
    for (int i = 0; i < SCREEN_W * SCREEN_H / 2; i++) p[i] = v;
}
void clear_depth() { memset(zb, 0, SCREEN_W * SCREEN_H * 2); }

void fill_rect(int x, int y, int w, int h, uint16_t c) {
    int x0 = rg_max(x, 0), y0 = rg_max(y, 0), x1 = rg_min(x + w, SCREEN_W), y1 = rg_min(y + h, SCREEN_H);
    for (int j = y0; j < y1; j++) {
        uint16_t* r = fb + j * SCREEN_W;
        for (int i = x0; i < x1; i++) r[i] = c;
    }
}
void rect(int x, int y, int w, int h, uint16_t c) {
    hline(x, x + w - 1, y, c); hline(x, x + w - 1, y + h - 1, c);
    vline(x, y, y + h - 1, c); vline(x + w - 1, y, y + h - 1, c);
}
void darken_rect(int x, int y, int w, int h) {
    int x0 = rg_max(x, 0), y0 = rg_max(y, 0), x1 = rg_min(x + w, SCREEN_W), y1 = rg_min(y + h, SCREEN_H);
    for (int j = y0; j < y1; j++) {
        uint16_t* r = fb + j * SCREEN_W;
        for (int i = x0; i < x1; i++) r[i] = (r[i] >> 1) & 0x7BEF;
    }
}
void tint_rect(int x, int y, int w, int h, uint16_t c, int alpha) {
    int x0 = rg_max(x, 0), y0 = rg_max(y, 0), x1 = rg_min(x + w, SCREEN_W), y1 = rg_min(y + h, SCREEN_H);
    for (int j = y0; j < y1; j++) {
        uint16_t* r = fb + j * SCREEN_W;
        for (int i = x0; i < x1; i++) r[i] = c565_mix(r[i], c, alpha);
    }
}
void hline(int x0, int x1, int y, uint16_t c) {
    if ((unsigned)y >= SCREEN_H) return;
    if (x0 > x1) rg_swap(x0, x1);
    x0 = rg_max(x0, 0); x1 = rg_min(x1, SCREEN_W - 1);
    uint16_t* r = fb + y * SCREEN_W;
    for (int i = x0; i <= x1; i++) r[i] = c;
}
void vline(int x, int y0, int y1, uint16_t c) {
    if ((unsigned)x >= SCREEN_W) return;
    if (y0 > y1) rg_swap(y0, y1);
    y0 = rg_max(y0, 0); y1 = rg_min(y1, SCREEN_H - 1);
    for (int j = y0; j <= y1; j++) fb[j * SCREEN_W + x] = c;
}
void line(int x0, int y0, int x1, int y1, uint16_t c) {
    int dx = rg_abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -rg_abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy, guard = 0;
    while (guard++ < 4096) {
        pset(x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}
void fill_circle(int cx, int cy, int r, uint16_t c) {
    for (int y = -r; y <= r; y++) {
        int w = (int)sqrtf((float)(r * r - y * y));
        hline(cx - w, cx + w, cy + y, c);
    }
}
void fill_tri2d(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t c) {
    if (y1 < y0) { rg_swap(x0, x1); rg_swap(y0, y1); }
    if (y2 < y0) { rg_swap(x0, x2); rg_swap(y0, y2); }
    if (y2 < y1) { rg_swap(x1, x2); rg_swap(y1, y2); }
    if (y2 == y0) { hline(rg_min(x0, rg_min(x1, x2)), rg_max(x0, rg_max(x1, x2)), y0, c); return; }
    for (int y = y0; y <= y2; y++) {
        int xa = x0 + (x2 - x0) * (y - y0) / (y2 - y0);
        int xb;
        if (y < y1) xb = (y1 == y0) ? x1 : x0 + (x1 - x0) * (y - y0) / (y1 - y0);
        else xb = (y2 == y1) ? x1 : x1 + (x2 - x1) * (y - y1) / (y2 - y1);
        hline(xa, xb, y, c);
    }
}
void gradient_v(int x, int y, int w, int h, uint16_t top, uint16_t bottom) {
    for (int j = 0; j < h; j++) hline(x, x + w - 1, y + j, c565_mix(top, bottom, h > 1 ? j * 256 / (h - 1) : 0));
}

// ---------------------------------------------------------------------------
// 5x7 font, rows top->bottom, bit4 = leftmost column. ASCII 32..95 + icons.
// ---------------------------------------------------------------------------
static const uint8_t kFont[][7] = {
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}, // ' '
    {0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04}, // !
    {0x0A, 0x0A, 0x00, 0x00, 0x00, 0x00, 0x00}, // "
    {0x0A, 0x0A, 0x1F, 0x0A, 0x1F, 0x0A, 0x0A}, // #
    {0x04, 0x0F, 0x14, 0x0E, 0x05, 0x1E, 0x04}, // $
    {0x18, 0x19, 0x02, 0x04, 0x08, 0x13, 0x03}, // %
    {0x0C, 0x12, 0x14, 0x08, 0x15, 0x12, 0x0D}, // &
    {0x04, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00}, // '
    {0x02, 0x04, 0x08, 0x08, 0x08, 0x04, 0x02}, // (
    {0x08, 0x04, 0x02, 0x02, 0x02, 0x04, 0x08}, // )
    {0x00, 0x04, 0x15, 0x0E, 0x15, 0x04, 0x00}, // *
    {0x00, 0x04, 0x04, 0x1F, 0x04, 0x04, 0x00}, // +
    {0x00, 0x00, 0x00, 0x00, 0x0C, 0x04, 0x08}, // ,
    {0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00}, // -
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C}, // .
    {0x00, 0x01, 0x02, 0x04, 0x08, 0x10, 0x00}, // /
    {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}, // 0
    {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}, // 1
    {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F}, // 2
    {0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E}, // 3
    {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}, // 4
    {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E}, // 5
    {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}, // 6
    {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}, // 7
    {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}, // 8
    {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C}, // 9
    {0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x0C, 0x00}, // :
    {0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x04, 0x08}, // ;
    {0x02, 0x04, 0x08, 0x10, 0x08, 0x04, 0x02}, // <
    {0x00, 0x00, 0x1F, 0x00, 0x1F, 0x00, 0x00}, // =
    {0x08, 0x04, 0x02, 0x01, 0x02, 0x04, 0x08}, // >
    {0x0E, 0x11, 0x01, 0x02, 0x04, 0x00, 0x04}, // ?
    {0x0E, 0x11, 0x01, 0x0D, 0x15, 0x15, 0x0E}, // @
    {0x0E, 0x11, 0x11, 0x11, 0x1F, 0x11, 0x11}, // A
    {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E}, // B
    {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}, // C
    {0x1C, 0x12, 0x11, 0x11, 0x11, 0x12, 0x1C}, // D
    {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}, // E
    {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10}, // F
    {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F}, // G
    {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}, // H
    {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}, // I
    {0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C}, // J
    {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}, // K
    {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F}, // L
    {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}, // M
    {0x11, 0x11, 0x19, 0x15, 0x13, 0x11, 0x11}, // N
    {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}, // O
    {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}, // P
    {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D}, // Q
    {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}, // R
    {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}, // S
    {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}, // T
    {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}, // U
    {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04}, // V
    {0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A}, // W
    {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11}, // X
    {0x11, 0x11, 0x11, 0x0A, 0x04, 0x04, 0x04}, // Y
    {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F}, // Z
    {0x0E, 0x08, 0x08, 0x08, 0x08, 0x08, 0x0E}, // [
    {0x00, 0x10, 0x08, 0x04, 0x02, 0x01, 0x00}, // backslash
    {0x0E, 0x02, 0x02, 0x02, 0x02, 0x02, 0x0E}, // ]
    {0x04, 0x0A, 0x11, 0x00, 0x00, 0x00, 0x00}, // ^
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1F}, // _
};
static const uint8_t kIcons[][7] = {
    {0x04, 0x0E, 0x15, 0x04, 0x04, 0x04, 0x04}, // up
    {0x04, 0x04, 0x04, 0x04, 0x15, 0x0E, 0x04}, // down
    {0x00, 0x04, 0x08, 0x1F, 0x08, 0x04, 0x00}, // left
    {0x00, 0x04, 0x02, 0x1F, 0x02, 0x04, 0x00}, // right
    {0x00, 0x0E, 0x1F, 0x15, 0x1F, 0x0E, 0x00}, // ball
    {0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F}, // block
    {0x04, 0x04, 0x1F, 0x0E, 0x0E, 0x1B, 0x11}, // star
};
static const uint8_t kBar[7] = {0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04};

const uint8_t* glyph_bits(int ch) {
    if (ch >= 'a' && ch <= 'z') ch -= 32;
    if (ch == '|') return kBar;
    if (ch >= 32 && ch <= 95) return kFont[ch - 32];
    if (ch >= GLYPH_UP && ch <= GLYPH_STAR) return kIcons[ch - GLYPH_UP];
    return kFont[0];
}

int text(int x, int y, const char* s, uint16_t c, int scale) {
    int x0 = x;
    for (; *s; s++) {
        if (*s == '\n') { y += 8 * scale; x = x0; continue; }
        const uint8_t* g = glyph_bits((uint8_t)*s);
        for (int r = 0; r < 7; r++) {
            uint8_t bits = g[r];
            if (!bits) continue;
            for (int cc = 0; cc < 5; cc++)
                if (bits & (0x10 >> cc)) {
                    if (scale == 1) pset(x + cc, y + r, c);
                    else fill_rect(x + cc * scale, y + r * scale, scale, scale, c);
                }
        }
        x += 6 * scale;
    }
    return x;
}
int text_shadow(int x, int y, const char* s, uint16_t c, int scale, uint16_t sh) {
    text(x + scale, y + scale, s, sh, scale);
    return text(x, y, s, c, scale);
}
int text_width(const char* s, int scale) {
    int w = 0, best = 0;
    for (; *s; s++) {
        if (*s == '\n') { best = rg_max(best, w); w = 0; continue; }
        w += 6 * scale;
    }
    best = rg_max(best, w);
    return best > 0 ? best - scale : 0;
}
void text_center(int cx, int y, const char* s, uint16_t c, int scale, bool shadow) {
    int x = cx - text_width(s, scale) / 2;
    if (shadow) text_shadow(x, y, s, c, scale, 0); else text(x, y, s, c, scale);
}
void text_right(int rx, int y, const char* s, uint16_t c, int scale) { text(rx - text_width(s, scale), y, s, c, scale); }

} // namespace gfx
