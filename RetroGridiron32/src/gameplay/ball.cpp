#include "ball.h"

namespace ballphys {

bool step(Ball& b, float dt, Rng& rng) {
    if (b.state == BS_HELD || b.state == BS_DEAD) return false;
    b.t += dt;
    bool hit = false;
    float drag = 1.0f - BALL_DRAG * dt;
    b.v.x *= drag;
    b.v.y *= drag;
    // exact for constant gravity at any step size, so a pass arrives at the
    // height solve_launch aimed for even at the 30 Hz simulation rate
    b.p.x += b.v.x * dt;
    b.p.y += b.v.y * dt;
    b.p.z += b.v.z * dt - 0.5f * BALL_G * dt * dt;
    b.v.z -= BALL_G * dt;
    if (b.p.z <= 0.12f && b.v.z < 0) {
        hit = true;
        b.p.z = 0.12f;
        b.touched_ground = true;
        b.bounces++;
        // a prolate spheroid bounces unpredictably: random deflection and
        // energy loss; low-speed balls roll and stop
        float hs = sqrtf(b.v.x * b.v.x + b.v.y * b.v.y);
        float ang = atan2f(b.v.y, b.v.x) + rng.frange(-0.7f, 0.7f);
        float keep = rng.frange(0.35f, 0.7f);
        hs *= keep;
        b.v.x = cosf(ang) * hs;
        b.v.y = sinf(ang) * hs;
        b.v.z = -b.v.z * rng.frange(0.2f, 0.5f);
        if (b.v.z < 0.6f) b.v.z = 0;
        if (hs < 0.4f && b.v.z == 0) { b.v.x = b.v.y = 0; }
    }
    if (b.p.z <= 0.12f && b.v.z == 0) {
        // rolling friction
        float f = 1.0f - 2.2f * dt;
        if (f < 0) f = 0;
        b.v.x *= f;
        b.v.y *= f;
    }
    // orientation for rendering
    float hs2 = b.v.x * b.v.x + b.v.y * b.v.y;
    if (b.state == BS_PASS) {
        b.yaw = atan2f(b.v.y, b.v.x);
        b.pitch = atan2f(b.v.z, sqrtf(hs2 > 1e-6f ? hs2 : 1e-6f));
        b.spin += dt * 30.0f;
    } else if (b.state == BS_KICK || b.state == BS_LOOSE) {
        if (b.p.z > 0.2f || hs2 > 0.5f) b.pitch += dt * (b.state == BS_KICK ? 9.0f : 6.0f);
        else b.pitch *= 0.9f;
        b.spin += dt * 4.0f;
    }
    return hit;
}

void solve_launch_time(const Vec3f& from, const Vec3f& to, float T, Vec3f& vel) {
    if (T < 0.05f) T = 0.05f;
    vel.x = (to.x - from.x) / T;
    vel.y = (to.y - from.y) / T;
    vel.z = (to.z - from.z + 0.5f * BALL_G * T * T) / T;
    // compensate the light drag so the ball still arrives at the target
    float comp = 1.0f + BALL_DRAG * T * 0.5f;
    vel.x *= comp;
    vel.y *= comp;
}

float solve_launch(const Vec3f& from, const Vec3f& to, float hspeed, Vec3f& vel) {
    float dx = to.x - from.x, dy = to.y - from.y;
    float d = sqrtf(dx * dx + dy * dy);
    float T = d / (hspeed > 1.0f ? hspeed : 1.0f);
    solve_launch_time(from, to, T, vel);
    return T;
}

Vec3f predict(const Vec3f& p, const Vec3f& v, float t) {
    return Vec3f(p.x + v.x * t, p.y + v.y * t, p.z + v.z * t - 0.5f * BALL_G * t * t);
}

float apex(const Vec3f& p, const Vec3f& v) {
    if (v.z <= 0) return p.z;
    return p.z + v.z * v.z / (2.0f * BALL_G);
}

Vec3f kick_velocity(float speed, float elev, float yaw) {
    float h = cosf(elev) * speed;
    return Vec3f(cosf(yaw) * h, sinf(yaw) * h, sinf(elev) * speed);
}

float kick_range(float speed, float elev, float z0) {
    float vz = sinf(elev) * speed, vh = cosf(elev) * speed;
    float T = (vz + sqrtf(vz * vz + 2.0f * BALL_G * z0)) / BALL_G;
    return vh * T;
}

}  // namespace ballphys
