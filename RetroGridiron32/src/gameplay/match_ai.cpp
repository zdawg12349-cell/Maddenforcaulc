// Player AI: quarterback (drops, reads, throws, handoffs, scrambles), ball
// carriers (run paths, open-field running, moves), receivers (routes,
// adjusting to the ball), blockers (pass protection, run schemes, pulls,
// lead blocks, downfield blocks), pass rushers, man / zone coverage,
// pursuit angles and play-action reactions.
#include "match.h"
#include "../entities/stadium.h"

static inline float A(const FieldPlayer& f, int a) { return (float)f.P->a[a]; }

static void steer(FieldPlayer& f, const Vec2& target, float frac, bool arrive = true) {
    Vec2 d = target - f.p;
    float l = d.len();
    float sp = f.top * frac;
    if (arrive && l < 1.2f) sp *= l / 1.2f;
    f.want = l > 1e-4f ? d * (sp / l) : Vec2(0, 0);
}

// ----------------------------------------------------------- predictions
Vec2 predict_receiver(const Match& m, int i, float T) {
    const FieldPlayer& f = m.fp[i];
    Vec2 p = f.p;
    float sp = rg_max(f.v.len(), f.top * 0.85f);
    float t = T;
    if ((f.job == J_ROUTE || f.job == J_BLOCK_RELEASE) && !f.route_done) {
        int wp = f.wp;
        while (t > 0 && wp < f.nwp) {
            Vec2 d = f.wps[wp] - p;
            float l = d.len();
            float tt = l / sp;
            if (tt > t) { p += d * (t / tt); return p; }
            p = f.wps[wp];
            t -= tt;
            wp++;
        }
        if (f.settle) return p;
        Vec2 last = f.nwp >= 2 ? (f.wps[f.nwp - 1] - f.wps[f.nwp - 2]).norm() : Vec2(m.dir, 0);
        p += last * (sp * t);
    } else if (f.route_done && f.settle) {
        return p + f.v * (T * 0.3f);
    } else {
        p += f.v * T;
    }
    p.y = rg_clamp(p.y, 0.5f, FIELD_W - 0.5f);
    p.x = rg_clamp(p.x, -9.5f, 109.5f);   // nobody keeps running past the end line
    return p;
}

// inside the sidelines and end lines
static bool in_field(const Vec2& p) { return p.y > 0.0f && p.y < FIELD_W && p.x > -10.0f && p.x < 110.0f; }

// How open a receiver is for a pass thrown right now: the margin (yards)
// by which the closest defender misses the catch point.
float receiver_openness(const Match& m, int i, float* T_out) {
    const FieldPlayer& q = m.fp[m.qb];
    float hs = pass_hspeed(q.P->a[AT_THP], PT_NORMAL);
    float hs_deep = pass_hspeed(q.P->a[AT_THP], PT_TOUCH);
    Vec2 P = m.fp[i].p;
    float T = 0.5f;
    for (int it = 0; it < 3; it++) {
        P = predict_receiver(m, i, T);
        float dd = (P - q.p).len();
        // deep balls go up with air under them: more time for the defense
        T = dd / (dd > 18.0f ? hs_deep : hs) + 0.1f;
    }
    if (T_out) *T_out = T;
    float best = 9.0f;
    Vec2 qp = q.p;
    Vec2 seg = P - qp;
    float segl2 = seg.len2();
    for (int j = DEF0; j < NFP; j++) {
        const FieldPlayer& d = m.fp[j];
        if (d.pid < 0 || d.st == S_GROUND) continue;
        float reachable = d.top * 0.9f * rg_max(0.0f, T - 0.2f);
        float s = (d.p - P).len() - reachable;
        // defenders sitting in the throwing lane
        if (segl2 > 1.0f) {
            float u = rg_clamp((d.p - qp).dot(seg) / segl2, 0.0f, 1.0f);
            if (u > 0.2f && u < 0.9f) {
                Vec2 c = qp + seg * u;
                float lane = (d.p - c).len() - 0.6f;
                // lobs can get over shallow defenders, so only weigh the lane at low trajectories
                if (lane < s) s = rg_lerp(s, lane, 0.6f);
            }
        }
        if (s < best) best = s;
    }
    // sideline makes catches harder
    if (P.y < 1.0f || P.y > FIELD_W - 1.0f) best -= 1.0f;
    return best;
}

// ---------------------------------------------------------- moves
void start_move(Match& m, int i, int mv, int mdir) {
    FieldPlayer& f = m.fp[i];
    if (f.st != S_NORMAL && f.st != S_STUMBLE) return;
    f.move = (uint8_t)mv;
    f.move_t = 0;
    f.move_dir = (int8_t)mdir;
    f.st = S_MOVE;
    float sp = f.v.len();
    Vec2 fw = sp > 0.5f ? f.v * (1.0f / sp) : Vec2(cosf(f.face), sinf(f.face));
    Vec2 side(-fw.y, fw.x);
    switch (mv) {
    case MV_JUKE:
        f.st_t = 0.4f;
        f.v = fw * (sp * (0.55f + A(f, AT_AGI) * 0.003f)) + side * (mdir * (3.0f + A(f, AT_JUK) * 0.02f));
        f.anim = mdir > 0 ? A_JUKE_L : A_JUKE_R;
        f.move_cool = 0.8f;
        break;
    case MV_SPIN:
        f.st_t = 0.55f;
        f.v = f.v * (0.7f + A(f, AT_SPN) * 0.002f);
        f.anim = A_SPIN;
        f.move_cool = 1.0f;
        break;
    case MV_STIFF:
        f.st_t = 0.6f;
        f.anim = mdir > 0 ? A_STIFF_L : A_STIFF_R;
        f.move_cool = 0.8f;
        break;
    case MV_TRUCK:
        f.st_t = 0.5f;
        f.anim = A_TRUCK;
        f.move_cool = 0.9f;
        break;
    case MV_HURDLE:
        f.st_t = 0.6f;
        f.v = f.v * 0.92f;
        f.anim = A_HURDLE;
        f.move_cool = 1.2f;
        break;
    case MV_PROTECT:
        f.st_t = 1.0f;
        f.anim = A_PROTECT;
        f.move_cool = 0.4f;
        break;
    case MV_DIVE:
        f.st = S_DIVE;
        f.st_t = 0.45f;
        f.v = fw * rg_max(sp, 4.0f);
        f.anim = A_DIVE;
        f.move_cool = 2.0f;
        break;
    }
    f.anim_t = 0;
    f.stamina = rg_max(0.25f, f.stamina - 0.01f);
}

