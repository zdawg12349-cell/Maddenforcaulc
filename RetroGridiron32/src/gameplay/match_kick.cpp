// Special teams: kickoffs (deep, squib-free, onside), punts (protection,
// gunners, fair catches, downing, touchbacks, blocks), field goals and
// extra points (holder, snap, uprights / crossbar, blocks), the three-click
// kick meter and the kick-return blocking AI.
#include "match.h"
#include "../entities/stadium.h"
#include "../platform/input.h"

static inline float A(const FieldPlayer& f, int a) { return (float)f.P->a[a]; }

#define KICK_DRAG 0.12f          // extra drag of an end-over-end kick (per second)
#define POST_HALF 3.083f         // half the distance between the uprights (18'6")
#define CROSSBAR 3.333f          // crossbar height (10 ft)
#define POST_TOP 13.33f          // top of the uprights

static uint32_t s_tried;         // receiving players that already tried to field this kick
static float s_rest_t;           // how long a kicked ball has been at rest
static float s_catch_x;          // where the return started
static float s_kick_t;           // play time of the kick
static float s_place_t;          // FG: when the holder placed the ball
static bool s_blocked;
static bool s_fg_good;
static float s_kick_from_x;      // FG: spot of the kick

static void steer(FieldPlayer& f, const Vec2& target, float frac, bool arrive = true) {
    Vec2 d = target - f.p;
    float l = d.len();
    float sp = f.top * frac;
    if (arrive && l < 1.2f) sp *= l / 1.2f;
    f.want = l > 1e-4f ? d * (sp / l) : Vec2(0, 0);
}

// Integrates a kick exactly like the live simulation (without bounces) and
// returns the time and point where it first comes down to catch height and
// to the ground.
static void sim_kick(Vec3f p, Vec3f v, float catch_z, Vec3f* catch_pt, float* catch_T, Vec3f* land, float* land_T) {
    float t = 0;
    bool got_catch = false;
    for (int i = 0; i < 400; i++) {
        if (p.z > 0.2f) v = v * (1.0f - KICK_DRAG * SIM_DT);
        float drag = 1.0f - BALL_DRAG * SIM_DT;
        v.x *= drag;
        v.y *= drag;
        v.z -= BALL_G * SIM_DT;
        p = p + v * SIM_DT;
        t += SIM_DT;
        if (!got_catch && v.z < 0 && p.z <= catch_z) {
            got_catch = true;
            if (catch_pt) *catch_pt = p;
            if (catch_T) *catch_T = t;
        }
        if (p.z <= 0.12f && v.z < 0) break;
    }
    if (!got_catch) {
        if (catch_pt) *catch_pt = p;
        if (catch_T) *catch_T = t;
    }
    if (land) *land = p;
    if (land_T) *land_T = t;
}

// Ends a kick play with an explicit possession / spot (end_play assumes
// the snapping team when nobody holds the ball).
static void kick_dead(Match& m, int end, int team_with_ball, float spot_x) {
    m.end_play(end);
    m.out.team_with_ball = (int8_t)team_with_ball;
    m.out.spot_x = spot_x;
    m.out.possession_changed = team_with_ball != m.off_team;
}

// Best kick returner on a roster: speed, quickness, hands, vision.
static int pick_returner(Match& m, int team, bool* used) {
    League& L = *m.cfg.league;
    const TeamRoster& r = L.rosters[m.cfg.team[team]];
    int best = -1;
    float bs = -1;
    for (int i = 0; i < r.count; i++) {
        if (used[i] || m.injured[team][i]) continue;
        const Player& p = L.players[r.ids[i]];
        if (p.pos != P_WR && p.pos != P_HB && p.pos != P_CB && p.pos != P_FS && p.pos != P_SS) continue;
        float s = p.a[AT_SPD] * 0.45f + p.a[AT_ACC] * 0.15f + p.a[AT_AGI] * 0.15f + p.a[AT_CTH] * 0.1f + p.a[AT_ELU] * 0.15f;
        // starters at QB-level importance are spared; starting WR1 rarely returns
        if (depth_player(L, m.cfg.team[team], p.pos, 0) == r.ids[i]) s -= 6;
        if (s > bs) { bs = s; best = i; }
    }
    if (best < 0) {
        for (int i = 0; i < r.count; i++) if (!used[i]) { best = i; break; }
        if (best < 0) best = 0;
    }
    used[best] = true;
    return r.ids[best];
}

// Lateral play-relative coordinate for a world y.
static float yr_of(const Match& m, float wy) { return (wy - m.ball_y) * m.dir; }

static void reset_kick_state() {
    s_tried = 0;
    s_rest_t = 0;
    s_catch_x = 0;
    s_kick_t = 0;
    s_place_t = -1;
    s_blocked = false;
    s_fg_good = false;
}

// -------------------------------------------------------------- set-ups
void Match::setup_kickoff() {
    bool used[2][ROSTER_MAX];
    memset(used, 0, sizeof used);
    reset_kick_state();
    int kt = off_team, rt = def_team;
    is_run_play = false;
    qb = -1;
    ball_y = FIELD_W * 0.5f;
    bool onside = call.kind == CALL_ONSIDE;
    int side = rng.chance(0.5f) ? 1 : -1;
    // kicking team
    place_player(0, kt, choose_personnel(kt, P_K, 0, used[kt]), P_K, -7.0f, onside ? side * 1.5f : -1.5f);
    fp[0].job = J_KICKER;
    static const uint8_t cov[10] = {P_OLB, P_MLB, P_SS, P_CB, P_WR, P_FS, P_OLB, P_CB, P_TE, P_HB};
    for (int k = 0; k < 10; k++) {
        float y;
        if (onside) y = side * (1.0f + (k % 5) * 2.2f) + (k >= 5 ? -side * 6.0f : 0.0f);
        else y = (k < 5 ? 1.0f : -1.0f) * (3.0f + (k % 5) * 4.6f);
        place_player(1 + k, kt, choose_personnel(kt, cov[k], 1, used[kt]), cov[k], -1.0f, y);
        fp[1 + k].job = J_COVER;
    }
    // receiving team
    float to_goal = 100.0f - gs.kick_from;
    int ret = pick_returner(*this, rt, used[rt]);
    place_player(DEF0, rt, ret, L_pos(ret), rg_min(to_goal + 2.0f, 68.0f), 0.0f);
    fp[DEF0].job = J_RETURNER;
    int ret2 = pick_returner(*this, rt, used[rt]);
    place_player(DEF0 + 1, rt, ret2, L_pos(ret2), rg_min(to_goal - 6.0f, 60.0f), -6.0f);
    fp[DEF0 + 1].job = J_RETURNER;
    static const uint8_t front[5] = {P_TE, P_OLB, P_MLB, P_SS, P_OLB};
    static const uint8_t mid[4] = {P_FB, P_TE, P_CB, P_HB};
    bool hands = onside || (gs.quarter >= 4 && gs.clock < 150 && gs.score[kt] < gs.score[rt]);
    for (int k = 0; k < 5; k++) {
        float y = -16.0f + k * 8.0f;
        place_player(DEF0 + 2 + k, rt, choose_personnel(rt, front[k], 1, used[rt]), front[k], hands ? 11.5f : 12.0f, hands ? y * 0.6f : y);
        fp[DEF0 + 2 + k].job = J_KICK_BLOCK;
    }
    for (int k = 0; k < 4; k++) {
        float y = -12.0f + k * 8.0f;
        place_player(DEF0 + 7 + k, rt, choose_personnel(rt, mid[k], 1, used[rt]), mid[k], hands ? 17.0f : rg_min(to_goal - 18.0f, 40.0f), y);
        fp[DEF0 + 7 + k].job = J_KICK_BLOCK;
    }
    kick_returner = DEF0;
    for (int i = 0; i < NFP; i++) fp[i].eligible = false;
}

