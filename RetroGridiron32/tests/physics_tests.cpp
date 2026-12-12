// Ball flight physics (gameplay/ball.cpp) and the movement physics of players
// in a running match: trajectories, kick ranges, bounces, speed limits and
// spatial sanity over a whole simulated game.
#include "match_fixture.h"
#include "gameplay/ball.h"

static Ball flying(const Vec3f& p, const Vec3f& v, int state = BS_PASS) {
    Ball b;
    memset((void*)&b, 0, sizeof b);
    b.p = p;
    b.v = v;
    b.state = (uint8_t)state;
    return b;
}

static float hdist(const Vec3f& a, const Vec3f& b) {
    float dx = a.x - b.x, dy = a.y - b.y;
    return sqrtf(dx * dx + dy * dy);
}

// --------------------------------------------------------------- flight
TEST(passes_arrive_where_they_were_aimed) {
    static const float targets[][4] = {
        // to.x, to.y, to.z, horizontal speed
        {10, 0, 1.3f, 20}, {25, 8, 1.3f, 21}, {40, -12, 2.35f, 17}, {55, 3, 0.55f, 15}, {6, -3, 1.3f, 26},
    };
    Rng rng(3);
    for (int i = 0; i < 5; i++) {
        Vec3f from(0, 0, 2.0f), to(targets[i][0], targets[i][1], targets[i][2]);
        Vec3f vel;
        float T = ballphys::solve_launch(from, to, targets[i][3], vel);
        float d = sqrtf(to.x * to.x + to.y * to.y);
        CHECK_NEAR(T, d / targets[i][3], 1e-4);
        // integrate at the game's 30 Hz step (step size adjusted to land on T exactly)
        int n = (int)(T / SIM_DT + 0.5f);
        if (n < 1) n = 1;
        float dt = T / n;
        Ball b = flying(from, vel);
        for (int k = 0; k < n; k++) ballphys::step(b, dt, rng);
        CHECK(hdist(b.p, to) < 0.05f);
        CHECK_NEAR(b.p.z, to.z, 0.02f);
        CHECK(!b.touched_ground);
    }
}

TEST(height_is_exact_at_any_step_size) {
    Rng rng(1);
    Vec3f p0(0, 0, 1.8f), v0(12, 0, 9.0f);
    static const float steps[3] = {1.0f / 15, 1.0f / 30, 1.0f / 120};
    for (int s = 0; s < 3; s++) {
        Ball b = flying(p0, v0);
        int n = (int)(1.2f / steps[s] + 0.5f);
        for (int k = 0; k < n; k++) ballphys::step(b, steps[s], rng);
        Vec3f exact = ballphys::predict(p0, v0, n * steps[s]);
        CHECK_NEAR(b.p.z, exact.z, 1e-3);
        CHECK_NEAR(b.v.z, v0.z - BALL_G * n * steps[s], 1e-3);
    }
}

TEST(drag_slows_the_ball_slightly) {
    Rng rng(1);
    Ball b = flying(Vec3f(0, 0, 30), Vec3f(20, 0, 0));
    for (int k = 0; k < 30; k++) ballphys::step(b, SIM_DT, rng);
    float expected = 20.0f * powf(1.0f - BALL_DRAG * SIM_DT, 30);
    CHECK_NEAR(b.v.x, expected, 1e-3);
    CHECK(b.v.x < 20.0f && b.v.x > 19.5f);
}

TEST(apex_and_prediction) {
    Vec3f p(0, 0, 2), v(5, 0, 10.72f);
    // vz^2 / 2g = 10.72 / 2
    CHECK_NEAR(ballphys::apex(p, v), 2 + 10.72f / 2, 1e-3);
    CHECK_NEAR(ballphys::apex(p, Vec3f(5, 0, -3)), 2, 1e-6);
    Vec3f top = ballphys::predict(p, v, 1.0f);   // at t = vz/g the ball is at its peak
    CHECK_NEAR(top.z, ballphys::apex(p, v), 1e-3);
    CHECK_NEAR(top.x, 5, 1e-5);
}

