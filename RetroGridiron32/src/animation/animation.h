// Skeletal pose representation and blending.
// A pose is a set of joint angles (radians) for an 11-bone skeleton:
// pelvis, torso, head, L/R upper arm, L/R forearm, L/R thigh, L/R shin.
#pragma once
#include "../common.h"

struct Pose {
    float root_z;       // extra height of the pelvis (jumps, crouch, lying)
    float root_pitch;   // whole-body pitch about the hips (+ = falls backward)
    float root_roll;    // whole-body roll (falling sideways)
    float root_yaw;     // extra visual yaw (spin moves)
    float torso_lean, torso_twist, torso_side;
    float head_pitch, head_yaw;
    float l_sh_p, l_sh_r, l_el;
    float r_sh_p, r_sh_r, r_el;
    float l_hip_p, l_hip_r, l_knee;
    float r_hip_p, r_hip_r, r_knee;
};
#define POSE_FLOATS ((int)(sizeof(Pose) / sizeof(float)))

void pose_zero(Pose& p);
void pose_lerp(Pose& out, const Pose& a, const Pose& b, float t);
void pose_approach(Pose& cur, const Pose& target, float k);   // cur += (target-cur)*k
static inline float smooth01(float t) { t = rg_clamp(t, 0.0f, 1.0f); return t * t * (3 - 2 * t); }

enum AnimId {
    // looping / procedural
    A_IDLE, A_LOCOMOTION, A_BACKPEDAL, A_SHUFFLE,
    A_STANCE_3PT, A_STANCE_2PT, A_STANCE_QB_UC, A_STANCE_QB_GUN, A_STANCE_DB, A_STANCE_LB, A_STANCE_K,
    A_BLOCK_PASS, A_BLOCK_RUN, A_ENGAGED_DEF, A_PASS_RUSH,
    A_LOOK_BACK, A_CARRY, A_PROTECT, A_COVER,
    // one-shot actions (t = 0..1)
    A_SNAP, A_DROPBACK, A_THROW, A_THROW_BULLET, A_THROW_LOB, A_THROW_RUN, A_PUMP, A_THROWAWAY,
    A_HANDOFF_GIVE, A_HANDOFF_TAKE,
    A_CATCH_HANDS, A_CATCH_HIGH, A_CATCH_DIVE, A_CATCH_LOW, A_CATCH_SIDELINE,
    A_JUKE_L, A_JUKE_R, A_SPIN, A_STIFF_L, A_STIFF_R, A_TRUCK, A_HURDLE, A_DIVE,
    A_TACKLE_WRAP, A_TACKLE_HIT, A_TACKLE_DIVE, A_TACKLE_LOW, A_SHED, A_SWAT, A_INT_JUMP,
    A_FALL_FWD, A_FALL_BACK, A_FALL_SIDE_L, A_FALL_SIDE_R, A_STUMBLE, A_DOWN_FWD, A_DOWN_BACK, A_GETUP,
    A_SACKED, A_RECOVER_FUMBLE,
    A_KICK, A_PUNT, A_KICKOFF,
    A_CELEBRATE_ARMS, A_CELEBRATE_SPIKE, A_CELEBRATE_DANCE, A_CELEBRATE_FLEX, A_DEJECTED,
    // referee signals
    A_REF_WATCH, A_REF_TD, A_REF_INCOMPLETE, A_REF_FIRST_DOWN, A_REF_FLAG, A_REF_PENALTY,
    A_REF_STOP_CLOCK, A_REF_GAME_OVER,
    A_COUNT
};

bool anim_is_loop(AnimId a);
float anim_duration(AnimId a);           // seconds for one-shots
const char* anim_name(AnimId a);

struct AnimParams {
    float t;            // 0..1 normalized time (one-shots)
    float phase;        // locomotion cycle phase (radians)
    float speed;        // yards/sec
    float lateral;      // -1..1 sideways component for shuffles
    float vary;         // 0..1 per-player variation
    bool carrying;      // ball tucked in right arm
};

// Compute the target pose for an animation.
void anim_eval(AnimId a, const AnimParams& prm, Pose& out);
