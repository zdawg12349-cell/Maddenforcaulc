// Tackling (gameplay/tackling.cpp): tackle and broken-tackle odds, ball-
// carrier moves, momentum, gang tackles, hit-stick hits, fumbles and forward
// progress; plus tackling inside a simulated game.
#include "match_fixture.h"
#include "gameplay/tackling.h"

static TackleContext average() {
    TackleContext c;
    c.tak = 75;
    c.pow = 70;
    c.str_t = 75;
    c.awr_t = 70;
    c.mass_t = 1.08f;
    c.speed_t = 5;
    c.stamina_t = 1;
    c.type = TT_WRAP;
    c.bal = 75;
    c.trk = 70;
    c.elu = 75;
    c.juk = 75;
    c.spn = 75;
    c.str_c = 70;
    c.car = 80;
    c.agi = 80;
    c.mass_c = 0.98f;
    c.speed_c = 5;
    c.stamina_c = 1;
    c.move = MV_NONE;
    c.move_timing = 1;
    c.angle = 0;
    c.helpers = 0;
    c.difficulty_bias = 0;
    return c;
}

TEST(body_masses) {
    CHECK(body_mass(BT_OL) > body_mass(BT_DL));
    CHECK(body_mass(BT_DL) > body_mass(BT_LB));
    CHECK(body_mass(BT_LB) > body_mass(BT_RB));
    CHECK(body_mass(BT_RB) > body_mass(BT_WR));
    CHECK(body_mass(BT_WR) < body_mass(BT_TE));
    CHECK_NEAR(body_mass(BT_QB), 1.0f, 1e-6);
    CHECK_NEAR(body_mass(999), 1.0f, 1e-6);
}

TEST(tackle_odds_follow_the_ratings) {
    TackleContext c = average();
    float p = tackle_probability(c);
    CHECK(p > 0.6f && p < 0.95f);
    TackleContext sure = c, poor = c;
    sure.tak = 95;
    poor.tak = 45;
    CHECK(tackle_probability(sure) > p);
    CHECK(tackle_probability(poor) < p);
    TackleContext slippery = c;
    slippery.bal = slippery.elu = 97;
    CHECK(tackle_probability(slippery) < p);
    TackleContext gang = c;
    gang.helpers = 2;
    CHECK(tackle_probability(gang) > p);
    TackleContext behind = c;
    behind.angle = 1;
    CHECK(tackle_probability(behind) > p);
    TackleContext aware = c;
    aware.awr_t = 95;
    CHECK(tackle_probability(aware) > p);
    TackleContext hard = c;
    hard.difficulty_bias = 0.1f;
    CHECK_NEAR(tackle_probability(hard), rg_min(0.98f, p + 0.1f), 1e-5);
}

TEST(momentum_matters) {
    TackleContext c = average();
    float p = tackle_probability(c);
    TackleContext big = c;
    big.mass_t = 1.4f;
    big.speed_t = 8;
    CHECK(tackle_probability(big) > p);
    TackleContext freight = c;
    freight.mass_c = 1.3f;
    freight.speed_c = 8.5f;
    CHECK(tackle_probability(freight) < p);
}

TEST(tackle_types) {
    TackleContext wrap = average(), hit = average(), dive = average();
    hit.type = TT_HIT;
    dive.type = TT_DIVE;
    CHECK(tackle_probability(wrap) > tackle_probability(hit));
    CHECK(tackle_probability(hit) > tackle_probability(dive));
    // the hit stick causes far more fumbles
    CHECK(fumble_probability(hit) > fumble_probability(wrap) * 2.5f);
    CHECK(fumble_probability(dive) < fumble_probability(wrap));
}

TEST(stamina) {
    TackleContext c = average();
    float p = tackle_probability(c);
    TackleContext tired_t = c, tired_c = c;
    tired_t.stamina_t = 0.3f;
    tired_c.stamina_c = 0.3f;
    CHECK(tackle_probability(tired_t) < p);
    CHECK(tackle_probability(tired_c) > p);
    CHECK(fumble_probability(tired_c) > fumble_probability(c));
}

