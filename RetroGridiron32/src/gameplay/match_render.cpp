// Match presentation: animation state selection for players, referee
// positioning and signals, and the 3D scene (field, stadium, crowd, players,
// ball, flag, play art, receiver key icons, user markers, kick markers).
#include "match.h"
#include "../entities/stadium.h"
#include "../platform/display.h"
#include "../platform/input.h"


static float s_pose_dt;         // simulation time not yet applied to poses

static bool is_fall_anim(int a) {
    return a == A_FALL_FWD || a == A_FALL_BACK || a == A_FALL_SIDE_L || a == A_FALL_SIDE_R || a == A_DIVE ||
           a == A_TACKLE_WRAP || a == A_TACKLE_HIT || a == A_TACKLE_DIVE || a == A_TACKLE_LOW || a == A_SACKED ||
           a == A_DOWN_FWD || a == A_DOWN_BACK || a == A_RECOVER_FUMBLE || a == A_CATCH_DIVE;
}

static int stance_for(const Match& m, const FieldPlayer& f, int i) {
    if (f.job == J_KICKER || f.job == J_PUNTER) return A_STANCE_K;
    if (f.job == J_HOLDER) return A_STANCE_K;
    if (f.job == J_RETURNER) return A_IDLE;
    if (f.job == J_QB) return m.rel(f.p).x > -2.0f ? A_STANCE_QB_UC : A_STANCE_QB_GUN;
    switch (f.body) {
    case BT_OL: case BT_DL: return A_STANCE_3PT;
    case BT_LB: return A_STANCE_LB;
    case BT_DB: return A_STANCE_DB;
    case BT_RB: return i < DEF0 && m.rel(f.p).x < -3.0f ? A_STANCE_2PT : A_STANCE_2PT;
    default: return A_STANCE_2PT;
    }
}

// Picks loop animations from the player's state and advances one-shots.
void Match::update_anim(float dt) {
    s_pose_dt += dt;
    for (int i = 0; i < NFP; i++) {
        FieldPlayer& f = fp[i];
        if (f.pid < 0) continue;
        f.anim_t += dt;
        float sp = f.v.len();
        f.phase += sp * 3.3f * dt;
        if (f.phase > 6.2832f) f.phase -= 6.2832f;
        AnimId a = (AnimId)f.anim;
        bool one_shot = !anim_is_loop(a);
        if (one_shot && f.anim_t < anim_duration(a)) {
            // falls stay down while the player is on the ground
            continue;
        }
        if (f.st == S_GROUND) {
            if (one_shot && is_fall_anim(a)) continue;   // hold the last frame
            if (a != A_DOWN_FWD && a != A_DOWN_BACK) { f.anim = A_DOWN_FWD; f.anim_t = 0; }
            continue;
        }
        if (f.st == S_CELEBRATE) {
            if (one_shot) f.anim_t = 0;   // repeat the celebration
            continue;
        }
        // getting up after lying on the ground
        if ((a == A_DOWN_FWD || a == A_DOWN_BACK || (one_shot && is_fall_anim(a))) && f.st != S_GROUND) {
            f.anim = A_GETUP;
            f.anim_t = 0;
            continue;
        }
        int want;
        if (f.st == S_SET || phase == MP_PRESNAP || (phase == MP_LINEUP && phase_t > 0.9f)) {
            want = stance_for(*this, f, i);
        } else if (f.st == S_ENGAGED) {
            bool blocker = f.team == (carrier >= 0 ? fp[carrier].team : off_team);
            if (f.job == J_PASS_BLOCK || f.job == J_RUN_BLOCK || f.job == J_PULL || f.job == J_LEAD || f.job == J_RET_BLOCK ||
                f.job == J_KICK_BLOCK || f.job == J_SNAPPER || f.job == J_BLOCK_RELEASE)
                blocker = true;
            else if (f.job == J_RUSH || f.job == J_BLITZ || f.job == J_COVER || f.job == J_KICK_RUSH || f.job == J_CONTAIN)
                blocker = false;
            want = blocker ? (is_run_play || carrier != qb ? A_BLOCK_RUN : A_BLOCK_PASS) : A_ENGAGED_DEF;
        } else if (i == carrier) {
            want = f.move == MV_PROTECT && f.st == S_MOVE ? A_PROTECT : (sp > 0.5f ? A_LOCOMOTION : A_IDLE);
        } else if (sp > 0.6f) {
            // backpedal / shuffle when moving against the facing direction
            Vec2 fw(cosf(f.face), sinf(f.face));
            float along = f.v.dot(fw) / sp;
            if (along < -0.5f) want = A_BACKPEDAL;
            else if (fabsf(along) < 0.5f && sp < 4.0f) want = A_SHUFFLE;
            else want = A_LOCOMOTION;
            if ((f.job == J_RUSH || f.job == J_BLITZ) && phase == MP_LIVE && yards_past_los(f.p) > -2.0f && carrier == qb) want = A_PASS_RUSH;
            if (f.job == J_ROUTE && pass_thrown && ball.target == i && ball.state == BS_PASS && ball.flight_T - ball.t < 0.8f) want = A_LOOK_BACK;
        } else {
            if (phase == MP_LIVE && (f.job == J_PASS_BLOCK || f.job == J_SNAPPER) && carrier == qb) want = A_BLOCK_PASS;
            else if (phase == MP_LIVE && (f.job == J_MAN || f.job == J_ZONE)) want = A_COVER;
            else if (f.job == J_RETURNER && ball.state == BS_KICK) want = A_LOOK_BACK;
            else want = A_IDLE;
        }
        if (want != f.anim) {
            f.anim = (uint8_t)want;
            f.anim_t = 0;
        }
    }
}

