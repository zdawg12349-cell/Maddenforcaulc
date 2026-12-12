// Front-end screens: title (3D stadium fly-over), main menu, PLAY NOW setup,
// TEAMS browser (3D uniform preview), STATISTICS, SETTINGS, CONTROLS, memory
// report and the benchmark.
#include "app.h"
#include "../platform/nspire_platform.h"
#include "../entities/stadium.h"
#include "../entities/player.h"
#include "../engine/renderer.h"
#include "../animation/animation.h"
#include "../system/save.h"

using namespace gfx;

// ======================================================================
//                        3D MENU BACKDROPS
// ======================================================================
static Camera s_cam;
static int s_scene_home = -1, s_scene_away = -1;
static Uniform s_scene_uni[2];

static void scene_setup(int home, int away) {
    if (home == s_scene_home && away == s_scene_away) return;
    s_scene_home = home;
    s_scene_away = away;
    StadiumStyle st;
    memset(&st, 0, sizeof st);
    st.home_primary = g_teams[home].primary;
    st.home_secondary = g_teams[home].secondary;
    st.away_primary = g_teams[away].primary;
    st.away_secondary = g_teams[away].secondary;
    snprintf(st.home_name, sizeof st.home_name, "%s", g_teams[home].name);
    st.home_logo = g_teams[home].emblem;
    stadium::init(st, 1234u + home);
    stadium::set_excitement(0.6f);
    team_uniform(home, UNI_HOME, s_scene_uni[0]);
    team_uniform(away, resolve_uniform_clash(home, UNI_HOME, away, UNI_AWAY), s_scene_uni[1]);
}

static void idle_pose(Pose& p, float t, float vary) {
    AnimParams a;
    memset(&a, 0, sizeof a);
    a.phase = t * 2.0f + vary * 6.0f;
    a.vary = vary;
    anim_eval(A_IDLE, a, p);
}

// Slow orbit over the field with the two teams lined up at midfield.
static void stadium_scene(float t) {
    float a = t * 0.11f;
    s_cam.fov_deg = 62;
    s_cam.eye = Vec3f(50 + cosf(a) * 62, FIELD_W * 0.5f + sinf(a) * 48, 15 + 5 * sinf(t * 0.23f));
    s_cam.target = Vec3f(50 + cosf(a + 1.7f) * 6, FIELD_W * 0.5f, 1.5f);
    r3d::begin(s_cam, SCREEN_H);
    stadium::draw_sky_ground();
    stadium::draw_field(-100, -100, false);
    stadium::draw_structures(0, 0, g_teams[s_scene_home].abbr, g_teams[s_scene_away].abbr);
    stadium::draw_crowd();
    static const int bodies[6] = {BT_QB, BT_WR, BT_OL, BT_DL, BT_LB, BT_DB};
    for (int side = 0; side < 2; side++)
        for (int k = 0; k < 6; k++) {
            CharacterVisual v = CharacterVisual();   // value-initialised (all zero)
            v.x = side == 0 ? 47.5f : 52.5f;
            v.y = FIELD_W * 0.5f - 8.75f + k * 3.5f;
            v.facing = side == 0 ? 0.0f : RG_PI;
            idle_pose(v.pose, t, (k * 7 + side * 3) % 10 / 10.0f);
            v.body = (BodyType)bodies[(k + side * 3) % 6];
            v.uni = &s_scene_uni[side];
            v.skin_tone = (uint8_t)((k + side) & 3);
            draw_character(v);
        }
    stadium::update(app::frame_dt());
}

// One player model on a plain backdrop (TEAMS / roster screens).
static void model_viewer(int team, int kind, int body, float t, int number_seed) {
    (void)number_seed;
    Uniform u;
    team_uniform(team, kind, u);
    gradient_v(0, 0, SCREEN_W, SCREEN_H, rgb565(8, 12, 30), c565_scale(g_teams[team].primary, 90));
    clear_depth();
    float a = t * 0.8f;
    s_cam.fov_deg = 40;
    // the model stands at the origin; the camera aims to its left (side points to
    // screen-left) so the model appears on the right, clear of the text column
    s_cam.eye = Vec3f(cosf(a) * 7.0f, sinf(a) * 7.0f, 1.5f);
    Vec3f dirv = Vec3f(-cosf(a), -sinf(a), 0);
    Vec3f side = Vec3f(-dirv.y, dirv.x, 0);
    s_cam.target = Vec3f(side.x * 2.0f, side.y * 2.0f, 0.95f);
    r3d::begin(s_cam, SCREEN_H);
    r3d::ground_ellipse(0, 0, 1.4f, 1.4f, rgb565(30, 40, 70), 20);
    CharacterVisual v = CharacterVisual();
    v.facing = 0;
    idle_pose(v.pose, t, 0.3f);
    v.body = (BodyType)body;
    v.uni = &u;
    v.skin_tone = 1;
    draw_character(v);
}

// ======================================================================
//                               TITLE
// ======================================================================
void scr_title(bool enter) {
    static float idle;
    if (enter) idle = 0;
    scene_setup(rg_clamp((int)g_settings.home_team, 0, 31), rg_clamp((int)g_settings.away_team, 0, 31));
    stadium_scene(ui::now());
    idle += app::frame_dt();
    // logo
    tint_rect(0, 18, SCREEN_W, 74, rgb565(0, 0, 0), 150);
    hline(0, SCREEN_W - 1, 18, col::gold);
    hline(0, SCREEN_W - 1, 91, col::gold);
    text_center(160, 24, "R E T R O", col::gold, 2);
    text_shadow(28, 44, "GRIDIRON", col::white, 4, rgb565(140, 20, 20));
    fill_rect(232, 42, 62, 34, col::gold);
    rect(232, 42, 62, 34, col::white);
    text(240, 46, "32", rgb565(120, 10, 10), 4);
    // menu prompt
    if (((int)(ui::now() * 2.0f)) & 1) {
        tint_rect(90, 176, 140, 16, rgb565(0, 0, 0), 170);
        text_center(160, 180, "PRESS ENTER", col::white, 1, false);
    }
#ifdef RG_DEBUG
    text(4, SCREEN_H - 9, "V" RG_VERSION_STR " DEBUG BUILD", col::red);
#else
    text(4, SCREEN_H - 9, "V" RG_VERSION_STR, col::lgray);
#endif
    text_right(SCREEN_W - 4, SCREEN_H - 9, "TI-NSPIRE CX II", col::lgray);
    if (ui::ok()) app::go(SC_MAIN);
    if (ui::back()) app::request_quit();
    if (input::any_pressed()) idle = 0;
    if (idle > 30.0f) {
        // attract mode: a CPU vs CPU exhibition
        MatchSetup s;
        memset(&s, 0, sizeof s);
        Rng r(plat::micros() | 1);
        s.league = &app::play_league();
        s.team[0] = r.range(0, 31);
        do s.team[1] = r.range(0, 31); while (s.team[1] == s.team[0]);
        s.uni[0] = UNI_HOME;
        s.uni[1] = resolve_uniform_clash(s.team[0], UNI_HOME, s.team[1], UNI_AWAY);
        s.difficulty = 1;
        s.qtr_len_s = 60;
        s.pen_freq = 2;
        s.user_team = -1;
        s.fatigue = true;
        s.seed = r.next();
        s.camera = CAM_BROADCAST;
        app::start_game(s, GK_DEMO, -1, false);
        g_match.auto_play_all(true);
    }
}