int Match::L_pos(int pid) const { return pid >= 0 ? (int)cfg.league->players[pid].pos : (int)P_WR; }

void Match::setup_punt() {
    bool used[2][ROSTER_MAX];
    memset(used, 0, sizeof used);
    reset_kick_state();
    int kt = off_team, rt = def_team;
    is_run_play = false;
    // punter (index 0 receives the snap)
    place_player(0, kt, choose_personnel(kt, P_P, 0, used[kt]), P_P, -14.0f, 0.0f);
    fp[0].job = J_PUNTER;
    qb = 0;
    static const float ly[5] = {2.6f, 1.3f, 0.0f, -1.3f, -2.6f};
    for (int k = 0; k < 5; k++) {
        int pos = P_LT + k;
        place_player(1 + k, kt, choose_personnel(kt, pos, 1, used[kt]), pos, k == 2 ? -0.55f : -0.75f, ly[k]);
        fp[1 + k].job = k == 2 ? J_SNAPPER : J_PASS_BLOCK;
    }
    // wings and personal protector
    place_player(6, kt, choose_personnel(kt, P_TE, 1, used[kt]), P_TE, -1.6f, 3.9f);
    place_player(7, kt, choose_personnel(kt, P_OLB, 1, used[kt]), P_OLB, -1.6f, -3.9f);
    place_player(8, kt, choose_personnel(kt, P_FB, 0, used[kt]), P_FB, -5.5f, 0.8f);
    for (int k = 6; k <= 8; k++) fp[k].job = J_PASS_BLOCK;
    // gunners split wide
    float gl = yr_of(*this, dir > 0 ? FIELD_W - 4.0f : 4.0f);
    float gr = yr_of(*this, dir > 0 ? 4.0f : FIELD_W - 4.0f);
    place_player(9, kt, choose_personnel(kt, P_CB, 2, used[kt]), P_CB, -0.8f, gl);
    place_player(10, kt, choose_personnel(kt, P_WR, 2, used[kt]), P_WR, -0.8f, gr);
    fp[9].job = fp[10].job = J_COVER;
    // receiving team: returner, jammers on the gunners, rushers, a return wall
    float to_goal = 100.0f - gs.los;
    int ret = pick_returner(*this, rt, used[rt]);
    place_player(DEF0, rt, ret, L_pos(ret), rg_clamp(to_goal - 4.0f, 6.0f, 42.0f), 0.0f);
    fp[DEF0].job = J_RETURNER;
    kick_returner = DEF0;
    place_player(DEF0 + 1, rt, choose_personnel(rt, P_CB, 0, used[rt]), P_CB, 1.2f, gl);
    place_player(DEF0 + 2, rt, choose_personnel(rt, P_CB, 1, used[rt]), P_CB, 1.2f, gr);
    fp[DEF0 + 1].job = fp[DEF0 + 2].job = J_KICK_BLOCK;
    fp[DEF0 + 1].tgt = 9;
    fp[DEF0 + 2].tgt = 10;
    // the defense only sells out to block a punt when it needs the ball back
    bool desperate = gs.quarter >= 4 && gs.clock < 240 && gs.score[rt] < gs.score[kt];
    static const uint8_t rush_pos[6] = {P_DE, P_DT, P_DT, P_DE, P_OLB, P_MLB};
    static const float rush_y[6] = {-4.0f, -1.0f, 1.0f, 4.0f, -6.0f, 6.0f};
    int nrush = desperate ? 6 : 4;
    for (int k = 0; k < 6; k++) {
        int i = DEF0 + 3 + k;
        place_player(i, rt, choose_personnel(rt, rush_pos[k], 0, used[rt]), rush_pos[k], k < nrush ? 1.0f : 7.0f, rush_y[k]);
        fp[i].job = k < nrush ? J_KICK_RUSH : J_KICK_BLOCK;
    }
    place_player(DEF0 + 9, rt, choose_personnel(rt, P_SS, 0, used[rt]), P_SS, 10.0f, 3.0f);
    place_player(DEF0 + 10, rt, choose_personnel(rt, P_FS, 0, used[rt]), P_FS, 16.0f, -3.0f);
    fp[DEF0 + 9].job = fp[DEF0 + 10].job = J_KICK_BLOCK;
    for (int i = 0; i < NFP; i++) fp[i].eligible = false;
}

void Match::setup_fg() {
    bool used[2][ROSTER_MAX];
    memset(used, 0, sizeof used);
    reset_kick_state();
    int kt = off_team, rt = def_team;
    is_run_play = false;
    // holder (index 0 receives the snap) and kicker
    int hold = choose_personnel(kt, P_P, 0, used[kt]);
    place_player(0, kt, hold, P_P, -7.0f, 0.0f);
    fp[0].job = J_HOLDER;
    qb = 0;
    static const float ly[5] = {2.4f, 1.2f, 0.0f, -1.2f, -2.4f};
    for (int k = 0; k < 5; k++) {
        int pos = P_LT + k;
        place_player(1 + k, kt, choose_personnel(kt, pos, 0, used[kt]), pos, k == 2 ? -0.55f : -0.75f, ly[k]);
        fp[1 + k].job = k == 2 ? J_SNAPPER : J_PASS_BLOCK;
    }
    place_player(6, kt, choose_personnel(kt, P_TE, 0, used[kt]), P_TE, -0.8f, 3.6f);
    place_player(7, kt, choose_personnel(kt, P_TE, 1, used[kt]), P_TE, -0.8f, -3.6f);
    place_player(8, kt, choose_personnel(kt, P_LG, 1, used[kt]), P_LG, -1.4f, 4.9f);
    place_player(9, kt, choose_personnel(kt, P_FB, 0, used[kt]), P_FB, -1.4f, -4.9f);
    for (int k = 6; k <= 9; k++) fp[k].job = J_PASS_BLOCK;
    // kicker lines up a few steps behind and to the side of the holder
    place_player(10, kt, choose_personnel(kt, P_K, 0, used[kt]), P_K, -9.6f, 1.6f);
    fp[10].job = J_KICKER;
    // field-goal block unit
    static const uint8_t bp[9] = {P_DE, P_DT, P_DT, P_DE, P_OLB, P_OLB, P_MLB, P_CB, P_SS};
    static const float by[9] = {-1.8f, -0.6f, 0.6f, 1.8f, -3.2f, 3.2f, 0.0f, -5.4f, 5.4f};
    for (int k = 0; k < 9; k++) {
        place_player(DEF0 + k, rt, choose_personnel(rt, bp[k], 0, used[rt]), bp[k], k == 6 ? 2.2f : 1.0f, by[k]);
        fp[DEF0 + k].job = J_KICK_RUSH;
    }
    place_player(DEF0 + 9, rt, choose_personnel(rt, P_FS, 0, used[rt]), P_FS, 12.0f, 0.0f);
    place_player(DEF0 + 10, rt, choose_personnel(rt, P_CB, 1, used[rt]), P_CB, 8.0f, -9.0f);
    fp[DEF0 + 9].job = fp[DEF0 + 10].job = J_IDLE;
    kick_returner = -1;
    for (int i = 0; i < NFP; i++) fp[i].eligible = false;
}

