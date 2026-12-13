// Match core: play calling flow, personnel, alignment, snap, live-play
// update, physics, blocking engagements, ball, catches, tackles, play end.
#include "match.h"
#include "../platform/input.h"
#include "../entities/stadium.h"

Match g_match;
static Player s_dummy;

static inline float A(const FieldPlayer& f, int a) { return (float)f.P->a[a]; }
static inline float dist2(const Vec2& a, const Vec2& b) { return (a - b).len2(); }

Vec2 Match::world(float xr, float yr) const { return Vec2(los_x + dir * xr, ball_y + dir * yr); }
Vec2 Match::rel(const Vec2& w) const { return Vec2((w.x - los_x) * dir, (w.y - ball_y) * dir); }

int Match::roster_index(int team, int pid) const {
    const TeamRoster& r = cfg.league->rosters[cfg.team[team]];
    for (int i = 0; i < r.count; i++) if (r.ids[i] == pid) return i;
    return -1;
}

int Match::nearest_player_to(const Vec2& p, int team, float* d, int exclude) const {
    int best = -1;
    float bd = 1e9f;
    for (int i = 0; i < NFP; i++) {
        if (i == exclude || fp[i].pid < 0) continue;
        if (team >= 0 && fp[i].team != team) continue;
        float q = dist2(fp[i].p, p);
        if (q < bd) { bd = q; best = i; }
    }
    if (d) *d = sqrtf(bd);
    return best;
}

int Match::nearest_opponent(int i, float* d) const {
    int best = -1;
    float bd = 1e9f;
    for (int j = 0; j < NFP; j++) {
        if (fp[j].team == fp[i].team || fp[j].pid < 0) continue;
        float q = dist2(fp[j].p, fp[i].p);
        if (q < bd) { bd = q; best = j; }
    }
    if (d) *d = sqrtf(bd);
    return best;
}

void Match::notify(int kind, const char* text, const char* sub) {
    // newest notice goes first; keep at most three
    for (int i = 2; i > 0; i--) notes[i] = notes[i - 1];
    Notice& n = notes[0];
    n.kind = (uint8_t)kind;
    snprintf(n.text, sizeof n.text, "%s", text);
    snprintf(n.sub, sizeof n.sub, "%s", sub ? sub : "");
    n.t = 2.6f;
    switch (kind) {
    case N_TOUCHDOWN: case N_GAME_WINNER: case N_FIELD_GOAL: n.color = rgb565(255, 220, 40); break;
    case N_INTERCEPTION: case N_FUMBLE: case N_TURNOVER: case N_TURNOVER_DOWNS: case N_SAFETY: n.color = rgb565(255, 80, 60); break;
    case N_PENALTY: case N_FLAG: case N_DELAY: n.color = rgb565(255, 230, 0); break;
    case N_SACK: case N_BIG_HIT: n.color = rgb565(255, 140, 40); break;
    case N_FIRST_DOWN: case N_COMPLETE: case N_EXTRA_POINT: case N_TWO_POINT: n.color = rgb565(120, 255, 120); break;
    default: n.color = rgb565(255, 255, 255); break;
    }
    if (nnotes < 3) nnotes++;
}

static bool s_off_ready, s_def_ready;   // play calls submitted for the next snap

// ------------------------------------------------------------------ start
void Match::start(const MatchSetup& s) {
    memset((void*)this, 0, sizeof *this);
    rig = CameraRig();
    cfg = s;
    rng = Rng(s.seed ? s.seed : 0xC0FFEEu);
    for (int a = 0; a < AT_COUNT; a++) s_dummy.a[a] = 50;
    s_dummy.pos = P_WR;
    for (int t = 0; t < 2; t++) team_uniform(cfg.team[t], cfg.uni[t], uni[t]);
    int recv = rng.range(0, 1);
    rules_init(gs, cfg.qtr_len_s, recv, cfg.playoff, rng.next());
    stats.reset();
    for (int t = 0; t < 2; t++)
        for (int i = 0; i < ROSTER_MAX; i++) { stamina[t][i] = 1.0f; injured[t][i] = 0; }
    for (int i = 0; i < NFP; i++) { fp[i].pid = -1; fp[i].P = &s_dummy; fp[i].eng = -1; fp[i].tgt = -1; }
    cam_mode = cfg.camera;
    carrier = -1;
    user_idx = -1;
    phase = MP_CALL;
    ball.state = BS_DEAD;
    ball_y = FIELD_W * 0.5f;
    // frame the opening kickoff while it is being called
    off_team = gs.possession;
    def_team = 1 - off_team;
    dir = team_dir(gs, off_team);
    los_x = ::los_x(gs);
    ball.p = Vec3f(los_x, ball_y, 0);
    show_play_art = true;
    s_off_ready = s_def_ready = false;
    char buf[44];
    snprintf(buf, sizeof buf, "%s WIN THE TOSS", g_teams[cfg.team[recv]].name);
    notify(N_KICKOFF, buf, "AND WILL RECEIVE");
    stadium::set_excitement(0.3f);
}

// Invariants of a running match. Checked every step in debug builds.
void Match::check_invariants() const {
#ifdef RG_DEBUG
    RG_CHECK(carrier >= -1 && carrier < NFP);
    RG_CHECK(user_idx >= -1 && user_idx < NFP);
    RG_CHECK(qb >= -1 && qb < NFP);
    RG_CHECK(gs.possession == 0 || gs.possession == 1);
    RG_CHECK(off_team == 0 || off_team == 1);
    RG_CHECK(gs.down >= 1 && gs.down <= 4);
    RG_CHECK(gs.clock >= 0.0f && gs.clock <= (float)gs.qtr_len + 0.01f);
    RG_CHECK(gs.score[0] >= 0 && gs.score[1] >= 0);
    RG_CHECK(gs.timeouts[0] <= 3 && gs.timeouts[1] <= 3);
    RG_CHECK(gs.los >= -1.0f && gs.los <= 101.0f);
    RG_CHECK(ball.p.x == ball.p.x && ball.p.y == ball.p.y && ball.p.z == ball.p.z);   // not NaN
    for (int i = 0; i < NFP; i++) {
        const FieldPlayer& f = fp[i];
        RG_CHECK(f.p.x == f.p.x && f.p.y == f.p.y);
        RG_CHECK(f.p.x > -40.0f && f.p.x < 140.0f && f.p.y > -40.0f && f.p.y < FIELD_W + 40.0f);   // end lines at -10 and 110
        RG_CHECK(f.eng >= -1 && f.eng < NFP);
    }
    if (carrier >= 0) RG_CHECK(ball.state == BS_HELD);
#endif
}

// ------------------------------------------------------------ play calls

bool Match::needs_user_call() const { return phase == MP_CALL && user_side_call() >= 0 && !cpu_only; }

int Match::user_side_call() const {
    if (phase != MP_CALL || cfg.user_team < 0 || cpu_only) return -1;
    int off = gs.possession;
    if (!s_off_ready && cfg.user_team == off) return 0;
    if (s_off_ready && !s_def_ready && cfg.user_team != off) {
        bool needs = gs.phase != PH_KICKOFF &&
                     (call.kind == CALL_PLAY || call.kind == CALL_2PT || call.kind == CALL_KNEEL || call.kind == CALL_SPIKE);
        if (needs) return 1;
    }
    return -1;
}

void Match::submit_call(const PlayCall& c) {
    int side = user_side_call();
    if (side == 0) {
        call.kind = c.kind;
        call.off_play = c.off_play;
        call.flip = c.flip;
        s_off_ready = true;
    } else if (side == 1) {
        call.def_play = c.def_play;
        call.def_flip = c.def_flip;
        s_def_ready = true;
    }
}

bool Match::can_audible() const {
    if (phase != MP_PRESNAP || cpu_only || cfg.user_team < 0 || audibles >= 3) return false;
    if (gs.phase != PH_PLAY && gs.phase != PH_PAT) return false;
    return call.kind == CALL_PLAY || call.kind == CALL_2PT;
}

bool Match::audible(const PlayCall& c) {
    if (!can_audible()) return false;
    bool off = cfg.user_team == off_team;
    if (off) {
        if (c.off_play < 0 || c.off_play >= num_off_plays()) return false;
        call.off_play = c.off_play;
        call.flip = c.flip;
    } else {
        if (c.def_play < 0 || c.def_play >= num_def_plays()) return false;
        call.def_play = c.def_play;
        call.def_flip = c.def_flip;
    }
    setup_scrimmage();
    // the whole unit shifts into the new alignment
    for (int i = 0; i < NFP; i++) {
        FieldPlayer& f = fp[i];
        f.p = f.anchor;
        f.v = Vec2(0, 0);
        f.st = S_SET;
        f.face = is_offense(i) ? (dir > 0 ? 0.0f : RG_PI) : (dir > 0 ? RG_PI : 0.0f);
    }
    user_idx = -1;
    if (off) user_idx = 0;
    else pick_user_player(true);
    for (int i = 0; i < NFP; i++) fp[i].user = i == user_idx;
    audibles++;
    notify(N_NONE, off ? "AUDIBLE" : "DEFENSIVE AUDIBLE", off ? g_off_plays[call.off_play].name : g_def_plays[call.def_play].name);
    return true;
}

void Match::cpu_call(int side, PlayCall& c) {
    int team = side == 0 ? gs.possession : 1 - gs.possession;
    int lt = cfg.team[team];
    const TeamInfo& ti = g_teams[lt];
    int diff_score = gs.score[team] - gs.score[1 - team];
    bool late = gs.quarter >= 4;
    if (side == 0) {
        c.flip = rng.chance(0.5f);
        if (gs.phase == PH_KICKOFF) {
            bool onside = late && gs.clock < 150 && diff_score < 0 && diff_score >= -16 && !gs.safety_kick;
            c.kind = onside ? CALL_ONSIDE : CALL_KICKOFF;
            return;
        }
        if (gs.phase == PH_PAT) {
            // two-point chart for the obvious cases
            int d = diff_score + 6 * 0;   // score already includes the touchdown
            bool go2 = late && gs.clock < 600 && (d == -2 || d == 1 || d == -5 || d == -10 || d == 5);
            if (go2) {
                c.kind = CALL_2PT;
                Situation s = {1, 2, 98, gs.quarter, (int)gs.clock, diff_score, gs.qtr_len};
                c.off_play = (int16_t)ai_pick_offense(s, ti.off_style, cfg.difficulty, rng, &c.flip);
            } else c.kind = CALL_XP;
            return;
        }
        float togo = gs.fd - gs.los;
        // kneel out the clock with the lead
        float clock_need = gs.clock - (4 - gs.down) * 40.0f + gs.timeouts[1 - team] * 38.0f;
        if (late && diff_score > 0 && gs.clock_running && clock_need <= 0) { c.kind = CALL_KNEEL; return; }
        if ((gs.quarter == 2 || gs.quarter >= 4) && diff_score <= 0 && gs.clock_running && gs.clock < 25 && gs.clock > 3 &&
            gs.down < 4 && gs.timeouts[team] == 0) {
            c.kind = CALL_SPIKE;
            return;
        }
        if (gs.down == 4) {
            float kick_dist = 100.0f - gs.los + 17.0f;
            int kp = depth_player(*cfg.league, lt, P_K, 0);
            float range = 38.0f + (kp >= 0 ? cfg.league->players[kp].a[AT_KPW] : 60) * 0.2f;
            bool must_go = late && diff_score < 0 && (diff_score < -3 || gs.clock < 120);
            bool fg_ok = kick_dist <= range && !(late && diff_score < -3 && gs.clock < 240);
            if (!must_go || (fg_ok && diff_score >= -3 && diff_score <= 0 && late)) {
                if (fg_ok && !(togo <= 1.0f && gs.los >= 92)) { c.kind = CALL_FG; return; }
                bool go = (togo <= 1.0f && gs.los >= 45) || (togo <= 2.0f && gs.los >= 60 && !fg_ok);
                if (!go) { c.kind = CALL_PUNT; return; }
            }
        }
        if ((gs.quarter == 2 || gs.quarter >= 4) && gs.clock <= 4 && gs.down < 4) {
            float kick_dist = 100.0f - gs.los + 17.0f;
            if (kick_dist <= 55 && (gs.quarter == 2 || (diff_score >= -3 && diff_score <= 0))) { c.kind = CALL_FG; return; }
        }
        c.kind = CALL_PLAY;
        Situation s = {gs.down, (int)(togo + 0.5f), (int)gs.los, gs.quarter, (int)gs.clock, diff_score, gs.qtr_len};
        c.off_play = (int16_t)ai_pick_offense(s, ti.off_style, cfg.difficulty, rng, &c.flip);
    } else {
        float togo = gs.fd - gs.los;
        Situation s = {gs.down, (int)(togo + 0.5f), (int)gs.los, gs.quarter, (int)gs.clock, -diff_score, gs.qtr_len};
        int hint = (call.kind == CALL_PLAY || call.kind == CALL_2PT) ? (int)g_off_plays[call.off_play].form : (int)OF_SINGLEBACK;
        if (gs.phase == PH_PAT) s.yardline = 98;
        c.def_play = (int16_t)ai_pick_defense(s, ti.def_style, cfg.difficulty, rng, hint);
        c.def_flip = false;
    }
}

bool Match::call_timeout(int team) {
    if (phase == MP_LIVE || phase == MP_DEAD) return false;
    if (!rules_timeout(gs, team)) return false;
    char b[44];
    snprintf(b, sizeof b, "TIMEOUT %s", g_teams[cfg.team[team]].abbr);
    char s2[44];
    snprintf(s2, sizeof s2, "%d LEFT", gs.timeouts[team]);
    notify(N_TIMEOUT, b, s2);
    if (phase == MP_PRESNAP) play_clock = 25;
    return true;
}