// ----------------------------------------------------------- referees
static const float REF_HOME[3][2] = {{-12.0f, 3.0f}, {0.0f, -28.5f}, {22.0f, 0.0f}};

void Match::update_refs(float dt) {
    for (int k = 0; k < 3; k++) {
        Ref& r = refs[k];
        r.anim_t += dt;
        Vec2 home;
        if (phase == MP_CALL || phase == MP_LINEUP || phase == MP_PRESNAP || frame < 2) {
            float hx = REF_HOME[k][0], hy = REF_HOME[k][1];
            if (gs.phase == PH_KICKOFF) { hx = k == 0 ? 30.0f : (k == 1 ? 0.0f : 55.0f); }
            if (k == 1) {
                // head linesman on the near sideline at the line of scrimmage
                home = Vec2(los_x, -0.9f);
            } else {
                home = world(hx, hy);
            }
        } else {
            // live: follow the ball at a respectful distance
            Vec2 b(ball.p.x, ball.p.y);
            if (carrier >= 0) b = fp[carrier].p;
            else if (ball.state == BS_PASS || ball.state == BS_KICK) b = Vec2(ball.aim.x, ball.aim.y);
            if (k == 1) home = Vec2(b.x, -0.9f);
            else {
                Vec2 off = k == 0 ? Vec2(-dir * 7.0f, 4.0f) : Vec2(dir * 9.0f, -3.0f);
                home = b + off;
            }
        }
        if (frame < 2) r.p = home;
        home.y = rg_clamp(home.y, -2.0f, FIELD_W + 2.0f);
        Vec2 d = home - r.p;
        float l = d.len();
        float sp = rg_min(6.0f, l * 1.5f);
        Vec2 want = l > 0.2f ? d * (sp / l) : Vec2(0, 0);
        r.v = r.v + (want - r.v) * rg_min(1.0f, dt * 4.0f);
        r.p += r.v * dt;
        // face the ball
        Vec2 b(ball.p.x, ball.p.y);
        float fa = atan2f(b.y - r.p.y, b.x - r.p.x);
        float da = fa - r.face;
        while (da > RG_PI) da -= 2 * RG_PI;
        while (da < -RG_PI) da += 2 * RG_PI;
        r.face += da * rg_min(1.0f, dt * 5.0f);
        r.phase += r.v.len() * 3.3f * dt;
        if (r.phase > 6.2832f) r.phase -= 6.2832f;
        AnimId a = (AnimId)r.anim;
        if (!anim_is_loop(a) && r.anim_t < anim_duration(a)) continue;
        if (a != A_REF_WATCH && a != A_LOCOMOTION && a != A_IDLE) {
            r.anim = A_REF_WATCH;
            r.anim_t = 0;
        }
        int want_a = r.v.len() > 0.6f ? A_LOCOMOTION : A_REF_WATCH;
        if (want_a != r.anim) { r.anim = (uint8_t)want_a; r.anim_t = 0; }
    }
    // signals once the ball is dead
    if (phase == MP_DEAD && phase_t >= 0.25f && phase_t - dt < 0.25f) {
        int sig = -1;
        switch (out.end) {
        case END_TD: case END_FG_GOOD: case END_XP_GOOD: sig = A_REF_TD; break;
        case END_INCOMPLETE: case END_FG_MISS: case END_XP_MISS: sig = A_REF_INCOMPLETE; break;
        case END_OOB: sig = A_REF_STOP_CLOCK; break;
        case END_KICK_TOUCHBACK: sig = A_REF_STOP_CLOCK; break;
        case END_NO_PLAY: sig = A_REF_PENALTY; break;
        default: break;
        }
        if (sig >= 0)
            for (int k = 0; k < 3; k++) { refs[k].anim = (uint8_t)sig; refs[k].anim_t = 0; refs[k].v = Vec2(0, 0); }
    }
    if (phase == MP_RESULT && phase_t >= 0.05f && phase_t - dt < 0.05f) {
        int sig = -1;
        if (gs.events & EV_PENALTY) sig = A_REF_PENALTY;
        else if (gs.events & EV_GAME_OVER) sig = A_REF_GAME_OVER;
        else if (gs.events & EV_FIRST_DOWN) sig = A_REF_FIRST_DOWN;
        if (sig >= 0) { refs[0].anim = (uint8_t)sig; refs[0].anim_t = 0; refs[1].anim = (uint8_t)sig; refs[1].anim_t = 0; }
    }
}

