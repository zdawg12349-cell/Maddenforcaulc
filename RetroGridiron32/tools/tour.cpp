// Host-only end-to-end driver: runs the real application loop with injected
// key presses and a fixed clock, visits every screen, plays a complete
// user-controlled game (a simple "bot" presses the same keys a player would),
// runs a franchise through a season, playoffs, draft and free agency, and
// saves screenshots (PPM) of each step.
//
//   build/tour OUT_DIR [--quick]
//
// Exit code 0 when every scripted step reached the expected screen/state.
#include "../src/common.h"
#include "../src/platform/nspire_platform.h"
#include "../src/platform/display.h"
#include "../src/platform/input.h"
#include "../src/engine/math3d.h"
#include "../src/engine/renderer.h"
#include "../src/entities/player.h"
#include "../src/entities/stadium.h"
#include "../src/interface/app.h"
#include "../src/teams/playbook.h"
#include "../src/system/settings.h"
#include "../src/system/save.h"

static const char* g_out = ".";
static int g_fail = 0;
static long g_frames = 0;
static bool g_quick = false;
static bool g_log = false;

static void frame() {
    plat::host_advance_clock(33333);
    input::poll();
    ui::begin_frame(1.0f / 30.0f);
    app::frame(1.0f / 30.0f);
    plat::present(gfx::fb);
    g_frames++;
}
static void frames(int n) { for (int i = 0; i < n; i++) frame(); }
static void press(Key k) { input::inject(k, true); frame(); input::inject(k, false); frame(); }
static void hold(Key k, int n) { input::inject(k, true); frames(n); input::inject(k, false); frame(); }
static void shot(const char* name) {
    char p[512];
    snprintf(p, sizeof p, "%s/%s.ppm", g_out, name);
    plat::host_save_ppm(p, gfx::fb);
    printf("  shot %s\n", name);
}
static void expect(bool ok, const char* what) {
    printf("  [%s] %s\n", ok ? " OK " : "FAIL", what);
    if (!ok) g_fail++;
}
static void goto_screen(int s) { app::go(s); frames(2); }
// Waits out a notice such as "AUTOSAVED" (shown for 2.2 s) so it does not cover a screenshot.
static void settle() { frames(70); }

// ------------------------------------------------------------------ bot
// Plays the user's side of a match with real key presses.
struct Bot {
    int snap_wait, throw_wait, meter_t, last_phase;
    Rng rng;
    Bot() : snap_wait(0), throw_wait(0), meter_t(0), last_phase(-1), rng(77) {}
    void step() {
        Match& m = g_match;
        bool user_off = m.cfg.user_team == m.off_team;
        bool kick = m.gs.phase == PH_KICKOFF || m.call.kind == CALL_PUNT || m.call.kind == CALL_FG || m.call.kind == CALL_XP;
        if (m.phase != last_phase) {
            snap_wait = 20 + rng.range(0, 20);
            throw_wait = 35 + rng.range(0, 30);
            meter_t = 0;
            last_phase = m.phase;
        }
        if (m.needs_user_call() && m.user_side_call() == 0 && m.gs.phase == PH_PLAY && m.gs.down == 4) {
            // 4th down: field goal in range, short yardage in enemy territory goes for it, else punt
            float fg_dist = 100.0f - m.gs.los + 17.0f;
            float togo = m.gs.fd - m.gs.los;
            if (fg_dist <= 50.0f) press(K_G);
            else if (togo <= 1.5f && m.gs.los >= 45.0f) press(K_LEFT);   // back to the formations
            else press(K_P);
            press(K_ENTER);
            return;
        }
        if (m.needs_user_call()) {
            // vary calls: random play in the default formation, occasionally another formation
            if (rng.chance(0.3f)) press(K_RIGHT);
            int downs = rng.range(0, 4);
            for (int i = 0; i < downs; i++) press(K_DOWN);
            press(K_ENTER);
            return;
        }
        if (m.phase == MP_PRESNAP && user_off && !kick) {
            if (--snap_wait <= 0) { press(K_ENTER); return; }
            frame();
            return;
        }
        if (m.phase == MP_LIVE && user_off && kick && m.meter.stage < 3) {
            // kick meter: aim, then power near the top, then accuracy near the line
            meter_t++;
            if (m.meter.stage == 0 && meter_t > 8) { press(K_ENTER); return; }
            if (m.meter.stage == 1 && m.meter.power > 0.86f) { press(K_ENTER); return; }
            if (m.meter.stage == 2 && m.meter.accuracy < 0.05f) { press(K_ENTER); return; }
            frame();
            return;
        }
        if (m.phase == MP_LIVE && user_off && m.carrier == m.qb && m.user_idx == m.qb && !m.pass_thrown && !m.handed_off && !m.is_run_play) {
            if (--throw_wait <= 0) {
                Key keys[5] = {K_1, K_2, K_3, K_4, K_5};
                Key k = keys[rng.range(0, 4)];
                if (rng.chance(0.2f)) { input::inject(K_SHIFT, true); press(k); input::inject(K_SHIFT, false); }
                else if (rng.chance(0.2f)) hold(k, 12);
                else press(k);
                throw_wait = 9999;
                return;
            }
        }
        if (m.phase == MP_LIVE && user_off && m.carrier >= 0 && m.carrier == m.user_idx && m.carrier != m.qb) {
            // run upfield with the occasional move
            input::inject(K_UP, true);
            if (rng.chance(0.02f)) press(rng.chance(0.5f) ? K_7 : K_5);
            else frame();
            input::inject(K_UP, false);
            return;
        }
        frame();
    }
};

