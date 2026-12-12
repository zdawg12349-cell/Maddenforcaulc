#include "app.h"
#include "playcall.h"
#include "../platform/nspire_platform.h"
#include "../entities/stadium.h"
#include "../entities/player.h"
#include "../engine/renderer.h"
#include "../system/save.h"

using namespace gfx;

namespace app {
PerfStats perf;
bool quit;
int screen = SC_TITLE;
bool has_last_game;
GameStats last_stats;
int last_teams[2], last_score[2];

static int s_next = -1;
static bool s_enter = true;
static League* s_league;
static int s_kind, s_fr_game;
static bool s_fr_playoff;
static float s_acc;
static float s_sim_ms, s_render_ms;

League& play_league() { return *s_league; }
void request_quit() { quit = true; }
void set_quality(int q) {
    g_settings.quality = (uint8_t)rg_clamp(q, 0, 2);
    r3d::quality = g_settings.quality;
}

uint32_t static_bytes() {
    return (uint32_t)(gfx::memory_bytes() + sizeof(League) + sizeof(Match) + stadium::crowd_memory_bytes() +
                      character_memory_bytes() + sizeof(GameStats));
}

void init() {
    s_league = (League*)malloc(sizeof(League));
    if (s_league) league_generate(*s_league, 0x52473332u);   // "RG32": the default league
    set_quality(g_settings.quality);
    perf.heap_free = plat::probe_free_heap(64u << 20);
    perf.app_bytes = static_bytes();
    screen = SC_TITLE;
    s_enter = true;
}

void go(int s) { s_next = s; }

typedef void (*ScreenFn)(bool);
static const ScreenFn k_screens[SC_COUNT] = {
    scr_title, scr_main, scr_playnow, scr_teams, scr_stats, scr_settings, scr_controls, scr_memory, scr_bench,
    scr_game, scr_postgame,
    scr_fr_start, scr_fr_newteam, scr_fr_hub, scr_fr_schedule, scr_fr_standings, scr_fr_roster, scr_fr_leaders,
    scr_fr_trade, scr_fr_fa, scr_fr_draft, scr_fr_settings, scr_fr_playoffs,
};

static float s_dt;
float frame_dt() { return s_dt; }

void frame(float dt, float measured_s) {
    s_dt = dt;
    // smoothed frame statistics from the real (unclamped) frame time when known
    float ms = (measured_s >= 0 ? measured_s : dt) * 1000.0f;
    perf.frame_ms = perf.frame_ms * 0.9f + ms * 0.1f;
    perf.fps = perf.frame_ms > 0.01f ? 1000.0f / perf.frame_ms : 0;
    perf.quality = r3d::quality;
    if (s_next >= 0) {
        screen = s_next;
        s_next = -1;
        s_enter = true;
        input::clear();
    }
    bool e = s_enter;
    s_enter = false;
    k_screens[rg_clamp(screen, 0, SC_COUNT - 1)](e);
    ui::draw_toast();
    if (g_settings.show_fps && screen != SC_GAME) hud::perf(perf);
#ifdef RG_DEBUG
    if (const char* msg = rg_debug_message()) {
        fill_rect(0, 0, SCREEN_W, 10, rgb565(120, 0, 0));
        text(2, 1, msg, col::white);
    }
#endif
}

void sim_measured(float dt) {
    uint32_t t0 = plat::micros();
    s_acc += dt;
    if (s_acc > SIM_DT * 4) s_acc = SIM_DT * 4;   // never spiral: drop time on very slow frames
    bool first = true;
    while (s_acc >= SIM_DT) {
        g_match.input_fresh = first;
        g_match.update(SIM_DT);
        first = false;
        s_acc -= SIM_DT;
    }
    stadium::update(dt);
    float ms = (plat::micros() - t0) / 1000.0f;
    s_sim_ms = s_sim_ms * 0.9f + ms * 0.1f;
    perf.sim_ms = s_sim_ms;
}

void render_match() {
    uint32_t t0 = plat::micros();
    g_match.render();
    float ms = (plat::micros() - t0) / 1000.0f;
    s_render_ms = s_render_ms * 0.9f + ms * 0.1f;
    perf.render_ms = s_render_ms;
}

void start_game(const MatchSetup& s, int kind, int fr_game, bool playoff_game) {
    s_kind = kind;
    s_fr_game = fr_game;
    s_fr_playoff = playoff_game;
    StadiumStyle st;
    memset(&st, 0, sizeof st);
    const TeamInfo& h = g_teams[s.team[0]];
    const TeamInfo& a = g_teams[s.team[1]];
    st.home_primary = h.primary;
    st.home_secondary = h.secondary;
    st.away_primary = a.primary;
    st.away_secondary = a.secondary;
    snprintf(st.home_name, sizeof st.home_name, "%s", h.name);
    st.home_logo = h.emblem;
    stadium::init(st, s.seed);
    g_match.start(s);
    s_acc = 0;
    go(SC_GAME);
}

int game_kind() { return s_kind; }
int fr_game() { return s_fr_game; }
bool fr_playoff() { return s_fr_playoff; }
}   // namespace app

