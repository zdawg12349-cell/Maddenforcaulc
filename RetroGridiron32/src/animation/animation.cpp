#include "animation.h"

void pose_zero(Pose& p) { memset(&p, 0, sizeof(p)); }

void pose_lerp(Pose& out, const Pose& a, const Pose& b, float t) {
    const float* pa = &a.root_z;
    const float* pb = &b.root_z;
    float* po = &out.root_z;
    for (int i = 0; i < POSE_FLOATS; i++) po[i] = pa[i] + (pb[i] - pa[i]) * t;
}

void pose_approach(Pose& cur, const Pose& target, float k) {
    float* pc = &cur.root_z;
    const float* pt = &target.root_z;
    for (int i = 0; i < POSE_FLOATS; i++) pc[i] += (pt[i] - pc[i]) * k;
}

struct AnimInfo { const char* name; float dur; bool loop; };
static const AnimInfo kInfo[A_COUNT] = {
    {"IDLE", 1, true}, {"LOCOMOTION", 1, true}, {"BACKPEDAL", 1, true}, {"SHUFFLE", 1, true},
    {"STANCE 3PT", 1, true}, {"STANCE 2PT", 1, true}, {"QB UNDER CENTER", 1, true}, {"QB SHOTGUN", 1, true},
    {"DB STANCE", 1, true}, {"LB STANCE", 1, true}, {"KICKER READY", 1, true},
    {"PASS BLOCK", 1, true}, {"RUN BLOCK", 1, true}, {"ENGAGED", 1, true}, {"PASS RUSH", 1, true},
    {"LOOK BACK", 1, true}, {"CARRY", 1, true}, {"PROTECT BALL", 1, true}, {"COVERAGE", 1, true},
    {"SNAP", 0.35f, false}, {"DROPBACK", 0.6f, false}, {"THROW", 0.42f, false}, {"BULLET THROW", 0.32f, false},
    {"LOB THROW", 0.55f, false}, {"THROW ON RUN", 0.4f, false}, {"PUMP FAKE", 0.4f, false}, {"THROW AWAY", 0.45f, false},
    {"HANDOFF", 0.45f, false}, {"TAKE HANDOFF", 0.45f, false},
    {"CATCH", 0.4f, false}, {"JUMP CATCH", 0.7f, false}, {"DIVING CATCH", 0.9f, false}, {"LOW CATCH", 0.45f, false},
    {"SIDELINE CATCH", 0.6f, false},
    {"JUKE LEFT", 0.38f, false}, {"JUKE RIGHT", 0.38f, false}, {"SPIN", 0.5f, false}, {"STIFF ARM L", 0.5f, false},
    {"STIFF ARM R", 0.5f, false}, {"TRUCK", 0.45f, false}, {"HURDLE", 0.6f, false}, {"DIVE", 0.8f, false},
    {"WRAP TACKLE", 0.6f, false}, {"BIG HIT", 0.5f, false}, {"DIVING TACKLE", 0.75f, false}, {"LOW TACKLE", 0.6f, false},
    {"BLOCK SHED", 0.35f, false}, {"PASS SWAT", 0.45f, false}, {"INT JUMP", 0.65f, false},
    {"FALL FORWARD", 0.6f, false}, {"FALL BACK", 0.6f, false}, {"FALL LEFT", 0.6f, false}, {"FALL RIGHT", 0.6f, false},
    {"STUMBLE", 0.45f, false}, {"DOWN FWD", 1, true}, {"DOWN BACK", 1, true}, {"GET UP", 0.8f, false},
    {"SACKED", 0.7f, false}, {"RECOVER FUMBLE", 0.6f, false},
    {"FIELD GOAL KICK", 0.8f, false}, {"PUNT", 0.9f, false}, {"KICKOFF", 0.9f, false},
    {"CELEBRATE", 1.6f, false}, {"SPIKE", 1.2f, false}, {"DANCE", 1.8f, false}, {"FLEX", 1.4f, false}, {"DEJECTED", 1.5f, false},
    {"REF WATCH", 1, true}, {"REF TOUCHDOWN", 1.6f, false}, {"REF INCOMPLETE", 1.4f, false}, {"REF FIRST DOWN", 1.2f, false},
    {"REF FLAG", 0.6f, false}, {"REF PENALTY", 1.4f, false}, {"REF STOP CLOCK", 1.4f, false}, {"REF GAME OVER", 2.0f, false},
};

bool anim_is_loop(AnimId a) { return kInfo[a].loop; }
float anim_duration(AnimId a) { return kInfo[a].dur; }
const char* anim_name(AnimId a) { return kInfo[a].name; }