TEST(launch_for_a_given_flight_time) {
    Vec3f from(10, 20, 1.0f), to(14, 27, 1.0f), vel;
    ballphys::solve_launch_time(from, to, 0.5f, vel);
    // the drag-free prediction overshoots by exactly the drag compensation ...
    Vec3f at = ballphys::predict(from, vel, 0.5f);
    CHECK(hdist(at, to) < hdist(from, to) * (BALL_DRAG * 0.5f * 0.5f) + 1e-3);
    CHECK_NEAR(at.z, to.z, 1e-3);
    // ... and the real flight, with drag, arrives on target
    Rng rng(5);
    Ball b = flying(from, vel, BS_PITCH);
    for (int k = 0; k < 15; k++) ballphys::step(b, 0.5f / 15, rng);
    CHECK(hdist(b.p, to) < 0.005f);
    CHECK_NEAR(b.p.z, to.z, 1e-3);
    // degenerate flight times are clamped rather than dividing by zero
    ballphys::solve_launch_time(from, to, 0.0f, vel);
    CHECK(vel.x == vel.x && fabsf(vel.x) < 1000);
}

// ---------------------------------------------------------------- kicks
TEST(kick_velocity_has_the_requested_speed_and_angles) {
    for (int i = 0; i < 8; i++) {
        float speed = 18.0f + i * 3, elev = 0.3f + i * 0.08f, yaw = -1.0f + i * 0.3f;
        Vec3f v = ballphys::kick_velocity(speed, elev, yaw);
        CHECK_NEAR(sqrtf(v.x * v.x + v.y * v.y + v.z * v.z), speed, 1e-3);
        CHECK_NEAR(atan2f(v.z, sqrtf(v.x * v.x + v.y * v.y)), elev, 1e-4);
        CHECK_NEAR(atan2f(v.y, v.x), yaw, 1e-4);
    }
}

TEST(kick_range_follows_projectile_motion) {
    // on flat ground 45 degrees goes furthest and complementary angles tie
    float r45 = ballphys::kick_range(25, RG_PI / 4, 0);
    CHECK_NEAR(r45, 25.0f * 25.0f / BALL_G, 1e-2);
    CHECK(r45 > ballphys::kick_range(25, RG_PI / 6, 0));
    CHECK(r45 > ballphys::kick_range(25, RG_PI / 3, 0));
    CHECK_NEAR(ballphys::kick_range(25, RG_PI / 6, 0), ballphys::kick_range(25, RG_PI / 3, 0), 1e-2);
    // range grows with the square of the speed
    CHECK_NEAR(ballphys::kick_range(30, 0.6f, 0) / ballphys::kick_range(15, 0.6f, 0), 4.0f, 1e-3);
    // starting higher travels further
    CHECK(ballphys::kick_range(25, 0.5f, 1.0f) > ballphys::kick_range(25, 0.5f, 0));
    // a strong field-goal kick carries 50+ yards
    CHECK(ballphys::kick_range(26, 0.72f, 0.1f) > 55);
}

TEST(simulated_kicks_land_near_the_predicted_range) {
    Rng rng(9);
    float speed = 26, elev = 0.72f;
    Ball b = flying(Vec3f(0, 0, 0.15f), ballphys::kick_velocity(speed, elev, 0), BS_KICK);
    for (int k = 0; k < 400 && !b.touched_ground; k++) ballphys::step(b, SIM_DT, rng);
    CHECK(b.touched_ground);
    float predicted = ballphys::kick_range(speed, elev, 0.15f);
    // light drag shortens it by a couple of percent at most; the 30 Hz step adds < 1 yard
    CHECK(b.p.x <= predicted + 1.0f);
    CHECK(b.p.x > predicted * 0.96f - 1.0f);
}