// ---------------------------------------------------------- personnel
int Match::choose_personnel(int team, int pos, int depth, bool* used) {
    (void)depth;
    League& L = *cfg.league;
    int lt = cfg.team[team];
    const TeamRoster& r = L.rosters[lt];
    int tired = -1;
    for (int d = 0; d < DEPTH_N; d++) {
        int id = depth_player(L, lt, pos, d);
        if (id < 0) continue;
        int ri = roster_index(team, id);
        if (ri < 0 || used[ri] || injured[team][ri]) continue;
        if (cfg.fatigue && cfg.sub_threshold > 0 && stamina[team][ri] < cfg.sub_threshold) {
            if (tired < 0) tired = ri;
            continue;
        }
        used[ri] = true;
        return id;
    }
    if (tired >= 0) { used[tired] = true; return r.ids[tired]; }
    // anyone left: best rating at the spot
    int best = -1, bs = -1;
    for (int i = 0; i < r.count; i++) {
        if (used[i] || injured[team][i]) continue;
        int s = ovr_at(L.players[r.ids[i]], pos);
        if (s > bs) { bs = s; best = i; }
    }
    if (best < 0) {
        for (int i = 0; i < r.count; i++) if (!used[i]) { best = i; break; }
        if (best < 0) best = 0;
    }
    used[best] = true;
    return r.ids[best];
}

void Match::place_player(int i, int team, int pid, int pos, float xr, float yr) {
    FieldPlayer& f = fp[i];
    float st = 1.0f;
    int8_t ri = -1;
    if (pid >= 0) {
        ri = (int8_t)roster_index(team, pid);
        if (ri >= 0) st = stamina[team][ri];
    }
    Pose keep = f.pose;
    memset((void*)&f, 0, sizeof f);
    f.pose = keep;
    f.pid = (int16_t)pid;
    f.team = (int8_t)team;
    f.roster_idx = ri;
    f.P = pid >= 0 ? &cfg.league->players[pid] : &s_dummy;
    f.pos = (uint8_t)pos;
    f.body = (uint8_t)body_for_pos(pos);
    f.number = f.P->number;
    f.skin = f.P->skin;
    f.top = 3.6f + A(f, AT_SPD) * 0.062f;
    f.acc = 5.0f + A(f, AT_ACC) * 0.085f;
    f.stamina = st;
    f.anchor = world(xr, yr);
    f.anchor.y = rg_clamp(f.anchor.y, 0.6f, FIELD_W - 0.6f);
    f.p = f.anchor;
    f.eng = -1;
    f.tgt = -1;
    f.last_eng = -1;
    f.face = (i < DEF0) == true ? (dir > 0 ? 0.0f : RG_PI) : (dir > 0 ? RG_PI : 0.0f);
    f.phase = rng.frange(0, 6.28f);
    f.anim = A_IDLE;
}

static const float OL_Y[5] = {2.4f, 1.2f, 0.0f, -1.2f, -2.4f};

// Route waypoints (world) for player i aligned at (xr, yr).
static void build_route(Match& m, FieldPlayer& f, int route, int side_hint, float xr, float yr) {
    f.route = (uint8_t)route;
    f.wp = 0;
    f.route_done = false;
    const RouteDef& R = g_routes[route];
    f.nwp = R.n;
    f.settle = R.settle != 0;
    float in_sign;
    bool back = xr < -2.5f && fabsf(yr) < 4.0f;
    if (back) {
        int side = fabsf(yr) > 0.5f ? (yr > 0 ? 1 : -1) : (side_hint ? side_hint : -1);
        if (side_hint) side = side_hint;
        in_sign = -(float)side;
        f.side = (int8_t)side;
    } else {
        in_sign = yr > 0 ? -1.0f : 1.0f;
        f.side = (int8_t)(yr > 0 ? 1 : -1);
    }
    for (int k = 0; k < R.n && k < 4; k++) {
        float wx = xr + R.p[k][0] * 0.5f;
        float wy = yr + R.p[k][1] * 0.5f * in_sign;
        Vec2 w = m.world(wx, wy);
        w.y = rg_clamp(w.y, 1.0f, FIELD_W - 1.0f);
        w.x = rg_clamp(w.x, -9.0f, 109.0f);   // routes end at the back of the end zone
        f.wps[k] = w;
    }
}

void Match::setup_scrimmage() {
    bool used[2][ROSTER_MAX];
    memset(used, 0, sizeof used);
    const OffPlay* op = 0;
    int form = OF_SINGLEBACK;
    if (call.kind == CALL_PLAY || call.kind == CALL_2PT) {
        op = &g_off_plays[rg_clamp((int)call.off_play, 0, num_off_plays() - 1)];
        form = op->form;
    } else if (call.kind == CALL_KNEEL || call.kind == CALL_SPIKE) {
        form = call.kind == CALL_KNEEL ? OF_IFORM : OF_SINGLEBACK;
    }
    const OffFormation& F = g_off_forms[form];
    float fs = call.flip ? -1.0f : 1.0f;
    int off = off_team, def = def_team;
    // QB
    float qbx = F.qb == QA_UNDER ? -1.0f : (F.qb == QA_GUN ? -5.0f : -4.0f);
    place_player(0, off, choose_personnel(off, P_QB, 0, used[off]), P_QB, qbx, 0);
    fp[0].job = J_QB;
    qb = 0;
    // offensive line
    for (int k = 0; k < 5; k++) {
        int pos = P_LT + k;
        place_player(1 + k, off, choose_personnel(off, pos, 0, used[off]), pos, k == 2 ? -0.55f : -0.75f, OL_Y[k]);
    }
    // skill players (WRs picked first so the best receivers stay receivers)
    static const uint8_t prio[4] = {P_WR, P_HB, P_TE, P_FB};
    int pids[5];
    for (int pr = 0; pr < 4; pr++)
        for (int s = 0; s < 5; s++)
            if (F.sk[s].pos == prio[pr]) pids[s] = choose_personnel(off, F.sk[s].pos, F.sk[s].depth, used[off]);
    for (int s = 0; s < 5; s++) {
        const SkillSlot& sl = F.sk[s];
        place_player(6 + s, off, pids[s], sl.pos, sl.x2 * 0.5f, sl.y2 * 0.5f * fs);
        fp[6 + s].eligible = true;
    }
    // jobs
    is_run_play = op && (op->kind == PK_RUN || op->kind == PK_QBRUN);
    for (int k = 1; k <= 5; k++) fp[k].job = (op && !is_run_play) || !op ? J_PASS_BLOCK : J_RUN_BLOCK;
    if (op && op->kind == PK_SCREEN) for (int k = 1; k <= 5; k++) fp[k].job = J_PASS_BLOCK;
    if (op && (op->run == RUN_POWER || op->run == RUN_COUNTER || op->run == RUN_SWEEP)) {
        float hole = op->hole2 * 0.5f * fs;
        int puller = hole < 0 ? 2 : 4;   // backside guard pulls
        fp[puller].job = J_PULL;
    }
    for (int s = 0; s < 5; s++) {
        FieldPlayer& f = fp[6 + s];
        Vec2 r = rel(f.anchor);
        if (!op) { f.job = J_PASS_BLOCK; continue; }
        const SkillAssign& sa = op->sk[s];
        int side = sa.side * (int)fs;
        switch (sa.act) {
        case SA_ROUTE: f.job = J_ROUTE; build_route(*this, f, sa.route, side, r.x, r.y); break;
        case SA_BLOCK: f.job = is_run_play ? J_RUN_BLOCK : J_PASS_BLOCK; break;
        case SA_CARRY: f.job = J_CARRY; break;
        case SA_LEAD: f.job = J_LEAD; break;
        case SA_FAKE: f.job = J_FAKE; break;
        default: f.job = J_BLOCK_RELEASE; build_route(*this, f, sa.route, side, r.x, r.y); f.release_t = 1.3f; break;
        }
    }

    // ------------------------------------------------------- defense
    const DefPlay& dp = g_def_plays[rg_clamp((int)call.def_play, 0, num_def_plays() - 1)];
    const DefFormation& DF = g_def_forms[dp.form];
    // receiver keys by alignment
    int key_rec[RK_COUNT];
    for (int k = 0; k < RK_COUNT; k++) key_rec[k] = -1;
    {
        int left[5], right[5], nl = 0, nr = 0, back = -1;
        for (int s = 0; s < 5; s++) {
            int i = 6 + s;
            Vec2 r = rel(fp[i].anchor);
            if (r.x < -2.5f && fabsf(r.y) < 4.0f) {
                if (back < 0 || fp[i].pos == P_HB) back = i;
                continue;
            }
            if (r.y >= 0) left[nl++] = i; else right[nr++] = i;
        }
        for (int a = 0; a < nl; a++)
            for (int b = a + 1; b < nl; b++)
                if (rel(fp[left[b]].anchor).y > rel(fp[left[a]].anchor).y) rg_swap(left[a], left[b]);
        for (int a = 0; a < nr; a++)
            for (int b = a + 1; b < nr; b++)
                if (rel(fp[right[b]].anchor).y < rel(fp[right[a]].anchor).y) rg_swap(right[a], right[b]);
        for (int k = 0; k < 3; k++) {
            if (k < nl) key_rec[RK_L1 + k] = left[k];
            if (k < nr) key_rec[RK_R1 + k] = right[k];
        }
        key_rec[RK_B1] = back;
    }
    // strength: the defense rotates its strong-side players toward the side with more receivers
    float strength = 0;
    for (int s = 0; s < 5; s++) {
        Vec2 r = rel(fp[6 + s].anchor);
        if (r.x < -2.5f && fabsf(r.y) < 4.0f) continue;
        strength += (r.y > 0 ? 1.0f : -1.0f) * (fp[6 + s].pos == P_TE ? 1.5f : 1.0f);
    }
    float ds = strength > 0.6f ? -1.0f : 1.0f;   // plays are drawn with the strength to the right
    if (call.def_flip) ds = -ds;
    bool press = dp.man && (g_teams[cfg.team[def]].def_style == DS_MAN_PRESS || (cfg.difficulty == 2 && rng.chance(0.4f)));
    bool man_taken[NFP];
    memset(man_taken, 0, sizeof man_taken);
    int dpids[11];
    for (int k = 0; k < 11; k++) dpids[k] = choose_personnel(def, DF.s[k].pos, DF.s[k].depth, used[def]);
    for (int k = 0; k < 11; k++) {
        const DefSlot& sl = DF.s[k];
        float x = sl.x2 * 0.5f, y = sl.y2 * 0.5f * ds;
        int over = -1;
        if (sl.align == AL_OVER) {
            int key = ds < 0 ? rec_key_mirror(sl.y2) : sl.y2;
            over = key_rec[key];
            if (over < 0) {   // nobody there: try the slot on the other side
                int alt = key == RK_L2 ? RK_R2 : (key == RK_R2 ? RK_L2 : (key == RK_L1 ? RK_L2 : RK_R2));
                if (key_rec[alt] >= 0 && !man_taken[key_rec[alt]]) over = key_rec[alt];
            }
            if (over >= 0) {
                Vec2 r = rel(fp[over].anchor);
                float shade = r.y > 0 ? -0.6f : 0.6f;
                y = r.y + shade;
                bool outside = (key == RK_L1 || key == RK_R1);
                x = (press && outside) ? 1.2f : x;
            } else {
                y = (key <= RK_L3 ? 1.0f : -1.0f) * (6.0f + 4.0f * (k & 1));
            }
        }
        place_player(DEF0 + k, def, dpids[k], sl.pos, x, y);
        FieldPlayer& f = fp[DEF0 + k];
        f.tgt = -1;
        DefAssign a = dp.a[k];
        if (ds < 0) {
            if (a.act == DA_ZONE) a.param = (int8_t)zone_mirror(a.param);
            else if (a.act == DA_MAN) a.param = (int8_t)rec_key_mirror(a.param);
            else a.param = (int8_t)-a.param;
        }
        switch (a.act) {
        case DA_RUSH: f.job = J_RUSH; f.rush_gap2 = a.param; break;
        case DA_BLITZ: f.job = J_BLITZ; f.rush_gap2 = a.param; break;
        case DA_CONTAIN: f.job = J_CONTAIN; f.rush_gap2 = a.param; break;
        case DA_SPY: f.job = J_SPY; break;
        case DA_ZONE: f.job = J_ZONE; f.zone = (uint8_t)a.param; break;
        case DA_MAN: {
            int r = key_rec[a.param];
            if (r < 0 && a.param != RK_B1) r = key_rec[RK_B1];
            if (r >= 0 && !man_taken[r]) {
                f.job = J_MAN;
                f.tgt = (int8_t)r;
                man_taken[r] = true;
            } else {
                f.job = J_ZONE;
                Vec2 rr = rel(f.anchor);
                f.zone = rr.x > 8 ? Z_DEEP_MID : (rr.y > 2 ? Z_HOOK_L : (rr.y < -2 ? Z_HOOK_R : Z_HOOK_M));
            }
            break;
        }
        }
        // linemen aligned over the ball get a 3-point stance, keep everyone onside
        if (rel(f.anchor).x < 0.9f) f.anchor = world(0.9f, rel(f.anchor).y);
        f.p = f.anchor;
    }
    rush_count = 0;
    for (int k = DEF0; k < NFP; k++)
        if (fp[k].job == J_RUSH || fp[k].job == J_BLITZ || fp[k].job == J_CONTAIN) rush_count++;
    assign_receiver_keys();
}

void Match::assign_receiver_keys() {
    int idx[5], n = 0;
    for (int s = 0; s < 5; s++) {
        FieldPlayer& f = fp[6 + s];
        f.rec_key = 0;
        if (f.job == J_ROUTE || f.job == J_BLOCK_RELEASE) idx[n++] = 6 + s;
    }
    if (cfg.rec_numbering == 0) {
        // left to right as seen from behind the offense
        for (int a = 0; a < n; a++)
            for (int b = a + 1; b < n; b++)
                if (rel(fp[idx[b]].anchor).y > rel(fp[idx[a]].anchor).y) rg_swap(idx[a], idx[b]);
    } else {
        // by role: WR1, WR2, then slot / TE, backs last
        for (int a = 0; a < n; a++)
            for (int b = a + 1; b < n; b++) {
                int ra = fp[idx[a]].pos == P_WR ? 0 : (fp[idx[a]].pos == P_TE ? 1 : 2);
                int rb = fp[idx[b]].pos == P_WR ? 0 : (fp[idx[b]].pos == P_TE ? 1 : 2);
                if (rb < ra || (rb == ra && idx[b] < idx[a])) rg_swap(idx[a], idx[b]);
            }
    }
    for (int k = 0; k < n; k++) fp[idx[k]].rec_key = (uint8_t)(k + 1);
}

