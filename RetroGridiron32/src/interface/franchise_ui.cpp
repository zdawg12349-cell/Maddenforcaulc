// FRANCHISE screens: start / load, team selection, the hub, schedule,
// standings, roster & depth chart, league leaders, trades, free agency, the
// draft room, franchise settings and the playoff bracket.
#include "app.h"
#include "../platform/nspire_platform.h"
#include "../system/save.h"

using namespace gfx;

// --------------------------------------------------------------- saving
// Saving ~170 KB to flash takes a moment on the calculator, so a save is
// shown for one frame ("SAVING...") and performed on the next.
static int s_save_state;          // 0 idle, 1 overlay shown next frame, 2 save now
static bool s_save_manual;

static void request_save(bool manual) {
    if (!g_fr) return;
    if (!manual && !g_fr->autosave) return;
    s_save_state = 1;
    s_save_manual = manual;
}

static void save_tick() {
    if (s_save_state == 1) {
        darken_rect(0, 0, SCREEN_W, SCREEN_H);
        ui::panel(100, 104, 120, 30, col::gold);
        text_center(160, 115, "SAVING...", col::white, 1, false);
        s_save_state = 2;
        return;
    }
    if (s_save_state == 2) {
        s_save_state = 0;
        int r = fr_save(*g_fr);
        if (save::result_ok(r)) ui::toast(s_save_manual ? "FRANCHISE SAVED" : "AUTOSAVED", col::green);
        else ui::toast(save::result_name(r), col::red);
    }
}

static const char* diff_name(int d) { static const char* n[3] = {"EASY", "NORMAL", "HARD"}; return n[rg_clamp(d, 0, 2)]; }

static void team_label(int x, int y, int team, uint16_t c) {
    fill_rect(x, y, 3, 7, g_teams[team].primary);
    text(x + 5, y, g_teams[team].abbr, c);
}

// ======================================================================
//                               START
// ======================================================================
void scr_fr_start(bool enter) {
    enum { F_CONT, F_NEW, F_DEL, F_BACK, F_N };
    static ui::List l;
    static int load_res;
    static ui::Confirm conf;
    static int conf_what;
    if (enter) {
        l.set(F_N, F_N);
        load_res = -1;
        if (!g_fr && fr_save_exists()) {
            if (fr_alloc()) {
                load_res = fr_load(*g_fr);
                if (!save::result_ok(load_res)) fr_free();
                else if (load_res == SAVE_RESTORED_BACKUP) ui::toast("SAVE DAMAGED: BACKUP RESTORED", col::yellow);
            } else load_res = SAVE_IO_ERROR;
        }
        l.sel = g_fr ? F_CONT : F_NEW;
    }
    bool have = g_fr != 0;
    if (conf.open_) {
        int r = conf.run();
        if (r == 1) {
            if (conf_what == F_NEW) { fr_free(); app::go(SC_FR_NEWTEAM); }
            else { fr_delete_save(); fr_free(); load_res = SAVE_MISSING; ui::toast("SAVE DELETED"); l.sel = F_NEW; }
        }
    } else {
        l.update();
        if (ui::back()) { app::go(SC_MAIN); return; }
        if (ui::ok()) {
            switch (l.sel) {
            case F_CONT: if (have) app::go(SC_FR_HUB); break;
            case F_NEW:
                if (have || fr_save_exists()) { conf_what = F_NEW; conf.open("REPLACE THE CURRENT FRANCHISE?"); }
                else app::go(SC_FR_NEWTEAM);
                break;
            case F_DEL:
                if (have || fr_save_exists()) { conf_what = F_DEL; conf.open("DELETE THE FRANCHISE SAVE?"); }
                break;
            case F_BACK: app::go(SC_MAIN); return;
            }
        }
    }
    ui::background(1);
    ui::header("FRANCHISE", 0);
    static const char* items[F_N] = {"CONTINUE", "NEW FRANCHISE", "DELETE SAVE", "BACK"};
    for (int i = 0; i < F_N; i++) {
        bool en = i == F_CONT ? have : (i == F_DEL ? (have || fr_save_exists()) : true);
        ui::menu_row(20, 50 + i * 18, 140, items[i], l.sel == i, en);
    }
    ui::panel(172, 46, 140, 110);
    if (have) {
        const Franchise& F = *g_fr;
        ui::team_strip(F.user_team, 173, 47, 138, 24);
        text(204, 55, g_teams[F.user_team].name, col::white);
        char b[40], rs[16];
        snprintf(b, sizeof b, "SEASON %d", F.year);
        text(178, 80, b, col::yellow);
        static const char* ph[5] = {"REGULAR SEASON", "PLAYOFFS", "SEASON OVER", "DRAFT", "FREE AGENCY"};
        text(178, 92, ph[rg_clamp((int)F.phase, 0, 4)], col::lgray);
        if (F.phase == FP_REGULAR) {
            snprintf(b, sizeof b, "WEEK %d OF %d", F.week + 1, FR_WEEKS);
            text(178, 104, b, col::lgray);
        }
        fr_record_str(F.rec[F.user_team], rs, sizeof rs);
        snprintf(b, sizeof b, "RECORD %s", rs);
        text(178, 116, b, col::white);
        snprintf(b, sizeof b, "TITLES %d", F.titles[F.user_team]);
        text(178, 128, b, col::gold);
    } else {
        text(178, 60, load_res < 0 || load_res == SAVE_MISSING ? "NO SAVED FRANCHISE" : "SAVE COULD NOT LOAD:", col::lgray);
        if (load_res >= 0 && load_res != SAVE_MISSING) text(178, 74, save::result_name(load_res), col::red);
        text(178, 96, "17 GAMES, 18 WEEKS", col::lgray);
        text(178, 108, "14-TEAM PLAYOFFS", col::lgray);
        text(178, 120, "DRAFT, TRADES, FREE", col::lgray);
        text(178, 132, "AGENCY, PROGRESSION", col::lgray);
    }
    ui::footer("ENTER SELECT  ESC BACK");
    conf.draw();
}

// ======================================================================
//                           CHOOSE A TEAM
// ======================================================================
void scr_fr_newteam(bool enter) {
    static int sel;
    static ui::Confirm conf;
    League& L = app::play_league();
    if (enter) sel = g_settings.home_team;
    // grid: 8 columns (conference x division) by 4 rows (slot)
    int c = g_teams[sel].conf * 4 + g_teams[sel].div, r = 0;
    for (int s = 0; s < 4; s++) if (team_index_by_div(g_teams[sel].conf, g_teams[sel].div, s) == sel) r = s;
    if (conf.open_) {
        if (conf.run() == 1) {
            if (!fr_alloc()) { ui::toast("NOT ENOUGH MEMORY", col::red); return; }
            fr_new(*g_fr, sel, plat::micros() * 2654435761u ^ 0x5EA5u);
            Franchise& F = *g_fr;
            F.difficulty = g_settings.fr_difficulty;
            F.qtr_index = g_settings.fr_qtr_index;
            F.pen_freq = g_settings.fr_pen_freq;
            F.fatigue = g_settings.fr_fatigue;
            F.injuries = g_settings.fr_injuries;
            F.autosave = g_settings.fr_autosave;
            int res = fr_save(F);
            if (!save::result_ok(res)) ui::toast(save::result_name(res), col::red);
            app::go(SC_FR_HUB);
            return;
        }
    } else {
        if (ui::left()) c = (c + 7) % 8;
        if (ui::right()) c = (c + 1) % 8;
        if (ui::up()) r = (r + 3) % 4;
        if (ui::down()) r = (r + 1) % 4;
        sel = team_index_by_div(c / 4, c % 4, r);
        if (ui::back()) { app::go(SC_FR_START); return; }
        if (ui::ok()) {
            char b[48];
            snprintf(b, sizeof b, "TAKE OVER THE %s?", g_teams[sel].name);
            conf.open(b);
        }
    }
    ui::background(1);
    ui::header("CHOOSE YOUR TEAM", "NEW FRANCHISE");
    for (int cc = 0; cc < 8; cc++) {
        int x = 8 + cc * 38 + (cc >= 4 ? 4 : 0);
        text_center(x + 17, 30, div_name(cc % 4), col::lgray, 1, false);
        for (int rr = 0; rr < 4; rr++) {
            int t = team_index_by_div(cc / 4, cc % 4, rr);
            int y = 40 + rr * 26;
            bool s = t == sel;
            if (s) fill_rect(x - 1, y - 1, 36, 25, col::gold);
            draw_team_emblem(t, x + 17, y + 9, 8);
            text_center(x + 17, y + 18, g_teams[t].abbr, s ? col::black : col::white, 1, false);
        }
    }
    text_center(80, 146, conf_name(0), col::cyan, 1, false);
    text_center(240, 146, conf_name(1), col::cyan, 1, false);
    const TeamInfo& t = g_teams[sel];
    ui::panel(8, 156, 304, 52);
    ui::team_strip(sel, 9, 157, 120, 50);
    text_shadow(40, 168, t.city, col::white);
    text_shadow(40, 180, t.name, col::yellow);
    char b[48];
    snprintf(b, sizeof b, "OVR %d  OFF %d  DEF %d", team_ovr(L, sel), team_off_rating(L, sel), team_def_rating(L, sel));
    text(136, 162, b, col::white);
    text(136, 176, off_style_name(t.off_style), col::cyan);
    text(136, 188, def_style_name(t.def_style), col::orange);
    ui::footer("ARROWS CHOOSE  ENTER TAKE OVER  ESC BACK");
    conf.draw();
}