// --------------------------------------------------------------- render
static const uint16_t KEY_COL[6] = {0, 0x2B7F /*blue*/, 0x2E05 /*green*/, 0xE8A4 /*red*/, 0xFEA0 /*yellow*/, 0xB81F /*purple*/};

static void draw_key_icon(int sx, int sy, int key) {
    uint16_t c = KEY_COL[rg_clamp(key, 0, 5)];
    gfx::fill_circle(sx, sy, 6, 0x0000);
    gfx::fill_circle(sx, sy, 5, c);
    char s[2] = {(char)('0' + key), 0};
    gfx::text(sx - 2, sy - 3, s, 0xFFFF);
}

static void pose_for(FieldPlayer& f, bool carrying, float k) {
    AnimParams prm;
    AnimId a = (AnimId)f.anim;
    float dur = anim_duration(a);
    prm.t = anim_is_loop(a) ? 0.0f : rg_clamp(f.anim_t / (dur > 0 ? dur : 1.0f), 0.0f, 1.0f);
    prm.phase = f.phase;
    prm.speed = f.v.len();
    Vec2 fw(cosf(f.face), sinf(f.face));
    Vec2 side(-fw.y, fw.x);
    prm.lateral = prm.speed > 0.3f ? rg_clamp(f.v.dot(side) / prm.speed, -1.0f, 1.0f) : 0.0f;
    prm.vary = (float)((f.number * 37) % 100) / 100.0f;
    prm.carrying = carrying;
    Pose target;
    anim_eval(a, prm, target);
    pose_approach(f.pose, target, k);
}

