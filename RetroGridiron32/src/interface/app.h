// Application state machine: screens, the in-game runner (fixed-step
// simulation, play calling, pause menu, postgame) and shared app state.
#pragma once
#include "../gameplay/match.h"
#include "../system/settings.h"
#include "../system/franchise.h"
#include "hud.h"
#include "ui.h"

enum Screen {
    SC_TITLE, SC_MAIN, SC_PLAYNOW, SC_TEAMS, SC_STATS, SC_SETTINGS, SC_CONTROLS, SC_MEMORY, SC_BENCH,
    SC_GAME, SC_POSTGAME,
    SC_FR_START, SC_FR_NEWTEAM, SC_FR_HUB, SC_FR_SCHEDULE, SC_FR_STANDINGS, SC_FR_ROSTER, SC_FR_LEADERS,
    SC_FR_TRADE, SC_FR_FA, SC_FR_DRAFT, SC_FR_SETTINGS, SC_FR_PLAYOFFS,
    SC_COUNT
};

enum GameKind { GK_PLAYNOW, GK_FRANCHISE, GK_DEMO };

namespace app {
extern PerfStats perf;
extern bool quit;
extern int screen;
extern bool has_last_game;       // a finished game's box score is available
extern GameStats last_stats;
extern int last_teams[2], last_score[2];

void init();
void frame(float dt, float measured_s = -1.0f);  // one rendered frame (input already polled);
                                 // measured_s: unclamped frame time for the FPS counter
void go(int s);                  // switch screen on the next frame
League& play_league();           // the default league used by PLAY NOW / TEAMS
void start_game(const MatchSetup& s, int kind, int fr_game, bool playoff_game);
void sim_measured(float dt);     // fixed-step match update with timing (also used by the benchmark)
void render_match();             // 3D scene with timing
uint32_t static_bytes();         // memory owned by static buffers
void request_quit();
void set_quality(int q);
float frame_dt();                // seconds since the previous frame
int game_kind();                 // GameKind of the current / last game
int fr_game();                   // franchise game index (regular season) or playoff slot
bool fr_playoff();
}

// screens (update + draw one frame; enter = first frame on the screen)
void scr_title(bool enter);
void scr_main(bool enter);
void scr_playnow(bool enter);
void scr_teams(bool enter);
void scr_stats(bool enter);
void scr_settings(bool enter);
void scr_controls(bool enter);
void scr_memory(bool enter);
void scr_bench(bool enter);
void scr_game(bool enter);
void scr_postgame(bool enter);
void scr_fr_start(bool enter);
void scr_fr_newteam(bool enter);
void scr_fr_hub(bool enter);
void scr_fr_schedule(bool enter);
void scr_fr_standings(bool enter);
void scr_fr_roster(bool enter);
void scr_fr_leaders(bool enter);
void scr_fr_trade(bool enter);
void scr_fr_fa(bool enter);
void scr_fr_draft(bool enter);
void scr_fr_settings(bool enter);
void scr_fr_playoffs(bool enter);

// helpers shared by the screens
void draw_controls_page(int page, int y0);       // controls reference (main menu and pause)
int controls_pages();
const char* controls_page_title(int page);
void draw_box_score(const GameStats& st, const int teams[2], const int score[2], int y0, int page, const League& L);
void franchise_after_game(const Match& m);      // records a played franchise game
void bench_report(char* out, size_t n);
bool bench_finished();                          // all three quality levels measured