// ======================================================================
//                                HUB
// ======================================================================
enum HubAct {
    HA_PLAY, HA_SIM, HA_SIM_SEASON, HA_OFFSEASON, HA_DRAFT, HA_TO_FA, HA_NEXT_SEASON, HA_BRACKET,
    HA_SCHEDULE, HA_STANDINGS, HA_ROSTER, HA_LEADERS, HA_TRADES, HA_FA, HA_SETTINGS, HA_SAVE, HA_MENU
};

static void start_franchise_game(bool playoff) {
    Franchise& F = *g_fr;
    int home, away, gi;
    if (!playoff) {
        gi = fr_team_game(F, F.user_team, F.week);
        if (gi < 0) return;
        home = F.games[gi].home;
        away = F.games[gi].away;
    } else {
        gi = fr_po_current(F);
        if (gi < 0) return;
        home = F.po[gi].home;
        away = F.po[gi].away;
    }
    MatchSetup s;
    memset(&s, 0, sizeof s);
    s.league = &F.league;
    s.team[0] = home;
    s.team[1] = away;
    s.uni[0] = UNI_HOME;
    s.uni[1] = resolve_uniform_clash(home, UNI_HOME, away, UNI_AWAY);
    s.difficulty = F.difficulty;
    s.qtr_len_s = qtr_seconds(F.qtr_index);
    s.pen_freq = F.pen_freq;
    s.user_team = home == F.user_team ? 0 : 1;
    s.fatigue = F.fatigue != 0;
    s.injuries = F.injuries != 0;
    s.playoff = playoff;
    s.seed = plat::micros() * 2654435761u + gi + 1;
    s.rec_numbering = g_settings.rec_numbering;
    s.camera = g_settings.camera;
    s.sub_threshold = g_settings.sub_threshold / 100.0f;
    roster_merge_depth(F.league, F.user_team);
    app::start_game(s, GK_FRANCHISE, gi, playoff);
}

static bool user_in_playoff_game(const Franchise& F, int* idx) {
    int i = fr_po_current(F);
    if (idx) *idx = i;
    return i >= 0 && (F.po[i].home == F.user_team || F.po[i].away == F.user_team);
}

void franchise_after_game(const Match& m) {
    if (!g_fr) return;
    Franchise& F = *g_fr;
    // in-game injuries carry into the franchise
    if (F.injuries)
        for (int t = 0; t < 2; t++) {
            int team = m.cfg.team[t];
            const TeamRoster& R = F.league.rosters[team];
            for (int ri = 0; ri < R.count; ri++)
                if (m.injured[t][ri]) fr_apply_match_injuries(F, team, R.ids[ri], m.injured[t][ri]);
        }
    if (app::fr_playoff()) {
        int idx = app::fr_game();
        if (idx >= 0 && idx < F.npo && !F.po[idx].played) fr_record_po(F, idx, m.gs.score[0], m.gs.score[1], m.stats);
        fr_sim_po_round(F, false);
        fr_advance(F);
    } else {
        int gi = app::fr_game();
        if (gi >= 0 && gi < FR_GAMES && !F.games[gi].played)
            fr_record_game(F, gi, m.gs.score[0], m.gs.score[1], m.gs.quarter > 4, m.stats);
        fr_sim_week(F, false);
        fr_advance(F);
    }
    request_save(false);
}

