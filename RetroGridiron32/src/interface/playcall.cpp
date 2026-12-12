#include "playcall.h"

using namespace gfx;

static const uint16_t KEY_COLS[6] = {0xFFFF, 0x2B7F, 0x2E05, 0xE8A4, 0xFEA0, 0xB81F};   // same as the field icons
enum { SP_PUNT, SP_FG, SP_KNEEL, SP_SPIKE, SP_COUNT };
static const char* const SP_NAMES[SP_COUNT] = {"PUNT", "FIELD GOAL", "QB KNEEL", "SPIKE BALL"};

int PlayCallUI::nforms() const { return side == 0 ? OF_COUNT + 1 : DF_COUNT; }
bool PlayCallUI::special_tab() const { return side == 0 && form == OF_COUNT; }

void PlayCallUI::load_form() {
    if (special_tab()) {
        n = SP_COUNT;
        for (int i = 0; i < n; i++) plays[i] = i;
    } else if (side == 0) {
        n = plays_for_form(form, plays, 48);
    } else {
        n = def_plays_for_form(form, plays, 48);
    }
    list.sel = 0;
    list.top = 0;
    list.set(n, 8);
}

void PlayCallUI::open(const Match& m, int s, bool aud, int numbering) {
    side = s;
    audible = aud;
    rec_numbering = numbering;
    flip = false;
    two_point = false;
    mode = M_PLAYS;
    if (side == 0 && !aud) {
        if (m.gs.phase == PH_KICKOFF) mode = M_KICKOFF;
        else if (m.gs.phase == PH_PAT) mode = M_PAT;
    }
    // start on the formation of the current / last call
    if (side == 0) {
        int last = aud ? m.call.off_play : m.last_call[m.gs.possession].off_play;
        form = (last >= 0 && last < num_off_plays()) ? (int)g_off_plays[last].form : (int)OF_SHOTGUN;
        if (!aud && m.gs.phase == PH_PLAY && m.gs.down == 4) form = OF_COUNT;   // 4th down: special teams first
        if (!aud && m.gs.phase == PH_PLAY && m.gs.fd >= 100 && 100 - m.gs.los <= 3) form = OF_GOALLINE;
    } else {
        int last = aud ? m.call.def_play : 0;
        form = (last >= 0 && last < num_def_plays()) ? (int)g_def_plays[last].form : (int)DF_43;
    }
    load_form();
    if (aud && side == 0) {
        for (int i = 0; i < n; i++) if (plays[i] == m.call.off_play) list.sel = i;
        flip = m.call.flip;
    }
    list.clamp();
    if (mode == M_KICKOFF || mode == M_PAT) list.set(2, 8);
}

