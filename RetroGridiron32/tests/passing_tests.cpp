// Passing model (gameplay/passing.cpp): pass types and their speed / range,
// accuracy from quarterback attributes and situation, the error distribution,
// ball placement, interceptions and deflections, and the overall completion
// rates those produce.
#include "test_common.h"
#include "common.h"
#include "gameplay/passing.h"

static PassContext qb(int acc, float dist) {
    PassContext c;
    c.thp = 85;
    c.sac = c.mac = c.dac = acc;
    c.tor = 75;
    c.pmo = 75;
    c.dist = dist;
    c.pressure = 0;
    c.qb_speed = 0;
    c.stamina = 1;
    c.type = PT_NORMAL;
    c.place = PP_NONE;
    c.set_feet = true;
    c.difficulty_scale = 1;
    return c;
}

static DefBallContext defender(float dist, float position) {
    DefBallContext d;
    d.cth = 60;
    d.cov = 80;
    d.jmp = 75;
    d.awr = 75;
    d.dist_to_ball = dist;
    d.position = position;
    d.user_play_ball = false;
    d.user_swat = false;
    return d;
}

// ------------------------------------------------------------ pass types
TEST(pass_types_have_distinct_speeds) {
    for (int thp = 50; thp <= 99; thp += 7) {
        float bullet = pass_hspeed(thp, PT_BULLET), normal = pass_hspeed(thp, PT_NORMAL);
        float touch = pass_hspeed(thp, PT_TOUCH), lob = pass_hspeed(thp, PT_LOB);
        CHECK(bullet > normal);
        CHECK(normal > touch);
        CHECK(touch > lob);
        CHECK(lob > 10.0f);
        CHECK(bullet < 30.0f);
    }
    // a stronger arm throws faster with every pass type
    for (int t = 0; t < PT_COUNT; t++) CHECK(pass_hspeed(95, t) > pass_hspeed(60, t));
}

TEST(arm_strength_sets_the_range) {
    CHECK(pass_max_range(99, PT_NORMAL) > pass_max_range(60, PT_NORMAL));
    CHECK_NEAR(pass_max_range(99, PT_NORMAL), 28 + 99 * 0.42f, 1e-3);   // about 70 yards
    CHECK(pass_max_range(60, PT_NORMAL) > 45);
    CHECK(pass_max_range(80, PT_BULLET) < pass_max_range(80, PT_NORMAL));
    CHECK(pass_max_range(80, PT_LOB) > pass_max_range(80, PT_NORMAL));
}

TEST(high_and_low_placement_heights) {
    CHECK(pass_target_height(PP_HIGH) > pass_target_height(PP_NONE));
    CHECK(pass_target_height(PP_NONE) > pass_target_height(PP_LOW));
    CHECK(pass_target_height(PP_LOW) > 0.3f);
    CHECK(pass_target_height(PP_HIGH) < 2.6f);
    CHECK_NEAR(pass_target_height(PP_LEAD_OUT), pass_target_height(PP_NONE), 1e-6);
}

TEST(lead_and_back_shoulder_offsets) {
    Vec3f out = pass_place_offset(PP_LEAD_OUT, 20), in = pass_place_offset(PP_LEAD_IN, 20);
    CHECK(out.y < 0 && in.y > 0);
    CHECK_NEAR(out.y, -in.y, 1e-6);
    CHECK(pass_place_offset(PP_LEAD_DEEP, 20).x > 0);
    CHECK(pass_place_offset(PP_BACK_SHOULDER, 20).x < 0);
    Vec3f none = pass_place_offset(PP_NONE, 20);
    CHECK(none.x == 0 && none.y == 0 && none.z == 0);
    // the lead grows with distance but stays within 0.6 .. 2 yards
    CHECK_NEAR(pass_place_offset(PP_LEAD_IN, 2).y, 0.6f, 1e-6);
    CHECK_NEAR(pass_place_offset(PP_LEAD_IN, 80).y, 2.0f, 1e-6);
    CHECK(pass_place_offset(PP_LEAD_IN, 25).y > pass_place_offset(PP_LEAD_IN, 12).y);
}

