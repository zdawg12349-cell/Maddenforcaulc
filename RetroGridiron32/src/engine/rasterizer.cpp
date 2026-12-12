#include "rasterizer.h"
#include "../platform/display.h"

namespace rast {

Stats stats;
int vp_x0 = 0, vp_y0 = 0, vp_x1 = SCREEN_W, vp_y1 = SCREEN_H;

void set_viewport(int x0, int y0, int x1, int y1) {
    vp_x0 = rg_max(0, x0); vp_y0 = rg_max(0, y0);
    vp_x1 = rg_min(SCREEN_W, x1); vp_y1 = rg_min(SCREEN_H, y1);
}
void reset_stats() { memset(&stats, 0, sizeof(stats)); }

static const int32_t ZMAX = 65535 << 12;

// Edge stepper in 16.16 pixel units
struct Edge {
    int32_t x;      // Q16 pixels at current row
    int32_t step;   // Q16 per row
};

static inline void edge_init(Edge& e, const SV& a, const SV& b, int32_t ystartQ4) {
    int32_t dy = b.y - a.y;
    int64_t slope = dy ? (((int64_t)(b.x - a.x)) << 16) / dy : 0;   // unitless ratio, Q16
    e.step = (int32_t)slope;
    e.x = (a.x << 12) + (int32_t)(((int64_t)(ystartQ4 - a.y) * slope) >> 4);
}

template <int MODE>
static void raster(const SV* v0, const SV* v1, const SV* v2, uint16_t col) {
    stats.tris_in++;
    if (v1->y < v0->y) rg_swap(v0, v1);
    if (v2->y < v0->y) rg_swap(v0, v2);
    if (v2->y < v1->y) rg_swap(v1, v2);
    if (v2->y <= v0->y) return;
    // rows whose centres (py*16+8) lie in [v0.y, v2.y)
    int ys = (v0->y - 8 + 15) >> 4;
    int ye = (v2->y - 8 + 15) >> 4;
    int ymid = (v1->y - 8 + 15) >> 4;
    if (ys < vp_y0) ys = vp_y0;
    if (ye > vp_y1) ye = vp_y1;
    if (ys >= ye) return;

    int64_t area = (int64_t)(v1->x - v0->x) * (v2->y - v0->y) - (int64_t)(v2->x - v0->x) * (v1->y - v0->y);
    if (area == 0) return;
    const bool ZT = MODE == 1;
    int32_t dzdx = 0, dzdy = 0;
    if (ZT) {
        int64_t nzx = (int64_t)(v1->z - v0->z) * (v2->y - v0->y) - (int64_t)(v2->z - v0->z) * (v1->y - v0->y);
        int64_t nzy = (int64_t)(v2->z - v0->z) * (v1->x - v0->x) - (int64_t)(v1->z - v0->z) * (v2->x - v0->x);
        dzdx = (int32_t)((nzx * 16) / area);
        dzdy = (int32_t)((nzy * 16) / area);
    }
    // Long edge v0->v2 is on the left if v1 is to the right of it.
    bool longLeft;
    {
        int64_t xl = (int64_t)v0->x * (v2->y - v0->y) + (int64_t)(v2->x - v0->x) * (v1->y - v0->y);
        longLeft = xl < (int64_t)v1->x * (v2->y - v0->y);
    }
    int32_t yc = ys * 16 + 8;
    Edge L, S;
    edge_init(L, *v0, *v2, yc);
    bool secondHalf = ys >= ymid;
    if (!secondHalf) edge_init(S, *v0, *v1, yc);
    else edge_init(S, *v1, *v2, yc);

    for (int y = ys; y < ye; y++, yc += 16) {
        if (!secondHalf && y >= ymid) { secondHalf = true; edge_init(S, *v1, *v2, yc); }
        int32_t xa = longLeft ? L.x : S.x;
        int32_t xb = longLeft ? S.x : L.x;
        int x0 = (xa - 32768 + 65535) >> 16;
        int x1 = (xb - 32768 + 65535) >> 16;
        if (x0 < vp_x0) x0 = vp_x0;
        if (x1 > vp_x1) x1 = vp_x1;
        if (x0 < x1) {
            uint16_t* row = gfx::fb + y * SCREEN_W;
            stats.pixels += x1 - x0;
            if (ZT) {
                uint16_t* zr = gfx::zb + y * SCREEN_W;
                int64_t zz = (int64_t)v0->z + ((((int64_t)(x0 * 16 + 8 - v0->x)) * dzdx + ((int64_t)(yc - v0->y)) * dzdy) >> 4);
                int32_t z = (int32_t)(zz < 0 ? 0 : (zz > ZMAX ? ZMAX : zz));
                // clamp across the span to avoid wrap on extreme slopes
                int64_t zend = zz + (int64_t)dzdx * (x1 - x0);
                bool safe = zend >= 0 && zend <= ZMAX && zz >= 0 && zz <= ZMAX;
                if (safe) {
                    for (int x = x0; x < x1; x++) {
                        uint16_t d = (uint16_t)(z >> 12);
                        if (d > zr[x]) { zr[x] = d; row[x] = col; }
                        z += dzdx;
                    }
                } else {
                    for (int x = x0; x < x1; x++) {
                        int64_t zc = zz < 0 ? 0 : (zz > ZMAX ? ZMAX : zz);
                        uint16_t d = (uint16_t)(zc >> 12);
                        if (d > zr[x]) { zr[x] = d; row[x] = col; }
                        zz += dzdx;
                    }
                }
            } else if (MODE == 2) {
                for (int x = x0; x < x1; x++) row[x] = (row[x] >> 1) & 0x7BEF;
            } else {
                for (int x = x0; x < x1; x++) row[x] = col;
            }
        }
        L.x += L.step;
        S.x += S.step;
    }
    stats.tris_drawn++;
}

void tri(const SV& a, const SV& b, const SV& c, uint16_t col) { raster<1>(&a, &b, &c, col); }
void tri_nodepth(const SV& a, const SV& b, const SV& c, uint16_t col) { raster<0>(&a, &b, &c, col); }
void tri_darken(const SV& a, const SV& b, const SV& c) { raster<2>(&a, &b, &c, 0); }

void zrect(int x0, int y0, int x1, int y1, uint16_t depth, uint16_t col) {
    if (x0 < vp_x0) x0 = vp_x0;
    if (y0 < vp_y0) y0 = vp_y0;
    if (x1 > vp_x1) x1 = vp_x1;
    if (y1 > vp_y1) y1 = vp_y1;
    if (x1 <= x0 || y1 <= y0) return;
    stats.rects++;
    stats.pixels += (uint32_t)((x1 - x0) * (y1 - y0));
    for (int y = y0; y < y1; y++) {
        uint16_t* row = gfx::fb + y * SCREEN_W;
        uint16_t* zr = gfx::zb + y * SCREEN_W;
        for (int x = x0; x < x1; x++)
            if (depth > zr[x]) { zr[x] = depth; row[x] = col; }
    }
}
void zrect_nowrite(int x0, int y0, int x1, int y1, uint16_t depth, uint16_t col) {
    if (x0 < vp_x0) x0 = vp_x0;
    if (y0 < vp_y0) y0 = vp_y0;
    if (x1 > vp_x1) x1 = vp_x1;
    if (y1 > vp_y1) y1 = vp_y1;
    if (x1 <= x0 || y1 <= y0) return;
    stats.rects++;
    stats.pixels += (uint32_t)((x1 - x0) * (y1 - y0));
    for (int y = y0; y < y1; y++) {
        uint16_t* row = gfx::fb + y * SCREEN_W;
        uint16_t* zr = gfx::zb + y * SCREEN_W;
        for (int x = x0; x < x1; x++)
            if (depth > zr[x]) row[x] = col;
    }
}

} // namespace rast