// ---------------------------------------------------------- kick meter
// Three clicks: ENTER starts the power bar (after aiming with LEFT/RIGHT),
// ENTER locks the power, ENTER stops the accuracy needle as it falls back
// to the line. Returns true once the kick is set.
static bool meter_update(Match& m, float dt) {
    KickMeter& k = m.meter;
    bool enter = m.input_fresh && input::pressed(K_ENTER);
    k.t += dt;
    switch (k.stage) {
    case 0:
        if (input::down(K_LEFT)) k.aim = rg_max(-1.0f, k.aim - dt * 1.2f);
        if (input::down(K_RIGHT)) k.aim = rg_min(1.0f, k.aim + dt * 1.2f);
        if (enter || k.t > 12.0f) { k.stage = 1; k.t = 0; k.power = 0; k.dir_up = true; }
        break;
    case 1: {
        static const float spd[3] = {0.85f, 1.1f, 1.4f};
        float s = spd[m.cfg.difficulty];
        k.power += (k.dir_up ? s : -s) * dt;
        if (k.power >= 1.0f) { k.power = 1.0f; k.dir_up = false; }
        if (k.power <= 0.0f) { k.power = 0.0f; k.dir_up = true; }
        if (enter || k.t > 6.0f) { k.stage = 2; k.t = 0; k.accuracy = k.power; }
        break;
    }
    case 2: {
        static const float spd[3] = {1.15f, 1.5f, 1.9f};
        k.accuracy -= spd[m.cfg.difficulty] * dt;
        if (enter || k.accuracy < -0.3f) {
            if (k.accuracy < -0.3f) k.accuracy = -0.3f;
            k.stage = 3;
            k.t = 0;
        }
        break;
    }
    default: break;
    }
    return k.stage >= 3;
}

static bool user_kicking(const Match& m) { return m.cfg.user_team == m.off_team && !m.cpu_only && m.cfg.user_team >= 0; }

// ----------------------------------------------------------- the kick
void Match::kick_ball(float power, float accuracy) {
    int kk = gs.phase == PH_KICKOFF ? KK_KICKOFF : (call.kind == CALL_PUNT ? KK_PUNT : KK_FG);
    int ki = kk == KK_KICKOFF ? 0 : (kk == KK_PUNT ? 0 : 10);
    FieldPlayer& K = fp[ki];
    float kpw = A(K, AT_KPW), kac = A(K, AT_KAC);
    bool user = user_kicking(*this);
    float yaw0 = dir > 0 ? 0.0f : RG_PI;
    Vec3f from;
    float v, elev, sigma;
    // pressure from rushers near the kicker
    float nd = 9;
    for (int j = DEF0; j < NFP; j++) {
        if (fp[j].pid < 0 || fp[j].st == S_GROUND || fp[j].st == S_ENGAGED) continue;
        nd = rg_min(nd, (fp[j].p - K.p).len());
    }
    float pressure = rg_clamp((3.0f - nd) / 2.0f, 0.0f, 1.0f);
    float st = 0.9f + 0.1f * K.stamina;
    power = rg_clamp(power, 0.0f, 1.0f);
    switch (kk) {
    case KK_KICKOFF:
        from = Vec3f(los_x, ball_y, 0.25f);
        if (call.kind == CALL_ONSIDE) {
            v = 11.5f + power * 2.5f;
            elev = 0.42f;
            yaw0 += (rel(fp[1].anchor).y > 0 ? 1.0f : -1.0f) * dir * 0.45f;
        } else {
            v = (24.5f + kpw * 0.085f) * (0.72f + 0.28f * power) * st;
            elev = 44.0f * RG_PI / 180.0f;
        }
        sigma = 0.07f * (1.0f + (75.0f - kac) * 0.015f);
        break;
    case KK_PUNT:
        from = Vec3f(K.p.x + dir * 0.6f, K.p.y, 1.0f);
        v = (26.0f + kpw * 0.08f) * (0.7f + 0.3f * power) * st * (1.0f - pressure * 0.12f);
        elev = (60.0f - pressure * 8.0f) * RG_PI / 180.0f;
        sigma = 0.08f * (1.0f + (75.0f - kac) * 0.015f) * (1.0f + pressure);
        break;
    default: {
        from = Vec3f(s_kick_from_x, ball_y, 0.2f);
        float post_x = dir > 0 ? 110.0f : -10.0f;
        yaw0 = atan2f(FIELD_W * 0.5f - ball_y, post_x - from.x);
        v = (20.0f + kpw * 0.12f) * (0.6f + 0.4f * power) * st;
        // the rush rarely gets home on a place kick; only a man in the
        // kicker's face changes the operation
        pressure = rg_clamp((2.0f - nd) / 1.5f, 0.0f, 1.0f);
        elev = (38.0f - pressure * 4.0f) * RG_PI / 180.0f;
        sigma = 0.04f * (1.0f + (80.0f - kac) * 0.017f) * (1.0f + pressure * 0.4f);
        if (gs.quarter >= 4 && gs.clock < 30 && rg_abs(gs.score[0] - gs.score[1]) <= 3) sigma *= 1.08f;   // pressure kick
        break;
    }
    }
    float err;
    if (user) {
        static const float zone[3] = {0.16f, 0.22f, 0.28f};
        err = accuracy * zone[cfg.difficulty] + rng.gauss() * 2.0f * sigma * 0.45f;
        yaw0 += meter.aim * (kk == KK_FG ? 0.12f : 0.3f);
    } else {
        static const float cpu[3] = {1.2f, 1.0f, 0.9f};
        float ds = cfg.user_team >= 0 && !cpu_only ? cpu[cfg.difficulty] : 1.0f;
        err = rng.gauss() * 2.0f * sigma * ds;
        yaw0 += meter.aim * 0.3f;
    }
    // shanks: badly mistimed punts slice off the side of the foot
    if (kk == KK_PUNT && rg_abs(err) > 0.2f) v *= 0.8f;
    ball.v = ballphys::kick_velocity(v, elev, yaw0 + err);
    ball.p = from;
    ball.state = BS_KICK;
    ball.t = 0;
    ball.thrower = (int8_t)ki;
    ball.target = -1;
    ball.holder = -1;
    ball.bounces = 0;
    ball.touched_ground = false;
    ball.pitch = 0;
    Vec3f cp, land;
    float cT = 0, lT = 0;
    sim_kick(from, ball.v, 1.4f, &cp, &cT, &land, &lT);
    ball.aim = kk == KK_FG ? land : cp;
    ball.flight_T = kk == KK_FG ? lT : cT;
    carrier = -1;
    kick_live = true;
    kick_x0 = from.x;
    kick_power = power;
    kick_acc = accuracy;
    s_kick_t = play_t;
    s_rest_t = 0;
    s_tried = 0;
    out.kick = (uint8_t)kk;
    K.anim = kk == KK_PUNT ? A_PUNT : (kk == KK_KICKOFF ? A_KICKOFF : A_KICK);
    K.anim_t = 0;
    K.st = S_THROW;
    K.st_t = 0.5f;
    if (kk != KK_FG) stadium::set_excitement(0.5f);
    // the kicking team's user takes a coverage player
    if (user && kk != KK_FG) pick_user_player(true);
}

