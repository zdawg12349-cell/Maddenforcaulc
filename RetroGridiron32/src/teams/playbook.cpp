#include "playbook.h"
#include "teams.h"

// ---------------------------------------------------------------- routes
// (dx, dy_inside) half-yards; dy_inside > 0 = towards the middle of the field
const RouteDef g_routes[RT_COUNT] = {
    {"NONE", 0, {{0, 0}}, 1, 0},
    {"GO", 2, {{30, -2}, {120, -6}}, 0, 2},
    {"SLANT", 3, {{6, 0}, {16, 10}, {60, 50}}, 0, 0},
    {"OUT", 3, {{20, 0}, {22, -6}, {22, -60}}, 0, 1},
    {"DIG", 3, {{24, 0}, {24, 6}, {24, 90}}, 0, 1},
    {"CURL", 2, {{24, 0}, {20, 4}}, 1, 1},
    {"COMEBACK", 2, {{30, 0}, {25, -6}}, 1, 1},
    {"POST", 3, {{24, 0}, {60, 16}, {120, 30}}, 0, 2},
    {"CORNER", 3, {{24, 0}, {56, -18}, {90, -28}}, 0, 2},
    {"DRAG", 3, {{4, 0}, {10, 8}, {12, 100}}, 0, 0},
    {"CROSS", 3, {{16, 0}, {26, 10}, {30, 110}}, 0, 1},
    {"FLAT", 3, {{4, -2}, {8, -12}, {14, -40}}, 0, 0},
    {"WHEEL", 3, {{4, -8}, {12, -14}, {110, -16}}, 0, 2},
    {"HITCH", 2, {{12, 0}, {10, 1}}, 1, 0},
    {"SEAM", 2, {{40, 1}, {120, 2}}, 0, 2},
    {"SCREEN", 2, {{-3, 3}, {-4, 4}}, 1, 0},
    {"BUBBLE", 2, {{-2, -3}, {-1, -8}}, 1, 0},
    {"CHECKDOWN", 2, {{10, -6}, {16, -8}}, 1, 0},
    {"ANGLE", 3, {{4, -6}, {12, 0}, {16, 14}}, 0, 0},
    {"STICK", 2, {{12, 0}, {12, 2}}, 1, 0},
    {"FADE", 2, {{30, -4}, {120, -10}}, 0, 2},
    {"SWING", 4, {{0, -6}, {4, -14}, {14, -20}, {40, -22}}, 0, 0},
    {"DEEP OUT", 3, {{32, 0}, {32, -6}, {30, -60}}, 0, 1},
    {"SHALLOW", 3, {{2, 0}, {6, 6}, {8, 100}}, 0, 0},
    {"MESH", 3, {{10, 0}, {12, 6}, {12, 100}}, 0, 0},
    {"SCREEN", 2, {{2, -8}, {2, -12}}, 1, 0},
};

// ----------------------------------------------------------- formations
// skill slot order is fixed per formation and referenced by the plays below
const OffFormation g_off_forms[OF_COUNT] = {
    {"SHOTGUN", QA_GUN, {{P_WR, 0, -1, 34}, {P_WR, 1, -3, -34}, {P_WR, 2, -3, 18}, {P_TE, 0, -1, -7}, {P_HB, 0, -10, -3}}},
    {"SINGLEBACK", QA_UNDER, {{P_WR, 0, -3, 32}, {P_WR, 1, -1, -34}, {P_WR, 2, -3, -18}, {P_TE, 0, -1, 7}, {P_HB, 0, -14, 0}}},
    {"I-FORM", QA_UNDER, {{P_WR, 0, -1, 32}, {P_WR, 1, -3, -32}, {P_TE, 0, -1, -7}, {P_FB, 0, -9, 0}, {P_HB, 0, -15, 0}}},
    {"PISTOL", QA_PISTOL, {{P_WR, 0, -1, 34}, {P_WR, 1, -3, -34}, {P_WR, 2, -3, 18}, {P_TE, 0, -1, -7}, {P_HB, 0, -14, 0}}},
    {"EMPTY", QA_GUN, {{P_WR, 0, -1, 36}, {P_WR, 1, -1, -36}, {P_WR, 2, -3, 20}, {P_WR, 3, -3, -20}, {P_TE, 0, -3, 10}}},
    {"GOAL LINE", QA_UNDER, {{P_TE, 0, -1, 7}, {P_TE, 1, -1, -7}, {P_WR, 0, -3, -11}, {P_FB, 0, -8, 0}, {P_HB, 0, -13, 0}}},
    {"TRIPS", QA_GUN, {{P_WR, 0, -1, 34}, {P_WR, 1, -3, -34}, {P_WR, 2, -3, -20}, {P_TE, 0, -1, -7}, {P_HB, 0, -10, 3}}},
    {"BUNCH", QA_GUN, {{P_WR, 0, -1, 34}, {P_WR, 1, -1, -16}, {P_WR, 2, -4, -13}, {P_TE, 0, -4, -19}, {P_HB, 0, -10, 3}}},
    {"2 TIGHT END", QA_UNDER, {{P_TE, 0, -1, 7}, {P_TE, 1, -1, -7}, {P_WR, 0, -3, 32}, {P_WR, 1, -3, -32}, {P_HB, 0, -14, 0}}},
};