// ------------------------------------------------------------- passing
void Match::throw_pass(int target, int type, int place) {
    if (carrier < 0 || pass_thrown) return;
    int thrower = carrier;
    FieldPlayer& Q = fp[thrower];
    Vec3f from(Q.p.x + cosf(Q.face) * 0.2f, Q.p.y + sinf(Q.face) * 0.2f, 2.0f);
    float hs = pass_hspeed(Q.P->a[AT_THP], type) * (0.92f + 0.08f * Q.stamina);
    Vec2 P = fp[target].p;
    float T = 0.6f;
    for (int it = 0; it < 3; it++) {
        P = predict_receiver(*this, target, T);
        T = (P - Vec2(from.x, from.y)).len() / hs;
    }
    Vec2 fwd = (P - Vec2(from.x, from.y)).norm();
    if (fwd.len2() < 0.5f) fwd = Vec2(dir, 0);
    Vec2 side(-fwd.y, fwd.x);
    // "out" means towards the nearer sideline
    float out_sign = (P.y > FIELD_W * 0.5f) ? 1.0f : -1.0f;
    if (side.y * out_sign < 0) side = side * -1.0f;   // side now points outward
    Vec3f po = pass_place_offset(place, (P - Vec2(from.x, from.y)).len());
    Vec2 aim2 = P + fwd * po.x + side * (-po.y);
    // the intended spot is always catchable in bounds; the throw error can still miss
    aim2.x = rg_clamp(aim2.x, -9.5f, 109.5f);
    aim2.y = rg_clamp(aim2.y, 0.4f, FIELD_W - 0.4f);
    float maxr = pass_max_range(Q.P->a[AT_THP], type);
    float d = (aim2 - Vec2(from.x, from.y)).len();
    if (d > maxr) aim2 = Vec2(from.x, from.y) + (aim2 - Vec2(from.x, from.y)) * (maxr / d);
    // accuracy
    PassContext pc;
    pc.thp = Q.P->a[AT_THP]; pc.sac = Q.P->a[AT_SAC]; pc.mac = Q.P->a[AT_MAC]; pc.dac = Q.P->a[AT_DAC];
    pc.tor = Q.P->a[AT_TOR]; pc.pmo = Q.P->a[AT_PMO];
    pc.dist = (aim2 - Vec2(from.x, from.y)).len();
    float nd = 9;
    for (int j = 0; j < NFP; j++) {
        if (fp[j].team == Q.team || fp[j].pid < 0 || fp[j].st == S_GROUND) continue;
        float dd = (fp[j].p - Q.p).len();
        if (dd < nd) nd = dd;
    }
    pc.pressure = rg_clamp((3.2f - nd) / 2.6f, 0.0f, 1.0f);
    pc.qb_speed = Q.v.len();
    pc.stamina = Q.stamina;
    pc.type = type;
    pc.place = place;
    pc.set_feet = play_t >= drop_time - 0.05f && Q.v.len() < 1.6f;
    float ds = 1.0f;
    if (cfg.user_team >= 0 && !cpu_only) {
        bool user_qb = Q.team == cfg.user_team;
        static const float u[3] = {0.8f, 1.0f, 1.12f}, c[3] = {1.25f, 1.0f, 0.88f};
        ds = user_qb ? u[cfg.difficulty] : c[cfg.difficulty];
    }
    pc.difficulty_scale = ds;
    Vec3f err = pass_error(pc, rng);
    aim2 += fwd * err.x + side * err.y;
    float z = pass_target_height(place) + err.z;
    ball.aim = Vec3f(aim2.x, aim2.y, rg_max(0.3f, z));
    ball.flight_T = ballphys::solve_launch(from, ball.aim, hs, ball.v);
    ball.p = from;
    ball.t = 0;
    ball.state = BS_PASS;
    ball.thrower = (int8_t)thrower;
    ball.target = (int8_t)target;
    ball.holder = -1;
    ball.bounces = 0;
    ball.touched_ground = false;
    carrier = -1;
    pass_thrown = true;
    release_t = play_t;
    throw_x = Q.p.x;
    pass_target = (int8_t)target;
    pass_type = (uint8_t)type;
    pass_place = (uint8_t)place;
    pass_air_yards = (aim2.x - los_x) * dir;
    in_tackle_box_throw = fabsf(rel(Q.p).y) < 3.6f && yards_past_los(Q.p) < 0;
    Q.st = S_THROW;
    Q.st_t = 0.3f;
    Q.anim = type == PT_BULLET ? A_THROW_BULLET : (type == PT_LOB ? A_THROW_LOB : (Q.v.len() > 2.5f ? A_THROW_RUN : A_THROW));
    Q.anim_t = 0;
    reset_catch_attempts();
    roughing_checked = false;
    // the target reacts to the throw; defenders read it with their awareness
    fp[target].react = 0.1f + (1.0f - A(fp[target], AT_AWR) / 100.0f) * 0.2f;
    fp[target].catch_type = 0;
    for (int j = DEF0; j < NFP; j++) {
        FieldPlayer& D = fp[j];
        if (D.pid < 0) continue;
        bool facing = cosf(D.face - atan2f(Q.p.y - D.p.y, Q.p.x - D.p.x)) > 0.3f;
        float cov = rg_max(A(D, AT_MCV), A(D, AT_ZCV));
        D.react = 0.08f + (1.0f - A(D, AT_AWR) / 100.0f) * 0.35f + (facing ? 0.0f : 0.25f) + (1.0f - cov / 100.0f) * 0.15f;
        if (cfg.difficulty == 2 && !(cfg.user_team == D.team)) D.react *= 0.85f;
    }
    if (pc.dist > 25) stadium::set_excitement(0.6f);
}

// A throw-away lands out of bounds. It goes beyond the receiver nearest a
// sideline when one is within reach, so a receiver is "in the area" as the
// rules require, otherwise at the QB's sideline 6 yards downfield. From inside
// the tackle box with no receiver within GROUNDING_AREA yards of where the
// ball lands, it is intentional grounding.
static const float GROUNDING_AREA = 10.0f;
static const float THROWAWAY_OOB = 3.0f;   // yards beyond the sideline: nobody can catch it

bool Match::throw_away_target(Vec2* out) const {
    const FieldPlayer& Q = fp[carrier >= 0 ? carrier : qb];
    bool qb_left = Q.p.y > FIELD_W * 0.5f;
    Vec2 tgt(los_x + dir * 6.0f, qb_left ? FIELD_W + THROWAWAY_OOB : -THROWAWAY_OOB);
    int best = -1;
    float bd = GROUNDING_AREA - THROWAWAY_OOB;   // receivers this close to a sideline qualify
    for (int i = 6; i <= 10; i++) {
        const FieldPlayer& R = fp[i];
        if (R.pid < 0 || !R.eligible || R.st == S_GROUND || !in_field(R.p)) continue;
        if ((R.p - Q.p).len() > 40.0f) continue;                  // out of throwing range
        float side_d = rg_min(R.p.y, FIELD_W - R.p.y);
        if (side_d < bd) { bd = side_d; best = i; }
    }
    if (best >= 0) {
        const FieldPlayer& R = fp[best];
        bool left = R.p.y > FIELD_W * 0.5f;
        float x = rg_clamp(R.p.x + dir * 2.0f, -9.0f, 109.0f);
        tgt = Vec2(x, left ? FIELD_W + THROWAWAY_OOB : -THROWAWAY_OOB);
    }
    *out = tgt;
    if (fabsf(rel(Q.p).y) >= 3.6f) return true;                   // outside the tackle box
    for (int i = 6; i <= 10; i++)
        if (fp[i].pid >= 0 && fp[i].eligible && (fp[i].p - tgt).len() < GROUNDING_AREA) return true;
    return false;
}

void Match::throw_away() {
    if (carrier < 0 || pass_thrown) return;
    FieldPlayer& Q = fp[carrier];
    Vec2 tgt;
    bool legal = throw_away_target(&tgt);
    Vec3f from(Q.p.x, Q.p.y, 2.0f), to(tgt.x, tgt.y, 1.0f);
    ball.flight_T = ballphys::solve_launch(from, to, 17.0f, ball.v);
    ball.p = from;
    ball.aim = to;
    ball.t = 0;
    ball.state = BS_PASS;
    ball.thrower = carrier;
    ball.target = -1;
    ball.holder = -1;
    carrier = -1;
    pass_thrown = true;
    release_t = play_t;
    pass_target = -1;
    reset_catch_attempts();
    Q.anim = A_THROWAWAY;
    Q.anim_t = 0;
    Q.st = S_THROW;
    Q.st_t = 0.3f;
    if (!legal && cfg.pen_freq > 0) throw_flag(PEN_GROUNDING, Q.team, Q.number, Q.p.x);
}

// --------------------------------------------------------- run mechanics
static int find_job(const Match& m, int job) {
    for (int i = 0; i < DEF0; i++) if (m.fp[i].job == job) return i;
    return -1;
}

void Match::handoff_logic(float dt) {
    (void)dt;
    if (carrier != qb || handed_off || pass_thrown || ball.state == BS_SNAP) return;
    FieldPlayer& Q = fp[qb];
    if (call.kind == CALL_KNEEL) {
        if (play_t > 0.35f) {
            Q.anim = A_DOWN_FWD;
            Q.st = S_GROUND;
            Q.st_t = 2.0f;
            Q.p = world(-1.8f, rel(Q.p).y);
            end_play(END_DOWN);
        }
        return;
    }
    if (call.kind == CALL_SPIKE) {
        if (play_t > 0.4f) {
            Q.anim = A_CELEBRATE_SPIKE;
            Q.anim_t = 0;
            carrier = -1;
            ball.state = BS_LOOSE;
            ball.p = Vec3f(Q.p.x + dir * 0.4f, Q.p.y, 0.3f);
            ball.v = Vec3f(dir * 1.0f, 0, 3.0f);
            end_play(END_INCOMPLETE);
        }
        return;
    }
}