int PlayCallUI::update(Match& m) {
    int user = m.cfg.user_team;
    if (mode == M_KICKOFF || (mode == M_PAT && !two_point)) {
        list.update();
        if (ui::ok()) {
            PlayCall c = m.call;
            if (mode == M_KICKOFF) c.kind = list.sel == 0 ? CALL_KICKOFF : CALL_ONSIDE;
            else if (list.sel == 0) c.kind = CALL_XP;
            else {
                two_point = true;
                form = OF_GOALLINE;
                load_form();
                return 0;
            }
            m.submit_call(c);
            return 1;
        }
        return 0;
    }
    // formation tabs
    if (ui::left() || ui::right()) {
        int nf = nforms();
        if (two_point) nf = OF_COUNT;      // no special teams on a two-point try
        form = (form + (ui::right() ? 1 : nf - 1)) % nf;
        load_form();
    }
    list.update();
    if (input::pressed(K_F)) flip = !flip;
    if (ui::back() && audible) return -1;
    if (ui::back() && two_point) {
        two_point = false;
        list.set(2, 8);
        list.sel = 1;
        return 0;
    }
    // hotkeys
    if (!audible && side == 0 && m.gs.phase == PH_PLAY) {
        int sp = -1;
        if (input::pressed(K_P)) sp = SP_PUNT;
        if (input::pressed(K_G)) sp = SP_FG;
        if (input::pressed(K_K)) sp = SP_KNEEL;
        if (input::pressed(K_S)) sp = SP_SPIKE;
        if (sp >= 0) {
            form = OF_COUNT;
            load_form();
            list.sel = sp;
            list.clamp();
        }
    }
    if (!audible && input::pressed(K_T) && user >= 0) {
        if (!m.call_timeout(user)) ui::toast("NO TIMEOUTS LEFT", col::red);
    }
    if (!ui::ok() || n == 0) return 0;
    PlayCall c = m.call;
    if (side == 0) {
        if (special_tab()) {
            static const uint8_t kinds[SP_COUNT] = {CALL_PUNT, CALL_FG, CALL_KNEEL, CALL_SPIKE};
            c.kind = kinds[list.sel];
            c.off_play = 0;
            c.flip = false;
        } else {
            c.kind = two_point ? CALL_2PT : CALL_PLAY;
            c.off_play = (int16_t)plays[list.sel];
            c.flip = flip;
        }
    } else {
        c.def_play = (int16_t)plays[list.sel];
        c.def_flip = flip;
    }
    if (audible) {
        if (!m.audible(c)) {
            ui::toast("CAN'T AUDIBLE NOW", col::red);
            return -1;
        }
        return 1;
    }
    m.submit_call(c);
    return 1;
}

// ------------------------------------------------------------- diagrams
struct Diag {
    int cx, los, x0, y0, x1, y1;
    float sx, sy;
    int px(float y_rel) const { return cx - (int)(y_rel * sx); }      // offense's left = screen left
    int py(float x_rel) const { return los - (int)(x_rel * sy); }     // downfield = up
    bool inside(int x, int y) const { return x >= x0 && x < x1 && y >= y0 && y < y1; }
};

static void clip_line(const Diag& d, int ax, int ay, int bx, int by, uint16_t c) {
    // the diagrams are small: clamp end points to the frame
    ax = rg_clamp(ax, d.x0, d.x1 - 1);
    bx = rg_clamp(bx, d.x0, d.x1 - 1);
    ay = rg_clamp(ay, d.y0, d.y1 - 1);
    by = rg_clamp(by, d.y0, d.y1 - 1);
    line(ax, ay, bx, by, c);
}

static void thick_line(const Diag& d, int ax, int ay, int bx, int by, uint16_t c) {
    clip_line(d, ax, ay, bx, by, c);
    clip_line(d, ax + 1, ay, bx + 1, by, c);
}

static void arrow_head(const Diag& d, int ax, int ay, int bx, int by, uint16_t c) {
    float dx = (float)(bx - ax), dy = (float)(by - ay);
    float l = sqrtf(dx * dx + dy * dy);
    if (l < 1) return;
    dx /= l;
    dy /= l;
    int px = rg_clamp(bx, d.x0 + 3, d.x1 - 4), py = rg_clamp(by, d.y0 + 3, d.y1 - 4);
    fill_tri2d(px + (int)(dx * 4), py + (int)(dy * 4), px - (int)(dx * 2 + dy * 3), py - (int)(dy * 2 - dx * 3),
               px - (int)(dx * 2 - dy * 3), py - (int)(dy * 2 + dx * 3), c);
}