void scr_fr_hub(bool enter) {
    static ui::List l;
    static ui::Confirm conf;
    static int conf_act;
    if (!g_fr) { app::go(SC_FR_START); return; }
    Franchise& F = *g_fr;
    // build the menu for the current phase
    int acts[20], n = 0;
    char labels[20][40];
    int ut = F.user_team;
    switch (F.phase) {
    case FP_REGULAR: {
        int gi = fr_team_game(F, ut, F.week);
        if (gi >= 0) {
            const FrGame& G = F.games[gi];
            snprintf(labels[n], 40, "PLAY WK %d: %s %s", F.week + 1, G.home == ut ? "VS" : "AT", g_teams[G.home == ut ? G.away : G.home].abbr);
            acts[n++] = HA_PLAY;
            snprintf(labels[n], 40, "SIM THIS GAME");
            acts[n++] = HA_SIM;
        } else {
            snprintf(labels[n], 40, "BYE WEEK - SIM WEEK %d", F.week + 1);
            acts[n++] = HA_SIM;
        }
        snprintf(labels[n], 40, "SIM TO PLAYOFFS");
        acts[n++] = HA_SIM_SEASON;
        break;
    }
    case FP_PLAYOFFS: {
        int idx;
        if (user_in_playoff_game(F, &idx)) {
            const FrPoGame& G = F.po[idx];
            snprintf(labels[n], 40, "PLAY %s: %s %s", po_round_name(G.round), G.home == ut ? "VS" : "AT", g_teams[G.home == ut ? G.away : G.home].abbr);
            acts[n++] = HA_PLAY;
            snprintf(labels[n], 40, "SIM THIS GAME");
            acts[n++] = HA_SIM;
        } else {
            snprintf(labels[n], 40, "SIM %s ROUND", po_round_name(fr_po_round(F)));
            acts[n++] = HA_SIM;
        }
        snprintf(labels[n], 40, "PLAYOFF BRACKET");
        acts[n++] = HA_BRACKET;
        break;
    }
    case FP_SEASON_OVER:
        snprintf(labels[n], 40, "START THE OFFSEASON");
        acts[n++] = HA_OFFSEASON;
        snprintf(labels[n], 40, "PLAYOFF BRACKET");
        acts[n++] = HA_BRACKET;
        break;
    case FP_DRAFT:
        snprintf(labels[n], 40, F.draft_pick < FR_DRAFT_PICKS ? "DRAFT ROOM" : "DRAFT RESULTS");
        acts[n++] = HA_DRAFT;
        if (F.draft_pick >= FR_DRAFT_PICKS) {
            snprintf(labels[n], 40, "OPEN FREE AGENCY");
            acts[n++] = HA_TO_FA;
        }
        break;
    case FP_FREE_AGENCY:
        snprintf(labels[n], 40, "START SEASON %d", F.year + 1);
        acts[n++] = HA_NEXT_SEASON;
        break;
    }
    static const char* common[] = {"SCHEDULE", "STANDINGS", "ROSTER & DEPTH", "LEAGUE LEADERS", "TRADES", "FREE AGENTS", "SETTINGS", "SAVE", "MAIN MENU"};
    static const int common_act[] = {HA_SCHEDULE, HA_STANDINGS, HA_ROSTER, HA_LEADERS, HA_TRADES, HA_FA, HA_SETTINGS, HA_SAVE, HA_MENU};
    for (int i = 0; i < 9; i++) { snprintf(labels[n], 40, "%s", common[i]); acts[n++] = common_act[i]; }
    if (enter) { l.sel = 0; l.top = 0; }
    l.set(n, 13);

    if (s_save_state == 0 && !conf.open_) {
        l.update();
        if (ui::back()) { conf_act = HA_MENU; conf.open("SAVE AND RETURN TO MENU?"); }
        if (ui::ok()) {
            int a = acts[l.sel];
            switch (a) {
            case HA_PLAY: start_franchise_game(F.phase == FP_PLAYOFFS); return;
            case HA_SIM:
                if (F.phase == FP_PLAYOFFS) {
                    int idx;
                    bool mine = user_in_playoff_game(F, &idx);
                    fr_sim_po_round(F, true);
                    if (mine) {
                        const FrPoGame& G = F.po[idx];
                        int me = G.home == ut ? G.hs : G.as, them = G.home == ut ? G.as : G.hs;
                        char b[48];
                        snprintf(b, sizeof b, "%s %d-%d", me > them ? "WON" : "LOST", me, them);
                        ui::toast(b, me > them ? col::green : col::red);
                    }
                } else {
                    int gi = fr_team_game(F, ut, F.week);
                    fr_sim_week(F, true);
                    if (gi >= 0) {
                        const FrGame& G = F.games[gi];
                        int me = G.home == ut ? G.hs : G.as, them = G.home == ut ? G.as : G.hs;
                        char b[48];
                        snprintf(b, sizeof b, "%s %d-%d", me > them ? "WON" : (me < them ? "LOST" : "TIED"), me, them);
                        ui::toast(b, me > them ? col::green : (me < them ? col::red : col::yellow));
                    }
                }
                fr_advance(F);
                request_save(false);
                break;
            case HA_SIM_SEASON:
                conf_act = HA_SIM_SEASON;
                conf.open("SIM THE REST OF THE SEASON?");
                break;
            case HA_OFFSEASON:
                fr_advance(F);   // progression, retirements, draft order and prospects
                request_save(false);
                app::go(SC_FR_DRAFT);
                break;
            case HA_DRAFT: app::go(SC_FR_DRAFT); break;
            case HA_TO_FA: fr_advance(F); request_save(false); app::go(SC_FR_FA); break;
            case HA_NEXT_SEASON:
                if (g_fr->league.rosters[ut].count < 22) { ui::toast("SIGN PLAYERS: NEED 22 OR MORE", col::red); break; }
                fr_advance(F);
                request_save(false);
                l.sel = 0;
                break;
            case HA_BRACKET: app::go(SC_FR_PLAYOFFS); break;
            case HA_SCHEDULE: app::go(SC_FR_SCHEDULE); break;
            case HA_STANDINGS: app::go(SC_FR_STANDINGS); break;
            case HA_ROSTER: app::go(SC_FR_ROSTER); break;
            case HA_LEADERS: app::go(SC_FR_LEADERS); break;
            case HA_TRADES: app::go(SC_FR_TRADE); break;
            case HA_FA: app::go(SC_FR_FA); break;
            case HA_SETTINGS: app::go(SC_FR_SETTINGS); break;
            case HA_SAVE: request_save(true); break;
            case HA_MENU: conf_act = HA_MENU; conf.open("SAVE AND RETURN TO MENU?"); break;
            }
        }
    } else if (conf.open_) {
        int r = conf.run();
        if (r == 1 && conf_act == HA_MENU) {
            int res = fr_save(F);
            if (!save::result_ok(res)) ui::toast(save::result_name(res), col::red);
            app::go(SC_MAIN);
            return;
        }
        if (r == 1 && conf_act == HA_SIM_SEASON) {
            for (int guard = 0; guard < FR_WEEKS + 2 && F.phase == FP_REGULAR; guard++) {
                fr_sim_week(F, true);
                fr_advance(F);
            }
            request_save(false);
            l.sel = 0;
        }
    }

    // ---- draw
    ui::background(1);
    char sub[32];
    snprintf(sub, sizeof sub, "SEASON %d", F.year);
    ui::header(g_teams[ut].name, sub, ut);
    for (int r = 0; r < l.rows && l.top + r < n; r++) {
        int i = l.top + r;
        bool en = true;
        if (acts[i] == HA_TRADES) en = !(F.phase == FP_PLAYOFFS || (F.phase == FP_REGULAR && F.week >= FR_TRADE_DEADLINE_WEEK));
        ui::menu_row(6, 31 + r * 14, 150, labels[i], i == l.sel, en);
    }
    ui::scroll_bar(158, 31, 13 * 14, l.top, l.rows, n);
    // status panel
    ui::panel(164, 30, 150, 74);
    char b[48], rs[16];
    fr_record_str(F.rec[ut], rs, sizeof rs);
    snprintf(b, sizeof b, "RECORD %s", rs);
    text(170, 35, b, col::white, 1);
    int o[4];
    fr_division_order(F, g_teams[ut].conf, g_teams[ut].div, o);
    int place = 0;
    for (int i = 0; i < 4; i++) if (o[i] == ut) place = i;
    static const char* pl[4] = {"1ST", "2ND", "3RD", "4TH"};
    snprintf(b, sizeof b, "%s IN %s %s", pl[place], conf_abbr(g_teams[ut].conf), div_name(g_teams[ut].div));
    text(170, 46, b, col::lgray);
    snprintf(b, sizeof b, "PF %d  PA %d", F.rec[ut].pf, F.rec[ut].pa);
    text(170, 57, b, col::lgray);
    static const char* ph[5] = {"REGULAR SEASON", "PLAYOFFS", "SEASON COMPLETE", "DRAFT", "FREE AGENCY"};
    if (F.phase == FP_REGULAR) snprintf(b, sizeof b, "WEEK %d OF %d", F.week + 1, FR_WEEKS);
    else snprintf(b, sizeof b, "%s", ph[F.phase]);
    text(170, 70, b, col::yellow);
    if (F.phase == FP_REGULAR && F.week >= FR_TRADE_DEADLINE_WEEK) text(170, 81, "TRADE DEADLINE PASSED", col::lgray);
    if (F.champion >= 0 && F.phase >= FP_SEASON_OVER) {
        snprintf(b, sizeof b, "CHAMPS: %s", g_teams[F.champion].abbr);
        text(170, 81, b, col::gold);
    }
    snprintf(b, sizeof b, "ROSTER %d/%d  %s", F.league.rosters[ut].count, ROSTER_MAX, diff_name(F.difficulty));
    text(170, 92, b, col::lgray);
    // news
    ui::panel(164, 108, 150, 104);
    text(170, 112, "NEWS", col::gold);
    // newest first, word-wrapped to the panel; as many items as fit
    int ny = 123, nbottom = 210;   // the panel ends at y 212
    for (int i = 0; i < F.nnews; i++) {
        int need = ui::wrap_count(F.news[i], 23);
        if (ny + need * 10 > nbottom) break;   // only whole items
        ui::text_wrap(170, ny, F.news[i], 23, need, i == 0 ? col::white : col::lgray);
        ny += need * 10 + 3;
    }
    ui::footer("ENTER SELECT  \x80\x81 MOVE  ESC MENU");
    conf.draw();
    save_tick();
}