// play-by-play for --log: one line per play
static void log_play(int& last_phase, int& down0, float& los0, float& clock0) {
    Match& m = g_match;
    if (m.phase == MP_PRESNAP && last_phase != MP_PRESNAP) { down0 = m.gs.down; los0 = m.gs.los; clock0 = m.gs.clock; }
    if (m.phase == MP_RESULT && last_phase != MP_RESULT) {
        char clk[8];
        clock_str(clock0, clk, sizeof clk);
        bool fresh = m.notes[0].t > 2.0f;
        printf("    Q%d %s %s %s d%d @%4.1f call=%d %-14s end=%d gain=%5.1f | %s %s | %d-%d\n", m.gs.quarter, clk,
               m.cfg.user_team == m.off_team ? "USER" : "CPU ", g_teams[m.cfg.team[m.off_team]].abbr, down0, los0,
               m.call.kind, m.call.kind == CALL_PLAY && m.call.off_play >= 0 ? g_off_plays[m.call.off_play].name : "", m.out.end, (m.out.spot_x - m.los_x) * m.dir,
               fresh ? m.notes[0].text : "", fresh ? m.notes[0].sub : "", m.gs.score[0], m.gs.score[1]);
    }
    last_phase = m.phase;
}

static bool play_match_with_bot(int max_frames, bool shots) {
    Bot b;
    long start = g_frames;
    int lp = -1, d0 = 0;
    float l0 = 0, c0 = 0;
    bool shot_call = false, shot_presnap = false, shot_air = false, shot_meter = false, shot_def = false, shot_run = false;
    while (app::screen == SC_GAME && g_frames - start < max_frames) {
        Match& m = g_match;
        if (shots) {
            if (!shot_call && m.needs_user_call() && m.user_side_call() == 0 && m.gs.phase == PH_PLAY) { frames(3); shot("05_playcall_offense"); shot_call = true; }
            if (!shot_def && m.needs_user_call() && m.user_side_call() == 1) { frames(3); shot("06_playcall_defense"); shot_def = true; }
            if (!shot_presnap && m.phase == MP_PRESNAP && m.cfg.user_team == m.off_team && m.gs.phase == PH_PLAY && m.call.kind == CALL_PLAY) {
                frames(5); shot("07_presnap_receiver_icons"); shot_presnap = true;
            }
            if (!shot_air && m.ball.state == BS_PASS && m.cfg.user_team == m.off_team) { frames(4); shot("08_pass_in_air"); shot_air = true; }
            if (!shot_run && m.phase == MP_LIVE && m.carrier >= 0 && m.carrier != m.qb && m.is_run_play && m.play_t > 1.2f) { shot("09_run_play"); shot_run = true; }
            if (!shot_meter && m.phase == MP_LIVE && m.cfg.user_team == m.off_team && m.meter.stage == 1 && m.meter.power > 0.5f) { shot("10_kick_meter"); shot_meter = true; }
        }
        b.step();
        if (g_log) log_play(lp, d0, l0, c0);
    }
    return app::screen != SC_GAME;
}

