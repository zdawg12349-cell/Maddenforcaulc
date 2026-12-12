// Fixed-point (16.16) 3D math. The ARM926EJ-S in the CX II has no FPU, so the
// per-vertex work (players, crowd) is done in integer math.
#pragma once
#include "../common.h"

typedef int32_t fix;
#define FIX_ONE 65536
#define FIX_SHIFT 16

static inline fix f2x(float f) { return (fix)(f * 65536.0f); }
static inline float x2f(fix x) { return x * (1.0f / 65536.0f); }
static inline fix xmul(fix a, fix b) { return (fix)(((int64_t)a * b) >> 16); }

// Binary angles: 4096 units per full turn.
#define ANG_FULL 4096
#define ANG_MASK 4095
void math_init();
fix isin(int a);
fix icos(int a);
static inline int ang_from_rad(float r) { return ((int)(r * (ANG_FULL / (2.0f * RG_PI)))) & ANG_MASK; }
static inline int ang_from_deg(float d) { return ((int)(d * (ANG_FULL / 360.0f))) & ANG_MASK; }

struct V3 {
    fix x, y, z;
};
static inline V3 v3(fix x, fix y, fix z) { V3 v; v.x = x; v.y = y; v.z = z; return v; }
static inline V3 v3f(float x, float y, float z) { return v3(f2x(x), f2x(y), f2x(z)); }

// 3x4 affine matrix: rows 0..2 = rotation/scale (Q16), column 3 = translation (Q16)
struct M34 {
    fix m[3][4];
};
void m34_identity(M34& o);
void m34_mul(M34& o, const M34& a, const M34& b);   // o = a * b
static inline V3 m34_apply(const M34& M, const V3& v) {
    V3 r;
    r.x = (fix)((((int64_t)M.m[0][0] * v.x + (int64_t)M.m[0][1] * v.y + (int64_t)M.m[0][2] * v.z) >> 16) + M.m[0][3]);
    r.y = (fix)((((int64_t)M.m[1][0] * v.x + (int64_t)M.m[1][1] * v.y + (int64_t)M.m[1][2] * v.z) >> 16) + M.m[1][3]);
    r.z = (fix)((((int64_t)M.m[2][0] * v.x + (int64_t)M.m[2][1] * v.y + (int64_t)M.m[2][2] * v.z) >> 16) + M.m[2][3]);
    return r;
}
// Rotation from Euler angles (binary angles): R = Rz(yaw) * Rx(pitch) * Ry(roll)
void m34_rotation(M34& o, int yaw, int pitch, int roll);
void m34_set_translation(M34& o, fix x, fix y, fix z);
void m34_scale_axes(M34& o, fix sx, fix sy, fix sz);   // scales columns (local axes)