static void frame(int x, int y, int w, int h, Diag& d) {
    // mini field: turf with yard lines every 5 yards
    gradient_v(x, y, w, h, rgb565(24, 92, 40), rgb565(18, 70, 30));
    d.x0 = x;
    d.y0 = y;
    d.x1 = x + w;
    d.y1 = y + h;
    d.cx = x + w / 2;
    d.los = y + h - 24;
    d.sx = (w - 8) / 52.0f;
    d.sy = 3.1f;
    for (int k = -1; k <= 6; k++) {
        int yy = d.py(k * 5.0f);
        if (yy > y && yy < y + h) hline(x, x + w - 1, yy, rgb565(60, 130, 70));
    }
    // hash marks
    for (int k = 0; k < 9; k++) {
        int yy = d.py(k * 2.5f - 2.5f);
        if (yy > y && yy < y + h) {
            pset(d.px(3.1f), yy, rgb565(140, 200, 150));
            pset(d.px(-3.1f), yy, rgb565(140, 200, 150));
        }
    }
    hline(x, x + w - 1, d.los, rgb565(120, 170, 255));
    rect(x, y, w, h, col::panel2);
}

static void key_dot(int x, int y, int key) {
    fill_circle(x, y, 4, 0);
    fill_circle(x, y, 3, KEY_COLS[rg_clamp(key, 0, 5)]);
    char s[2] = {(char)('0' + key), 0};
    if (key) text(x - 2, y - 3, s, col::white);
}