// ------------------------------------------------- kick ball in flight
// Returns true when the play ended.
static bool kicked_ball_step(Match& m, float dt) {
    Ball& b = m.ball;
    if (b.state != BS_KICK) return false;
    int kt = m.off_team, rt = m.def_team;
    bool kickoff = m.gs.phase == PH_KICKOFF;
    bool onside = kickoff && m.call.kind == CALL_ONSIDE;
    if (b.p.z > 0.2f) b.v = b.v * (1.0f - KICK_DRAG * dt);
    bool hit = ballphys::step(b, dt, m.rng);
    (void)hit;
    float yl_r = x_to_yl(m.gs, rt, b.p.x);           // receiving team's yardline of the ball
    // out of bounds
    if (b.p.y < 0.0f || b.p.y > FIELD_W || b.p.x < -10.0f || b.p.x > 110.0f) {
        if (yl_r <= 0.0f) { kick_dead(m, END_KICK_TOUCHBACK, rt, b.p.x); return true; }
        if (kickoff && !m.kick_touched_rec) {
            m.out.kick_oob = true;
            kick_dead(m, END_OOB, rt, b.p.x);
            m.notify(N_FLAG, "KICKOFF OUT OF BOUNDS");
            return true;
        }
        kick_dead(m, END_OOB, rt, rg_clamp(b.p.x, 0.5f, 99.5f));
        return true;
    }
    // in (or through) the receiving end zone untouched: touchback
    if (yl_r <= 0.0f && (b.touched_ground || b.p.z < 0.3f)) {
        kick_dead(m, END_KICK_TOUCHBACK, rt, b.p.x);
        m.notify(N_TOUCHBACK, "TOUCHBACK");
        return true;
    }
    // fielding the kick in the air
    if (!b.touched_ground && b.v.z < 0 && b.p.z < 2.6f && b.p.z > 0.25f) {
        Vec2 bp(b.p.x, b.p.y);
        for (int i = DEF0; i < NFP; i++) {
            FieldPlayer& f = m.fp[i];
            if (f.pid < 0 || f.st == S_GROUND || f.st == S_ENGAGED || (s_tried & (1u << i))) continue;
            if ((f.p - bp).len() > 1.1f) continue;
            s_tried |= 1u << i;
            float cth = A(f, AT_CTH);
            float p = 0.9f + cth * 0.001f;
            if (f.job == J_RETURNER) p += 0.04f;
            // coverage arriving with the ball
            int nd = -1;
            float dd = 9;
            for (int j = 0; j < DEF0; j++) {
                float q = (m.fp[j].p - f.p).len();
                if (q < dd) { dd = q; nd = j; }
            }
            (void)nd;
            if (dd < 2.0f && !m.kick_fair) p -= 0.06f;
            if (onside) p -= 0.15f;
            p = rg_clamp(p, 0.5f, 0.995f);
            m.kick_touched_rec = true;
            if (m.rng.unit() < p) {
                m.give_ball(i);
                m.kick_caught = true;
                m.kick_returner = (int8_t)i;
                s_catch_x = f.p.x;
                f.anim = A_CATCH_HANDS;
                f.anim_t = 0;
                if (m.kick_fair && !kickoff) {
                    kick_dead(m, END_DOWN, rt, f.p.x);
                    m.notify(N_FAIR_CATCH, "FAIR CATCH");
                    return true;
                }
                if (onside) {
                    f.st = S_GROUND;
                    f.st_t = 1.0f;
                    f.anim = A_RECOVER_FUMBLE;
                    m.end_play(END_DOWN);
                    m.notify(N_RECOVERED, "RECOVERED", g_teams[m.cfg.team[rt]].abbr);
                    return true;
                }
            } else {
                // muffed: the ball is loose and either team can recover it
                b.state = BS_LOOSE;
                b.v = Vec3f(f.v.x * 0.3f + m.rng.frange(-2.5f, 2.5f), f.v.y * 0.3f + m.rng.frange(-2.5f, 2.5f), m.rng.frange(1.0f, 2.5f));
                m.fumble_team = (int8_t)rt;
                m.fumbler = (int8_t)i;
                for (int k = 0; k < NFP; k++) {
                    if (m.fp[k].st == S_ENGAGED) { m.fp[k].st = S_NORMAL; m.fp[k].eng = -1; }
                    m.fp[k].job = J_PURSUE;
                    m.fp[k].react = 0.15f + (1.0f - A(m.fp[k], AT_AWR) / 100.0f) * 0.3f;
                }
                m.notify(N_FUMBLE, "MUFFED!");
                stadium::set_excitement(0.9f);
            }
            return false;
        }
    }
    if (!b.touched_ground) return false;
    // ---- the ball is bouncing on the field
    Vec2 bp(b.p.x, b.p.y);
    float spd = b.v.len();
    if (b.p.z < 1.0f) {
        // the kicking team: downs a punt, recovers an onside kick past 10 yards
        bool ten = (b.p.x - m.los_x) * m.dir >= 10.0f || m.kick_touched_rec;
        for (int i = 0; i < DEF0; i++) {
            FieldPlayer& f = m.fp[i];
            if (f.pid < 0 || f.st == S_GROUND || f.st == S_ENGAGED) continue;
            if ((f.p - bp).len() > 0.8f) continue;
            if (!kickoff && spd < 5.0f) {
                kick_dead(m, END_DOWN, rt, b.p.x);
                f.anim = A_RECOVER_FUMBLE;
                f.anim_t = 0;
                m.notify(N_NONE, "DOWNED", g_teams[m.cfg.team[kt]].abbr);
                return true;
            }
            if (kickoff && ten) {
                float p = 0.3f + A(f, AT_AWR) * 0.003f;
                if (m.rng.unit() < p * dt * 8.0f) {
                    m.give_ball(i);
                    f.st = S_GROUND;
                    f.st_t = 1.0f;
                    f.anim = A_RECOVER_FUMBLE;
                    f.anim_t = 0;
                    m.end_play(END_DOWN);
                    m.notify(N_RECOVERED, onside ? "ONSIDE KICK RECOVERED!" : "RECOVERED", g_teams[m.cfg.team[kt]].abbr);
                    stadium::set_excitement(1.0f);
                    return true;
                }
            }
        }
        // the receiving team picks up a bouncing kickoff (they let punts roll)
        if (kickoff) {
            for (int i = DEF0; i < NFP; i++) {
                FieldPlayer& f = m.fp[i];
                if (f.pid < 0 || f.st == S_GROUND || f.st == S_ENGAGED) continue;
                if ((f.p - bp).len() > 0.8f) continue;
                float p = 0.45f + A(f, AT_AWR) * 0.003f + (onside ? 0.0f : 0.3f);
                if (m.rng.unit() < p * dt * 8.0f) {
                    m.kick_touched_rec = true;
                    m.give_ball(i);
                    m.kick_caught = true;
                    m.kick_returner = (int8_t)i;
                    s_catch_x = f.p.x;
                    if (onside || (b.p.x - m.los_x) * m.dir < 25.0f) {
                        f.st = S_GROUND;
                        f.st_t = 1.0f;
                        f.anim = A_RECOVER_FUMBLE;
                        m.end_play(END_DOWN);
                        if (onside) m.notify(N_RECOVERED, "RECOVERED", g_teams[m.cfg.team[rt]].abbr);
                        return true;
                    }
                    return false;
                }
            }
        }
    }
    // a punt that stops rolling is dead where it lies
    if (spd < 0.5f && b.p.z < 0.2f) s_rest_t += dt;
    else s_rest_t = 0;
    if (!kickoff && s_rest_t > 0.6f) {
        kick_dead(m, END_DOWN, rt, b.p.x);
        return true;
    }
    return false;
}