// ======================================================================
//                              SCHEDULE
// ======================================================================
void scr_fr_schedule(bool enter) {
    static int team, mode, week;
    static ui::List l;
    if (!g_fr) { app::go(SC_FR_START); return; }
    Franchise& F = *g_fr;
    if (enter) { team = F.user_team; mode = 0; week = rg_min((int)F.week, FR_WEEKS - 1); l.sel = week; l.top = 0; }
    if (ui::back()) { app::go(SC_FR_HUB); return; }
    if (input::pressed(K_TAB)) mode ^= 1;
    ui::background(1);
    if (mode == 0) {
        if (ui::left()) team = (team + 31) % 32;
        if (ui::right()) team = (team + 1) % 32;
        l.set(FR_WEEKS, 16);
        l.update();
        ui::header(g_teams[team].name, "SCHEDULE", team);
        for (int r = 0; r < l.rows && l.top + r < FR_WEEKS; r++) {
            int w = l.top + r;
            int y = 32 + r * 11;
            if (w == l.sel) fill_rect(4, y - 1, 312, 11, col::panel2);
            char b[64];
            snprintf(b, sizeof b, "WK %2d", w + 1);
            text(8, y, b, w == F.week && F.phase == FP_REGULAR ? col::yellow : col::lgray);
            int gi = fr_team_game(F, team, w);
            if (gi < 0) { text(60, y, "BYE", col::lgray); continue; }
            const FrGame& G = F.games[gi];
            bool home = G.home == team;
            int opp = home ? G.away : G.home;
            text(60, y, home ? "VS" : "AT", col::lgray);
            team_label(80, y, opp, col::white);
            text(116, y, g_teams[opp].name, col::lgray);
            if (G.played) {
                int me = home ? G.hs : G.as, them = home ? G.as : G.hs;
                snprintf(b, sizeof b, "%s %d-%d%s", me > them ? "W" : (me < them ? "L" : "T"), me, them, G.ot ? " OT" : "");
                text(220, y, b, me > them ? col::green : (me < them ? col::red : col::yellow));
            }
            char rs[16];
            fr_record_str(F.rec[opp], rs, sizeof rs);
            text_right(312, y, rs, col::lgray);
        }
        ui::footer("\x82\x83 TEAM  \x80\x81 SCROLL  TAB WEEK VIEW  ESC BACK");
    } else {
        if (ui::left()) week = (week + FR_WEEKS - 1) % FR_WEEKS;
        if (ui::right()) week = (week + 1) % FR_WEEKS;
        char sub[24];
        snprintf(sub, sizeof sub, "WEEK %d", week + 1);
        ui::header("LEAGUE SCHEDULE", sub);
        int idx[16];
        int n = fr_week_games(F, week, idx, 16);
        for (int i = 0; i < n; i++) {
            const FrGame& G = F.games[idx[i]];
            int x = i < 8 ? 8 : 166, y = 34 + (i % 8) * 22;
            ui::panel(x - 2, y - 2, 150, 20);
            team_label(x, y, G.away, G.away == F.user_team ? col::yellow : col::white);
            team_label(x, y + 9, G.home, G.home == F.user_team ? col::yellow : col::white);
            if (G.played) {
                char b[8];
                snprintf(b, sizeof b, "%d", G.as);
                text_right(x + 80, y, b, G.as > G.hs ? col::white : col::lgray);
                snprintf(b, sizeof b, "%d", G.hs);
                text_right(x + 80, y + 9, b, G.hs > G.as ? col::white : col::lgray);
                text(x + 96, y + 4, G.ot ? "F/OT" : "FINAL", col::lgray);
            } else text(x + 96, y + 4, "--", col::lgray);
        }
        char b[48];
        snprintf(b, sizeof b, "%d GAMES  BYE: %d TEAMS", n, NUM_TEAMS - 2 * n);
        text_center(160, 212, b, col::lgray, 1, false);
        ui::footer("\x82\x83 WEEK  TAB TEAM VIEW  ESC BACK");
    }
}

// ======================================================================
//                              STANDINGS
// ======================================================================
void scr_fr_standings(bool enter) {
    static int conf, view;
    if (!g_fr) { app::go(SC_FR_START); return; }
    Franchise& F = *g_fr;
    if (enter) { conf = g_teams[F.user_team].conf; view = 0; }
    if (ui::back()) { app::go(SC_FR_HUB); return; }
    if (ui::left() || ui::right()) conf ^= 1;
    if (input::pressed(K_TAB)) view ^= 1;
    // projected seeds during the season (recomputed at the end of the season anyway)
    if (F.phase == FP_REGULAR) fr_compute_seeds(F);
    ui::background(1);
    ui::header("STANDINGS", conf_name(conf));
    char b[80], rs[16];
    if (view == 0) {
        // all four divisions on one page: the division initial heads each group of four
        text(8, 30, "   TEAM          W-L-T    PCT  DIV  PF  PA STRK", col::gold);
        int y = 41;
        for (int d = 0; d < 4; d++) {
            int o[4];
            fr_division_order(F, conf, d, o);
            if (d > 0) hline(4, 315, y - 3, col::panel2);
            char dn[2] = {div_name(d)[0], 0};
            text(8, y, dn, col::cyan);
            for (int k = 0; k < 4; k++) {
                int t = o[k];
                const FrRecord& R = F.rec[t];
                fr_record_str(R, rs, sizeof rs);
                int seed = 0;
                for (int s = 0; s < 7; s++) if (F.seeds[conf][s] == t) seed = s + 1;
                char dv[12], st[8];
                snprintf(dv, sizeof dv, "%d-%d", R.dw, R.dl);
                if (R.streak_w) snprintf(st, sizeof st, "W%d", R.streak_w);
                else if (R.streak_l) snprintf(st, sizeof st, "L%d", R.streak_l);
                else snprintf(st, sizeof st, "-");
                snprintf(b, sizeof b, "%-12s %-8s %.3f %-4s %3d %3d %s", g_teams[t].name, rs, fr_win_pct(R), dv, R.pf, R.pa, st);
                if (t == F.user_team) fill_rect(16, y - 1, 300, 10, col::panel2);
                fill_rect(16, y, 2, 7, g_teams[t].primary);
                text(26, y, b, t == F.user_team ? col::yellow : col::white);
                if (seed) {
                    char sd[4];
                    snprintf(sd, sizeof sd, "%d", seed);
                    text(306, y, sd, seed == 1 ? col::gold : col::green);
                }
                y += 10;
            }
            y += 4;
        }
    } else {
        text(8, 30, "SEED TEAM          W-L-T    CONF   PF-PA", col::gold);
        int all[16];
        fr_conference_order(F, conf, all);
        for (int i = 0; i < 16; i++) {
            int t = all[i];
            int seed = 0;
            for (int s = 0; s < 7; s++) if (F.seeds[conf][s] == t) seed = s + 1;
            const FrRecord& R = F.rec[t];
            fr_record_str(R, rs, sizeof rs);
            char cr[12], sd[4];
            snprintf(cr, sizeof cr, "%d-%d", R.cw, R.cl);
            if (seed) snprintf(sd, sizeof sd, "%d", seed); else snprintf(sd, sizeof sd, "-");
            snprintf(b, sizeof b, "%-4s %-13s %-8s %-6s %+d", sd, g_teams[t].name, rs, cr, R.pf - R.pa);
            int y = 41 + i * 10;
            if (i == 7) hline(4, 315, y - 2, col::red);   // playoff cut line
            if (t == F.user_team) fill_rect(4, y - 1, 312, 10, col::panel2);
            text(8, y, b, seed ? col::white : col::lgray);
        }
    }
    text(8, 215, F.phase == FP_REGULAR ? "SEEDS ARE PROJECTED (RIGHT COLUMN)" : "FINAL SEEDS (RIGHT COLUMN)", col::lgray);
    ui::footer("\x82\x83 CONFERENCE  TAB DIVISIONS/PLAYOFF RACE  ESC BACK");
}

// ======================================================================
//                         ROSTER & DEPTH CHART
// ======================================================================
static const char* dev_short(int d) { static const char* n[4] = {"NORM", "STAR", "SUPR", "X-FC"}; return n[rg_clamp(d, 0, 3)]; }
static const char* dev_name(int d) { static const char* n[4] = {"NORMAL", "STAR", "SUPERSTAR", "X-FACTOR"}; return n[rg_clamp(d, 0, 3)]; }

