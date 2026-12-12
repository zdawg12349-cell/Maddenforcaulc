// Animation library: procedural locomotion + keyframed actions expressed as
// smooth segments between key poses. Conventions (radians):
//  torso_lean + forward | sh_p + arm forward/up | sh_r + arm out to side
//  el + elbow bend | hip_p + thigh forward | knee + bend | root_pitch + falls back
//  root_roll + falls right | head_pitch + looks down | head_yaw + looks left
#include "animation.h"

static inline float seg(float t, float a, float b) { return smooth01((t - a) / (b - a)); }
static inline float bump(float t, float a, float m, float b) {   // 0 -> 1 -> 0
    if (t <= a || t >= b) return 0;
    return t < m ? smooth01((t - a) / (m - a)) : 1.0f - smooth01((t - m) / (b - m));
}

static void stand(Pose& p) {
    pose_zero(p);
    p.l_el = p.r_el = 0.2f;
    p.l_sh_r = p.r_sh_r = 0.12f;
    p.l_knee = p.r_knee = 0.06f;
    p.l_hip_p = p.r_hip_p = 0.03f;
}

static void crouch(Pose& p, float lean, float hips, float knees) {
    p.torso_lean = lean;
    p.l_hip_p = p.r_hip_p = hips;
    p.l_knee = p.r_knee = knees;
    p.head_pitch = -lean * 0.7f;
}

static void carry_arm(Pose& p) {
    p.r_sh_p = 0.35f; p.r_sh_r = 0.2f; p.r_el = 2.1f;
}

static void locomotion(Pose& p, const AnimParams& a) {
    stand(p);
    float amp = rg_clamp(a.speed / 9.0f, 0.0f, 1.0f);
    float s = sinf(a.phase), c = cosf(a.phase);
    float stride = 0.18f + 0.78f * amp;
    p.l_hip_p = s * stride + 0.1f * amp;
    p.r_hip_p = -s * stride + 0.1f * amp;
    p.l_knee = 0.12f + (0.2f + 1.35f * amp) * rg_max(0.0f, c);
    p.r_knee = 0.12f + (0.2f + 1.35f * amp) * rg_max(0.0f, -c);
    float arm = 0.2f + 0.75f * amp;
    p.l_sh_p = -s * arm;
    p.r_sh_p = s * arm;
    p.l_el = p.r_el = 0.35f + 1.0f * amp;
    p.torso_lean = 0.04f + 0.3f * amp + 0.03f * a.vary;
    p.torso_twist = s * 0.14f * amp;
    p.head_pitch = -p.torso_lean * 0.7f;
    p.root_z = -0.03f * amp * fabsf(c) + 0.04f * amp * fabsf(s);
    if (a.carrying) carry_arm(p);
}