TEST(ball_carrier_moves) {
    TackleContext base = average();
    float p = tackle_probability(base);
    // juke: beats a head-on tackler with good timing, useless from behind or mistimed
    TackleContext juke = base;
    juke.move = MV_JUKE;
    CHECK(tackle_probability(juke) < p - 0.2f);
    TackleContext juke_late = juke;
    juke_late.move_timing = 0;
    CHECK_NEAR(tackle_probability(juke_late), p, 1e-5);
    TackleContext juke_behind = juke, base_behind = base;
    juke_behind.angle = base_behind.angle = 0.8f;
    CHECK_NEAR(tackle_probability(juke_behind), tackle_probability(base_behind), 1e-5);
    // spin
    TackleContext spin = base;
    spin.move = MV_SPIN;
    CHECK(tackle_probability(spin) < p);
    // stiff arm works best against a tackler from the side
    TackleContext stiff_side = base, stiff_front = base, side = base;
    stiff_side.move = stiff_front.move = MV_STIFF;
    stiff_side.angle = side.angle = 0.5f;
    stiff_side.trk = stiff_side.str_c = stiff_front.trk = stiff_front.str_c = 90;
    CHECK(tackle_probability(stiff_side) < tackle_probability(side));
    CHECK(tackle_probability(side) - tackle_probability(stiff_side) > p - tackle_probability(stiff_front));
    // truck: a power back runs through a head-on tackler but not one from behind
    TackleContext truck = base;
    truck.move = MV_TRUCK;
    truck.trk = 95;
    truck.mass_c = 1.15f;
    CHECK(tackle_probability(truck) < p);
    TackleContext truck_behind = truck, plain_behind = base;
    truck_behind.angle = plain_behind.angle = 0.7f;
    plain_behind.mass_c = 1.15f;
    CHECK(tackle_probability(truck_behind) > tackle_probability(plain_behind));
    // hurdle: beats a diving tackler, fails against a standing one
    TackleContext hurdle_dive = base, plain_dive = base, hurdle_wrap = base;
    hurdle_dive.move = hurdle_wrap.move = MV_HURDLE;
    hurdle_dive.type = plain_dive.type = TT_DIVE;
    CHECK(tackle_probability(hurdle_dive) < tackle_probability(plain_dive) - 0.3f);
    CHECK(tackle_probability(hurdle_wrap) > p);
    // protect the ball: easier to bring down, much harder to strip
    TackleContext protect = base;
    protect.move = MV_PROTECT;
    CHECK(tackle_probability(protect) > p);
    CHECK_NEAR(fumble_probability(protect), fumble_probability(base) * 0.3f, 1e-5);
    // giving yourself up
    TackleContext dive = base;
    dive.move = MV_DIVE;
    CHECK(tackle_probability(dive) > 0.97f);
}

TEST(fumble_odds) {
    TackleContext c = average();
    float f = fumble_probability(c);
    CHECK(f > 0.005f && f < 0.05f);
    TackleContext secure = c, loose = c;
    secure.car = 99;
    loose.car = 40;
    CHECK(fumble_probability(secure) < f);
    CHECK(fumble_probability(loose) > f);
    TackleContext power = c;
    power.pow = 99;
    CHECK(fumble_probability(power) > f);
    TackleContext crowd = c;
    crowd.helpers = 2;
    CHECK(fumble_probability(crowd) > f);
    // worst case stays bounded
    TackleContext worst = c;
    worst.car = 0;
    worst.pow = 99;
    worst.type = TT_HIT;
    worst.helpers = 3;
    worst.move = MV_SPIN;
    worst.stamina_c = 0;
    CHECK(fumble_probability(worst) <= 0.25f);
}