// -------------------------------------------------------------- lineup
void Match::begin_lineup() {
    off_team = gs.possession;
    def_team = 1 - off_team;
    dir = team_dir(gs, off_team);
    los_x = ::los_x(gs);
    if (gs.phase == PH_KICKOFF || gs.phase == PH_PAT || call.kind == CALL_FG || call.kind == CALL_XP) {
        if (gs.phase != PH_PLAY) ball_y = FIELD_W * 0.5f;
    }
    // reset per-play state
    carrier = -1;
    last_carrier = -1;
    pass_thrown = handed_off = ball_crossed_los = sacked_flag = qb_scramble = false;
    is_kick = play_dead = pending_end = false;
    kick_caught = kick_fair = kick_touched_rec = kick_live = kick_onside = false;
    fg_resolved = false;
    flag_thrown = false;
    pen = Penalty();
    out = PlayOutcome();
    big_hit = false;
    hard_counts = 0;
    pass_target = -1;
    fumble_team = -1;
    fumbler = -1;
    kick_returner = -1;
    slide = false;
    pump_t = 0;
    read_idx = 0;
    read_t = 0;
    nreads = 0;
    snap_done = false;
    tackler_credit[0] = tackler_credit[1] = -1;
    memset(&meter, 0, sizeof meter);
    flag.active = false;
    user_on_offense = cfg.user_team == off_team && !cpu_only;

    if (gs.phase == PH_KICKOFF) {
        call.kind = call.kind == CALL_ONSIDE ? CALL_ONSIDE : CALL_KICKOFF;
        setup_kickoff();
    } else if (call.kind == CALL_PUNT) {
        setup_punt();
    } else if (call.kind == CALL_FG || call.kind == CALL_XP) {
        if (gs.phase == PH_PAT) rules_set_pat(gs, false);
        los_x = ::los_x(gs);
        setup_fg();
    } else {
        if (gs.phase == PH_PAT) {
            rules_set_pat(gs, true);
            los_x = ::los_x(gs);
            if (call.kind != CALL_2PT) call.kind = CALL_2PT;
        }
        setup_scrimmage();
    }
    // jog in from the huddle
    for (int i = 0; i < NFP; i++) {
        FieldPlayer& f = fp[i];
        if (f.pid < 0) continue;
        Vec2 h = is_offense(i) ? world(-7.0f, rel(f.anchor).y * 0.35f) : world(6.0f, rel(f.anchor).y * 0.6f);
        f.p = f.anchor * 0.45f + h * 0.55f;
        f.v = Vec2(0, 0);
        f.st = S_NORMAL;
    }
    phase = MP_LINEUP;
    phase_t = 0;
    play_clock = gs.phase == PH_KICKOFF ? 99.0f : 20.0f;
    presnap_wait = rng.frange(1.0f, 2.6f);
    if (gs.quarter >= 4 || gs.quarter == 2) {
        int diff = gs.score[off_team] - gs.score[def_team];
        if (diff < 0 && gs.clock < 150) presnap_wait = 0.5f;          // hurry up
        else if (diff > 0 && gs.clock_running && gs.clock < 400) presnap_wait = 17.0f;   // milk the clock
    }
    if (cfg.difficulty == 0) presnap_wait += 0.5f;
    // the user controls the QB on offense, the nearest defender to the ball on defense
    user_idx = -1;
    if (cfg.user_team >= 0 && !cpu_only) {
        if (user_on_offense) user_idx = (gs.phase == PH_KICKOFF || call.kind == CALL_FG || call.kind == CALL_XP || call.kind == CALL_PUNT) ? -1 : 0;
        else pick_user_player(true);
    }
    for (int i = 0; i < NFP; i++) fp[i].user = i == user_idx;
    ball.state = BS_HELD;
    ball.holder = -1;
    ball.p = Vec3f(los_x, ball_y, 0.15f);
    ball.v = Vec3f(0, 0, 0);
    ball.yaw = dir > 0 ? 0 : RG_PI;
    ball.pitch = 0;
    ball.bounces = 0;
    ball.touched_ground = false;
    rig.snap = false;
}

void Match::pick_user_player(bool nearest_ball) {
    if (cfg.user_team < 0 || cpu_only) return;
    int team = cfg.user_team;
    Vec2 ref = Vec2(ball.p.x, ball.p.y);
    if (carrier >= 0) ref = fp[carrier].p;
    else if (ball.state == BS_PASS || ball.state == BS_KICK) ref = Vec2(ball.aim.x, ball.aim.y);
    int best = -1;
    float bd = 1e9f;
    for (int i = 0; i < NFP; i++) {
        if (fp[i].team != team || fp[i].pid < 0 || fp[i].st == S_GROUND) continue;
        if (fp[i].job == J_KICKER || fp[i].job == J_HOLDER || fp[i].job == J_SNAPPER || fp[i].job == J_PUNTER) continue;
        float d = dist2(fp[i].p, ref);
        if (!nearest_ball) {
            // pre-snap default: the middle linebacker / nearest second-level defender
            Vec2 r = rel(fp[i].p);
            d = fabsf(r.x - 5.0f) * 2.0f + fabsf(r.y);
        }
        if (d < bd) { bd = d; best = i; }
    }
    if (best >= 0) {
        if (user_idx >= 0) fp[user_idx].user = false;
        user_idx = (int8_t)best;
        fp[best].user = true;
    }
}

// --------------------------------------------------------------- update
void Match::update(float dt) {
    frame++;
    // time of possession: every second the game clock runs belongs to the team with the ball
    float clock0 = gs.clock;
    int qtr0 = gs.quarter, poss0 = gs.possession;
    for (int i = 0; i < 3; i++) if (notes[i].t > 0) notes[i].t -= dt;
    if (user_switch_cool > 0) user_switch_cool -= dt;
    switch (phase) {
    case MP_CALL: {
        if (gs.phase == PH_GAME_OVER) { phase = MP_OVER; break; }
        bool off_user = cfg.user_team == gs.possession && !cpu_only;
        bool def_user = cfg.user_team == 1 - gs.possession && !cpu_only;
        if (!s_off_ready && !off_user) { cpu_call(0, call); s_off_ready = true; }
        if (s_off_ready && !s_def_ready) {
            bool needs = gs.phase != PH_KICKOFF &&
                         (call.kind == CALL_PLAY || call.kind == CALL_2PT || call.kind == CALL_KNEEL || call.kind == CALL_SPIKE);
            if (!needs) { call.def_play = 0; s_def_ready = true; }
            else if (!def_user) { cpu_call(1, call); s_def_ready = true; }
        }
        if (s_off_ready && s_def_ready) {
            s_off_ready = s_def_ready = false;
            last_call[gs.possession] = call;
            begin_lineup();
        }
        break;
    }
    case MP_LINEUP: {
        phase_t += dt;
        for (int i = 0; i < NFP; i++) {
            FieldPlayer& f = fp[i];
            if (f.pid < 0) continue;
            Vec2 d = f.anchor - f.p;
            float l = d.len();
            float sp = rg_min(f.top * 0.55f, l * 3.0f);
            f.want = l > 0.05f ? d * (sp / l) : Vec2(0, 0);
        }
        physics(dt);
        if (phase_t > 1.1f) {
            for (int i = 0; i < NFP; i++) {
                FieldPlayer& f = fp[i];
                f.p = f.anchor;
                f.v = Vec2(0, 0);
                f.st = S_SET;
                f.face = is_offense(i) ? (dir > 0 ? 0.0f : RG_PI) : (dir > 0 ? RG_PI : 0.0f);
                if (f.job == J_RETURNER || f.job == J_KICKER) f.face = f.team == off_team ? (dir > 0 ? 0.0f : RG_PI) : (dir > 0 ? RG_PI : 0.0f);
            }
            phase = MP_PRESNAP;
            phase_t = 0;
        }
        break;
    }
    case MP_PRESNAP: step_presnap(dt); break;
    case MP_LIVE: step_live(dt); break;
    case MP_DEAD: step_dead(dt); break;
    case MP_RESULT:
        phase_t += dt;
        for (int i = 0; i < NFP; i++) { fp[i].want = fp[i].v * 0.5f; }
        physics(dt);
        if (phase_t > 1.1f) {
            if (gs.phase == PH_GAME_OVER) { phase = MP_OVER; break; }
            // the clock keeps running through the huddle
            float r = rules_huddle_runoff(gs);
            uint32_t ev_before = gs.events;
            gs.events = 0;
            rules_runoff(gs, r);
            if (gs.events & EV_TWO_MIN) notify(N_TWO_MIN, "TWO-MINUTE WARNING");
            if (gs.events & EV_END_QTR) {
                if (gs.events & EV_GAME_OVER) notify(N_FINAL, "FINAL");
                else if (gs.events & EV_HALFTIME) notify(N_HALFTIME, "HALFTIME");
                else if (gs.events & EV_OVERTIME) notify(N_OVERTIME, "OVERTIME");
                else notify(N_END_QUARTER, "END OF QUARTER");
            }
            gs.events |= ev_before;
            phase = gs.phase == PH_GAME_OVER ? MP_OVER : MP_CALL;
            phase_t = 0;
        }
        break;
    default: break;
    }
    if (gs.quarter == qtr0 && gs.clock < clock0 && poss0 >= 0 && poss0 < 2) {
        top_acc[poss0] += clock0 - gs.clock;
        stats.t[poss0].top_s = (int16_t)(top_acc[poss0] + 0.5f);
    } else if (gs.quarter != qtr0 && poss0 >= 0 && poss0 < 2) {
        top_acc[poss0] += clock0;   // the period ran out
        stats.t[poss0].top_s = (int16_t)(top_acc[poss0] + 0.5f);
    }
    update_refs(dt);
    update_anim(dt);
#ifdef RG_DEBUG
    check_invariants();
#endif
    // camera
    Vec3f focus(ball.p.x, ball.p.y, 0), second = focus;
    int mode = cam_mode;
    if (carrier >= 0) focus = Vec3f(fp[carrier].p.x, fp[carrier].p.y, 0);
    if (phase == MP_PRESNAP || phase == MP_LINEUP || phase == MP_CALL) {
        Vec2 w = world(5.0f, 0);
        focus = Vec3f(w.x, w.y, 0);
        if (mode == CAM_RUN || mode == CAM_QB) mode = CAM_BROADCAST;
    }
    if ((call.kind == CALL_FG || call.kind == CALL_XP) && (phase == MP_PRESNAP || phase == MP_LIVE)) {
        mode = CAM_KICK;
        Vec2 w = world(-7.0f, 0);
        focus = Vec3f(w.x, w.y, 0);
        second = Vec3f(los_x + dir * 60.0f, FIELD_W * 0.5f, 0);
    }
    if (mode == CAM_QB && (pass_thrown || handed_off || carrier != qb)) mode = CAM_BROADCAST;
    if (mode == CAM_QB && carrier >= 0) {
        focus = Vec3f(fp[carrier].p.x, fp[carrier].p.y, 0);
        second = Vec3f(focus.x + dir * 20, focus.y, 0);
    }
    if (mode == CAM_RUN && carrier < 0) mode = CAM_BROADCAST;
    if (mode == CAM_RUN) {
        float f = fp[carrier].face;
        second = Vec3f(focus.x + cosf(f) * 10, focus.y + sinf(f) * 10, 0);
    }
    if (ball.state == BS_PASS || ball.state == BS_KICK) {
        // follow the ball, leaning towards where it will land
        focus = Vec3f(ball.p.x * 0.6f + ball.aim.x * 0.4f, ball.p.y * 0.6f + ball.aim.y * 0.4f, 0);
    }
    float camdir = dir;
    if (cfg.user_team >= 0 && !cpu_only && cfg.user_team != off_team && mode == CAM_DEFENSE) camdir = -dir;
    if (mode == CAM_DEFENSE && !(cfg.user_team >= 0 && cfg.user_team != off_team)) mode = CAM_BROADCAST;
    float zoom = 1.0f;
    if (ball.state == BS_KICK && call.kind != CALL_FG && call.kind != CALL_XP) zoom = 1.25f;
    rig.update((CamMode)mode, camdir, focus, second, dt, zoom);
}

// ------------------------------------------------------------- presnap
void Match::throw_flag(int type, int team, int num, float spot_x) {
    if (pen.type != PEN_NONE) return;   // one flag per play is enough
    pen.type = (uint8_t)type;
    pen.team = (int8_t)team;
    pen.player_num = (uint8_t)num;
    pen.spot_x = spot_x;
    flag_thrown = true;
    flag.active = true;
    flag.p = Vec3f(refs[0].p.x, refs[0].p.y, 1.8f);
    Vec2 tgt(spot_x, ball.p.y);
    if (carrier >= 0) tgt = fp[carrier].p;
    Vec3f d(tgt.x - flag.p.x, tgt.y - flag.p.y, 0);
    float T = 0.8f;
    flag.v = Vec3f(d.x / T, d.y / T, 0.5f * BALL_G * T);
    refs[0].anim = A_REF_FLAG;
    refs[0].anim_t = 0;
    notify(N_FLAG, "FLAG ON THE PLAY");
}