// ----------------------------------------------------------- kickoffs
void Match::kickoff_logic(float dt) {
    FieldPlayer& K = fp[0];
    if (!kick_live) {
        bool user = user_kicking(*this);
        if (user) {
            if (!meter_update(*this, dt)) return;
        } else if (meter.stage < 3) {
            if (play_t < 0.6f) return;
            meter.stage = 3;
            meter.power = call.kind == CALL_ONSIDE ? rng.frange(0.3f, 0.7f) : rng.frange(0.82f, 1.0f);
            meter.accuracy = 0;
            meter.aim = call.kind == CALL_ONSIDE ? 0.0f : rng.frange(-0.25f, 0.25f);
        }
        // approach and kick
        Vec2 tee(los_x - dir * 0.3f, ball_y);
        Vec2 d = tee - K.p;
        float l = d.len();
        K.want = l > 0.05f ? d * (rg_min(6.5f, K.top) / l) : Vec2(0, 0);
        K.sprint = true;
        if (l < 0.45f) kick_ball(meter.power, meter.accuracy);
        return;
    }
    if (ball.state == BS_KICK) {
        kicked_ball_step(*this, dt);
        return;
    }
    // the returner may take a knee in the end zone for a touchback
    if (carrier >= 0 && carrier == kick_returner && !play_dead) {
        FieldPlayer& R = fp[carrier];
        float yl = x_to_yl(gs, R.team, R.p.x);
        if (yl < 0.0f) {
            bool kneel = false;
            if (R.user && !cpu_only) kneel = input_fresh && input::pressed(K_0);
            else if (play_t - s_kick_t < 6.0f && kick_caught) {
                float caught_yl = x_to_yl(gs, R.team, s_catch_x);
                kneel = caught_yl < -3.5f && R.v.len() < 4.0f && R.anim_t > 0.25f;
            }
            if (kneel) {
                R.anim = A_DOWN_FWD;
                R.anim_t = 0;
                R.st = S_GROUND;
                R.st_t = 1.5f;
                end_play(END_KICK_TOUCHBACK);
                notify(N_TOUCHBACK, "TOUCHBACK");
            }
        }
    }
}

// --------------------------------------------------------------- punts
void Match::punt_logic(float dt) {
    FieldPlayer& P = fp[0];
    bool user = user_kicking(*this);
    if (!snap_done) {
        bool go;
        if (user) {
            meter_update(*this, dt);
            go = meter.stage >= 1;
        } else {
            go = play_t > 0.4f;
        }
        if (go) {
            snap_done = true;
            snap_t = play_t;
            ball.state = BS_SNAP;
            ball.holder = -1;
            Vec3f from(los_x, ball_y, 0.3f), to(P.p.x, P.p.y, 1.1f);
            ball.p = from;
            ballphys::solve_launch_time(from, to, 0.75f, ball.v);
            ball.t = 0;
            ball.flight_T = 0.75f;
            // a rare bad snap
            if (rng.unit() < 0.004f) ball.flight_T = 1.15f;
            fp[3].anim = A_SNAP;
            fp[3].anim_t = 0;
        }
        return;
    }
    if (!kick_live) {
        if (carrier != 0) return;   // the snap is still on its way
        // pressure check: an unblocked rusher closing on the punter
        int threat = -1;
        float td = 9;
        for (int j = DEF0; j < NFP; j++) {
            FieldPlayer& D = fp[j];
            if (D.pid < 0 || D.st == S_GROUND || D.st == S_ENGAGED) continue;
            float d = (D.p - P.p).len();
            if (d < td) { td = d; threat = j; }
        }
        float held = play_t - snap_t - 0.75f;
        bool ready;
        if (user) {
            meter_update(*this, dt);
            ready = meter.stage >= 3 && held > 0.35f;
            if (held > 4.0f) { meter.stage = 3; ready = true; }
        } else {
            if (meter.stage < 3) {
                meter.stage = 3;
                // shorten the punt to pin the opponent deep instead of a touchback
                float to_goal = 100.0f - gs.los;
                float full = 46.0f * (0.7f + 0.3f) * (0.6f + A(P, AT_KPW) / 250.0f);
                float want = to_goal + 14.0f - 9.0f;
                float vs = want < full ? sqrtf(rg_max(0.2f, want / full)) : 1.0f;
                meter.power = rg_clamp((vs - 0.7f) / 0.3f + rng.frange(-0.05f, 0.05f), 0.0f, 1.0f);
                meter.accuracy = 0;
                meter.aim = to_goal < 45 ? (rng.chance(0.5f) ? 0.45f : -0.45f) : rng.frange(-0.15f, 0.15f);
            }
            ready = held > 0.75f + rng.frange(0.0f, 0.4f) * 0.1f;
        }
        if (td < 3.2f) ready = held > 0.25f || ready;   // rushed punt
        // blocked punt
        if (threat >= 0 && td < 1.3f && !s_blocked) {
            s_blocked = true;
            float bp = 0.45f + (A(fp[threat], AT_SPD) - 70.0f) * 0.005f;
            if (rng.unit() < bp) {
                carrier = -1;
                ball.state = BS_LOOSE;
                ball.holder = -1;
                ball.p = Vec3f(P.p.x + dir * 0.6f, P.p.y, 1.0f);
                ball.v = Vec3f(-dir * rng.frange(2.0f, 7.0f), rng.frange(-3.0f, 3.0f), rng.frange(2.0f, 5.0f));
                ball.t = 0;
                fumble_team = -1;
                fumbler = 0;
                out.kick = KK_NONE;
                kick_live = true;
                P.anim = A_PUNT;
                P.anim_t = 0;
                for (int k = 0; k < NFP; k++) {
                    if (fp[k].st == S_ENGAGED) { fp[k].st = S_NORMAL; fp[k].eng = -1; }
                    fp[k].job = J_PURSUE;
                    fp[k].react = 0.1f + (1.0f - A(fp[k], AT_AWR) / 100.0f) * 0.3f;
                }
                notify(N_NONE, "BLOCKED PUNT!");
                stadium::set_excitement(1.0f);
                return;
            }
        }
        P.want = Vec2(0, 0);
        if (ready) {
            ball.state = BS_HELD;
            kick_ball(meter.power, meter.accuracy);
            // protection releases into coverage
            for (int i = 1; i <= 8; i++) {
                if (fp[i].st == S_ENGAGED) continue;
                fp[i].job = J_COVER;
            }
        }
        return;
    }
    if (ball.state == BS_KICK) {
        // fair catch signal
        FieldPlayer& R = fp[kick_returner >= 0 ? kick_returner : DEF0];
        if (!kick_fair && ball.p.z > 3.0f) {
            if (R.user && !cpu_only) {
                if (input_fresh && input::pressed(K_0)) { kick_fair = true; notify(N_FAIR_CATCH, "FAIR CATCH SIGNAL"); }
            } else if (ball.flight_T - ball.t < 0.9f) {
                float dd = 9;
                for (int j = 0; j < DEF0; j++) dd = rg_min(dd, (fp[j].p - Vec2(ball.aim.x, ball.aim.y)).len());
                if (dd < 5.5f) kick_fair = true;
            }
        }
        kicked_ball_step(*this, dt);
    }
}