TEST(probabilities_stay_in_range) {
    Rng rng(5);
    for (int i = 0; i < 3000; i++) {
        TackleContext c = average();
        c.tak = rng.range(0, 99);
        c.bal = rng.range(0, 99);
        c.elu = rng.range(0, 99);
        c.trk = rng.range(0, 99);
        c.str_t = rng.range(0, 99);
        c.str_c = rng.range(0, 99);
        c.car = rng.range(0, 99);
        c.pow = rng.range(0, 99);
        c.type = rng.range(0, TT_COUNT - 1);
        c.move = rng.range(0, MV_COUNT - 1);
        c.angle = rng.unit();
        c.helpers = rng.range(0, 5);
        c.speed_t = rng.frange(0, 10);
        c.speed_c = rng.frange(0, 10);
        c.stamina_t = rng.unit();
        c.stamina_c = rng.unit();
        c.move_timing = rng.frange(-0.5f, 1.5f);
        float p = tackle_probability(c), f = fumble_probability(c);
        CHECK(p >= 0.05f && p <= 0.98f);
        CHECK(f >= 0 && f <= 0.25f);
    }
}

TEST(resolution_matches_the_odds) {
    TackleContext c = average();
    c.type = TT_HIT;
    c.speed_t = 7;
    float p = tackle_probability(c), f = fumble_probability(c);
    Rng rng(123);
    const int N = 30000;
    int tackled = 0, fumbles = 0, big = 0;
    for (int i = 0; i < N; i++) {
        TackleResult r = resolve_tackle(c, rng);
        if (r.tackled) tackled++;
        if (r.fumble) { fumbles++; CHECK(r.tackled); }
        if (r.big_hit) big++;
        CHECK(r.forward_progress >= -1.5f && r.forward_progress <= 2.5f);
        if (!r.tackled) CHECK(r.forward_progress == 0);
    }
    CHECK_NEAR(tackled / (float)N, p, 0.012f);
    CHECK_NEAR(fumbles / (float)tackled, f, 0.01f);
    CHECK(big > 0);
    // wrap-ups are never big hits
    TackleContext w = average();
    for (int i = 0; i < 2000; i++) CHECK(!resolve_tackle(w, rng).big_hit);
}

TEST(forward_progress) {
    // a big back with momentum falls forward, a small one gets driven back by a big hit
    TackleContext back = average();
    back.mass_c = 1.2f;
    back.speed_c = 7;
    back.mass_t = 0.9f;
    back.speed_t = 2;
    back.difficulty_bias = 0.5f;   // make sure he is tackled
    TackleContext small = average();
    small.mass_c = 0.85f;
    small.speed_c = 2;
    small.mass_t = 1.35f;
    small.speed_t = 8;
    small.type = TT_HIT;
    small.difficulty_bias = 0.5f;
    Rng rng(8);
    double fb = 0, fs = 0;
    int nb = 0, ns = 0;
    for (int i = 0; i < 4000; i++) {
        TackleResult a = resolve_tackle(back, rng), b = resolve_tackle(small, rng);
        if (a.tackled) { fb += a.forward_progress; nb++; }
        if (b.tackled) { fs += b.forward_progress; ns++; }
    }
    CHECK(nb > 3000 && ns > 3000);
    CHECK(fb / nb > 0.8);
    CHECK(fs / ns < 0.0);
}

TEST(resolution_is_deterministic) {
    TackleContext c = average();
    Rng a(42), b(42);
    for (int i = 0; i < 500; i++) {
        TackleResult x = resolve_tackle(c, a), y = resolve_tackle(c, b);
        CHECK(x.tackled == y.tackled && x.fumble == y.fumble && x.forward_progress == y.forward_progress);
    }
}

TEST(tackles_in_a_simulated_game) {
    static Match m;
    fixture::start_cpu_match(m, 9, 26, 120, 777);
    int steps = 0;
    while (!m.over() && steps < 30 * 60 * 60) {
        fixture::step(m);
        steps++;
    }
    CHECK(m.over());
    // both defenses made tackles, and the credited tacklers are on the defense
    int tackles[2] = {0, 0};
    for (int t = 0; t < 2; t++)
        for (int i = 0; i < m.stats.n[t]; i++) tackles[t] += m.stats.ps[t][i].tackles;
    CHECK(tackles[0] > 5);
    CHECK(tackles[1] > 5);
    // every rushing attempt and completed pass ended somewhere: yards add up
    for (int t = 0; t < 2; t++)
        CHECK_EQ(m.stats.t[t].pass_yds + m.stats.t[t].rush_yds, m.stats.t[t].total_yds);
}

RG_TEST_MAIN("tackling_tests")