// ======================================================================
//                             MAIN MENU
// ======================================================================
void scr_main(bool enter) {
    static ui::List l;
    static ui::Confirm quit;
    enum { M_PLAY, M_FR, M_TEAMS, M_STATS, M_SET, M_CTRL, M_QUIT, M_N };
    static const char* items[M_N] = {"PLAY NOW", "FRANCHISE", "TEAMS", "STATISTICS", "SETTINGS", "CONTROLS", "QUIT"};
    static const char* desc[M_N] = {"PICK TWO TEAMS AND PLAY A SINGLE GAME", "RUN A TEAM: 17 GAMES, PLAYOFFS, DRAFT, TRADES",
                                    "BROWSE ALL 32 TEAMS, STYLES, RATINGS, UNIFORMS", "BOX SCORES, TEAM RANKINGS, LEAGUE LEADERS",
                                    "GAME, DISPLAY AND PERFORMANCE OPTIONS", "EVERY CX II KEY AND WHAT IT DOES",
                                    "SAVE SETTINGS AND EXIT"};
    if (enter) l.set(M_N, M_N);
    scene_setup(rg_clamp((int)g_settings.home_team, 0, 31), rg_clamp((int)g_settings.away_team, 0, 31));
    stadium_scene(ui::now());
    if (quit.open_) {
        int r = quit.run();
        if (r == 1) app::request_quit();
    } else {
        l.update();
        if (ui::back()) quit.open("QUIT RETRO GRIDIRON 32?");
        if (ui::ok()) {
            switch (l.sel) {
            case M_PLAY: app::go(SC_PLAYNOW); break;
            case M_FR: app::go(SC_FR_START); break;
            case M_TEAMS: app::go(SC_TEAMS); break;
            case M_STATS: app::go(SC_STATS); break;
            case M_SET: app::go(SC_SETTINGS); break;
            case M_CTRL: app::go(SC_CONTROLS); break;
            case M_QUIT: quit.open("QUIT RETRO GRIDIRON 32?"); break;
            }
        }
    }
    // logo strip
    tint_rect(0, 0, SCREEN_W, 30, rgb565(0, 0, 0), 170);
    text_shadow(10, 8, "RETRO GRIDIRON", col::white, 2, rgb565(140, 20, 20));
    fill_rect(184, 6, 28, 18, col::gold);
    text(188, 8, "32", rgb565(120, 10, 10), 2);
    hline(0, SCREEN_W - 1, 30, col::gold);
    ui::panel(14, 44, 150, M_N * 18 + 10, col::gold);
    for (int i = 0; i < M_N; i++) ui::menu_row(19, 49 + i * 18, 140, items[i], l.sel == i);
    tint_rect(0, 196, SCREEN_W, 30, rgb565(0, 0, 0), 180);
    text_center(160, 207, desc[l.sel], col::yellow, 1, false);
    ui::footer("ENTER SELECT  \x80\x81 MOVE  ESC QUIT");
    quit.draw();
}

// ======================================================================
//                              PLAY NOW
// ======================================================================
static const char* diff_name(int d) { static const char* n[3] = {"EASY", "NORMAL", "HARD"}; return n[rg_clamp(d, 0, 2)]; }
static const char* pen_name(int p) { static const char* n[4] = {"OFF", "LOW", "NORMAL", "HIGH"}; return n[rg_clamp(p, 0, 3)]; }
static const char* onoff(int v) { return v ? "ON" : "OFF"; }

static void mini_uniform(int x, int y, int team, int kind) {
    Uniform u;
    team_uniform(team, kind, u);
    fill_circle(x + 7, y + 5, 5, u.c[U_HELMET]);
    fill_rect(x + 9, y + 5, 4, 2, u.c[U_MASK]);
    fill_rect(x + 1, y + 10, 13, 11, u.c[U_JERSEY]);
    fill_rect(x + 1, y + 19, 13, 2, u.c[U_TRIM]);
    text(x + 5, y + 12, "8", u.c[U_NUMBER]);
    fill_rect(x + 3, y + 21, 9, 6, u.c[U_PANTS]);
    fill_rect(x + 3, y + 27, 3, 3, u.c[U_SOCKS]);
    fill_rect(x + 9, y + 27, 3, 3, u.c[U_SOCKS]);
}

static void team_card(int x, int y, int team, int kind, const char* label, const League& L) {
    const TeamInfo& t = g_teams[team];
    ui::panel(x, y, 150, 72);
    ui::team_strip(team, x + 1, y + 1, 148, 24);
    text_shadow(x + 30, y + 4, t.city, col::white);
    text_shadow(x + 30, y + 14, t.name, col::yellow);
    text_right(x + 146, y + 4, label, col::lgray);
    char b[32];
    snprintf(b, sizeof b, "OVR %d", team_ovr(L, team));
    text(x + 5, y + 30, b, ui::rating_color(team_ovr(L, team)));
    snprintf(b, sizeof b, "OFF %d  DEF %d", team_off_rating(L, team), team_def_rating(L, team));
    text(x + 5, y + 40, b, col::lgray);
    text(x + 5, y + 50, off_style_name(t.off_style), col::cyan);
    text(x + 5, y + 60, def_style_name(t.def_style), col::orange);
    mini_uniform(x + 128, y + 32, team, kind);
}

