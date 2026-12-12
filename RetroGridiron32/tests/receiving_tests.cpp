// Receiving: the catch model (reach, catch types, contested catches) and the
// receiver-button passing scheme in a real match: icons 1-5 are assigned to
// the eligible receivers and pressing a number throws to exactly that
// receiver, with every pass type and placement modifier.
#include "match_fixture.h"
#include "gameplay/passing.h"

static CatchContext open_catch() {
    CatchContext c;
    c.cth = 80;
    c.cit = 75;
    c.spc = 75;
    c.jmp = 75;
    c.awr = 75;
    c.ball_err = 0.2f;
    c.ball_z = 1.3f;
    c.ball_speed = 19;
    c.def_dist = 6;
    c.def_skill = 80;
    c.sideline = false;
    c.type = CT_POSSESSION;
    c.big_hit = false;
    c.stamina = 1;
    return c;
}

// ------------------------------------------------------------ catch model
TEST(catch_reach_by_type_and_height) {
    CatchContext c = open_catch();
    c.type = CT_POSSESSION;
    float normal = catch_reach(c);
    c.type = CT_AGGRESSIVE;
    float aggressive = catch_reach(c);
    c.type = CT_DIVE;
    float dive = catch_reach(c);
    CHECK(dive > aggressive);
    CHECK(aggressive > normal);
    CHECK(normal > 0.7f);
    // balls over the receiver's head or at his shoe tops are harder to reach
    c.type = CT_POSSESSION;
    c.ball_z = 3.4f;
    CHECK(catch_reach(c) < normal);
    c.ball_z = 0.1f;
    CHECK(catch_reach(c) < normal);
    c.type = CT_DIVE;
    CHECK_NEAR(catch_reach(c), dive, 1e-5);   // a dive gets under low balls
    // jumping ability raises the ceiling
    CatchContext hi = open_catch(), lo = open_catch();
    hi.ball_z = lo.ball_z = 3.0f;
    hi.jmp = 95;
    lo.jmp = 50;
    CHECK(catch_reach(hi) > catch_reach(lo));
}

TEST(catch_probability_bounds_and_hands) {
    CatchContext c = open_catch();
    float p = catch_probability(c);
    CHECK(p > 0.85f);
    CHECK(p <= 0.985f);
    c.ball_err = 5;
    CHECK_NEAR(catch_probability(c), 0, 1e-6);   // out of reach
    CatchContext good = open_catch(), bad = open_catch();
    good.cth = 95;
    bad.cth = 50;
    CHECK(catch_probability(good) > catch_probability(bad));
    // a ball at the edge of the reach is harder than one into the chest
    CatchContext edge = open_catch();
    edge.ball_err = catch_reach(edge) * 0.95f;
    CHECK(catch_probability(edge) < p);
    for (int cth = 0; cth <= 99; cth += 11)
        for (int e = 0; e < 10; e++) {
            CatchContext k = open_catch();
            k.cth = cth;
            k.ball_err = e * 0.15f;
            k.def_dist = e * 0.3f;
            float q = catch_probability(k);
            CHECK(q >= 0 && q <= 0.985f);
        }
}

TEST(contested_catches) {
    CatchContext open = open_catch(), tight = open_catch();
    tight.def_dist = 0.3f;
    CHECK(catch_probability(tight) < catch_probability(open));
    // better contested-catch skill, and better coverage, both matter
    CatchContext strong = tight, weak = tight;
    strong.cit = 95;
    weak.cit = 45;
    CHECK(catch_probability(strong) > catch_probability(weak));
    CatchContext lock = tight;
    lock.def_skill = 99;
    CHECK(catch_probability(lock) < catch_probability(tight));
    // the aggressive catch is the right call in traffic, run-after-catch the wrong one
    CatchContext agg = tight, rac = tight;
    agg.type = CT_AGGRESSIVE;
    rac.type = CT_RAC;
    CHECK(catch_probability(agg) > catch_probability(rac));
}

TEST(situational_catch_penalties) {
    CatchContext c = open_catch();
    float p = catch_probability(c);
    CatchContext hit = c;
    hit.big_hit = true;
    CHECK(catch_probability(hit) < p);
    CatchContext side = c;
    side.sideline = true;
    CHECK(catch_probability(side) < p);
    CatchContext tired = c;
    tired.stamina = 0.3f;
    CHECK(catch_probability(tired) < p);
    // a fastball is harder to hold for stone hands
    CatchContext fast = c, slow = c;
    fast.cth = slow.cth = 55;
    fast.ball_speed = 29;
    CHECK(catch_probability(fast) < catch_probability(slow));
}