// --------------------------------------------------- field goals / PAT
void Match::fg_logic(float dt) {
    FieldPlayer& H = fp[0];
    FieldPlayer& K = fp[10];
    bool user = user_kicking(*this);
    bool pat = gs.phase == PH_PAT;
    if (!snap_done) {
        s_kick_from_x = los_x - dir * 7.0f;
        bool go;
        if (user) {
            meter_update(*this, dt);
            go = meter.stage >= 1;
        } else go = play_t > 0.35f;
        if (go) {
            snap_done = true;
            snap_t = play_t;
            ball.state = BS_SNAP;
            ball.holder = -1;
            Vec3f from(los_x, ball_y, 0.3f), to(H.p.x, H.p.y, 1.1f);
            ball.p = from;
            ballphys::solve_launch_time(from, to, 0.4f, ball.v);
            ball.t = 0;
            ball.flight_T = 0.4f;
            fp[3].anim = A_SNAP;
            fp[3].anim_t = 0;
        }
        return;
    }
    if (!kick_live) {
        if (user) meter_update(*this, dt);
        if (carrier == 0) {
            // the holder spots the ball
            carrier = -1;
            ball.state = BS_HELD;
            ball.holder = -1;
            ball.p = Vec3f(s_kick_from_x, ball_y, 0.32f);
            ball.pitch = 1.35f;
            s_place_t = play_t;
            H.anim = A_STANCE_K;
            H.anim_t = 0;
        }
        H.want = Vec2(0, 0);
        if (s_place_t < 0) return;
        if (!user && meter.stage < 3) {
            meter.stage = 3;
            meter.power = pat ? 0.85f : rng.frange(0.93f, 1.0f);
            meter.accuracy = 0;
            meter.aim = 0;
        }
        if (user && play_t - s_place_t > 4.0f && meter.stage < 3) { meter.stage = 3; meter.accuracy = rg_max(meter.accuracy, 0.3f); }
        // kicker's approach: two steps once the ball is down
        Vec2 spot(s_kick_from_x - dir * 0.25f, ball_y - 0.3f * dir);
        if (play_t - s_place_t > 0.15f && meter.stage >= 3) {
            Vec2 d = spot - K.p;
            float l = d.len();
            K.want = l > 0.05f ? d * (rg_min(5.5f, K.top) / l) : Vec2(0, 0);
            if (l < 0.35f) {
                // block: penetration at the moment of the kick, or a rare tip at the line
                bool blocked = false;
                for (int j = DEF0; j < NFP; j++) {
                    FieldPlayer& D = fp[j];
                    if (D.pid < 0 || D.st == S_GROUND || D.st == S_ENGAGED) continue;
                    Vec2 r = rel(D.p);
                    float ahead = (r.x - (rel(Vec2(s_kick_from_x, ball_y)).x)) ;
                    if ((D.p - Vec2(s_kick_from_x, ball_y)).len() < 1.4f && ahead > -0.3f && rng.chance(0.5f)) blocked = true;
                }
                if (!blocked && rng.unit() < (pat ? 0.006f : 0.012f)) blocked = true;
                if (blocked) {
                    ball.state = BS_LOOSE;
                    ball.p = Vec3f(s_kick_from_x + dir * 1.5f, ball_y, 1.2f);
                    ball.v = Vec3f(-dir * rng.frange(1.0f, 6.0f), rng.frange(-4.0f, 4.0f), rng.frange(1.5f, 4.0f));
                    ball.t = 0;
                    fumble_team = -1;
                    fumbler = 10;
                    out.kick = KK_NONE;
                    kick_live = true;
                    s_blocked = true;
                    K.anim = A_KICK;
                    K.anim_t = 0;
                    for (int k = 0; k < NFP; k++) {
                        if (fp[k].st == S_ENGAGED) { fp[k].st = S_NORMAL; fp[k].eng = -1; }
                        fp[k].job = J_PURSUE;
                        fp[k].react = 0.1f + (1.0f - A(fp[k], AT_AWR) / 100.0f) * 0.3f;
                    }
                    notify(N_NONE, "BLOCKED!");
                    stadium::set_excitement(1.0f);
                    return;
                }
                kick_ball(meter.power, meter.accuracy);
            }
        } else {
            K.want = Vec2(0, 0);
        }
        return;
    }
    if (s_blocked) {
        // a blocked try is over once the ball is dead; a blocked field goal is a live ball
        if (pat && (ball.state != BS_LOOSE || play_t - s_kick_t > 4.0f)) end_play(END_XP_MISS);
        return;
    }
    if (ball.state != BS_KICK) return;
    // ball in flight: through the uprights?
    Vec3f prev = ball.p;
    if (ball.p.z > 0.2f) ball.v = ball.v * (1.0f - KICK_DRAG * dt);
    bool hit = ballphys::step(ball, dt, rng);
    float post_x = dir > 0 ? 110.0f : -10.0f;
    bool crossed = (prev.x - post_x) * (ball.p.x - post_x) <= 0 && prev.x != ball.p.x;
    int good_end = pat ? END_XP_GOOD : END_FG_GOOD, miss_end = pat ? END_XP_MISS : END_FG_MISS;
    out.kick = KK_FG;
    out.kick_spot_x = s_kick_from_x;
    if (crossed) {
        float k = (post_x - prev.x) / (ball.p.x - prev.x);
        float y = prev.y + (ball.p.y - prev.y) * k;
        float z = prev.z + (ball.p.z - prev.z) * k;
        float cy = FIELD_W * 0.5f;
        float dy = rg_abs(y - cy);
        bool inside = dy < POST_HALF;
        bool doink_post = rg_abs(dy - POST_HALF) < 0.16f && z > CROSSBAR && z < POST_TOP;
        bool doink_bar = inside && rg_abs(z - CROSSBAR) < 0.14f;
        bool good = inside && z > CROSSBAR;
        if (doink_post || doink_bar) {
            good = rng.chance(0.45f);
            notify(N_NONE, doink_post ? "OFF THE UPRIGHT..." : "OFF THE CROSSBAR...");
            ball.v.x *= good ? 0.45f : -0.35f;
            ball.v.y = -ball.v.y * 0.5f;
            ball.v.z *= 0.6f;
        }
        s_fg_good = good;
        end_play(good ? good_end : miss_end);
        out.kick = KK_FG;
        out.kick_spot_x = s_kick_from_x;
        if (good) stadium::set_excitement(0.9f);
        return;
    }
    if (hit || ball.p.y < 0 || ball.p.y > FIELD_W) {
        // short or wide of the sideline: no good
        end_play(miss_end);
        out.kick = KK_FG;
        out.kick_spot_x = s_kick_from_x;
    }
}