void Match::maybe_presnap_penalty() {
    if (cfg.pen_freq == 0 || gs.phase == PH_KICKOFF) return;
    float k = penalty_freq_scale(cfg.pen_freq);
    // false start: offensive line awareness, crowd noise for the road team
    float awr = 0;
    for (int i = 1; i <= 5; i++) awr += A(fp[i], AT_AWR);
    awr /= 5;
    float p = 0.010f * k * (1.45f - awr / 100.0f) * (off_team == 1 ? 1.3f : 1.0f) + hard_counts * 0.012f * k;
    if (user_on_offense && cfg.difficulty == 0) p *= 0.5f;
    if (rng.unit() < p) {
        int who = rng.range(1, 5);
        pen.type = PEN_FALSE_START;
        pen.team = (int8_t)off_team;
        pen.player_num = fp[who].number;
        return;
    }
    if (!user_on_offense && rng.unit() < 0.0015f * k) {
        pen.type = PEN_ILLEGAL_FORMATION;
        pen.team = (int8_t)off_team;
        pen.player_num = fp[rng.range(6, 10)].number;
        return;
    }
    // a CPU defensive lineman jumps into the neutral zone (a user defender only
    // commits this by moving across the line himself)
    bool user_def = cfg.user_team == def_team && cfg.user_team >= 0 && !cpu_only;
    if (!user_def) {
        float dl = 0;
        for (int i = 0; i < 4; i++) dl += A(fp[DEF0 + i], AT_AWR);
        dl /= 4;
        if (rng.unit() < 0.005f * k * (1.35f - dl / 100.0f)) {
            pen.type = PEN_OFFSIDE;
            pen.team = (int8_t)def_team;
            pen.player_num = fp[DEF0 + rng.range(0, 3)].number;
        }
    }
}

void Match::step_presnap(float dt) {
    phase_t += dt;
    play_clock -= dt;
    if (gs.clock_running) {
        gs.events = 0;
        rules_runoff(gs, dt);
        if (gs.events & EV_TWO_MIN) notify(N_TWO_MIN, "TWO-MINUTE WARNING");
        if (gs.events & EV_END_QTR) {
            // time ran out before the snap
            if (gs.events & EV_GAME_OVER) notify(N_FINAL, "FINAL");
            else if (gs.events & EV_HALFTIME) notify(N_HALFTIME, "HALFTIME");
            else if (gs.events & EV_OVERTIME) notify(N_OVERTIME, "OVERTIME");
            else notify(N_END_QUARTER, "END OF QUARTER");
            phase = gs.phase == PH_GAME_OVER ? MP_OVER : MP_CALL;
            phase_t = 0;
            return;
        }
    }
    bool snap_now = false;
    bool user_off = user_on_offense && !cpu_only;
    bool user_def = cfg.user_team == def_team && !cpu_only && cfg.user_team >= 0;
    bool kicking = gs.phase == PH_KICKOFF;
    if (user_off && !kicking && call.kind != CALL_FG && call.kind != CALL_XP && call.kind != CALL_PUNT) {
        if (input_fresh && input::pressed(K_ENTER)) snap_now = true;
        if (input_fresh && input::pressed(K_TAB) && hard_counts < 3) {
            hard_counts++;
            // a jumpy defensive lineman may jump offside
            float jump = 0.06f * penalty_freq_scale(cfg.pen_freq) * (1.3f - A(fp[DEF0 + 1], AT_AWR) / 100.0f);
            if (!user_def && rng.unit() < jump) {
                pen.type = PEN_OFFSIDE;
                pen.team = (int8_t)def_team;
                pen.player_num = fp[DEF0 + rng.range(0, 3)].number;
            }
        }
        if (input_fresh && input::pressed(K_DEL)) show_play_art = !show_play_art;
    } else if (kicking || call.kind == CALL_FG || call.kind == CALL_XP || call.kind == CALL_PUNT) {
        // special teams: the kicker / snapper starts automatically, the
        // user's kick meter is handled once the play is live
        if (phase_t > 0.6f) snap_now = true;
    } else {
        presnap_wait -= dt;
        if (presnap_wait <= 0 || play_clock < 2.0f) snap_now = true;
    }
    if (user_def) {
        // pre-snap: cycle defenders with ENTER, shuffle the selected one
        if (input_fresh && input::pressed(K_ENTER) && user_idx >= 0) {
            int start = user_idx;
            for (int k = 1; k <= 11; k++) {
                int j = DEF0 + ((start - DEF0 + k) % 11);
                if (fp[j].pid >= 0) {
                    fp[user_idx].user = false;
                    user_idx = (int8_t)j;
                    fp[j].user = true;
                    break;
                }
            }
        }
        if (user_idx >= 0 && !kicking) {
            int dx, dy;
            input::direction(&dx, &dy);
            FieldPlayer& f = fp[user_idx];
            if (dx || dy) {
                Vec3f r = rig.cam.right, fw = rig.cam.fwd;
                Vec2 rr(r.x, r.y), ff(fw.x, fw.y);
                rr = rr.norm();
                ff = ff.norm();
                Vec2 w = (rr * (float)dx + ff * (float)dy).norm();
                f.p += w * (2.5f * dt);
                f.st = S_NORMAL;
                // crossing the line of scrimmage before the snap is a foul
                if (rel(f.p).x < 0.15f) {
                    bool contact = false;
                    for (int o = 1; o <= 5; o++) if ((fp[o].p - f.p).len() < 1.0f) contact = true;
                    pen.type = contact ? PEN_ENCROACHMENT : PEN_OFFSIDE;
                    pen.team = (int8_t)def_team;
                    pen.player_num = f.number;
                }
            }
        }
    }
    if (pen.type != PEN_NONE && (pen.type == PEN_OFFSIDE || pen.type == PEN_ENCROACHMENT)) {
        out = PlayOutcome();
        out.end = END_NO_PLAY;
        out.pen = pen;
        out.team_with_ball = (int8_t)off_team;
        flag.active = true;
        flag.p = Vec3f(los_x, ball_y, 0.05f);
        flag.v = Vec3f(0, 0, 0);
        play_dead = true;
        phase = MP_DEAD;
        phase_t = 0;
        dead_t = 1.4f;
        return;
    }
    if (play_clock <= 0 && !kicking) {
        pen.type = PEN_DELAY_OF_GAME;
        pen.team = (int8_t)off_team;
        out = PlayOutcome();
        out.end = END_NO_PLAY;
        out.pen = pen;
        out.team_with_ball = (int8_t)off_team;
        flag.active = true;
        flag.p = Vec3f(los_x, ball_y, 0.05f);
        flag.v = Vec3f(0, 0, 0);
        phase = MP_DEAD;
        phase_t = 0;
        dead_t = 1.4f;
        return;
    }
    if (snap_now) {
        if (!kicking && call.kind != CALL_FG && call.kind != CALL_XP && call.kind != CALL_PUNT) {
            maybe_presnap_penalty();
            if (audibles > 0 && play_clock < 3.0f && rng.chance(0.35f * penalty_freq_scale(cfg.pen_freq))) {
                pen.type = PEN_ILLEGAL_FORMATION;
                pen.team = (int8_t)off_team;
                pen.player_num = fp[6].number;
            }
            if (pen.type == PEN_FALSE_START || pen.type == PEN_ILLEGAL_FORMATION || pen.type == PEN_OFFSIDE) {
                out = PlayOutcome();
                out.end = END_NO_PLAY;
                out.pen = pen;
                out.team_with_ball = (int8_t)off_team;
                flag.active = true;
                flag.p = Vec3f(los_x, ball_y, 0.05f);
                flag.v = Vec3f(0, 0, 0);
                if (pen.type == PEN_FALSE_START) {
                    int who = 1;
                    for (int i = 1; i <= 5; i++) if (fp[i].number == pen.player_num) who = i;
                    fp[who].p = fp[who].p + Vec2(dir * 0.6f, 0);
                } else if (pen.type == PEN_OFFSIDE) {
                    for (int i = DEF0; i < DEF0 + 4; i++)   // the jumper ends up in the neutral zone
                        if (fp[i].number == pen.player_num) { fp[i].p = fp[i].p + Vec2(-dir * 0.8f, 0); break; }
                }
                phase = MP_DEAD;
                phase_t = 0;
                dead_t = 1.4f;
                return;
            }
        }
        audibles = 0;
        snap();
    }
}

void Match::snap() {
    phase = MP_LIVE;
    phase_t = 0;
    play_t = 0;
    snap_done = false;
    carrier_start_x = los_x;
    max_x_gain = 0;
    for (int i = 0; i < NFP; i++) {
        FieldPlayer& f = fp[i];
        if (f.pid < 0) continue;
        f.st = S_NORMAL;
        f.react = 0.12f + (1.0f - A(f, AT_AWR) / 100.0f) * 0.55f;
        // difficulty only changes the CPU's defenders: HARD reads the snap sooner,
        // EASY is slower to react to a user offense. The user's own defense is unchanged.
        if (!is_offense(i) && f.team != cfg.user_team) {
            if (cfg.difficulty == 2) f.react *= 0.8f;
            else if (cfg.difficulty == 0 && user_on_offense) f.react *= 1.35f;
        }
        f.seen_v = Vec2(0, 0);
        f.eng = -1;
        f.shed = 0;
    }
    if (gs.phase == PH_KICKOFF || call.kind == CALL_PUNT || call.kind == CALL_FG || call.kind == CALL_XP) {
        is_kick = true;
        return;   // special-teams logic drives the snap / kick
    }
    // snap to the quarterback
    FieldPlayer& q = fp[0];
    if (rel(q.p).x < -2.0f) {
        ball.state = BS_SNAP;
        ball.holder = -1;
        Vec3f from(los_x, ball_y, 0.3f), to(q.p.x, q.p.y, 1.1f);
        ball.p = from;
        ballphys::solve_launch_time(from, to, 0.35f, ball.v);
        ball.t = 0;
        ball.flight_T = 0.35f;
    } else {
        give_ball(0);
    }
    if (call.kind == CALL_KNEEL || call.kind == CALL_SPIKE) return;
    // reads for the CPU quarterback: primary first, then by route depth
    nreads = 0;
    const OffPlay& op = g_off_plays[call.off_play];
    if (!is_run_play) {
        int prim = 6 + op.primary;
        if (fp[prim].job == J_ROUTE || fp[prim].job == J_BLOCK_RELEASE) reads[nreads++] = (int8_t)prim;
        static const uint8_t order[3] = {1, 2, 0};   // intermediate, deep, then the checkdown
        for (int o = 0; o < 3; o++)
            for (int s = 0; s < 5; s++) {
                int i = 6 + s;
                if (i == prim || (fp[i].job != J_ROUTE && fp[i].job != J_BLOCK_RELEASE)) continue;
                if (g_routes[fp[i].route].depth == order[o]) reads[nreads++] = (int8_t)i;
            }
    }
}

// ------------------------------------------------------------ live play
void Match::step_live(float dt) {
    play_t += dt;
    phase_t += dt;
    if (gs.phase != PH_PAT && !(is_kick && gs.phase == PH_KICKOFF && !kick_touched_rec)) rules_tick(gs, dt);
    if (is_kick) {
        if (gs.phase == PH_KICKOFF) kickoff_logic(dt);
        else if (call.kind == CALL_PUNT) punt_logic(dt);
        else fg_logic(dt);
    } else {
        handoff_logic(dt);
    }
    if (phase != MP_LIVE) return;
    pass_pro_assign(*this);
    run_block_assign(*this);
    user_steered = false;
    for (int i = 0; i < NFP; i++) {
        FieldPlayer& f = fp[i];
        if (f.pid < 0) continue;
        if (f.tackle_cool > 0) f.tackle_cool -= dt;
        if (f.eng_cool > 0) f.eng_cool -= dt;
        if (f.move_cool > 0) f.move_cool -= dt;
        if (f.react > 0) f.react -= dt;
        f.sprint = false;
        if (f.st == S_GROUND || f.st == S_ENGAGED) { f.want = Vec2(0, 0); continue; }
        if (f.st == S_DIVE) continue;
        if (f.user && !cpu_only) user_control(dt);
        else ai_player(i, dt);
    }
    pass_interference_checks(dt);
    engagements(dt);
    physics(dt);
    ball_update(dt);
    if (phase != MP_LIVE) return;
    check_tackles(dt);
    if (phase != MP_LIVE) return;
    check_boundaries();
    // user switching on defense: ENTER = nearest defender to the ball
    if (!cpu_only && cfg.user_team >= 0 && input_fresh && phase == MP_LIVE) {
        bool user_has_ball = carrier >= 0 && fp[carrier].team == cfg.user_team;
        if (!user_has_ball && input::pressed(K_ENTER) && user_switch_cool <= 0) {
            pick_user_player(true);
            user_switch_cool = 0.25f;
        }
    }
    // the user follows the ball on offense
    if (!cpu_only && cfg.user_team >= 0 && carrier >= 0 && fp[carrier].team == cfg.user_team && user_idx != carrier) {
        if (user_idx >= 0) fp[user_idx].user = false;
        user_idx = carrier;
        fp[carrier].user = true;
    }
    if (!cpu_only && cfg.user_team >= 0 && carrier >= 0 && fp[carrier].team != cfg.user_team && user_idx >= 0 &&
        fp[user_idx].team != cfg.user_team) {
        pick_user_player(true);
    }
    if (carrier >= 0) {
        float g = (fp[carrier].p.x - los_x) * dir;
        if (fp[carrier].team == off_team && g > max_x_gain) max_x_gain = g;
    }
    // safety valve: no play lasts forever
    if (play_t > 25.0f && phase == MP_LIVE) {
        if (carrier >= 0) end_play(END_DOWN);
        else end_play(END_INCOMPLETE);
    }
}

void Match::step_dead(float dt) {
    phase_t += dt;
    for (int i = 0; i < NFP; i++) {
        FieldPlayer& f = fp[i];
        if (f.st == S_ENGAGED) { f.st = S_NORMAL; f.eng = -1; }
        if (f.st == S_CELEBRATE) { f.want = Vec2(0, 0); continue; }
        f.want = f.v * 0.4f;
    }
    physics(dt);
    if (flag.active) {
        flag.v.z -= BALL_G * dt;
        flag.p = flag.p + flag.v * dt;
        if (flag.p.z < 0.03f) { flag.p.z = 0.03f; flag.v = Vec3f(0, 0, 0); }
    }
    if (ball.state == BS_LOOSE || ball.state == BS_PASS || ball.state == BS_KICK) {
        ballphys::step(ball, dt, rng);
        if (ball.p.z <= 0.13f) { ball.v = ball.v * 0.8f; }
    }
    if (phase_t >= dead_t) apply_result();
}