void scr_playnow(bool enter) {
    enum { R_AWAY, R_HOME, R_SIDE, R_AWAY_UNI, R_HOME_UNI, R_DIFF, R_QTR, R_PEN, R_FAT, R_INJ, R_QUICK, R_START, R_N };
    static ui::List l;
    Settings& S = g_settings;
    League& L = app::play_league();
    if (enter) { l.set(R_N, R_N); l.sel = R_START; }
    l.update();
    int d = ui::right() ? 1 : (ui::left() ? -1 : 0);
    if (d) {
        switch (l.sel) {
        case R_AWAY: S.away_team = (uint8_t)((S.away_team + d + 32) % 32); if (S.away_team == S.home_team) S.away_team = (uint8_t)((S.away_team + d + 32) % 32); break;
        case R_HOME: S.home_team = (uint8_t)((S.home_team + d + 32) % 32); if (S.away_team == S.home_team) S.home_team = (uint8_t)((S.home_team + d + 32) % 32); break;
        case R_SIDE: S.user_side = (uint8_t)((S.user_side + d + 3) % 3); break;
        case R_AWAY_UNI: S.away_uni = (uint8_t)((S.away_uni + d + 3) % 3); break;
        case R_HOME_UNI: S.home_uni = (uint8_t)((S.home_uni + d + 3) % 3); break;
        case R_DIFF: S.difficulty = (uint8_t)((S.difficulty + d + 3) % 3); break;
        case R_QTR: S.qtr_index = (uint8_t)((S.qtr_index + d + 9) % 9); break;
        case R_PEN: S.pen_freq = (uint8_t)((S.pen_freq + d + 4) % 4); break;
        case R_FAT: S.fatigue ^= 1; break;
        case R_INJ: S.injuries ^= 1; break;
        }
    }
    if (ui::back()) { settings_save(); app::go(SC_MAIN); }
    bool start = ui::ok() && (l.sel == R_START || l.sel == R_QUICK);
    if (ui::ok() && l.sel == R_QUICK) {
        Rng r(plat::micros() | 1);
        S.home_team = (uint8_t)r.range(0, 31);
        do S.away_team = (uint8_t)r.range(0, 31); while (S.away_team == S.home_team);
        S.home_uni = UNI_HOME;
        S.away_uni = UNI_AWAY;
        S.user_side = (uint8_t)r.range(0, 1);
    }
    int away_kind = resolve_uniform_clash(S.home_team, S.home_uni, S.away_team, S.away_uni);
    if (start) {
        settings_save();
        MatchSetup s;
        memset(&s, 0, sizeof s);
        s.league = &L;
        s.team[0] = S.home_team;
        s.team[1] = S.away_team;
        s.uni[0] = S.home_uni;
        s.uni[1] = away_kind;
        s.difficulty = S.difficulty;
        s.qtr_len_s = qtr_seconds(S.qtr_index);
        s.pen_freq = S.pen_freq;
        s.user_team = S.user_side == 2 ? -1 : S.user_side;
        s.fatigue = S.fatigue != 0;
        s.injuries = S.injuries != 0;
        s.seed = plat::micros() * 2654435761u + 1;
        s.rec_numbering = S.rec_numbering;
        s.camera = S.camera;
        s.sub_threshold = S.sub_threshold / 100.0f;
        for (int t = 0; t < NUM_TEAMS; t++) roster_sort_depth(L, t);
        app::start_game(s, GK_PLAYNOW, -1, false);
        return;
    }
    ui::background(0);
    ui::header("PLAY NOW", "EXHIBITION");
    team_card(6, 32, S.away_team, away_kind, "AWAY", L);
    team_card(164, 32, S.home_team, S.home_uni, "HOME", L);
    text_center(160, 62, "@", col::white, 2);
    char v[24];
    const int y0 = 108;
    for (int i = 0; i < R_N; i++) {
        const char* label = "";
        v[0] = 0;
        switch (i) {
        case R_AWAY: label = "AWAY TEAM"; snprintf(v, sizeof v, "%s", g_teams[S.away_team].abbr); break;
        case R_HOME: label = "HOME TEAM"; snprintf(v, sizeof v, "%s", g_teams[S.home_team].abbr); break;
        case R_SIDE: label = "YOU CONTROL"; snprintf(v, sizeof v, "%s", S.user_side == 2 ? "CPU VS CPU" : g_teams[S.user_side == 0 ? S.home_team : S.away_team].abbr); break;
        case R_AWAY_UNI: label = "AWAY UNIFORM"; snprintf(v, sizeof v, "%s%s", uniform_kind_name(S.away_uni), away_kind != S.away_uni ? "*" : ""); break;
        case R_HOME_UNI: label = "HOME UNIFORM"; snprintf(v, sizeof v, "%s", uniform_kind_name(S.home_uni)); break;
        case R_DIFF: label = "DIFFICULTY"; snprintf(v, sizeof v, "%s", diff_name(S.difficulty)); break;
        case R_QTR: label = "QUARTER LENGTH"; snprintf(v, sizeof v, "%d MIN", g_qtr_minutes[S.qtr_index]); break;
        case R_PEN: label = "PENALTIES"; snprintf(v, sizeof v, "%s", pen_name(S.pen_freq)); break;
        case R_FAT: label = "FATIGUE"; snprintf(v, sizeof v, "%s", onoff(S.fatigue)); break;
        case R_INJ: label = "INJURIES"; snprintf(v, sizeof v, "%s", onoff(S.injuries)); break;
        case R_QUICK: label = "QUICK START (RANDOM)"; break;
        case R_START: label = "START GAME"; break;
        }
        int col_ = i < 6 ? 0 : 1;
        int row = i < 6 ? i : i - 6;
        ui::menu_row(6 + col_ * 158, y0 + row * 16, 150, label, l.sel == i, true, v[0] ? v : 0);
    }
    if (away_kind != S.away_uni) text(8, 206, "* SWITCHED TO AVOID A COLOUR CLASH", col::lgray);
    ui::footer("ENTER START  \x80\x81 MOVE  \x82\x83 CHANGE  ESC BACK");
}