int main(int argc, char** argv) {
    if (argc > 1) g_out = argv[1];
    for (int i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "--quick")) g_quick = true;
        if (!strcmp(argv[i], "--log")) g_log = true;
    }
    plat::init(argc, argv);
    plat::host_set_fixed_clock(true, 33333);
    gfx::init();
    math_init();
    r3d::init();
    characters_init();
    // start from a clean slate: no settings / franchise files from earlier runs
    save::remove_all("RG32_settings");
    save::remove_all("RG32_franchise");
    settings_load();
    g_settings.qtr_index = g_quick ? 0 : 1;   // 1 or 2 minute quarters keep the tour short
    g_settings.home_team = 4;
    g_settings.away_team = 21;
    app::init();
    input::set_injection_only(true);

    printf("TITLE / MENUS\n");
    frames(45);
    shot("01_title");
    expect(app::screen == SC_TITLE, "title screen");
    press(K_ENTER);
    frames(20);
    shot("02_main_menu");
    expect(app::screen == SC_MAIN, "main menu");

    // ---- PLAY NOW
    printf("PLAY NOW\n");
    press(K_ENTER);
    frames(5);
    shot("03_play_now_setup");
    expect(app::screen == SC_PLAYNOW, "play now setup");
    press(K_ENTER);                          // START GAME (selected by default)
    frames(3);
    expect(app::screen == SC_GAME, "game started");
    frames(10);
    shot("04_coin_toss");
    bool finished = play_match_with_bot(g_quick ? 30 * 60 * 25 : 30 * 60 * 60, true);
    expect(finished, "user-controlled game finished");
    printf("  final %s %d - %s %d after %ld frames\n", g_teams[g_match.cfg.team[1]].abbr, g_match.gs.score[1],
           g_teams[g_match.cfg.team[0]].abbr, g_match.gs.score[0], g_frames);
    for (int t = 0; t < 2; t++) {
        const TeamGameStats& T = g_match.stats.t[t];
        printf("  %s %s: 1st downs %d, yards %d (pass %d, rush %d), %d/%d passing, sacked %d, TO %d, pen %d, TOP %d:%02d\n",
               t == g_match.cfg.user_team ? "USER" : "CPU ", g_teams[g_match.cfg.team[t]].abbr, T.first_downs, T.total_yds,
               T.pass_yds, T.rush_yds, T.pass_cmp, T.pass_att, T.sacks_allowed, T.turnovers, T.penalties, T.top_s / 60, T.top_s % 60);
        expect(T.pass_yds + T.rush_yds == T.total_yds, "box score: passing + rushing = total yards");
    }
    frames(5);
    expect(app::screen == SC_POSTGAME, "postgame screen");
    shot("11_postgame_team_stats");
    press(K_RIGHT);
    frames(2);
    shot("12_postgame_leaders");
    press(K_ENTER);
    frames(3);
    expect(app::screen == SC_MAIN, "back to main menu");

    // ---- pause menu in a second game
    printf("PAUSE MENU\n");
    goto_screen(SC_PLAYNOW);
    press(K_ENTER);
    frames(40);
    press(K_ESC);
    frames(2);
    shot("13_pause_menu");
    for (int i = 0; i < 6; i++) press(K_DOWN);
    press(K_ENTER);                          // CONTROLS page inside the pause menu
    frames(2);
    shot("14_pause_controls");
    press(K_ESC);
    press(K_UP);
    press(K_UP);
    press(K_UP);
    press(K_UP);
    press(K_UP);
    press(K_UP);                             // back to RESUME... then quit game
    for (int i = 0; i < 8; i++) press(K_DOWN);
    press(K_ENTER);
    press(K_LEFT);                           // YES
    press(K_ENTER);
    frames(3);
    expect(app::screen == SC_MAIN, "quit game from pause menu");

    // ---- other menus
    printf("TEAMS / STATS / SETTINGS / CONTROLS / MEMORY\n");
    goto_screen(SC_TEAMS);
    frames(20);
    shot("15_teams");
    press(K_DOWN);
    frames(10);
    shot("16_teams_away_uniform");
    press(K_ENTER);
    frames(2);
    shot("17_team_roster");
    goto_screen(SC_STATS);
    frames(2);
    shot("18_stats_last_game");
    press(K_TAB);
    frames(2);
    shot("19_stats_rankings");
    goto_screen(SC_SETTINGS);
    shot("20_settings");
    goto_screen(SC_CONTROLS);
    shot("21_controls_general");
    press(K_RIGHT);
    press(K_RIGHT);
    shot("22_controls_passing");
    goto_screen(SC_MEMORY);
    shot("23_memory");

    // ---- FRANCHISE
    printf("FRANCHISE\n");
    goto_screen(SC_FR_START);
    shot("24_franchise_start");
    press(K_ENTER);                          // NEW FRANCHISE (no save yet)
    frames(2);
    expect(app::screen == SC_FR_NEWTEAM, "team selection");
    press(K_RIGHT);
    press(K_DOWN);
    shot("25_franchise_choose_team");
    press(K_ENTER);
    press(K_LEFT);                           // YES
    press(K_ENTER);
    frames(4);
    expect(app::screen == SC_FR_HUB && g_fr != 0, "franchise created");
    expect(fr_save_exists(), "franchise saved to file");
    shot("26_franchise_hub");
    // play week 1 (or sim a bye) with SIM TO END from the pause menu
    if (fr_team_game(*g_fr, g_fr->user_team, 0) >= 0) {
        press(K_ENTER);                      // PLAY WEEK 1
        frames(3);
        expect(app::screen == SC_GAME, "franchise game started");
        frames(60);
        shot("27_franchise_game");
        press(K_ESC);
        for (int i = 0; i < 7; i++) press(K_DOWN);   // SIM TO END
        press(K_ENTER);
        for (int i = 0; i < 600 && app::screen == SC_GAME; i++) frame();
        expect(app::screen == SC_POSTGAME, "franchise game simulated to the end");
        press(K_ENTER);
        frames(4);
    } else {
        press(K_ENTER);
        frames(4);
    }
    expect(app::screen == SC_FR_HUB && g_fr->week == 1, "advanced to week 2");
    settle();
    shot("28_franchise_hub_week2");
    goto_screen(SC_FR_SCHEDULE);
    shot("29_franchise_schedule");
    press(K_TAB);
    frames(1);
    shot("30_franchise_week_view");
    goto_screen(SC_FR_STANDINGS);
    shot("31_franchise_standings");
    goto_screen(SC_FR_ROSTER);
    shot("32_franchise_roster");
    press(K_TAB);
    frames(1);
    shot("33_franchise_depth_chart");
    press(K_ENTER);
    frames(1);
    shot("34_franchise_depth_picker");
    press(K_DOWN);
    press(K_ENTER);                          // swap the starting QB with the next best player
    settle();
    goto_screen(SC_FR_LEADERS);
    shot("35_franchise_leaders");
    goto_screen(SC_FR_TRADE);
    press(K_ENTER);                          // mark my first player
    press(K_TAB);
    press(K_DOWN);
    press(K_ENTER);                          // mark their second player
    press(K_P);
    frames(1);
    shot("36_franchise_trade");
    if (app::screen == SC_FR_TRADE) press(K_RIGHT), press(K_ESC);
    goto_screen(SC_FR_FA);
    shot("37_franchise_free_agents");
    goto_screen(SC_FR_HUB);
    // sim the rest of the regular season
    {
        int sel = 2;   // SIM TO PLAYOFFS is the third row in the regular season
        if (fr_team_game(*g_fr, g_fr->user_team, g_fr->week) < 0) sel = 1;
        for (int i = 0; i < sel; i++) press(K_DOWN);
        press(K_ENTER);
        press(K_LEFT);
        press(K_ENTER);
        frames(4);
    }
    expect(g_fr->phase == FP_PLAYOFFS, "regular season complete, playoffs set");
    goto_screen(SC_FR_STANDINGS);
    settle();
    shot("38_franchise_final_standings");
    goto_screen(SC_FR_PLAYOFFS);
    shot("39_franchise_bracket_start");
    goto_screen(SC_FR_HUB);
    // sim / play through the playoffs
    for (int guard = 0; guard < 8 && g_fr->phase == FP_PLAYOFFS; guard++) {
        int idx = fr_po_current(*g_fr);
        bool mine = idx >= 0 && (g_fr->po[idx].home == g_fr->user_team || g_fr->po[idx].away == g_fr->user_team);
        if (mine) press(K_DOWN);             // SIM THIS GAME
        press(K_ENTER);
        frames(4);
    }
    expect(g_fr->phase == FP_SEASON_OVER && g_fr->champion >= 0, "champion crowned");
    goto_screen(SC_FR_PLAYOFFS);
    settle();
    shot("40_franchise_bracket_final");
    goto_screen(SC_FR_HUB);
    shot("41_franchise_season_over");
    press(K_ENTER);                          // START THE OFFSEASON -> draft room
    frames(4);
    expect(app::screen == SC_FR_DRAFT && g_fr->phase == FP_DRAFT, "draft room");
    press(K_S);                              // sim to my pick
    settle();
    shot("42_franchise_draft_room");
    press(K_A);                              // auto draft the rest
    frames(4);
    expect(g_fr->draft_pick >= FR_DRAFT_PICKS, "draft complete");
    press(K_ENTER);
    frames(3);
    press(K_DOWN);                           // OPEN FREE AGENCY
    press(K_ENTER);
    frames(4);
    expect(g_fr->phase == FP_FREE_AGENCY, "free agency open");
    settle();
    shot("43_franchise_free_agency");
    goto_screen(SC_FR_HUB);
    press(K_ENTER);                          // START SEASON 2
    frames(4);
    expect(g_fr->phase == FP_REGULAR && g_fr->year == 2, "season 2 started");
    {
        char why[80];
        expect(fr_schedule_valid(*g_fr, why, sizeof why), "season 2 schedule valid");
    }
    settle();
    shot("44_franchise_season2");
    // save, drop the in-memory franchise, then CONTINUE must load it back
    int r = fr_save(*g_fr);
    expect(save::result_ok(r), "franchise save");
    int year = g_fr->year, ut = g_fr->user_team;
    fr_free();
    goto_screen(SC_FR_START);
    frames(2);
    shot("45_franchise_continue");
    expect(g_fr != 0 && g_fr->year == year && g_fr->user_team == ut, "franchise reloaded from file");

    // ---- benchmark (short)
    printf("BENCHMARK\n");
    goto_screen(SC_BENCH);
    frames(120);
    shot("46_benchmark_running");
    for (int i = 0; i < 1000 && !bench_finished(); i++) frame();
    frames(2);
    shot("47_benchmark_results");
    expect(bench_finished(), "benchmark finished");

    // ---- attract mode demo from the title
    printf("DEMO\n");
    goto_screen(SC_TITLE);
    frames(30 * 31);
    expect(app::screen == SC_GAME, "attract-mode demo started");
    frames(400);
    shot("48_demo_broadcast");

    printf("%ld frames, %d failure(s)\n", g_frames, g_fail);
    save::remove_all("RG32_settings");
    save::remove_all("RG32_franchise");
    remove("RG32_bench.txt.tns");
    return g_fail ? 1 : 0;
}