// --------------------------------------------------------------- physics
void Match::physics(float dt) {
    for (int i = 0; i < NFP; i++) {
        FieldPlayer& f = fp[i];
        if (f.pid < 0 || f.st == S_ENGAGED) continue;
        if (f.st == S_GROUND) {
            f.v = f.v * (1.0f - rg_min(1.0f, 4.0f * dt));
            f.p += f.v * dt;
            f.st_t -= dt;
            if (f.st_t <= 0 && phase == MP_LIVE) { f.st = S_NORMAL; f.st_t = 0; }
            continue;
        }
        if (f.st == S_DIVE) {
            f.v = f.v * (1.0f - rg_min(1.0f, 1.5f * dt));
            f.p += f.v * dt;
            f.st_t -= dt;
            if (f.st_t <= 0) {
                f.st = S_GROUND;
                f.st_t = 0.9f;
                // a ball carrier who dives gives himself up where he lands
                if (i == carrier && phase == MP_LIVE) end_play(END_DOWN);
            }
            continue;
        }
        float top = f.top * (0.86f + 0.14f * f.stamina);
        if (!f.sprint && f.user) top *= 0.88f;
        if (i == carrier) top *= 0.97f;
        if (f.st == S_STUMBLE) {
            top *= 0.45f;
            f.st_t -= dt;
            if (f.st_t <= 0) f.st = S_NORMAL;
        }
        if (f.st == S_MOVE) {
            f.move_t += dt;
            f.st_t -= dt;
            if (f.st_t <= 0) { f.st = S_NORMAL; f.move = MV_NONE; }
        }
        if (f.st == S_CATCH || f.st == S_THROW) {
            top *= 0.6f;
            f.st_t -= dt;
            if (f.st_t <= 0) f.st = S_NORMAL;
        }
        Vec2 want = f.want;
        float wl = want.len();
        if (wl > top) want = want * (top / wl);
        Vec2 dv = want - f.v;
        float acc = f.acc;
        float sp = f.v.len();
        // sharp direction changes at speed cost acceleration (agility)
        if (sp > 2.0f && wl > 0.5f) {
            float c = f.v.dot(want) / (sp * wl);
            if (c < 0.5f) acc *= 0.55f + A(f, AT_AGI) * 0.004f;
        }
        if (want.len2() < f.v.len2()) acc *= 1.5f;   // braking is quicker
        float dl = dv.len();
        float mx = acc * dt;
        if (dl > mx) dv = dv * (mx / dl);
        f.v += dv;
        f.p += f.v * dt;
        if (sp > 0.7f && f.st != S_SET) {
            float tf = atan2f(f.v.y, f.v.x);
            bool backpedal = false;
            // defensive backs and quarterbacks keep their eyes upfield
            if ((f.job == J_ZONE || f.job == J_MAN) && play_t < 1.6f && !pass_thrown) {
                float upf = dir > 0 ? RG_PI : 0.0f;
                if (cosf(tf - upf) < -0.2f) { tf = upf; backpedal = true; }
            }
            if (f.job == J_QB && carrier == i && !pass_thrown && !qb_scramble && (f.v.x * dir) < 0) {
                tf = dir > 0 ? 0.0f : RG_PI;
                backpedal = true;
            }
            (void)backpedal;
            float da = rg_wrap_angle(tf - f.face);
            float turn = 9.0f * dt;
            f.face = rg_wrap_angle(f.face + rg_clamp(da, -turn, turn));
        }
    }
    // separation: players are about 0.7 yards across
    for (int i = 0; i < NFP; i++) {
        FieldPlayer& a = fp[i];
        if (a.pid < 0 || a.st == S_GROUND) continue;
        for (int j = i + 1; j < NFP; j++) {
            FieldPlayer& b = fp[j];
            if (b.pid < 0 || b.st == S_GROUND) continue;
            if (a.eng == j || b.eng == i) continue;
            Vec2 d = b.p - a.p;
            float l2 = d.len2();
            if (l2 > 0.49f || l2 < 1e-6f) continue;
            float l = sqrtf(l2);
            float push = (0.7f - l) * 0.5f;
            Vec2 n = d * (1.0f / l);
            float ma = body_mass(a.body), mb = body_mass(b.body);
            float wa = mb / (ma + mb), wb = ma / (ma + mb);
            a.p -= n * (push * wa * 2.0f);
            b.p += n * (push * wb * 2.0f);
            // momentum exchange damps closing speed
            float rv = (b.v - a.v).dot(n);
            if (rv < 0) {
                a.v += n * (rv * wa * 0.5f);
                b.v -= n * (rv * wb * 0.5f);
            }
        }
    }
}

static int engaged_helpers(const Match& m, int d) {
    int n = 0;
    for (int i = 0; i < NFP; i++)
        if (m.fp[i].eng == d && m.fp[i].team != m.fp[d].team) n++;
    return n;
}

void Match::engagements(float dt) {
    for (int b = 0; b < NFP; b++) {
        FieldPlayer& B = fp[b];
        if (B.eng < 0 || B.st != S_ENGAGED) continue;
        int d = B.eng;
        FieldPlayer& D = fp[d];
        if (D.eng != b) {
            // helping on a double team: stay on the defender's hip
            if (D.st != S_ENGAGED) { B.eng = -1; B.st = S_NORMAL; continue; }
            Vec2 side = (B.p - D.p).norm();
            B.p = D.p + side * 0.8f;
            B.v = D.v;
            continue;
        }
        // each pair is resolved once, from the blocker's side
        if (!B.blocker) continue;
        bool pass = !is_run_play && !handed_off && carrier == qb;
        // where the defender wants to go
        Vec2 goal;
        if (carrier >= 0) goal = fp[carrier].p;
        else goal = Vec2(ball.p.x, ball.p.y);
        if (pass_thrown) goal = Vec2(ball.aim.x, ball.aim.y);
        float rs, bs;
        if (pass) {
            rs = A(D, AT_POW) * 0.6f + A(D, AT_BSH) * 0.15f + A(D, AT_STR) * 0.25f;
            bs = A(B, AT_PBK) * 0.6f + A(B, AT_STR) * 0.25f + A(B, AT_TEC) * 0.15f;
        } else {
            rs = A(D, AT_BSH) * 0.6f + A(D, AT_STR) * 0.4f;
            bs = A(B, AT_RBK) * 0.6f + A(B, AT_STR) * 0.3f + A(B, AT_TEC) * 0.1f;
        }
        rs *= 0.8f + 0.2f * D.stamina;
        bs *= 0.8f + 0.2f * B.stamina;
        float diff = rs - bs + (body_mass(D.body) - body_mass(B.body)) * 10.0f;
        int helpers = engaged_helpers(*this, d);
        // run blocks get stacked and shed far sooner than a pass set is beaten
        float rate = (pass ? 0.11f : 0.4f) + diff * (pass ? 0.011f : 0.013f) + rng.frange(-0.05f, 0.08f);
        if (helpers >= 2) rate *= 0.3f;
        if (is_kick && !kick_live) rate *= 0.35f;   // kick protection only has to hold for a moment
        if (pass_thrown || (carrier >= 0 && carrier != qb && yards_past_los(fp[carrier].p) > 2.0f)) rate += 0.35f;
        if (!pass && carrier >= 0 && carrier != qb && (fp[carrier].p - D.p).len() < 2.0f) rate += 0.7f;   // shed to make the play
        if (!pass && D.body != BT_DL && D.body != BT_OL) rate *= 2.0f;   // backers and DBs slip a climbing lineman
        D.shed += rg_max(0.0f, rate) * dt;
        // a dominant blocker drives the defender off the ball and can put him on the ground
        if (!is_kick || kick_live) {
            float win = (pass ? 0.02f : 0.12f) - diff * (pass ? 0.008f : 0.012f) + rng.frange(-0.04f, 0.04f);
            if (helpers >= 2) win += 0.25f;
            if (pass_thrown || D.shed > 0.6f) win = 0;
            B.drive += rg_max(0.0f, win) * dt;
        }
        // holding: a beaten blocker grabs
        if (D.shed > 0.72f && !B.holding && cfg.pen_freq > 0 && !is_kick) {
            // only a hold that springs the play is called: the beaten defender is near the ball
            Vec2 bl = carrier >= 0 ? fp[carrier].p : Vec2(ball.p.x, ball.p.y);
            bool matters = (D.p - bl).len() < 4.0f;
            float hp = matters ? 0.12f * (1.15f - A(B, AT_TEC) / 100.0f) * penalty_freq_scale(cfg.pen_freq) * dt : 0.0f;
            if (rng.unit() < hp) {
                B.holding = true;
                D.shed = 0.45f;
                if (rng.chance(0.75f)) throw_flag(PEN_HOLDING_OFF, B.team, B.number, B.p.x);
            }
        }
        // pair movement
        Vec2 n = (D.p - B.p).norm();
        if (n.len2() < 0.5f) n = Vec2(-dir, 0);
        Vec2 to_goal = (goal - D.p).norm();
        float push = pass ? rg_clamp(0.25f + diff * 0.03f, -1.0f, 1.4f) : rg_clamp(0.5f + diff * 0.045f, -1.6f, 2.0f);
        if (!pass) push -= 0.6f;   // run blockers fire off the ball
        if (helpers >= 2) push -= 1.2f;
        Vec2 mid = (B.p + D.p) * 0.5f;
        Vec2 mv = to_goal * push;
        // the blocker steers to stay between the defender and the goal
        Vec2 ideal = (D.p - goal).norm();
        Vec2 nn = (n * (1.0f - 2.2f * dt) + ideal * (2.2f * dt * (0.5f + A(B, AT_TEC) / 200.0f))).norm();
        if (nn.len2() < 0.5f) nn = n;
        mid += mv * dt;
        B.p = mid - nn * 0.43f;
        D.p = mid + nn * 0.43f;
        B.v = mv;
        D.v = mv;
        B.face = atan2f(nn.y, nn.x);
        D.face = atan2f(-nn.y, -nn.x);
        // user pass-rush moves: 4 = swim, 6 = bull rush
        if (D.user && !cpu_only && input_fresh && D.move_cool <= 0 && (input::pressed(K_4) || input::pressed(K_6))) {
            bool swim = input::pressed(K_4);
            float skill = swim ? A(D, AT_POW) * 0.7f + A(D, AT_AGI) * 0.3f : A(D, AT_POW) * 0.5f + A(D, AT_STR) * 0.5f;
            float chance = 0.25f + (skill - bs) * 0.015f;
            D.move_cool = 1.2f;
            if (rng.unit() < chance) D.shed = 1.0f;
            else D.shed = rg_max(0.0f, D.shed - 0.15f);
        }
        if (B.drive >= 1.0f && D.shed < 0.6f) {
            // pancake: the defender goes down, the blocker looks for more work
            D.st = S_STUMBLE;
            D.st_t = pass ? 0.45f : 0.7f;
            D.eng = -1;
            D.v = n * 1.5f;
            D.eng_cool = 0.9f;
            for (int k = 0; k < NFP; k++)
                if (fp[k].eng == d) {
                    fp[k].eng = -1;
                    fp[k].st = S_NORMAL;
                    fp[k].eng_cool = 0.5f;
                    fp[k].drive = 0;
                    fp[k].last_eng = (int8_t)d;
                }
            continue;
        }
        if (D.shed >= 1.0f) {
            // shed: defender breaks free
            D.st = S_NORMAL;
            D.eng = -1;
            D.v = to_goal * 3.0f;
            D.anim = A_SHED;
            D.anim_t = 0;
            for (int k = 0; k < NFP; k++)
                if (fp[k].eng == d) {
                    fp[k].eng = -1;
                    fp[k].st = S_STUMBLE;
                    fp[k].st_t = 0.35f;
                    fp[k].eng_cool = 0.9f;
                    fp[k].last_eng = (int8_t)d;
                }
        }
    }
}

// Starts a block between blocker b and defender d.
void engage(Match& m, int b, int d) {
    FieldPlayer& B = m.fp[b];
    FieldPlayer& D = m.fp[d];
    if (B.st == S_GROUND || D.st == S_GROUND || B.eng_cool > 0) return;
    if (D.st == S_ENGAGED && D.eng >= 0) {
        // double team
        B.eng = (int8_t)d;
        B.st = S_ENGAGED;
        B.blocker = false;     // a helper follows the primary blocker
        return;
    }
    B.eng = (int8_t)d;
    D.eng = (int8_t)b;
    B.st = D.st = S_ENGAGED;
    B.blocker = true;
    D.blocker = false;
    D.shed = 0;
    B.drive = 0;
    B.holding = false;
}

// ------------------------------------------------------------- the ball
void Match::give_ball(int i) {
    int prev_team = carrier >= 0 ? fp[carrier].team : (ball.thrower >= 0 ? fp[ball.thrower].team : off_team);
    if (ball.state == BS_LOOSE && fumble_team >= 0) prev_team = fumble_team;
    carrier = (int8_t)i;
    last_carrier = (int8_t)i;
    ball.state = BS_HELD;
    ball.holder = (int8_t)i;
    FieldPlayer& f = fp[i];
    if (f.team != prev_team || (is_kick && f.team != off_team && !out.possession_changed)) {
        // possession changes hands (INT, fumble recovery, kick)
        float yl = x_to_yl(gs, f.team, f.p.x);
        out.gained_in_endzone = yl <= 0.0f;
        out.possession_changed = f.team != off_team;
        change_possession_jobs();
    }
    if (f.team == off_team && fumble_team == off_team) out.possession_changed = false;
}

void Match::change_possession_jobs() {
    int team = fp[carrier].team;
    for (int i = 0; i < NFP; i++) {
        FieldPlayer& f = fp[i];
        if (f.pid < 0) continue;
        if (f.st == S_ENGAGED) { f.st = S_NORMAL; f.eng = -1; }
        if (i == carrier) { f.job = J_CARRY; continue; }
        f.job = f.team == team ? J_RET_BLOCK : J_PURSUE;
        f.react = f.team == team ? 0.2f : 0.25f + (1.0f - A(f, AT_AWR) / 100.0f) * 0.4f;
        f.tgt = -1;
    }
}

