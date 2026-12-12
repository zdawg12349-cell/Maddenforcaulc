#include "stadium.h"
#include "../platform/display.h"
#include <stdlib.h>

namespace stadium {

static StadiumStyle S;
static float s_time = 0, s_excite = 0;

// ---------------------------------------------------------------- decals --
struct GRect { float x0, y0, x1, y1; uint16_t col; uint8_t group; };
struct Group { float cx, cy, r; };
static GRect* s_rects = 0;
static int s_nrects = 0, s_caprects = 0;
static Group s_groups[48];
static int s_ngroups = 0;

static void add_rect(float x0, float y0, float x1, float y1, uint16_t c, int g) {
    if (s_nrects >= s_caprects) {
        s_caprects = s_caprects ? s_caprects * 2 : 512;
        s_rects = (GRect*)realloc(s_rects, s_caprects * sizeof(GRect));
    }
    GRect& r = s_rects[s_nrects++];
    r.x0 = rg_min(x0, x1); r.x1 = rg_max(x0, x1);
    r.y0 = rg_min(y0, y1); r.y1 = rg_max(y0, y1);
    r.col = c; r.group = (uint8_t)g;
}

// Lay text flat on the field: U = reading direction, V = glyph "up".
static void place_text(const char* s, float cx, float cy, float cell, float ux, float uy, float vx, float vy, uint16_t col) {
    int n = (int)strlen(s);
    float w = (n * 6 - 1) * cell, h = 7 * cell;
    int g = s_ngroups++;
    s_groups[g].cx = cx; s_groups[g].cy = cy; s_groups[g].r = sqrtf(w * w + h * h) * 0.5f;
    float ox = cx - ux * w * 0.5f - vx * h * 0.5f, oy = cy - uy * w * 0.5f - vy * h * 0.5f;
    for (int i = 0; i < n; i++) {
        const uint8_t* gb = gfx::glyph_bits((uint8_t)s[i]);
        for (int r = 0; r < 7; r++) {
            int c = 0;
            while (c < 5) {
                if (!(gb[r] & (0x10 >> c))) { c++; continue; }
                int c0 = c;
                while (c < 5 && (gb[r] & (0x10 >> c))) c++;
                float u0 = (i * 6 + c0) * cell, u1 = (i * 6 + c) * cell;
                float v0 = (6 - r) * cell, v1 = (7 - r) * cell;
                add_rect(ox + ux * u0 + vx * v0, oy + uy * u0 + vy * v0, ox + ux * u1 + vx * v1, oy + uy * u1 + vy * v1, col, g);
            }
        }
    }
}

// ----------------------------------------------------------------- crowd --
struct Section {
    V3 base, dseat, drow;   // fixed-point
    uint16_t seats, rows;
    uint32_t first;         // index into s_people
    V3 center; fix radius;
};
static Section s_sec[64];
static int s_nsec = 0;
static uint8_t* s_people = 0;     // packed: shirt(3) skin(2) phase(3)
static int s_npeople = 0;
static uint16_t s_shirts[8], s_skins[4];

static void add_section(Vec3f base, Vec3f dseat, Vec3f drow, int seats, int rows) {
    // split long rows into chunks for culling
    const int CH = 40;
    for (int s0 = 0; s0 < seats; s0 += CH) {
        int n = rg_min(CH, seats - s0);
        if (s_nsec >= 64) return;
        Section& sc = s_sec[s_nsec++];
        Vec3f b = base + dseat * (float)s0;
        sc.base = v3f(b.x, b.y, b.z);
        sc.dseat = v3f(dseat.x, dseat.y, dseat.z);
        sc.drow = v3f(drow.x, drow.y, drow.z);
        sc.seats = (uint16_t)n; sc.rows = (uint16_t)rows;
        sc.first = s_npeople;
        Vec3f c = b + dseat * (n * 0.5f) + drow * (rows * 0.5f);
        sc.center = v3f(c.x, c.y, c.z);
        float r = (dseat * (float)n).len() * 0.5f + (drow * (float)rows).len() * 0.5f + 1.0f;
        sc.radius = f2x(r);
        s_npeople += n * rows;
    }
}

size_t crowd_memory_bytes() { return (size_t)s_npeople + sizeof(s_sec) + sizeof(s_shirts) + sizeof(s_skins); }
int crowd_count() { return s_npeople; }
void set_excitement(float e) { s_excite = rg_max(s_excite, rg_clamp(e, 0.0f, 1.0f)); }
void update(float dt) {
    s_time += dt;
    s_excite = rg_max(0.0f, s_excite - dt * 0.12f);
}
void reset_clock() { s_time = 0; s_excite = 0; }

static uint16_t s_green1, s_green2, s_apron, s_white, s_paint;

void init(const StadiumStyle& st, uint32_t seed) {
    S = st;
    Rng rng(seed);
    s_green1 = rgb565(46, 140, 52);
    s_green2 = rgb565(56, 156, 60);
    s_apron = rgb565(36, 110, 44);
    s_white = rgb565(245, 245, 245);
    s_paint = c565_scale(S.home_primary, 230);

    // decals ---------------------------------------------------------------
    s_nrects = 0; s_ngroups = 0;
    char buf[8];
    for (int yl = 10; yl <= 90; yl += 10) {
        int num = yl <= 50 ? yl : 100 - yl;
        snprintf(buf, sizeof(buf), "%d", num);
        place_text(buf, (float)yl, 8.0f, 0.30f, -1, 0, 0, -1, s_white);          // near side
        place_text(buf, (float)yl, FIELD_W - 8.0f, 0.30f, 1, 0, 0, 1, s_white);  // far side
    }
    float cell = rg_min(0.72f, 48.0f / (strlen(S.home_name) * 6.0f));
    place_text(S.home_name, -5.0f, FIELD_W * 0.5f, cell, 0, 1, -1, 0, s_white);
    place_text(S.home_name, 105.0f, FIELD_W * 0.5f, cell, 0, -1, 1, 0, s_white);

    // crowd ------------------------------------------------------------------
    free(s_people);
    s_nsec = 0; s_npeople = 0;
    const float sp = 0.85f;
    // lower bowl sides (slope from y=-14.5,z=2 back to y=-32,z=13.5)
    add_section(Vec3f(-27, -14.6f, 2.2f), Vec3f(sp, 0, 0), Vec3f(0, -1.35f, 0.85f), 184, 13);
    add_section(Vec3f(-27, FIELD_W + 14.6f, 2.2f), Vec3f(sp, 0, 0), Vec3f(0, 1.35f, 0.85f), 184, 13);
    // end zones
    add_section(Vec3f(-29.6f, -12, 2.2f), Vec3f(0, sp, 0), Vec3f(-1.35f, 0, 0.85f), 92, 12);
    add_section(Vec3f(129.6f, -12, 2.2f), Vec3f(0, sp, 0), Vec3f(1.35f, 0, 0.85f), 92, 12);
    // upper decks (sides)
    add_section(Vec3f(-24, -35.5f, 18.0f), Vec3f(sp * 1.1f, 0, 0), Vec3f(0, -1.5f, 1.05f), 160, 8);
    add_section(Vec3f(-24, FIELD_W + 35.5f, 18.0f), Vec3f(sp * 1.1f, 0, 0), Vec3f(0, 1.5f, 1.05f), 160, 8);
    s_people = (uint8_t*)malloc(s_npeople);
    for (int i = 0; i < s_npeople; i++) {
        int r = rng.range(0, 99);
        int shirt = r < 38 ? 0 : r < 58 ? 1 : r < 70 ? 2 : r < 80 ? 3 : r < 88 ? 4 : r < 94 ? 5 : r < 97 ? 6 : 7;
        // some empty seats show the concrete (shirt 7 = empty)
        s_people[i] = (uint8_t)(shirt | (rng.range(0, 3) << 3) | (rng.range(0, 7) << 5));
    }
    s_shirts[0] = S.home_primary;
    s_shirts[1] = S.home_secondary;
    s_shirts[2] = c565_scale(S.home_primary, 170);
    s_shirts[3] = S.away_primary;
    s_shirts[4] = rgb565(235, 235, 235);
    s_shirts[5] = rgb565(40, 40, 46);
    s_shirts[6] = rgb565(200, 60, 50);
    s_shirts[7] = 0;
    s_skins[0] = rgb565(240, 200, 160); s_skins[1] = rgb565(200, 150, 110);
    s_skins[2] = rgb565(140, 95, 60); s_skins[3] = rgb565(90, 60, 40);
}

// ------------------------------------------------------------ sky/ground --
void draw_sky_ground() {
    Camera* c = r3d::cam;
    // horizon row of the ground plane
    Vec3f fh(c->fwd.x, c->fwd.y, 0);
    fh = fh.norm();
    float uy = fh.dot(c->up), fz = fh.dot(c->fwd);
    int hz = fz > 0.01f ? (int)(c->cy - c->focal * uy / fz) : 0;
    hz = rg_clamp(hz, 0, c->vp_h);
    static uint16_t sky[SCREEN_H];
    static bool skyInit = false;
    if (!skyInit) {
        uint16_t top = rgb565(18, 26, 70), mid = rgb565(60, 80, 150), low = rgb565(240, 150, 90);
        for (int y = 0; y < SCREEN_H; y++) sky[y] = y < 120 ? c565_mix(top, mid, y * 256 / 120) : c565_mix(mid, low, (y - 120) * 256 / 120);
        skyInit = true;
    }
    for (int y = 0; y < c->vp_h; y++) {
        int sidx = rg_clamp(SCREEN_H - (hz - y) * 2, 0, SCREEN_H - 1);
        uint16_t col = y < hz ? sky[sidx] : s_apron;
        uint32_t v = col | ((uint32_t)col << 16);
        uint32_t* p = (uint32_t*)(gfx::fb + y * SCREEN_W);
        for (int i = 0; i < SCREEN_W / 2; i++) p[i] = v;
    }
    memset(gfx::zb, 0, SCREEN_W * c->vp_h * 2);
}

static void emblem(float cx, float cy, float r, int shape, uint16_t a, uint16_t b) {
    r3d::ground_ellipse(cx, cy, r, r, a, 8);
    r3d::ground_ellipse(cx, cy, r * 0.82f, r * 0.82f, b, 8);
    switch (shape % 4) {
    case 0: { Vec3f p[4] = {Vec3f(cx + r * 0.6f, cy, 0), Vec3f(cx, cy + r * 0.6f, 0), Vec3f(cx - r * 0.6f, cy, 0), Vec3f(cx, cy - r * 0.6f, 0)}; r3d::ground_poly(p, 4, a); break; }
    case 1: { Vec3f p[3] = {Vec3f(cx + r * 0.6f, cy, 0), Vec3f(cx - r * 0.4f, cy + r * 0.55f, 0), Vec3f(cx - r * 0.4f, cy - r * 0.55f, 0)}; r3d::ground_poly(p, 3, a); break; }
    case 2: r3d::ground_rect(cx - r * 0.45f, cy - r * 0.15f, cx + r * 0.45f, cy + r * 0.15f, a);
            r3d::ground_rect(cx - r * 0.15f, cy - r * 0.45f, cx + r * 0.15f, cy + r * 0.45f, a); break;
    default: {
        for (int i = 0; i < 5; i++) {
            float a0 = i * 2 * RG_PI / 5;
            Vec3f p[3] = {Vec3f(cx + cosf(a0) * r * 0.62f, cy + sinf(a0) * r * 0.62f, 0),
                          Vec3f(cx + cosf(a0 + 1.9f) * r * 0.25f, cy + sinf(a0 + 1.9f) * r * 0.25f, 0),
                          Vec3f(cx + cosf(a0 - 1.9f) * r * 0.25f, cy + sinf(a0 - 1.9f) * r * 0.25f, 0)};
            r3d::ground_poly(p, 3, a);
        }
        r3d::ground_ellipse(cx, cy, r * 0.27f, r * 0.27f, a, 5);
    }
    }
}

void draw_field(float los_x, float fd_x, bool show_lines) {
    Camera* c = r3d::cam;
    // sideline area, team bench zones and white border
    r3d::ground_rect(-24, -13, 124, 0, rgb565(44, 122, 50));
    r3d::ground_rect(-24, FIELD_W, 124, FIELD_W + 13, rgb565(44, 122, 50));
    r3d::ground_rect(30, -8.5f, 70, -2.5f, rgb565(52, 130, 58));
    r3d::ground_rect(30, FIELD_W + 2.5f, 70, FIELD_W + 8.5f, rgb565(52, 130, 58));
    r3d::ground_rect(-10.7f, -0.7f, 110.7f, FIELD_W + 0.7f, s_white);
    // turf stripes every 5 yards
    for (int i = 0; i < 20; i++) r3d::ground_rect(i * 5.0f, 0, i * 5.0f + 5.0f, FIELD_W, (i & 1) ? s_green1 : s_green2);
    // end zones
    r3d::ground_rect(-10, 0, 0, FIELD_W, s_paint);
    r3d::ground_rect(100, 0, 110, FIELD_W, s_paint);
    // midfield emblem
    if (r3d::sphere_visible(Vec3f(50, FIELD_W * 0.5f, 0), 6))
        emblem(50, FIELD_W * 0.5f, 5.0f, S.home_logo, S.home_secondary, S.home_primary);
    // numbers and end-zone lettering (culled per word)
    float maxd = r3d::quality >= 2 ? 75.0f : (r3d::quality == 1 ? 50.0f : 30.0f);
    for (int g = 0; g < s_ngroups; g++) {
        Group& gr = s_groups[g];
        Vec3f gc(gr.cx, gr.cy, 0);
        if ((gc - c->eye).len() > maxd + gr.r) continue;
        if (!r3d::sphere_visible(gc, gr.r)) continue;
        for (int i = 0; i < s_nrects; i++)
            if (s_rects[i].group == g) r3d::ground_rect(s_rects[i].x0, s_rects[i].y0, s_rects[i].x1, s_rects[i].y1, s_rects[i].col);
    }
    // lines
    r3d::ground_line(Vec3f(0, 0, 0), Vec3f(0, FIELD_W, 0), 0.14f, s_white);
    r3d::ground_line(Vec3f(100, 0, 0), Vec3f(100, FIELD_W, 0), 0.14f, s_white);
    for (int x = 5; x < 100; x += 5) r3d::ground_line(Vec3f((float)x, 0, 0), Vec3f((float)x, FIELD_W, 0), 0.09f, s_white);
    if (r3d::quality >= 1) {
        float fx = c->eye.x + c->fwd.x * 25.0f;
        int hx0 = rg_max(1, (int)(fx - 35)), hx1 = rg_min(99, (int)(fx + 35));
        for (int x = hx0; x <= hx1; x++) {
            if (x % 5 == 0) continue;
            float fxx = (float)x;
            r3d::ground_line(Vec3f(fxx, HASH_Y0 - 0.33f, 0), Vec3f(fxx, HASH_Y0 + 0.33f, 0), 0.06f, s_white);
            r3d::ground_line(Vec3f(fxx, HASH_Y1 - 0.33f, 0), Vec3f(fxx, HASH_Y1 + 0.33f, 0), 0.06f, s_white);
            if (r3d::quality >= 2) {
                r3d::ground_line(Vec3f(fxx, 0.4f, 0), Vec3f(fxx, 1.1f, 0), 0.06f, s_white);
                r3d::ground_line(Vec3f(fxx, FIELD_W - 1.1f, 0), Vec3f(fxx, FIELD_W - 0.4f, 0), 0.06f, s_white);
            }
        }
        // 2-point try marks
        r3d::ground_line(Vec3f(2, 26.2f, 0), Vec3f(2, 27.1f, 0), 0.08f, s_white);
        r3d::ground_line(Vec3f(98, 26.2f, 0), Vec3f(98, 27.1f, 0), 0.08f, s_white);
    }
    if (show_lines) {
        if (los_x > -9 && los_x < 109) r3d::ground_line(Vec3f(los_x, 0, 0), Vec3f(los_x, FIELD_W, 0), 0.12f, rgb565(40, 110, 255));
        if (fd_x > 0 && fd_x < 100) r3d::ground_line(Vec3f(fd_x, 0, 0), Vec3f(fd_x, FIELD_W, 0), 0.12f, rgb565(255, 230, 20));
    }
}

// ------------------------------------------------------------- structures --
static void goalpost(float x, float back) {
    uint16_t y = rgb565(250, 215, 40);
    float cy = FIELD_W * 0.5f, t = 0.09f;
    float px = x + back * 1.8f;
    r3d::world_box(Vec3f(px - 0.25f, cy - 0.25f, 0), Vec3f(px + 0.25f, cy + 0.25f, 1.2f), rgb565(30, 60, 140));   // pad
    r3d::world_box(Vec3f(px - t, cy - t, 1.2f), Vec3f(px + t, cy + t, 3.33f), y);
    r3d::world_box(Vec3f(rg_min(px, x) - t, cy - t, 3.25f), Vec3f(rg_max(px, x) + t, cy + t, 3.41f), y);
    r3d::world_box(Vec3f(x - t, cy - 3.08f, 3.25f), Vec3f(x + t, cy + 3.08f, 3.41f), y);
    r3d::world_box(Vec3f(x - t, cy - 3.08f - t, 3.33f), Vec3f(x + t, cy - 3.08f + t, 13.3f), y);
    r3d::world_box(Vec3f(x - t, cy + 3.08f - t, 3.33f), Vec3f(x + t, cy + 3.08f + t, 13.3f), y);
}

static void quad(Vec3f a, Vec3f b, Vec3f cc, Vec3f d, uint16_t col, bool lit = true) {
    Vec3f p[4] = {a, b, cc, d};
    r3d::world_poly(p, 4, col, lit, true);
}

static void light_tower(float x, float y) {
    if (!r3d::sphere_visible(Vec3f(x, y, 22), 24)) return;
    r3d::world_box(Vec3f(x - 0.6f, y - 0.6f, 0), Vec3f(x + 0.6f, y + 0.6f, 40), rgb565(110, 110, 120));
    r3d::world_box(Vec3f(x - 4, y - 0.8f, 40), Vec3f(x + 4, y + 0.8f, 45), rgb565(60, 60, 70));
    // glowing lamp faces (unlit, bright)
    float fy = y < 26 ? y + 0.85f : y - 0.85f;
    for (int i = 0; i < 4; i++) {
        float lx = x - 3.6f + i * 1.9f;
        if (y < 26) quad(Vec3f(lx, fy, 40.5f), Vec3f(lx + 1.5f, fy, 40.5f), Vec3f(lx + 1.5f, fy, 44.5f), Vec3f(lx, fy, 44.5f), rgb565(255, 252, 220), false);
        else quad(Vec3f(lx + 1.5f, fy, 40.5f), Vec3f(lx, fy, 40.5f), Vec3f(lx, fy, 44.5f), Vec3f(lx + 1.5f, fy, 44.5f), rgb565(255, 252, 220), false);
    }
}

void draw_structures(int hs, int as, const char* ha, const char* aa) {
    uint16_t concrete = rgb565(120, 118, 128), dark = rgb565(54, 54, 64);
    uint16_t wallA = c565_scale(S.home_primary, 200), wallB = rgb565(30, 34, 44);
    float W = FIELD_W;
    // perimeter walls (ad boards) facing the field
    for (int i = 0; i < 16; i++) {
        float x0 = -28 + i * 10.0f, x1 = x0 + 10.0f;
        uint16_t cw = (i & 1) ? wallA : wallB;
        if (r3d::sphere_visible(Vec3f(x0 + 5, -14, 1), 6)) quad(Vec3f(x0, -14, 0), Vec3f(x1, -14, 0), Vec3f(x1, -14, 1.6f), Vec3f(x0, -14, 1.6f), cw);
        if (r3d::sphere_visible(Vec3f(x0 + 5, W + 14, 1), 6)) quad(Vec3f(x1, W + 14, 0), Vec3f(x0, W + 14, 0), Vec3f(x0, W + 14, 1.6f), Vec3f(x1, W + 14, 1.6f), cw);
    }
    for (int i = 0; i < 8; i++) {
        float y0 = -14 + i * 10.17f, y1 = y0 + 10.17f;
        uint16_t cw = (i & 1) ? wallA : wallB;
        quad(Vec3f(-28, y1, 0), Vec3f(-28, y0, 0), Vec3f(-28, y0, 1.6f), Vec3f(-28, y1, 1.6f), cw);
        quad(Vec3f(128, y0, 0), Vec3f(128, y1, 0), Vec3f(128, y1, 1.6f), Vec3f(128, y0, 1.6f), cw);
    }
    // tunnel in the west end wall
    quad(Vec3f(-27.9f, 30.5f, 0), Vec3f(-27.9f, 22.8f, 0), Vec3f(-27.9f, 22.8f, 1.55f), Vec3f(-27.9f, 30.5f, 1.55f), rgb565(10, 10, 14), false);
    // lower bowl slopes
    quad(Vec3f(-28, -14, 1.6f), Vec3f(128, -14, 1.6f), Vec3f(128, -33, 13.6f), Vec3f(-28, -33, 13.6f), concrete);
    quad(Vec3f(128, W + 14, 1.6f), Vec3f(-28, W + 14, 1.6f), Vec3f(-28, W + 33, 13.6f), Vec3f(128, W + 33, 13.6f), concrete);
    quad(Vec3f(-28, W + 14, 1.6f), Vec3f(-28, -14, 1.6f), Vec3f(-46, -14, 12.6f), Vec3f(-46, W + 14, 12.6f), concrete);
    quad(Vec3f(128, -14, 1.6f), Vec3f(128, W + 14, 1.6f), Vec3f(146, W + 14, 12.6f), Vec3f(146, -14, 12.6f), concrete);
    // corner fillers
    quad(Vec3f(-28, -14, 1.6f), Vec3f(-28, -33, 13.6f), Vec3f(-46, -14, 12.6f), Vec3f(-46, -14, 12.6f), dark);
    // upper deck facades + slopes (sides)
    uint16_t facade = S.home_primary, trim = S.home_secondary;
    quad(Vec3f(-28, -33, 13.6f), Vec3f(128, -33, 13.6f), Vec3f(128, -33, 16.2f), Vec3f(-28, -33, 16.2f), facade, false);
    quad(Vec3f(-28, -33, 16.2f), Vec3f(128, -33, 16.2f), Vec3f(128, -33, 17.0f), Vec3f(-28, -33, 17.0f), trim, false);
    quad(Vec3f(128, W + 33, 13.6f), Vec3f(-28, W + 33, 13.6f), Vec3f(-28, W + 33, 16.2f), Vec3f(128, W + 33, 16.2f), facade, false);
    quad(Vec3f(128, W + 33, 16.2f), Vec3f(-28, W + 33, 16.2f), Vec3f(-28, W + 33, 17.0f), Vec3f(128, W + 33, 17.0f), trim, false);
    quad(Vec3f(-28, -34, 17.0f), Vec3f(128, -34, 17.0f), Vec3f(128, -48, 27.0f), Vec3f(-28, -48, 27.0f), concrete);
    quad(Vec3f(128, W + 34, 17.0f), Vec3f(-28, W + 34, 17.0f), Vec3f(-28, W + 48, 27.0f), Vec3f(128, W + 48, 27.0f), concrete);
    // roof rims
    quad(Vec3f(-28, -48, 27.0f), Vec3f(128, -48, 27.0f), Vec3f(128, -48, 29.5f), Vec3f(-28, -48, 29.5f), dark);
    quad(Vec3f(128, W + 48, 27.0f), Vec3f(-28, W + 48, 27.0f), Vec3f(-28, W + 48, 29.5f), Vec3f(128, W + 48, 29.5f), dark);
    // benches
    if (r3d::sphere_visible(Vec3f(50, -7, 0), 22)) r3d::world_box(Vec3f(33, -8.3f, 0), Vec3f(67, -7.6f, 0.55f), c565_scale(S.home_primary, 180));
    if (r3d::sphere_visible(Vec3f(50, W + 7, 0), 22)) r3d::world_box(Vec3f(33, W + 7.6f, 0), Vec3f(67, W + 8.3f, 0.55f), c565_scale(S.away_primary, 180));
    // goalposts
    if (r3d::sphere_visible(Vec3f(-10, W * 0.5f, 6), 9)) goalpost(-10, -1);
    if (r3d::sphere_visible(Vec3f(110, W * 0.5f, 6), 9)) goalpost(110, 1);
    // light towers
    light_tower(-34, -40); light_tower(134, -40); light_tower(-34, W + 40); light_tower(134, W + 40);
    // scoreboard over the east stands
    if (r3d::sphere_visible(Vec3f(150, W * 0.5f, 26), 16)) {
        r3d::world_box(Vec3f(150, W * 0.5f - 1, 0), Vec3f(151.5f, W * 0.5f + 1, 20), rgb565(90, 90, 100));
        r3d::world_box(Vec3f(149, W * 0.5f - 13, 20), Vec3f(152, W * 0.5f + 13, 31), rgb565(30, 30, 38));
        quad(Vec3f(148.9f, W * 0.5f + 12, 20.6f), Vec3f(148.9f, W * 0.5f - 12, 20.6f), Vec3f(148.9f, W * 0.5f - 12, 30.4f), Vec3f(148.9f, W * 0.5f + 12, 30.4f), rgb565(8, 10, 22), false);
        float sx0, sy0, sx1, sy1;
        if (r3d::project(Vec3f(148.8f, W * 0.5f + 12, 30.4f), &sx0, &sy0, 0) && r3d::project(Vec3f(148.8f, W * 0.5f - 12, 20.6f), &sx1, &sy1, 0)) {
            if (sx1 - sx0 > 50 && sy1 > 0 && sy0 < r3d::cam->vp_h - 10) {
                char line[24];
                snprintf(line, sizeof(line), "%s %d", ha, hs);
                gfx::text_center((int)((sx0 + sx1) / 2), (int)(sy0 + (sy1 - sy0) * 0.2f), line, gfx::col::yellow, 1, false);
                snprintf(line, sizeof(line), "%s %d", aa, as);
                gfx::text_center((int)((sx0 + sx1) / 2), (int)(sy0 + (sy1 - sy0) * 0.6f), line, gfx::col::white, 1, false);
            }
        }
    }
}

// ------------------------------------------------------------------ crowd --
static bool section_visible(const Section& sc) {
    V3 c = m34_apply(r3d::cam->view, sc.center);
    if (c.z + sc.radius < f2x(0.3f)) return false;
    // generous side test: |x| <= z*(cx/focal) + r*1.2
    float k = r3d::cam->cx / r3d::cam->focal;
    float kv = r3d::cam->cy / r3d::cam->focal;
    fix kz = (fix)(((int64_t)c.z * f2x(k)) >> 16) + xmul(sc.radius, f2x(1.25f));
    fix kzv = (fix)(((int64_t)c.z * f2x(kv)) >> 16) + xmul(sc.radius, f2x(1.25f));
    return rg_abs(c.x) <= kz && rg_abs(c.y) <= kzv;
}

static bool s_crowd_on = true;
void set_crowd(bool on) { s_crowd_on = on; }

void draw_crowd() {
    if (!s_crowd_on) return;
    int step = r3d::quality >= 2 ? 1 : (r3d::quality == 1 ? 1 : 2);
    int t = (int)(s_time * 6.0f);
    bool cheer = s_excite > 0.35f;
    int bobAmp = cheer ? 3 : 1;
    for (int si = 0; si < s_nsec; si++) {
        Section& sc = s_sec[si];
        if (!section_visible(sc)) continue;
        const uint8_t* ppl = s_people + sc.first;
        for (int r = 0; r < sc.rows; r += step) {
            V3 rowp = v3(sc.base.x + sc.drow.x * r, sc.base.y + sc.drow.y * r, sc.base.z + sc.drow.z * r);
            int seatStep = (r3d::quality == 1 && (r & 1)) ? 2 : step;
            for (int s = 0; s < sc.seats; s += seatStep) {
                uint8_t pp = ppl[r * sc.seats + s];
                int shirt = pp & 7;
                if (shirt == 7) continue;
                V3 p = v3(rowp.x + sc.dseat.x * s, rowp.y + sc.dseat.y * s, rowp.z + sc.dseat.z * s);
                int sx, sy; uint16_t d; int32_t ppy;
                if (!r3d::project_fixed(p, &sx, &sy, &d, &ppy)) continue;
                if (sx < -4 || sx > SCREEN_W + 4 || sy < -6 || sy > r3d::cam->vp_h + 6) continue;
                int phase = pp >> 5;
                int bob = ((t + phase) & 7) < 4 ? 0 : bobAmp;
                if (!cheer && ((t >> 2) + phase) % 5) bob = 0;
                int w = (int)((ppy * 115) >> 16) + 1;   // 0.45 yd wide
                int h = (int)((ppy * 154) >> 16) + 1;   // body 0.6 yd
                d = (uint16_t)rg_min(65535, d + 2);
                if (w <= 2) {
                    rast::zrect(sx, sy - h - bob, sx + w, sy - bob, d, s_shirts[shirt]);
                    continue;
                }
                int hh = rg_max(1, h * 2 / 5);
                rast::zrect(sx - w / 2, sy - h - bob, sx + (w + 1) / 2, sy - bob, d, s_shirts[shirt]);
                rast::zrect(sx - w / 4, sy - h - hh - bob, sx + w / 4 + 1, sy - h - bob, d, s_skins[(pp >> 3) & 3]);
                if (cheer && ((phase + (t >> 1)) & 3) != 0) {   // arms up
                    rast::zrect(sx - w / 2 - 1, sy - h - hh - bob - 1, sx - w / 2 + 1, sy - h - bob + 1, d, s_skins[(pp >> 3) & 3]);
                    rast::zrect(sx + w / 2, sy - h - hh - bob - 1, sx + w / 2 + 2, sy - h - bob + 1, d, s_skins[(pp >> 3) & 3]);
                }
            }
        }
    }
}

} // namespace stadium
