// 3D renderer front-end: transforms, near/frustum clipping, flat lighting,
// back-face culling, box primitives for articulated characters, ground
// painter pass and depth-tested billboards.
#pragma once
#include "camera.h"
#include "rasterizer.h"

namespace r3d {

extern Camera* cam;
extern int quality;          // 0 low, 1 medium, 2 high

void init();
void begin(Camera& c, int vp_h);

// Lighting
void set_light(Vec3f dir_to_light, int ambient /*0..256*/, int diffuse /*0..256*/);
uint16_t shade(uint16_t col, const Vec3f& world_normal);

// Projection helpers (float path, for HUD markers)
bool project(const Vec3f& w, float* sx, float* sy, float* camz);
bool sphere_visible(const Vec3f& c, float r);
float cam_distance(const Vec3f& p);

// Ground painter pass (z = 0 plane objects), no depth test.
void ground_poly(const Vec3f* pts, int n, uint16_t col);
void ground_rect(float x0, float y0, float x1, float y1, uint16_t col);
void ground_line(const Vec3f& a, const Vec3f& b, float halfw, uint16_t col);
void ground_ellipse(float x, float y, float rx, float ry, uint16_t col, int segs);
void ground_shadow(float x, float y, float rx, float ry, int segs);   // darkens

// Depth-tested float polygon (stadium/static geometry)
void world_poly(const Vec3f* pts, int n, uint16_t col, bool lit = true, bool two_sided = false);
void world_box(const Vec3f& mn, const Vec3f& mx, uint16_t col);

// Fixed-point box under a model->world transform (characters, props).
// taper scales the +Z face in x/y (e.g. torso wider at the top).
void box(const M34& mw, const V3& mn, const V3& mx, uint16_t col, fix taper = FIX_ONE);
// Same but with the view already combined (mc = view*mw) and world normals
// taken from mw. Used by the character renderer which caches matrices.
void box_mc(const M34& mc, const M34& mw, const V3& mn, const V3& mx, uint16_t col, fix taper);

// Small closed triangle mesh (ball, flag). Triangles CCW-outward in model space.
void mesh(const M34& mw, const V3* verts, int nv, const uint8_t (*tris)[3], const uint16_t* cols, int nt);
// Depth-tested screen rectangle at a world point (crowd, flags, particles).
bool project_fixed(const V3& world, int* sx, int* sy, uint16_t* depth, int32_t* inv_scale);
} // namespace r3d