#define R(rt) {SA_ROUTE, RT_##rt, 0}
#define RS(rt, s) {SA_ROUTE, RT_##rt, s}
#define BLK {SA_BLOCK, 0, 0}
#define CAR {SA_CARRY, 0, 0}
#define LEAD {SA_LEAD, 0, 0}
#define FAKE {SA_FAKE, 0, 0}
#define BR(rt) {SA_BLOCK_RELEASE, RT_##rt, 0}
#define T_S TG_SHORT
#define T_M TG_MED
#define T_D TG_DEEP
#define T_G TG_GOALLINE
#define T_SC TG_SCREEN
#define T_Q TG_QUICK

const OffPlay g_off_plays[] = {
    // SHOTGUN [WR1 L, WR2 R, WR3 slot L, TE R, HB]
    {"SLANTS", OF_SHOTGUN, PK_PASS, QB_DROP3, RUN_NONE, 0, {R(SLANT), R(SLANT), R(FLAT), R(STICK), R(CHECKDOWN)}, 1, T_S | T_Q},
    {"MESH", OF_SHOTGUN, PK_PASS, QB_DROP5, RUN_NONE, 0, {R(POST), R(CURL), R(SHALLOW), R(MESH_HI), R(SWING)}, 2, T_S | T_M},
    {"FOUR VERTS", OF_SHOTGUN, PK_PASS, QB_DROP5, RUN_NONE, 0, {R(GO), R(GO), R(SEAM), R(SEAM), BR(CHECKDOWN)}, 2, T_D},
    {"CURL FLAT", OF_SHOTGUN, PK_PASS, QB_DROP5, RUN_NONE, 0, {R(CURL), R(CURL), R(FLAT), R(FLAT), R(CHECKDOWN)}, 0, T_S | T_M},
    {"SMASH", OF_SHOTGUN, PK_PASS, QB_DROP5, RUN_NONE, 0, {R(HITCH), R(HITCH), R(CORNER), R(CORNER), BR(CHECKDOWN)}, 2, T_M | T_D},
    {"HB DRAW", OF_SHOTGUN, PK_RUN, QB_DRAW_FAKE, RUN_DRAW, 0, {R(GO), R(GO), BLK, BLK, CAR}, 4, T_S},
    {"GUN INSIDE ZONE", OF_SHOTGUN, PK_RUN, QB_HANDOFF, RUN_INSIDE_ZONE, 3, {BLK, BLK, BLK, BLK, CAR}, 4, T_S},
    {"WR SCREEN", OF_SHOTGUN, PK_SCREEN, QB_SCREEN, RUN_NONE, 0, {R(GO), R(SCREEN), BLK, BLK, BLK}, 1, T_SC | T_S},
    {"QB DRAW", OF_SHOTGUN, PK_QBRUN, QB_KEEP, RUN_QB_RUN, 0, {R(GO), R(GO), R(SEAM), BLK, BLK}, 0, T_S},
    {"PA DEEP CROSS", OF_SHOTGUN, PK_PA, QB_PA, RUN_INSIDE_ZONE, 3, {R(POST), R(CROSS), R(SEAM), BLK, FAKE}, 1, T_M | T_D},
    // SINGLEBACK [WR1 L, WR2 R, WR3 slot R, TE L, HB]
    {"INSIDE ZONE", OF_SINGLEBACK, PK_RUN, QB_HANDOFF, RUN_INSIDE_ZONE, -3, {BLK, BLK, BLK, BLK, CAR}, 4, T_S},
    {"OUTSIDE ZONE", OF_SINGLEBACK, PK_RUN, QB_HANDOFF, RUN_OUTSIDE_ZONE, -10, {BLK, BLK, BLK, BLK, CAR}, 4, T_S},
    {"COUNTER", OF_SINGLEBACK, PK_RUN, QB_HANDOFF, RUN_COUNTER, -4, {BLK, BLK, BLK, BLK, CAR}, 4, T_S},
    {"PA POST", OF_SINGLEBACK, PK_PA, QB_PA, RUN_INSIDE_ZONE, -3, {R(POST), R(GO), R(DRAG), R(FLAT), FAKE}, 0, T_D},
    {"DAGGER", OF_SINGLEBACK, PK_PASS, QB_DROP5, RUN_NONE, 0, {R(CURL), R(IN), R(SEAM), R(FLAT), BR(CHECKDOWN)}, 1, T_M | T_D},
    {"CURLS", OF_SINGLEBACK, PK_PASS, QB_DROP5, RUN_NONE, 0, {R(CURL), R(CURL), R(FLAT), R(STICK), BR(CHECKDOWN)}, 0, T_S | T_M},
    {"COMEBACKS", OF_SINGLEBACK, PK_PASS, QB_DROP7, RUN_NONE, 0, {R(COMEBACK), R(COMEBACK), R(SEAM), R(DRAG), BR(CHECKDOWN)}, 0, T_M},
    {"HB SCREEN", OF_SINGLEBACK, PK_SCREEN, QB_SCREEN, RUN_NONE, 0, {R(GO), R(GO), R(SLANT), BLK, RS(HB_SCREEN, -1)}, 4, T_SC | T_S},
    // I-FORM [WR1 L, WR2 R, TE R, FB, HB]
    {"POWER O", OF_IFORM, PK_RUN, QB_HANDOFF, RUN_POWER, -4, {BLK, BLK, BLK, LEAD, CAR}, 4, T_S | T_G},
    {"HB DIVE", OF_IFORM, PK_RUN, QB_HANDOFF, RUN_DIVE, -1, {BLK, BLK, BLK, LEAD, CAR}, 4, T_S | T_G},
    {"TOSS", OF_IFORM, PK_RUN, QB_PITCH, RUN_TOSS, -18, {BLK, BLK, BLK, LEAD, CAR}, 4, T_S},
    {"PA BOOT", OF_IFORM, PK_PA, QB_BOOT, RUN_INSIDE_ZONE, 3, {R(CROSS), R(COMEBACK), R(FLAT), RS(ANGLE, -1), FAKE}, 2, T_S | T_M},
    {"PA DEEP SHOT", OF_IFORM, PK_PA, QB_PA, RUN_POWER, -4, {R(POST), R(GO), BLK, BLK, FAKE}, 0, T_D},
    {"SLANT FLAT", OF_IFORM, PK_PASS, QB_DROP3, RUN_NONE, 0, {R(SLANT), R(SLANT), R(FLAT), RS(FLAT, 1), R(CHECKDOWN)}, 1, T_S | T_Q},
    {"FB DIVE", OF_IFORM, PK_RUN, QB_HANDOFF, RUN_DIVE, 1, {BLK, BLK, BLK, CAR, BLK}, 3, T_S | T_G},
    // PISTOL [WR1 L, WR2 R, WR3 slot L, TE R, HB]
    {"PISTOL ZONE", OF_PISTOL, PK_RUN, QB_HANDOFF, RUN_INSIDE_ZONE, -3, {BLK, BLK, BLK, BLK, CAR}, 4, T_S},
    {"QB KEEPER", OF_PISTOL, PK_QBRUN, QB_KEEP, RUN_QB_RUN, -8, {BLK, BLK, BLK, BLK, LEAD}, 0, T_S},
    {"STRETCH", OF_PISTOL, PK_RUN, QB_HANDOFF, RUN_OUTSIDE_ZONE, -12, {BLK, BLK, BLK, BLK, CAR}, 4, T_S},
    {"PA CROSSERS", OF_PISTOL, PK_PA, QB_PA, RUN_INSIDE_ZONE, -3, {R(CROSS), R(POST), R(DRAG), R(SEAM), FAKE}, 0, T_M | T_D},
    {"HITCH SEAM", OF_PISTOL, PK_PASS, QB_DROP5, RUN_NONE, 0, {R(HITCH), R(HITCH), R(SEAM), R(SEAM), BR(CHECKDOWN)}, 2, T_S | T_D},
    // EMPTY [WR1 L, WR2 R, WR3 slot L, WR4 slot R, TE wing L]
    {"VERTICALS", OF_EMPTY, PK_PASS, QB_DROP5, RUN_NONE, 0, {R(GO), R(GO), R(SEAM), R(SEAM), R(HITCH)}, 2, T_D},
    {"QUICK OUTS", OF_EMPTY, PK_PASS, QB_DROP3, RUN_NONE, 0, {R(HITCH), R(HITCH), R(OUT), R(OUT), R(DRAG)}, 2, T_S | T_Q},
    {"SPACING", OF_EMPTY, PK_PASS, QB_DROP3, RUN_NONE, 0, {R(CURL), R(CURL), R(STICK), R(FLAT), R(HITCH)}, 2, T_S},
    {"EMPTY QB DRAW", OF_EMPTY, PK_QBRUN, QB_KEEP, RUN_QB_RUN, 0, {R(GO), R(GO), R(SEAM), R(SEAM), BLK}, 0, T_S},
    {"EMPTY MESH", OF_EMPTY, PK_PASS, QB_DROP5, RUN_NONE, 0, {R(GO), R(GO), R(SHALLOW), R(MESH_HI), R(SEAM)}, 2, T_S | T_M},
    // GOAL LINE [TE1 L, TE2 R, WR wing R, FB, HB]
    {"QB SNEAK", OF_GOALLINE, PK_QBRUN, QB_SNEAK, RUN_QB_SNEAK, 0, {BLK, BLK, BLK, BLK, BLK}, 0, T_G | T_S},
    {"GL DIVE", OF_GOALLINE, PK_RUN, QB_HANDOFF, RUN_DIVE, -1, {BLK, BLK, BLK, LEAD, CAR}, 4, T_G | T_S},
    {"GL POWER", OF_GOALLINE, PK_RUN, QB_HANDOFF, RUN_POWER, -4, {BLK, BLK, BLK, LEAD, CAR}, 4, T_G | T_S},
    {"PA FLAT", OF_GOALLINE, PK_PA, QB_PA, RUN_DIVE, -1, {R(DRAG), R(FLAT), R(CORNER), RS(FLAT, 1), FAKE}, 1, T_G | T_S},
    {"TE CORNER", OF_GOALLINE, PK_PASS, QB_DROP3, RUN_NONE, 0, {R(CORNER), R(CORNER), R(SLANT), BLK, BR(CHECKDOWN)}, 0, T_G | T_S},
    // TRIPS [WR1 L, WR2 R wide, WR3 slot R, TE R, HB L]
    {"FLOOD", OF_TRIPS, PK_PASS, QB_DROP5, RUN_NONE, 0, {R(IN), R(GO), R(DEEP_OUT), R(FLAT), BR(CHECKDOWN)}, 2, T_M | T_D},
    {"Y CROSS", OF_TRIPS, PK_PASS, QB_DROP5, RUN_NONE, 0, {R(POST), R(CURL), R(SEAM), R(CROSS), BR(CHECKDOWN)}, 3, T_M},
    {"BUBBLE SCREEN", OF_TRIPS, PK_SCREEN, QB_SCREEN, RUN_NONE, 0, {R(GO), BLK, R(BUBBLE), BLK, BLK}, 2, T_SC | T_S},
    {"TRIPS DRAW", OF_TRIPS, PK_RUN, QB_DRAW_FAKE, RUN_DRAW, 2, {R(GO), R(GO), R(SEAM), BLK, CAR}, 4, T_S},
    {"SWEEP", OF_TRIPS, PK_RUN, QB_HANDOFF, RUN_SWEEP, -18, {BLK, BLK, BLK, BLK, CAR}, 4, T_S},
    // BUNCH [WR1 L, WR2 point R, WR3 in R, TE out R, HB L]
    {"BUNCH MESH", OF_BUNCH, PK_PASS, QB_DROP5, RUN_NONE, 0, {R(SLANT), R(SHALLOW), R(MESH_HI), R(CORNER), R(SWING)}, 1, T_S | T_M},
    {"BUNCH FLOOD", OF_BUNCH, PK_PASS, QB_DROP5, RUN_NONE, 0, {R(IN), R(GO), R(FLAT), R(CORNER), BR(CHECKDOWN)}, 3, T_M | T_D},
    {"CORNER DRAG", OF_BUNCH, PK_PASS, QB_DROP5, RUN_NONE, 0, {R(POST), R(CORNER), R(DRAG), R(FLAT), BR(CHECKDOWN)}, 1, T_M},
    {"BUNCH STRETCH", OF_BUNCH, PK_RUN, QB_HANDOFF, RUN_OUTSIDE_ZONE, -10, {BLK, BLK, BLK, BLK, CAR}, 4, T_S},
    // 2 TIGHT END [TE1 L, TE2 R, WR1 L, WR2 R, HB]
    {"POWER", OF_2TE, PK_RUN, QB_HANDOFF, RUN_POWER, -4, {BLK, BLK, BLK, BLK, CAR}, 4, T_S | T_G},
    {"2TE COUNTER", OF_2TE, PK_RUN, QB_HANDOFF, RUN_COUNTER, -4, {BLK, BLK, BLK, BLK, CAR}, 4, T_S},
    {"2TE TOSS", OF_2TE, PK_RUN, QB_PITCH, RUN_TOSS, -18, {BLK, BLK, BLK, BLK, CAR}, 4, T_S},
    {"PA TE SEAM", OF_2TE, PK_PA, QB_PA, RUN_OUTSIDE_ZONE, -10, {R(SEAM), R(FLAT), R(POST), R(GO), FAKE}, 0, T_M | T_D},
    {"DEEP CROSS", OF_2TE, PK_PASS, QB_DROP7, RUN_NONE, 0, {BLK, R(DRAG), R(CROSS), R(GO), BR(CHECKDOWN)}, 2, T_M | T_D},
};
int num_off_plays() { return (int)(sizeof(g_off_plays) / sizeof(g_off_plays[0])); }