void Match::fumble(int i, const Vec2& d) {
    FieldPlayer& f = fp[i];
    fumble_team = f.team;
    fumbler = (int8_t)i;
    carrier = -1;
    ball.state = BS_LOOSE;
    ball.holder = -1;
    ball.p = Vec3f(f.p.x, f.p.y, 1.0f);
    float a = atan2f(d.y, d.x) + rng.frange(-1.2f, 1.2f);
    float s = rng.frange(2.0f, 5.0f);
    ball.v = Vec3f(cosf(a) * s + f.v.x * 0.4f, sinf(a) * s + f.v.y * 0.4f, rng.frange(1.5f, 3.5f));
    ball.t = 0;
    for (int k = 0; k < NFP; k++) {
        FieldPlayer& o = fp[k];
        if (o.pid < 0) continue;
        if (o.st == S_ENGAGED) { o.st = S_NORMAL; o.eng = -1; }
        o.job = J_PURSUE;
        o.react = 0.15f + (1.0f - A(o, AT_AWR) / 100.0f) * 0.4f;
    }
    notify(N_FUMBLE, "FUMBLE!");
    stadium::set_excitement(1.0f);
    PlayerStats* ps = stats.player(f.team, f.pid);
    if (ps) ps->fumbles++;
}

void Match::ball_update(float dt) {
    switch (ball.state) {
    case BS_HELD:
        if (ball.holder >= 0) {
            const FieldPlayer& h = fp[ball.holder];
            ball.p = Vec3f(h.p.x + cosf(h.face) * 0.25f, h.p.y + sinf(h.face) * 0.25f, h.st == S_GROUND ? 0.3f : 1.1f);
            ball.yaw = h.face;
            ball.pitch = 0.3f;
        }
        break;
    case BS_SNAP: {
        ball.t += dt;
        float k = rg_clamp(ball.t / ball.flight_T, 0.0f, 1.0f);
        Vec3f from(los_x, ball_y, 0.3f), to(fp[0].p.x, fp[0].p.y, 1.1f);
        ball.p = from + (to - from) * k;
        ball.p.z += sinf(k * RG_PI) * 0.25f;
        ball.pitch = 0;
        if (k >= 1.0f) give_ball(0);
        break;
    }
    case BS_PITCH:
    case BS_PASS: {
        bool hit = ballphys::step(ball, dt, rng);
        if (ball.state == BS_PASS) {
            resolve_catch();
            if (ball.state != BS_PASS) break;
        } else {
            // pitch: the target catches it when it arrives
            int t = ball.target;
            if (t >= 0) {
                Vec2 bp(ball.p.x, ball.p.y);
                if ((fp[t].p - bp).len() < 1.6f && ball.p.z < 2.2f && ball.t > 0.15f) {
                    if (rng.chance(0.985f)) { give_ball(t); handed_off = true; break; }
                }
            }
        }
        bool oob = ball.p.y < -0.2f || ball.p.y > FIELD_W + 0.2f || ball.p.x < -10.2f || ball.p.x > 110.2f;
        if (hit || (oob && ball.p.z < 1.0f)) {
            if (ball.state == BS_PITCH) {
                // a backward pass that hits the ground is a live ball
                fumble_team = (int8_t)off_team;
                ball.state = BS_LOOSE;
                notify(N_FUMBLE, "FUMBLE!");
                for (int k = 0; k < NFP; k++) { fp[k].job = J_PURSUE; if (fp[k].st == S_ENGAGED) { fp[k].st = S_NORMAL; fp[k].eng = -1; } }
            } else {
                end_play(END_INCOMPLETE);
            }
        }
        break;
    }
    case BS_LOOSE: {
        ballphys::step(ball, dt, rng);
        Vec2 bp(ball.p.x, ball.p.y);
        if (bp.y < 0 || bp.y > FIELD_W || bp.x < -10 || bp.x > 110) {
            // out of bounds: the fumbling team keeps it at the sideline
            carrier = -1;
            out.team_with_ball = fumble_team >= 0 ? fumble_team : (int8_t)off_team;
            ball.p.y = rg_clamp(ball.p.y, 0.0f, FIELD_W);
            ball.p.x = rg_clamp(ball.p.x, -10.0f, 110.0f);
            end_play(END_OOB);
            return;
        }
        if (ball.p.z > 1.6f) break;
        // recovery: the closest players scramble for it
        int best = -1;
        float bd = 0.75f;
        for (int i = 0; i < NFP; i++) {
            FieldPlayer& f = fp[i];
            if (f.pid < 0 || f.st == S_GROUND || i == fumbler) continue;
            float d = (f.p - bp).len();
            if (d < bd) { bd = d; best = i; }
        }
        if (best >= 0) {
            FieldPlayer& f = fp[best];
            float p = 0.35f + A(f, AT_AWR) * 0.003f + A(f, AT_AGI) * 0.002f;
            if (ball.v.len() > 4.0f) p *= 0.5f;
            if (rng.unit() < p * dt * 8.0f) {
                bool own = f.team == fumble_team;
                give_ball(best);
                if (fumble_team >= 0 && f.team != fumble_team) {
                    out.turnover = true;
                    char b[44];
                    snprintf(b, sizeof b, "RECOVERED BY %s", g_teams[cfg.team[f.team]].abbr);
                    notify(N_RECOVERED, b);
                    PlayerStats* ps = stats.player(fp[fumbler].team, fp[fumbler].pid);
                    if (ps) ps->fum_lost++;
                    stats.t[fumble_team].turnovers++;
                } else if (own) {
                    notify(N_RECOVERED, "RECOVERED", g_teams[cfg.team[f.team]].abbr);
                }
                // most recoveries end on the ground
                if (rng.chance(0.55f) || ball.p.z < 0.3f) {
                    f.st = S_GROUND;
                    f.st_t = 1.0f;
                    f.anim = A_RECOVER_FUMBLE;
                    f.anim_t = 0;
                    end_play(END_DOWN);
                }
            }
        }
        break;
    }
    case BS_KICK:
        // handled by the special-teams logic
        break;
    default: break;
    }
}

// Pass arrival: interceptions, deflections, catches and drops.
static uint32_t s_tried;   // bit per player that already attempted this ball
void reset_catch_attempts() { s_tried = 0; }

void Match::resolve_catch() {
    if (ball.t < 0.12f) return;
    Vec2 bp(ball.p.x, ball.p.y);
    float z = ball.p.z;
    if (z > 3.7f) return;
    bool descending = ball.v.z < 2.5f;
    if (!descending) return;
    // candidates
    int rec = -1;
    float rd = 9;
    int defs[NFP], nd = 0;
    // where the ball and the players will be next step: a player only goes
    // for the ball at its closest approach (or before it drops too low)
    float dt = SIM_DT;
    Vec2 bn(ball.p.x + ball.v.x * dt, ball.p.y + ball.v.y * dt);
    float zn = z + ball.v.z * dt - 0.5f * BALL_G * dt * dt;
    for (int i = 0; i < NFP; i++) {
        FieldPlayer& f = fp[i];
        if (f.pid < 0 || f.st == S_GROUND || i == ball.thrower || (s_tried & (1u << i))) continue;
        float d = (f.p - bp).len();
        if (d > 2.2f) continue;
        // look ahead a few steps: wait if the ball will come clearly closer while still catchable
        bool later = false;
        for (int k = 1; k <= 8 && !later; k++) {
            float t = dt * k;
            float zk = z + ball.v.z * t - 0.5f * BALL_G * t * t;
            if (zk < 0.3f) break;
            Vec2 bk(ball.p.x + ball.v.x * t, ball.p.y + ball.v.y * t);
            Vec2 pk = f.p + f.v * rg_min(t, 0.12f);
            if ((pk - bk).len() < d - 0.12f) later = true;
        }
        (void)bn;
        (void)zn;
        if (later) continue;
        if (f.team == fp[ball.thrower].team) {
            if (!f.eligible && i != ball.target) continue;
            if (d < rd) { rd = d; rec = i; }
        } else {
            if (f.react > 0 && !f.user) continue;   // hasn't seen the ball yet
            defs[nd++] = i;
        }
    }
    if (rec < 0 && nd == 0) return;
    // pick a catch type for the receiver
    CatchContext cc;
    memset(&cc, 0, sizeof cc);
    float def_near = 9;
    int def_best = -1;
    for (int k = 0; k < nd; k++) {
        float d = (fp[defs[k]].p - bp).len();
        if (d < def_near) { def_near = d; def_best = defs[k]; }
    }
    if (rec >= 0) {
        FieldPlayer& r = fp[rec];
        cc.cth = r.P->a[AT_CTH]; cc.cit = r.P->a[AT_CIT]; cc.spc = r.P->a[AT_SPC]; cc.jmp = r.P->a[AT_JMP]; cc.awr = r.P->a[AT_AWR];
        cc.ball_err = rd;
        cc.ball_z = z;
        cc.ball_speed = ball.v.len();
        cc.def_dist = def_near;
        cc.def_skill = def_best >= 0 ? (int)rg_max(A(fp[def_best], AT_MCV), A(fp[def_best], AT_ZCV)) : 50;
        cc.sideline = ball.p.y < 1.0f || ball.p.y > FIELD_W - 1.0f;
        cc.stamina = r.stamina;
        int ct = r.catch_type;
        if (ct == CT_AUTO) ct = auto_catch_type(z, rd, def_near, def_near > 3.0f);
        cc.type = ct;
        cc.big_hit = def_best >= 0 && def_near < 1.0f && fp[def_best].user && input_fresh && input::down(K_8);
    }
    float reach = rec >= 0 ? catch_reach(cc) : 0;
    bool rec_in = rec >= 0 && rd <= reach && z > 0.1f;
    // defenders playing the ball
    for (int k = 0; k < nd; k++) {
        int di = defs[k];
        FieldPlayer& D = fp[di];
        DefBallContext dc;
        dc.cth = D.P->a[AT_CTH];
        dc.cov = (int)rg_max(A(D, AT_MCV), A(D, AT_ZCV));
        dc.jmp = D.P->a[AT_JMP];
        dc.awr = D.P->a[AT_AWR];
        dc.dist_to_ball = (D.p - bp).len();
        dc.position = rec >= 0 ? rg_clamp(0.5f + (rd - dc.dist_to_ball) * 0.9f, 0.0f, 1.0f) : 1.0f;
        dc.user_play_ball = D.user && !cpu_only && input::down(K_9);
        dc.user_swat = D.user && !cpu_only && input::down(K_7);
        float pi = interception_probability(dc), pd = deflection_probability(dc);
        if (pi <= 0 && pd <= 0) continue;
        if (!rec_in && dc.dist_to_ball > rd + 0.3f && rec >= 0) continue;   // receiver gets there first
        s_tried |= 1u << di;
        float u = rng.unit();
        if (u < pi) {
            // interception
            D.st = S_CATCH;
            D.st_t = 0.35f;
            D.anim = z > 2.2f ? A_INT_JUMP : A_CATCH_HANDS;
            D.anim_t = 0;
            int thrower = ball.thrower;
            give_ball(di);
            out.turnover = true;
            stats.t[fp[thrower].team].turnovers++;
            PlayerStats* qs = stats.player(fp[thrower].team, fp[thrower].pid);
            if (qs) qs->pass_int++;
            PlayerStats* ds = stats.player(D.team, D.pid);
            if (ds) ds->ints++;
            notify(N_INTERCEPTION, "INTERCEPTION!", D.P ? player_last(*D.P) : "");
            stadium::set_excitement(1.0f);
            return;
        }
        if (u < pi + pd) {
            // deflected: the ball pops into the air and stays live
            D.anim = A_SWAT;
            D.anim_t = 0;
            ball.v = Vec3f(ball.v.x * 0.25f + rng.frange(-2, 2), ball.v.y * 0.25f + rng.frange(-2, 2), rng.frange(2.0f, 4.5f));
            PlayerStats* ds = stats.player(D.team, D.pid);
            if (ds) ds->pd++;
            notify(N_DEFLECTED, "DEFLECTED");
            return;
        }
    }
    if (!rec_in) return;
    s_tried |= 1u << rec;
    FieldPlayer& R = fp[rec];
    float p = catch_probability(cc);
    if (cfg.user_team >= 0 && !cpu_only) {
        // difficulty: help the user's receivers a little on easy, less on hard
        bool user_rec = R.team == cfg.user_team;
        if (user_rec) p *= cfg.difficulty == 0 ? 1.08f : (cfg.difficulty == 2 ? 0.96f : 1.0f);
        else p *= cfg.difficulty == 0 ? 0.92f : (cfg.difficulty == 2 ? 1.03f : 1.0f);
    }
    bool sideline_out = ball.p.y < 0.0f || ball.p.y > FIELD_W || R.p.y < 0.0f || R.p.y > FIELD_W;
    if (sideline_out) p *= R.p.y < -0.3f || R.p.y > FIELD_W + 0.3f ? 0.0f : 0.5f;
    if (rng.unit() < p) {
        R.st = S_CATCH;
        R.st_t = cc.type == CT_RAC ? 0.1f : 0.35f;
        R.catch_type = (uint8_t)cc.type;
        R.anim = cc.type == CT_DIVE ? A_CATCH_DIVE : (z > 2.2f ? A_CATCH_HIGH : (z < 0.7f ? A_CATCH_LOW : (cc.sideline ? A_CATCH_SIDELINE : A_CATCH_HANDS)));
        R.anim_t = 0;
        if (cc.type == CT_POSSESSION) R.v = R.v * 0.6f;
        if (cc.type == CT_AGGRESSIVE) R.v = R.v * 0.5f;
        int thrower = ball.thrower;
        give_ball(rec);
        // stats
        PlayerStats* qs = stats.player(fp[thrower].team, fp[thrower].pid);
        if (qs) qs->pass_cmp++;
        PlayerStats* rs = stats.player(R.team, R.pid);
        if (rs) rs->rec++;
        stats.t[R.team].pass_cmp++;
        if (cc.type == CT_DIVE) {
            R.st = S_GROUND;
            R.st_t = 0.8f;
            if (def_near < 3.0f) { end_play(END_DOWN); return; }
        }
        if (sideline_out || R.p.y < 0 || R.p.y > FIELD_W) { end_play(END_OOB); return; }
        if (cc.big_hit && def_best >= 0) {
            fp[def_best].tackle_cool = 0;
        }
        excitement = 0.6f;
    } else {
        // dropped / knocked away
        notify(N_DROPPED, "DROPPED");
        ball.v = Vec3f(ball.v.x * 0.2f + rng.frange(-1, 1), ball.v.y * 0.2f + rng.frange(-1, 1), rng.frange(0.5f, 2.0f));
    }
}