void scr_fr_roster(bool enter) {
    static int mode, pos, pick_slot;
    static bool picking;
    static ui::List l, dl, pl;
    static ui::Confirm conf;
    static uint16_t conf_pid;
    if (!g_fr) { app::go(SC_FR_START); return; }
    Franchise& F = *g_fr;
    League& L = F.league;
    int ut = F.user_team;
    TeamRoster& R = L.rosters[ut];
    if (enter) { mode = 0; pos = P_QB; picking = false; l.sel = l.top = 0; }
    // sorted roster
    uint16_t ids[ROSTER_MAX];
    int n = 0;
    for (int p = 0; p < P_COUNT; p++)
        for (int i = 0; i < R.count; i++)
            if (L.players[R.ids[i]].pos == p) ids[n++] = R.ids[i];
    if (conf.open_) {
        if (conf.run() == 1) {
            char nm[24];
            player_name(L.players[conf_pid], nm, sizeof nm);
            if (fr_release_player(F, ut, conf_pid)) {
                char b[48];
                snprintf(b, sizeof b, "RELEASED %s", nm);
                ui::toast(b);
                fr_news(F, "RELEASED %s %s", pos_name(L.players[conf_pid].pos), nm);
                request_save(false);
            } else ui::toast("CAN'T RELEASE (ROSTER MIN / ONLY QB OR K)", col::red);
        }
    } else if (mode == 0) {
        l.set(n, 15);
        l.update();
        if (input::pressed(K_TAB)) { mode = 1; picking = false; }
        if (ui::back()) { app::go(SC_FR_HUB); return; }
        if (input::pressed(K_R) && n > 0) {
            conf_pid = ids[l.sel];
            char nm[24], b[64];
            player_name(L.players[conf_pid], nm, sizeof nm);
            snprintf(b, sizeof b, "RELEASE %s?", nm);
            conf.open(b);
        }
    } else if (!picking) {
        if (ui::left()) pos = (pos + P_COUNT - 1) % P_COUNT;
        if (ui::right()) pos = (pos + 1) % P_COUNT;
        dl.set(DEPTH_N, DEPTH_N);
        dl.update();
        if (input::pressed(K_TAB) || ui::back()) mode = 0;
        if (input::pressed(K_A)) {
            roster_sort_depth(L, ut);
            ui::toast("AUTO DEPTH CHART");
        }
        if (ui::ok()) { picking = true; pick_slot = dl.sel; pl.sel = pl.top = 0; }
    } else {
        // player picker for one depth slot, sorted by rating at this position
        uint16_t cand[ROSTER_MAX];
        int nc = 0;
        for (int i = 0; i < R.count; i++) cand[nc++] = R.ids[i];
        for (int i = 1; i < nc; i++)
            for (int j = i; j > 0 && ovr_at(L.players[cand[j]], pos) > ovr_at(L.players[cand[j - 1]], pos); j--) rg_swap(cand[j], cand[j - 1]);
        pl.set(nc, 12);
        pl.update();
        if (ui::back()) picking = false;
        if (ui::ok() && nc > 0) {
            uint16_t pid = cand[pl.sel];
            uint16_t* d = R.depth[pos];
            int at = -1;
            for (int k = 0; k < DEPTH_N; k++) if (d[k] == pid) at = k;
            if (at >= 0) rg_swap(d[at], d[pick_slot]);
            else d[pick_slot] = pid;
            // compact: no gaps before filled slots
            int w = 0;
            uint16_t tmp[DEPTH_N];
            for (int k = 0; k < DEPTH_N; k++) if (d[k] != 0xFFFF) tmp[w++] = d[k];
            for (int k = 0; k < DEPTH_N; k++) d[k] = k < w ? tmp[k] : 0xFFFF;
            picking = false;
            request_save(false);
        }
        // draw picker
        ui::background(1);
        char sub[32];
        snprintf(sub, sizeof sub, "%s SLOT %d", pos_name(pos), pick_slot + 1);
        ui::header("PICK A PLAYER", sub, ut);
        text(8, 30, "NAME              POS  OVR  AT SPOT", col::gold);
        for (int r = 0; r < pl.rows && pl.top + r < nc; r++) {
            int i = pl.top + r;
            const Player& P = L.players[cand[i]];
            int y = 42 + r * 13;
            if (i == pl.sel) fill_rect(4, y - 2, 312, 12, col::panel2);
            char nm[24], b[64];
            player_name(P, nm, sizeof nm);
            snprintf(b, sizeof b, "%-17s %-4s %3d", nm, pos_name(P.pos), P.ovr);
            text(8, y, b, P.injury ? col::red : col::white);
            ui::rating_box(176, y - 1, ovr_at(P, pos));
            if (P.injury) text(200, y, "INJ", col::red);
        }
        ui::footer("ENTER PLACE  \x80\x81 MOVE  ESC CANCEL");
        save_tick();
        return;
    }
    ui::background(1);
    ui::header(g_teams[ut].name, mode == 0 ? "ROSTER" : "DEPTH CHART", ut);
    if (mode == 0) {
        text(8, 30, "POS  #  NAME             AGE OVR", col::gold);
        for (int r = 0; r < l.rows && l.top + r < n; r++) {
            int i = l.top + r;
            const Player& P = L.players[ids[i]];
            int y = 41 + r * 11;
            if (i == l.sel) fill_rect(4, y - 1, 196, 11, col::panel2);
            char nm[24], b[64];
            player_name(P, nm, sizeof nm);
            snprintf(b, sizeof b, "%-4s %-2d %-16s %2d", pos_name(P.pos), P.number, nm, P.age);
            text(8, y, b, P.injury ? col::red : col::white);
            ui::rating_box(180, y - 1, P.ovr);
        }
        ui::scroll_bar(202, 41, 165, l.top, l.rows, n);
        if (n > 0) {
            const Player& P = L.players[ids[l.sel]];
            const PlayerStats& S = F.season[ids[l.sel]];
            ui::panel(208, 30, 108, 182);
            char b[48];
            snprintf(b, sizeof b, "%s  DEV %s", pos_name(P.pos), dev_name(P.dev));
            text(212, 34, b, col::yellow);
            if (P.injury) { snprintf(b, sizeof b, "INJURED %d WK", P.injury); text(212, 44, b, col::red); }
            else text(212, 44, "HEALTHY", col::green);
            static const int show[8] = {AT_SPD, AT_STR, AT_AGI, AT_AWR, AT_THP, AT_CTH, AT_PBK, AT_TAK};
            for (int a = 0; a < 8; a++) {
                int y = 56 + a * 12;
                text(212, y, attr_name(show[a]), col::lgray);
                ui::rating_bar(240, y + 1, 50, P.a[show[a]]);
                snprintf(b, sizeof b, "%d", P.a[show[a]]);
                text_right(312, y, b, col::white);
            }
            text(212, 156, "SEASON", col::gold);
            if (P.pos == P_QB) snprintf(b, sizeof b, "%d YDS %d TD", S.pass_yds, S.pass_td);
            else if (P.pos == P_HB || P.pos == P_FB) snprintf(b, sizeof b, "%d RUSH YDS %d TD", S.rush_yds, S.rush_td);
            else if (P.pos == P_WR || P.pos == P_TE) snprintf(b, sizeof b, "%d REC %d YDS", S.rec, S.rec_yds);
            else if (P.pos == P_K) snprintf(b, sizeof b, "FG %d/%d", S.fgm, S.fga);
            else if (P.pos == P_P) snprintf(b, sizeof b, "%d PUNTS", S.punts);
            else snprintf(b, sizeof b, "%d TKL %d SCK %d INT", S.tackles, S.sacks, S.ints);
            text(212, 166, b, col::white);
            snprintf(b, sizeof b, "GAMES %d", S.gp);
            text(212, 176, b, col::lgray);
            snprintf(b, sizeof b, "TRADE VALUE %d", fr_trade_value(P));
            text(212, 190, b, col::lgray);
        }
        ui::footer("TAB DEPTH CHART  R RELEASE  ESC BACK");
    } else {
        char b[48];
        snprintf(b, sizeof b, "\x82 %s \x83", pos_name(pos));
        text_center(160, 32, b, col::gold, 2);
        for (int k = 0; k < DEPTH_N; k++) {
            int y = 56 + k * 22;
            bool sel = k == dl.sel;
            ui::panel(40, y, 240, 19, sel ? col::gold : 0);
            snprintf(b, sizeof b, "%d", k + 1);
            text(48, y + 6, b, col::lgray);
            uint16_t id = R.depth[pos][k];
            if (id == 0xFFFF || id >= L.nplayers) { text(70, y + 6, "- EMPTY -", col::gray); continue; }
            const Player& P = L.players[id];
            char nm[24];
            player_name(P, nm, sizeof nm);
            snprintf(b, sizeof b, "%-16s", nm);
            text(70, y + 6, b, P.injury ? col::red : col::white);
            // players filling in from another position are marked as emergency depth
            bool out_of_pos = P.pos != pos;
            text(172, y + 6, pos_name(P.pos), out_of_pos ? col::orange : col::white);
            if (out_of_pos) text(196, y + 6, "EMERG", col::orange);
            else if (P.injury) text(196, y + 6, "INJ", col::red);
            ui::rating_box(254, y + 4, ovr_at(P, pos));
        }
        text_center(160, 190, "INJURED PLAYERS ARE SKIPPED AUTOMATICALLY", col::lgray, 1, false);
        text_center(160, 202, "EMERG = BACKUP FROM ANOTHER POSITION", col::orange, 1, false);
        ui::footer("\x82\x83 POSITION  ENTER CHANGE  A AUTO  TAB ROSTER");
    }
    conf.draw();
    save_tick();
}