// -------------------------------------------------------------- bounces
TEST(loose_balls_bounce_lose_energy_and_stop) {
    for (uint32_t seed = 1; seed <= 20; seed++) {
        Rng rng(seed);
        Ball b = flying(Vec3f(50, 20, 1.5f), Vec3f(9, 2, -4), BS_LOOSE);
        float prev_h = 1e9f;
        bool first_hit = true;
        for (int k = 0; k < 30 * 8; k++) {
            float before = sqrtf(b.v.x * b.v.x + b.v.y * b.v.y);
            bool hit = ballphys::step(b, SIM_DT, rng);
            CHECK(b.p.z >= 0.12f - 1e-4);
            if (hit) {
                float after = sqrtf(b.v.x * b.v.x + b.v.y * b.v.y);
                CHECK(after <= before * 0.7f + 1e-3);   // every impact loses speed
                if (first_hit) { CHECK(b.bounces == 1); first_hit = false; }
            }
            float h = sqrtf(b.v.x * b.v.x + b.v.y * b.v.y);
            CHECK(h <= prev_h + 1e-3 || k == 0);
            prev_h = h;
        }
        CHECK(b.touched_ground);
        CHECK(b.bounces >= 1);
        CHECK(sqrtf(b.v.x * b.v.x + b.v.y * b.v.y) < 0.05f);   // at rest after 8 seconds
        CHECK_NEAR(b.v.z, -BALL_G * SIM_DT, 0.5f);
    }
}

TEST(bounces_are_deterministic_for_a_seed) {
    Rng r1(77), r2(77);
    Ball a = flying(Vec3f(0, 0, 0.5f), Vec3f(8, 3, -2), BS_LOOSE), b = a;
    for (int k = 0; k < 90; k++) {
        ballphys::step(a, SIM_DT, r1);
        ballphys::step(b, SIM_DT, r2);
    }
    CHECK(a.p.x == b.p.x && a.p.y == b.p.y && a.p.z == b.p.z);
    CHECK_EQ(a.bounces, b.bounces);
}

TEST(held_and_dead_balls_do_not_move) {
    Rng rng(1);
    Ball h = flying(Vec3f(3, 4, 1), Vec3f(10, 0, 5), BS_HELD);
    Ball d = flying(Vec3f(3, 4, 1), Vec3f(10, 0, 5), BS_DEAD);
    CHECK(!ballphys::step(h, SIM_DT, rng));
    CHECK(!ballphys::step(d, SIM_DT, rng));
    CHECK(h.p.x == 3 && h.p.z == 1);
    CHECK(d.p.x == 3 && d.p.z == 1);
}

// ---------------------------------------------- player movement in a match
TEST(players_obey_speed_limits_and_stay_on_the_field) {
    static Match m;
    fixture::start_cpu_match(m, 4, 21, 60, 4242);
    int steps = 0, live = 0, over_speed = 0, nan = 0, out = 0, ball_under = 0;
    float max_ratio = 0;
    while (!m.over() && steps < 30 * 60 * 40) {
        fixture::step(m);
        steps++;
        if (m.ball.p.z < 0.0f) ball_under++;
        for (int i = 0; i < NFP; i++) {
            const FieldPlayer& f = m.fp[i];
            if (!(f.p.x == f.p.x) || !(f.p.y == f.p.y) || !(f.v.x == f.v.x)) nan++;
            if (f.p.x < -40 || f.p.x > 140 || f.p.y < -40 || f.p.y > FIELD_W + 40) out++;
            if (m.phase != MP_LIVE || f.st != S_NORMAL || f.pid < 0) continue;
            live++;
            float ratio = f.v.len() / f.top;
            if (ratio > max_ratio) max_ratio = ratio;
            if (ratio > 1.15f) over_speed++;
        }
    }
    CHECK(m.over());
    CHECK(live > 1000);
    CHECK_EQ(nan, 0);
    CHECK_EQ(out, 0);
    CHECK_EQ(ball_under, 0);
    // momentum from a juke may carry a player just past his top speed for a moment
    CHECK(over_speed * 200 < live);
    if (max_ratio > 1.6f) printf("        max speed ratio %.2f\n", max_ratio);
    CHECK(max_ratio < 1.6f);
}