void PlayCallUI::draw_offense_diagram(int play, int x, int y, int w, int h) {
    Diag d;
    frame(x, y, w, h, d);
    const OffPlay& P = g_off_plays[play];
    const OffFormation& F = g_off_forms[P.form];
    float fs = flip ? -1.0f : 1.0f;
    // line
    static const float OLY[5] = {2.4f, 1.2f, 0.0f, -1.2f, -2.4f};
    for (int k = 0; k < 5; k++) fill_rect(d.px(OLY[k]) - 2, d.py(-0.7f) - 2, 5, 5, col::lgray);
    float qbx = F.qb == QA_UNDER ? -1.0f : (F.qb == QA_GUN ? -5.0f : -4.0f);
    fill_circle(d.px(0), d.py(qbx), 3, col::white);
    // receiver keys exactly as the match assigns them
    int idx[5], nk = 0, key[5] = {0, 0, 0, 0, 0};
    for (int s = 0; s < 5; s++)
        if (P.sk[s].act == SA_ROUTE || P.sk[s].act == SA_BLOCK_RELEASE) idx[nk++] = s;
    for (int a = 0; a < nk; a++)
        for (int b = a + 1; b < nk; b++) {
            bool swap;
            if (rec_numbering == 0) swap = F.sk[idx[b]].y2 * fs > F.sk[idx[a]].y2 * fs;
            else {
                int ra = F.sk[idx[a]].pos == P_WR ? 0 : (F.sk[idx[a]].pos == P_TE ? 1 : 2);
                int rb = F.sk[idx[b]].pos == P_WR ? 0 : (F.sk[idx[b]].pos == P_TE ? 1 : 2);
                swap = rb < ra || (rb == ra && idx[b] < idx[a]);
            }
            if (swap) rg_swap(idx[a], idx[b]);
        }
    for (int k = 0; k < nk; k++) key[idx[k]] = k + 1;
    bool run = P.kind == PK_RUN || P.kind == PK_QBRUN;
    float hole = P.hole2 * 0.5f * fs;
    for (int s = 0; s < 5; s++) {
        const SkillSlot& sl = F.sk[s];
        const SkillAssign& sa = P.sk[s];
        float ax = sl.x2 * 0.5f, ay = sl.y2 * 0.5f * fs;
        int sx = d.px(ay), sy = d.py(ax);
        uint16_t c = key[s] ? KEY_COLS[key[s]] : col::lgray;
        if (sa.act == SA_ROUTE || sa.act == SA_BLOCK_RELEASE) {
            const RouteDef& R = g_routes[sa.route];
            float in_sign;
            bool back = ax < -2.5f && fabsf(ay) < 4.0f;
            if (back) {
                int sd = fabsf(ay) > 0.5f ? (ay > 0 ? 1 : -1) : -1;
                if (sa.side) sd = sa.side * (int)fs;
                in_sign = -(float)sd;
            } else in_sign = ay > 0 ? -1.0f : 1.0f;
            int lx = sx, ly = sy, plx = sx, ply = sy;
            for (int k = 0; k < R.n && k < 4; k++) {
                float wx = ax + R.p[k][0] * 0.5f, wy = ay + R.p[k][1] * 0.5f * in_sign;
                int nx = d.px(wy), ny = d.py(wx);
                thick_line(d, lx, ly, nx, ny, c);
                plx = lx;
                ply = ly;
                lx = nx;
                ly = ny;
            }
            if (R.settle) fill_rect(rg_clamp(lx - 2, d.x0, d.x1 - 5), rg_clamp(ly - 1, d.y0, d.y1 - 3), 5, 3, c);
            else arrow_head(d, plx, ply, lx, ly, c);
            if (sa.act == SA_BLOCK_RELEASE) fill_rect(sx - 3, sy - 6, 7, 2, col::lgray);
        } else if (sa.act == SA_CARRY) {
            int hx = d.px(hole), hy = d.py(2.5f);
            if (P.run == RUN_TOSS || P.run == RUN_SWEEP) {
                int mx = d.px(hole * 1.3f), my = d.py(ax);
                thick_line(d, sx, sy, mx, my, col::orange);
                thick_line(d, mx, my, hx, hy, col::orange);
                arrow_head(d, mx, my, hx, hy, col::orange);
            } else {
                thick_line(d, sx, sy, hx, hy, col::orange);
                arrow_head(d, sx, sy, hx, hy, col::orange);
            }
        } else if (sa.act == SA_LEAD) {
            int hx = d.px(hole), hy = d.py(1.0f);
            clip_line(d, sx, sy, hx, hy, col::yellow);
            fill_rect(hx - 3, hy - 1, 7, 2, col::yellow);
        } else if (sa.act == SA_FAKE) {
            int fx = d.px(ay - 3.0f * (ay >= 0 ? 1 : -1)), fy = d.py(ax + 1.5f);
            for (int t = 0; t < 6; t++) if (t & 1) clip_line(d, sx + (fx - sx) * (t - 1) / 6, sy + (fy - sy) * (t - 1) / 6, sx + (fx - sx) * t / 6, sy + (fy - sy) * t / 6, col::lgray);
        } else {   // block
            fill_rect(sx - 3, sy - 5, 7, 2, col::lgray);
        }
        if (key[s]) key_dot(sx, sy, key[s]);
        else fill_circle(sx, sy, 3, run && sa.act == SA_CARRY ? col::orange : col::lgray);
    }
    if (P.kind == PK_QBRUN) {
        int hx = d.px(hole), hy = d.py(2.5f);
        thick_line(d, d.px(0), d.py(qbx), hx, hy, col::orange);
        arrow_head(d, d.px(0), d.py(qbx), hx, hy, col::orange);
    }
    if (P.qb == QB_BOOT) {
        int bx = d.px(-6.0f * fs), by = d.py(-5.0f);
        clip_line(d, d.px(0), d.py(qbx), bx, by, col::white);
    }
}

static void zone_shape(const Diag& d, const ZoneDef& z, float ds) {
    int zx = d.px(z.y2 * 0.5f * ds), zy = d.py(z.x2 * 0.5f);
    int rx = (int)(z.r2 * 0.5f * d.sx), ry = (int)(z.r2 * 0.5f * d.sy * 0.6f);
    uint16_t c = z.deep ? rgb565(60, 120, 255) : rgb565(250, 210, 40);
    // dotted ellipse outline
    for (int a = 0; a < 32; a++) {
        float t = a * (2 * RG_PI / 32);
        int x = zx + (int)(cosf(t) * rx), y = zy + (int)(sinf(t) * ry);
        if (d.inside(x, y)) { pset(x, y, c); if (d.inside(x + 1, y)) pset(x + 1, y, c); }
    }
}