// ======================================================================
//                              LEADERS
// ======================================================================
void scr_fr_leaders(bool enter) {
    static int cat;
    static ui::List l;
    if (!g_fr) { app::go(SC_FR_START); return; }
    Franchise& F = *g_fr;
    if (enter) { cat = 0; l.sel = l.top = 0; }
    if (ui::back()) { app::go(SC_FR_HUB); return; }
    if (ui::left()) { cat = (cat + FR_LEADER_CATS - 1) % FR_LEADER_CATS; l.sel = l.top = 0; }
    if (ui::right()) { cat = (cat + 1) % FR_LEADER_CATS; l.sel = l.top = 0; }
    uint16_t ids[25];
    int n = fr_stat_leaders(F, cat, ids, 25);
    l.set(n, 15);
    l.update();
    ui::background(1);
    char sub[24];
    snprintf(sub, sizeof sub, "SEASON %d", F.year);
    ui::header("LEAGUE LEADERS", sub);
    char b[64];
    snprintf(b, sizeof b, "\x82 %s \x83", fr_leader_category(cat));
    text_center(160, 31, b, col::gold, 1, false);
    for (int r = 0; r < l.rows && l.top + r < n; r++) {
        int i = l.top + r;
        const Player& P = F.league.players[ids[i]];
        char nm[24];
        player_name(P, nm, sizeof nm);
        int y = 44 + r * 11;
        bool mine = P.team == F.user_team;
        if (i == l.sel) fill_rect(4, y - 1, 312, 11, col::panel2);
        snprintf(b, sizeof b, "%2d %-4s %-18s %-4s %6d", i + 1, pos_name(P.pos), nm, P.team < NUM_TEAMS ? g_teams[P.team].abbr : "FA",
                 fr_leader_value(F, cat, ids[i]));
        text(8, y, b, mine ? col::yellow : col::white);
    }
    if (n == 0) text_center(160, 110, "NO STATS YET THIS SEASON", col::lgray, 1, false);
    ui::footer("\x82\x83 CATEGORY  \x80\x81 SCROLL  ESC BACK");
}

// ======================================================================
//                               TRADES
// ======================================================================
void scr_fr_trade(bool enter) {
    static int other, focus;
    static ui::List lm, lt;
    static uint16_t give[3], get[3];
    static int ng, nget;
    static char msg[64];
    static bool msg_ok;
    static ui::Confirm conf;
    if (!g_fr) { app::go(SC_FR_START); return; }
    Franchise& F = *g_fr;
    League& L = F.league;
    int ut = F.user_team;
    if (enter) {
        other = (ut + 1) % 32;
        focus = 0;
        ng = nget = 0;
        msg[0] = 0;
        lm.sel = lm.top = lt.sel = lt.top = 0;
    }
    uint16_t mine[ROSTER_MAX], theirs[ROSTER_MAX];
    int nm = 0, nt = 0;
    for (int p = 0; p < P_COUNT; p++) {
        for (int i = 0; i < L.rosters[ut].count; i++) if (L.players[L.rosters[ut].ids[i]].pos == p) mine[nm++] = L.rosters[ut].ids[i];
        for (int i = 0; i < L.rosters[other].count; i++) if (L.players[L.rosters[other].ids[i]].pos == p) theirs[nt++] = L.rosters[other].ids[i];
    }
    if (conf.open_) {
        if (conf.run() == 1) {
            if (fr_trade_execute(F, other, give, ng, get, nget)) {
                ui::toast("TRADE COMPLETE", col::green);
                ng = nget = 0;
                msg[0] = 0;
                request_save(false);
            } else ui::toast("TRADE FAILED", col::red);
        }
    } else {
        if (ui::back()) { app::go(SC_FR_HUB); return; }
        if (input::pressed(K_TAB)) focus ^= 1;
        if (ui::left() || ui::right()) {
            int d = ui::right() ? 1 : 31;
            other = (other + d) % 32;
            if (other == ut) other = (other + d) % 32;
            nget = 0;
            lt.sel = lt.top = 0;
            msg[0] = 0;
        }
        ui::List& cur = focus == 0 ? lm : lt;
        cur.set(focus == 0 ? nm : nt, 13);
        cur.update();
        if (ui::ok()) {
            uint16_t pid = focus == 0 ? mine[lm.sel] : theirs[lt.sel];
            uint16_t* arr = focus == 0 ? give : get;
            int& cnt = focus == 0 ? ng : nget;
            int at = -1;
            for (int i = 0; i < cnt; i++) if (arr[i] == pid) at = i;
            if (at >= 0) { arr[at] = arr[--cnt]; }
            else if (cnt < 3) arr[cnt++] = pid;
            else ui::toast("UP TO 3 PLAYERS EACH SIDE", col::red);
            msg[0] = 0;
        }
        if (input::pressed(K_P)) {
            msg_ok = fr_trade_accept(F, other, give, ng, get, nget, msg, sizeof msg);
            if (msg_ok) conf.open("ACCEPT THIS TRADE?");
        }
    }
    lm.set(nm, 13);
    lt.set(nt, 13);
    ui::background(1);
    char sub[40];
    snprintf(sub, sizeof sub, "WITH \x82 %s \x83", g_teams[other].abbr);
    ui::header("TRADES", sub);
    for (int side = 0; side < 2; side++) {
        int x = side == 0 ? 4 : 162;
        ui::List& li = side == 0 ? lm : lt;
        uint16_t* list = side == 0 ? mine : theirs;
        int cnt = side == 0 ? nm : nt;
        uint16_t* sel = side == 0 ? give : get;
        int nsel = side == 0 ? ng : nget;
        ui::panel(x, 30, 154, 150, focus == side ? col::gold : 0);
        team_label(x + 4, 33, side == 0 ? ut : other, col::white);
        text(x + 40, 33, side == 0 ? "YOU GIVE" : "YOU GET", col::lgray);
        for (int r = 0; r < li.rows && li.top + r < cnt; r++) {
            int i = li.top + r;
            const Player& P = L.players[list[i]];
            int y = 44 + r * 10;
            bool picked = false;
            for (int k = 0; k < nsel; k++) if (sel[k] == list[i]) picked = true;
            if (i == li.sel && focus == side) fill_rect(x + 2, y - 1, 150, 10, col::panel2);
            if (picked) fill_rect(x + 2, y - 1, 3, 9, col::gold);
            char nmb[24], b[48];
            player_name(P, nmb, sizeof nmb);
            snprintf(b, sizeof b, "%-3s %-13.13s %2d", pos_name(P.pos), nmb, P.age);
            text(x + 7, y, b, picked ? col::yellow : (P.injury ? col::red : col::white));
            char o[4];
            snprintf(o, sizeof o, "%d", P.ovr);
            text_right(x + 150, y, o, ui::rating_color(P.ovr));
        }
    }
    int vg = 0, vr = 0;
    for (int i = 0; i < ng; i++) vg += fr_trade_value(L.players[give[i]]);
    for (int i = 0; i < nget; i++) vr += fr_trade_value(L.players[get[i]]);
    char b[64];
    snprintf(b, sizeof b, "VALUE OUT %d   VALUE IN %d", vg, vr);
    text_center(160, 186, b, col::lgray, 1, false);
    if (F.phase == FP_REGULAR) {
        snprintf(b, sizeof b, "DEADLINE: AFTER WEEK %d", FR_TRADE_DEADLINE_WEEK);
        text(6, 198, b, col::lgray);
    }
    if (msg[0]) text_center(160, 208, msg, msg_ok ? col::green : col::red, 1, false);
    ui::footer("ENTER MARK  TAB SWITCH SIDE  \x82\x83 TEAM  P PROPOSE");
    conf.draw();
    save_tick();
}