const char* run_type_name(int r) {
    static const char* n[RUN_COUNT] = {"PASS", "INSIDE ZONE", "OUTSIDE ZONE", "DIVE", "POWER", "COUNTER", "TOSS", "SWEEP", "DRAW", "QB SNEAK", "QB RUN"};
    return n[rg_clamp(r, 0, RUN_COUNT - 1)];
}
const char* play_kind_name(int k) {
    static const char* n[] = {"RUN", "PASS", "PLAY ACTION", "SCREEN", "QB RUN"};
    return n[rg_clamp(k, 0, 4)];
}

// ---------------------------------------------------------- defense
#define FX(pos, d, x, y) {pos, d, AL_FIXED, x, y}
#define OV(pos, d, x, k) {pos, d, AL_OVER, x, k}
const DefFormation g_def_forms[DF_COUNT] = {
    {"4-3", {FX(P_DE, 0, 2, 8), FX(P_DT, 0, 2, 3), FX(P_DT, 1, 2, -2), FX(P_DE, 1, 2, -8), FX(P_OLB, 0, 9, 9), FX(P_MLB, 0, 10, 0),
             FX(P_OLB, 1, 9, -9), OV(P_CB, 0, 12, RK_L1), OV(P_CB, 1, 12, RK_R1), FX(P_FS, 0, 26, 8), FX(P_SS, 0, 22, -10)}},
    {"3-4", {FX(P_DE, 0, 2, 6), FX(P_DT, 0, 2, 0), FX(P_DE, 1, 2, -6), FX(P_OLB, 0, 2, 12), FX(P_OLB, 1, 2, -12), FX(P_MLB, 0, 9, 4),
             FX(P_MLB, 1, 9, -4), OV(P_CB, 0, 12, RK_L1), OV(P_CB, 1, 12, RK_R1), FX(P_FS, 0, 26, 8), FX(P_SS, 0, 22, -10)}},
    {"NICKEL", {FX(P_DE, 0, 2, 8), FX(P_DT, 0, 2, 3), FX(P_DT, 1, 2, -2), FX(P_DE, 1, 2, -8), FX(P_MLB, 0, 10, 4), FX(P_OLB, 0, 10, -4),
                OV(P_CB, 0, 12, RK_L1), OV(P_CB, 1, 12, RK_R1), OV(P_CB, 2, 10, RK_L2), FX(P_FS, 0, 26, 8), FX(P_SS, 0, 24, -10)}},
    {"DIME", {FX(P_DE, 0, 2, 8), FX(P_DT, 0, 2, 3), FX(P_DT, 1, 2, -2), FX(P_DE, 1, 2, -8), FX(P_MLB, 0, 11, 0), OV(P_CB, 0, 12, RK_L1),
              OV(P_CB, 1, 12, RK_R1), OV(P_CB, 2, 10, RK_L2), OV(P_CB, 3, 10, RK_R2), FX(P_FS, 0, 28, 8), FX(P_SS, 0, 28, -8)}},
    {"GOAL LINE", {FX(P_DE, 0, 1, 8), FX(P_DT, 0, 1, 2), FX(P_DT, 1, 1, -2), FX(P_DE, 1, 1, -8), FX(P_OLB, 0, 1, 13), FX(P_OLB, 1, 1, -13),
                   FX(P_MLB, 0, 6, 4), FX(P_MLB, 1, 6, -4), OV(P_CB, 0, 4, RK_L1), OV(P_CB, 1, 4, RK_R1), FX(P_SS, 0, 10, 0)}},
    {"PREVENT", {FX(P_DE, 0, 2, 6), FX(P_DT, 0, 2, 0), FX(P_DE, 1, 2, -6), FX(P_OLB, 0, 16, 6), FX(P_MLB, 0, 16, -6), OV(P_CB, 0, 20, RK_L1),
                 OV(P_CB, 1, 20, RK_R1), OV(P_CB, 2, 24, RK_L2), FX(P_FS, 0, 44, 12), FX(P_SS, 0, 44, -12), OV(P_CB, 3, 24, RK_R2)}},
};