TEST(speed_ratings_map_to_realistic_top_speeds) {
    static Match m;
    fixture::start_cpu_match(m, 0, 1, 60, 1);
    // top speed in yards per second: 3.6 + 0.062 * SPD (an elite 99 runs ~20 mph)
    float lo = 1e9f, hi = 0;
    for (int i = 0; i < NFP; i++) {
        const FieldPlayer& f = m.fp[i];
        if (f.pid < 0) continue;
        CHECK_NEAR(f.top, 3.6f + f.P->a[AT_SPD] * 0.062f, 1e-3);
        if (f.top < lo) lo = f.top;
        if (f.top > hi) hi = f.top;
    }
    CHECK(lo > 5.0f);
    CHECK(hi < 10.0f);
}

// --------------------------------------------------------------- timing
// The calculator clock: the SP804 timer counts at 32768 Hz and the main loop
// turns ticks into microseconds; the 1 Hz RTC is the fallback.
TEST(timer_ticks_convert_exactly_without_overflow) {
    uint32_t frac = 0;
    CHECK_EQ(plat::ticks32k_to_us(32768, &frac), 1000000);
    CHECK_EQ(frac, 0);
    // one tick at a time loses nothing to rounding
    uint32_t total = 0;
    for (int i = 0; i < 32768; i++) total += plat::ticks32k_to_us(1, &frac);
    CHECK_EQ(total, 1000000);
    CHECK_EQ(frac, 0);
    // a 30-minute gap (e.g. a long blocking operation) does not wrap
    CHECK_EQ(plat::ticks32k_to_us(30u * 60u * 32768u, &frac), 1800000000);
    // arbitrary splits add up to the same time as one big step
    Rng rng(41);
    uint32_t ticks = 0, sum = 0;
    frac = 0;
    for (int i = 0; i < 5000; i++) {
        uint32_t t = (uint32_t)rng.range(0, 3000);
        ticks += t;
        sum += plat::ticks32k_to_us(t, &frac);
    }
    uint32_t frac2 = 0;
    CHECK_EQ(sum, plat::ticks32k_to_us(ticks, &frac2));
    CHECK_EQ(frac, frac2);
}

TEST(frame_clock_with_precise_timer_reports_real_frame_times) {
    plat::FrameClock c;
    c.step(5000000, true);
    CHECK_NEAR(c.step(5033333, true), 0.033333, 1e-6);
    CHECK_NEAR(c.step(5133333, true), 0.1, 1e-6);
    CHECK_NEAR(c.step(5133333, true), 0.0, 1e-9);
    CHECK_NEAR(c.step(5133333 + 2000000, true), 2.0, 1e-6);   // unclamped: the loop clamps for the sim
}

TEST(frame_clock_averages_the_one_hertz_fallback) {
    // 25 frames per second, but the clock only moves once per second
    plat::FrameClock c;
    uint32_t now = 7000000;
    c.step(now, false);
    float first = c.step(now, false);
    CHECK(first > 0.001f && first <= 0.25f);                // a sane guess before the first tick
    double sim_time = 0;
    for (int sec = 0; sec < 6; sec++) {
        for (int f = 0; f < 25; f++) {
            if (f == 24) now += 1000000;                      // the RTC ticks during this frame
            float dt = c.step(now, false);
            CHECK(dt > 0.001f && dt < 0.25f);                 // never 0 and never a 1-second jump
            if (sec >= 2) sim_time += dt;
        }
    }
    // the average lags one second; once settled every frame gets 1/25 s,
    // so 4 s of frames = 4 s of game time
    CHECK_NEAR(sim_time, 4.0, 1e-3);
    CHECK_NEAR(c.avg_s, 0.04, 1e-4);
    // slowing to 10 frames per second is picked up at the next tick
    for (int f = 0; f < 10; f++) {
        if (f == 9) now += 1000000;
        c.step(now, false);
    }
    CHECK_NEAR(c.avg_s, 0.1, 1e-4);
}

RG_TEST_MAIN("physics_tests")