void PlayCallUI::draw_defense_diagram(int play, int x, int y, int w, int h) {
    Diag d;
    frame(x, y, w, h, d);
    const DefPlay& P = g_def_plays[play];
    const DefFormation& F = g_def_forms[P.form];
    float ds = flip ? -1.0f : 1.0f;
    // ghost offense: a standard 2x2 look
    static const float OLY[5] = {2.4f, 1.2f, 0.0f, -1.2f, -2.4f};
    for (int k = 0; k < 5; k++) fill_rect(d.px(OLY[k]) - 2, d.py(-0.7f) - 2, 5, 5, rgb565(110, 110, 120));
    static const float RK_Y[RK_COUNT] = {20.0f, 13.0f, 7.0f, -20.0f, -13.0f, -7.0f, 0.0f};
    static const float RK_X[RK_COUNT] = {0, -1, -1, 0, -1, -1, -5};
    for (int k = 0; k < RK_COUNT; k++) {
        if (k == RK_L3 || k == RK_R3) continue;
        fill_circle(d.px(RK_Y[k]), d.py(RK_X[k]), 2, rgb565(110, 110, 120));
    }
    for (int s = 0; s < 11; s++) {
        const DefSlot& sl = F.s[s];
        float sx, sy;
        if (sl.align == AL_OVER) {
            int key = ds < 0 ? rec_key_mirror(sl.y2) : sl.y2;
            sy = RK_Y[key] + (RK_Y[key] > 0 ? -0.6f : 0.6f);
            sx = sl.x2 * 0.5f;
        } else {
            sy = sl.y2 * 0.5f * ds;
            sx = sl.x2 * 0.5f;
        }
        int px = d.px(sy), py = d.py(sx + 0.8f);
        const DefAssign& a = P.a[s];
        uint16_t c = col::white;
        switch (a.act) {
        case DA_RUSH: case DA_CONTAIN: {
            c = rgb565(255, 80, 60);
            float gy = a.act == DA_CONTAIN ? sy + (sy > 0 ? 2.0f : -2.0f) : a.param * 0.5f * ds;
            int tx = d.px(gy), ty = d.py(-3.0f);
            thick_line(d, px, py, tx, ty, c);
            arrow_head(d, px, py, tx, ty, c);
            break;
        }
        case DA_BLITZ: {
            c = col::orange;
            int tx = d.px(a.param * 0.5f * ds), ty = d.py(-4.0f);
            thick_line(d, px, py, tx, ty, c);
            arrow_head(d, px, py, tx, ty, c);
            break;
        }
        case DA_ZONE: {
            int z = ds < 0 ? zone_mirror(a.param) : a.param;
            const ZoneDef& zd = g_zones[rg_clamp(z, 0, Z_COUNT - 1)];
            c = zd.deep ? rgb565(60, 120, 255) : rgb565(250, 210, 40);
            zone_shape(d, zd, 1.0f);
            clip_line(d, px, py, d.px(zd.y2 * 0.5f), d.py(zd.x2 * 0.5f), c);
            break;
        }
        case DA_MAN: {
            int key = ds < 0 ? rec_key_mirror(a.param) : a.param;
            key = rg_clamp(key, 0, RK_COUNT - 1);
            c = rgb565(200, 120, 255);
            clip_line(d, px, py, d.px(RK_Y[key]), d.py(RK_X[key]), c);
            break;
        }
        case DA_SPY:
            c = rgb565(80, 220, 240);
            clip_line(d, px, py, d.px(0), d.py(-3.5f), c);
            break;
        default: break;
        }
        // defenders drawn as an X-ish marker
        fill_circle(px, py, 3, 0);
        fill_circle(px, py, 2, c);
    }
}