// ======================================================================
//                            FREE AGENTS
// ======================================================================
void scr_fr_fa(bool enter) {
    static int filter;   // -1 all
    static ui::List l;
    static ui::Confirm conf;
    static uint16_t conf_pid;
    static uint16_t fa[MAX_PLAYERS];
    if (!g_fr) { app::go(SC_FR_START); return; }
    Franchise& F = *g_fr;
    League& L = F.league;
    int ut = F.user_team;
    if (enter) { filter = -1; l.sel = l.top = 0; }
    int n = fr_list_free_agents(F, fa, MAX_PLAYERS, filter);
    if (conf.open_) {
        if (conf.run() == 1) {
            char nm[24];
            player_name(L.players[conf_pid], nm, sizeof nm);
            if (fr_sign_free_agent(F, ut, conf_pid)) {
                char b[48];
                snprintf(b, sizeof b, "SIGNED %s", nm);
                ui::toast(b, col::green);
                fr_news(F, "SIGNED %s %s", pos_name(L.players[conf_pid].pos), nm);
                request_save(false);
            } else ui::toast("ROSTER IS FULL", col::red);
            n = fr_list_free_agents(F, fa, MAX_PLAYERS, filter);
        }
    } else {
        if (ui::back()) { app::go(SC_FR_HUB); return; }
        if (ui::left()) { filter = filter < 0 ? P_COUNT - 1 : filter - 1; l.sel = l.top = 0; n = fr_list_free_agents(F, fa, MAX_PLAYERS, filter); }
        if (ui::right()) { filter = filter >= P_COUNT - 1 ? -1 : filter + 1; l.sel = l.top = 0; n = fr_list_free_agents(F, fa, MAX_PLAYERS, filter); }
        l.set(n, 15);
        l.update();
        if (ui::ok() && n > 0) {
            if (F.phase == FP_PLAYOFFS) ui::toast("NO SIGNINGS DURING THE PLAYOFFS", col::red);
            else if (L.rosters[ut].count >= ROSTER_MAX) ui::toast("ROSTER FULL: RELEASE SOMEONE FIRST", col::red);
            else {
                conf_pid = fa[l.sel];
                char nm[24], b[64];
                player_name(L.players[conf_pid], nm, sizeof nm);
                snprintf(b, sizeof b, "SIGN %s?", nm);
                conf.open(b);
            }
        }
    }
    l.set(n, 15);
    ui::background(1);
    char sub[32];
    snprintf(sub, sizeof sub, "ROSTER %d/%d", L.rosters[ut].count, ROSTER_MAX);
    ui::header("FREE AGENTS", sub, ut);
    char b[64];
    snprintf(b, sizeof b, "\x82 %s \x83", filter < 0 ? "ALL POSITIONS" : pos_name(filter));
    text_center(160, 30, b, col::gold, 1, false);
    if (filter >= 0) {
        snprintf(b, sizeof b, "YOU HAVE %d", roster_count_pos(L, ut, filter));
        text_right(314, 30, b, col::lgray);
    }
    text(8, 41, "POS  NAME              AGE  DEV", col::lgray);
    text(290, 41, "OVR", col::lgray);
    for (int r = 0; r < l.rows && l.top + r < n; r++) {
        int i = l.top + r;
        const Player& P = L.players[fa[i]];
        int y = 52 + r * 10;
        if (i == l.sel) fill_rect(4, y - 1, 312, 10, col::panel2);
        char nm[24];
        player_name(P, nm, sizeof nm);
        snprintf(b, sizeof b, "%-4s %-17s %2d   %-9s", pos_name(P.pos), nm, P.age, dev_name(P.dev));
        text(8, y, b, col::white);
        ui::rating_box(290, y - 1, P.ovr);
    }
    if (n == 0) text_center(160, 110, "NO FREE AGENTS AT THIS POSITION", col::lgray, 1, false);
    ui::footer("ENTER SIGN  \x82\x83 POSITION  \x80\x81 SCROLL  ESC BACK");
    conf.draw();
    save_tick();
}

// ======================================================================
//                               DRAFT
// ======================================================================
void scr_fr_draft(bool enter) {
    static ui::List l;
    static ui::Confirm conf;
    static int conf_slot;
    if (!g_fr) { app::go(SC_FR_START); return; }
    Franchise& F = *g_fr;
    League& L = F.league;
    int ut = F.user_team;
    if (F.phase != FP_DRAFT) { app::go(SC_FR_HUB); return; }
    if (enter) l.sel = l.top = 0;
    // remaining prospects, best first
    int slots[FR_MAX_PROSPECTS], n = 0;
    for (int i = 0; i < F.nprospects; i++) {
        uint16_t pid = F.prospects[i];
        if (pid == 0xFFFF || pid >= L.nplayers || L.players[pid].team != TEAM_PROSPECT) continue;
        slots[n++] = i;
    }
    for (int i = 1; i < n; i++)
        for (int j = i; j > 0 && L.players[F.prospects[slots[j]]].ovr > L.players[F.prospects[slots[j - 1]]].ovr; j--) rg_swap(slots[j], slots[j - 1]);
    bool done = F.draft_pick >= FR_DRAFT_PICKS;
    int on_clock = fr_draft_current_team(F);
    if (conf.open_) {
        if (conf.run() == 1) {
            fr_draft_pick(F, conf_slot);
            fr_draft_auto_until_user(F);
            request_save(false);
        }
    } else {
        if (ui::back()) { app::go(SC_FR_HUB); return; }
        l.set(n, 14);
        l.update();
        if (!done) {
            if (on_clock == ut && ui::ok() && n > 0) {
                conf_slot = slots[l.sel];
                char nm[24], b[64];
                player_name(L.players[F.prospects[conf_slot]], nm, sizeof nm);
                snprintf(b, sizeof b, "DRAFT %s %s?", pos_name(L.players[F.prospects[conf_slot]].pos), nm);
                conf.open(b);
            }
            if (input::pressed(K_S) && on_clock != ut) fr_draft_auto_until_user(F);
            if (input::pressed(K_A)) {
                // let the CPU pick for you for the rest of the draft
                while (F.draft_pick < FR_DRAFT_PICKS) {
                    int t = fr_draft_current_team(F);
                    int c = fr_ai_draft_choice(F, t);
                    if (c < 0) { F.draft_pick = FR_DRAFT_PICKS; break; }
                    fr_draft_pick(F, c);
                }
                request_save(false);
            }
        } else if (ui::ok()) { app::go(SC_FR_HUB); return; }
    }
    l.set(n, 14);
    ui::background(1);
    char sub[40];
    if (!done) snprintf(sub, sizeof sub, "RD %d PICK %d", F.draft_pick / NUM_TEAMS + 1, F.draft_pick % NUM_TEAMS + 1);
    else snprintf(sub, sizeof sub, "COMPLETE");
    ui::header("DRAFT ROOM", sub, ut);
    // on the clock
    if (!done) {
        ui::panel(4, 30, 312, 16, on_clock == ut ? col::gold : 0);
        char b[48];
        snprintf(b, sizeof b, "ON THE CLOCK: %s %s", g_teams[on_clock].city, g_teams[on_clock].name);
        text(10, 34, b, on_clock == ut ? col::yellow : col::white);
    }
    text(8, 50, "POS  NAME          AGE DEV", col::lgray);
    char b[64];
    for (int r = 0; r < l.rows && l.top + r < n; r++) {
        int i = l.top + r;
        const Player& P = L.players[F.prospects[slots[i]]];
        int y = 61 + r * 10;
        if (i == l.sel) fill_rect(4, y - 1, 200, 10, col::panel2);
        char nm[24];
        player_name(P, nm, sizeof nm);
        snprintf(b, sizeof b, "%-4s %-14.14s %2d %s", pos_name(P.pos), nm, P.age, dev_short(P.dev));
        text(8, y, b, col::white);
        ui::rating_box(184, y - 1, P.ovr);
    }
    // recent picks
    ui::panel(208, 50, 108, 162);
    text(212, 54, "LAST PICKS", col::gold);
    for (int k = 0; k < 14 && k < F.draft_pick; k++) {
        int pk = F.draft_pick - 1 - k;
        uint16_t pid = F.draft_log[pk];
        if (pid >= L.nplayers) continue;
        const Player& P = L.players[pid];
        int t = P.team < NUM_TEAMS ? P.team : 0;
        snprintf(b, sizeof b, "%3d %-4s %s", pk + 1, g_teams[t].abbr, pos_name(P.pos));
        text(212, 65 + k * 10, b, t == ut ? col::yellow : col::white);
        char o[4];
        snprintf(o, sizeof o, "%d", P.ovr);
        text_right(312, 65 + k * 10, o, ui::rating_color(P.ovr));
    }
    if (done) ui::footer("ENTER BACK TO HUB  ESC BACK");
    else if (on_clock == ut) ui::footer("ENTER DRAFT PLAYER  A AUTO DRAFT ALL  ESC HUB");
    else ui::footer("S SIM TO MY PICK  A AUTO DRAFT ALL  ESC HUB");
    conf.draw();
    save_tick();
}