const ZoneDef g_zones[Z_COUNT] = {
    {34, 24, 26, 1}, {34, -24, 26, 1}, {30, 34, 20, 1}, {34, 0, 22, 1}, {30, -34, 20, 1},
    {28, 38, 16, 1}, {30, 12, 16, 1}, {30, -12, 16, 1}, {28, -38, 16, 1},
    {8, 32, 14, 0}, {8, -32, 14, 0}, {18, 22, 12, 0}, {18, -22, 12, 0},
    {14, 8, 10, 0}, {16, 0, 10, 0}, {14, -8, 10, 0}, {50, 16, 30, 1}, {50, -16, 30, 1},
};
int zone_mirror(int z) {
    static const uint8_t m[Z_COUNT] = {Z_DEEP_HALF_R, Z_DEEP_HALF_L, Z_DEEP_3_R, Z_DEEP_MID, Z_DEEP_3_L, Z_QTR_R, Z_QTR_MR, Z_QTR_ML, Z_QTR_L,
                                       Z_FLAT_R, Z_FLAT_L, Z_CURL_R, Z_CURL_L, Z_HOOK_R, Z_HOOK_M, Z_HOOK_L, Z_PREV_R, Z_PREV_L};
    return (z >= 0 && z < Z_COUNT) ? m[z] : z;
}
int rec_key_mirror(int k) {
    static const uint8_t m[RK_COUNT] = {RK_R1, RK_R2, RK_R3, RK_L1, RK_L2, RK_L3, RK_B1};
    return (k >= 0 && k < RK_COUNT) ? m[k] : k;
}