// ------------------------------------------------------------ the QB
void Match::ai_qb(int i, float dt) {
    FieldPlayer& Q = fp[i];
    if (carrier != i) {
        // after a handoff / throw: carry out the fake, then drift
        if (handed_off && play_t < 1.6f) {
            Vec2 boot = world(rel(Q.p).x - 0.5f, -hole_y * 0.6f);
            steer(Q, boot, 0.5f);
        } else {
            Q.want = Q.v * 0.85f;
        }
        return;
    }
    if (ball.state == BS_SNAP) { Q.want = Vec2(0, 0); return; }
    if (call.kind == CALL_KNEEL || call.kind == CALL_SPIKE) { Q.want = Vec2(0, 0); return; }
    const OffPlay& op = g_off_plays[call.off_play];
    float fs = call.flip ? -1.0f : 1.0f;
    hole_y = op.hole2 * 0.5f * fs;
    // ----- runs
    if (op.kind == PK_RUN) {
        int hb = find_job(*this, J_CARRY);
        if (hb < 0) { qb_scramble = true; ai_carrier(i, dt); return; }
        FieldPlayer& H = fp[hb];
        float qrx = rel(Q.p).x;
        if (op.qb == QB_PITCH) {
            Q.want = Vec2(0, 0);
            if (play_t > 0.32f) {
                // pitch: lead the back so the ball arrives in stride
                Vec2 P = H.p + H.v * 0.5f;
                Vec3f from(Q.p.x, Q.p.y, 1.2f), to(P.x, P.y, 1.1f);
                ballphys::solve_launch_time(from, to, 0.5f, ball.v);
                ball.p = from;
                ball.aim = to;
                ball.t = 0;
                ball.state = BS_PITCH;
                ball.target = (int8_t)hb;
                ball.thrower = (int8_t)i;
                ball.holder = -1;
                carrier = -1;
                Q.anim = A_HANDOFF_GIVE;
                Q.anim_t = 0;
            }
            return;
        }
        float mesh_t = op.qb == QB_DRAW_FAKE ? 0.95f : (op.run == RUN_COUNTER ? 0.75f : (qrx < -2.0f ? 0.5f : 0.55f));
        Vec2 mesh;
        // draw: show pass, then slip it to the back who stepped up beside the QB
        if (op.qb == QB_DRAW_FAKE) mesh = world(qrx < -2 ? -6.0f : -3.5f, rel(H.anchor).y * 0.4f);
        else if (qrx > -2.0f) mesh = world(-2.3f, hole_y > 0 ? 0.6f : (hole_y < 0 ? -0.6f : 0.4f));
        else mesh = Q.p;
        mesh_pt = mesh;
        steer(Q, mesh, 0.6f);
        if (play_t > mesh_t - 0.15f) Q.anim = A_HANDOFF_GIVE;
        if (play_t >= mesh_t && (H.p - Q.p).len() < 1.6f) {
            give_ball(hb);
            handed_off = true;
            H.anim = A_HANDOFF_TAKE;
            H.anim_t = 0;
        }
        if (play_t > mesh_t + 1.2f && !handed_off) {
            // missed exchange: keep it
            qb_scramble = true;
        }
        return;
    }
    // ----- quarterback runs
    if (op.kind == PK_QBRUN) {
        if (op.run == RUN_QB_SNEAK || play_t > 0.35f) {
            qb_scramble = true;
            ai_carrier(i, dt);
        } else Q.want = Vec2(0, 0);
        return;
    }
    // ----- passing plays
    float qrx0 = g_off_forms[op.form].qb == QA_UNDER ? -1.0f : (g_off_forms[op.form].qb == QA_GUN ? -5.0f : -4.0f);
    bool gun = qrx0 < -2.0f;
    float drop = 0;
    switch (op.qb) {
    case QB_DROP3: drop = gun ? 1.0f : 3.0f; drop_time = gun ? 0.55f : 0.85f; break;
    case QB_DROP5: drop = gun ? 2.0f : 5.5f; drop_time = gun ? 0.85f : 1.35f; break;
    case QB_DROP7: drop = gun ? 3.0f : 7.5f; drop_time = gun ? 1.15f : 1.85f; break;
    case QB_PA: drop = gun ? 2.0f : 6.0f; drop_time = 1.6f; break;
    case QB_BOOT: drop = 2.0f; drop_time = 1.9f; break;
    case QB_SCREEN: drop = gun ? 2.5f : 6.5f; drop_time = 1.3f; break;
    default: drop = 3.0f; drop_time = 1.0f; break;
    }
    if (qb_scramble) { ai_carrier(i, dt); }
    else if (op.qb == QB_PA && play_t < 0.7f) {
        Q.anim = A_HANDOFF_GIVE;
        steer(Q, world(qrx0 - 1.5f, hole_y > 0 ? 0.6f : -0.6f), 0.5f);
    } else if (op.qb == QB_BOOT && play_t > 0.6f) {
        float side = hole_y >= 0 ? -1.0f : 1.0f;
        Vec2 rollout = world(qrx0 - 2.5f, side * 8.0f);
        steer(Q, rollout, play_t < drop_time ? 0.85f : 0.4f);
    } else if (play_t < drop_time) {
        steer(Q, world(qrx0 - drop, 0), 1.0f, false);
        if ((Q.p - world(qrx0 - drop, 0)).len() < 0.4f) Q.want = Vec2(0, 0);
    } else {
        // in the pocket: slide away from pressure, step up
        Vec2 push(0, 0);
        int nr = -1;
        float nd = 9;
        for (int j = DEF0; j < NFP; j++) {
            if (fp[j].pid < 0 || fp[j].st == S_GROUND || fp[j].st == S_ENGAGED) continue;
            float d = (fp[j].p - Q.p).len();
            if (d < nd) { nd = d; nr = j; }
        }
        if (nr >= 0 && nd < 4.0f) push = (Q.p - fp[nr].p).norm() * (4.0f - nd);
        Vec2 tgt = Q.p + push * 0.6f;
        if (play_t > drop_time + 0.8f && nd > 2.5f) tgt = tgt + Vec2(dir * 0.8f, 0);
        Vec2 r = rel(tgt);
        r.y = rg_clamp(r.y, -6.0f, 6.0f);
        steer(Q, world(r.x, r.y), 0.45f);
    }
    if (i == user_idx && !cpu_only) return;   // the user picks the receiver
    // ----- reads
    float pressure = 0;
    float nd = 9;
    for (int j = DEF0; j < NFP; j++) {
        if (fp[j].pid < 0 || fp[j].st == S_GROUND || fp[j].st == S_ENGAGED) continue;
        float d = (fp[j].p - Q.p).len();
        if (d < nd) nd = d;
    }
    pressure = rg_clamp((3.2f - nd) / 2.6f, 0.0f, 1.0f);
    bool quick = op.qb == QB_DROP3 || op.qb == QB_SCREEN;
    float earliest = quick ? drop_time * 0.7f : drop_time * 0.9f;
    // no read before the drop ends, unless heavy pressure forces an early one
    bool forced_early = pressure > 0.9f && play_t > 0.5f && nreads > 0;
    if ((play_t < earliest || nreads == 0) && !forced_early) return;
    float awr = A(Q, AT_AWR);
    float window = 0.35f + (1.0f - awr / 100.0f) * 0.55f;
    if (cfg.difficulty == 0) window += 0.15f;
    read_t += dt;
    float since = play_t - drop_time;
    float thr = rg_lerp(1.1f, -0.1f, rg_clamp(since / 2.2f, 0.0f, 1.0f)) - 0.6f * pressure;
    if (op.qb == QB_SCREEN) thr = 0.5f;
    int cur = reads[read_idx % nreads];
    float T;
    float open = receiver_openness(*this, cur, &T);
    bool route_ok = fp[cur].wp >= 1 || fp[cur].route_done || g_routes[fp[cur].route].depth == 0 || op.qb == QB_SCREEN;
    if (!in_field(fp[cur].p)) route_ok = false;   // a receiver out of bounds is not eligible to catch
    if (op.qb == QB_SCREEN && play_t < drop_time + 0.2f) route_ok = false;
    int target = -1;
    // deep shots need real separation
    float air = yards_past_los(predict_receiver(*this, cur, T));
    float need = thr + rg_max(0.0f, air - 10.0f) * 0.12f;
    if (air > 18.0f && since < 0.5f) route_ok = false;   // let the deep route develop
    if (open >= need && route_ok) target = cur;
    else if (read_t > window && !(op.qb == QB_SCREEN && since < 1.0f)) {
        read_idx = (int8_t)((read_idx + 1) % nreads);
        read_t = 0;
    }
    // under heavy pressure or late in the play, take the best option available
    if (target < 0 && (pressure > 0.55f || since > 2.6f)) {
        float bo = -9;
        int bi = -1;
        for (int k = 0; k < nreads; k++) {
            if (!in_field(fp[reads[k]].p)) continue;
            float Tk;
            float o = receiver_openness(*this, reads[k], &Tk);
            // under duress, take the completion underneath over the shot
            o -= rg_max(0.0f, yards_past_los(predict_receiver(*this, reads[k], Tk)) - 12.0f) * 0.08f;
            if (o > bo) { bo = o; bi = reads[k]; }
        }
        if (bo > -0.2f) target = bi;
        else if (pressure > 0.8f || since > 3.3f) {
            bool mobile = A(Q, AT_SPD) > 76 || g_teams[cfg.team[Q.team]].off_style == OS_SPREAD_OPTION;
            if (mobile && !qb_scramble && rng.chance(0.5f)) { qb_scramble = true; return; }
            // throw it away when that is legal. From the pocket with nobody in the
            // area, escape it first (outside the tackle box any throw-away is
            // legal, or he runs); throwing it away from the pocket anyway is the
            // very last resort.
            Vec2 spot;
            bool legal = throw_away_target(&spot);
            bool outside = fabsf(rel(Q.p).y) > 3.6f;
            if (legal && (outside || since > 3.6f || pressure > 0.9f)) { throw_away(); return; }
            if (!legal && !qb_scramble && since > 3.8f) { qb_scramble = true; return; }
            if (!legal && since > 6.0f) { throw_away(); return; }
        }
    }
    if (target < 0) return;
    // choose the pass type
    float dist = (fp[target].p - Q.p).len();
    int type = PT_NORMAL;
    float ns = 9;
    for (int j = DEF0; j < NFP; j++) {
        float d = (fp[j].p - fp[target].p).len();
        if (d < ns) ns = d;
    }
    bool hard = cfg.difficulty == 2 || (cfg.user_team >= 0 && fp[target].team != cfg.user_team && cfg.difficulty >= 1);
    if (dist > 24 && ns < 3.0f) type = rng.chance(hard ? 0.7f : 0.4f) ? PT_LOB : PT_TOUCH;
    else if (dist < 16 && ns < 2.5f) type = rng.chance(hard ? 0.7f : 0.4f) ? PT_BULLET : PT_NORMAL;
    else if (dist > 18) type = PT_TOUCH;
    int place = PP_NONE;
    if (hard && ns < 1.6f) place = rng.chance(0.5f) ? PP_HIGH : PP_LOW;
    throw_pass(target, type, place);
}

