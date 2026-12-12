// Football flight physics: ballistic passes and kicks, bounces of loose
// balls, trajectory solving and prediction. Units: yards, seconds.
#pragma once
#include "../common.h"

#define BALL_G 10.72f            // 9.81 m/s^2 in yd/s^2
#define BALL_DRAG 0.012f         // light linear drag per second (spiral)

enum BallState { BS_HELD, BS_SNAP, BS_PASS, BS_PITCH, BS_KICK, BS_LOOSE, BS_DEAD };

struct Ball {
    Vec3f p, v;
    float yaw, pitch, spin;      // render orientation
    uint8_t state;
    int8_t holder;               // field player index when held
    int8_t thrower;              // who released a pass / kick
    int8_t target;               // intended receiver
    float t;                     // time since release
    float flight_T;              // planned flight time
    Vec3f aim;                   // planned arrival point
    int bounces;
    bool touched_ground;
};

namespace ballphys {
// Integrates gravity / drag / ground bounces. Returns true when the ball hit
// the ground during this step.
bool step(Ball& b, float dt, Rng& rng);
// Launch velocity reaching `to` from `from` with a given horizontal speed.
// Returns the flight time.
float solve_launch(const Vec3f& from, const Vec3f& to, float hspeed, Vec3f& vel);
// Launch velocity for a given flight time.
void solve_launch_time(const Vec3f& from, const Vec3f& to, float T, Vec3f& vel);
// Position after t seconds of free flight (no bounce, drag ignored).
Vec3f predict(const Vec3f& p, const Vec3f& v, float t);
// Peak height of a trajectory.
float apex(const Vec3f& p, const Vec3f& v);
// Kick launch: speed (yd/s) and elevation (radians) in the direction `yaw`.
Vec3f kick_velocity(float speed, float elevation, float yaw);
// Distance a kick travels before landing (flat ground, from height z0).
float kick_range(float speed, float elevation, float z0);
}