// -------------------------------------------------------------- accuracy
TEST(accuracy_blends_short_medium_and_deep) {
    PassContext c = qb(70, 5);
    c.sac = 90;
    c.mac = 70;
    c.dac = 50;
    c.dist = 5;
    CHECK_NEAR(pass_accuracy_attr(c), 90, 1e-4);
    c.dist = 18;
    CHECK_NEAR(pass_accuracy_attr(c), 70, 1e-4);
    c.dist = 40;
    CHECK_NEAR(pass_accuracy_attr(c), 50, 1e-4);
    c.dist = 12;
    CHECK_NEAR(pass_accuracy_attr(c), 80, 1e-4);
    // continuous across every boundary
    static const float edges[4] = {10, 14, 23, 28};
    for (int i = 0; i < 4; i++) {
        c.dist = edges[i] - 0.001f;
        float a = pass_accuracy_attr(c);
        c.dist = edges[i] + 0.001f;
        CHECK_NEAR(pass_accuracy_attr(c), a, 0.02f);
    }
}

TEST(error_grows_with_distance_and_shrinks_with_skill) {
    float prev = 0;
    for (int d = 5; d <= 60; d += 5) {
        float s = pass_error_sigma(qb(80, (float)d));
        CHECK(s > prev);
        prev = s;
    }
    for (int d = 5; d <= 50; d += 15) CHECK(pass_error_sigma(qb(95, (float)d)) < pass_error_sigma(qb(65, (float)d)));
    // an elite passer is accurate to within a yard on short throws
    CHECK(pass_error_sigma(qb(95, 8)) < 0.5f);
    CHECK(pass_error_sigma(qb(95, 45)) > 1.0f);
}

TEST(situation_affects_accuracy) {
    PassContext base = qb(80, 20);
    float s0 = pass_error_sigma(base);
    PassContext p = base;
    p.pressure = 1;
    CHECK(pass_error_sigma(p) > s0);
    PassContext calm = p;
    calm.pmo = 99;
    CHECK(pass_error_sigma(calm) < pass_error_sigma(p));   // poise under pressure
    PassContext run = base;
    run.qb_speed = 6;
    CHECK(pass_error_sigma(run) > s0);
    PassContext run_good = run;
    run_good.tor = 99;
    CHECK(pass_error_sigma(run_good) < pass_error_sigma(run));
    PassContext tired = base;
    tired.stamina = 0.4f;
    CHECK(pass_error_sigma(tired) > s0);
    PassContext feet = base;
    feet.set_feet = false;
    CHECK_NEAR(pass_error_sigma(feet), s0 * 1.3f, 1e-4);
    PassContext bullet = base, touch = base;
    bullet.type = PT_BULLET;
    touch.type = PT_TOUCH;
    CHECK(pass_error_sigma(bullet) > s0);
    CHECK(pass_error_sigma(touch) < s0);
    PassContext high = base;
    high.place = PP_HIGH;
    CHECK(pass_error_sigma(high) > s0);
    PassContext easy = base, hard = base;
    easy.difficulty_scale = 0.8f;
    hard.difficulty_scale = 1.12f;
    CHECK_NEAR(pass_error_sigma(easy), s0 * 0.8f, 1e-4);
    CHECK_NEAR(pass_error_sigma(hard), s0 * 1.12f, 1e-4);
    PassContext unset = base;
    unset.difficulty_scale = 0;   // missing scale is treated as 1
    CHECK_NEAR(pass_error_sigma(unset), s0, 1e-5);
}

TEST(error_distribution_matches_sigma) {
    PassContext c = qb(75, 25);
    float s = pass_error_sigma(c);
    Rng rng(2024);
    const int N = 40000;
    double sx = 0, sy = 0, sz = 0, sxx = 0, syy = 0, szz = 0;
    for (int i = 0; i < N; i++) {
        Vec3f e = pass_error(c, rng);
        sx += e.x;
        sy += e.y;
        sz += e.z;
        sxx += e.x * e.x;
        syy += e.y * e.y;
        szz += e.z * e.z;
    }
    CHECK_NEAR(sx / N, 0, s * 0.03f);
    CHECK_NEAR(sy / N, 0, s * 0.03f);
    CHECK_NEAR(sz / N, 0, s * 0.03f);
    // cross-track one sigma, along-track 1.2 sigma, height 0.3 sigma
    CHECK_NEAR(sqrt(syy / N), s, s * 0.04f);
    CHECK_NEAR(sqrt(sxx / N), s * 1.2f, s * 0.05f);
    CHECK_NEAR(sqrt(szz / N), s * 0.3f, s * 0.02f);
}