// ---------------------------------------------------- special-teams AI
static void kick_protect(Match& m, int i) {
    FieldPlayer& B = m.fp[i];
    if (B.st == S_ENGAGED) return;
    // pick up the closest rusher heading to the kick point
    Vec2 kp = m.fp[0].p;
    int t = -1;
    float bd = 2.6f;
    for (int j = DEF0; j < NFP; j++) {
        FieldPlayer& D = m.fp[j];
        if (D.pid < 0 || D.st == S_GROUND || D.st == S_ENGAGED || D.job != J_KICK_RUSH) continue;
        float d = (D.p - B.p).len();
        if (d < bd) { bd = d; t = j; }
    }
    if (t >= 0 && B.eng_cool <= 0) {
        FieldPlayer& D = m.fp[t];
        Vec2 ip = D.p + (kp - D.p).norm() * 0.8f;
        steer(B, ip, 0.8f, false);
        if (bd < 1.0f) engage(m, i, t);
        return;
    }
    Vec2 hold = m.world(m.rel(B.anchor).x - 0.6f, m.rel(B.anchor).y);
    steer(B, hold, 0.5f);
}

void Match::ai_kick(int i, float dt) {
    FieldPlayer& f = fp[i];
    if (f.st == S_ENGAGED) return;
    if (i == carrier) {
        if (f.job == J_PUNTER || f.job == J_HOLDER) { f.want = Vec2(0, 0); return; }
        ai_carrier(i, dt);
        return;
    }
    bool kickoff = gs.phase == PH_KICKOFF;
    Vec2 aim(ball.aim.x, ball.aim.y);
    Vec2 bpos(ball.p.x, ball.p.y);
    switch (f.job) {
    case J_CARRY: ai_carrier(i, dt); return;
    case J_RET_BLOCK: ai_blocker(i, dt); return;
    case J_PURSUE: ai_pursuit(i, dt); return;
    case J_SNAPPER:
    case J_PASS_BLOCK:
        if (!snap_done) { f.want = Vec2(0, 0); return; }
        kick_protect(*this, i);
        return;
    case J_HOLDER:
    case J_PUNTER:
        if (kick_live && ball.state != BS_LOOSE && carrier >= 0 && fp[carrier].team != f.team) {
            // last line of defence
            if ((fp[carrier].p - f.p).len() < 14.0f) { f.job = J_PURSUE; return; }
            steer(f, fp[carrier].p, 0.5f);
            return;
        }
        f.want = Vec2(0, 0);
        return;
    case J_KICKER:
        if (!kick_live) return;    // approach driven by the kickoff / FG logic
        if (call.kind == CALL_FG || call.kind == CALL_XP) { f.want = Vec2(0, 0); return; }
        if (carrier >= 0 && fp[carrier].team != f.team) {
            if ((fp[carrier].p - f.p).len() < 12.0f) { f.job = J_PURSUE; return; }
            Vec2 safe = fp[carrier].p + Vec2(team_dir(gs, fp[carrier].team) * 12.0f, 0);
            steer(f, Vec2(rg_lerp(f.p.x, safe.x, 0.5f), fp[carrier].p.y), 0.6f);
            return;
        }
        steer(f, Vec2(kick_x0 + dir * 22.0f, FIELD_W * 0.5f), 0.5f);
        return;
    case J_COVER: {
        if (!kick_live) {
            if (kickoff) {
                // stay onside until the kicker reaches the ball
                float kd = (fp[0].p - Vec2(los_x, ball_y)).len();
                if (meter.stage >= 3 && kd < 4.5f) {
                    Vec2 t = world(-0.3f, rel(f.anchor).y);
                    steer(f, t, 0.9f, false);
                    if (rel(f.p).x > -0.4f) f.want.x = 0;
                } else f.want = Vec2(0, 0);
                return;
            }
            // punt gunners release at the snap
            if (!snap_done) { f.want = Vec2(0, 0); return; }
            steer(f, world(rel(f.p).x + 10.0f, rel(f.anchor).y * 0.9f), 1.0f, false);
            f.sprint = true;
            return;
        }
        if (ball.state == BS_LOOSE) { ai_pursuit(i, dt); return; }
        if (ball.state == BS_KICK) {
            Vec2 tgt = ball.touched_ground ? bpos : aim;
            float d = (tgt - f.p).len();
            // keep lane discipline, converge as the ball comes down
            float lane = f.anchor.y;
            float conv = rg_clamp(1.0f - d / 35.0f, 0.15f, 0.85f);
            Vec2 t(tgt.x, rg_lerp(lane, tgt.y, conv));
            // do not interfere with the returner before the catch (punts)
            if (!kickoff && !ball.touched_ground) {
                float stop = kick_fair ? 2.5f : 2.0f;
                float to_aim = (aim - f.p).len();
                if (to_aim < stop + 1.0f) { f.want = (f.p - aim).norm() * 1.0f; return; }
                // never run into the end zone: downing team waits at the 3
                float yl = x_to_yl(gs, def_team, t.x);
                if (yl < 2.5f) t.x = yl_to_x(gs, def_team, 2.5f);
            }
            steer(f, t, 1.0f, false);
            f.sprint = true;
            return;
        }
        ai_pursuit(i, dt);
        return;
    }
    case J_RETURNER: {
        if (!kick_live) { f.want = Vec2(0, 0); return; }
        if (ball.state == BS_LOOSE) { ai_pursuit(i, dt); return; }
        if (ball.state != BS_KICK) { f.want = Vec2(0, 0); return; }
        // only the returner nearest the landing spot fields the ball
        int other = -1;
        for (int j = DEF0; j < NFP; j++) if (j != i && fp[j].job == J_RETURNER) other = j;
        if (other >= 0 && (fp[other].p - aim).len() < (f.p - aim).len() - 0.5f) {
            // lead blocker for the other returner
            Vec2 t = aim + Vec2(-dir * 6.0f, (f.p.y > aim.y ? 2.0f : -2.0f));
            steer(f, t, 0.9f);
            return;
        }
        if (ball.touched_ground) {
            if (kickoff) { steer(f, bpos, 1.0f, false); f.sprint = true; }
            else {
                // stay away from a bouncing punt
                Vec2 away = f.p - bpos;
                if (away.len() < 5.0f) f.want = away.norm() * (f.top * 0.5f);
                else f.want = Vec2(0, 0);
            }
            return;
        }
        // punts deep in our territory: let it go and hope for a touchback
        if (!kickoff) {
            float yl = x_to_yl(gs, f.team, aim.x);
            if (yl < 7.0f && !(f.user && !cpu_only)) {
                Vec2 t = world(rel(aim).x - 4.0f, rel(aim).y + 3.0f);
                steer(f, t, 0.8f);
                return;
            }
        }
        // settle under the ball, arriving slightly early
        Vec2 d = aim - f.p;
        float l = d.len();
        float T = rg_max(0.1f, ball.flight_T - ball.t);
        float sp = rg_min(f.top, l / rg_max(0.2f, T - 0.25f) + 0.5f);
        f.want = l > 0.15f ? d * (sp / l) : Vec2(0, 0);
        return;
    }
    case J_KICK_BLOCK: {
        if (!kick_live) {
            // punt: jam the gunner at the line
            if (!kickoff && snap_done && f.tgt >= 0) {
                FieldPlayer& G = fp[f.tgt];
                Vec2 ip = G.p + Vec2(dir * 0.9f, 0);
                steer(f, ip, 1.0f, false);
                if ((G.p - f.p).len() < 1.0f && f.eng_cool <= 0 && G.st != S_ENGAGED) engage(*this, i, f.tgt);
                return;
            }
            f.want = Vec2(0, 0);
            return;
        }
        if (ball.state == BS_LOOSE) { ai_pursuit(i, dt); return; }
        // retreat into a wall in front of the catch point, then pick up the coverage
        Vec2 base = aim;
        float back = rg_clamp(rel(f.anchor).x * 0.25f, 4.0f, 14.0f);
        Vec2 wall(base.x - dir * back, rg_lerp(f.anchor.y, base.y, 0.5f));
        int t = -1;
        float bd = 5.0f;
        for (int j = 0; j < DEF0; j++) {
            FieldPlayer& C = fp[j];
            if (C.pid < 0 || C.st == S_GROUND || C.job == J_KICKER || C.job == J_PUNTER || C.job == J_HOLDER) continue;
            if (C.st == S_ENGAGED && C.eng != i) continue;
            bool other = false;
            for (int k = DEF0; k < NFP; k++)
                if (k != i && fp[k].tgt == j && fp[k].job == J_KICK_BLOCK) other = true;
            float d = (C.p - f.p).len() + (other ? 3.0f : 0.0f);
            if (d < bd) { bd = d; t = j; }
        }
        if (t >= 0 && (kickoff || f.tgt < 0 || f.tgt == t)) {
            f.tgt = (int8_t)t;
            FieldPlayer& C = fp[t];
            Vec2 ip = C.p + (aim - C.p).norm() * 0.8f;
            steer(f, ip, 1.0f, false);
            if ((C.p - f.p).len() < 1.0f && f.eng_cool <= 0) engage(*this, i, t);
            return;
        }
        steer(f, wall, 1.0f);
        return;
    }
    case J_KICK_RUSH: {
        if (kick_live && ball.state == BS_KICK) {
            if (call.kind == CALL_FG || call.kind == CALL_XP) { f.want = f.v * 0.6f; return; }
            // punt is away: turn and run back to block for the return
            f.job = J_KICK_BLOCK;
            f.tgt = -1;
            return;
        }
        if (ball.state == BS_LOOSE) { ai_pursuit(i, dt); return; }
        if (!snap_done) { f.want = Vec2(0, 0); return; }
        Vec2 tgt = (call.kind == CALL_PUNT) ? fp[0].p + Vec2(dir * 1.2f, 0) : Vec2(s_kick_from_x + dir * 1.0f, ball_y);
        Vec2 r = rel(f.p);
        // come off the edge, then bend to the kick point
        if (r.x > -1.0f && fabsf(r.y) > 2.0f) tgt = world(-1.5f, r.y * 0.8f);
        steer(f, tgt, 1.0f, false);
        f.sprint = true;
        if ((call.kind == CALL_FG || call.kind == CALL_XP) && fabsf(rel(f.anchor).y) < 4.0f) {
            // interior rushers are fighting through a shoulder-to-shoulder wall
            f.want = f.want * 0.4f;
            f.sprint = false;
        }
        return;
    }
    case J_IDLE:
    default:
        if (ball.state == BS_LOOSE) { ai_pursuit(i, dt); return; }
        f.want = f.v * 0.7f;
        return;
    }
}

