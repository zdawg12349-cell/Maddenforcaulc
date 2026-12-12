// Players, attributes, overall ratings and league storage.
#pragma once
#include "../common.h"

enum Pos { P_QB, P_HB, P_FB, P_WR, P_TE, P_LT, P_LG, P_C, P_RG, P_RT, P_DE, P_DT, P_OLB, P_MLB, P_CB, P_FS, P_SS, P_K, P_P, P_COUNT };

enum Attr {
    AT_SPD, AT_ACC, AT_STR, AT_AGI, AT_STA, AT_AWR,             // general
    AT_THP, AT_SAC, AT_MAC, AT_DAC, AT_TOR, AT_PMO,             // quarterback
    AT_CAR, AT_BAL, AT_TRK, AT_SFA, AT_JUK, AT_SPN, AT_ELU,     // ball carrier
    AT_CTH, AT_CIT, AT_RTE, AT_REL, AT_JMP, AT_SPC,             // receiving
    AT_PBK, AT_RBK, AT_TEC,                                     // blocking
    AT_TAK, AT_PUR, AT_POW, AT_BSH, AT_MCV, AT_ZCV,             // defense
    AT_KPW, AT_KAC, AT_CON,                                     // kicking
    AT_COUNT
};

struct Player {
    uint8_t first, last;        // name table indices
    uint8_t number, pos, age, dev;   // dev: 0 normal 1 star 2 superstar 3 x-factor
    uint8_t ovr, team;          // team 255 = free agent, 254 = draft prospect
    uint8_t a[AT_COUNT];
    uint8_t injury;             // weeks out (0 = healthy)
    uint8_t skin;
    uint16_t xp;                // progression points earned this season
};

struct PlayerStats {
    int16_t gp;
    int16_t pass_att, pass_cmp, pass_yds, pass_td, pass_int, sacked;
    int16_t rush_att, rush_yds, rush_td, fumbles, fum_lost;
    int16_t rec, rec_yds, rec_td, targets;
    int16_t tackles, sacks, ints, ff, pd, def_td;
    int16_t fgm, fga, xpm, xpa, fg_long, punts, punt_yds;
    int16_t kr_yds, pr_yds;
};

#define MAX_PLAYERS 1400
#define TEAM_FA 255
#define TEAM_PROSPECT 254
#define TEAM_RETIRED 253
#define DEPTH_N 6
#define ROSTER_MAX 34
#define ROSTER_SIZE 30
#define NUM_TEAMS 32

struct TeamRoster {
    uint16_t ids[ROSTER_MAX];
    uint8_t count;
    uint16_t depth[P_COUNT][DEPTH_N];   // player ids, 0xFFFF = empty
};

// A league: all players + rosters. Play Now uses the default league; the
// franchise owns its own (progressed, saved) copy.
struct League {
    Player players[MAX_PLAYERS];
    uint16_t nplayers;
    TeamRoster rosters[NUM_TEAMS];
    uint32_t seed;
};

const char* pos_name(int pos);
const char* attr_name(int a);
const char* player_first(const Player& p);
const char* player_last(const Player& p);
void player_name(const Player& p, char* out, size_t n);     // "J. SMITH"
int compute_ovr(const Player& p);
int ovr_at(const Player& p, int pos);       // rating if played out of position
int pos_group(int pos);           // for depth chart substitution fallbacks
bool pos_is_ol(int pos);
bool pos_is_dl(int pos);
bool pos_is_lb(int pos);
bool pos_is_db(int pos);

void league_generate(League& L, uint32_t seed);
void roster_sort_depth(League& L, int team);           // auto depth chart by OVR
void roster_merge_depth(League& L, int team);          // keep a custom chart, fill gaps / drop departed players
void roster_add(League& L, int team, uint16_t pid);
void roster_remove(League& L, int team, uint16_t pid);
uint16_t generate_player(League& L, Rng& rng, int pos, int tier, int team, int age);
int team_ovr(const League& L, int team);
int team_off_rating(const League& L, int team);
int team_def_rating(const League& L, int team);
int unit_rating(const League& L, int team, int unit);   // 0 QB 1 RB 2 WR 3 TE 4 OL 5 DL 6 LB 7 DB 8 K
int roster_count_pos(const League& L, int team, int pos);
void league_compact(League& L);           // drop retired players, remap ids
void player_fix_number(League& L, int team, uint16_t pid, Rng& rng);   // new jersey number on a clash
int depth_player(const League& L, int team, int pos, int idx);   // -1 if none
extern const char* const g_first_names[];
extern const char* const g_last_names[];
int num_first_names();
int num_last_names();