TEST(automatic_catch_type) {
    CHECK_EQ(auto_catch_type(1.3f, 1.4f, 5, true), CT_DIVE);       // off target: dive for it
    CHECK_EQ(auto_catch_type(0.3f, 0.2f, 5, true), CT_DIVE);       // at the shoe tops
    CHECK_EQ(auto_catch_type(2.6f, 0.2f, 5, true), CT_AGGRESSIVE); // high point it
    CHECK_EQ(auto_catch_type(1.3f, 0.2f, 0.5f, false), CT_POSSESSION);
    CHECK_EQ(auto_catch_type(1.3f, 0.2f, 5, true), CT_RAC);        // open field: run after the catch
    CHECK_EQ(auto_catch_type(1.3f, 0.2f, 2, false), CT_POSSESSION);
}

// ------------------------------------------------- receiver buttons (match)
static Match g_m;

// First and 10 at the user's own 30 with `play` called; snaps and waits until
// the user's quarterback holds the ball in the pocket.
static bool snap_user_pass(const char* play, uint32_t seed, int numbering = 0) {
    Match& m = g_m;
    fixture::start_match(m, 3, 17, 240, seed, 0, 0);
    m.cfg.rec_numbering = numbering;
    m.gs.phase = PH_PLAY;
    m.gs.possession = 0;
    m.gs.los = 30;
    m.gs.fd = 40;
    m.gs.down = 1;
    m.gs.clock_running = false;
    if (!m.needs_user_call()) return false;
    int idx = fixture::find_off_play(play);
    if (idx < 0) return false;
    PlayCall c;
    memset(&c, 0, sizeof c);
    c.kind = CALL_PLAY;
    c.off_play = (int16_t)idx;
    m.submit_call(c);
    for (int i = 0; i < 150 && m.phase != MP_PRESNAP; i++) fixture::step(m);
    if (m.phase != MP_PRESNAP) return false;
    fixture::tap(m, K_ENTER);
    for (int i = 0; i < 90; i++) {
        if (m.phase == MP_LIVE && m.carrier == m.qb && m.play_t > 0.5f) break;
        fixture::step(m);
    }
    return m.phase == MP_LIVE && m.carrier == m.qb && m.user_idx == m.qb && !m.pass_thrown;
}

static int receiver_with_key(const Match& m, int key) {
    int found = -1, count = 0;
    for (int i = 0; i < NFP; i++)
        if (m.fp[i].rec_key == key) { found = i; count++; }
    return count == 1 ? found : -1;
}

TEST(icons_one_to_five_go_left_to_right) {
    CHECK(snap_user_pass("FOUR VERTS", 11));
    const Match& m = g_m;
    float prev_y = 1e9f;
    for (int k = 1; k <= 5; k++) {
        int r = receiver_with_key(m, k);
        CHECK(r >= 6 && r <= 10);   // only eligible offensive players carry an icon
        if (r < 0) continue;
        CHECK(m.fp[r].eligible);
        float y = m.rel(m.fp[r].anchor).y;   // + is the quarterback's left
        CHECK(y < prev_y);
        prev_y = y;
    }
    for (int i = 0; i < 6; i++) CHECK_EQ(m.fp[i].rec_key, 0);
    for (int i = DEF0; i < NFP; i++) CHECK_EQ(m.fp[i].rec_key, 0);
}

TEST(icons_by_role_numbering) {
    CHECK(snap_user_pass("FOUR VERTS", 12, 1));
    const Match& m = g_m;
    int prev_rank = -1;
    for (int k = 1; k <= 5; k++) {
        int r = receiver_with_key(m, k);
        CHECK(r >= 0);
        if (r < 0) continue;
        int rank = m.fp[r].pos == P_WR ? 0 : (m.fp[r].pos == P_TE ? 1 : 2);
        CHECK(rank >= prev_rank);   // wide receivers first, then tight ends, backs last
        prev_rank = rank;
    }
}

TEST(each_number_throws_to_exactly_that_receiver) {
    static const Key keys[5] = {K_1, K_2, K_3, K_4, K_5};
    static const char* plays[3] = {"FOUR VERTS", "MESH", "SMASH"};
    int thrown = 0;
    for (int p = 0; p < 3; p++)
        for (int k = 1; k <= 5; k++) {
            bool ok = snap_user_pass(plays[p], 100 + p * 10 + k);
            CHECK(ok);
            if (!ok) continue;
            int r = receiver_with_key(g_m, k);
            if (r < 0) continue;   // fewer than five receivers out on this play
            fixture::tap(g_m, keys[k - 1]);
            CHECK(g_m.pass_thrown);
            CHECK_EQ(g_m.ball.target, r);
            CHECK_EQ(g_m.ball.state, BS_PASS);
            CHECK_EQ(g_m.pass_type, PT_NORMAL);
            CHECK_EQ(g_m.pass_place, PP_NONE);
            thrown++;
        }
    CHECK_EQ(thrown, 15);   // all three plays send five receivers out
}