// --------------------------------------------- interceptions / deflections
TEST(interceptions_need_reach_and_position) {
    CHECK_NEAR(interception_probability(defender(3.0f, 1)), 0, 1e-6);
    float front = interception_probability(defender(0.3f, 1)), behind = interception_probability(defender(0.3f, 0));
    CHECK(front > behind);
    CHECK(front > 0.05f);
    CHECK(interception_probability(defender(0.2f, 1)) > interception_probability(defender(0.7f, 1)));
    DefBallContext hands = defender(0.3f, 1);
    hands.cth = 90;
    CHECK(interception_probability(hands) > front);
    DefBallContext play = defender(0.3f, 1);
    play.user_play_ball = true;
    CHECK(interception_probability(play) > front);
    DefBallContext swat = defender(0.3f, 1);
    swat.user_swat = true;
    CHECK(interception_probability(swat) < front);
    // playing the ball extends the reach
    DefBallContext far = defender(1.15f, 1);
    CHECK_NEAR(interception_probability(far), 0, 1e-6);
    far.user_play_ball = true;
    CHECK(interception_probability(far) > 0);
    // never a sure thing
    DefBallContext best = defender(0, 1);
    best.cth = best.cov = best.jmp = best.awr = 99;
    best.user_play_ball = true;
    CHECK(interception_probability(best) <= 0.6f);
}

TEST(deflections) {
    CHECK_NEAR(deflection_probability(defender(4, 1)), 0, 1e-6);
    float d = deflection_probability(defender(0.4f, 1));
    CHECK(d > 0.2f);
    DefBallContext swat = defender(0.4f, 1);
    swat.user_swat = true;
    CHECK(deflection_probability(swat) > d);
    CHECK(deflection_probability(defender(0.4f, 0)) < d);
    DefBallContext best = defender(0, 1);
    best.cov = 99;
    best.user_swat = true;
    CHECK(deflection_probability(best) <= 0.75f);
}

// ------------------------------------------------- whole-throw outcomes
// Monte-Carlo throw: does an accurate enough ball reach an open receiver's hands?
static float completion_rate(int acc, float dist, float pressure, float def_dist, int cth) {
    Rng rng(99);
    int caught = 0;
    const int N = 6000;
    for (int i = 0; i < N; i++) {
        PassContext c = qb(acc, dist);
        c.pressure = pressure;
        Vec3f e = pass_error(c, rng);
        CatchContext k;
        k.cth = cth;
        k.cit = k.spc = 75;
        k.jmp = 75;
        k.awr = 75;
        k.ball_err = sqrtf(e.x * e.x + e.y * e.y);
        k.ball_z = pass_target_height(PP_NONE) + e.z;
        k.ball_speed = pass_hspeed(85, PT_NORMAL);
        k.def_dist = def_dist;
        k.def_skill = 80;
        k.sideline = false;
        k.type = auto_catch_type(k.ball_z, k.ball_err, def_dist, def_dist > 3);
        k.big_hit = false;
        k.stamina = 1;
        if (rng.unit() < catch_probability(k)) caught++;
    }
    return caught / (float)N;
}

TEST(completion_rates_are_football_like) {
    float short_open = completion_rate(85, 8, 0, 5, 80);
    float medium_tight = completion_rate(80, 18, 0.3f, 1.0f, 80);
    float deep_covered = completion_rate(80, 42, 0.3f, 0.8f, 80);
    CHECK(short_open > 0.8f);
    CHECK(medium_tight < short_open);
    CHECK(deep_covered < medium_tight);
    CHECK(deep_covered < 0.45f);
    CHECK(deep_covered > 0.03f);
    // pressure and a poor passer both cost completions
    CHECK(completion_rate(85, 20, 1.0f, 3, 80) < completion_rate(85, 20, 0, 3, 80));
    CHECK(completion_rate(60, 20, 0, 3, 80) < completion_rate(95, 20, 0, 3, 80));
    if (short_open <= 0.8f || deep_covered >= 0.45f)
        printf("        short open %.2f  medium tight %.2f  deep covered %.2f\n", short_open, medium_tight, deep_covered);
}

RG_TEST_MAIN("passing_tests")
