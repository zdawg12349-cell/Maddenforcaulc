// Tackle resolution: tackle vs. broken tackle, ball-carrier moves, momentum,
// gang tackles, forward progress, stumbles and fumbles. Pure functions
// (tests/tackling_tests.cpp).
#pragma once
#include "../common.h"

enum CarrierMove { MV_NONE, MV_JUKE, MV_SPIN, MV_STIFF, MV_TRUCK, MV_HURDLE, MV_PROTECT, MV_DIVE, MV_COUNT };
enum TackleType { TT_WRAP, TT_HIT, TT_DIVE, TT_COUNT };

struct TackleContext {
    // tackler
    int tak, pow, str_t, awr_t;
    float mass_t;               // relative body mass (1.0 = average)
    float speed_t;              // closing speed (yd/s)
    float stamina_t;
    int type;                   // TackleType
    // carrier
    int bal, trk, elu, juk, spn, str_c, car, agi;
    float mass_c;
    float speed_c;              // yd/s
    float stamina_c;
    int move;                   // CarrierMove in progress
    float move_timing;          // 0..1 quality of the move timing (1 = perfect)
    // geometry
    float angle;                // 0 head-on .. 1 from behind
    int helpers;                // other defenders already in contact
    float difficulty_bias;      // + favours the defense (CPU carrier on hard etc.)
};

struct TackleResult {
    bool tackled;
    bool fumble;
    bool big_hit;
    bool tackler_falls;         // missed / trucked / juked tackler goes down
    bool carrier_stumbles;
    float forward_progress;     // yards the carrier falls forward (negative = driven back)
};

float tackle_probability(const TackleContext& c);
float fumble_probability(const TackleContext& c);
TackleResult resolve_tackle(const TackleContext& c, Rng& rng);
float body_mass(int body_type);   // BodyType -> relative mass