TEST(holding_a_number_throws_a_bullet) {
    CHECK(snap_user_pass("FOUR VERTS", 21));
    int r = receiver_with_key(g_m, 2);
    input::inject(K_2, true);
    fixture::steps(g_m, 10);   // ~0.33 s: still loading up, nothing thrown yet
    CHECK(!g_m.pass_thrown);
    input::inject(K_2, false);
    fixture::step(g_m);
    CHECK(g_m.pass_thrown);
    CHECK_EQ(g_m.ball.target, r);
    CHECK_EQ(g_m.pass_type, PT_BULLET);
    // held long enough, the bullet goes out without waiting for the release
    CHECK(snap_user_pass("FOUR VERTS", 22));
    r = receiver_with_key(g_m, 4);
    input::inject(K_4, true);
    fixture::steps(g_m, 20);
    input::inject(K_4, false);
    CHECK(g_m.pass_thrown);
    CHECK_EQ(g_m.ball.target, r);
    CHECK_EQ(g_m.pass_type, PT_BULLET);
    fixture::step(g_m);
}

static void modified_throw(Key modifier, Key number, uint32_t seed, int want_type, int want_place) {
    bool ok = snap_user_pass("SMASH", seed);
    CHECK(ok);
    if (!ok) return;
    int key = number - K_0;
    int r = receiver_with_key(g_m, key);
    input::inject(modifier, true);
    fixture::step(g_m);
    fixture::tap(g_m, number);
    input::inject(modifier, false);
    CHECK(g_m.pass_thrown);
    CHECK_EQ(g_m.ball.target, r);
    if (want_type >= 0) CHECK_EQ(g_m.pass_type, want_type);
    if (want_place >= 0) CHECK_EQ(g_m.pass_place, want_place);
    fixture::step(g_m);
}

TEST(pass_type_and_placement_modifiers) {
    modified_throw(K_SHIFT, K_3, 31, PT_LOB, PP_NONE);
    modified_throw(K_CTRL, K_1, 32, PT_TOUCH, PP_NONE);
    modified_throw(K_UP, K_4, 33, PT_NORMAL, PP_HIGH);
    modified_throw(K_DOWN, K_2, 34, PT_NORMAL, PP_LOW);
    // left / right lead the receiver towards or away from the sideline
    bool ok = snap_user_pass("SMASH", 35);
    CHECK(ok);
    if (ok) {
        input::inject(K_RIGHT, true);
        fixture::step(g_m);
        fixture::tap(g_m, K_1);
        input::inject(K_RIGHT, false);
        CHECK(g_m.pass_thrown);
        CHECK(g_m.pass_place == PP_LEAD_IN || g_m.pass_place == PP_LEAD_OUT);
    }
}

TEST(throw_away_and_pump_fake) {
    CHECK(snap_user_pass("FOUR VERTS", 41));
    fixture::tap(g_m, K_TAB);   // pump fake: no throw
    CHECK(!g_m.pass_thrown);
    CHECK_EQ(g_m.carrier, g_m.qb);
    CHECK(snap_user_pass("FOUR VERTS", 42));
    fixture::tap(g_m, K_0);     // throw it away: no intended receiver
    CHECK(g_m.pass_thrown);
    CHECK(g_m.ball.target < 0);
    CHECK_EQ(g_m.ball.state, BS_PASS);
}

// Puts every receiver in the middle of the field, 10 yards downfield.
static void receivers_to_the_middle(Match& m) {
    for (int i = 6; i <= 10; i++) {
        m.fp[i].p = Vec2(m.los_x + m.dir * 10.0f, FIELD_W * 0.5f + (i - 8) * 1.5f);
        m.fp[i].v = Vec2(0, 0);
    }
}