// ---------------------------------------------------- the ball carrier
void Match::ai_carrier(int i, float dt) {
    (void)dt;
    FieldPlayer& C = fp[i];
    if (carrier != i) {
        // designed runner before the handoff: run the path to the mesh / hole
        const OffPlay& op = g_off_plays[call.off_play];
        float fs = call.flip ? -1.0f : 1.0f;
        float hy = op.hole2 * 0.5f * fs;
        hole_y = hy;
        if (op.run == RUN_TOSS || op.run == RUN_SWEEP) {
            if (ball.state == BS_PITCH && ball.target == i) {
                // attack the pitch
                steer(C, Vec2(ball.aim.x, ball.aim.y), 1.0f, true);
                return;
            }
            Vec2 t = world(-4.0f, hy * 0.9f + (hy >= 0 ? 4.0f : -4.0f));
            steer(C, t, 1.0f, false);
            return;
        }
        if (op.qb == QB_DRAW_FAKE && play_t < 0.75f) { C.want = Vec2(0, 0); return; }
        Vec2 target;
        float rx = rel(C.p).x;
        if (op.run == RUN_COUNTER && play_t < 0.35f) target = world(rx, rel(C.p).y - (hy > 0 ? 1.0f : -1.0f) * 1.5f);
        else if (!handed_off) {
            target = mesh_pt.len2() > 0 ? mesh_pt : world(-2.3f, 0);
            // once at the mesh, run through it toward the hole: the QB sticks the ball in
            if (qb >= 0 && (fp[qb].p - C.p).len() < 2.2f && !(op.qb == QB_DRAW_FAKE && play_t < 0.95f)) target = world(0.5f, hy);
        }
        else target = world(0.5f, hy);
        steer(C, target, op.qb == QB_DRAW_FAKE ? 0.6f : 0.8f, false);
        return;
    }
    C.sprint = true;
    float adir = team_dir(gs, C.team);
    // designed run: hit the hole first
    bool designed = handed_off && is_run_play && C.team == off_team && play_t < 2.2f && yards_past_los(C.p) < 1.0f;
    if (qb_scramble && i == qb && call.off_play >= 0 && g_off_plays[call.off_play].run == RUN_QB_SNEAK) {
        steer(C, world(3.0f, 0), 1.0f, false);
        return;
    }
    if ((designed || (i == qb && qb_scramble && play_t < 1.2f && is_run_play)) && C.team == off_team) {
        const OffPlay& op = g_off_plays[call.off_play];
        float hy = op.hole2 * 0.5f * (call.flip ? -1.0f : 1.0f);
        float bounce = 0;
        // read the hole: if it's clogged, bounce it to the side that is open
        Vec2 hp = world(0.8f, hy);
        int crowd = 0;
        for (int j = DEF0; j < NFP; j++)
            if (fp[j].team != C.team && fp[j].st != S_ENGAGED && (fp[j].p - hp).len() < 2.0f) crowd++;
        if (crowd >= 2 && op.run == RUN_OUTSIDE_ZONE) bounce = hy > 0 ? 3.0f : -3.0f;
        if (crowd >= 2 && op.run == RUN_INSIDE_ZONE) bounce = hy > 0 ? -2.5f : 2.5f;   // cutback
        steer(C, world(2.0f, hy + bounce), 1.0f, false);
        return;
    }
    // open field: score a fan of directions
    float base = adir > 0 ? 0.0f : RG_PI;
    float best = -1e9f, bestang = base;
    bool late_trailing = ((gs.quarter >= 4 && gs.clock < 120) || (gs.quarter == 2 && gs.clock < 60)) &&
                         gs.score[C.team] <= gs.score[1 - C.team];
    for (int k = -4; k <= 4; k++) {
        float a = base + k * 0.35f;
        Vec2 d(cosf(a), sinf(a));
        Vec2 Pq = C.p + d * 3.0f;
        float score = cosf(a - base) * 3.2f;
        for (int j = 0; j < NFP; j++) {
            const FieldPlayer& o = fp[j];
            if (o.team == C.team || o.pid < 0 || o.st == S_GROUND) continue;
            float dd = (o.p - Pq).len() - (o.st == S_ENGAGED ? 1.5f : o.v.len() * 0.15f);
            if (dd < 4.0f) {
                float ahead = (o.p - C.p).dot(d) > 0 ? 1.0f : 0.5f;
                score -= (4.0f - dd) * (4.0f - dd) * 0.45f * ahead;
            }
        }
        float m = rg_min(Pq.y, FIELD_W - Pq.y);
        if (m < 1.0f && !late_trailing) score -= (1.0f - m) * 6.0f;
        if (late_trailing && m < 2.0f) score += 1.5f;   // get out of bounds to stop the clock
        score += rng.frange(-0.15f, 0.15f);
        if (score > best) { best = score; bestang = a; }
    }
    Vec2 d(cosf(bestang), sinf(bestang));
    C.want = d * C.top;
    // moves when a tackler is about to arrive
    int nd = -1;
    float ndist = 9;
    for (int j = 0; j < NFP; j++) {
        const FieldPlayer& o = fp[j];
        if (o.team == C.team || o.pid < 0 || o.st == S_GROUND || o.st == S_ENGAGED) continue;
        float dd = (o.p - C.p).len();
        if (dd < ndist) { ndist = dd; nd = j; }
    }
    if (nd >= 0 && ndist < 2.0f && ndist > 0.9f && C.move_cool <= 0 && C.st == S_NORMAL) {
        // QBs slide instead of taking a hit
        if (i == qb && yards_past_los(C.p) > 0.5f && C.team == off_team) { slide = true; return; }
        static const float rate[3] = {0.25f, 0.4f, 0.55f};
        bool cpu_vs_user = cfg.user_team >= 0 && !cpu_only && C.team != cfg.user_team;
        float r = cpu_vs_user ? rate[cfg.difficulty] : 0.4f;
        if (rng.unit() < r) {
            const FieldPlayer& o = fp[nd];
            Vec2 to = (o.p - C.p).norm();
            float side = d.x * to.y - d.y * to.x;     // + tackler on the left
            float ahead = d.dot(to);
            float sj = A(C, AT_JUK) + rng.frange(-10, 10);
            float ss = A(C, AT_SPN) + rng.frange(-10, 10);
            float st = (A(C, AT_TRK) * 0.7f + A(C, AT_STR) * 0.3f) * (body_mass(C.body) > 1.0f ? 1.1f : 0.85f) + rng.frange(-10, 10);
            float sa = (A(C, AT_STR) + A(C, AT_TRK)) * 0.5f + rng.frange(-10, 10);
            if (ahead < 0.5f) sa += 15; else sa -= 15;
            if (ahead > 0.7f) st += 8;
            int mv = MV_JUKE;
            float bs = sj;
            if (ss > bs) { bs = ss; mv = MV_SPIN; }
            if (st > bs) { bs = st; mv = MV_TRUCK; }
            if (sa > bs) { bs = sa; mv = MV_STIFF; }
            if (o.st == S_DIVE) mv = MV_HURDLE;
            if (A(C, AT_CAR) < 60 && ndist < 1.3f && rng.chance(0.3f)) mv = MV_PROTECT;
            int mdir = side > 0 ? -1 : 1;
            if (mv == MV_STIFF) mdir = side > 0 ? 1 : -1;
            start_move(*this, i, mv, mdir);
        } else {
            C.move_cool = 0.6f;
        }
    }
}