// ------------------------------------------------------- kicking stats
void kick_stats(Match& m) {
    if (m.out.end == END_NO_PLAY) return;
    int kt = m.off_team;
    const PlayOutcome& o = m.out;
    if (o.kick == KK_FG) {
        bool pat = m.gs.phase == PH_PAT;
        PlayerStats* ks = m.stats.player(kt, m.fp[10].pid);
        if (!ks) return;
        if (pat) {
            ks->xpa++;
            if (o.end == END_XP_GOOD) ks->xpm++;
        } else {
            ks->fga++;
            if (o.end == END_FG_GOOD) {
                ks->fgm++;
                int dist = (int)floorf(100.0f - m.gs.los + 17.0f + 0.5f);
                if (dist > ks->fg_long) ks->fg_long = (int16_t)dist;
            }
        }
        return;
    }
    if (o.kick == KK_PUNT) {
        PlayerStats* ps = m.stats.player(kt, m.fp[0].pid);
        if (ps) {
            ps->punts++;
            float end_x = o.end == END_KICK_TOUCHBACK ? yl_to_x(m.gs, kt, 100.0f) : (m.kick_caught ? s_catch_x : o.spot_x);
            ps->punt_yds += (int16_t)((end_x - m.los_x) * m.dir + 0.5f);
        }
    }
    if ((o.kick == KK_PUNT || o.kick == KK_KICKOFF) && m.kick_returner >= 0 && m.kick_caught) {
        const FieldPlayer& R = m.fp[m.kick_returner];
        if (R.team == kt) return;
        float end_x = o.end == END_TD ? yl_to_x(m.gs, R.team, 100.0f) : o.spot_x;
        float ret = (end_x - s_catch_x) * team_dir(m.gs, R.team);
        PlayerStats* rs = m.stats.player(R.team, R.pid);
        if (rs) {
            if (o.kick == KK_PUNT) rs->pr_yds += (int16_t)(ret + 0.5f);
            else rs->kr_yds += (int16_t)(ret + 0.5f);
            if (o.end == END_TD) rs->def_td++;
        }
    }
}