// ======================================================================
//                                TEAMS
// ======================================================================
void scr_teams(bool enter) {
    static int team, kind, view;
    static ui::List roster;
    League& L = app::play_league();
    if (enter) { team = g_settings.home_team; kind = UNI_HOME; view = 0; }
    if (view == 0) {
        if (ui::left()) team = (team + 31) % 32;
        if (ui::right()) team = (team + 1) % 32;
        if (ui::up()) kind = (kind + 2) % 3;
        if (ui::down()) kind = (kind + 1) % 3;
        if (ui::ok()) { view = 1; roster.sel = roster.top = 0; }
        if (ui::back()) { app::go(SC_MAIN); return; }
    } else {
        if (ui::left()) team = (team + 31) % 32;
        if (ui::right()) team = (team + 1) % 32;
        if (ui::back() || ui::ok()) view = 0;
    }
    const TeamInfo& t = g_teams[team];
    if (view == 0) {
        model_viewer(team, kind, BT_WR, ui::now(), team);
        ui::header(t.name, conf_name(t.conf), team);
        int x = 8, y = 34;
        text_shadow(x, y, t.city, col::white, 2);
        y += 20;
        char b[48];
        snprintf(b, sizeof b, "%s %s", conf_abbr(t.conf), div_name(t.div));
        text(x, y, b, col::lgray);
        y += 14;
        text(x, y, "OFFENSE", col::gold);
        text(x + 50, y, off_style_name(t.off_style), col::cyan);
        y += 10;
        text(x, y, off_style_desc(t.off_style), col::lgray);
        y += 14;
        text(x, y, "DEFENSE", col::gold);
        text(x + 50, y, def_style_name(t.def_style), col::orange);
        y += 10;
        text(x, y, def_style_desc(t.def_style), col::lgray);
        y += 16;
        static const char* units[9] = {"QB", "RB", "WR", "TE", "OL", "DL", "LB", "DB", "K"};
        snprintf(b, sizeof b, "OVR %d", team_ovr(L, team));
        text(x, y, b, ui::rating_color(team_ovr(L, team)), 2);
        y += 18;
        for (int u = 0; u < 9; u++) {
            int v = unit_rating(L, team, u);
            int cx = x + (u % 3) * 58, cy = y + (u / 3) * 12;
            text(cx, cy + 1, units[u], col::lgray);
            ui::rating_box(cx + 16, cy, v);
            ui::rating_bar(cx + 35, cy + 3, 16, v);
        }
        tint_rect(214, 192, 104, 12, rgb565(0, 0, 0), 150);
        snprintf(b, sizeof b, "%s UNIFORM", uniform_kind_name(kind));
        text_center(266, 194, b, col::white, 1, false);
        ui::footer("\x82\x83 TEAM  \x80\x81 UNIFORM  ENTER ROSTER  ESC BACK");
        return;
    }
    // roster view
    ui::background(0);
    ui::header(t.name, "ROSTER", team);
    const TeamRoster& R = L.rosters[team];
    uint16_t ids[ROSTER_MAX];
    int n = 0;
    for (int p = 0; p < P_COUNT; p++)
        for (int i = 0; i < R.count; i++)
            if (L.players[R.ids[i]].pos == p) ids[n++] = R.ids[i];
    roster.set(n, 15);
    roster.update();
    text(8, 30, "POS  #   NAME              AGE  OVR", col::gold);
    for (int r = 0; r < roster.rows && roster.top + r < n; r++) {
        int i = roster.top + r;
        const Player& P = L.players[ids[i]];
        int y = 41 + r * 11;
        bool sel = i == roster.sel;
        if (sel) fill_rect(4, y - 1, 222, 11, col::panel2);
        char nm[24], b[64];
        player_name(P, nm, sizeof nm);
        snprintf(b, sizeof b, "%-4s %-3d %-17s %d", pos_name(P.pos), P.number, nm, P.age);
        text(8, y, b, col::white);
        ui::rating_box(206, y - 1, P.ovr);
    }
    ui::scroll_bar(228, 41, 165, roster.top, roster.rows, n);
    if (n > 0) {
        const Player& P = L.players[ids[roster.sel]];
        ui::panel(234, 30, 82, 178);
        static const int show[12] = {AT_SPD, AT_ACC, AT_STR, AT_AGI, AT_AWR, AT_THP, AT_SAC, AT_CTH, AT_CAR, AT_PBK, AT_TAK, AT_KPW};
        int k = 0;
        for (int a = 0; a < 12; a++) {
            int y = 34 + k * 14;
            text(238, y, attr_name(show[a]), col::lgray);
            ui::rating_bar(238, y + 8, 60, P.a[show[a]]);
            char b[4];
            snprintf(b, sizeof b, "%d", P.a[show[a]]);
            text_right(314, y, b, col::white);
            k++;
        }
    }
    ui::footer("\x80\x81 PLAYER  \x82\x83 TEAM  ESC BACK");
}

// ======================================================================
//                             STATISTICS
// ======================================================================
void scr_stats(bool enter) {
    static int tab, page;
    static ui::List rank, lead;
    static int cat;
    static int load_result = -1;
    League& L = app::play_league();
    if (enter) { tab = app::has_last_game ? 0 : 1; page = 0; cat = 0; load_result = -1; }
    if (ui::back()) { app::go(SC_MAIN); return; }
    if (input::pressed(K_TAB)) tab = (tab + 1) % 3;
    ui::background(0);
    static const char* tabs[3] = {"LAST GAME", "TEAM RANKINGS", "FRANCHISE LEADERS"};
    ui::header("STATISTICS", tabs[tab]);
    if (tab == 0) {
        if (!app::has_last_game) {
            text_center(160, 110, "NO GAME PLAYED YET THIS SESSION", col::lgray, 1, false);
        } else {
            if (ui::left() || ui::right()) page ^= 1;
            const League& LL = app::game_kind() == GK_FRANCHISE && g_fr ? g_fr->league : L;
            draw_box_score(app::last_stats, app::last_teams, app::last_score, 30, page, LL);
        }
        ui::footer("TAB NEXT TAB  \x82\x83 PAGE  ESC BACK");
        return;
    }
    if (tab == 1) {
        int order[NUM_TEAMS], ovr[NUM_TEAMS];
        for (int t = 0; t < NUM_TEAMS; t++) { order[t] = t; ovr[t] = team_ovr(L, t) * 1000 + team_off_rating(L, t); }
        for (int i = 1; i < NUM_TEAMS; i++)
            for (int j = i; j > 0 && ovr[order[j]] > ovr[order[j - 1]]; j--) rg_swap(order[j], order[j - 1]);
        rank.set(NUM_TEAMS, 16);
        rank.update();
        text(8, 30, "RK TEAM                 OVR OFF DEF STYLE", col::gold);
        for (int r = 0; r < rank.rows && rank.top + r < NUM_TEAMS; r++) {
            int i = rank.top + r, t = order[i];
            int y = 41 + r * 11;
            if (i == rank.sel) fill_rect(4, y - 1, 308, 11, col::panel2);
            char b[80];
            snprintf(b, sizeof b, "%2d %-12s %-7s %3d %3d %3d %s", i + 1, g_teams[t].city, g_teams[t].abbr, team_ovr(L, t), team_off_rating(L, t),
                     team_def_rating(L, t), off_style_name(g_teams[t].off_style));
            text(8, y, b, col::white);
            fill_rect(6, y, 2, 7, g_teams[t].primary);
        }
        ui::footer("TAB NEXT TAB  \x80\x81 SCROLL  ESC BACK");
        return;
    }
    // franchise leaders: needs a loaded franchise (loads the save if there is one)
    if (!g_fr && load_result < 0) {
        if (fr_save_exists() && fr_alloc()) {
            load_result = fr_load(*g_fr);
            if (!save::result_ok(load_result)) fr_free();
        } else load_result = SAVE_MISSING;
    }
    if (!g_fr) {
        text_center(160, 100, "NO FRANCHISE SAVE FOUND", col::lgray, 1, false);
        text_center(160, 114, load_result == SAVE_MISSING ? "START ONE FROM THE MAIN MENU" : save::result_name(load_result), col::lgray, 1, false);
        ui::footer("TAB NEXT TAB  ESC BACK");
        return;
    }
    if (ui::left()) cat = (cat + FR_LEADER_CATS - 1) % FR_LEADER_CATS;
    if (ui::right()) cat = (cat + 1) % FR_LEADER_CATS;
    uint16_t ids[20];
    int n = fr_stat_leaders(*g_fr, cat, ids, 20);
    lead.set(n, 15);
    lead.update();
    char b[64];
    snprintf(b, sizeof b, "\x82 %s \x83   SEASON %d", fr_leader_category(cat), g_fr->year);
    text_center(160, 30, b, col::gold, 1, false);
    for (int r = 0; r < lead.rows && lead.top + r < n; r++) {
        int i = lead.top + r;
        const Player& P = g_fr->league.players[ids[i]];
        char nm[24];
        player_name(P, nm, sizeof nm);
        int y = 42 + r * 11;
        if (i == lead.sel) fill_rect(4, y - 1, 308, 11, col::panel2);
        snprintf(b, sizeof b, "%2d %-4s %-18s %-4s %6d", i + 1, pos_name(P.pos), nm, P.team < NUM_TEAMS ? g_teams[P.team].abbr : "FA",
                 fr_leader_value(*g_fr, cat, ids[i]));
        text(8, y, b, col::white);
    }
    if (n == 0) text_center(160, 110, "NO GAMES PLAYED THIS SEASON", col::lgray, 1, false);
    ui::footer("TAB NEXT TAB  \x82\x83 CATEGORY  ESC BACK");
}