void anim_eval(AnimId id, const AnimParams& a, Pose& p) {
    float t = rg_clamp(a.t, 0.0f, 1.0f);
    switch (id) {
    case A_IDLE:
        stand(p);
        p.torso_lean = 0.03f + 0.02f * sinf(a.phase * 0.5f);
        p.head_yaw = 0.25f * sinf(a.phase * 0.21f + a.vary * 6);
        p.l_sh_r += 0.04f * sinf(a.phase * 0.5f);
        if (a.carrying) carry_arm(p);
        break;
    case A_LOCOMOTION:
        locomotion(p, a);
        break;
    case A_BACKPEDAL: {
        stand(p);
        float s = sinf(a.phase), c = cosf(a.phase);
        crouch(p, 0.32f, 0.45f, 0.75f);
        p.l_hip_p += -s * 0.32f; p.r_hip_p += s * 0.32f;
        p.l_knee += 0.35f * rg_max(0.0f, -c); p.r_knee += 0.35f * rg_max(0.0f, c);
        p.l_sh_p = 0.5f + s * 0.4f; p.r_sh_p = 0.5f - s * 0.4f;
        p.l_el = p.r_el = 1.3f;
        break;
    }
    case A_SHUFFLE: {
        stand(p);
        float s = sinf(a.phase);
        crouch(p, 0.4f, 0.55f, 0.85f);
        float dir = a.lateral >= 0 ? 1.0f : -1.0f;
        p.l_hip_r = 0.18f + 0.16f * s * dir;
        p.r_hip_r = 0.18f - 0.16f * s * dir;
        p.l_sh_p = p.r_sh_p = 0.7f;
        p.l_el = p.r_el = 1.2f;
        break;
    }
    case A_STANCE_3PT:
        stand(p);
        crouch(p, 1.25f, 1.25f, 1.6f);
        p.head_pitch = -1.1f;
        p.r_sh_p = 1.35f; p.r_el = 0.05f;              // hand on the turf
        p.l_sh_p = 0.5f; p.l_el = 1.3f;                // forearm on knee
        p.l_hip_r = p.r_hip_r = 0.15f;
        p.r_hip_p -= 0.15f; p.r_knee -= 0.1f;          // staggered feet
        break;
    case A_STANCE_2PT:
        stand(p);
        crouch(p, 0.5f, 0.55f, 0.75f);
        p.l_hip_p += 0.35f; p.r_hip_p -= 0.25f;        // staggered
        p.l_sh_p = 0.45f; p.r_sh_p = -0.2f;
        p.l_el = p.r_el = 1.0f;
        break;
    case A_STANCE_QB_UC:
        stand(p);
        crouch(p, 0.55f, 0.6f, 0.8f);
        p.l_sh_p = p.r_sh_p = 1.0f; p.l_el = p.r_el = 0.25f;
        p.l_sh_r = p.r_sh_r = -0.05f;
        break;
    case A_STANCE_QB_GUN:
        stand(p);
        crouch(p, 0.22f, 0.3f, 0.45f);
        p.l_sh_p = p.r_sh_p = 0.75f; p.l_el = p.r_el = 1.25f;
        p.head_yaw = 0.35f * sinf(a.phase * 0.3f);
        break;
    case A_STANCE_DB:
        stand(p);
        crouch(p, 0.4f, 0.5f, 0.7f);
        p.l_hip_p += 0.2f; p.r_hip_p -= 0.15f;
        p.l_sh_p = p.r_sh_p = 0.4f; p.l_el = p.r_el = 1.3f;
        break;
    case A_STANCE_LB:
        stand(p);
        crouch(p, 0.45f, 0.55f, 0.8f);
        p.l_hip_r = p.r_hip_r = 0.18f;
        p.l_sh_p = p.r_sh_p = 0.6f; p.l_el = p.r_el = 1.1f;
        p.root_z = 0.02f * sinf(a.phase);
        break;
    case A_STANCE_K:
        stand(p);
        p.torso_lean = 0.12f; p.l_hip_p = 0.2f; p.r_hip_p = -0.2f;
        p.l_sh_r = p.r_sh_r = 0.3f;
        break;
    case A_BLOCK_PASS: {
        locomotion(p, a);
        crouch(p, 0.35f, 0.5f + 0.1f * sinf(a.phase), 0.8f - 0.1f * sinf(a.phase));
        float punch = 0.5f + 0.5f * sinf(a.phase * 1.7f + a.vary * 4);
        p.l_sh_p = p.r_sh_p = 1.1f + 0.25f * punch;
        p.l_el = p.r_el = 1.1f - 0.6f * punch;
        p.l_sh_r = p.r_sh_r = -0.1f;
        break;
    }
    case A_BLOCK_RUN: {
        locomotion(p, a);
        p.torso_lean = 0.75f;
        p.l_sh_p = p.r_sh_p = 1.35f; p.l_el = p.r_el = 0.7f;
        p.l_sh_r = p.r_sh_r = -0.15f;
        p.head_pitch = -0.6f;
        break;
    }
    case A_ENGAGED_DEF: {
        stand(p);
        crouch(p, 0.65f, 0.7f, 0.9f);
        float s = sinf(a.phase * 2.1f + a.vary * 3);
        p.l_sh_p = 1.3f + 0.2f * s; p.r_sh_p = 1.3f - 0.2f * s;
        p.l_el = p.r_el = 0.7f;
        p.torso_twist = 0.15f * s;
        p.l_hip_p += 0.3f * s; p.r_hip_p -= 0.3f * s;
        break;
    }
    case A_PASS_RUSH: {
        locomotion(p, a);
        p.torso_lean = 0.6f;
        float s = sinf(a.phase);
        p.l_sh_p = 1.0f + 0.5f * s; p.r_sh_p = 1.0f - 0.5f * s;
        p.l_el = p.r_el = 0.6f;
        break;
    }
    case A_LOOK_BACK:
        locomotion(p, a);
        p.head_yaw = 1.2f; p.torso_twist = 0.5f;
        p.l_sh_p = 0.9f; p.r_sh_p = 0.9f; p.l_el = p.r_el = 0.6f;
        break;
    case A_CARRY: {
        AnimParams b = a; b.carrying = true;
        locomotion(p, b);
        break;
    }
    case A_PROTECT: {
        AnimParams b = a; b.carrying = true;
        locomotion(p, b);
        p.l_sh_p = 0.5f; p.l_sh_r = -0.2f; p.l_el = 2.2f;   // second hand over the ball
        p.torso_lean += 0.15f;
        break;
    }
    case A_COVER: {
        locomotion(p, a);
        p.head_yaw = 0.6f * sinf(a.phase * 0.25f);
        break;
    }
    // ------------------------------------------------------------ actions --
    case A_SNAP:
        stand(p);
        crouch(p, 1.2f, 1.2f, 1.5f);
        p.r_sh_p = 1.3f - 1.6f * seg(t, 0, 0.6f); p.r_el = 0.2f;
        p.l_sh_p = 0.5f; p.l_el = 1.2f;
        p.torso_lean -= 0.4f * seg(t, 0.4f, 1.0f);
        break;
    case A_DROPBACK: {
        AnimParams b = a;
        locomotion(p, b);
        p.r_sh_p = 0.9f; p.r_el = 1.6f; p.l_sh_p = 0.8f; p.l_el = 1.5f;   // ball high
        p.torso_lean = 0.1f;
        break;
    }
    case A_THROW: case A_THROW_BULLET: case A_THROW_LOB: case A_THROW_RUN: case A_THROWAWAY: {
        if (id == A_THROW_RUN) locomotion(p, a); else stand(p);
        float wind = id == A_THROW_LOB ? 0.45f : (id == A_THROW_BULLET ? 0.28f : 0.36f);
        float w = seg(t, 0, wind), r = seg(t, wind, wind + 0.22f), f = seg(t, wind + 0.22f, 1.0f);
        float lift = id == A_THROW_LOB ? 0.4f : 0.0f;
        // wind-up: ball back by the ear, front shoulder toward target
        p.torso_twist = 0.55f * w - 1.0f * r + 0.25f * f;
        p.torso_lean = 0.05f - 0.15f * w + 0.45f * r - 0.1f * f;
        p.r_sh_p = 0.6f * (1 - w) + (2.0f + lift) * w * (1 - r) + (1.0f - lift * 0.5f) * r;
        p.r_sh_r = 1.3f * w * (1 - r) + 0.2f * r;
        p.r_el = 1.6f * (1 - r) + 0.25f * r;
        p.l_sh_p = 1.2f * w * (1 - r) + 0.2f * r;
        p.l_el = 0.6f + 0.8f * r;
        p.l_hip_p = 0.35f * w; p.r_hip_p = -0.3f * w + 0.4f * r;
        p.l_knee = 0.15f; p.r_knee = 0.25f + 0.3f * r;
        if (id == A_THROWAWAY) p.r_sh_r += 0.5f * r;
        break;
    }
    case A_PUMP: {
        stand(p);
        float w = bump(t, 0, 0.45f, 1.0f);
        p.torso_twist = 0.5f * w - 0.3f * bump(t, 0.3f, 0.5f, 0.8f);
        p.r_sh_p = 0.7f + 1.4f * w; p.r_sh_r = 1.1f * w; p.r_el = 1.6f - 0.6f * bump(t, 0.35f, 0.5f, 0.75f);
        p.l_sh_p = 0.9f * w; p.l_el = 0.8f;
        break;
    }
    case A_HANDOFF_GIVE:
        stand(p);
        p.torso_twist = -0.6f * bump(t, 0, 0.4f, 1.0f);
        p.r_sh_p = p.l_sh_p = 0.8f + 0.5f * bump(t, 0, 0.45f, 1.0f);
        p.r_sh_r = p.l_sh_r = 0.3f;
        p.l_el = p.r_el = 0.8f;
        p.torso_lean = 0.2f;
        break;
    case A_HANDOFF_TAKE: {
        locomotion(p, a);
        p.r_sh_p = 0.9f; p.r_el = 1.7f; p.r_sh_r = 0.5f;
        p.l_sh_p = 0.3f; p.l_el = 1.9f;
        p.torso_lean += 0.15f;
        break;
    }
    case A_CATCH_HANDS:
        locomotion(p, a);
        p.l_sh_p = p.r_sh_p = 1.5f + 0.3f * seg(t, 0, 0.4f);
        p.l_el = p.r_el = 0.4f + 1.2f * seg(t, 0.55f, 1.0f);
        p.l_sh_r = p.r_sh_r = -0.15f;
        p.head_pitch = -0.2f;
        break;
    case A_CATCH_HIGH: case A_INT_JUMP: {
        stand(p);
        float j = bump(t, 0.05f, 0.45f, 0.95f);
        p.root_z = 0.7f * j;
        p.l_sh_p = p.r_sh_p = 1.2f + 1.7f * seg(t, 0, 0.35f) - 0.8f * seg(t, 0.6f, 1.0f);
        p.l_el = p.r_el = 0.2f + 1.0f * seg(t, 0.6f, 1.0f);
        p.l_hip_p = 0.6f * j; p.r_hip_p = 0.2f * j;
        p.l_knee = 1.3f * j; p.r_knee = 0.5f * j;
        p.head_pitch = -0.5f * j;
        break;
    }
    case A_CATCH_DIVE: case A_DIVE: case A_TACKLE_DIVE: {
        stand(p);
        float launch = seg(t, 0, 0.35f), land = seg(t, 0.35f, 0.75f);
        p.root_pitch = -1.45f * seg(t, 0.05f, 0.55f);
        p.root_z = 0.35f * bump(t, 0.0f, 0.3f, 0.65f) - 0.85f * land;
        p.l_sh_p = p.r_sh_p = 1.2f + 1.6f * launch;
        p.l_el = p.r_el = 0.2f;
        p.l_hip_p = p.r_hip_p = -0.3f * launch;
        p.l_knee = p.r_knee = 0.3f * launch;
        p.head_pitch = -1.0f * launch;
        if (id == A_DIVE) carry_arm(p);
        break;
    }
    case A_CATCH_LOW:
        locomotion(p, a);
        p.torso_lean = 0.7f;
        p.l_sh_p = p.r_sh_p = 0.9f; p.l_el = p.r_el = 0.3f;
        p.l_knee = p.r_knee = 0.8f;
        break;
    case A_CATCH_SIDELINE:
        stand(p);
        p.torso_lean = 0.35f; p.torso_side = -0.3f * seg(t, 0, 0.5f);
        p.l_sh_p = p.r_sh_p = 1.6f; p.l_el = p.r_el = 0.5f;
        p.l_hip_p = 0.3f; p.r_hip_p = -0.5f; p.r_knee = 1.0f;   // toe drag
        break;
    case A_JUKE_L: case A_JUKE_R: {
        AnimParams b = a; b.carrying = true;
        locomotion(p, b);
        float s = id == A_JUKE_L ? 1.0f : -1.0f;
        float k = bump(t, 0, 0.35f, 1.0f);
        p.torso_side = -0.45f * s * k;          // lean into the cut
        p.root_roll = -0.18f * s * k;
        if (s > 0) { p.r_hip_r = 0.55f * k; p.r_knee = 0.9f * k; p.l_hip_r = -0.1f; }
        else { p.l_hip_r = 0.55f * k; p.l_knee = 0.9f * k; p.r_hip_r = -0.1f; }
        p.l_sh_r = 0.6f * k;
        p.root_z -= 0.12f * k;
        break;
    }
    case A_SPIN: {
        AnimParams b = a; b.carrying = true;
        locomotion(p, b);
        p.root_yaw = -2.0f * RG_PI * smooth01(t);
        p.l_sh_r = 0.9f * bump(t, 0, 0.5f, 1.0f);
        p.torso_lean = 0.3f;
        break;
    }
    case A_STIFF_L: case A_STIFF_R: {
        AnimParams b = a; b.carrying = true;
        locomotion(p, b);
        float k = bump(t, 0, 0.3f, 1.0f);
        // ball moves to the right arm; free left arm extends (for STIFF_R mirror visually by side)
        p.l_sh_p = 1.4f * k; p.l_el = 0.05f; p.l_sh_r = (id == A_STIFF_L ? 0.5f : -0.2f) * k;
        p.torso_twist = (id == A_STIFF_L ? 0.3f : -0.3f) * k;
        p.torso_lean += 0.1f;
        break;
    }
    case A_TRUCK: {
        AnimParams b = a; b.carrying = true;
        locomotion(p, b);
        float k = bump(t, 0, 0.3f, 1.0f);
        p.torso_lean = 0.35f + 0.6f * k;
        p.torso_side = 0.3f * k;
        p.l_sh_p = 1.0f * k; p.l_el = 1.5f; p.l_sh_r = -0.3f;
        p.head_pitch = -0.6f * k;
        break;
    }
    case A_HURDLE: {
        stand(p);
        carry_arm(p);
        float j = bump(t, 0.0f, 0.45f, 0.95f);
        p.root_z = 0.75f * j;
        p.l_hip_p = 1.4f * j; p.l_knee = 0.3f * j;
        p.r_hip_p = -0.5f * j; p.r_knee = 1.6f * j;
        p.torso_lean = 0.35f * j;
        p.l_sh_p = 0.8f; p.l_sh_r = 0.8f * j;
        break;
    }
    case A_TACKLE_WRAP: case A_TACKLE_LOW: {
        stand(p);
        float lunge = seg(t, 0, 0.35f), fall = seg(t, 0.35f, 1.0f);
        p.torso_lean = 0.6f + 0.6f * lunge;
        p.root_pitch = -1.45f * fall;
        p.root_z = -0.15f * lunge - 0.75f * fall;
        p.l_sh_p = p.r_sh_p = 1.5f; p.l_el = p.r_el = 1.0f * lunge;
        p.l_sh_r = p.r_sh_r = 0.5f * (1 - lunge) - 0.2f;
        p.l_hip_p = 0.6f * (1 - fall); p.r_hip_p = -0.4f; p.r_knee = 0.8f;
        if (id == A_TACKLE_LOW) p.torso_lean += 0.3f;
        break;
    }
    case A_TACKLE_HIT: {
        stand(p);
        float lunge = seg(t, 0, 0.25f), fall = seg(t, 0.4f, 1.0f);
        p.torso_lean = 0.4f + 0.7f * lunge;
        p.torso_side = 0.35f * lunge;
        p.l_sh_p = 1.0f + 0.6f * lunge; p.r_sh_p = 0.6f; p.l_el = 0.6f; p.r_el = 1.6f;
        p.root_pitch = -0.6f * fall;
        p.root_z = -0.2f * fall;
        p.l_hip_p = 0.5f; p.r_hip_p = -0.5f; p.r_knee = 0.6f;
        break;
    }
    case A_SHED: {
        stand(p);
        crouch(p, 0.55f, 0.6f, 0.8f);
        float k = bump(t, 0, 0.4f, 1.0f);
        p.r_sh_p = 1.0f + 1.0f * k; p.r_sh_r = -0.6f * k; p.r_el = 0.3f;
        p.l_sh_p = 1.2f; p.l_el = 0.8f;
        p.torso_twist = 0.5f * k;
        break;
    }
    case A_SWAT: {
        stand(p);
        float j = bump(t, 0.0f, 0.4f, 1.0f);
        p.root_z = 0.45f * j;
        p.r_sh_p = 2.0f + 0.9f * j; p.r_el = 0.1f; p.r_sh_r = -0.2f;
        p.l_sh_p = 1.4f; p.l_el = 0.5f;
        p.l_knee = p.r_knee = 0.6f * j;
        break;
    }
    case A_FALL_FWD: case A_DOWN_FWD: {
        stand(p);
        float f = id == A_DOWN_FWD ? 1.0f : seg(t, 0, 0.85f);
        p.root_pitch = -1.5f * f;
        p.root_z = -0.05f * f + 0.12f * (id == A_DOWN_FWD);
        p.l_sh_p = p.r_sh_p = 0.8f + 1.4f * f; p.l_el = p.r_el = 0.6f;
        p.l_sh_r = p.r_sh_r = 0.4f * f;
        p.l_knee = 0.4f * f; p.r_knee = 0.2f * f;
        p.head_pitch = -0.8f * f;
        if (a.carrying) carry_arm(p);
        break;
    }
    case A_FALL_BACK: case A_DOWN_BACK: case A_SACKED: {
        stand(p);
        float f = id == A_DOWN_BACK ? 1.0f : seg(t, id == A_SACKED ? 0.1f : 0.0f, 0.85f);
        p.root_pitch = 1.45f * f;
        p.root_z = 0.08f * f + 0.12f * (id == A_DOWN_BACK);
        p.l_sh_p = p.r_sh_p = 0.6f * f; p.l_sh_r = p.r_sh_r = 0.8f * f;
        p.l_hip_p = p.r_hip_p = 0.6f * f; p.l_knee = p.r_knee = 0.9f * f;
        p.head_pitch = 0.6f * f;
        break;
    }
    case A_FALL_SIDE_L: case A_FALL_SIDE_R: {
        stand(p);
        float f = seg(t, 0, 0.85f);
        float s = id == A_FALL_SIDE_R ? 1.0f : -1.0f;
        p.root_roll = 1.45f * s * f;
        p.root_z = 0.05f * f;
        p.l_sh_r = p.r_sh_r = 0.9f * f; p.l_knee = p.r_knee = 0.7f * f;
        p.l_hip_p = 0.5f * f;
        if (a.carrying) carry_arm(p);
        break;
    }
    case A_STUMBLE: {
        AnimParams b = a;
        locomotion(p, b);
        float k = bump(t, 0, 0.3f, 1.0f);
        p.torso_lean += 0.6f * k;
        p.l_sh_r = p.r_sh_r = 0.9f * k;
        p.root_roll = 0.2f * k * (a.vary > 0.5f ? 1 : -1);
        p.root_z -= 0.15f * k;
        break;
    }
    case A_GETUP: {
        stand(p);
        float k = 1.0f - seg(t, 0.1f, 1.0f);
        p.root_pitch = -1.5f * k;
        p.root_z = 0.12f * k;
        p.l_sh_p = p.r_sh_p = 1.0f * k + 0.2f; p.l_el = p.r_el = 0.4f;
        p.l_hip_p = p.r_hip_p = 1.2f * bump(t, 0.2f, 0.55f, 1.0f);
        p.l_knee = p.r_knee = 1.6f * bump(t, 0.2f, 0.55f, 1.0f);
        break;
    }
    case A_RECOVER_FUMBLE:
        stand(p);
        p.root_pitch = -1.4f * bump(t, 0, 0.5f, 1.0f);
        p.root_z = -0.4f * bump(t, 0, 0.5f, 1.0f);
        p.l_sh_p = p.r_sh_p = 2.2f; p.l_el = p.r_el = 1.2f;
        break;
    case A_KICK: case A_KICKOFF: case A_PUNT: {
        stand(p);
        float plant = seg(t, 0, 0.4f), swing = seg(t, 0.4f, 0.62f), follow = seg(t, 0.62f, 1.0f);
        float hi = id == A_PUNT ? 2.1f : 1.7f;
        p.r_hip_p = -0.9f * plant * (1 - swing) + hi * swing - 0.6f * follow;
        p.r_knee = 1.4f * plant * (1 - swing) + 0.1f;
        p.l_knee = 0.35f * plant;
        p.torso_lean = 0.1f - 0.35f * swing + 0.25f * follow;
        p.l_sh_r = 0.5f + 0.7f * swing; p.r_sh_r = 0.3f;
        p.l_sh_p = 0.6f * swing;
        p.root_z = 0.12f * swing * (1 - follow);
        if (id == A_PUNT) { p.l_sh_p = p.r_sh_p = 1.3f * (1 - swing); p.l_el = p.r_el = 0.3f; }
        break;
    }
    case A_CELEBRATE_ARMS: {
        stand(p);
        float pump = 0.5f + 0.5f * sinf(t * 18.0f);
        p.l_sh_p = p.r_sh_p = 2.6f + 0.3f * pump;
        p.l_sh_r = p.r_sh_r = 0.35f;
        p.l_el = p.r_el = 0.5f * pump;
        p.root_z = 0.25f * fabsf(sinf(t * 9.0f));
        p.torso_lean = -0.15f;
        p.head_pitch = -0.4f;
        break;
    }
    case A_CELEBRATE_SPIKE:
        stand(p);
        p.r_sh_p = 2.8f * (1 - seg(t, 0.25f, 0.45f)) - 0.4f * seg(t, 0.25f, 0.45f);
        p.r_el = 0.3f;
        p.torso_lean = 0.6f * bump(t, 0.2f, 0.45f, 0.8f);
        p.l_sh_r = 0.8f;
        break;
    case A_CELEBRATE_DANCE: {
        stand(p);
        float s = sinf(t * 20.0f);
        p.l_sh_p = 1.2f + 0.8f * s; p.r_sh_p = 1.2f - 0.8f * s;
        p.l_el = p.r_el = 1.4f;
        p.torso_side = 0.25f * s; p.torso_twist = 0.3f * s;
        p.l_hip_p = 0.4f * rg_max(0.0f, s); p.r_hip_p = 0.4f * rg_max(0.0f, -s);
        p.l_knee = 0.8f * rg_max(0.0f, s); p.r_knee = 0.8f * rg_max(0.0f, -s);
        break;
    }
    case A_CELEBRATE_FLEX:
        stand(p);
        p.l_sh_r = p.r_sh_r = 1.45f; p.l_sh_p = p.r_sh_p = 0.2f;
        p.l_el = p.r_el = 1.9f * seg(t, 0, 0.3f);
        p.torso_lean = 0.25f; p.l_hip_r = p.r_hip_r = 0.25f; p.l_knee = p.r_knee = 0.4f;
        break;
    case A_DEJECTED:
        stand(p);
        p.torso_lean = 0.5f; p.head_pitch = 0.6f;
        p.l_sh_p = p.r_sh_p = 0.3f; p.l_el = p.r_el = 0.1f;
        p.l_hip_p = p.r_hip_p = 0.3f; p.l_knee = p.r_knee = 0.4f;
        break;
    // ------------------------------------------------------------ referees --
    case A_REF_WATCH:
        stand(p);
        p.torso_lean = 0.12f; p.l_hip_p = p.r_hip_p = 0.15f; p.l_knee = p.r_knee = 0.25f;
        p.l_sh_r = p.r_sh_r = 0.2f; p.l_el = p.r_el = 0.6f;
        if (a.speed > 0.5f) { AnimParams b = a; locomotion(p, b); }
        break;
    case A_REF_TD:
        stand(p);
        p.l_sh_p = p.r_sh_p = 3.05f * seg(t, 0, 0.2f);
        p.l_el = p.r_el = 0.05f;
        break;
    case A_REF_INCOMPLETE: {
        stand(p);
        float s = sinf(t * 16.0f);
        p.l_sh_r = p.r_sh_r = 1.45f;
        p.l_sh_p = p.r_sh_p = 1.0f + 0.6f * s;
        p.l_el = p.r_el = 0.1f;
        break;
    }
    case A_REF_FIRST_DOWN:
        stand(p);
        p.r_sh_r = 1.5f * seg(t, 0, 0.25f); p.r_el = 0.05f;
        p.r_sh_p = 0.2f;
        break;
    case A_REF_FLAG:
        stand(p);
        p.r_sh_p = 1.0f + 1.5f * seg(t, 0, 0.4f) - 0.8f * seg(t, 0.4f, 0.7f);
        p.r_el = 0.4f; p.torso_lean = 0.2f;
        break;
    case A_REF_PENALTY:
        stand(p);
        p.l_sh_r = p.r_sh_r = 1.4f; p.l_el = p.r_el = 1.8f * seg(t, 0, 0.3f);   // hands on hips-ish
        p.l_sh_p = p.r_sh_p = 0.6f;
        break;
    case A_REF_STOP_CLOCK: {
        stand(p);
        float s = sinf(t * 14.0f);
        p.l_sh_p = p.r_sh_p = 2.6f; p.l_sh_r = 0.5f + 0.5f * s; p.r_sh_r = 0.5f - 0.5f * s;
        p.l_el = p.r_el = 0.1f;
        break;
    }
    case A_REF_GAME_OVER:
        stand(p);
        p.l_sh_p = p.r_sh_p = 2.7f; p.l_sh_r = p.r_sh_r = -0.35f;
        p.l_el = p.r_el = 0.6f;
        break;
    default:
        stand(p);
        break;
    }
}
