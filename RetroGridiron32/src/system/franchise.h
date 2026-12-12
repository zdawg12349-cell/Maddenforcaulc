// FRANCHISE mode: a persistent league with a 17-game / 18-week schedule (one
// bye per team), standings with tiebreakers, a 14-team playoff (division
// winners seeded 1-4, three wild cards, #1 seed bye), the championship game,
// player progression, injuries, trades, free agency and a draft. Saved with
// the versioned, checksummed save system (system/save.h).
#pragma once
#include "../teams/roster.h"
#include "../gameplay/stats.h"
#include "../gameplay/sim.h"

#define FR_VERSION 1
#define FR_WEEKS 18
#define FR_GAMES_PER_TEAM 17
#define FR_GAMES (NUM_TEAMS * FR_GAMES_PER_TEAM / 2)   // 272
#define FR_PO_GAMES 13
#define FR_DRAFT_ROUNDS 4
#define FR_DRAFT_PICKS (FR_DRAFT_ROUNDS * NUM_TEAMS)
#define FR_MAX_PROSPECTS 160
#define FR_NEWS 10
#define FR_TRADE_DEADLINE_WEEK 11

enum FrPhase { FP_REGULAR, FP_PLAYOFFS, FP_SEASON_OVER, FP_DRAFT, FP_FREE_AGENCY };
enum PoRound { PR_WILDCARD, PR_DIVISIONAL, PR_CONFERENCE, PR_FINAL };

struct FrGame {
    uint8_t home, away, week;
    int8_t played;               // 0 no, 1 yes
    int16_t hs, as;
    uint8_t ot;
};

struct FrRecord {
    uint8_t w, l, t;
    uint8_t dw, dl, dt;          // division
    uint8_t cw, cl, ct;          // conference
    int16_t pf, pa;
    uint8_t streak_w, streak_l;
};

struct FrPoGame {
    uint8_t home, away, round, conf;   // conf 2 = championship
    uint8_t hseed, aseed;
    int8_t played;
    int16_t hs, as;
};

struct Franchise {
    uint16_t year;               // season number (1 = first season)
    uint8_t week;                // current regular-season week (0..17), 18 = done
    uint8_t phase;
    uint8_t user_team;
    uint8_t difficulty, qtr_index, pen_freq, fatigue, injuries, autosave;
    uint32_t seed;
    FrGame games[FR_GAMES];
    FrRecord rec[NUM_TEAMS];
    int8_t seeds[2][7];          // team per seed, per conference
    FrPoGame po[FR_PO_GAMES];
    uint8_t npo;
    int8_t champion;             // last champion (-1 none)
    uint8_t titles[NUM_TEAMS];
    PlayerStats season[MAX_PLAYERS];
    // offseason
    uint8_t draft_order[NUM_TEAMS];
    uint16_t prospects[FR_MAX_PROSPECTS];
    uint8_t nprospects;
    uint8_t draft_pick;          // next overall pick index
    uint16_t draft_log[FR_DRAFT_PICKS];
    char news[FR_NEWS][48];
    uint8_t nnews;
    uint8_t user_trades;
    League league;
};

extern Franchise* g_fr;          // allocated on demand (large)

// lifecycle
bool fr_alloc();
void fr_free();
void fr_new(Franchise& F, int user_team, uint32_t seed);
int fr_save(const Franchise& F);           // SaveResult
int fr_load(Franchise& F);                 // SaveResult
bool fr_sane(const Franchise& F);          // index / range validation of loaded data
bool fr_save_exists();
void fr_delete_save();

// schedule
void fr_make_schedule(Franchise& F, uint32_t seed);
int fr_week_games(const Franchise& F, int week, int* idx, int max);
int fr_team_game(const Franchise& F, int team, int week);   // game index or -1 (bye)
int fr_bye_week(const Franchise& F, int team);
bool fr_schedule_valid(const Franchise& F, char* why, size_t n);

// results
void fr_record_game(Franchise& F, int game, int hs, int as, bool ot, const GameStats& st);
void fr_sim_game(Franchise& F, int game);
void fr_sim_week(Franchise& F, bool include_user);    // sims every unplayed game of the week
bool fr_week_done(const Franchise& F);
void fr_advance(Franchise& F);                        // next week / next playoff round / offseason step

// standings
void fr_division_order(const Franchise& F, int conf, int div, int* out4);
void fr_conference_order(const Franchise& F, int conf, int* out16);
void fr_compute_seeds(Franchise& F);
float fr_win_pct(const FrRecord& r);
void fr_record_str(const FrRecord& r, char* buf, size_t n);

// playoffs
int fr_po_current(const Franchise& F);                // index of the user's / next unplayed playoff game
void fr_po_setup_round(Franchise& F, int round);
void fr_record_po(Franchise& F, int idx, int hs, int as, const GameStats& st);
void fr_sim_po_round(Franchise& F, bool include_user);
bool fr_po_round_done(const Franchise& F, int round);
int fr_po_round(const Franchise& F);                  // current round (0..3), 4 = finished
const char* po_round_name(int r);

// offseason
void fr_progression(Franchise& F);
void fr_retirements(Franchise& F);
void fr_make_prospects(Franchise& F);
void fr_make_draft_order(Franchise& F);
int fr_draft_current_team(const Franchise& F);
int fr_ai_draft_choice(const Franchise& F, int team);
void fr_draft_pick(Franchise& F, int prospect_slot);
void fr_draft_auto_until_user(Franchise& F);
void fr_free_agency_ai(Franchise& F);
void fr_start_new_season(Franchise& F);

// injuries
void fr_weekly_injury_tick(Franchise& F);
void fr_apply_match_injuries(Franchise& F, int team, uint16_t pid, int weeks);

// trades & free agents
int fr_trade_value(const Player& p);
bool fr_trade_accept(const Franchise& F, int other_team, const uint16_t* give, int ng, const uint16_t* get, int nget, char* why, size_t n);
bool fr_trade_execute(Franchise& F, int other_team, const uint16_t* give, int ng, const uint16_t* get, int nget);
bool fr_sign_free_agent(Franchise& F, int team, uint16_t pid);
bool fr_release_player(Franchise& F, int team, uint16_t pid);
int fr_list_free_agents(const Franchise& F, uint16_t* out, int max, int pos_filter);

// news / misc
void fr_news(Franchise& F, const char* fmt, ...);
int fr_stat_leaders(const Franchise& F, int category, uint16_t* out, int max);   // player ids sorted
const char* fr_leader_category(int c);
int fr_leader_value(const Franchise& F, int category, uint16_t pid);
#define FR_LEADER_CATS 8