void Match::render() {
    float k = rg_clamp(s_pose_dt * 14.0f, 0.15f, 1.0f);
    s_pose_dt = 0;
    r3d::begin(rig.cam, MATCH_VIEW_H);
    stadium::draw_sky_ground();
    bool scrimmage = gs.phase == PH_PLAY && !(call.kind == CALL_PUNT || call.kind == CALL_FG);
    bool lines = (phase == MP_CALL || phase == MP_LINEUP || phase == MP_PRESNAP || phase == MP_LIVE) && scrimmage;
    float lx = gs.phase == PH_KICKOFF ? los_x : ::los_x(gs);
    if (phase == MP_LIVE || phase == MP_DEAD) lx = los_x;
    stadium::draw_field(lx, gs.fd >= 100.0f ? -100.0f : fd_x(gs), lines);
    stadium::draw_structures(gs.score[0], gs.score[1], g_teams[cfg.team[0]].abbr, g_teams[cfg.team[1]].abbr);
    stadium::draw_crowd();

    // play art for the user's offense before the snap
    bool art = show_play_art && user_on_offense && !cpu_only && (phase == MP_PRESNAP || phase == MP_LINEUP) && !is_kick &&
               gs.phase != PH_KICKOFF && call.kind != CALL_PUNT && call.kind != CALL_FG && call.kind != CALL_XP;
    if (art) {
        for (int i = 6; i <= 10; i++) {
            FieldPlayer& f = fp[i];
            if (f.pid < 0) continue;
            uint16_t c = KEY_COL[rg_clamp((int)f.rec_key, 0, 5)];
            if (f.job == J_ROUTE || f.job == J_BLOCK_RELEASE) {
                Vec3f a(f.anchor.x, f.anchor.y, 0);
                for (int w = 0; w < f.nwp; w++) {
                    Vec3f b(f.wps[w].x, f.wps[w].y, 0);
                    r3d::ground_line(a, b, 0.16f, c ? c : 0xFFE0);
                    a = b;
                }
                if (!f.settle && f.nwp >= 1) {
                    Vec2 last = f.nwp >= 2 ? (f.wps[f.nwp - 1] - f.wps[f.nwp - 2]).norm() : Vec2(dir, 0);
                    Vec3f b(a.x + last.x * 4.0f, a.y + last.y * 4.0f, 0);
                    r3d::ground_line(a, b, 0.16f, c ? c : 0xFFE0);
                }
            } else if (f.job == J_CARRY) {
                Vec2 h = world(1.0f, hole_y);
                r3d::ground_line(Vec3f(f.anchor.x, f.anchor.y, 0), Vec3f(h.x, h.y, 0), 0.2f, 0xFD20);
            } else if (f.job == J_PASS_BLOCK || f.job == J_RUN_BLOCK || f.job == J_LEAD) {
                Vec2 h = f.anchor + Vec2(dir * 1.5f, 0);
                r3d::ground_line(Vec3f(f.anchor.x, f.anchor.y, 0), Vec3f(h.x, h.y, 0), 0.12f, 0xC618);
            }
        }
    }
    // the user's defensive assignment
    if (!user_on_offense && !cpu_only && user_idx >= 0 && phase == MP_PRESNAP && show_play_art) {
        FieldPlayer& f = fp[user_idx];
        if (f.job == J_ZONE) {
            const ZoneDef& z = g_zones[f.zone % Z_COUNT];
            Vec2 c = world(z.x2 * 0.5f, z.y2 * 0.5f);
            c.y = rg_clamp(c.y, 3.0f, FIELD_W - 3.0f);
            uint16_t col = z.deep ? 0x041F : (z.x2 < 12 ? 0x87E0 : 0xFFE0);
            r3d::ground_ellipse(c.x, c.y, z.r2 * 0.5f, z.r2 * 0.4f, col, 12);
        } else if (f.job == J_MAN && f.tgt >= 0) {
            r3d::ground_line(Vec3f(f.p.x, f.p.y, 0), Vec3f(fp[f.tgt].p.x, fp[f.tgt].p.y, 0), 0.12f, 0xF800);
        } else if (f.job == J_BLITZ || f.job == J_RUSH) {
            Vec2 t = world(-4.0f, f.rush_gap2 * 0.5f);
            r3d::ground_line(Vec3f(f.p.x, f.p.y, 0), Vec3f(t.x, t.y, 0), 0.14f, 0xF800);
        }
    }
    // landing markers
    if (ball.state == BS_PASS && ball.target >= 0 && cfg.user_team >= 0 && !cpu_only)
        r3d::ground_ellipse(ball.aim.x, ball.aim.y, 0.7f, 0.7f, 0xFFE0, 10);
    if (ball.state == BS_KICK && !ball.touched_ground && call.kind != CALL_FG && call.kind != CALL_XP)
        r3d::ground_ellipse(ball.aim.x, ball.aim.y, 1.0f, 1.0f, 0xFD20, 10);
    // user marker under the controlled player
    if (user_idx >= 0 && !cpu_only && phase != MP_CALL) {
        FieldPlayer& f = fp[user_idx];
        r3d::ground_ellipse(f.p.x, f.p.y, 0.85f, 0.85f, 0xFFE0, 10);
        r3d::ground_ellipse(f.p.x, f.p.y, 0.62f, 0.62f, rgb565(40, 120, 40), 10);
    }
    // shadows
    for (int i = 0; i < NFP; i++) {
        FieldPlayer& f = fp[i];
        if (f.pid < 0 || phase == MP_CALL) continue;
        r3d::ground_shadow(f.p.x + 0.15f, f.p.y - 0.1f, 0.55f, 0.45f, 8);
    }
    for (int k2 = 0; k2 < 3; k2++) r3d::ground_shadow(refs[k2].p.x + 0.15f, refs[k2].p.y - 0.1f, 0.5f, 0.4f, 8);
    if (ball.state != BS_DEAD && ball.state != BS_HELD && ball.p.z > 0.2f)
        r3d::ground_shadow(ball.p.x, ball.p.y, 0.25f, 0.18f, 6);

    // players
    Vec3f hand(ball.p.x, ball.p.y, ball.p.z);
    bool hand_ok = false;
    Vec3f head[NFP];
    bool head_ok[NFP];
    for (int i = 0; i < NFP; i++) {
        FieldPlayer& f = fp[i];
        head_ok[i] = false;
        if (f.pid < 0 || phase == MP_CALL) continue;
        pose_for(f, i == carrier, k);
        CharacterVisual v;
        v.x = f.p.x;
        v.y = f.p.y;
        v.facing = f.face;
        v.pose = f.pose;
        v.body = (BodyType)f.body;
        v.uni = &uni[f.team];
        v.skin_tone = f.skin;
        v.highlight = f.user && !cpu_only;
        draw_character(v);
        head[i] = v.out_head_top;
        head_ok[i] = v.out_visible;
        if (i == carrier && ball.state == BS_HELD) {
            hand = v.out_visible ? v.out_hand_r : character_hand_pos(v);
            hand_ok = true;
        }
    }
    // referees
    if (phase != MP_CALL) {
        for (int k2 = 0; k2 < 3; k2++) {
            Ref& r = refs[k2];
            AnimParams prm;
            AnimId a = (AnimId)r.anim;
            float dur = anim_duration(a);
            prm.t = anim_is_loop(a) ? 0.0f : rg_clamp(r.anim_t / (dur > 0 ? dur : 1.0f), 0.0f, 1.0f);
            prm.phase = r.phase;
            prm.speed = r.v.len();
            prm.lateral = 0;
            prm.vary = 0.3f * k2;
            prm.carrying = false;
            Pose target;
            anim_eval(a, prm, target);
            pose_approach(r.pose, target, k);
            CharacterVisual v;
            v.x = r.p.x;
            v.y = r.p.y;
            v.facing = r.face;
            v.pose = r.pose;
            v.body = BT_REF;
            v.uni = &uni[0];
            v.skin_tone = (uint8_t)k2;
            v.highlight = false;
            draw_character(v);
        }
    }
    // the ball
    if (ball.state != BS_DEAD) {
        Vec3f bp = ball.p;
        float pitch = ball.pitch;
        if (ball.state == BS_HELD && hand_ok) { bp = hand; pitch = 0.25f; }
        draw_football(bp, ball.yaw, pitch, ball.spin);
    }
    if (flag.active) draw_flag(flag.p);

    // 2D overlays: receiver key icons above eligible receivers
    bool icons = user_on_offense && !cpu_only && !is_kick && gs.phase != PH_KICKOFF &&
                 (phase == MP_PRESNAP || (phase == MP_LIVE && !pass_thrown && carrier == qb && !handed_off && !is_run_play));
    if (icons) {
        for (int i = 6; i <= 10; i++) {
            FieldPlayer& f = fp[i];
            if (!f.rec_key) continue;
            if (phase == MP_LIVE && f.job != J_ROUTE && f.job != J_BLOCK_RELEASE) continue;
            float sx, sy, cz;
            Vec3f at = head_ok[i] ? Vec3f(head[i].x, head[i].y, head[i].z + 0.45f) : Vec3f(f.p.x, f.p.y, 2.3f);
            if (!r3d::project(at, &sx, &sy, &cz)) continue;
            // receivers outside the view keep their icon, pinned to the screen edge with an arrow
            int x = rg_clamp((int)sx, 9, SCREEN_W - 10), y = rg_clamp((int)sy, 18, MATCH_VIEW_H - 9);
            draw_key_icon(x, y, f.rec_key);
            if ((int)sx < 9) gfx::fill_tri2d(1, y, 4, y - 3, 4, y + 3, KEY_COL[f.rec_key]);
            else if ((int)sx > SCREEN_W - 10) gfx::fill_tri2d(SCREEN_W - 2, y, SCREEN_W - 5, y - 3, SCREEN_W - 5, y + 3, KEY_COL[f.rec_key]);
        }
    }
    // arrow for a controlled player who is off screen
    if (user_idx >= 0 && !cpu_only && phase == MP_LIVE && !head_ok[user_idx]) {
        float sx, sy, cz;
        FieldPlayer& f = fp[user_idx];
        if (r3d::project(Vec3f(f.p.x, f.p.y, 1.0f), &sx, &sy, &cz)) {
            int x = rg_clamp((int)sx, 6, SCREEN_W - 7), y = rg_clamp((int)sy, 6, MATCH_VIEW_H - 7);
            gfx::fill_circle(x, y, 4, 0xFFE0);
        }
    }
    (void)hand_ok;
}
