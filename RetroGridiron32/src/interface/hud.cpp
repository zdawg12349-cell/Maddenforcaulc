#include "hud.h"
#include "ui.h"

using namespace gfx;

namespace hud {

static void team_box(const Match& m, int t, int x, int w) {
    const TeamInfo& ti = g_teams[m.cfg.team[t]];
    int y = MATCH_VIEW_H;
    gradient_v(x, y, w, 18, c565_scale(ti.primary, 300), ti.primary);
    fill_rect(x, y + 16, w, 2, ti.secondary);
    text_shadow(x + 3, y + 2, ti.abbr, col::white);
    char b[8];
    snprintf(b, sizeof b, "%d", m.gs.score[t]);
    int sw = text_width(b, 1);
    fill_rect(x + w - sw - 7, y + 1, sw + 6, 14, rgb565(10, 10, 16));
    text(x + w - sw - 4, y + 4, b, col::white);
    // timeouts as dots
    for (int i = 0; i < 3; i++)
        fill_rect(x + 3 + i * 6, y + 12, 4, 2, i < m.gs.timeouts[t] ? col::yellow : c565_scale(ti.primary, 120));
    // possession marker
    bool has = m.gs.phase != PH_GAME_OVER &&
               ((m.gs.phase == PH_KICKOFF && m.gs.possession != t) || (m.gs.phase != PH_KICKOFF && m.gs.possession == t));
    if (has) text(x + 22, y + 2, "\x84", col::yellow);   // ball glyph
}

void scoreboard(const Match& m) {
    const GameState& g = m.gs;
    int y = MATCH_VIEW_H;
    fill_rect(0, y, SCREEN_W, 18, rgb565(10, 12, 22));
    hline(0, SCREEN_W - 1, y - 1, col::gold);
    team_box(m, 1, 0, 58);      // away first (AWAY @ HOME)
    team_box(m, 0, 59, 58);
    // quarter and game clock
    char q[8], c[12];
    snprintf(q, sizeof q, "%s", quarter_str(g.quarter));
    clock_str(g.clock, c, sizeof c);
    text(122, y + 2, q, col::lgray);
    text(122, y + 10, c, g.clock_running ? col::white : col::yellow);
    vline(156, y + 2, y + 15, col::panel2);
    // down & distance and ball spot
    char d[24], spot[24];
    down_str(g, d, sizeof d);
    text(161, y + 2, d, col::yellow);
    if (g.phase == PH_PLAY) {
        int pos = g.possession;
        spot_str(g, g_teams[m.cfg.team[pos]].abbr, g_teams[m.cfg.team[1 - pos]].abbr, spot, sizeof spot);
        char b[32];
        snprintf(b, sizeof b, "BALL ON %s", spot);
        text(161, y + 10, b, col::lgray);
    } else if (g.phase == PH_KICKOFF) {
        text(161, y + 10, g_teams[m.cfg.team[g.possession]].abbr, col::lgray);
        text(181, y + 10, "KICKING", col::lgray);
    }
    // play clock
    bool pc = m.phase == MP_PRESNAP && g.phase != PH_KICKOFF;
    if (pc) {
        int s = (int)ceilf(rg_max(0.0f, m.play_clock));
        char b[4];
        snprintf(b, sizeof b, "%d", s);
        uint16_t bc = s <= 5 ? col::red : rgb565(40, 44, 60);
        fill_rect(SCREEN_W - 26, y + 2, 24, 14, bc);
        text_center(SCREEN_W - 14, y + 5, b, col::white, 1, false);
    }
}

void notifications(const Match& m) {
    const Notice& n = m.notes[0];
    if (n.t <= 0 || !n.text[0]) return;
    float age = 2.6f - n.t;
    // slide in from the left, hold, fade at the end
    int w = rg_max(text_width(n.text, 2), text_width(n.sub, 1)) + 24;
    w = rg_min(w, SCREEN_W - 8);
    int x = (SCREEN_W - w) / 2;
    if (age < 0.18f) x -= (int)((0.18f - age) / 0.18f * (x + w));
    int y = 30;
    int h = n.sub[0] ? 30 : 22;
    int a = n.t < 0.35f ? (int)(n.t / 0.35f * 220) : 220;
    tint_rect(x, y, w, h, rgb565(8, 10, 24), a);
    fill_rect(x, y, w, 2, n.color);
    fill_rect(x, y + h - 2, w, 2, n.color);
    if (n.t > 0.12f) {
        text_center(x + w / 2, y + 5, n.text, n.color, 2);
        if (n.sub[0]) text_center(x + w / 2, y + 21, n.sub, col::white, 1);
    }
}

void kick_meter(const Match& m) {
    if (m.cpu_only || m.cfg.user_team != m.off_team) return;
    bool kick = m.gs.phase == PH_KICKOFF || m.call.kind == CALL_PUNT || m.call.kind == CALL_FG || m.call.kind == CALL_XP;
    if (!kick || (m.phase != MP_LIVE && m.phase != MP_PRESNAP)) return;
    const KickMeter& k = m.meter;
    if (k.stage >= 3 && k.t > 1.0f) return;
    if (m.phase == MP_LIVE && m.ball.state == BS_KICK) return;
    // vertical bar: bottom = -0.3 (hook/slice zone), top = full power
    int x = SCREEN_W - 30, y0 = 52, h = 150;
    auto ypos = [&](float v) { return y0 + h - (int)((v + 0.3f) / 1.3f * h); };
    ui::panel(x - 6, y0 - 16, 30, h + 34, col::gold);
    text_center(x + 9, y0 - 12, "KICK", col::gold, 1, false);
    fill_rect(x, y0, 18, h, rgb565(24, 28, 44));
    int z0 = ypos(0.0f);
    fill_rect(x, z0, 18, y0 + h - z0, rgb565(70, 20, 20));     // miss zone below the line
    float pw = k.stage == 0 ? 0.0f : k.power;
    int py = ypos(pw);
    if (k.stage >= 1) {
        // gradient fill: green -> yellow -> red at full power
        for (int yy = py; yy < z0; yy++) {
            float f = (float)(z0 - yy) / (z0 - y0);
            uint16_t c = f < 0.6f ? c565_mix(col::green, col::yellow, (int)(f / 0.6f * 256)) : c565_mix(col::yellow, col::red, (int)((f - 0.6f) / 0.4f * 256));
            hline(x + 1, x + 16, yy, c);
        }
    }
    // the accuracy target: a thin gold band at 0
    fill_rect(x - 3, z0 - 1, 24, 3, col::gold);
    if (k.stage >= 2) {
        int ay = ypos(k.accuracy);
        fill_rect(x - 4, ay - 1, 26, 3, col::white);
        fill_tri2d(x - 7, ay - 4, x - 7, ay + 4, x - 3, ay, col::white);
    }
    rect(x, y0, 18, h, col::lgray);
    // aim: horizontal indicator under the bar
    int ax = x + 9 + (int)(k.aim * 11);
    hline(x - 2, x + 20, y0 + h + 8, col::lgray);
    fill_tri2d(ax - 3, y0 + h + 13, ax + 3, y0 + h + 13, ax, y0 + h + 6, col::yellow);
    const char* step = k.stage == 0 ? "AIM \x82\x83  ENTER" : (k.stage == 1 ? "ENTER: POWER" : (k.stage == 2 ? "ENTER: ACCURACY" : ""));
    if (step[0]) {
        int tw = text_width(step);
        tint_rect(SCREEN_W - tw - 44, 206, tw + 8, 11, rgb565(0, 0, 0), 160);
        text(SCREEN_W - tw - 40, 208, step, col::yellow);
    }
}

static void hint_line(int y, const char* s) {
    int w = text_width(s) + 8;
    tint_rect(2, y, w, 10, rgb565(0, 0, 0), 150);
    text(6, y + 2, s, col::lgray);
}

static void hints(const Match& m) {
    if (m.cpu_only || m.cfg.user_team < 0) return;
    bool off = m.cfg.user_team == m.off_team;
    bool kick = m.gs.phase == PH_KICKOFF || m.call.kind == CALL_PUNT || m.call.kind == CALL_FG || m.call.kind == CALL_XP;
    if (m.phase == MP_PRESNAP && !kick) {
        // play name banner
        const char* name = off ? g_off_plays[rg_clamp((int)m.call.off_play, 0, num_off_plays() - 1)].name
                               : g_def_plays[rg_clamp((int)m.call.def_play, 0, num_def_plays() - 1)].name;
        int w = text_width(name) + 10;
        tint_rect(2, 2, w, 11, rgb565(0, 0, 0), 170);
        text(7, 4, name, col::yellow);
        if (off) hint_line(14, m.can_audible() ? "ENTER SNAP  TAB HARD COUNT  MENU AUDIBLE  DEL ART" : "ENTER SNAP  TAB HARD COUNT  DEL ART");
        else hint_line(14, m.can_audible() ? "ENTER SWITCH  ARROWS SHIFT  MENU AUDIBLE" : "ENTER SWITCH PLAYER  ARROWS SHIFT");
        return;
    }
    if (m.phase != MP_LIVE || kick) return;
    if (off) {
        if (m.carrier >= 0 && m.carrier == m.qb && !m.pass_thrown && !m.handed_off && !m.is_run_play) {
            hint_line(2, "1-5 THROW  HOLD BULLET  SHIFT LOB  CTRL TOUCH");
            hint_line(13, "\x80\x81 HIGH/LOW  \x82\x83 LEAD  0 AWAY  TAB PUMP");
        } else if (m.carrier >= 0 && m.carrier == m.user_idx) {
            hint_line(2, "CTRL SPRINT  7/9 JUKE  5 SPIN  4/6 STIFF ARM");
            hint_line(13, "2 TRUCK  8 HURDLE  1 DIVE  3 PROTECT  0 SLIDE");
        } else if (m.ball.state == BS_PASS) {
            hint_line(2, "8 AGGRESSIVE  5 POSSESSION  2 RAC  1 DIVE");
        }
    } else {
        if (m.ball.state == BS_PASS) hint_line(2, "9 PLAY BALL / INT  7 SWAT  ENTER SWITCH");
        else hint_line(2, "ENTER SWITCH  1 DIVE  8 HIT STICK  4/6 RUSH MOVE  CTRL SPRINT");
    }
}

void draw(const Match& m, bool show_hints) {
    scoreboard(m);
    notifications(m);
    kick_meter(m);
    if (show_hints) hints(m);
    // return team: fair catch reminder
    if (!m.cpu_only && m.cfg.user_team >= 0 && m.cfg.user_team != m.off_team && m.phase == MP_LIVE && m.ball.state == BS_KICK &&
        show_hints)
        hint_line(2, "0 FAIR CATCH / TOUCHBACK");
}

void perf(const PerfStats& p) {
    char a[40], b[40], c[40];
    snprintf(a, sizeof a, "FPS %4.1f  %5.1fMS", p.fps, p.frame_ms);
    snprintf(b, sizeof b, "SIM %4.1f  3D %5.1f", p.sim_ms, p.render_ms);
    snprintf(c, sizeof c, "FREE %uK  %s", (unsigned)(p.heap_free / 1024), p.quality == 2 ? "HIGH" : (p.quality == 1 ? "MED" : "LOW"));
    int w = 104;
    tint_rect(SCREEN_W - w - 2, 2, w, 31, rgb565(0, 0, 0), 180);
    text(SCREEN_W - w + 2, 4, a, p.fps >= 20 ? col::green : (p.fps >= 12 ? col::yellow : col::red));
    text(SCREEN_W - w + 2, 14, b, col::lgray);
    text(SCREEN_W - w + 2, 24, c, col::lgray);
}

}   // namespace hud
