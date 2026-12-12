#include "renderer.h"
#include "../platform/display.h"

namespace r3d {

Camera* cam = 0;
int quality = 2;

static const float NEAR_F = 0.30f;
static const fix NEAR_X = 19661;            // 0.30 in Q16
static Vec3f s_light(0.35f, 0.45f, 0.82f);
static int s_amb = 150, s_dif = 120;
static int32_t s_cx16, s_cy16, s_focal16;   // Q4 screen params
static float s_cxp, s_cyp;                  // clip-plane params (pixels)

void init() { s_light = s_light.norm(); }

void set_light(Vec3f d, int ambient, int diffuse) { s_light = d.norm(); s_amb = ambient; s_dif = diffuse; }

uint16_t shade(uint16_t col, const Vec3f& n) {
    float d = n.dot(s_light);
    int s = s_amb + (d > 0 ? (int)(d * s_dif) : (int)(d * 30));
    return c565_scale(col, rg_clamp(s, 40, 300));
}
static inline uint16_t shade_dot(uint16_t col, int32_t dotq16) {
    int s = s_amb + (dotq16 > 0 ? ((dotq16 >> 8) * s_dif >> 8) : ((dotq16 >> 8) * 30 >> 8));
    return c565_scale(col, rg_clamp(s, 40, 300));
}

void begin(Camera& c, int vp_h) {
    cam = &c;
    c.setup(SCREEN_W, vp_h);
    rast::set_viewport(0, 0, SCREEN_W, vp_h);
    s_cx16 = (int32_t)(c.cx * 16);
    s_cy16 = (int32_t)(c.cy * 16);
    s_focal16 = (int32_t)(c.focal * 16);
    s_cxp = c.cx + 1.0f;
    s_cyp = c.cy + 1.0f;
}

// ----- float projection --------------------------------------------------
static inline void proj_f(const Vec3f& v, rast::SV& o) {
    float iz = 1.0f / v.z;
    float sx = cam->cx + cam->focal * v.x * iz;
    float sy = cam->cy - cam->focal * v.y * iz;
    sx = rg_clamp(sx, -8000.0f, 8000.0f);
    sy = rg_clamp(sy, -8000.0f, 8000.0f);
    o.x = (int32_t)(sx * 16.0f);
    o.y = (int32_t)(sy * 16.0f);
    float d = 67108864.0f * iz;   // 2^26 / z == (2^23/z) << 3
    o.z = d > (float)(65535 << 12) ? (65535 << 12) : (int32_t)d;
}

bool project(const Vec3f& w, float* sx, float* sy, float* camz) {
    Vec3f c = cam->to_cam(w);
    if (c.z < NEAR_F) return false;
    *sx = cam->cx + cam->focal * c.x / c.z;
    *sy = cam->cy - cam->focal * c.y / c.z;
    if (camz) *camz = c.z;
    return true;
}

float cam_distance(const Vec3f& p) { return (p - cam->eye).len(); }

bool sphere_visible(const Vec3f& c, float r) {
    Vec3f v = cam->to_cam(c);
    if (v.z < NEAR_F - r) return false;
    if (v.z > 400.0f + r) return false;
    // side planes: normalised (focal, cx) etc.
    float lenH = sqrtf(cam->focal * cam->focal + cam->cx * cam->cx);
    float lenV = sqrtf(cam->focal * cam->focal + cam->cy * cam->cy);
    if ((cam->focal * v.x + cam->cx * v.z) / lenH < -r) return false;
    if ((cam->cx * v.z - cam->focal * v.x) / lenH < -r) return false;
    if ((cam->cy * v.z - cam->focal * v.y) / lenV < -r) return false;
    if ((cam->focal * v.y + (cam->vp_h - cam->cy) * v.z) / lenV < -r) return false;
    return true;
}

// ----- polygon clipping (float camera space) ------------------------------
static float plane_eval(int p, const Vec3f& v) {
    switch (p) {
    case 0: return v.z - NEAR_F;
    case 1: return cam->focal * v.x + s_cxp * v.z;
    case 2: return s_cxp * v.z - cam->focal * v.x;
    case 3: return s_cyp * v.z - cam->focal * v.y;
    default: return cam->focal * v.y + (cam->vp_h - cam->cy + 1.0f) * v.z;
    }
}

static int clip_poly(Vec3f* in, int n, Vec3f* out, int plane) {
    int m = 0;
    for (int i = 0; i < n; i++) {
        const Vec3f& a = in[i];
        const Vec3f& b = in[(i + 1) % n];
        float da = plane_eval(plane, a), db = plane_eval(plane, b);
        if (da >= 0) out[m++] = a;
        if ((da >= 0) != (db >= 0)) {
            float t = da / (da - db);
            out[m++] = a + (b - a) * t;
        }
    }
    return m;
}

// clip against near (+ optionally all side planes), returns vertex count in buf
static int clip_all(Vec3f* buf, int n, bool sides) {
    Vec3f tmp[24];
    n = clip_poly(buf, n, tmp, 0);
    if (n < 3) return 0;
    if (!sides) { for (int i = 0; i < n; i++) buf[i] = tmp[i]; return n; }
    Vec3f* a = tmp; Vec3f* b = buf;
    for (int p = 1; p <= 4; p++) {
        n = clip_poly(a, n, b, p);
        if (n < 3) return 0;
        Vec3f* t = a; a = b; b = t;
    }
    if (a != buf) for (int i = 0; i < n; i++) buf[i] = a[i];
    return n;
}

static void raster_fan(const Vec3f* cv, int n, uint16_t col, int mode) {
    rast::SV sv[24];
    for (int i = 0; i < n; i++) proj_f(cv[i], sv[i]);
    for (int i = 1; i + 1 < n; i++) {
        if (mode == 0) rast::tri_nodepth(sv[0], sv[i], sv[i + 1], col);
        else if (mode == 1) rast::tri(sv[0], sv[i], sv[i + 1], col);
        else rast::tri_darken(sv[0], sv[i], sv[i + 1]);
    }
}

void ground_poly(const Vec3f* pts, int n, uint16_t col) {
    Vec3f buf[24];
    if (n > 8) n = 8;
    for (int i = 0; i < n; i++) buf[i] = cam->to_cam(pts[i]);
    n = clip_all(buf, n, true);
    if (n >= 3) raster_fan(buf, n, col, 0);
}

void ground_rect(float x0, float y0, float x1, float y1, uint16_t col) {
    Vec3f p[4] = {Vec3f(x0, y0, 0), Vec3f(x1, y0, 0), Vec3f(x1, y1, 0), Vec3f(x0, y1, 0)};
    ground_poly(p, 4, col);
}

void ground_ellipse(float x, float y, float rx, float ry, uint16_t col, int segs) {
    Vec3f p[8];
    segs = rg_clamp(segs, 4, 8);
    for (int i = 0; i < segs; i++) {
        float a = i * 2 * RG_PI / segs;
        p[i] = Vec3f(x + cosf(a) * rx, y + sinf(a) * ry, 0);
    }
    ground_poly(p, segs, col);
}

void ground_shadow(float x, float y, float rx, float ry, int segs) {
    static const float kc[8] = {1, 0.7071f, 0, -0.7071f, -1, -0.7071f, 0, 0.7071f};
    Vec3f buf[24];
    segs = 8;
    for (int i = 0; i < segs; i++) buf[i] = cam->to_cam(Vec3f(x + kc[i] * rx, y + kc[(i + 6) & 7] * ry, 0.02f));
    int n = clip_all(buf, segs, true);
    if (n >= 3) raster_fan(buf, n, 0, 2);
}

static void line2d_clipped(Vec3f a, Vec3f b, uint16_t col) {
    // clip segment against all 5 planes in camera space then draw 1px line
    for (int p = 0; p < 5; p++) {
        float da = plane_eval(p, a), db = plane_eval(p, b);
        if (da < 0 && db < 0) return;
        if (da < 0) a = a + (b - a) * (da / (da - db));
        else if (db < 0) b = a + (b - a) * (da / (da - db));
    }
    int x0 = (int)(cam->cx + cam->focal * a.x / a.z), y0 = (int)(cam->cy - cam->focal * a.y / a.z);
    int x1 = (int)(cam->cx + cam->focal * b.x / b.z), y1 = (int)(cam->cy - cam->focal * b.y / b.z);
    int vy1 = rast::vp_y1 - 1;
    // Bresenham restricted to viewport
    int dx = rg_abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -rg_abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (int guard = 0; guard < 2048; guard++) {
        if ((unsigned)x0 < SCREEN_W && y0 >= 0 && y0 <= vy1) gfx::fb[y0 * SCREEN_W + x0] = col;
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void ground_line(const Vec3f& a, const Vec3f& b, float halfw, uint16_t col) {
    Vec3f d = b - a;
    float l = sqrtf(d.x * d.x + d.y * d.y);
    if (l < 1e-4f) return;
    Vec3f perp(-d.y / l * halfw, d.x / l * halfw, 0);
    Vec3f q[4] = {a + perp, b + perp, b - perp, a - perp};
    ground_poly(q, 4, col);
    // guarantee a continuous 1px line where the quad becomes sub-pixel
    Vec3f ca = cam->to_cam(a), cb = cam->to_cam(b);
    float zfar = rg_max(ca.z, cb.z);
    if (zfar > 0 && halfw * 2 * cam->focal / zfar < 1.6f) line2d_clipped(ca, cb, col);
}

void world_poly(const Vec3f* pts, int n, uint16_t col, bool lit, bool two_sided) {
    if (n > 8) n = 8;
    Vec3f nrm = (pts[1] - pts[0]).cross(pts[2] - pts[0]).norm();
    // back-face cull in world space (or flip for two-sided surfaces)
    if ((cam->eye - pts[0]).dot(nrm) <= 0) {
        if (!two_sided) return;
        nrm = nrm * -1.0f;
    }
    Vec3f buf[24];
    bool needSides = false;
    for (int i = 0; i < n; i++) {
        buf[i] = cam->to_cam(pts[i]);
        if (buf[i].z < NEAR_F || rg_abs(buf[i].x) > buf[i].z * 4 || rg_abs(buf[i].y) > buf[i].z * 4) needSides = true;
    }
    int m = clip_all(buf, n, needSides);
    if (m < 3) return;
    raster_fan(buf, m, lit ? shade(col, nrm) : col, 1);
}

void world_box(const Vec3f& mn, const Vec3f& mx, uint16_t col) {
    Vec3f c[8];
    for (int i = 0; i < 8; i++) c[i] = Vec3f(i & 1 ? mx.x : mn.x, i & 2 ? mx.y : mn.y, i & 4 ? mx.z : mn.z);
    static const uint8_t F[6][4] = {{0, 2, 3, 1}, {4, 5, 7, 6}, {0, 4, 6, 2}, {1, 3, 7, 5}, {0, 1, 5, 4}, {2, 6, 7, 3}};
    for (int f = 0; f < 6; f++) {
        Vec3f p[4] = {c[F[f][0]], c[F[f][1]], c[F[f][2]], c[F[f][3]]};
        world_poly(p, 4, col, true);
    }
}

// ----- fixed-point boxes ------------------------------------------------------
static const uint8_t kFaces[6][4] = {
    {0, 2, 6, 4},   // -X
    {1, 3, 7, 5},   // +X
    {0, 1, 5, 4},   // -Y
    {2, 6, 7, 3},   // +Y
    {0, 2, 3, 1},   // -Z
    {4, 5, 7, 6},   // +Z
};

static inline void proj_x(const V3& c, rast::SV& o) {
    int32_t zq8 = c.z >> 8;
    if (zq8 < 64) zq8 = 64;
    uint32_t rz = 0x7FFFFFFFu / (uint32_t)zq8;               // 2^23 / z
    int64_t tx = ((int64_t)c.x * rz) >> 23;                  // x/z  Q16
    int64_t ty = ((int64_t)c.y * rz) >> 23;
    int64_t sx = s_cx16 + ((tx * s_focal16) >> 16);
    int64_t sy = s_cy16 - ((ty * s_focal16) >> 16);
    o.x = (int32_t)(sx < -128000 ? -128000 : (sx > 128000 ? 128000 : sx));
    o.y = (int32_t)(sy < -128000 ? -128000 : (sy > 128000 ? 128000 : sy));
    uint32_t d = rz << 3;
    o.z = d > (uint32_t)(65535 << 12) ? (65535 << 12) : (int32_t)d;
}

void box(const M34& mw, const V3& mn, const V3& mx, uint16_t col, fix taper) {
    M34 mc;
    m34_mul(mc, cam->view, mw);
    box_mc(mc, mw, mn, mx, col, taper);
}

void box_mc(const M34& mc, const M34& mw, const V3& mn, const V3& mx, uint16_t col, fix taper) {
    V3 lc[8], cc[8];
    fix mxc = (mn.x + mx.x) >> 1, myc = (mn.y + mx.y) >> 1;
    for (int i = 0; i < 8; i++) {
        V3 p = v3(i & 1 ? mx.x : mn.x, i & 2 ? mx.y : mn.y, i & 4 ? mx.z : mn.z);
        if ((i & 4) && taper != FIX_ONE) {
            p.x = mxc + xmul(p.x - mxc, taper);
            p.y = myc + xmul(p.y - myc, taper);
        }
        lc[i] = p;
        cc[i] = m34_apply(mc, p);
    }
    int behind = 0;
    for (int i = 0; i < 8; i++) behind += cc[i].z < NEAR_X;
    if (behind == 8) return;
    // face shades from world-space axis normals (columns of mw)
    int32_t dots[3];
    for (int a = 0; a < 3; a++)
        dots[a] = (int32_t)(((int64_t)mw.m[0][a] * f2x(s_light.x) + (int64_t)mw.m[1][a] * f2x(s_light.y) + (int64_t)mw.m[2][a] * f2x(s_light.z)) >> 16);

    if (behind == 0) {
        rast::SV sv[8];
        for (int i = 0; i < 8; i++) proj_x(cc[i], sv[i]);
        for (int f = 0; f < 6; f++) {
            const uint8_t* F = kFaces[f];
            const rast::SV &a = sv[F[0]], &b = sv[F[1]], &c = sv[F[2]], &d = sv[F[3]];
            int64_t area = (int64_t)(b.x - a.x) * (c.y - a.y) - (int64_t)(c.x - a.x) * (b.y - a.y);
            if (area == 0) area = (int64_t)(c.x - a.x) * (d.y - a.y) - (int64_t)(d.x - a.x) * (c.y - a.y);
            if (area >= 0) continue;   // back-facing
            int axis = f >> 1;
            int32_t dq = (f & 1) ? dots[axis] : -dots[axis];
            uint16_t sc = shade_dot(col, dq);
            rast::tri(a, b, c, sc);
            rast::tri(a, c, d, sc);
        }
        return;
    }
    // slow path: per-face near clipping in float
    for (int f = 0; f < 6; f++) {
        const uint8_t* F = kFaces[f];
        Vec3f buf[24];
        for (int k = 0; k < 4; k++) buf[k] = Vec3f(x2f(cc[F[k]].x), x2f(cc[F[k]].y), x2f(cc[F[k]].z));
        // camera-space back-face test using face normal
        Vec3f n = (buf[1] - buf[0]).cross(buf[2] - buf[0]);
        // camera space is left-handed relative to world: front-facing when n.p > 0
        if (n.dot(buf[0]) <= 0) continue;
        int m = clip_all(buf, 4, true);
        if (m < 3) continue;
        int axis = f >> 1;
        int32_t dq = (f & 1) ? dots[axis] : -dots[axis];
        raster_fan(buf, m, shade_dot(col, dq), 1);
    }
    (void)lc;
}

void mesh(const M34& mw, const V3* verts, int nv, const uint8_t (*tris)[3], const uint16_t* cols, int nt) {
    M34 mc;
    m34_mul(mc, cam->view, mw);
    rast::SV sv[16];
    if (nv > 16) nv = 16;
    for (int i = 0; i < nv; i++) {
        V3 c = m34_apply(mc, verts[i]);
        if (c.z < NEAR_X) return;     // tiny objects: skip when crossing the near plane
        proj_x(c, sv[i]);
    }
    for (int t = 0; t < nt; t++) {
        const rast::SV &a = sv[tris[t][0]], &b = sv[tris[t][1]], &c = sv[tris[t][2]];
        int64_t area = (int64_t)(b.x - a.x) * (c.y - a.y) - (int64_t)(c.x - a.x) * (b.y - a.y);
        if (area >= 0) continue;
        // approximate lighting from the world-space triangle normal
        V3 wa = m34_apply(mw, verts[tris[t][0]]), wb = m34_apply(mw, verts[tris[t][1]]), wc = m34_apply(mw, verts[tris[t][2]]);
        Vec3f n = Vec3f(x2f(wb.x - wa.x), x2f(wb.y - wa.y), x2f(wb.z - wa.z)).cross(Vec3f(x2f(wc.x - wa.x), x2f(wc.y - wa.y), x2f(wc.z - wa.z)));
        rast::tri(a, b, c, shade(cols[t], n.norm()));
    }
}

bool project_fixed(const V3& w, int* sx, int* sy, uint16_t* depth, int32_t* ppy_q8) {
    V3 c = m34_apply(cam->view, w);
    if (c.z < NEAR_X) return false;
    rast::SV o;
    proj_x(c, o);
    *sx = o.x >> 4;
    *sy = o.y >> 4;
    *depth = (uint16_t)(o.z >> 12);
    if (ppy_q8) {
        uint32_t rz = 0x7FFFFFFFu / (uint32_t)rg_max(c.z >> 8, (fix)64);
        *ppy_q8 = (int32_t)(((int64_t)(s_focal16 >> 4) * rz) >> 15);
    }
    return true;
}

} // namespace r3d