#define RU(g) {DA_RUSH, g}
#define BZ(g) {DA_BLITZ, g}
#define MN(k) {DA_MAN, RK_##k}
#define ZN(z) {DA_ZONE, Z_##z}
#define CT(g) {DA_CONTAIN, g}
#define SPY {DA_SPY, 0}

const DefPlay g_def_plays[] = {
    // 4-3 [LE, DT, DT, RE, WILL, MIKE, SAM, CBL, CBR, FS, SS]
    {"COVER 2", DF_43, 0, 0, {CT(12), RU(4), RU(-3), CT(-12), ZN(HOOK_L), ZN(HOOK_M), ZN(HOOK_R), ZN(FLAT_L), ZN(FLAT_R), ZN(DEEP_HALF_L), ZN(DEEP_HALF_R)}},
    {"COVER 3", DF_43, 0, 0, {CT(12), RU(4), RU(-3), CT(-12), ZN(FLAT_L), ZN(HOOK_L), ZN(HOOK_R), ZN(DEEP_3_L), ZN(DEEP_3_R), ZN(DEEP_MID), ZN(FLAT_R)}},
    {"COVER 1 MAN", DF_43, 1, 0, {CT(12), RU(4), RU(-3), CT(-12), MN(L2), ZN(HOOK_M), MN(B1), MN(L1), MN(R1), ZN(DEEP_MID), MN(R2)}},
    {"COVER 4", DF_43, 0, 0, {CT(12), RU(4), RU(-3), CT(-12), ZN(FLAT_L), ZN(HOOK_M), ZN(FLAT_R), ZN(QTR_L), ZN(QTR_R), ZN(QTR_ML), ZN(QTR_MR)}},
    {"MIKE BLITZ", DF_43, 1, 1, {CT(12), RU(4), RU(-3), CT(-12), MN(L2), BZ(1), MN(B1), MN(L1), MN(R1), ZN(DEEP_MID), MN(R2)}},
    {"FIRE ZONE", DF_43, 0, 1, {CT(12), RU(4), RU(-3), ZN(FLAT_R), ZN(FLAT_L), BZ(1), BZ(-10), ZN(DEEP_3_L), ZN(DEEP_3_R), ZN(DEEP_MID), ZN(HOOK_M)}},
    {"COVER 0 BLITZ", DF_43, 1, 2, {CT(12), RU(4), RU(-3), CT(-12), BZ(7), BZ(1), MN(B1), MN(L1), MN(R1), MN(L2), MN(R2)}},
    {"2 MAN UNDER", DF_43, 1, 0, {CT(12), RU(4), RU(-3), CT(-12), MN(L2), MN(B1), MN(R2), MN(L1), MN(R1), ZN(DEEP_HALF_L), ZN(DEEP_HALF_R)}},
    // 3-4 [LDE, NT, RDE, LOLB, ROLB, LILB, RILB, CBL, CBR, FS, SS]
    {"34 COVER 3", DF_34, 0, 0, {RU(5), RU(0), RU(-5), ZN(FLAT_L), CT(-14), ZN(HOOK_L), ZN(HOOK_R), ZN(DEEP_3_L), ZN(DEEP_3_R), ZN(DEEP_MID), ZN(FLAT_R)}},
    {"34 COVER 2", DF_34, 0, 1, {RU(5), RU(0), RU(-5), CT(14), CT(-14), ZN(HOOK_L), ZN(HOOK_R), ZN(FLAT_L), ZN(FLAT_R), ZN(DEEP_HALF_L), ZN(DEEP_HALF_R)}},
    {"OLB SMOKE", DF_34, 1, 1, {RU(5), RU(0), RU(-5), CT(14), CT(-14), MN(L2), MN(B1), MN(L1), MN(R1), ZN(DEEP_MID), MN(R2)}},
    {"DOUBLE A GAP", DF_34, 1, 2, {RU(6), RU(0), RU(-6), MN(L2), MN(B1), BZ(2), BZ(-2), MN(L1), MN(R1), ZN(DEEP_MID), MN(R2)}},
    {"34 QUARTERS", DF_34, 0, 0, {RU(5), RU(0), RU(-5), CT(14), CT(-14), ZN(HOOK_L), ZN(HOOK_R), ZN(QTR_L), ZN(QTR_R), ZN(QTR_ML), ZN(QTR_MR)}},
    // NICKEL [LE, DT, DT, RE, MLB, OLB, CBL, CBR, NCB, FS, SS]
    {"NICKEL COVER 2", DF_NICKEL, 0, 0, {CT(12), RU(4), RU(-3), CT(-12), ZN(HOOK_L), ZN(HOOK_R), ZN(FLAT_L), ZN(FLAT_R), ZN(HOOK_M), ZN(DEEP_HALF_L), ZN(DEEP_HALF_R)}},
    {"NICKEL COVER 3", DF_NICKEL, 0, 0, {CT(12), RU(4), RU(-3), CT(-12), ZN(HOOK_L), ZN(HOOK_R), ZN(DEEP_3_L), ZN(DEEP_3_R), ZN(FLAT_L), ZN(DEEP_MID), ZN(FLAT_R)}},
    {"NICKEL MAN 1", DF_NICKEL, 1, 0, {CT(12), RU(4), RU(-3), CT(-12), MN(B1), ZN(HOOK_M), MN(L1), MN(R1), MN(L2), ZN(DEEP_MID), MN(R2)}},
    {"NICKEL CB BLITZ", DF_NICKEL, 1, 1, {CT(12), RU(4), RU(-3), CT(-12), MN(B1), MN(L2), MN(L1), MN(R1), BZ(12), ZN(DEEP_MID), MN(R2)}},
    {"NICKEL QUARTERS", DF_NICKEL, 0, 0, {CT(12), RU(4), RU(-3), CT(-12), ZN(HOOK_L), ZN(HOOK_R), ZN(QTR_L), ZN(QTR_R), ZN(FLAT_L), ZN(QTR_ML), ZN(QTR_MR)}},
    // DIME [LE, DT, DT, RE, MLB, CBL, CBR, CB L2, CB R2, FS, SS]
    {"DIME COVER 4", DF_DIME, 0, 0, {CT(12), RU(4), RU(-3), CT(-12), ZN(HOOK_M), ZN(QTR_L), ZN(QTR_R), ZN(FLAT_L), ZN(FLAT_R), ZN(QTR_ML), ZN(QTR_MR)}},
    {"DIME 2 MAN", DF_DIME, 1, 0, {CT(12), RU(4), RU(-3), CT(-12), MN(B1), MN(L1), MN(R1), MN(L2), MN(R2), ZN(DEEP_HALF_L), ZN(DEEP_HALF_R)}},
    {"DIME BLITZ", DF_DIME, 1, 1, {CT(12), RU(4), RU(-3), CT(-12), BZ(1), MN(L1), MN(R1), MN(L2), MN(R2), ZN(DEEP_MID), MN(B1)}},
    {"DIME COVER 3", DF_DIME, 0, 0, {CT(12), RU(4), RU(-3), CT(-12), ZN(HOOK_M), ZN(DEEP_3_L), ZN(DEEP_3_R), ZN(FLAT_L), ZN(FLAT_R), ZN(DEEP_MID), ZN(HOOK_R)}},
    // GOAL LINE [LE, DT, DT, RE, LOLB, ROLB, MLB, MLB, CBL, CBR, SS]
    {"GL MAN", DF_GOALLINE, 1, 0, {RU(8), RU(2), RU(-2), RU(-8), CT(13), CT(-13), MN(B1), MN(L2), MN(L1), MN(R1), MN(R2)}},
    {"GL ZONE", DF_GOALLINE, 0, 0, {RU(8), RU(2), RU(-2), RU(-8), CT(13), CT(-13), ZN(HOOK_L), ZN(HOOK_R), ZN(FLAT_L), ZN(FLAT_R), ZN(HOOK_M)}},
    {"GL ALL OUT", DF_GOALLINE, 1, 3, {RU(8), RU(2), RU(-2), RU(-8), BZ(13), BZ(-13), BZ(3), BZ(-3), MN(L1), MN(R1), MN(B1)}},
    // PREVENT [LE, NT, RE, OLB, MLB, CBL, CBR, CB L2, FS, SS, CB R2]
    {"PREVENT", DF_PREVENT, 0, 0, {RU(6), RU(0), RU(-6), ZN(HOOK_L), ZN(HOOK_R), ZN(QTR_L), ZN(QTR_R), ZN(QTR_ML), ZN(PREV_L), ZN(PREV_R), ZN(QTR_MR)}},
    {"PREVENT 3 DEEP", DF_PREVENT, 0, 0, {RU(6), RU(0), RU(-6), ZN(CURL_L), ZN(CURL_R), ZN(DEEP_3_L), ZN(DEEP_3_R), ZN(FLAT_L), ZN(PREV_L), ZN(DEEP_MID), ZN(FLAT_R)}},
};
int num_def_plays() { return (int)(sizeof(g_def_plays) / sizeof(g_def_plays[0])); }

