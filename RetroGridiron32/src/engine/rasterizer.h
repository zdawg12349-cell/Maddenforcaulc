// Scanline triangle rasterizer for the 320x240 RGB565 framebuffer.
// Vertices: x,y in 1/16 pixel (Q4) sub-pixel precision; z = depth in Q12
// (depth = scaled 1/z, larger = closer, linear in screen space).
#pragma once
#include "../common.h"

namespace rast {

struct SV {
    int32_t x, y;   // Q4 screen coords
    int32_t z;      // Q12 depth (0 .. 65535<<12)
};

// Work done since reset_stats(): triangles submitted / rasterised, depth-tested
// rectangles (crowd, billboards) and pixels tested (triangles + rectangles).
struct Stats {
    uint32_t tris_in, tris_drawn, rects, pixels;
};
extern Stats stats;
extern int vp_x0, vp_y0, vp_x1, vp_y1;   // viewport/scissor [x0,x1) x [y0,y1)

void set_viewport(int x0, int y0, int x1, int y1);
void reset_stats();
void tri(const SV& a, const SV& b, const SV& c, uint16_t col);        // depth test + write
void tri_nodepth(const SV& a, const SV& b, const SV& c, uint16_t col); // painter (ground)
void tri_darken(const SV& a, const SV& b, const SV& c);                // shadows
void zrect(int x0, int y0, int x1, int y1, uint16_t depth, uint16_t col);  // depth-tested box
void zrect_nowrite(int x0, int y0, int x1, int y1, uint16_t depth, uint16_t col);

} // namespace rast