// ======================================================================
//                               IN-GAME
// ======================================================================
static PlayCallUI s_pc;
static bool s_pc_open, s_pc_audible;
static bool s_paused;
static ui::List s_pause_list;
static int s_pause_view;           // 0 menu, 1 controls
static int s_ctrl_page;
static bool s_sim_end;
static ui::Confirm s_confirm;

static const char* cam_name(int c) {
    static const char* n[] = {"BROADCAST", "QB", "RUNNING", "DEFENSE", "FIELD GOAL", "OVERVIEW", "SIDELINE"};
    return n[rg_clamp(c, 0, 6)];
}

enum { PI_RESUME, PI_CAMERA, PI_ART, PI_HINTS, PI_FPS, PI_QUALITY, PI_CONTROLS, PI_SIMEND, PI_QUIT, PI_COUNT };

static void game_finished() {
    Match& m = g_match;
    app::has_last_game = true;
    app::last_stats = m.stats;
    for (int t = 0; t < 2; t++) {
        app::last_teams[t] = m.cfg.team[t];
        app::last_score[t] = m.gs.score[t];
    }
    if (app::game_kind() == GK_FRANCHISE) franchise_after_game(m);
    app::go(app::game_kind() == GK_DEMO ? SC_TITLE : SC_POSTGAME);
}

// key hints over the match view: the strip below the 3D view still holds the
// scoreboard, which the footer only partly covers
static void game_footer(const char* hint) {
    fill_rect(0, MATCH_VIEW_H, SCREEN_W, SCREEN_H - MATCH_VIEW_H, rgb565(8, 10, 20));
    ui::footer(hint);
}

