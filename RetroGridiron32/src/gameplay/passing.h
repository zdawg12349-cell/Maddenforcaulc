// Passing and receiving models: throw speed per pass type, accuracy error
// from quarterback attributes and situation, catch / interception /
// deflection probabilities. Pure functions (tests/passing_tests.cpp,
// tests/receiving_tests.cpp).
#pragma once
#include "../common.h"

enum PassType { PT_NORMAL, PT_BULLET, PT_LOB, PT_TOUCH, PT_COUNT };
enum PassPlace { PP_NONE, PP_HIGH, PP_LOW, PP_LEAD_OUT, PP_LEAD_IN, PP_LEAD_DEEP, PP_BACK_SHOULDER, PP_COUNT };
enum CatchType { CT_AUTO, CT_POSSESSION, CT_AGGRESSIVE, CT_RAC, CT_DIVE, CT_COUNT };

struct PassContext {
    int thp, sac, mac, dac, tor, pmo;  // quarterback attributes
    float dist;                         // throw distance (yards)
    float pressure;                     // 0..1 (nearest rusher closeness)
    float qb_speed;                     // yd/s while throwing
    float stamina;                      // 0..1
    int type;                           // PassType
    int place;                          // PassPlace
    bool set_feet;                      // planted (finished drop) when releasing
    float difficulty_scale;             // <1 easier, >1 harder
};

float pass_hspeed(int thp, int type);        // horizontal speed (yd/s)
float pass_max_range(int thp, int type);     // yards
float pass_target_height(int place);         // catch height (yards)
float pass_accuracy_attr(const PassContext& c);   // blended accuracy rating (0..99)
float pass_error_sigma(const PassContext& c);     // one-sigma miss distance (yards)
// along-track (x) and cross-track (y) error, plus height error (z)
Vec3f pass_error(const PassContext& c, Rng& rng);
// placement offset relative to the throw direction (along, cross, height)
Vec3f pass_place_offset(int place, float dist);

struct CatchContext {
    int cth, cit, spc, jmp, awr;        // receiver
    float ball_err;                     // horizontal distance ball <-> receiver catch point
    float ball_z;                       // ball height at the catch point
    float ball_speed;
    float def_dist;                     // nearest defender to the ball (yards)
    int def_skill;                      // that defender's coverage rating
    bool sideline;                      // toe-tap catch near the boundary
    int type;                           // CatchType (resolved, not CT_AUTO)
    bool big_hit;                       // a hit arrives with the ball
    float stamina;
};
float catch_reach(const CatchContext& c);    // horizontal reach for this catch type
float catch_probability(const CatchContext& c);
int auto_catch_type(float ball_z, float ball_err, float def_dist, bool open_field);

struct DefBallContext {
    int cth, cov, jmp, awr;             // defender hands, coverage skill, jumping, awareness
    float dist_to_ball;                 // at arrival
    float position;                     // 1 = in front of the receiver, 0 = trailing
    bool user_play_ball;                // user pressed intercept / swat
    bool user_swat;
};
float interception_probability(const DefBallContext& d);
float deflection_probability(const DefBallContext& d);
