#include "teams.h"
#include "../platform/display.h"

#define C(r, g, b) rgb565(r, g, b)

// Index = conf * 16 + div * 4 + slot. All names, colours and emblems are
// original to this game.
const TeamInfo g_teams[32] = {
    // LIBERTY CONFERENCE - NORTH
    {"BOSTON", "IRONCLADS", "BOS", C(20, 34, 86), C(176, 184, 196), C(230, 230, 236), 2, OS_WEST_COAST, DS_COVER2, 0, 0, 2, 0},
    {"BUFFALO", "BLIZZARD", "BUF", C(70, 150, 220), C(245, 245, 250), C(20, 40, 90), 3, OS_GROUND_POUND, DS_BEND, 0, 0, -1, 1},
    {"PROVIDENCE", "PRIVATEERS", "PRV", C(24, 24, 28), C(226, 178, 40), C(226, 178, 40), 1, OS_VERTICAL, DS_BLITZ, 0, 0, -2, 0},
    {"NEW YORK", "EMPIRE", "NYE", C(92, 40, 150), C(196, 200, 210), C(240, 240, 240), 3, OS_AIR_RAID, DS_MAN_PRESS, 0, 0, 1, 0},
    // LIBERTY - EAST
    {"PHILADELPHIA", "FOUNDERS", "PHI", C(120, 26, 40), C(236, 222, 180), C(236, 222, 180), 0, OS_BALANCED, DS_34_HYBRID, 0, 1, 1, 0},
    {"BALTIMORE", "ANCHORS", "BAL", C(0, 122, 128), C(18, 30, 70), C(240, 240, 240), 2, OS_GROUND_POUND, DS_BLITZ, 0, 1, 0, 0},
    {"WASHINGTON", "SENTINELS", "WAS", C(196, 30, 40), C(20, 32, 80), C(240, 240, 240), 1, OS_WEST_COAST, DS_BALANCED, 0, 1, -1, 1},
    {"NORFOLK", "NAVIGATORS", "NOR", C(16, 120, 80), C(244, 204, 60), C(240, 240, 240), 0, OS_SPREAD_OPTION, DS_COVER2, 0, 1, -3, 0},
    // LIBERTY - SOUTH
    {"MIAMI", "SURGE", "MIA", C(236, 70, 150), C(40, 200, 200), C(250, 250, 250), 1, OS_AIR_RAID, DS_MAN_PRESS, 0, 2, 2, 1},
    {"ORLANDO", "COMETS", "ORL", C(246, 120, 30), C(20, 36, 96), C(250, 250, 250), 3, OS_SPREAD_OPTION, DS_BLITZ, 0, 2, 0, 0},
    {"ATLANTA", "ARSENAL", "ATL", C(170, 20, 30), C(22, 22, 24), C(200, 200, 200), 2, OS_VERTICAL, DS_34_HYBRID, 0, 2, 1, 0},
    {"CHARLOTTE", "COPPERHEADS", "CHA", C(184, 100, 50), C(24, 24, 24), C(236, 200, 150), 1, OS_BALANCED, DS_BEND, 0, 2, -2, 0},
    // LIBERTY - WEST
    {"CHICAGO", "HAVOC", "CHI", C(26, 26, 30), C(214, 30, 40), C(214, 30, 40), 0, OS_GROUND_POUND, DS_BLITZ, 0, 3, 3, 0},
    {"DETROIT", "DYNAMOS", "DET", C(10, 110, 230), C(196, 200, 210), C(20, 20, 24), 1, OS_AIR_RAID, DS_COVER2, 0, 3, -1, 0},
    {"PITTSBURGH", "FOUNDRY", "PIT", C(90, 96, 106), C(246, 140, 20), C(20, 20, 24), 2, OS_GROUND_POUND, DS_34_HYBRID, 0, 3, 1, 0},
    {"COLUMBUS", "CANNONS", "COL", C(190, 16, 30), C(150, 150, 156), C(240, 240, 240), 0, OS_WEST_COAST, DS_MAN_PRESS, 0, 3, -2, 1},
    // FRONTIER CONFERENCE - NORTH
    {"SEATTLE", "SASQUATCH", "SEA", C(26, 90, 48), C(120, 80, 40), C(220, 210, 170), 3, OS_SPREAD_OPTION, DS_BEND, 1, 0, 1, 0},
    {"PORTLAND", "LUMBERJACKS", "POR", C(200, 30, 30), C(24, 24, 24), C(240, 240, 240), 2, OS_GROUND_POUND, DS_BALANCED, 1, 0, -1, 0},
    {"MINNESOTA", "YETIS", "MIN", C(160, 210, 240), C(30, 60, 120), C(30, 60, 120), 0, OS_WEST_COAST, DS_COVER2, 1, 0, 0, 1},
    {"DENVER", "SUMMIT", "DEN", C(80, 40, 120), C(246, 160, 40), C(240, 240, 240), 1, OS_VERTICAL, DS_BLITZ, 1, 0, 2, 0},
    // FRONTIER - EAST
    {"KANSAS CITY", "TWISTERS", "KAN", C(250, 196, 20), C(26, 26, 30), C(26, 26, 30), 3, OS_AIR_RAID, DS_BALANCED, 1, 1, 3, 0},
    {"ST LOUIS", "ARCHERS", "STL", C(30, 70, 170), C(210, 30, 40), C(240, 240, 240), 1, OS_BALANCED, DS_MAN_PRESS, 1, 1, -1, 0},
    {"OMAHA", "STAMPEDE", "OMA", C(110, 66, 36), C(236, 190, 70), C(236, 190, 70), 2, OS_GROUND_POUND, DS_34_HYBRID, 1, 1, -3, 0},
    {"OKLAHOMA", "WRANGLERS", "OKL", C(214, 96, 20), C(250, 250, 250), C(40, 30, 30), 0, OS_SPREAD_OPTION, DS_BLITZ, 1, 1, 0, 1},
    // FRONTIER - SOUTH
    {"HOUSTON", "ORBITERS", "HOU", C(20, 30, 80), C(246, 110, 30), C(240, 240, 240), 3, OS_VERTICAL, DS_COVER2, 1, 2, 0, 0},
    {"SAN ANTONIO", "SIDEWINDERS", "SAN", C(206, 180, 130), C(0, 150, 150), C(30, 30, 30), 1, OS_SPREAD_OPTION, DS_BEND, 1, 2, -2, 0},
    {"NEW ORLEANS", "GRIFFINS", "NOL", C(100, 30, 130), C(220, 180, 60), C(220, 180, 60), 2, OS_WEST_COAST, DS_34_HYBRID, 1, 2, 2, 0},
    {"MEMPHIS", "MOJO", "MEM", C(40, 110, 200), C(250, 210, 40), C(20, 20, 30), 0, OS_GROUND_POUND, DS_MAN_PRESS, 1, 2, -1, 0},
    // FRONTIER - WEST
    {"LOS ANGELES", "QUAKE", "LAX", C(250, 220, 40), C(60, 30, 110), C(60, 30, 110), 1, OS_AIR_RAID, DS_BLITZ, 1, 3, 1, 1},
    {"SAN DIEGO", "TIDE", "SDG", C(20, 180, 200), C(16, 36, 80), C(250, 250, 250), 0, OS_WEST_COAST, DS_COVER2, 1, 3, 0, 0},
    {"LAS VEGAS", "HIGH ROLLERS", "LVG", C(20, 20, 20), C(220, 180, 60), C(200, 200, 210), 3, OS_VERTICAL, DS_BALANCED, 1, 3, 2, 0},
    {"PHOENIX", "SCORPIONS", "PHX", C(230, 100, 40), C(90, 40, 120), C(250, 250, 250), 2, OS_BALANCED, DS_34_HYBRID, 1, 3, -2, 0},
};

const char* conf_name(int c) { return c == 0 ? "LIBERTY" : "FRONTIER"; }
const char* conf_abbr(int c) { return c == 0 ? "LC" : "FC"; }
const char* div_name(int d) {
    static const char* n[4] = {"NORTH", "EAST", "SOUTH", "WEST"};
    return n[d & 3];
}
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