// ----------------------------------------------------------- receivers
void Match::ai_route(int i, float dt) {
    (void)dt;
    FieldPlayer& R = fp[i];
    if (R.job == J_BLOCK_RELEASE && play_t < R.release_t) {
        // check-release: block if someone comes, otherwise release early
        bool threat = false;
        for (int j = DEF0; j < NFP; j++)
            if ((fp[j].job == J_BLITZ || fp[j].job == J_RUSH) && (fp[j].p - fp[qb].p).len() < 5.0f && fp[j].st != S_ENGAGED) threat = true;
        if (threat || play_t < 0.6f) { ai_blocker(i, dt); return; }
        R.release_t = play_t;
    }
    if (R.st == S_ENGAGED) return;
    if (pass_thrown && ball.state == BS_PASS) {
        if (ball.target == i && R.react <= 0) {
            Vec2 aim(ball.aim.x, ball.aim.y);
            float T = rg_max(0.05f, ball.flight_T - ball.t);
            Vec2 d = aim - R.p;
            float l = d.len();
            float sp = rg_min(R.top, l / T + 1.5f);
            R.want = l > 0.05f ? d * (sp / l) : Vec2(0, 0);
            R.sprint = true;
            return;
        }
        // other receivers drift toward the ball in case of a tip
        Vec2 aim(ball.aim.x, ball.aim.y);
        if ((aim - R.p).len() < 6.0f) steer(R, aim, 0.7f);
        else R.want = R.v * 0.9f;
        return;
    }
    if (carrier >= 0 && carrier != qb && fp[carrier].team == R.team) { R.job = J_RET_BLOCK; return; }
    // press jam at the line
    float jam = 0;
    for (int j = DEF0; j < NFP; j++)
        if (fp[j].job == J_MAN && fp[j].tgt == i && rel(fp[j].anchor).x < 2.0f) {
            float press = A(fp[j], AT_MCV) * 0.6f + A(fp[j], AT_STR) * 0.4f;
            jam = rg_clamp(0.15f + (press - A(R, AT_REL)) * 0.012f, 0.0f, 0.6f);
        }
    float frac = play_t < jam ? 0.35f : 1.0f;
    if (!R.route_done) {
        Vec2 t = R.wps[R.wp];
        Vec2 d = t - R.p;
        float l = d.len();
        if (l < 0.7f) {
            R.wp++;
            if (R.wp >= R.nwp) { R.route_done = true; R.wp = R.nwp; }
            return;
        }
        // throttle down into sharp breaks (route running)
        float sp = R.top * frac;
        if (R.wp + 1 < R.nwp && l < 1.6f) {
            Vec2 nx = (R.wps[R.wp + 1] - t).norm();
            float c = nx.dot(d * (1.0f / l));
            if (c < 0.6f) sp *= 0.55f + A(R, AT_RTE) / 250.0f;
        }
        if (R.wp + 1 == R.nwp && R.settle && l < 2.0f) sp *= 0.6f;
        R.want = d * (sp / l);
        R.sprint = true;
        return;
    }
    if (R.settle) {
        // sit in the soft spot, slide away from the nearest defender
        int nd = -1;
        float dd = 9;
        for (int j = DEF0; j < NFP; j++) {
            float q = (fp[j].p - R.p).len();
            if (q < dd) { dd = q; nd = j; }
        }
        Vec2 slide(0, 0);
        if (nd >= 0 && dd < 3.0f) {
            Vec2 a = R.p - fp[nd].p;
            slide = Vec2(0, a.y).norm() * 1.5f;
        }
        if (qb_scramble) slide += Vec2(0, (fp[qb].p.y - R.p.y) > 0 ? 2.0f : -2.0f);
        R.want = slide;
        R.face = atan2f(fp[qb].p.y - R.p.y, fp[qb].p.x - R.p.x);
        return;
    }
    // keep running the last leg; along the sideline turn upfield
    Vec2 last = R.nwp >= 2 ? (R.wps[R.nwp - 1] - R.wps[R.nwp - 2]).norm() : Vec2(dir, 0);
    if (R.p.y < 3.0f || R.p.y > FIELD_W - 3.0f) last = Vec2(dir, 0);
    if (yards_past_los(R.p) > 55) last = Vec2(0, R.p.y < FIELD_W * 0.5f ? 1.0f : -1.0f);
    // at the back of the end zone: work across it instead of running out
    float end_x = dir > 0 ? 109.0f : -9.0f;
    if ((end_x - R.p.x) * dir < 1.5f) last = Vec2(0, R.p.y < FIELD_W * 0.5f ? 1.0f : -1.0f);
    R.want = last * R.top;
    R.sprint = true;
}

// -------------------------------------------------------- pass protection
void pass_pro_assign(Match& m) {
    bool snapping = m.carrier < 0 && m.ball.state == BS_SNAP;
    if (m.pass_thrown || (m.carrier != m.qb && !snapping) || m.qb < 0 || m.is_kick || m.is_run_play) return;
    bool taken[NFP];
    memset(taken, 0, sizeof taken);
    int blk[NFP], nb = 0;
    for (int i = 1; i < DEF0; i++) {
        FieldPlayer& f = m.fp[i];
        bool pb = f.job == J_PASS_BLOCK || (f.job == J_BLOCK_RELEASE && m.play_t < f.release_t) || (f.job == J_FAKE && m.play_t > 0.9f);
        if (!pb || f.pid < 0) continue;
        if (f.st == S_ENGAGED) { if (f.eng >= 0) taken[f.eng] = true; continue; }
        f.tgt = -1;
        blk[nb++] = i;
    }
    // threats ordered by distance to the quarterback
    int thr[NFP], nt = 0;
    const FieldPlayer& Q = m.fp[m.qb];
    for (int j = DEF0; j < NFP; j++) {
        const FieldPlayer& d = m.fp[j];
        if (d.pid < 0 || d.st == S_GROUND || taken[j] || d.st == S_ENGAGED) continue;
        bool rusher = d.job == J_RUSH || d.job == J_BLITZ || d.job == J_CONTAIN || m.yards_past_los(d.p) < 1.5f;
        if (!rusher || m.yards_past_los(d.p) > 7.0f) continue;
        thr[nt++] = j;
    }
    for (int a = 0; a < nt; a++)
        for (int b = a + 1; b < nt; b++)
            if ((m.fp[thr[b]].p - Q.p).len2() < (m.fp[thr[a]].p - Q.p).len2()) rg_swap(thr[a], thr[b]);
    bool used[NFP];
    memset(used, 0, sizeof used);
    for (int k = 0; k < nt; k++) {
        const FieldPlayer& d = m.fp[thr[k]];
        Vec2 ip = d.p + (Q.p - d.p).norm() * 1.0f;
        int best = -1;
        float bc = 6.0f;
        for (int b = 0; b < nb; b++) {
            if (used[blk[b]]) continue;
            const FieldPlayer& B = m.fp[blk[b]];
            float lat = fabsf(m.rel(B.anchor).y - m.rel(d.p).y);
            float c = (B.p - ip).len() + lat * 0.35f;
            if (c < bc) { bc = c; best = blk[b]; }
        }
        if (best >= 0) {
            used[best] = true;
            m.fp[best].tgt = (int8_t)thr[k];
        }
    }
}