int plays_for_form(int form, int* out, int max) {
    int n = 0;
    for (int i = 0; i < num_off_plays() && n < max; i++)
        if (g_off_plays[i].form == form) out[n++] = i;
    return n;
}
int def_plays_for_form(int form, int* out, int max) {
    int n = 0;
    for (int i = 0; i < num_def_plays() && n < max; i++)
        if (g_def_plays[i].form == form) out[n++] = i;
    return n;
}

// ------------------------------------------------------------ AI selection
static const float s_form_pref[OS_COUNT][OF_COUNT] = {
    //  GUN  SB   I    PIST EMPT GL   TRIP BUNC 2TE
    {1.2f, 1.2f, 1.0f, 0.8f, 0.5f, 1.0f, 0.8f, 0.7f, 0.8f},   // balanced
    {3.0f, 0.4f, 0.2f, 0.5f, 2.0f, 1.0f, 2.0f, 2.0f, 0.2f},   // air raid
    {2.0f, 2.0f, 0.6f, 0.6f, 0.7f, 1.0f, 1.0f, 2.0f, 0.6f},   // west coast
    {0.4f, 2.0f, 3.0f, 0.8f, 0.1f, 1.0f, 0.3f, 0.3f, 3.0f},   // ground & pound
    {3.0f, 0.5f, 0.3f, 3.0f, 1.0f, 1.0f, 1.0f, 0.6f, 0.3f},   // spread option
    {1.6f, 2.0f, 2.0f, 0.8f, 0.6f, 1.0f, 1.2f, 0.6f, 1.2f},   // vertical
};

