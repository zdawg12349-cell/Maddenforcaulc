#include "math3d.h"

static fix s_sin[ANG_FULL];
static bool s_inited = false;

void math_init() {
    if (s_inited) return;
    for (int i = 0; i < ANG_FULL; i++) s_sin[i] = (fix)lroundf(sinf(i * 2.0f * RG_PI / ANG_FULL) * 65536.0f);
    s_inited = true;
}
fix isin(int a) { return s_sin[a & ANG_MASK]; }
fix icos(int a) { return s_sin[(a + ANG_FULL / 4) & ANG_MASK]; }

void m34_identity(M34& o) {
    memset(&o, 0, sizeof(o));
    o.m[0][0] = o.m[1][1] = o.m[2][2] = FIX_ONE;
}

void m34_mul(M34& o, const M34& a, const M34& b) {
    M34 r;
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++)
            r.m[i][j] = (fix)(((int64_t)a.m[i][0] * b.m[0][j] + (int64_t)a.m[i][1] * b.m[1][j] + (int64_t)a.m[i][2] * b.m[2][j]) >> 16);
        r.m[i][3] = (fix)((((int64_t)a.m[i][0] * b.m[0][3] + (int64_t)a.m[i][1] * b.m[1][3] + (int64_t)a.m[i][2] * b.m[2][3]) >> 16) + a.m[i][3]);
    }
    o = r;
}

void m34_rotation(M34& o, int yaw, int pitch, int roll) {
    // Rz(y) * Rx(p) * Ry(r)
    fix cy = icos(yaw), sy = isin(yaw), cp = icos(pitch), sp = isin(pitch), cr = icos(roll), sr = isin(roll);
    // Rx*Ry
    // Rx = [1 0 0; 0 cp -sp; 0 sp cp], Ry = [cr 0 sr; 0 1 0; -sr 0 cr]
    fix a00 = cr, a01 = 0, a02 = sr;
    fix a10 = xmul(sp, sr), a11 = cp, a12 = -xmul(sp, cr);
    fix a20 = -xmul(cp, sr), a21 = sp, a22 = xmul(cp, cr);
    // Rz = [cy -sy 0; sy cy 0; 0 0 1]
    o.m[0][0] = xmul(cy, a00) - xmul(sy, a10);
    o.m[0][1] = xmul(cy, a01) - xmul(sy, a11);
    o.m[0][2] = xmul(cy, a02) - xmul(sy, a12);
    o.m[1][0] = xmul(sy, a00) + xmul(cy, a10);
    o.m[1][1] = xmul(sy, a01) + xmul(cy, a11);
    o.m[1][2] = xmul(sy, a02) + xmul(cy, a12);
    o.m[2][0] = a20; o.m[2][1] = a21; o.m[2][2] = a22;
    o.m[0][3] = o.m[1][3] = o.m[2][3] = 0;
}

void m34_set_translation(M34& o, fix x, fix y, fix z) { o.m[0][3] = x; o.m[1][3] = y; o.m[2][3] = z; }

void m34_scale_axes(M34& o, fix sx, fix sy, fix sz) {
    for (int i = 0; i < 3; i++) {
        o.m[i][0] = xmul(o.m[i][0], sx);
        o.m[i][1] = xmul(o.m[i][1], sy);
        o.m[i][2] = xmul(o.m[i][2], sz);
    }
}