static void draw_pause() {
    Match& m = g_match;
    darken_rect(0, 0, SCREEN_W, SCREEN_H);
    if (s_pause_view == 1) {
        ui::panel(6, 6, SCREEN_W - 12, SCREEN_H - 26, col::gold);
        text_center(160, 12, controls_page_title(s_ctrl_page), col::gold, 1, false);
        draw_controls_page(s_ctrl_page, 28);
        game_footer("\x82\x83 PAGE  ESC BACK");
        return;
    }
    ui::panel(70, 26, 180, 182, col::gold);
    text_center(160, 32, "PAUSED", col::gold, 2);
    char sc[40];
    snprintf(sc, sizeof sc, "%s %d - %s %d", g_teams[m.cfg.team[1]].abbr, m.gs.score[1], g_teams[m.cfg.team[0]].abbr, m.gs.score[0]);
    text_center(160, 50, sc, col::white, 1, false);
    bool fr = app::game_kind() == GK_FRANCHISE;
    for (int i = 0; i < PI_COUNT; i++) {
        const char* label = "";
        char val[24] = "";
        switch (i) {
        case PI_RESUME: label = "RESUME"; break;
        case PI_CAMERA: label = "CAMERA"; snprintf(val, sizeof val, "%s", cam_name(m.cam_mode)); break;
        case PI_ART: label = "PLAY ART"; snprintf(val, sizeof val, "%s", m.show_play_art ? "ON" : "OFF"); break;
        case PI_HINTS: label = "CONTROL HINTS"; snprintf(val, sizeof val, "%s", g_settings.hints ? "ON" : "OFF"); break;
        case PI_FPS: label = "PERFORMANCE"; snprintf(val, sizeof val, "%s", g_settings.show_fps ? "ON" : "OFF"); break;
        case PI_QUALITY: label = "QUALITY"; snprintf(val, sizeof val, "%s", g_settings.quality == 2 ? "HIGH" : (g_settings.quality ? "MEDIUM" : "LOW")); break;
        case PI_CONTROLS: label = "CONTROLS"; break;
        case PI_SIMEND: label = "SIM TO END"; break;
        case PI_QUIT: label = fr ? "SIM & EXIT" : "QUIT GAME"; break;
        }
        ui::menu_row(78, 62 + i * 16, 164, label, s_pause_list.sel == i, true, val[0] ? val : 0);
    }
    game_footer("ENTER SELECT  \x82\x83 CHANGE  ESC RESUME");
    s_confirm.draw();
}

static void update_pause() {
    Match& m = g_match;
    if (s_confirm.open_) {
        int r = s_confirm.run();
        if (r == 1) {
            if (app::game_kind() == GK_FRANCHISE) { s_sim_end = true; s_paused = false; }
            else { s_paused = false; app::go(SC_MAIN); }
        }
        return;
    }
    if (s_pause_view == 1) {
        if (ui::left()) s_ctrl_page = (s_ctrl_page + controls_pages() - 1) % controls_pages();
        if (ui::right()) s_ctrl_page = (s_ctrl_page + 1) % controls_pages();
        if (ui::back() || ui::ok()) s_pause_view = 0;
        return;
    }
    s_pause_list.update();
    if (ui::back()) { s_paused = false; return; }
    int d = ui::right() ? 1 : (ui::left() ? -1 : 0);
    bool act = ui::ok() || d != 0;
    if (!act) return;
    if (d == 0) d = 1;
    switch (s_pause_list.sel) {
    case PI_RESUME: if (ui::ok()) s_paused = false; break;
    case PI_CAMERA:
        m.cam_mode = (m.cam_mode + d + 7) % 7;
        if (m.cam_mode == CAM_KICK) m.cam_mode = (m.cam_mode + d + 7) % 7;   // kick view is automatic
        g_settings.camera = (uint8_t)m.cam_mode;
        break;
    case PI_ART: m.show_play_art = !m.show_play_art; g_settings.play_art = m.show_play_art; break;
    case PI_HINTS: g_settings.hints ^= 1; break;
    case PI_FPS: g_settings.show_fps ^= 1; break;
    case PI_QUALITY: app::set_quality((g_settings.quality + d + 3) % 3); break;
    case PI_CONTROLS: if (ui::ok()) { s_pause_view = 1; s_ctrl_page = 0; } break;
    case PI_SIMEND: if (ui::ok()) { s_sim_end = true; s_paused = false; } break;
    case PI_QUIT:
        if (ui::ok()) s_confirm.open(app::game_kind() == GK_FRANCHISE ? "SIM THE REST OF THE GAME?" : "QUIT THIS GAME?");
        break;
    }
}