// ======================================================================
//                              SETTINGS
// ======================================================================
void scr_settings(bool enter) {
    enum { S_DIFF, S_QTR, S_PEN, S_FAT, S_INJ, S_CAM, S_QUAL, S_FPS, S_HINTS, S_ART, S_KEYS, S_SUBS, S_CROWD, S_BENCH, S_MEM, S_RESET, S_N };
    static ui::List l;
    static ui::Confirm reset;
    Settings& S = g_settings;
    if (enter) l.set(S_N, 13);
    if (reset.open_) {
        if (reset.run() == 1) {
            settings_defaults(S);
            app::set_quality(S.quality);
            stadium::set_crowd(S.crowd != 0);
            ui::toast("SETTINGS RESET");
        }
    } else {
        l.update();
        int d = ui::right() ? 1 : (ui::left() ? -1 : 0);
        if (ui::ok() && l.sel < S_BENCH) d = 1;
        if (d) {
            switch (l.sel) {
            case S_DIFF: S.difficulty = (uint8_t)((S.difficulty + d + 3) % 3); break;
            case S_QTR: S.qtr_index = (uint8_t)((S.qtr_index + d + 9) % 9); break;
            case S_PEN: S.pen_freq = (uint8_t)((S.pen_freq + d + 4) % 4); break;
            case S_FAT: S.fatigue ^= 1; break;
            case S_INJ: S.injuries ^= 1; break;
            case S_CAM: {
                int c = S.camera;
                do c = (c + d + 7) % 7; while (c == CAM_KICK);
                S.camera = (uint8_t)c;
                break;
            }
            case S_QUAL: app::set_quality((S.quality + d + 3) % 3); break;
            case S_FPS: S.show_fps ^= 1; break;
            case S_HINTS: S.hints ^= 1; break;
            case S_ART: S.play_art ^= 1; break;
            case S_KEYS: S.rec_numbering ^= 1; break;
            case S_SUBS: {
                static const uint8_t v[5] = {0, 50, 60, 70, 80};
                int k = 0;
                for (int i = 0; i < 5; i++) if (v[i] == S.sub_threshold) k = i;
                S.sub_threshold = v[(k + d + 5) % 5];
                break;
            }
            case S_CROWD: S.crowd ^= 1; stadium::set_crowd(S.crowd != 0); break;
            }
        }
        if (ui::ok()) {
            if (l.sel == S_BENCH) { settings_save(); app::go(SC_BENCH); return; }
            if (l.sel == S_MEM) { app::go(SC_MEMORY); return; }
            if (l.sel == S_RESET) reset.open("RESET ALL SETTINGS?");
        }
        if (ui::back()) {
            int r = settings_save();
            if (!save::result_ok(r)) ui::toast(save::result_name(r), col::red);
            app::go(SC_MAIN);
            return;
        }
    }
    ui::background(0);
    ui::header("SETTINGS", "SAVED ON EXIT");
    static const char* cams[7] = {"BROADCAST", "QB", "RUNNING", "DEFENSE", "KICK", "OVERVIEW", "SIDELINE"};
    static const char* desc[S_N] = {
        "CPU SKILL: REACTIONS, PLAY CALLING, ACCURACY", "PLAY NOW QUARTER LENGTH (FRANCHISE HAS ITS OWN)",
        "HOW OFTEN FLAGS ARE THROWN", "PLAYERS TIRE AND SUB OUT", "IN-GAME INJURIES",
        "DEFAULT CAMERA (C KEY CYCLES IN GAME)", "3D DETAIL: CROWD, MODEL LOD, DRAW DISTANCE",
        "FPS, FRAME TIME AND MEMORY OVERLAY", "ON-SCREEN CONTROL REMINDERS", "ROUTES DRAWN BEFORE THE SNAP",
        "RECEIVER ICONS NUMBERED LEFT-TO-RIGHT OR BY ROLE", "STAMINA LEVEL FOR AUTOMATIC SUBSTITUTIONS",
        "CROWD SPRITES IN THE STANDS", "MEASURE FRAME RATE AT EACH QUALITY LEVEL", "MEMORY USE AND FREE HEAP",
        "RESTORE DEFAULTS"};
    char v[24];
    for (int r = 0; r < l.rows && l.top + r < S_N; r++) {
        int i = l.top + r;
        const char* label = "";
        v[0] = 0;
        switch (i) {
        case S_DIFF: label = "DIFFICULTY"; snprintf(v, sizeof v, "%s", diff_name(S.difficulty)); break;
        case S_QTR: label = "QUARTER LENGTH"; snprintf(v, sizeof v, "%d MIN", g_qtr_minutes[S.qtr_index]); break;
        case S_PEN: label = "PENALTIES"; snprintf(v, sizeof v, "%s", pen_name(S.pen_freq)); break;
        case S_FAT: label = "FATIGUE"; snprintf(v, sizeof v, "%s", onoff(S.fatigue)); break;
        case S_INJ: label = "INJURIES"; snprintf(v, sizeof v, "%s", onoff(S.injuries)); break;
        case S_CAM: label = "CAMERA"; snprintf(v, sizeof v, "%s", cams[rg_clamp((int)S.camera, 0, 6)]); break;
        case S_QUAL: label = "QUALITY"; snprintf(v, sizeof v, "%s", S.quality == 2 ? "HIGH" : (S.quality ? "MEDIUM" : "LOW")); break;
        case S_FPS: label = "PERFORMANCE OVERLAY"; snprintf(v, sizeof v, "%s", onoff(S.show_fps)); break;
        case S_HINTS: label = "CONTROL HINTS"; snprintf(v, sizeof v, "%s", onoff(S.hints)); break;
        case S_ART: label = "PLAY ART"; snprintf(v, sizeof v, "%s", onoff(S.play_art)); break;
        case S_KEYS: label = "RECEIVER KEYS"; snprintf(v, sizeof v, "%s", S.rec_numbering ? "BY ROLE" : "LEFT-RIGHT"); break;
        case S_SUBS: label = "AUTO SUBS"; if (S.sub_threshold) snprintf(v, sizeof v, "%d%%", S.sub_threshold); else snprintf(v, sizeof v, "OFF"); break;
        case S_CROWD: label = "CROWD"; snprintf(v, sizeof v, "%s", onoff(S.crowd)); break;
        case S_BENCH: label = "RUN BENCHMARK"; break;
        case S_MEM: label = "MEMORY INFO"; break;
        case S_RESET: label = "RESET TO DEFAULTS"; break;
        }
        ui::menu_row(20, 32 + r * 14, 280, label, i == l.sel, true, v[0] ? v : 0);
    }
    ui::scroll_bar(304, 32, 13 * 14, l.top, l.rows, S_N);
    tint_rect(0, 216, SCREEN_W, 11, rgb565(0, 0, 0), 160);
    text_center(160, 218, desc[l.sel], col::yellow, 1, false);
    ui::footer("\x82\x83 CHANGE  ENTER SELECT  ESC SAVE & BACK");
    reset.draw();
}

