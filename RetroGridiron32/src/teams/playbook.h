// Offensive and defensive playbooks: formations, routes, run schemes,
// coverage assignments and AI play selection.
//
// Coordinate convention for all play data:
//   x = yards relative to the line of scrimmage, positive = downfield
//       (for the defense: positive = depth behind the line on their side)
//   y = lateral yards relative to the ball, positive = OFFENSE'S LEFT.
// Values are stored in half-yards (int8) to keep the tables small.
#pragma once
#include "../common.h"
#include "roster.h"

// ----------------------------------------------------------------- routes
enum RouteId {
    RT_NONE, RT_GO, RT_SLANT, RT_OUT, RT_IN, RT_CURL, RT_COMEBACK, RT_POST, RT_CORNER, RT_DRAG, RT_CROSS,
    RT_FLAT, RT_WHEEL, RT_HITCH, RT_SEAM, RT_SCREEN, RT_BUBBLE, RT_CHECKDOWN, RT_ANGLE, RT_STICK, RT_FADE,
    RT_SWING, RT_DEEP_OUT, RT_SHALLOW, RT_MESH_HI, RT_HB_SCREEN, RT_COUNT
};
struct RouteDef {
    const char* name;
    uint8_t n;            // number of waypoints
    int8_t p[4][2];       // (dx, dy_inside) half-yards relative to alignment
    uint8_t settle;       // 1 = stop at the last point (curl/hitch), 0 = keep running
    uint8_t depth;        // 0 short, 1 medium, 2 deep (AI reads)
};
extern const RouteDef g_routes[RT_COUNT];

// ----------------------------------------------------------- offense
enum OffForm { OF_SHOTGUN, OF_SINGLEBACK, OF_IFORM, OF_PISTOL, OF_EMPTY, OF_GOALLINE, OF_TRIPS, OF_BUNCH, OF_2TE, OF_COUNT };
enum QbAlign { QA_UNDER, QA_GUN, QA_PISTOL };

struct SkillSlot {
    uint8_t pos;          // depth chart position used (P_WR, P_TE, P_HB, P_FB)
    uint8_t depth;        // index in that depth chart
    int8_t x2, y2;        // alignment (half-yards)
};
struct OffFormation {
    const char* name;
    uint8_t qb;           // QbAlign
    SkillSlot sk[5];
};
extern const OffFormation g_off_forms[OF_COUNT];

enum PlayKind { PK_RUN, PK_PASS, PK_PA, PK_SCREEN, PK_QBRUN };
enum QbAction { QB_DROP3, QB_DROP5, QB_DROP7, QB_PA, QB_BOOT, QB_SCREEN, QB_HANDOFF, QB_PITCH, QB_KEEP, QB_SNEAK, QB_DRAW_FAKE };
enum RunType { RUN_NONE, RUN_INSIDE_ZONE, RUN_OUTSIDE_ZONE, RUN_DIVE, RUN_POWER, RUN_COUNTER, RUN_TOSS, RUN_SWEEP, RUN_DRAW, RUN_QB_SNEAK, RUN_QB_RUN, RUN_COUNT };
enum SkillAction { SA_ROUTE, SA_BLOCK, SA_CARRY, SA_LEAD, SA_FAKE, SA_BLOCK_RELEASE };
enum PlayTag { TG_SHORT = 1, TG_MED = 2, TG_DEEP = 4, TG_GOALLINE = 8, TG_SCREEN = 16, TG_QUICK = 32 };

struct SkillAssign { uint8_t act, route; int8_t side; };   // side: backs' route side (+1 left, -1 right, 0 auto)
struct OffPlay {
    const char* name;
    uint8_t form, kind, qb, run;
    int8_t hole2;         // run aiming point, lateral half-yards (offense left +)
    SkillAssign sk[5];
    uint8_t primary;      // skill slot read first by the AI QB
    uint8_t tags;
};
extern const OffPlay g_off_plays[];
int num_off_plays();
const char* run_type_name(int r);
const char* play_kind_name(int k);

// ----------------------------------------------------------- defense
enum DefForm { DF_43, DF_34, DF_NICKEL, DF_DIME, DF_GOALLINE, DF_PREVENT, DF_COUNT };
// receiver keys (computed at the snap by lateral order, from the offense's view)
enum RecKey { RK_L1, RK_L2, RK_L3, RK_R1, RK_R2, RK_R3, RK_B1, RK_COUNT };
enum AlignType { AL_FIXED, AL_OVER };   // AL_OVER: y2 holds a RecKey, x2 the cushion
struct DefSlot { uint8_t pos, depth, align; int8_t x2, y2; };
struct DefFormation { const char* name; DefSlot s[11]; };
extern const DefFormation g_def_forms[DF_COUNT];

enum ZoneId {
    Z_DEEP_HALF_L, Z_DEEP_HALF_R, Z_DEEP_3_L, Z_DEEP_MID, Z_DEEP_3_R, Z_QTR_L, Z_QTR_ML, Z_QTR_MR, Z_QTR_R,
    Z_FLAT_L, Z_FLAT_R, Z_CURL_L, Z_CURL_R, Z_HOOK_L, Z_HOOK_M, Z_HOOK_R, Z_PREV_L, Z_PREV_R, Z_COUNT
};
struct ZoneDef { int8_t x2, y2, r2; uint8_t deep; };   // centre and radius (half-yards)
extern const ZoneDef g_zones[Z_COUNT];
int zone_mirror(int z);

enum DefAction { DA_RUSH, DA_BLITZ, DA_MAN, DA_ZONE, DA_SPY, DA_CONTAIN };
struct DefAssign { uint8_t act; int8_t param; };     // RUSH/BLITZ: gap lateral half-yards; MAN: RecKey; ZONE: ZoneId
struct DefPlay {
    const char* name;
    uint8_t form;
    uint8_t man;          // 1 = man coverage shell (press if team style allows)
    uint8_t blitz;        // number of extra rushers (AI tendencies)
    DefAssign a[11];
};
extern const DefPlay g_def_plays[];
int num_def_plays();
int rec_key_mirror(int k);

// ----------------------------------------------------------- AI selection
struct Situation {
    int down, togo, yardline;   // yardline = yards from own goal (0..100)
    int quarter, clock_s;       // seconds left in quarter
    int score_diff;             // offense score - defense score
    int qtr_len_s;
};
int ai_pick_offense(const Situation& s, int off_style, int difficulty, Rng& rng, bool* flip);
int ai_pick_defense(const Situation& s, int def_style, int difficulty, Rng& rng, int off_form_hint);
int plays_for_form(int form, int* out, int max);           // offensive plays in a formation
int def_plays_for_form(int form, int* out, int max);