static void sim_to_end_frame() {
    Match& m = g_match;
    m.auto_play_all(true);
    uint32_t t0 = plat::micros();
    // as many simulation steps as fit in ~60 ms per frame
    for (int k = 0; k < 2000 && !m.over(); k++) {
        m.input_fresh = false;
        m.update(SIM_DT);
        if ((k & 63) == 63 && plat::micros() - t0 > 60000) break;
    }
    ui::background(0);
    ui::header("SIMULATING", 0);
    char b[48], c[12];
    snprintf(b, sizeof b, "%s %d   %s %d", g_teams[m.cfg.team[1]].abbr, m.gs.score[1], g_teams[m.cfg.team[0]].abbr, m.gs.score[0]);
    text_center(160, 90, b, col::white, 2);
    clock_str(m.gs.clock, c, sizeof c);
    snprintf(b, sizeof b, "%s QTR  %s", quarter_str(m.gs.quarter), c);
    text_center(160, 116, b, col::yellow, 1);
    int q = rg_clamp((int)m.gs.quarter, 1, 4);
    float prog = ((q - 1) + (1.0f - m.gs.clock / rg_max(1.0f, (float)m.gs.qtr_len))) / 4.0f;
    ui::panel(60, 134, 200, 12);
    fill_rect(62, 136, (int)(196 * rg_clamp(prog, 0.0f, 1.0f)), 8, col::gold);
    if (m.over()) game_finished();
}

void scr_game(bool enter) {
    Match& m = g_match;
    if (enter) {
        s_pc_open = s_pc_audible = false;
        s_paused = false;
        s_sim_end = false;
        s_pause_view = 0;
        s_pause_list.set(PI_COUNT, PI_COUNT);
        s_pause_list.sel = 0;
        m.show_play_art = g_settings.play_art != 0;
    }
    bool demo = app::game_kind() == GK_DEMO;
    if (demo && (input::pressed(K_ENTER) || input::pressed(K_ESC) || input::pressed(K_CLICK))) {
        app::go(SC_TITLE);
        return;
    }
    if (s_sim_end) { sim_to_end_frame(); return; }
    if (m.over()) { game_finished(); return; }

    if (s_paused) {
        update_pause();
        app::render_match();
        hud::scoreboard(m);
        if (s_paused) draw_pause();
        return;
    }
    // ESC pauses (except while an audible / two-point sub-menu can use it to go back)
    bool esc_for_menu = s_pc_open && (s_pc.audible || s_pc.two_point);
    if (!demo && ui::back() && !esc_for_menu) {
        s_paused = true;
        s_pause_list.sel = 0;
        s_pause_view = 0;
        input::clear();
        app::render_match();
        draw_pause();
        return;
    }
    if (!demo && input::pressed(K_C) && !s_pc_open) {
        m.cam_mode = (m.cam_mode + 1) % 7;
        if (m.cam_mode == CAM_KICK) m.cam_mode++;
        g_settings.camera = (uint8_t)m.cam_mode;
        ui::toast(cam_name(m.cam_mode), col::white);
    }
    // play calling
    bool freeze = false;
    if (!demo) {
        if (s_pc_open && s_pc_audible) {
            if (m.phase != MP_PRESNAP) s_pc_open = false;
            else {
                int r = s_pc.update(m);
                if (r != 0) s_pc_open = false;
                freeze = true;          // the clock stops while choosing an audible
            }
        } else if (m.needs_user_call()) {
            if (!s_pc_open) {
                s_pc.open(m, m.user_side_call(), false, g_settings.rec_numbering);
                s_pc_open = true;
                s_pc_audible = false;
            } else if (s_pc.side != m.user_side_call()) {
                s_pc.open(m, m.user_side_call(), false, g_settings.rec_numbering);
            }
            int r = s_pc.update(m);
            if (r != 0) s_pc_open = false;
        } else {
            if (s_pc_open && !s_pc_audible) s_pc_open = false;
            if (input::pressed(K_MENU) && m.can_audible()) {
                s_pc.open(m, m.cfg.user_team == m.off_team ? 0 : 1, true, g_settings.rec_numbering);
                s_pc_open = true;
                s_pc_audible = true;
                freeze = true;
            }
        }
    }
    if (!freeze) app::sim_measured(app::frame_dt());
    app::render_match();
    if (s_pc_open) s_pc.draw(m);
    else hud::draw(m, g_settings.hints && !demo);
    if (demo) {
        float a = 0.5f + 0.5f * sinf(ui::now() * 4.0f);
        tint_rect(80, 4, 160, 14, rgb565(0, 0, 0), 160);
        text_center(160, 7, "DEMO - PRESS ENTER", c565_mix(col::gold, col::white, (int)(a * 256)), 1, false);
    }
    if (g_settings.show_fps) hud::perf(app::perf);
}