// ======================================================================
//                              CONTROLS
// ======================================================================
struct CtrlRow { const char* key; const char* what; };
static const CtrlRow k_ctrl[][13] = {
    {{"\x80\x81\x82\x83", "TOUCHPAD ARROWS: MOVE / MENUS"}, {"ENTER", "SELECT, SNAP, SWITCH PLAYER"}, {"CLICK", "SELECT (TOUCHPAD CENTRE)"},
     {"ESC", "BACK / PAUSE MENU"}, {"C", "CYCLE CAMERA IN GAME"}, {"TAB", "NEXT TAB IN STAT SCREENS"},
     {"F", "FLIP PLAY (PLAY CALL)"}, {"MENU", "AUDIBLE AT THE LINE"}, {"DEL", "TOGGLE PLAY ART BEFORE THE SNAP"}, {0, 0}},
    {{"\x82\x83", "CHANGE FORMATION"}, {"\x80\x81", "CHOOSE PLAY"}, {"ENTER", "CALL THE PLAY"}, {"F", "FLIP THE PLAY"},
     {"P", "PUNT"}, {"G", "FIELD GOAL"}, {"K", "QB KNEEL"}, {"S", "SPIKE THE BALL"}, {"T", "CALL TIMEOUT"},
     {"MENU", "AUDIBLE (UP TO 3 PER PLAY)"}, {"TAB", "HARD COUNT (PRESNAP)"}, {"ENTER", "SNAP THE BALL"}, {0, 0}},
    {{"1-5", "THROW TO THAT RECEIVER ICON"}, {"TAP", "NORMAL PASS"}, {"HOLD", "BULLET PASS (0.3 S+)"}, {"SHIFT+1-5", "LOB / HIGH ARC"},
     {"CTRL+1-5", "TOUCH PASS"}, {"\x80+1-5", "HIGH PASS"}, {"\x81+1-5", "LOW PASS"}, {"\x82\x83+1-5", "LEAD INSIDE / OUTSIDE"},
     {"0", "THROW IT AWAY"}, {"TAB", "PUMP FAKE"}, {"ARROWS", "SCRAMBLE / MOVE IN POCKET"}, {0, 0}},
    {{"ARROWS", "RUN"}, {"CTRL", "SPRINT (HOLD)"}, {"7 / 9", "JUKE LEFT / RIGHT"}, {"SHIFT", "JUKE AWAY FROM DIRECTION"},
     {"5 / TAB", "SPIN"}, {"4 / 6 VAR", "STIFF ARM LEFT / RIGHT"}, {"2", "TRUCK"}, {"8", "HURDLE"}, {"1 / DEL", "DIVE FORWARD"},
     {"3 / .", "PROTECT THE BALL"}, {"0", "QB SLIDE"}, {0, 0}},
    {{"8 (HOLD)", "AGGRESSIVE CATCH"}, {"5 (HOLD)", "POSSESSION CATCH"}, {"2 (HOLD)", "RUN AFTER CATCH"}, {"1 (HOLD)", "DIVING CATCH"},
     {"ARROWS", "STEER THE RECEIVER"}, {"", "NO INPUT = AUTO ADJUST TO BALL"}, {0, 0}},
    {{"ENTER", "SWITCH TO PLAYER NEAREST BALL"}, {"ARROWS", "MOVE (PRESNAP: SHIFT DEFENDER)"}, {"CTRL", "SPRINT"},
     {"1", "DIVE TACKLE"}, {"8", "HIT STICK (BIG HIT)"}, {"7", "SWAT THE PASS"}, {"9", "PLAY THE BALL / INTERCEPT"},
     {"4 / 6", "PASS RUSH SWIM / BULL"}, {"ENTER", "PRESNAP: CYCLE DEFENDERS"}, {0, 0}},
    {{"\x82\x83", "AIM THE KICK"}, {"ENTER", "1: START THE POWER BAR"}, {"ENTER", "2: LOCK POWER"},
     {"ENTER", "3: STOP NEEDLE ON GOLD LINE"}, {"", "ABOVE LINE = HOOK, BELOW = SLICE"}, {"0", "RETURNER: FAIR CATCH / TOUCHBACK"},
     {"ARROWS", "RETURN THE KICK"}, {0, 0}},
};
static const char* k_ctrl_titles[] = {"GENERAL", "PLAY CALLING & PRESNAP", "PASSING", "BALL CARRIER", "RECEIVING", "DEFENSE", "KICKING"};