int ai_pick_offense(const Situation& s, int style, int difficulty, Rng& rng, bool* flip) {
    style = rg_clamp(style, 0, OS_COUNT - 1);
    static const float base_pass[OS_COUNT] = {0.52f, 0.66f, 0.58f, 0.40f, 0.48f, 0.56f};
    float pass = base_pass[style];
    if (s.down == 1) pass -= 0.06f;
    if (s.down == 2 && s.togo >= 8) pass += 0.12f;
    if (s.down >= 3) pass += s.togo >= 7 ? 0.32f : (s.togo <= 2 ? -0.28f : 0.12f);
    if (s.togo >= 15) pass += 0.15f;
    int late = (s.quarter >= 4 && s.clock_s < 240) || (s.quarter == 2 && s.clock_s < 90);
    if (late && s.score_diff < 0) pass += 0.28f;
    if (s.quarter >= 4 && s.score_diff > 0 && s.clock_s < 360) pass -= 0.25f;
    pass = rg_clamp(pass, 0.08f, 0.95f);
    bool want_pass = rng.unit() < pass;
    bool goal_line = s.yardline >= 97 || (s.togo <= 1 && s.down >= 3);
    int want_tags = s.togo <= 4 ? (TG_SHORT | TG_QUICK) : (s.togo <= 12 ? (TG_SHORT | TG_MED) : (TG_MED | TG_DEEP));
    if (s.yardline >= 88) want_tags = TG_SHORT | TG_MED | TG_GOALLINE;
    float w[96];
    int n = num_off_plays();
    float total = 0;
    for (int i = 0; i < n; i++) {
        const OffPlay& p = g_off_plays[i];
        float x = s_form_pref[style][p.form];
        bool is_pass = p.kind == PK_PASS || p.kind == PK_PA || p.kind == PK_SCREEN;
        if (is_pass != want_pass) x *= 0.04f;
        if (p.form == OF_GOALLINE && !goal_line) x = 0;
        if (goal_line && (p.tags & TG_GOALLINE)) x *= 3.0f;
        if (is_pass) {
            if (p.tags & want_tags) x *= 2.5f;
            if ((p.tags & TG_DEEP) && s.yardline >= 85) x *= 0.2f;   // no room for deep shots
        }
        if (p.kind == PK_PA && (style == OS_VERTICAL || style == OS_GROUND_POUND)) x *= 1.8f;
        if (p.kind == PK_QBRUN) x *= style == OS_SPREAD_OPTION ? 2.5f : 0.35f;
        if (p.run == RUN_QB_SNEAK && !(s.togo <= 1)) x = 0;
        if (p.kind == PK_SCREEN && s.togo >= 15) x *= 0.5f;
        // easy AI is more random, hard AI follows the situation more strictly
        if (difficulty == 0) x = 0.5f + x * 0.5f;
        w[i] = x;
        total += x;
    }
    float r = rng.unit() * total;
    int pick = 0;
    for (int i = 0; i < n; i++) {
        r -= w[i];
        if (r <= 0) { pick = i; break; }
        pick = i;
    }
    if (flip) *flip = rng.chance(0.5f);
    return pick;
}