// ----------------------------------------------------------- blocking
// Run blocking: every step until the runner clears the line, match the
// unblocked defenders around the point of attack to the free blockers,
// nearest threats first, so nobody walks into the backfield untouched.
void run_block_assign(Match& m) {
    if (!m.is_run_play || m.is_kick || m.pass_thrown || m.carrier < 0) return;
    const FieldPlayer& C = m.fp[m.carrier];
    if (C.team != m.off_team || m.yards_past_los(C.p) > 1.0f) return;
    bool taken[NFP];
    memset(taken, 0, sizeof taken);
    int blk[NFP], nb = 0;
    for (int i = 1; i < DEF0; i++) {
        FieldPlayer& f = m.fp[i];
        if (f.pid < 0 || f.job != J_RUN_BLOCK || f.st == S_GROUND) continue;
        if (f.st == S_ENGAGED) { if (f.eng >= 0) taken[f.eng] = true; continue; }
        f.tgt = -1;
        blk[nb++] = i;
    }
    Vec2 hp = m.world(0.0f, m.hole_y);
    int thr[NFP], nt = 0;
    for (int j = DEF0; j < NFP; j++) {
        const FieldPlayer& d = m.fp[j];
        if (d.pid < 0 || d.st == S_GROUND || d.st == S_ENGAGED || taken[j]) continue;
        Vec2 r = m.rel(d.p);
        if (r.x > 6.0f || fabsf(r.y - m.hole_y) > 8.0f) continue;
        if ((d.job == J_MAN || d.job == J_ZONE) && r.x > 4.0f) continue;   // coverage players belong to the receivers
        thr[nt++] = j;
    }
    // cheapest pairs first, so an edge threat never steals the blocker
    // that was the only one able to reach an interior man
    bool used[NFP], done[NFP];
    memset(used, 0, sizeof used);
    memset(done, 0, sizeof done);
    for (;;) {
        int bb = -1, bt = -1;
        float bc = 5.5f;
        for (int k = 0; k < nt; k++) {
            if (done[k]) continue;
            const FieldPlayer& d = m.fp[thr[k]];
            Vec2 ip = d.p + (hp - d.p).norm() * 0.8f;
            float pri = (d.p - hp).len() * 0.15f;
            for (int b = 0; b < nb; b++) {
                if (used[blk[b]]) continue;
                const FieldPlayer& B = m.fp[blk[b]];
                if (B.body != BT_OL && B.body != BT_TE) continue;
                float c = (B.p - ip).len() + pri;
                if (c < bc) { bc = c; bb = b; bt = k; }
            }
        }
        if (bb < 0) break;
        used[blk[bb]] = true;
        done[bt] = true;
        m.fp[blk[bb]].tgt = (int8_t)thr[bt];
    }
}

static int nearest_unblocked(const Match& m, const Vec2& p, int team, float maxd, int exclude_targeted_by_other, int self) {
    int best = -1;
    float bd = maxd;
    for (int j = 0; j < NFP; j++) {
        const FieldPlayer& d = m.fp[j];
        if (d.team == team || d.pid < 0 || d.st == S_GROUND) continue;
        if (d.st == S_ENGAGED && d.eng >= 0 && d.eng != self) continue;
        if (exclude_targeted_by_other) {
            bool other = false;
            for (int k = 0; k < NFP; k++)
                if (k != self && m.fp[k].team == team && m.fp[k].tgt == j && m.fp[k].job != J_CARRY) other = true;
            if (other) continue;
        }
        float q = (d.p - p).len();
        if (q < bd) { bd = q; best = j; }
    }
    return best;
}

void Match::ai_blocker(int i, float dt) {
    (void)dt;
    FieldPlayer& B = fp[i];
    if (B.st == S_ENGAGED || B.st == S_GROUND) return;
    bool pass_pro = B.job == J_PASS_BLOCK || B.job == J_BLOCK_RELEASE || B.job == J_FAKE;
    // after a completion / handoff past the line everyone blocks downfield
    if (carrier >= 0 && carrier != qb && fp[carrier].team == B.team && (pass_thrown || yards_past_los(fp[carrier].p) > 3.0f))
        B.job = J_RET_BLOCK;
    if (pass_thrown && ball.state == BS_PASS) { B.want = B.v * 0.8f; return; }
    if (B.job == J_FAKE && play_t < 0.9f) {
        // play-action fake: run the handoff path without the ball
        steer(B, world(0.5f, hole_y), 0.8f);
        B.anim = A_HANDOFF_TAKE;
        return;
    }
    if (pass_pro && (carrier == qb || (carrier < 0 && ball.state == BS_SNAP)) && !is_run_play) {
        int t = B.tgt;
        Vec2 setp = world(rel(B.anchor).x - (B.body == BT_OL ? 1.3f : 1.0f), rel(B.anchor).y);
        // tackles kick-slide back to meet the edge rush on its arc
        if (B.body == BT_OL && fabsf(rel(B.anchor).y) > 2.0f)
            setp = world(rel(B.anchor).x - 1.3f - 2.8f * rg_min(1.0f, play_t / 1.1f), rel(B.anchor).y * 1.12f);
        if (B.body != BT_OL && rel(B.anchor).x < -2.5f) setp = world(rel(fp[qb].p).x + 1.2f, rel(B.anchor).y * 0.5f);
        if (t >= 0 && t != B.last_eng) {
            FieldPlayer& D = fp[t];
            // cut off the rusher's path to the quarterback, matching his depth
            Vec2 rd = rel(D.p), rq = rel(fp[qb].p);
            Vec2 ipr = rd + (rq - rd).norm() * 1.3f;
            ipr.x = rg_min(ipr.x, rd.x - 0.8f);
            Vec2 ip = world(ipr.x, ipr.y);
            steer(B, ip, 1.0f, false);
            // a set lineman's punch reaches a rusher trying to run the arc past him
            float reach = B.body == BT_OL ? (play_t < 1.2f ? 2.4f : 1.75f) : 1.3f;   // the set punch
            if ((D.p - B.p).len() < reach && B.eng_cool <= 0) engage(*this, i, t);
            return;
        }
        // nobody to block: help on the nearest engaged rusher
        for (int j = DEF0; j < NFP; j++) {
            FieldPlayer& D = fp[j];
            if (D.st != S_ENGAGED || D.eng < 0) continue;
            if ((D.p - B.p).len() < 1.6f && B.eng_cool <= 0) { engage(*this, i, j); return; }
        }
        steer(B, setp, 0.6f);
        return;
    }
    // run blocking
    float s = hole_y >= 0 ? 1.0f : -1.0f;
    if (B.job == J_PULL) {
        float lx = rel(B.p).x;
        Vec2 r = rel(B.p);
        if (fabsf(r.y - hole_y) > 1.5f && play_t < 1.4f) {
            steer(B, world(-1.6f, hole_y - s * 0.5f), 1.0f, false);
            return;
        }
        (void)lx;
        int t = nearest_unblocked(*this, world(1.0f, hole_y), B.team, 4.5f, 1, i);
        if (t >= 0) {
            B.tgt = (int8_t)t;
            steer(B, fp[t].p, 1.0f, false);
            if ((fp[t].p - B.p).len() < 1.0f && B.eng_cool <= 0) engage(*this, i, t);
        } else steer(B, world(3.0f, hole_y), 1.0f, false);
        return;
    }
    if (B.job == J_LEAD) {
        Vec2 hp = world(0.5f, hole_y);
        int t = nearest_unblocked(*this, B.p + Vec2(dir * 1.5f, 0), B.team, 3.0f, 1, i);
        if (t >= 0 && yards_past_los(B.p) > -2.5f) {
            steer(B, fp[t].p, 1.0f, false);
            if ((fp[t].p - B.p).len() < 1.0f && B.eng_cool <= 0) engage(*this, i, t);
        } else if (yards_past_los(B.p) < 0.3f) steer(B, hp, 1.0f, false);
        else steer(B, B.p + Vec2(dir * 3.0f, 0), 1.0f, false);
        return;
    }
    if (B.job == J_RET_BLOCK) {
        if (carrier < 0) { B.want = B.v * 0.8f; return; }
        const FieldPlayer& C = fp[carrier];
        int t = B.tgt;
        if (t < 0 || fp[t].st == S_GROUND || (fp[t].st == S_ENGAGED && fp[t].eng != i) || (fp[t].p - C.p).len() > 14.0f) {
            // pick the closest threat to the carrier we can reach first
            float bs = 1e9f;
            t = -1;
            for (int j = 0; j < NFP; j++) {
                const FieldPlayer& o = fp[j];
                if (o.team == B.team || o.pid < 0 || o.st == S_GROUND || o.st == S_ENGAGED) continue;
                float dc = (o.p - C.p).len();
                float db = (o.p - B.p).len();
                if (dc > 12.0f || db > 9.0f) continue;
                bool other = false;
                for (int k = 0; k < NFP; k++)
                    if (k != i && fp[k].team == B.team && fp[k].tgt == j && fp[k].job == J_RET_BLOCK) other = true;
                float sc = dc + db * 0.6f + (other ? 6.0f : 0.0f);
                if (sc < bs) { bs = sc; t = j; }
            }
            B.tgt = (int8_t)t;
        }
        if (t >= 0) {
            Vec2 ip = fp[t].p + (C.p - fp[t].p).norm() * 0.8f;
            steer(B, ip, 1.0f, false);
            B.sprint = true;
            if ((fp[t].p - B.p).len() < 1.0f && B.eng_cool <= 0) engage(*this, i, t);
        } else {
            steer(B, C.p + Vec2(team_dir(gs, B.team) * 5.0f, 0), 0.8f);
        }
        return;
    }
    // J_RUN_BLOCK (linemen, tight ends, receivers); run_block_assign picks
    // the man while the runner is behind the line
    int t = B.tgt;
    bool assigning = carrier >= 0 && fp[carrier].team == B.team && yards_past_los(fp[carrier].p) <= 1.0f &&
                     (B.body == BT_OL || B.body == BT_TE);
    if (!assigning && (t < 0 || fp[t].st == S_GROUND || (fp[t].st == S_ENGAGED && fp[t].eng != i))) {
        Vec2 r = rel(B.anchor);
        Vec2 aim = world(1.4f, r.y + s * 1.0f);
        float rad = B.body == BT_OL ? 3.0f : 8.0f;
        t = nearest_unblocked(*this, aim, B.team, rad, 1, i);
        if (t < 0 && B.body == BT_OL) t = nearest_unblocked(*this, world(5.0f, hole_y), B.team, 7.0f, 1, i);   // climb
        B.tgt = (int8_t)t;
    }
    if (t >= 0) {
        FieldPlayer& D = fp[t];
        // take a position between the defender and the hole
        Vec2 hp = world(0.5f, hole_y);
        Vec2 ip = D.p + (hp - D.p).norm() * 0.7f;
        steer(B, ip, 1.0f, false);
        if ((D.p - B.p).len() < 1.15f && B.eng_cool <= 0) engage(*this, i, t);
    } else {
        // nobody left near the point of attack: climb toward the hole
        steer(B, world(rg_max(rel(B.p).x + 2.0f, 1.0f), hole_y + (rel(B.anchor).y - hole_y) * 0.4f), 0.6f);
    }
}