int controls_pages() { return (int)(sizeof k_ctrl / sizeof k_ctrl[0]); }
const char* controls_page_title(int p) { return k_ctrl_titles[rg_clamp(p, 0, controls_pages() - 1)]; }

void draw_controls_page(int page, int y0) {
    const CtrlRow* r = k_ctrl[rg_clamp(page, 0, controls_pages() - 1)];
    for (int i = 0; r[i].key; i++) {
        int y = y0 + i * 14;
        if (r[i].key[0]) {
            int w = text_width(r[i].key) + 8;
            fill_rect(20, y, w, 11, rgb565(60, 64, 80));
            rect(20, y, w, 11, col::lgray);
            text(24, y + 2, r[i].key, col::gold);
        }
        text(110, y + 2, r[i].what, col::white);
    }
}

void scr_controls(bool enter) {
    static int page;
    if (enter) page = 0;
    if (ui::left()) page = (page + controls_pages() - 1) % controls_pages();
    if (ui::right() || ui::ok()) page = (page + 1) % controls_pages();
    if (ui::back()) { app::go(SC_MAIN); return; }
    ui::background(0);
    char b[24];
    snprintf(b, sizeof b, "%d/%d", page + 1, controls_pages());
    ui::header("CONTROLS", b);
    text_center(160, 32, controls_page_title(page), col::yellow, 1, false);
    draw_controls_page(page, 46);
    ui::footer("\x82\x83 PAGE  ESC BACK");
}

// ======================================================================
//                               MEMORY
// ======================================================================
void scr_memory(bool enter) {
    static uint32_t heap;
    if (enter) { heap = plat::probe_free_heap(64u << 20); app::perf.heap_free = heap; }
    if (ui::ok()) { heap = plat::probe_free_heap(64u << 20); app::perf.heap_free = heap; ui::toast("MEASURED AGAIN"); }
    if (ui::back()) { app::go(SC_SETTINGS); return; }
    ui::background(0);
    ui::header("MEMORY", plat::is_calculator() ? "MEASURED ON CALCULATOR" : "MEASURED ON HOST");
    struct Row { const char* n; uint32_t b; };
    Row rows[] = {
        {"FRAME + DEPTH BUFFER", (uint32_t)gfx::memory_bytes()},
        {"LEAGUE (PLAY NOW)", (uint32_t)sizeof(League)},
        {"MATCH STATE", (uint32_t)sizeof(Match)},
        {g_fr ? "FRANCHISE (LOADED)" : "FRANCHISE (NOT LOADED)", (uint32_t)sizeof(Franchise)},
        {"CROWD", (uint32_t)stadium::crowd_memory_bytes()},
        {"CHARACTER MODELS", (uint32_t)character_memory_bytes()},
        {"FREE HEAP (PROBED)", heap},
    };
    char b[48];
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        int y = 40 + (int)i * 16;
        text(20, y, rows[i].n, col::lgray);
        if (rows[i].b >= 1024 * 1024) snprintf(b, sizeof b, "%u.%u MB", (unsigned)(rows[i].b >> 20), (unsigned)((rows[i].b & 0xFFFFF) * 10 >> 20));
        else snprintf(b, sizeof b, "%u KB", (unsigned)((rows[i].b + 1023) / 1024));
        // the probe stops at 64 MB: more may be free (always the case on a PC)
        if (i == 6 && rows[i].b >= (63u << 20)) snprintf(b + strlen(b), sizeof b - strlen(b), "+");
        text_right(300, y, b, i == 6 ? col::green : col::white);
    }
    snprintf(b, sizeof b, "CROWD %d PEOPLE (LIMIT 1 MB)", stadium::crowd_count());
    text(20, 160, b, col::lgray);
    text(20, 176, "STORAGE: A SHORT WRITE IS REPORTED AS", col::lgray);
    text(20, 186, "'NOT ENOUGH STORAGE'; THE OLD SAVE IS KEPT.", col::lgray);
    ui::footer("ENTER MEASURE AGAIN  ESC BACK");
}

// ======================================================================
//                              BENCHMARK
// ======================================================================
// Plays a fixed CPU-vs-CPU game (same seed every time) for a set number of
// frames at LOW, MEDIUM and HIGH quality while cycling cameras, and reports
// measured frame times. Nothing here is estimated: the numbers are what the
// device measured.
// Workload per frame (triangles, rectangles, pixels) depends only on the fixed
// game and the quality level: the crowd's clock restarts with each level and
// advances one simulation step per frame, as in a game. Every calculator does
// the same work; a PC may differ slightly (its floating point rounds differently).
struct BenchResult { float avg_fps, min_fps, avg_ms, max_ms, render_ms, sim_ms, tris, rects, kpix; int frames; };
static BenchResult s_bench[3];
static bool s_bench_done;

bool bench_finished() { return s_bench_done; }

void bench_report(char* out, size_t n) {
    size_t k = (size_t)snprintf(out, n, "RETRO GRIDIRON 32 BENCHMARK (%s, timer %s)\n", plat::is_calculator() ? "CALCULATOR" : "HOST",
                                plat::time_source());
    static const char* q[3] = {"LOW", "MEDIUM", "HIGH"};
    for (int i = 0; i < 3 && k < n; i++) {
        const BenchResult& r = s_bench[i];
        k += (size_t)snprintf(out + k, n - k, "%-6s frames %d  avg %.1f fps (%.2f ms)  worst %.1f fps (%.2f ms)  3D %.2f ms  sim %.2f ms"
                              "  per frame: %.0f tris %.0f rects %.1fK pixels\n", q[i],
                              r.frames, r.avg_fps, r.avg_ms, r.min_fps, r.max_ms, r.render_ms, r.sim_ms, r.tris, r.rects, r.kpix);
    }
}