// --------------------------------------------------------------- drawing
void PlayCallUI::draw(const Match& m) {
    const int PY = 98, PH = SCREEN_H - 14 - PY;   // down to the footer: covers the scoreboard strip
    tint_rect(0, PY, SCREEN_W, MATCH_VIEW_H - PY, rgb565(6, 10, 24), 225);
    // below the 3D view the frame holds the last scoreboard: paint it over solid
    fill_rect(0, MATCH_VIEW_H, SCREEN_W, PY + PH - MATCH_VIEW_H, rgb565(6, 10, 24));
    hline(0, SCREEN_W - 1, PY, col::gold);
    int user = m.cfg.user_team < 0 ? 0 : m.cfg.user_team;
    const TeamInfo& ti = g_teams[m.cfg.team[user]];
    // title strip: team band on the left, compact score / clock on the right
    // (the scoreboard strip is replaced by key hints while calling plays)
    char sc[48], clk[12];
    clock_str(m.gs.clock, clk, sizeof clk);
    snprintf(sc, sizeof sc, "%s %d  %s %d  %s %s", g_teams[m.cfg.team[1]].abbr, m.gs.score[1], g_teams[m.cfg.team[0]].abbr,
             m.gs.score[0], quarter_str(m.gs.quarter), clk);
    int sw = text_width(sc) + 10;
    gradient_v(0, PY - 14, SCREEN_W - sw, 14, ti.primary, c565_scale(ti.primary, 150));
    fill_rect(SCREEN_W - sw, PY - 14, sw, 14, rgb565(10, 12, 22));
    text(SCREEN_W - sw + 5, PY - 11, sc, col::white);
    const char* title = audible ? "AUDIBLE" : (mode == M_KICKOFF ? "KICKING" : (side == 0 ? "OFFENSE" : "DEFENSE"));
    text_shadow(5, PY - 11, title, col::white);
    char sit[48], dn[20], spot[20];
    down_str(m.gs, dn, sizeof dn);
    if (m.gs.phase == PH_PLAY) {
        int pos = m.gs.possession;
        spot_str(m.gs, g_teams[m.cfg.team[pos]].abbr, g_teams[m.cfg.team[1 - pos]].abbr, spot, sizeof spot);
        snprintf(sit, sizeof sit, "%s  %s", dn, spot);
    } else snprintf(sit, sizeof sit, "%s", dn);
    text_shadow(62, PY - 11, sit, col::yellow);

    if (mode == M_KICKOFF || (mode == M_PAT && !two_point)) {
        static const char* ko[2] = {"KICKOFF", "ONSIDE KICK"};
        static const char* pat[2] = {"EXTRA POINT", "GO FOR TWO"};
        const char** items = mode == M_KICKOFF ? ko : pat;
        for (int i = 0; i < 2; i++) ui::menu_row(60, PY + 22 + i * 18, 200, items[i], list.sel == i);
        text_center(160, PY + 66, mode == M_KICKOFF ? "AFTER THE CALL: AIM, POWER, ACCURACY" : "TWO POINTS FROM THE 2-YARD LINE", col::lgray, 1, false);
        ui::footer("ENTER SELECT  \x80\x81 CHOOSE");
        return;
    }
    // formation tabs
    int nf = two_point ? OF_COUNT : nforms();
    const char* fname = special_tab() ? "SPECIAL TEAMS" : (side == 0 ? g_off_forms[form].name : g_def_forms[form].name);
    char fb[48];
    snprintf(fb, sizeof fb, "\x82 %s \x83", fname);
    text_center(66, PY + 4, fb, col::white, 1, false);
    for (int i = 0; i < nf; i++) fill_rect(8 + i * (116 / nf), PY + 13, 116 / nf - 2, 2, i == form ? col::gold : col::panel2);
    // play list
    for (int r = 0; r < list.rows && list.top + r < n; r++) {
        int i = list.top + r;
        int yy = PY + 18 + r * 11;
        bool sel = i == list.sel;
        if (sel) fill_rect(2, yy - 1, 126, 11, col::gold);
        const char* nm;
        char buf[28];
        if (special_tab()) {
            nm = SP_NAMES[plays[i]];
            if (plays[i] == SP_FG && m.gs.phase == PH_PLAY) {
                snprintf(buf, sizeof buf, "FIELD GOAL (%d)", (int)(100 - m.gs.los + 17 + 0.5f));
                nm = buf;
            }
        } else nm = side == 0 ? g_off_plays[plays[i]].name : g_def_plays[plays[i]].name;
        text(6, yy + 1, nm, sel ? col::black : col::white);
        if (!special_tab() && side == 0) {
            const OffPlay& P = g_off_plays[plays[i]];
            const char* tag = (P.kind == PK_RUN || P.kind == PK_QBRUN) ? "RUN" : (P.kind == PK_PA ? "PA" : (P.kind == PK_SCREEN ? "SCR" : "PASS"));
            text_right(126, yy + 1, tag, sel ? col::dgray : (P.kind == PK_RUN || P.kind == PK_QBRUN ? col::orange : col::cyan));
        } else if (!special_tab()) {
            const DefPlay& P = g_def_plays[plays[i]];
            text_right(126, yy + 1, P.blitz ? "BLITZ" : (P.man ? "MAN" : "ZONE"), sel ? col::dgray : (P.blitz ? col::orange : col::cyan));
        }
    }
    ui::scroll_bar(129, PY + 17, 88, list.top, list.rows, n);
    // diagram
    int dx = 136, dy = PY + 4, dw = 180, dh = 100;
    if (n > 0) {
        if (special_tab()) {
            ui::panel(dx, dy, dw, dh);
            static const char* desc[SP_COUNT][3] = {
                {"PUNT THE BALL AWAY", "USE THE KICK METER", "FOR DISTANCE"},
                {"ATTEMPT A FIELD GOAL", "AIM, POWER, ACCURACY", "DISTANCE INCLUDES 17 YDS"},
                {"TAKE A KNEE", "RUNS THE CLOCK", "LOSES A YARD"},
                {"SPIKE THE BALL", "STOPS THE CLOCK", "COSTS A DOWN"}};
            for (int k = 0; k < 3; k++) text_center(dx + dw / 2, dy + 30 + k * 14, desc[plays[list.sel]][k], k ? col::lgray : col::yellow, 1, false);
        } else if (side == 0) {
            draw_offense_diagram(plays[list.sel], dx, dy, dw, dh);
        } else {
            draw_defense_diagram(plays[list.sel], dx, dy, dw, dh);
        }
        if (flip && !special_tab()) text(dx + 3, dy + 3, "FLIPPED", col::yellow);
    }
    if (side == 0 && !special_tab()) text_right(dx + dw - 3, dy + 3, rec_numbering ? "KEYS BY ROLE" : "KEYS L-R", col::lgray);
    // timeouts / hints
    char tb[24];
    snprintf(tb, sizeof tb, "T/O %d", m.gs.timeouts[user]);
    text(dx, PY + PH - 12, tb, col::lgray);
    if (side == 1) {
        text(dx + 40, PY + PH - 12, "\x84", rgb565(255, 80, 60));
        text(dx + 48, PY + PH - 12, "RUSH", col::lgray);
        text(dx + 80, PY + PH - 12, "\x84", rgb565(60, 120, 255));
        text(dx + 88, PY + PH - 12, "DEEP", col::lgray);
        text(dx + 120, PY + PH - 12, "\x84", rgb565(250, 210, 40));
        text(dx + 128, PY + PH - 12, "UNDER", col::lgray);
    }
    if (audible) ui::footer("ENTER AUDIBLE  \x82\x83 FORMATION  F FLIP  ESC CANCEL");
    else if (side == 0 && m.gs.phase == PH_PLAY) ui::footer("ENTER CALL  \x82\x83 FORM  F FLIP  P PUNT  G FG  T TIMEOUT");
    else ui::footer("ENTER CALL  \x82\x83 FORMATION  F FLIP  T TIMEOUT");
}
