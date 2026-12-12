#include "teams.h"
#include "../platform/display.h"

#define C(r, g, b) rgb565(r, g, b)

// The league (names, colours, emblems, styles, conferences and divisions) is
// defined in assets/teams/teams.json; tools/asset_converter.py turns it into
// teams_data.inc. All names, colours and emblems are original to this game.
#include "teams_data.inc"

const char* conf_name(int c) { return kConfName[c & 1]; }
const char* conf_abbr(int c) { return kConfAbbr[c & 1]; }
const char* div_name(int d) { return kDivName[d & 3]; }
const char* off_style_name(int s) {
    static const char* n[OS_COUNT] = {"BALANCED", "AIR RAID", "WEST COAST", "GROUND & POUND", "SPREAD OPTION", "VERTICAL"};
    return n[rg_clamp(s, 0, OS_COUNT - 1)];
}
const char* def_style_name(int s) {
    static const char* n[DS_COUNT] = {"BALANCED", "BLITZ HEAVY", "COVER 2 ZONE", "MAN PRESS", "3-4 HYBRID", "BEND NOT BREAK"};
    return n[rg_clamp(s, 0, DS_COUNT - 1)];
}
const char* off_style_desc(int s) {
    static const char* n[OS_COUNT] = {
        "MIXES RUN AND PASS EVENLY",
        "SHOTGUN SPREAD, PASS FIRST, STRONG ARM QB",
        "SHORT TIMING PASSES, ACCURATE QB",
        "POWER RUNS, BIG LINE, TOUGH BACKS",
        "MOBILE QB, PISTOL AND QB RUNS",
        "PLAY ACTION AND DEEP SHOTS, FAST WRS"};
    return n[rg_clamp(s, 0, OS_COUNT - 1)];
}
const char* def_style_desc(int s) {
    static const char* n[DS_COUNT] = {
        "MIX OF MAN, ZONE AND PRESSURE",
        "SENDS EXTRA RUSHERS OFTEN",
        "TWO DEEP SAFETIES, ZONE COVERAGE",
        "PRESS MAN CORNERS, TIGHT COVERAGE",
        "3-4 FRONT, ATHLETIC LINEBACKERS",
        "SOFT DEEP ZONES, SURE TACKLERS"};
    return n[rg_clamp(s, 0, DS_COUNT - 1)];
}
const char* uniform_kind_name(int k) {
    static const char* n[UNI_COUNT] = {"HOME", "AWAY", "ALTERNATE"};
    return n[rg_clamp(k, 0, UNI_COUNT - 1)];
}

int team_index_by_div(int conf, int div, int slot) { return conf * 16 + div * 4 + slot; }

static bool is_light(uint16_t c) { return c565_r(c) + c565_g(c) + c565_b(c) > 560; }

void team_uniform(int team, int kind, Uniform& u) {
    const TeamInfo& t = g_teams[team & 31];
    uint16_t white = rgb565(244, 244, 244);
    uint16_t shell = t.helmet_white ? white : t.primary;
    u.c[U_HELMET] = shell;
    u.c[U_MASK] = t.helmet_white ? t.primary : t.accent;
    u.c[U_SKIN] = rgb565(200, 150, 110);
    u.c[U_GLOVE] = rgb565(236, 236, 236);
    u.c[U_SHOES] = rgb565(30, 30, 34);
    switch (kind) {
    case UNI_AWAY:
        u.c[U_JERSEY] = white;
        u.c[U_TRIM] = t.primary;
        u.c[U_NUMBER] = t.primary;
        u.c[U_PANTS] = is_light(t.secondary) ? t.primary : t.secondary;
        u.c[U_SOCKS] = t.primary;
        break;
    case UNI_ALT:
        u.c[U_JERSEY] = t.secondary;
        u.c[U_TRIM] = t.primary;
        u.c[U_NUMBER] = is_light(t.secondary) ? t.primary : white;
        u.c[U_PANTS] = t.primary;
        u.c[U_SOCKS] = t.secondary;
        u.c[U_HELMET] = t.helmet_white ? t.secondary : shell;
        break;
    default:
        u.c[U_JERSEY] = t.primary;
        u.c[U_TRIM] = t.secondary;
        u.c[U_NUMBER] = is_light(t.primary) ? t.secondary : (is_light(t.secondary) ? t.secondary : white);
        u.c[U_PANTS] = is_light(t.secondary) ? t.secondary : white;
        u.c[U_SOCKS] = t.primary;
        break;
    }
}

static int color_dist(uint16_t a, uint16_t b) {
    int dr = c565_r(a) - c565_r(b), dg = c565_g(a) - c565_g(b), db = c565_b(a) - c565_b(b);
    return dr * dr * 3 + dg * dg * 4 + db * db * 2;
}

int resolve_uniform_clash(int home, int hk, int away, int ak) {
    Uniform h, a;
    team_uniform(home, hk, h);
    team_uniform(away, ak, a);
    if (color_dist(h.c[U_JERSEY], a.c[U_JERSEY]) > 9000) return ak;
    for (int k = 0; k < UNI_COUNT; k++) {
        team_uniform(away, k, a);
        if (color_dist(h.c[U_JERSEY], a.c[U_JERSEY]) > 9000) return k;
    }
    return ak;
}

void draw_team_emblem(int team, int cx, int cy, int r) {
    const TeamInfo& t = g_teams[team & 31];
    gfx::fill_circle(cx, cy, r, t.accent == t.primary ? gfx::col::white : t.accent);
    gfx::fill_circle(cx, cy, r - (r >= 10 ? 2 : 1), t.primary);
    uint16_t a = t.secondary;
    int s = r * 6 / 10;
    switch (t.emblem & 3) {
    case 0:
        gfx::fill_tri2d(cx - s, cy, cx, cy - s, cx + s, cy, a);
        gfx::fill_tri2d(cx - s, cy, cx + s, cy, cx, cy + s, a);
        break;
    case 1:
        gfx::fill_tri2d(cx - s * 7 / 10, cy + s * 8 / 10, cx, cy - s, cx + s * 7 / 10, cy + s * 8 / 10, a);
        break;
    case 2:
        gfx::fill_rect(cx - s, cy - s / 3, 2 * s + 1, 2 * (s / 3) + 1, a);
        gfx::fill_rect(cx - s / 3, cy - s, 2 * (s / 3) + 1, 2 * s + 1, a);
        break;
    default:
        for (int i = 0; i < 5; i++) {
            float a0 = -RG_PI / 2 + i * 2 * RG_PI / 5;
            int x0 = cx + (int)(cosf(a0) * s), y0 = cy + (int)(sinf(a0) * s);
            int x1 = cx + (int)(cosf(a0 + 1.9f) * s * 0.4f), y1 = cy + (int)(sinf(a0 + 1.9f) * s * 0.4f);
            int x2 = cx + (int)(cosf(a0 - 1.9f) * s * 0.4f), y2 = cy + (int)(sinf(a0 - 1.9f) * s * 0.4f);
            gfx::fill_tri2d(x0, y0, x1, y1, x2, y2, a);
        }
        gfx::fill_circle(cx, cy, s * 4 / 10, a);
    }
    if (r >= 12) {
        char ini[2] = {t.name[0], 0};
        int sc = r >= 22 ? 2 : 1;
        gfx::text_center(cx, cy - 3 * sc, ini, t.primary, sc, false);
    }
}