// ======================================================================
//                          FRANCHISE SETTINGS
// ======================================================================
void scr_fr_settings(bool enter) {
    enum { R_DIFF, R_QTR, R_PEN, R_FAT, R_INJ, R_AUTO, R_N };
    static ui::List l;
    if (!g_fr) { app::go(SC_FR_START); return; }
    Franchise& F = *g_fr;
    if (enter) l.set(R_N, R_N);
    l.update();
    int d = ui::right() || ui::ok() ? 1 : (ui::left() ? -1 : 0);
    if (d) {
        switch (l.sel) {
        case R_DIFF: F.difficulty = (uint8_t)((F.difficulty + d + 3) % 3); break;
        case R_QTR: F.qtr_index = (uint8_t)((F.qtr_index + d + 9) % 9); break;
        case R_PEN: F.pen_freq = (uint8_t)((F.pen_freq + d + 4) % 4); break;
        case R_FAT: F.fatigue ^= 1; break;
        case R_INJ: F.injuries ^= 1; break;
        case R_AUTO: F.autosave ^= 1; break;
        }
    }
    if (ui::back()) {
        // these also become the defaults for the next new franchise
        g_settings.fr_difficulty = F.difficulty;
        g_settings.fr_qtr_index = F.qtr_index;
        g_settings.fr_pen_freq = F.pen_freq;
        g_settings.fr_fatigue = F.fatigue;
        g_settings.fr_injuries = F.injuries;
        g_settings.fr_autosave = F.autosave;
        settings_save();
        request_save(false);
        app::go(SC_FR_HUB);
        return;
    }
    ui::background(1);
    ui::header("FRANCHISE SETTINGS", 0, F.user_team);
    static const char* pen[4] = {"OFF", "LOW", "NORMAL", "HIGH"};
    char v[24];
    for (int i = 0; i < R_N; i++) {
        const char* label = "";
        switch (i) {
        case R_DIFF: label = "DIFFICULTY"; snprintf(v, sizeof v, "%s", diff_name(F.difficulty)); break;
        case R_QTR: label = "QUARTER LENGTH"; snprintf(v, sizeof v, "%d MIN", g_qtr_minutes[rg_clamp((int)F.qtr_index, 0, 8)]); break;
        case R_PEN: label = "PENALTIES"; snprintf(v, sizeof v, "%s", pen[rg_clamp((int)F.pen_freq, 0, 3)]); break;
        case R_FAT: label = "FATIGUE"; snprintf(v, sizeof v, "%s", F.fatigue ? "ON" : "OFF"); break;
        case R_INJ: label = "INJURIES"; snprintf(v, sizeof v, "%s", F.injuries ? "ON" : "OFF"); break;
        case R_AUTO: label = "AUTOSAVE"; snprintf(v, sizeof v, "%s", F.autosave ? "ON" : "OFF"); break;
        }
        ui::menu_row(40, 44 + i * 18, 240, label, l.sel == i, true, v);
    }
    text_center(160, 166, "SEPARATE FROM PLAY NOW SETTINGS.", col::lgray, 1, false);
    text_center(160, 178, "DIFFICULTY ALSO SETS HOW HARD CPU TEAMS", col::lgray, 1, false);
    text_center(160, 188, "BARGAIN IN TRADES.", col::lgray, 1, false);
    ui::footer("\x82\x83 CHANGE  ESC SAVE & BACK");
    save_tick();
}

// ======================================================================
//                          PLAYOFF BRACKET
// ======================================================================
static void po_box(const FrPoGame& G, int x, int y, int ut) {
    ui::panel(x, y, 70, 22);
    for (int s = 0; s < 2; s++) {
        int t = s == 0 ? G.away : G.home;
        int seed = s == 0 ? G.aseed : G.hseed;
        int sc = s == 0 ? G.as : G.hs;
        int yy = y + 3 + s * 9;
        char b[8];
        snprintf(b, sizeof b, "%d", seed);
        text(x + 3, yy, b, col::lgray);
        bool won = G.played && sc > (s == 0 ? G.hs : G.as);
        team_label(x + 11, yy, t, t == ut ? col::yellow : (G.played && !won ? col::gray : col::white));
        if (G.played) {
            snprintf(b, sizeof b, "%d", sc);
            text_right(x + 67, yy, b, won ? col::white : col::gray);
        }
    }
}

void scr_fr_playoffs(bool enter) {
    (void)enter;
    if (!g_fr) { app::go(SC_FR_START); return; }
    Franchise& F = *g_fr;
    if (ui::back() || ui::ok()) { app::go(SC_FR_HUB); return; }
    ui::background(1);
    char sub[24];
    snprintf(sub, sizeof sub, "SEASON %d", F.year);
    ui::header("PLAYOFFS", sub);
    if (F.npo == 0) {
        text_center(160, 110, "THE PLAYOFF FIELD IS NOT SET YET", col::lgray, 1, false);
        ui::footer("ESC BACK");
        return;
    }
    static const int rx[4] = {4, 82, 160, 238};
    for (int r = 0; r < 4; r++) text_center(rx[r] + 35, 29, po_round_name(r), col::gold, 1, false);
    for (int c = 0; c < 2; c++) {
        int base = c == 0 ? 38 : 126;
        text(4, base - 1, conf_abbr(c), col::cyan);
        // #1 seed bye
        if (F.seeds[c][0] >= 0) {
            char b[24];
            snprintf(b, sizeof b, "BYE: 1 %s", g_teams[F.seeds[c][0]].abbr);
            text(rx[0] + 16, base - 1, b, col::lgray);
        }
        int k[3] = {0, 0, 0};
        for (int i = 0; i < F.npo; i++) {
            const FrPoGame& G = F.po[i];
            if (G.conf != c || G.round > PR_CONFERENCE) continue;
            int slot = k[G.round]++;
            int y = base + 9 + slot * 26 + (G.round == PR_DIVISIONAL ? 13 : (G.round == PR_CONFERENCE ? 26 : 0));
            po_box(G, rx[G.round], y, F.user_team);
        }
    }
    for (int i = 0; i < F.npo; i++)
        if (F.po[i].round == PR_FINAL) po_box(F.po[i], rx[3], 112, F.user_team);
    if (F.champion >= 0 && F.phase >= FP_SEASON_OVER) {
        char b[48];
        snprintf(b, sizeof b, "CHAMPIONS: %s %s", g_teams[F.champion].city, g_teams[F.champion].name);
        text_center(160, 214, b, col::gold, 1, false);
    }
    ui::footer("ESC BACK");
}