int ai_pick_defense(const Situation& s, int style, int difficulty, Rng& rng, int off_form) {
    style = rg_clamp(style, 0, DS_COUNT - 1);
    int form = style == DS_34_HYBRID ? DF_34 : DF_43;
    bool spread = off_form == OF_SHOTGUN || off_form == OF_TRIPS || off_form == OF_BUNCH || off_form == OF_PISTOL;
    // the CPU reads the offensive personnel more reliably on higher difficulty
    float read = difficulty == 0 ? 0.35f : (difficulty == 1 ? 0.7f : 0.92f);
    if (off_form >= 0 && rng.unit() < read) {
        if (off_form == OF_EMPTY) form = DF_DIME;
        else if (spread) form = DF_NICKEL;
        else if (off_form == OF_GOALLINE) form = DF_GOALLINE;
    }
    if (s.down >= 3 && s.togo >= 8) form = rng.chance(0.5f) ? DF_DIME : DF_NICKEL;
    if (s.yardline >= 96 && s.togo <= 3) form = DF_GOALLINE;
    if (s.togo <= 1 && s.down >= 3 && s.yardline < 96) form = style == DS_34_HYBRID ? DF_34 : DF_43;
    bool prevent = s.quarter >= 4 && s.clock_s < 100 && s.score_diff < 0 && s.score_diff >= -8 && s.yardline < 60;
    if (prevent && rng.chance(0.6f)) form = DF_PREVENT;
    static const float blitz_rate[DS_COUNT] = {0.25f, 0.48f, 0.14f, 0.28f, 0.30f, 0.10f};
    static const float man_rate[DS_COUNT] = {0.40f, 0.55f, 0.18f, 0.70f, 0.40f, 0.20f};
    float br = blitz_rate[style], mr = man_rate[style];
    if (s.down >= 3 && s.togo >= 10) br *= 0.6f;
    if (s.togo <= 3) br *= 1.3f;
    int ids[16];
    int n = def_plays_for_form(form, ids, 16);
    float w[16], total = 0;
    for (int i = 0; i < n; i++) {
        const DefPlay& d = g_def_plays[ids[i]];
        float x = 1.0f;
        x *= d.blitz ? br * 2.0f : (1.0f - br);
        x *= d.man ? mr * 2.0f : (1.0f - mr);
        if (d.blitz >= 2 && s.togo >= 10) x *= 0.4f;
        w[i] = x;
        total += x;
    }
    float r = rng.unit() * total;
    for (int i = 0; i < n; i++) {
        r -= w[i];
        if (r <= 0) return ids[i];
    }
    return ids[n - 1];
}