// ======================================================================
//                               POSTGAME
// ======================================================================
// the team's leader in a category; a player needs at least one attempt to qualify,
// so a rusher with negative yards still shows up when nobody gained any
static const PlayerStats* best_line(const GameStats& st, int t, int what, int* pid) {
    const PlayerStats* best = 0;
    int bv = 0;
    for (int i = 0; i < st.n[t]; i++) {
        const PlayerStats& p = st.ps[t][i];
        bool has;
        int v;
        switch (what) {
        case 0: has = p.pass_att > 0; v = p.pass_att * 4 + p.pass_yds; break;
        case 1: has = p.rush_att > 0; v = p.rush_yds * 4 + p.rush_att; break;
        case 2: has = p.rec > 0; v = p.rec_yds * 4 + p.rec; break;
        default: has = p.tackles + p.sacks + p.ints > 0; v = p.tackles * 3 + p.sacks * 8 + p.ints * 10; break;
        }
        if (has && (!best || v > bv)) { bv = v; best = &p; *pid = st.pid[t][i]; }
    }
    return best;
}

void draw_box_score(const GameStats& st, const int teams[2], const int score[2], int y0, int page, const League& L) {
    // team header row: away left, home right
    for (int s = 0; s < 2; s++) {
        int t = s == 0 ? 1 : 0;
        int x = s == 0 ? 8 : 168;
        ui::team_strip(teams[t], x, y0, 144, 26);
        text_shadow(x + 32, y0 + 4, g_teams[teams[t]].name, col::white);
        char b[8];
        snprintf(b, sizeof b, "%d", score[t]);
        text_right(x + 140, y0 + 6, b, col::white, 2);
    }
    int y = y0 + 32;
    // a solid panel keeps the table readable over the animated backdrop
    ui::panel(page == 0 ? 40 : 4, y - 4, page == 0 ? 240 : 312, page == 0 ? 158 : 4 * 31 + 4);
    if (page == 0) {
        const TeamGameStats& H = st.t[0];
        const TeamGameStats& A = st.t[1];
        char a[24], h[24];
        // quarter scores
        text(110, y, "1  2  3  4  OT", col::lgray);
        y += 9;
        for (int s = 0; s < 2; s++) {
            int t = s == 0 ? 1 : 0;
            text(70, y, g_teams[teams[t]].abbr, col::white);
            for (int q = 0; q < 5; q++) {
                snprintf(a, sizeof a, "%d", st.t[t].score_q[q]);
                text(110 + q * 18, y, a, col::white);
            }
            y += 9;
        }
        y += 3;
        struct Row { const char* name; int av, hv; const char* fmt; };
        Row rows[] = {
            {"FIRST DOWNS", A.first_downs, H.first_downs, 0},
            {"TOTAL YARDS", A.total_yds, H.total_yds, 0},
            {"PASSING", A.pass_yds, H.pass_yds, 0},
            {"RUSHING", A.rush_yds, H.rush_yds, 0},
            {"TURNOVERS", A.turnovers, H.turnovers, 0},
            {"SACKS ALLOWED", A.sacks_allowed, H.sacks_allowed, 0},
            {"PENALTIES", A.penalties, H.penalties, 0},
        };
        for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
            snprintf(a, sizeof a, "%d", rows[i].av);
            snprintf(h, sizeof h, "%d", rows[i].hv);
            text(60, y, a, col::white);
            text_center(160, y, rows[i].name, col::lgray, 1, false);
            text_right(260, y, h, col::white);
            y += 10;
        }
        snprintf(a, sizeof a, "%d/%d", A.pass_cmp, A.pass_att);
        snprintf(h, sizeof h, "%d/%d", H.pass_cmp, H.pass_att);
        text(60, y, a, col::white); text_center(160, y, "COMP/ATT", col::lgray, 1, false); text_right(260, y, h, col::white); y += 10;
        snprintf(a, sizeof a, "%d/%d", A.third_conv, A.third_att);
        snprintf(h, sizeof h, "%d/%d", H.third_conv, H.third_att);
        text(60, y, a, col::white); text_center(160, y, "3RD DOWNS", col::lgray, 1, false); text_right(260, y, h, col::white); y += 10;
        snprintf(a, sizeof a, "%d:%02d", A.top_s / 60, A.top_s % 60);
        snprintf(h, sizeof h, "%d:%02d", H.top_s / 60, H.top_s % 60);
        text(60, y, a, col::white); text_center(160, y, "POSSESSION", col::lgray, 1, false); text_right(260, y, h, col::white);
        return;
    }
    // player leaders, two columns (away | home)
    static const char* cat[4] = {"PASSING", "RUSHING", "RECEIVING", "DEFENSE"};
    for (int c = 0; c < 4; c++) {
        text_center(160, y, cat[c], col::gold, 1, false);
        y += 9;
        for (int s = 0; s < 2; s++) {
            int t = s == 0 ? 1 : 0;
            int x = s == 0 ? 8 : 168;
            int pid = -1;
            const PlayerStats* p = best_line(st, t, c, &pid);
            char nm[24] = "-", ln[64] = "";
            if (p && pid >= 0 && pid < L.nplayers) {
                player_name(L.players[pid], nm, sizeof nm);
                if (c == 0) snprintf(ln, sizeof ln, "%d/%d %dYD %dTD %dINT", p->pass_cmp, p->pass_att, p->pass_yds, p->pass_td, p->pass_int);
                else if (c == 1) snprintf(ln, sizeof ln, "%d CAR %dYD %dTD", p->rush_att, p->rush_yds, p->rush_td);
                else if (c == 2) snprintf(ln, sizeof ln, "%d REC %dYD %dTD", p->rec, p->rec_yds, p->rec_td);
                else snprintf(ln, sizeof ln, "%d TKL %d SCK %d INT", p->tackles, p->sacks, p->ints);
            }
            text(x, y, nm, col::white);
            text(x, y + 9, ln, col::lgray);
        }
        y += 22;
    }
}

void scr_postgame(bool enter) {
    static int page;
    if (enter) page = 0;
    if (ui::left() || ui::right()) page ^= 1;
    ui::background(0);
    int w = app::last_score[0] > app::last_score[1] ? 0 : (app::last_score[1] > app::last_score[0] ? 1 : -1);
    char t[40];
    if (w >= 0) snprintf(t, sizeof t, "FINAL - %s WIN", g_teams[app::last_teams[w]].abbr);
    else snprintf(t, sizeof t, "FINAL - TIE");
    ui::header(t, page == 0 ? "TEAM STATS 1/2" : "LEADERS 2/2", w >= 0 ? app::last_teams[w] : -1);
    const League& L = app::game_kind() == GK_FRANCHISE && g_fr ? g_fr->league : app::play_league();
    draw_box_score(app::last_stats, app::last_teams, app::last_score, 32, page, L);
    ui::footer("ENTER CONTINUE  \x82\x83 PAGE");
    if (ui::ok() || ui::back()) app::go(app::game_kind() == GK_FRANCHISE ? SC_FR_HUB : SC_MAIN);
}