// -------------------------------------------------------------- rushers
void Match::ai_rusher(int i, float dt) {
    (void)dt;
    FieldPlayer& D = fp[i];
    if (D.st == S_ENGAGED) return;
    // run read: once the defender sees the handoff he pursues
    if (carrier >= 0 && carrier != qb && D.react <= 0) { ai_pursuit(i, dt); return; }
    if (qb_scramble && yards_past_los(fp[qb].p) > -0.5f) { ai_pursuit(i, dt); return; }
    if (pass_thrown) {
        // roughing the passer: a hit on the quarterback after the ball is gone
        if (!roughing_checked && (fp[qb].p - D.p).len() < 0.9f && play_t - release_t < 1.0f) {
            roughing_checked = true;
            if (play_t - release_t > 0.45f && cfg.pen_freq > 0) {
                float p = (D.user ? 0.8f : 0.35f) * penalty_freq_scale(cfg.pen_freq);
                if (rng.unit() < p) throw_flag(PEN_ROUGHING_PASSER, D.team, D.number, fp[qb].p.x);
            }
            fp[qb].st = S_GROUND;
            fp[qb].st_t = 1.2f;
            fp[qb].anim = A_FALL_BACK;
            fp[qb].anim_t = 0;
        }
        if (ball.state == BS_PASS) steer(D, Vec2(ball.aim.x, ball.aim.y), 0.8f, false);
        else ai_pursuit(i, dt);
        return;
    }
    const FieldPlayer& Q = fp[qb];
    Vec2 qp = Q.p + Q.v * 0.3f;
    float gy = D.rush_gap2 * 0.5f;
    Vec2 target;
    if (D.job == J_SPY) {
        Vec2 r = rel(Q.p);
        target = world(5.0f, r.y);
        steer(D, target, 0.8f);
        return;
    }
    if (play_t < 0.55f && yards_past_los(D.p) > -0.5f) {
        target = world(-1.5f, gy);   // get through the assigned gap first
    } else if (D.job == J_CONTAIN && fabsf(rel(D.p).x - rel(Q.p).x) > 2.0f) {
        float side = gy >= 0 ? 1.0f : -1.0f;
        target = world(rel(Q.p).x, rel(Q.p).y + side * 2.5f);
    } else {
        target = qp;
    }
    steer(D, target, 1.0f, false);
    D.sprint = true;
}

// ------------------------------------------------- pass interference
// Physics keeps players 0.7 yd apart (centre to centre), so "in contact" means
// within CONTACT_D. Contact more than 0.3 s before the ball arrives can draw a
// flag; after that both players may play the ball.
//  - defensive PI: a defender trailing or beside the targeted receiver plays
//    through him. Likelier when the user steers the defender into him.
//  - offensive PI: the receiver pushes off a defender who is between him and
//    the ball. Likelier for a user receiver fighting for it (aggressive catch).
// Low awareness makes both likelier; the penalty setting scales them.
static const float CONTACT_D = 0.78f;

void Match::pass_interference_checks(float dt) {
    if (!pass_thrown || ball.state != BS_PASS || ball.target < 0 || cfg.pen_freq == 0 || flag_thrown) return;
    if (ball.flight_T - ball.t <= 0.3f) return;
    FieldPlayer& R = fp[ball.target];
    if (R.pid < 0 || R.st == S_GROUND) return;
    Vec2 aim(ball.aim.x, ball.aim.y);
    Vec2 to_ball = aim - R.p;
    float scale = penalty_freq_scale(cfg.pen_freq) * dt * 10.0f;
    for (int j = 0; j < NFP; j++) {
        FieldPlayer& D = fp[j];
        if (D.pid < 0 || D.team == R.team || D.st == S_GROUND) continue;
        Vec2 d = D.p - R.p;
        if (d.len() > CONTACT_D) continue;
        if (d.dot(to_ball) > 0) {
            float base = R.user && !cpu_only ? (R.catch_type == CT_AGGRESSIVE ? 0.20f : 0.08f) : 0.03f;
            if (rng.unit() < base * (1.2f - A(R, AT_AWR) / 100.0f) * scale) {
                throw_flag(PEN_OPI, R.team, R.number, R.p.x);
                return;
            }
        } else {
            float base = D.user && user_steered && !cpu_only ? 0.25f : 0.06f;
            if (rng.unit() < base * (1.25f - A(D, AT_AWR) / 100.0f) * scale) {
                throw_flag(PEN_DPI, D.team, D.number, aim.x);
                return;
            }
        }
    }
}