void scr_bench(bool enter) {
    static int stage, frame;
    static double sum_ms, sum_r, sum_s, sum_tris, sum_rects, sum_pix;
    static float max_ms, last_ms;
    static uint32_t prev_start;
    static int prev_quality;
    const int FRAMES = 240;
    if (enter) {
        stage = 0;
        frame = -1;
        s_bench_done = false;
        prev_quality = g_settings.quality;
        memset(s_bench, 0, sizeof s_bench);
    }
    if (ui::back()) {
        app::set_quality(prev_quality);
        app::go(SC_SETTINGS);
        return;
    }
    if (s_bench_done) {
        ui::background(0);
        ui::header("BENCHMARK", "RESULTS");
        static const char* q[3] = {"LOW", "MEDIUM", "HIGH"};
        text(16, 40, "QUALITY  AVG FPS  WORST   3D MS  SIM MS", col::gold);
        char b[64];
        for (int i = 0; i < 3; i++) {
            const BenchResult& r = s_bench[i];
            snprintf(b, sizeof b, "%-7s  %6.1f  %6.1f  %6.1f  %6.1f", q[i], r.avg_fps, r.min_fps, r.render_ms, r.sim_ms);
            text(16, 56 + i * 14, b, col::white);
        }
        text(16, 104, "PER FRAME  TRIANGLES  RECTS  PIXELS", col::gold);
        for (int i = 0; i < 3; i++) {
            const BenchResult& r = s_bench[i];
            snprintf(b, sizeof b, "%-7s  %9.0f  %5.0f  %5.1fK", q[i], r.tris, r.rects, r.kpix);
            text(16, 118 + i * 12, b, col::white);
        }
        snprintf(b, sizeof b, "%d FRAMES PER LEVEL, TIMER: %s", FRAMES, plat::time_source());
        text(16, 160, b, col::lgray);
        text(16, 172, plat::is_calculator() ? "MEASURED ON THIS CALCULATOR" : "MEASURED ON THE HOST PC (NOT A CX II RESULT)", col::lgray);
        text(16, 184, "SAVED TO RG32_BENCH.TXT", col::lgray);
        ui::footer("ENTER RUN AGAIN  ESC BACK");
        if (ui::ok()) app::go(SC_BENCH);
        return;
    }
    if (frame < 0) {
        // (re)start the fixed exhibition for this quality level
        app::set_quality(stage);
        MatchSetup s;
        memset(&s, 0, sizeof s);
        s.league = &app::play_league();
        s.team[0] = 0;
        s.team[1] = 17;
        s.uni[0] = UNI_HOME;
        s.uni[1] = resolve_uniform_clash(0, UNI_HOME, 17, UNI_AWAY);
        s.difficulty = 1;
        s.qtr_len_s = 120;
        s.pen_freq = 2;
        s.user_team = -1;
        s.fatigue = true;
        s.seed = 0xBE7C4u;
        s.camera = CAM_BROADCAST;
        StadiumStyle st;
        memset(&st, 0, sizeof st);
        st.home_primary = g_teams[0].primary;
        st.home_secondary = g_teams[0].secondary;
        st.away_primary = g_teams[17].primary;
        st.away_secondary = g_teams[17].secondary;
        snprintf(st.home_name, sizeof st.home_name, "%s", g_teams[0].name);
        stadium::init(st, 99);
        s_scene_home = -1;   // menu backdrop must be rebuilt afterwards
        g_match.start(s);
        g_match.auto_play_all(true);
        // skip the coin toss / opening kickoff so the measured frames show scrimmage plays
        for (int i = 0; i < 30 * 20; i++) { g_match.input_fresh = false; g_match.update(SIM_DT); }
        stadium::reset_clock();
        frame = 0;
        sum_ms = sum_r = sum_s = sum_tris = sum_rects = sum_pix = 0;
        max_ms = last_ms = 0;
    }
    // camera cycle: broadcast, sideline, overview, running
    static const int cams[4] = {CAM_BROADCAST, CAM_SIDELINE, CAM_OVERVIEW, CAM_RUN};
    g_match.cam_mode = cams[(frame / 60) & 3];
    // fixed simulation step per frame so every run shows the same plays
    uint32_t t0 = plat::micros();
    g_match.input_fresh = false;
    g_match.update(SIM_DT);
    stadium::update(SIM_DT);
    uint32_t t1 = plat::micros();
    rast::reset_stats();
    g_match.render();
    uint32_t t2 = plat::micros();
    sum_tris += rast::stats.tris_drawn;
    sum_rects += rast::stats.rects;
    sum_pix += rast::stats.pixels;
    hud::scoreboard(g_match);
    // Whole-frame time = start of this frame to start of the previous one, so it
    // includes present() and the main loop. Measured here rather than taken from
    // app::frame_dt(), which the main loop clamps to 1..250 ms for the simulation.
    if (frame > 0) {
        last_ms = (t0 - prev_start) / 1000.0f;
        sum_ms += last_ms;
        if (last_ms > max_ms) max_ms = last_ms;
    }
    prev_start = t0;
    sum_s += (t1 - t0) / 1000.0;
    sum_r += (t2 - t1) / 1000.0;
    frame++;
    static const char* q[3] = {"LOW", "MEDIUM", "HIGH"};
    char b[48];
    snprintf(b, sizeof b, "BENCHMARK %s  %d/%d", q[stage], frame, FRAMES);
    tint_rect(0, 0, SCREEN_W, 12, rgb565(0, 0, 0), 180);
    text(4, 2, b, col::yellow);
    snprintf(b, sizeof b, "%.1f MS", last_ms);
    text_right(SCREEN_W - 4, 2, b, col::white);
    if (frame >= FRAMES) {
        BenchResult& r = s_bench[stage];
        int nf = FRAMES - 1;
        r.frames = nf;
        r.avg_ms = (float)(sum_ms / nf);
        r.avg_fps = r.avg_ms > 0 ? 1000.0f / r.avg_ms : 0;
        r.max_ms = max_ms;
        r.min_fps = max_ms > 0 ? 1000.0f / max_ms : 0;
        r.render_ms = (float)(sum_r / FRAMES);
        r.sim_ms = (float)(sum_s / FRAMES);
        r.tris = (float)(sum_tris / FRAMES);
        r.rects = (float)(sum_rects / FRAMES);
        r.kpix = (float)(sum_pix / FRAMES / 1000.0);
        stage++;
        frame = -1;
        if (stage >= 3) {
            s_bench_done = true;
            app::set_quality(prev_quality);
            static char rep[1024];
            bench_report(rep, sizeof rep);
            char path[128];
            plat::data_path(path, sizeof path, "RG32_bench.txt");
            FILE* f = fopen(path, "wb");
            if (f) { fputs(rep, f); fclose(f); }
#ifndef _TINSPIRE
            fputs(rep, stdout);
#endif
        }
    }
}