// --------------------------------------------------------------- tackles
static void credit_tackle(Match& m, int i) {
    if (m.tackler_credit[0] < 0) m.tackler_credit[0] = (int8_t)i;
    else if (m.tackler_credit[1] < 0 && m.tackler_credit[0] != i) m.tackler_credit[1] = (int8_t)i;
}

void Match::check_tackles(float dt) {
    (void)dt;
    if (carrier < 0 || play_dead) return;
    FieldPlayer& C = fp[carrier];
    if (C.st == S_GROUND) {
        // a carrier on the ground is down by contact once a defender touches him
        int nd = -1;
        float d;
        nd = nearest_opponent(carrier, &d);
        if (nd >= 0 && d < 1.6f) { credit_tackle(*this, nd); end_play(END_DOWN); }
        else if (C.st_t <= 0.05f) { C.st = S_NORMAL; }
        return;
    }
    int helpers = 0;
    for (int j = 0; j < NFP; j++) {
        FieldPlayer& T = fp[j];
        if (T.team == C.team || T.pid < 0 || T.st == S_GROUND) continue;
        if ((T.p - C.p).len() < 1.25f) helpers++;
    }
    for (int j = 0; j < NFP; j++) {
        FieldPlayer& T = fp[j];
        if (T.team == C.team || T.pid < 0 || T.st == S_GROUND || T.tackle_cool > 0) continue;
        float d = (T.p - C.p).len();
        bool diving = T.st == S_DIVE;
        float reach = diving ? 1.5f : 0.95f;
        // an arm off a run block; a pass rusher still on his blocker has to shed first
        if (T.st == S_ENGAGED) reach = (carrier == qb && !is_run_play && !qb_scramble) ? 0.55f : 1.15f;
        if (d > reach) continue;
        // CPU tacklers sometimes go for the big hit
        int type = TT_WRAP;
        if (diving) type = TT_DIVE;
        else if (T.user && !cpu_only) type = input::down(K_8) ? TT_HIT : TT_WRAP;
        else if (A(T, AT_POW) > 72 && T.v.len() > 5.0f && rng.chance(0.12f + cfg.difficulty * 0.04f)) type = TT_HIT;
        TackleContext tc;
        memset(&tc, 0, sizeof tc);
        tc.tak = T.P->a[AT_TAK]; tc.pow = T.P->a[AT_POW]; tc.str_t = T.P->a[AT_STR]; tc.awr_t = T.P->a[AT_AWR];
        tc.mass_t = body_mass(T.body);
        Vec2 n = (C.p - T.p).norm();
        tc.speed_t = rg_max(0.0f, T.v.dot(n));
        tc.stamina_t = T.stamina;
        tc.type = type;
        tc.bal = C.P->a[AT_BAL]; tc.trk = C.P->a[AT_TRK]; tc.elu = C.P->a[AT_ELU]; tc.juk = C.P->a[AT_JUK];
        tc.spn = C.P->a[AT_SPN]; tc.str_c = C.P->a[AT_STR]; tc.car = C.P->a[AT_CAR]; tc.agi = C.P->a[AT_AGI];
        tc.mass_c = body_mass(C.body);
        tc.speed_c = C.v.len();
        tc.stamina_c = C.stamina;
        tc.move = C.st == S_MOVE ? (int)C.move : (int)MV_NONE;
        tc.move_timing = C.st == S_MOVE ? rg_clamp(1.0f - fabsf(C.move_t - 0.15f) * 2.5f, 0.2f, 1.0f) : 0.0f;
        if (C.move == MV_PROTECT && C.st == S_MOVE) tc.move_timing = 1.0f;
        float cv = C.v.len();
        // n points from the tackler to the carrier: carrier running along n = hit from behind
        tc.angle = cv > 0.5f ? rg_clamp((C.v.dot(n) / cv + 1.0f) * 0.5f, 0.0f, 1.0f) : 0.3f;
        tc.helpers = helpers - 1;
        if (T.st == S_ENGAGED) tc.tak = (int)(tc.tak * 0.7f);
        float bias = 0;
        if (cfg.user_team >= 0 && !cpu_only) {
            bool user_carrier = C.team == cfg.user_team;
            static const float ub[3] = {-0.08f, 0.0f, 0.05f};
            static const float db[3] = {0.07f, 0.0f, -0.04f};
            bias = user_carrier ? ub[cfg.difficulty] : db[cfg.difficulty];
        }
        tc.difficulty_bias = bias;
        TackleResult r = resolve_tackle(tc, rng);
        T.tackle_cool = 0.7f;
        T.anim = type == TT_HIT ? A_TACKLE_HIT : (type == TT_DIVE ? A_TACKLE_DIVE : A_TACKLE_WRAP);
        T.anim_t = 0;
        if (r.tackled) {
            bool is_qb_sack = carrier == qb && !pass_thrown && !handed_off && !is_run_play && yards_past_los(C.p) < 0.5f &&
                              !is_kick && call.kind != CALL_KNEEL;
            credit_tackle(*this, j);
            C.st = S_GROUND;
            C.st_t = 1.2f;
            float fwd = r.forward_progress;
            C.p += Vec2(dir * (C.team == off_team ? 1.0f : -1.0f) * fwd * 0.5f, 0);
            C.anim = fwd >= 0 ? A_FALL_FWD : A_FALL_BACK;
            if (is_qb_sack) C.anim = A_SACKED;
            C.anim_t = 0;
            T.st = S_GROUND;
            T.st_t = 1.0f;
            T.v = C.v * 0.5f;
            if (r.big_hit) {
                big_hit = true;
                notify(N_BIG_HIT, "BIG HIT!");
                stadium::set_excitement(0.9f);
            }
            // facemask
            if (cfg.pen_freq > 0 && rng.unit() < 0.004f * penalty_freq_scale(cfg.pen_freq) * (type == TT_HIT ? 2.0f : 1.0f))
                throw_flag(PEN_FACEMASK, T.team, T.number, C.p.x);
            if (r.fumble && !is_kick) {
                fumble(carrier, C.v.len() > 0.5f ? C.v : Vec2(dir, 0));
                if (tackler_credit[0] >= 0) {
                    PlayerStats* ps = stats.player(T.team, T.pid);
                    if (ps) ps->ff++;
                }
                return;
            }
            if (is_qb_sack) {
                sacked_flag = true;
                notify(N_SACK, "SACK!", player_last(*T.P));
                PlayerStats* ps = stats.player(T.team, T.pid);
                if (ps) ps->sacks++;
                stadium::set_excitement(0.8f);
            }
            end_play(END_DOWN);
            return;
        }
        // broken tackle
        if (r.tackler_falls) {
            T.st = S_GROUND;
            T.st_t = 0.9f;
            T.anim = rng.chance(0.5f) ? A_FALL_SIDE_L : A_FALL_SIDE_R;
            T.anim_t = 0;
        } else {
            T.st = S_STUMBLE;
            T.st_t = 0.5f;
        }
        if (r.carrier_stumbles && C.st != S_MOVE) {
            C.st = S_STUMBLE;
            C.st_t = 0.4f;
        }
        return;   // one tackle attempt per tick
    }
}

// ------------------------------------------------------------ boundaries
void Match::check_boundaries() {
    if (carrier < 0 || play_dead) return;
    FieldPlayer& C = fp[carrier];
    float yl = x_to_yl(gs, C.team, C.p.x + cosf(C.face) * 0.25f);
    if (yl >= 100.0f && C.p.y >= 0 && C.p.y <= FIELD_W) {
        end_play(END_TD);
        return;
    }
    if (C.p.y < 0.0f || C.p.y > FIELD_W || C.p.x < -10.0f || C.p.x > 110.0f) {
        C.p.y = rg_clamp(C.p.y, 0.0f, FIELD_W);
        end_play(END_OOB);
        return;
    }
    // QB slide (user: 0 key while running) gives himself up
    if (slide) end_play(END_DOWN);
}

// --------------------------------------------------------------- play end
void Match::end_play(int end_type) {
    if (play_dead) return;
    play_dead = true;
    out.end = (uint8_t)end_type;
    if (carrier >= 0) {
        out.team_with_ball = fp[carrier].team;
        out.spot_x = fp[carrier].p.x;
    } else {
        if (end_type == END_INCOMPLETE) out.team_with_ball = (int8_t)off_team;
        else if (end_type != END_OOB || out.team_with_ball < 0) out.team_with_ball = (int8_t)off_team;
        out.spot_x = ball.p.x;
    }
    if (end_type == END_INCOMPLETE) out.spot_x = los_x;
    out.possession_changed = out.team_with_ball != off_team;
    if (end_type == END_TD) out.spot_x = yl_to_x(gs, out.team_with_ball, 100.5f);
    if (pen.type != PEN_NONE) out.pen = pen;
    phase = MP_DEAD;
    phase_t = 0;
    dead_t = 1.6f;
    if (end_type == END_TD) dead_t = 2.4f;
    // stop everyone that was engaged; celebrate touchdowns
    for (int i = 0; i < NFP; i++) {
        if (fp[i].st == S_ENGAGED) { fp[i].st = S_NORMAL; fp[i].eng = -1; }
    }
    if (end_type == END_TD) {
        celebrate_team = out.team_with_ball;
        for (int i = 0; i < NFP; i++) {
            FieldPlayer& f = fp[i];
            if (f.pid < 0 || f.st == S_GROUND) continue;
            if (f.team == celebrate_team && (i == carrier || (f.p - fp[carrier >= 0 ? carrier : 0].p).len() < 12.0f)) {
                f.st = S_CELEBRATE;
                static const uint8_t cel[4] = {A_CELEBRATE_ARMS, A_CELEBRATE_SPIKE, A_CELEBRATE_DANCE, A_CELEBRATE_FLEX};
                f.anim = i == carrier ? cel[rng.range(1, 3)] : (uint8_t)A_CELEBRATE_ARMS;
                f.anim_t = 0;
            } else if (f.team != celebrate_team && f.st != S_GROUND) {
                f.anim = A_DEJECTED;
                f.anim_t = 0;
                f.st = S_CELEBRATE;
            }
        }
        stadium::set_excitement(1.0f);
        // excessive celebration (rare)
        if (cfg.pen_freq > 0 && rng.unit() < 0.02f * penalty_freq_scale(cfg.pen_freq) && pen.type == PEN_NONE) {
            out.pen.type = PEN_UNSPORTSMANLIKE;
            out.pen.team = (int8_t)celebrate_team;
            out.pen.player_num = carrier >= 0 ? fp[carrier].number : 0;
            flag.active = true;
            flag.p = Vec3f(out.spot_x, ball.p.y, 0.04f);
            flag.v = Vec3f(0, 0, 0);
        }
    }
    if (end_type == END_INCOMPLETE && !(call.kind == CALL_SPIKE)) notify(N_INCOMPLETE, "INCOMPLETE");
}