// ------------------------------------------------------------- coverage
void Match::ai_coverage(int i, float dt) {
    FieldPlayer& D = fp[i];
    if (D.st == S_ENGAGED) return;
    // after the ball is caught or handed off
    if (carrier >= 0 && fp[carrier].team != D.team && carrier != qb && D.react <= 0) {
        bool front = D.body == BT_LB || D.body == BT_DL;
        float past = yards_past_los(fp[carrier].p);
        if (!is_run_play || front || past > 0.5f || (fp[carrier].p - D.p).len() < 6.0f) { D.job = J_PURSUE; ai_pursuit(i, dt); return; }
    }
    if (qb_scramble && yards_past_los(fp[qb].p) > 0.5f && D.react <= 0) { D.job = J_PURSUE; ai_pursuit(i, dt); return; }
    // play action: biting linebackers and safeties step up
    if (bite[i] && play_t < 1.1f && !pass_thrown) {
        steer(D, world(1.0f, rel(D.p).y), 0.6f);
        return;
    }
    // the ball is in the air: break on it once the throw is read
    if (pass_thrown && ball.state == BS_PASS && D.react <= 0) {
        Vec2 aim(ball.aim.x, ball.aim.y);
        float T = rg_max(0.05f, ball.flight_T - ball.t);
        float d = (aim - D.p).len();
        bool can = d < D.top * (T + 0.35f) + 1.5f;
        bool mine = D.job == J_MAN && D.tgt == ball.target;
        if (can || mine) {
            Vec2 to = mine && !can ? fp[D.tgt].p : aim;
            steer(D, to, 1.0f, false);
            D.sprint = true;
            return;   // contact on the way is judged in pass_interference_checks()
        }
    }
    if (D.job == J_MAN) {
        int t = D.tgt;
        if (t < 0) { D.job = J_ZONE; D.zone = Z_HOOK_M; return; }
        FieldPlayer& R = fp[t];
        float tau = 0.45f - A(D, AT_MCV) * 0.0035f;
        if (cfg.difficulty == 2 && D.team != cfg.user_team) tau *= 0.85f;   // CPU defenders only, as in pass reads
        float k = rg_min(1.0f, dt / rg_max(0.05f, tau));
        D.seen_v = D.seen_v + (R.v - D.seen_v) * k;
        // trail with inside leverage and a cushion that closes as the route develops
        float cushion = rg_clamp(1.6f - play_t * 0.6f, 0.2f, 1.6f);
        if (rel(D.anchor).x < 2.0f) cushion = 0.3f;
        float inside = R.p.y > FIELD_W * 0.5f ? -0.5f : 0.5f;
        Vec2 tgt = R.p + D.seen_v * 0.35f + Vec2(dir * cushion, inside);
        Vec2 d = tgt - D.p;
        float l = d.len();
        Vec2 want = D.seen_v + d * 2.5f;
        if (want.len() > D.top) want = want * (D.top / want.len());
        if (l > 3.0f) want = d * (D.top / l);
        D.want = want;
        D.sprint = true;
        // defensive holding: grabbing a receiver who is getting away from him
        // (contact, the receiver faster, beyond the 5-yard contact zone)
        if ((R.p - D.p).len() < CONTACT_D && R.v.len() > D.v.len() + 0.8f && yards_past_los(R.p) > 5.0f && !pass_thrown &&
            cfg.pen_freq > 0) {
            float p = 0.25f * (1.2f - A(D, AT_MCV) / 100.0f) * penalty_freq_scale(cfg.pen_freq) * dt;
            if (rng.unit() < p) throw_flag(PEN_HOLDING_DEF, D.team, D.number, D.p.x);
        }
        return;
    }
    // zone: drop to the landmark, then cover the most dangerous route in it
    const ZoneDef& z = g_zones[D.zone % Z_COUNT];
    Vec2 zcw = world(z.x2 * 0.5f, z.y2 * 0.5f);
    zcw.y = rg_clamp(zcw.y, 3.0f, FIELD_W - 3.0f);
    Vec2 zc = rel(zcw);
    float zr = z.r2 * 0.5f;
    float zcv = A(D, AT_ZCV);
    int threat = -1;
    float best = -1e9f;
    Vec2 tr(0, 0);
    for (int r = 6; r <= 10; r++) {
        const FieldPlayer& R = fp[r];
        if (!R.eligible || R.pid < 0) continue;
        if (R.job != J_ROUTE && !(R.job == J_BLOCK_RELEASE && play_t >= R.release_t)) continue;
        Vec2 rr = rel(R.p + R.v * 0.4f);
        float lat = rr.y - zc.y;
        float score;
        if (z.deep) {
            // anyone threatening to get behind the zone
            if (fabsf(lat) > zr + 3.0f || rr.x < zc.x - zr - 6.0f) continue;
            score = rr.x - fabsf(lat) * 0.3f;
        } else {
            float d = (rr - zc).len();
            if (d > zr + 2.0f) continue;
            score = -d;
        }
        if (score > best) { best = score; threat = r; tr = rr; }
    }
    Vec2 tgt;
    float frac = 1.0f;
    if (z.deep) {
        float cushion = rg_clamp(4.0f - (zcv - 60.0f) * 0.04f, 2.0f, 4.5f);
        float depth = zc.x;
        float lat = zc.y;
        if (threat >= 0) {
            depth = rg_max(depth * rg_clamp(play_t / 1.5f, 0.75f, 1.0f), tr.x + cushion);
            lat = rg_lerp(zc.y, tr.y, 0.75f);
            lat = rg_clamp(lat, zc.y - zr - 3.0f, zc.y + zr + 3.0f);
        }
        // start at alignment depth and bail as the play develops
        Vec2 r = rel(D.p);
        if (depth > r.x + 3.0f) frac = 1.0f;
        tgt = world(depth, lat);
    } else {
        if (threat >= 0) {
            // undercut the throwing lane at the receiver's depth
            Vec2 rw = world(tr.x, tr.y);
            Vec2 lane = (fp[qb].p - rw).norm();
            Vec2 u = rel(rw + lane * 1.3f);
            Vec2 d = u - zc;
            float l = d.len();
            float lim = zr + 2.5f;
            if (l > lim) u = zc + d * (lim / l);
            tgt = world(u.x, u.y);
        } else {
            tgt = zcw;
            frac = play_t < 1.0f ? 0.85f : 0.6f;
        }
    }
    steer(D, tgt, frac, threat < 0);
    D.sprint = true;
}

// --------------------------------------------------------------- pursuit
void Match::ai_pursuit(int i, float dt) {
    (void)dt;
    FieldPlayer& D = fp[i];
    if (D.st == S_ENGAGED) return;
    if (D.react > 0) { D.want = D.v * 0.9f; return; }
    Vec2 tgt;
    if (carrier >= 0) {
        const FieldPlayer& C = fp[carrier];
        if (C.team == D.team) { D.job = J_RET_BLOCK; return; }
        float d = (C.p - D.p).len();
        float lead = rg_clamp(d / (D.top * 1.1f), 0.0f, 1.4f) * (0.4f + A(D, AT_PUR) / 160.0f);
        tgt = C.p + C.v * lead;
        // dive at a carrier who is about to escape
        if (!D.user && d > 1.0f && d < 2.0f && C.v.len() > D.v.len() + 0.5f && D.st == S_NORMAL && rng.chance(0.08f)) {
            D.st = S_DIVE;
            D.st_t = 0.45f;
            D.v = (C.p + C.v * 0.2f - D.p).norm() * rg_max(D.v.len(), 5.5f);
            D.anim = A_TACKLE_DIVE;
            D.anim_t = 0;
            return;
        }
    } else if (ball.state == BS_LOOSE || ball.state == BS_PASS || ball.state == BS_KICK || ball.state == BS_PITCH) {
        tgt = ball.state == BS_LOOSE ? Vec2(ball.p.x, ball.p.y) : Vec2(ball.aim.x, ball.aim.y);
    } else {
        D.want = D.v * 0.8f;
        return;
    }
    steer(D, tgt, 1.0f, false);
    D.sprint = true;
}

// ---------------------------------------------------------- dispatcher
void Match::ai_player(int i, float dt) {
    FieldPlayer& f = fp[i];
    if (is_kick) { ai_kick(i, dt); return; }
    if (i == carrier && i != qb) { ai_carrier(i, dt); return; }
    switch (f.job) {
    case J_QB: ai_qb(i, dt); break;
    case J_CARRY: ai_carrier(i, dt); break;
    case J_ROUTE: case J_BLOCK_RELEASE: ai_route(i, dt); break;
    case J_PASS_BLOCK: case J_RUN_BLOCK: case J_PULL: case J_LEAD: case J_RET_BLOCK: case J_FAKE: ai_blocker(i, dt); break;
    case J_RUSH: case J_BLITZ: case J_CONTAIN: case J_SPY: ai_rusher(i, dt); break;
    case J_MAN: case J_ZONE: ai_coverage(i, dt); break;
    case J_PURSUE: ai_pursuit(i, dt); break;
    default: f.want = f.v * 0.8f; break;
    }
}
