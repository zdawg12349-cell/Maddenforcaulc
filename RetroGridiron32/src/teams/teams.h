// The 32 original RETRO GRIDIRON 32 franchises: identity, colours, uniforms,
// emblem and gameplay style.
#pragma once
#include "../common.h"
#include "../entities/player.h"

enum OffStyle { OS_BALANCED, OS_AIR_RAID, OS_WEST_COAST, OS_GROUND_POUND, OS_SPREAD_OPTION, OS_VERTICAL, OS_COUNT };
enum DefStyle { DS_BALANCED, DS_BLITZ, DS_COVER2, DS_MAN_PRESS, DS_34_HYBRID, DS_BEND, DS_COUNT };

struct TeamInfo {
    const char* city;
    const char* name;
    const char* abbr;
    uint16_t primary, secondary, accent;   // accent: helmet facemask / number outline
    uint8_t emblem;                        // 0 diamond, 1 arrow, 2 cross, 3 star
    uint8_t off_style, def_style;
    uint8_t conf, div;                     // 0..1, 0..3
    int8_t strength;                       // -3..+3 roster talent tier
    uint8_t helmet_white;                  // 1 = white helmet shell
};

enum UniformKind { UNI_HOME, UNI_AWAY, UNI_ALT, UNI_COUNT };

extern const TeamInfo g_teams[32];
const char* conf_name(int c);          // "LIBERTY" / "FRONTIER"
const char* conf_abbr(int c);          // "LC" / "FC"
const char* div_name(int d);           // NORTH...
const char* off_style_name(int s);
const char* def_style_name(int s);
const char* off_style_desc(int s);
const char* def_style_desc(int s);
const char* uniform_kind_name(int k);

void team_uniform(int team, int kind, Uniform& out);
// Picks a non-clashing away uniform when the requested one looks too similar.
int resolve_uniform_clash(int home, int home_kind, int away, int away_kind);
int team_index_by_div(int conf, int div, int slot);   // slot 0..3
// 2D team emblem for menus (r = radius in pixels)
void draw_team_emblem(int team, int cx, int cy, int r);