// Applies the finished play to the rules, stats and notifications.
void Match::apply_result() {
    // stats before the rules change possession
    stats_play_end();
    int prev_pos = gs.possession;
    int prev_score[2] = {gs.score[0], gs.score[1]};
    float prev_clock = gs.clock;
    int prev_q = gs.quarter;
    int off = off_team;
    rules_apply(gs, out);
    uint32_t ev = gs.events;
    char buf[44], sub[44];
    const char* oabbr = g_teams[cfg.team[off]].abbr;
    (void)prev_pos;
    if (ev & EV_PENALTY) {
        const Penalty& p = gs.last_pen;
        bool on_off = p.team == off;
        snprintf(buf, sizeof buf, "%s", penalty_name(p.type));
        if (ev & EV_PEN_DECLINED) snprintf(sub, sizeof sub, "#%d %s - DECLINED", p.player_num, on_off ? "OFFENSE" : "DEFENSE");
        else snprintf(sub, sizeof sub, "#%d %s %d YDS", p.player_num, on_off ? "OFFENSE" : "DEFENSE", penalty_yards(p.type));
        notify(N_PENALTY, buf, sub);
        int t = p.team;
        if (t >= 0 && t < 2 && !(ev & EV_PEN_DECLINED)) {
            stats.t[t].penalties++;
            stats.t[t].pen_yds += (int16_t)penalty_yards(p.type);
        }
    }
    if (ev & EV_TD) {
        int scorer = gs.last_scorer;
        snprintf(buf, sizeof buf, "TOUCHDOWN %s!", g_teams[cfg.team[scorer]].name);
        snprintf(sub, sizeof sub, "%s %d  %s %d", g_teams[cfg.team[0]].abbr, gs.score[0], g_teams[cfg.team[1]].abbr, gs.score[1]);
        notify(N_TOUCHDOWN, buf, sub);
    }
    if (ev & EV_FG) notify(N_FIELD_GOAL, "FIELD GOAL IS GOOD!");
    if (ev & EV_FG_MISS) notify(N_NO_GOOD, "NO GOOD!");
    if (ev & EV_XP) notify(N_EXTRA_POINT, "EXTRA POINT GOOD");
    if (ev & EV_XP_MISS) notify(N_NO_GOOD, "EXTRA POINT NO GOOD");
    if (ev & EV_2PT) notify(N_TWO_POINT, "TWO-POINT CONVERSION GOOD");
    if (ev & EV_2PT_FAIL) notify(N_NO_GOOD, "TWO-POINT TRY FAILS");
    if (ev & EV_SAFETY) notify(N_SAFETY, "SAFETY!");
    if (ev & EV_DOWNS) notify(N_TURNOVER_DOWNS, "TURNOVER ON DOWNS");
    if ((ev & EV_TOUCHBACK) && !(ev & EV_TD)) notify(N_TOUCHBACK, "TOUCHBACK");
    if ((ev & EV_FIRST_DOWN) && !(ev & (EV_TD | EV_TURNOVER | EV_PENALTY)) && !out.possession_changed) {
        notify(N_FIRST_DOWN, "FIRST DOWN", oabbr);
        stats.t[off].first_downs++;
    }
    if (ev & EV_TWO_MIN) notify(N_TWO_MIN, "TWO-MINUTE WARNING");
    if (ev & EV_END_QTR) {
        if (ev & EV_GAME_OVER) notify(N_FINAL, "FINAL");
        else if (ev & EV_HALFTIME) notify(N_HALFTIME, "HALFTIME");
        else if (ev & EV_OVERTIME) notify(N_OVERTIME, "OVERTIME");
        else notify(N_END_QUARTER, "END OF QUARTER");
    }
    // game winner: the deciding score in the last moments
    if (gs.phase == PH_GAME_OVER && gs.winner >= 0) {
        bool scored = gs.score[gs.winner] != prev_score[gs.winner];
        bool was_close = prev_score[gs.winner] <= prev_score[1 - gs.winner];
        if (scored && was_close && (prev_q >= 5 || (prev_q == 4 && prev_clock < 30)))
            notify(N_GAME_WINNER, "GAME WINNER!", g_teams[cfg.team[gs.winner]].name);
    }
    // quarter scoring for the box score
    for (int t = 0; t < 2; t++) {
        int q = rg_clamp(prev_q - 1, 0, 7);
        stats.t[t].score_q[q] += (int16_t)(gs.score[t] - prev_score[t]);
    }
    // stamina: the players in this play tire, the rest recover
    if (cfg.fatigue) {
        bool on[2][ROSTER_MAX];
        memset(on, 0, sizeof on);
        for (int i = 0; i < NFP; i++) {
            FieldPlayer& f = fp[i];
            if (f.pid < 0 || f.roster_idx < 0) continue;
            int t = f.team;
            on[t][f.roster_idx] = true;
            float drain = 0.035f + (i == last_carrier ? 0.035f : 0.0f) + (f.job == J_ROUTE ? 0.02f : 0.0f) +
                          (f.body == BT_OL || f.body == BT_DL ? 0.015f : 0.0f);
            drain *= 1.6f - A(f, AT_STA) / 100.0f;
            stamina[t][f.roster_idx] = rg_max(0.25f, stamina[t][f.roster_idx] - drain);
        }
        for (int t = 0; t < 2; t++)
            for (int r = 0; r < ROSTER_MAX; r++)
                if (!on[t][r]) stamina[t][r] = rg_min(1.0f, stamina[t][r] + 0.09f);
    }
    // injuries (optional): rare, after big hits
    if (cfg.injuries && last_carrier >= 0 && big_hit && rng.chance(0.06f)) {
        FieldPlayer& f = fp[last_carrier];
        if (f.roster_idx >= 0 && f.pos != P_QB) {
            injured[f.team][f.roster_idx] = (uint8_t)rng.range(1, 4);
            char b[44];
            snprintf(b, sizeof b, "INJURY: #%d %s", f.number, player_last(*f.P));
            notify(N_INJURY, b, "OUT FOR THE GAME");
        }
    }
    // next ball spot: between the hashes
    if (carrier >= 0 || out.end == END_OOB || out.end == END_DOWN) {
        float y = out.end == END_OOB || carrier < 0 ? ball.p.y : fp[carrier].p.y;
        ball_y = rg_clamp(y, HASH_Y0, HASH_Y1);
    }
    if (gs.phase == PH_KICKOFF || gs.phase == PH_PAT) ball_y = FIELD_W * 0.5f;
    // CPU timeouts late in a half when trailing
    for (int t = 0; t < 2; t++) {
        bool cpu = cpu_only || cfg.user_team != t;
        if (!cpu || gs.phase != PH_PLAY || !gs.clock_running || gs.timeouts[t] == 0) continue;
        int diff = gs.score[t] - gs.score[1 - t];
        bool late = (gs.quarter == 4 && gs.clock < 150) || (gs.quarter == 2 && gs.clock < 60 && gs.possession == t);
        if (late && diff < 0 && diff >= -16) { call_timeout(t); break; }
    }
    excitement = 0;
    stadium::set_excitement(0.3f);
    phase = MP_RESULT;
    phase_t = 0;
}

void Match::stats_play_end() {
    int off = off_team;
    if (out.end == END_NO_PLAY) return;
    TeamGameStats& T = stats.t[off];
    T.plays++;
    float gained = 0;
    if (!out.possession_changed && out.end != END_INCOMPLETE) gained = (out.spot_x - los_x) * dir;
    if (out.end == END_TD && !out.possession_changed) gained = (yl_to_x(gs, off, 100) - los_x) * dir;
    int g = (int)floorf(gained + 0.5f);
    if (gs.phase == PH_PLAY && gs.down == 3) {
        T.third_att++;
        float togo = gs.fd - gs.los;
        if (gained >= togo && !out.possession_changed) T.third_conv++;
    }
    if (gs.phase == PH_PLAY && gs.down == 4 && !is_kick) {
        T.fourth_att++;
        float togo = gs.fd - gs.los;
        if (gained >= togo && !out.possession_changed) T.fourth_conv++;
    }
    if (is_kick) { kick_stats(*this); return; }
    if (call.kind == CALL_KNEEL) return;
    if (pass_thrown || sacked_flag) {
        int qbi = ball.thrower >= 0 ? ball.thrower : 0;
        PlayerStats* qs = stats.player(off, fp[qbi].pid);
        if (sacked_flag) {
            if (qs) qs->sacked++;
            T.sacks_allowed++;
            T.pass_yds += (int16_t)g;    // team passing yards are net of sacks
            T.total_yds += (int16_t)g;
            return;
        }
        if (call.kind == CALL_SPIKE) return;
        if (qs) qs->pass_att++;
        T.pass_att++;
        if (pass_target >= 0) {
            PlayerStats* ts = stats.player(off, fp[pass_target].pid);
            if (ts) ts->targets++;
        }
        bool complete = last_carrier >= 0 && fp[last_carrier].team == off && last_carrier != qbi;
        if (complete && !out.turnover) {
            if (qs) { qs->pass_yds += (int16_t)g; if (out.end == END_TD) qs->pass_td++; }
            PlayerStats* rs = stats.player(off, fp[last_carrier].pid);
            if (rs) { rs->rec_yds += (int16_t)g; if (out.end == END_TD) rs->rec_td++; }
            T.pass_yds += (int16_t)g;
            T.total_yds += (int16_t)g;
        }
    } else if (last_carrier >= 0 && fp[last_carrier].team == off) {
        PlayerStats* rs = stats.player(off, fp[last_carrier].pid);
        if (rs) {
            rs->rush_att++;
            rs->rush_yds += (int16_t)g;
            if (out.end == END_TD) rs->rush_td++;
        }
        T.rush_att++;
        T.rush_yds += (int16_t)g;
        T.total_yds += (int16_t)g;
    }
    // defensive return touchdowns
    if (out.end == END_TD && out.possession_changed && carrier >= 0) {
        PlayerStats* ds = stats.player(fp[carrier].team, fp[carrier].pid);
        if (ds) ds->def_td++;
    }
    for (int k = 0; k < 2; k++)
        if (tackler_credit[k] >= 0) {
            PlayerStats* ps = stats.player(fp[tackler_credit[k]].team, fp[tackler_credit[k]].pid);
            if (ps) ps->tackles++;
        }
}

// ------------------------------------------------------------ user input
void Match::user_control(float dt) {
    if (user_idx < 0) return;
    FieldPlayer& f = fp[user_idx];
    int dx, dy;
    input::direction(&dx, &dy);
    user_steered = dx != 0 || dy != 0;
    Vec3f r3 = rig.cam.right, f3 = rig.cam.fwd;
    Vec2 rr = Vec2(r3.x, r3.y).norm(), ff = Vec2(f3.x, f3.y).norm();
    Vec2 w = (rr * (float)dx + ff * (float)dy).norm();
    f.sprint = input::down(K_CTRL);
    float spd = f.top;
    f.want = w * spd;
    if (f.sprint && w.len2() > 0) f.stamina = rg_max(0.3f, f.stamina - dt * 0.01f);
    bool has_ball = carrier == user_idx;
    bool qb_pocket = has_ball && user_idx == qb && !pass_thrown && !handed_off && yards_past_los(f.p) < 0.0f && !is_run_play;
    if (qb_pocket) {
        // automatic drop for the first moments unless the user moves
        if (!dx && !dy && play_t < 1.4f) ai_qb(user_idx, dt);
        // receiver buttons 1..5
        static const Key nk[5] = {K_1, K_2, K_3, K_4, K_5};
        for (int k = 0; k < 5; k++) {
            int rcv = -1;
            for (int i = 6; i <= 10; i++) if (fp[i].rec_key == k + 1) rcv = i;
            if (rcv < 0 || !input_fresh) continue;
            bool rel_bullet = input::released(nk[k]) && input::held_ms(nk[k]) >= 280;
            bool tap = input::released(nk[k]) && input::held_ms(nk[k]) < 280;
            bool auto_bullet = input::down(nk[k]) && input::held_ms(nk[k]) >= 600;
            if (!(rel_bullet || tap || auto_bullet)) continue;
            int type = PT_NORMAL;
            if (rel_bullet || auto_bullet) type = PT_BULLET;
            if (input::down(K_SHIFT)) type = PT_LOB;
            if (input::down(K_CTRL)) type = PT_TOUCH;
            int place = PP_NONE;
            if (dy > 0) place = PP_HIGH;
            else if (dy < 0) place = PP_LOW;
            else if (dx != 0) {
                // lead towards the screen side pressed: decide in/out from the receiver's field position
                Vec2 lat = rr * (float)dx;
                float side = (fp[rcv].p.y - FIELD_W * 0.5f) * lat.y;
                place = side > 0 ? PP_LEAD_OUT : PP_LEAD_IN;
            }
            throw_pass(rcv, type, place);
            return;
        }
        if (input_fresh && input::pressed(K_0)) { throw_away(); return; }
        if (input_fresh && input::pressed(K_TAB) && pump_t <= 0) {
            pump_t = 0.45f;
            f.anim = A_PUMP;
            f.anim_t = 0;
            // defenders with low awareness bite on the pump
            for (int i = DEF0; i < NFP; i++)
                if ((fp[i].job == J_ZONE || fp[i].job == J_MAN) && rng.unit() > A(fp[i], AT_AWR) / 110.0f) fp[i].react = 0.5f;
        }
        if (pump_t > 0) pump_t -= dt;
        return;
    }
    if (has_ball) {
        // ball-carrier moves (numeric keypad laid out spatially)
        if (!input_fresh || f.move_cool > 0 || f.st != S_NORMAL) return;
        int mv = MV_NONE, mdir = 0;
        if (input::pressed(K_7)) { mv = MV_JUKE; mdir = 1; }
        else if (input::pressed(K_9)) { mv = MV_JUKE; mdir = -1; }
        else if (input::pressed(K_SHIFT)) { mv = MV_JUKE; mdir = dx > 0 ? -1 : 1; }
        else if (input::pressed(K_5) || input::pressed(K_TAB)) mv = MV_SPIN;
        else if (input::pressed(K_4)) { mv = MV_STIFF; mdir = 1; }
        else if (input::pressed(K_6) || input::pressed(K_VAR)) { mv = MV_STIFF; mdir = -1; }
        else if (input::pressed(K_2)) mv = MV_TRUCK;
        else if (input::pressed(K_8)) mv = MV_HURDLE;
        else if (input::pressed(K_1) || input::pressed(K_DEL)) mv = MV_DIVE;
        else if (input::pressed(K_3) || input::pressed(K_PERIOD)) mv = MV_PROTECT;
        else if (input::pressed(K_0) && user_idx == qb) { slide = true; return; }
        if (mv != MV_NONE) start_move(*this, user_idx, mv, mdir);
        return;
    }
    // defense / no ball: 1 = dive tackle toward the carrier, 7 = swat, 9 = play ball
    if (input_fresh && carrier >= 0 && fp[carrier].team != f.team && f.st == S_NORMAL) {
        float d = (fp[carrier].p - f.p).len();
        if (input::pressed(K_1) && d < 3.0f) {
            Vec2 to = (fp[carrier].p + fp[carrier].v * 0.2f - f.p).norm();
            f.st = S_DIVE;
            f.st_t = 0.45f;
            f.v = to * rg_max(f.v.len(), 5.5f);
            f.anim = A_TACKLE_DIVE;
            f.anim_t = 0;
        }
    }
    if (input_fresh && (input::pressed(K_7) || input::pressed(K_9)) && ball.state == BS_PASS) {
        f.anim = input::pressed(K_7) ? A_SWAT : A_INT_JUMP;
        f.anim_t = 0;
    }
    // receiver catch-type buttons while the ball is in the air
    if (ball.state == BS_PASS && f.team == off_team) {
        if (input::down(K_8)) f.catch_type = CT_AGGRESSIVE;
        else if (input::down(K_5)) f.catch_type = CT_POSSESSION;
        else if (input::down(K_2)) f.catch_type = CT_RAC;
        else if (input::down(K_1)) f.catch_type = CT_DIVE;
        if (!dx && !dy) ai_player(user_idx, dt);   // auto-adjust to the ball when not steering
    }
    // user pass rusher / blocker without input keeps playing his assignment
    if (!dx && !dy && ball.state != BS_PASS) ai_player(user_idx, dt);
}