TEST(throw_away_needs_a_receiver_in_the_area_from_the_pocket) {
    CHECK(snap_user_pass("FOUR VERTS", 43));
    Match& m = g_m;
    m.cfg.pen_freq = 2;
    for (int i = 6; i <= 10; i++) CHECK(m.fp[i].eligible);
    // nobody near either sideline, QB in the pocket: grounding
    receivers_to_the_middle(m);
    m.fp[m.qb].p = m.world(-5.0f, 0.0f);
    Vec2 t;
    CHECK(!m.throw_away_target(&t));
    CHECK(t.y < 0.0f || t.y > FIELD_W);                    // it still goes out of bounds
    // the same throw from outside the tackle box is legal
    m.fp[m.qb].p = m.world(-5.0f, 6.0f);
    CHECK(m.throw_away_target(&t));
    // a receiver 4 yards from a sideline: thrown out of bounds beyond him, legal from the pocket
    m.fp[m.qb].p = m.world(-5.0f, 0.0f);
    m.fp[7].p = Vec2(m.los_x + m.dir * 12.0f, 4.0f);
    CHECK(m.throw_away_target(&t));
    CHECK(t.y < 0.0f);                                     // that receiver's sideline
    CHECK((t - m.fp[7].p).len() < 10.0f);                  // "in the area"
    CHECK_NEAR(t.x, m.fp[7].p.x + m.dir * 2.0f, 0.01);
    // on the other sideline too
    m.fp[7].p = Vec2(m.los_x + m.dir * 12.0f, FIELD_W - 3.0f);
    CHECK(m.throw_away_target(&t));
    CHECK(t.y > FIELD_W);
}

TEST(throwing_it_away_from_a_crowded_pocket_is_grounding) {
    // flagged: nobody in the area
    CHECK(snap_user_pass("FOUR VERTS", 44));
    g_m.cfg.pen_freq = 2;
    receivers_to_the_middle(g_m);
    g_m.fp[g_m.qb].p = g_m.world(-5.0f, 0.0f);
    fixture::tap(g_m, K_0);
    CHECK(g_m.pass_thrown);
    CHECK_EQ(g_m.pen.type, PEN_GROUNDING);
    // not flagged: a receiver near the sideline
    CHECK(snap_user_pass("FOUR VERTS", 45));
    g_m.cfg.pen_freq = 2;
    receivers_to_the_middle(g_m);
    g_m.fp[g_m.qb].p = g_m.world(-5.0f, 0.0f);
    g_m.fp[6].p = Vec2(g_m.los_x + g_m.dir * 12.0f, 3.0f);
    fixture::tap(g_m, K_0);
    CHECK(g_m.pass_thrown);
    CHECK(g_m.pen.type != PEN_GROUNDING);
    // the ball is not catchable: it lands out of bounds and the pass is incomplete
    for (int i = 0; i < 150 && g_m.phase == MP_LIVE; i++) fixture::step(g_m);
    CHECK(g_m.phase != MP_LIVE);
    CHECK_EQ(g_m.out.end, END_INCOMPLETE);
}

TEST(a_thrown_pass_is_always_resolved) {
    int complete = 0, incomplete = 0, intercepted = 0;
    for (uint32_t s = 0; s < 12; s++) {
        bool ok = snap_user_pass(s & 1 ? "MESH" : "SMASH", 300 + s);
        CHECK(ok);
        if (!ok) continue;
        static const Key keys[5] = {K_1, K_2, K_3, K_4, K_5};
        fixture::tap(g_m, keys[s % 5]);
        int att_before = g_m.stats.t[0].pass_att;
        (void)att_before;
        int i = 0;
        while (g_m.phase == MP_LIVE && i++ < 30 * 30) fixture::step(g_m);
        CHECK(g_m.phase != MP_LIVE);   // the play always ends
        if (g_m.out.possession_changed && g_m.out.turnover) intercepted++;
        else if (g_m.out.end == END_INCOMPLETE) incomplete++;
        else complete++;
        // finish the play so the box score is written
        for (int k = 0; k < 120 && g_m.phase != MP_CALL; k++) fixture::step(g_m);
        CHECK(g_m.stats.t[0].pass_att >= 1);
    }
    CHECK_EQ(complete + incomplete + intercepted, 12);
    CHECK(complete > 0);
}

TEST(predicted_receiver_position_is_on_the_field) {
    CHECK(snap_user_pass("FOUR VERTS", 51));
    for (int k = 1; k <= 5; k++) {
        int r = receiver_with_key(g_m, k);
        if (r < 0) continue;
        for (float T = 0.2f; T < 4.0f; T += 0.4f) {
            Vec2 p = predict_receiver(g_m, r, T);
            CHECK(p.x >= -9.5f && p.x <= 109.5f);
            CHECK(p.y > -2.0f && p.y < FIELD_W + 2.0f);
            // a receiver cannot be predicted further away than he can run
            CHECK((p - g_m.fp[r].p).len() <= g_m.fp[r].top * T + 1.5f);
        }
    }
}

RG_TEST_MAIN("receiving_tests")
