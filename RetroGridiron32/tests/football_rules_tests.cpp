// Football rules engine: downs and distance, scoring, kicks, possession,
// clock, quarters, overtime and penalty enforcement (gameplay/rules.cpp), and
// the officiating of real games: which fouls the on-field play draws.
#include "match_fixture.h"
#include "gameplay/rules.h"

// ------------------------------------------------------------------ helpers
static GameState kickoff_game(int qtr_len = 240, int opening_receiver = 0, bool playoff = false) {
    GameState g;
    rules_init(g, qtr_len, opening_receiver, playoff, 7);
    return g;
}

// team `off` has the ball at its own yardline `los`, `down` & `togo`
static GameState scrimmage(int off, float los, int down = 1, float togo = 10, int quarter = 1, float clock = 200) {
    GameState g = kickoff_game();
    g.phase = PH_PLAY;
    g.quarter = (uint8_t)quarter;
    g.clock = clock;
    g.possession = (int8_t)off;
    g.los = los;
    g.down = (uint8_t)down;
    g.fd = los + togo > 100 ? 100 : los + togo;
    g.clock_running = true;
    return g;
}

// a play that ended with `team` holding the ball at `yl` (that team's own yardline)
static PlayOutcome ended(const GameState& g, int end, int team, float yl) {
    PlayOutcome o;
    o.end = (uint8_t)end;
    o.team_with_ball = (int8_t)team;
    o.spot_x = yl_to_x(g, team, yl);
    return o;
}

static PlayOutcome with_pen(PlayOutcome o, int type, int team, float spot_x = 0) {
    o.pen.type = (uint8_t)type;
    o.pen.team = (int8_t)team;
    o.pen.player_num = 55;
    o.pen.spot_x = spot_x;
    return o;
}

static PlayOutcome no_play(int type, int team) {
    PlayOutcome o;
    o.end = END_NO_PLAY;
    return with_pen(o, type, team);
}

static void touchdown_then_kick(GameState& g, int team) {
    rules_apply(g, ended(g, END_TD, team, 100));
    PlayOutcome xp;
    xp.end = END_XP_GOOD;
    xp.team_with_ball = (int8_t)team;
    rules_apply(g, xp);
}

// ------------------------------------------------------------------ setup
TEST(init_sets_up_the_opening_kickoff) {
    GameState g = kickoff_game(240, 0);
    CHECK_EQ(g.quarter, 1);
    CHECK_NEAR(g.clock, 240, 1e-4);
    CHECK_EQ(g.qtr_len, 240);
    CHECK_EQ(g.phase, PH_KICKOFF);
    CHECK_EQ(g.possession, 1);            // the opening receiver's opponent kicks
    CHECK_NEAR(g.kick_from, 35, 1e-4);
    CHECK_EQ(g.timeouts[0], 3);
    CHECK_EQ(g.timeouts[1], 3);
    CHECK_EQ(g.score[0], 0);
    CHECK_EQ(g.score[1], 0);
    CHECK_EQ(g.winner, -1);
    CHECK(!g.clock_running);
    GameState h = kickoff_game(240, 1);
    CHECK_EQ(h.possession, 0);
}

TEST(quarter_length_is_clamped) {
    CHECK_EQ(kickoff_game(5).qtr_len, 30);
    CHECK_EQ(kickoff_game(5000).qtr_len, 900);
    // every PLAY NOW / FRANCHISE length (1..12 minutes) is kept exactly
    static const int minutes[9] = {1, 2, 3, 4, 5, 6, 8, 10, 12};
    for (int i = 0; i < 9; i++) CHECK_EQ(kickoff_game(minutes[i] * 60).qtr_len, minutes[i] * 60);
}

TEST(directions_switch_every_quarter) {
    GameState g = kickoff_game();
    for (int q = 1; q <= 6; q++) {
        g.quarter = (uint8_t)q;
        float d0 = team_dir(g, 0), d1 = team_dir(g, 1);
        CHECK(d0 == -d1);
        CHECK(d0 == ((q & 1) ? 1.0f : -1.0f));
        for (int t = 0; t < 2; t++)
            for (int yl = 0; yl <= 100; yl += 5) {
                float x = yl_to_x(g, t, (float)yl);
                CHECK_NEAR(x_to_yl(g, t, x), yl, 1e-4);
                // the same world spot is yardline yl for one team and 100-yl for the other
                CHECK_NEAR(x_to_yl(g, 1 - t, x), 100 - yl, 1e-4);
            }
    }
}

// ------------------------------------------------------------------ kicks
TEST(kickoff_touchback_goes_to_the_25) {
    GameState g = kickoff_game();
    PlayOutcome o;
    o.end = END_KICK_TOUCHBACK;
    o.kick = KK_KICKOFF;
    o.team_with_ball = 0;
    rules_apply(g, o);
    CHECK_EQ(g.phase, PH_PLAY);
    CHECK_EQ(g.possession, 0);
    CHECK_NEAR(g.los, 25, 1e-4);
    CHECK_NEAR(g.fd, 35, 1e-4);
    CHECK_EQ(g.down, 1);
    CHECK(g.events & EV_TOUCHBACK);
    CHECK(g.events & EV_KICK_RECEIVED);
}

TEST(kickoff_out_of_bounds_goes_to_the_40) {
    GameState g = kickoff_game();
    PlayOutcome o = ended(g, END_OOB, 0, 12);
    o.kick = KK_KICKOFF;
    o.kick_oob = true;
    rules_apply(g, o);
    CHECK_EQ(g.possession, 0);
    CHECK_NEAR(g.los, 40, 1e-4);
}

TEST(kickoff_return_is_spotted) {
    GameState g = kickoff_game();
    PlayOutcome o = ended(g, END_DOWN, 0, 31.5f);
    o.kick = KK_KICKOFF;
    o.possession_changed = true;
    rules_apply(g, o);
    CHECK_EQ(g.phase, PH_PLAY);
    CHECK_EQ(g.possession, 0);
    CHECK_NEAR(g.los, 31.5f, 1e-3);
    CHECK_NEAR(g.fd, 41.5f, 1e-3);
    CHECK(!g.clock_running);   // the clock starts on the next snap
}

TEST(kickoff_return_touchdown_is_not_a_defensive_score) {
    GameState g = kickoff_game();
    PlayOutcome o = ended(g, END_TD, 0, 100);
    o.kick = KK_KICKOFF;
    rules_apply(g, o);
    CHECK_EQ(g.score[0], 6);
    CHECK_EQ(g.phase, PH_PAT);
    CHECK_EQ(g.possession, 0);
    CHECK(g.events & EV_TD);
    CHECK(!(g.events & EV_DEF_SCORE));
}

TEST(kickoff_downed_in_the_end_zone) {
    // caught in the end zone and downed there: touchback
    GameState g = kickoff_game();
    PlayOutcome o = ended(g, END_DOWN, 0, -3);
    o.kick = KK_KICKOFF;
    o.gained_in_endzone = true;
    rules_apply(g, o);
    CHECK_EQ(g.possession, 0);
    CHECK_NEAR(g.los, 25, 1e-4);
    CHECK(g.events & EV_TOUCHBACK);
    // returner brought it out and was driven back into the end zone: safety
    GameState h = kickoff_game();
    PlayOutcome s = ended(h, END_DOWN, 0, -1);
    s.kick = KK_KICKOFF;
    rules_apply(h, s);
    CHECK_EQ(h.score[1], 2);
    CHECK(h.events & EV_SAFETY);
}

TEST(punts) {
    // touchback on a punt goes to the 20
    GameState g = scrimmage(0, 40, 4, 6);
    PlayOutcome o;
    o.end = END_KICK_TOUCHBACK;
    o.kick = KK_PUNT;
    o.team_with_ball = 1;
    rules_apply(g, o);
    CHECK_EQ(g.possession, 1);
    CHECK_NEAR(g.los, 20, 1e-4);
    // fair catch / return to the receiving team's own 34
    GameState h = scrimmage(0, 40, 4, 6);
    PlayOutcome r = ended(h, END_DOWN, 1, 34);
    r.kick = KK_PUNT;
    r.possession_changed = true;
    rules_apply(h, r);
    CHECK_EQ(h.possession, 1);
    CHECK_NEAR(h.los, 34, 1e-3);
    CHECK_EQ(h.down, 1);
    CHECK(!h.clock_running);
    // muffed punt recovered by the kicking team: their ball, first down
    GameState m = scrimmage(0, 40, 4, 6);
    PlayOutcome mu = ended(m, END_DOWN, 0, 72);
    mu.kick = KK_PUNT;
    rules_apply(m, mu);
    CHECK_EQ(m.possession, 0);
    CHECK_NEAR(m.los, 72, 1e-3);
    CHECK_EQ(m.down, 1);
    // punt returned for a touchdown
    GameState t = scrimmage(0, 40, 4, 6);
    PlayOutcome td = ended(t, END_TD, 1, 100);
    td.kick = KK_PUNT;
    rules_apply(t, td);
    CHECK_EQ(t.score[1], 6);
    CHECK_EQ(t.phase, PH_PAT);
}

TEST(field_goals) {
    GameState g = scrimmage(0, 75, 4, 5);
    PlayOutcome o;
    o.end = END_FG_GOOD;
    o.team_with_ball = 0;
    o.kick = KK_FG;
    rules_apply(g, o);
    CHECK_EQ(g.score[0], 3);
    CHECK(g.events & EV_FG);
    CHECK_EQ(g.phase, PH_KICKOFF);
    CHECK_EQ(g.possession, 0);          // the scoring team kicks off
    CHECK_NEAR(g.kick_from, 35, 1e-4);
    // a miss from the 30 (kicked from the 37): opponent takes over at the spot of the kick
    GameState m = scrimmage(0, 70, 4, 5);
    PlayOutcome mo;
    mo.end = END_FG_MISS;
    mo.team_with_ball = 0;
    mo.kick = KK_FG;
    mo.kick_spot_x = yl_to_x(m, 0, 63);
    rules_apply(m, mo);
    CHECK_EQ(m.possession, 1);
    CHECK_NEAR(m.los, 37, 1e-3);
    CHECK(m.events & EV_FG_MISS);
    // a miss from inside the 20: opponent gets it at its 20
    GameState s = scrimmage(0, 92, 4, 8);
    mo.kick_spot_x = yl_to_x(s, 0, 85);
    rules_apply(s, mo);
    CHECK_EQ(s.possession, 1);
    CHECK_NEAR(s.los, 20, 1e-3);
}

// ------------------------------------------------------------ downs / distance
TEST(gains_and_first_downs) {
    GameState g = scrimmage(0, 25);
    rules_apply(g, ended(g, END_DOWN, 0, 28));
    CHECK_EQ(g.down, 2);
    CHECK_NEAR(g.los, 28, 1e-4);
    CHECK_NEAR(g.fd, 35, 1e-4);
    CHECK_NEAR(g.last_gain, 3, 1e-4);
    CHECK(g.clock_running);
    rules_apply(g, ended(g, END_DOWN, 0, 37));
    CHECK_EQ(g.down, 1);
    CHECK_NEAR(g.los, 37, 1e-4);
    CHECK_NEAR(g.fd, 47, 1e-4);
    CHECK(g.events & EV_FIRST_DOWN);
    // a loss keeps the line to gain
    rules_apply(g, ended(g, END_DOWN, 0, 33));
    CHECK_EQ(g.down, 2);
    CHECK_NEAR(g.fd, 47, 1e-4);
    CHECK_NEAR(g.last_gain, -4, 1e-4);
}

TEST(the_same_play_works_in_both_directions) {
    // team 1 attacks -x in the first quarter: identical results in its own yardlines
    GameState g = scrimmage(1, 25);
    rules_apply(g, ended(g, END_DOWN, 1, 39));
    CHECK_EQ(g.possession, 1);
    CHECK_EQ(g.down, 1);
    CHECK_NEAR(g.los, 39, 1e-4);
    CHECK_NEAR(los_x(g), 61, 1e-4);
    CHECK_NEAR(fd_x(g), 51, 1e-4);
}

TEST(turnover_on_downs) {
    GameState g = scrimmage(0, 60, 4, 2);
    rules_apply(g, ended(g, END_DOWN, 0, 61));
    CHECK(g.events & EV_DOWNS);
    CHECK_EQ(g.possession, 1);
    CHECK_NEAR(g.los, 39, 1e-4);
    CHECK_EQ(g.down, 1);
    CHECK(!g.clock_running);
    // converted on 4th down
    GameState h = scrimmage(0, 60, 4, 2);
    rules_apply(h, ended(h, END_DOWN, 0, 63));
    CHECK_EQ(h.possession, 0);
    CHECK_EQ(h.down, 1);
}

TEST(incomplete_passes) {
    GameState g = scrimmage(0, 30, 1, 10);
    PlayOutcome inc;
    inc.end = END_INCOMPLETE;
    inc.team_with_ball = 0;
    rules_apply(g, inc);
    CHECK_EQ(g.down, 2);
    CHECK_NEAR(g.los, 30, 1e-4);
    CHECK(!g.clock_running);
    CHECK(g.events & EV_INCOMPLETE);
    g.down = 4;
    rules_apply(g, inc);
    CHECK(g.events & EV_DOWNS);
    CHECK_EQ(g.possession, 1);
    CHECK_NEAR(g.los, 70, 1e-4);
}

TEST(goal_to_go_and_down_strings) {
    char b[32];
    GameState g = scrimmage(0, 85);
    rules_apply(g, ended(g, END_DOWN, 0, 96));
    CHECK_EQ(g.down, 1);
    CHECK_NEAR(g.fd, 100, 1e-4);
    down_str(g, b, sizeof b);
    CHECK_STR(b, "1ST & GOAL");
    GameState h = scrimmage(0, 40, 3, 6);
    down_str(h, b, sizeof b);
    CHECK_STR(b, "3RD & 6");
    h.fd = h.los + 0.5f;
    down_str(h, b, sizeof b);
    CHECK_STR(b, "3RD & INCHES");
    GameState k = kickoff_game();
    down_str(k, b, sizeof b);
    CHECK_STR(b, "KICKOFF");
}

TEST(spot_clock_and_quarter_strings) {
    char b[32];
    GameState g = scrimmage(0, 25);
    spot_str(g, "OWN", "OPP", b, sizeof b);
    CHECK_STR(b, "OWN 25");
    g.los = 50;
    spot_str(g, "OWN", "OPP", b, sizeof b);
    CHECK_STR(b, "50");
    g.los = 70;
    spot_str(g, "OWN", "OPP", b, sizeof b);
    CHECK_STR(b, "OPP 30");
    clock_str(125, b, sizeof b);
    CHECK_STR(b, "02:05");
    clock_str(59.2f, b, sizeof b);
    CHECK_STR(b, "01:00");   // rounds up: the clock never shows 0:00 with time left
    clock_str(0.01f, b, sizeof b);
    CHECK_STR(b, "00:01");
    clock_str(-3, b, sizeof b);
    CHECK_STR(b, "00:00");
    CHECK_STR(quarter_str(1), "1ST");
    CHECK_STR(quarter_str(4), "4TH");
    CHECK_STR(quarter_str(5), "OT");
    CHECK_STR(quarter_str(6), "2OT");
    CHECK_STR(ordinal(3), "3RD");
}

// ------------------------------------------------------------- scoring
TEST(touchdown_and_extra_point) {
    GameState g = scrimmage(0, 90, 1, 10);
    rules_apply(g, ended(g, END_TD, 0, 100));
    CHECK_EQ(g.score[0], 6);
    CHECK_EQ(g.phase, PH_PAT);
    CHECK_NEAR(g.los, 85, 1e-4);         // kick tries snap from the 15
    CHECK_EQ(g.last_scorer, 0);
    PlayOutcome xp;
    xp.end = END_XP_GOOD;
    xp.team_with_ball = 0;
    rules_apply(g, xp);
    CHECK_EQ(g.score[0], 7);
    CHECK(g.events & EV_XP);
    CHECK_EQ(g.phase, PH_KICKOFF);
    CHECK_EQ(g.possession, 0);
    CHECK_NEAR(g.kick_from, 35, 1e-4);
    // a run that crosses the goal line counts even if the play says END_DOWN
    GameState h = scrimmage(1, 97, 1, 3);
    rules_apply(h, ended(h, END_DOWN, 1, 100.4f));
    CHECK_EQ(h.score[1], 6);
}

TEST(two_point_tries) {
    GameState g = scrimmage(0, 95, 1, 5);
    rules_apply(g, ended(g, END_TD, 0, 100));
    rules_set_pat(g, true);
    CHECK_NEAR(g.los, 98, 1e-4);
    char b[32];
    down_str(g, b, sizeof b);
    CHECK_STR(b, "2-PT TRY");
    rules_apply(g, ended(g, END_TD, 0, 100));
    CHECK_EQ(g.score[0], 8);
    CHECK(g.events & EV_2PT);
    // stopped short
    GameState f = scrimmage(0, 95, 1, 5);
    rules_apply(f, ended(f, END_TD, 0, 100));
    rules_set_pat(f, true);
    rules_apply(f, ended(f, END_DOWN, 0, 99));
    CHECK_EQ(f.score[0], 6);
    CHECK(f.events & EV_2PT_FAIL);
    CHECK_EQ(f.phase, PH_KICKOFF);
    // defense returns a turnover on the try all the way: 2 points for the defense
    GameState d = scrimmage(0, 95, 1, 5);
    rules_apply(d, ended(d, END_TD, 0, 100));
    rules_set_pat(d, true);
    rules_apply(d, ended(d, END_TD, 1, 100));
    CHECK_EQ(d.score[0], 6);
    CHECK_EQ(d.score[1], 2);
    // rules_set_pat only works during a try
    GameState n = scrimmage(0, 40);
    rules_set_pat(n, true);
    CHECK_NEAR(n.los, 40, 1e-4);
}

TEST(safety) {
    GameState g = scrimmage(0, 3, 2, 10);
    rules_apply(g, ended(g, END_DOWN, 0, -0.5f));
    CHECK_EQ(g.score[1], 2);
    CHECK(g.events & EV_SAFETY);
    CHECK_EQ(g.phase, PH_KICKOFF);
    CHECK_EQ(g.possession, 0);        // the team that conceded free-kicks
    CHECK_NEAR(g.kick_from, 20, 1e-4);
    CHECK(g.safety_kick);
    char b[32];
    down_str(g, b, sizeof b);
    CHECK_STR(b, "FREE KICK");
}

TEST(interceptions_and_fumbles) {
    // intercepted and returned to the defense's own 45
    GameState g = scrimmage(0, 30, 2, 8);
    PlayOutcome o = ended(g, END_DOWN, 1, 45);
    o.possession_changed = true;
    o.turnover = true;
    rules_apply(g, o);
    CHECK(g.events & EV_TURNOVER);
    CHECK_EQ(g.possession, 1);
    CHECK_NEAR(g.los, 45, 1e-4);
    CHECK_EQ(g.down, 1);
    CHECK(!g.clock_running);
    // intercepted in the end zone and downed there: touchback to the 20
    GameState e = scrimmage(0, 70, 1, 10);
    PlayOutcome te = ended(e, END_DOWN, 1, -4);
    te.gained_in_endzone = true;
    te.possession_changed = true;
    rules_apply(e, te);
    CHECK_EQ(e.possession, 1);
    CHECK_NEAR(e.los, 20, 1e-4);
    CHECK(e.events & EV_TOUCHBACK);
    CHECK_EQ(e.score[0], 0);
    // pick six
    GameState p = scrimmage(0, 30, 3, 5);
    rules_apply(p, ended(p, END_TD, 1, 100));
    CHECK_EQ(p.score[1], 6);
    CHECK(p.events & EV_TURNOVER);
    CHECK(p.events & EV_DEF_SCORE);
    CHECK_EQ(p.phase, PH_PAT);
    CHECK_EQ(p.possession, 1);
    // fumble recovered by the offense behind the line: just a loss
    GameState f = scrimmage(0, 50, 1, 10);
    rules_apply(f, ended(f, END_DOWN, 0, 44));
    CHECK_EQ(f.possession, 0);
    CHECK_EQ(f.down, 2);
}

// ------------------------------------------------------------------ clock
TEST(huddle_runoff_scales_with_quarter_length) {
    GameState g = scrimmage(0, 30);
    g.qtr_len = 240;
    CHECK_NEAR(rules_huddle_runoff(g), 18, 1e-3);
    g.qtr_len = 60;
    CHECK_NEAR(rules_huddle_runoff(g), 8, 1e-3);
    g.qtr_len = 900;
    CHECK_NEAR(rules_huddle_runoff(g), 28, 1e-3);
    g.clock_running = false;
    CHECK_NEAR(rules_huddle_runoff(g), 0, 1e-6);
}

TEST(two_minute_warning) {
    // crossed during a live play: given after the play
    GameState g = scrimmage(0, 30, 1, 10, 2, 123);
    rules_tick(g, 5);
    CHECK(g.twomin_pending);
    rules_apply(g, ended(g, END_DOWN, 0, 34));
    CHECK(g.events & EV_TWO_MIN);
    CHECK(!g.clock_running);
    CHECK(!g.twomin_pending);
    // reached while the clock runs between plays: the clock stops at 2:00
    GameState h = scrimmage(0, 30, 1, 10, 4, 130);
    rules_runoff(h, 25);
    CHECK_NEAR(h.clock, 120, 1e-4);
    CHECK(h.events & EV_TWO_MIN);
    CHECK(!h.clock_running);
    CHECK(h.twomin_done);
    // only once per half, and never in the first or third quarter
    h.clock_running = true;
    rules_runoff(h, 10);
    CHECK_NEAR(h.clock, 110, 1e-4);
    GameState q1 = scrimmage(0, 30, 1, 10, 1, 130);
    rules_runoff(q1, 25);
    CHECK_NEAR(q1.clock, 105, 1e-4);
    CHECK(!q1.twomin_done);
}

TEST(out_of_bounds_stops_the_clock_only_late) {
    GameState early = scrimmage(0, 30, 1, 10, 2, 400);
    rules_apply(early, ended(early, END_OOB, 0, 36));
    CHECK(early.clock_running);
    GameState late2 = scrimmage(0, 30, 1, 10, 2, 100);
    rules_apply(late2, ended(late2, END_OOB, 0, 36));
    CHECK(!late2.clock_running);
    GameState late4 = scrimmage(0, 30, 1, 10, 4, 280);
    rules_apply(late4, ended(late4, END_OOB, 0, 36));
    CHECK(!late4.clock_running);
    GameState inb = scrimmage(0, 30, 1, 10, 4, 60);
    rules_apply(inb, ended(inb, END_DOWN, 0, 36));
    CHECK(inb.clock_running);
}

TEST(timeouts) {
    GameState g = scrimmage(0, 30);
    CHECK(rules_timeout(g, 1));
    CHECK_EQ(g.timeouts[1], 2);
    CHECK(!g.clock_running);
    CHECK(rules_timeout(g, 1));
    CHECK(rules_timeout(g, 1));
    CHECK(!rules_timeout(g, 1));
    CHECK_EQ(g.timeouts[1], 0);
    CHECK(!rules_timeout(g, 2));
    CHECK(!rules_timeout(g, -1));
    // reset to three at halftime
    g.quarter = 2;
    g.clock = 0;
    rules_end_period(g);
    CHECK_EQ(g.timeouts[0], 3);
    CHECK_EQ(g.timeouts[1], 3);
}

TEST(quarters_and_halftime) {
    GameState g = scrimmage(0, 40, 2, 4, 1, 10);
    g.clock_running = true;
    rules_runoff(g, 15);
    CHECK_EQ(g.quarter, 2);
    CHECK_NEAR(g.clock, 240, 1e-4);
    CHECK(g.events & EV_END_QTR);
    CHECK_EQ(g.phase, PH_PLAY);          // the drive continues, teams switch ends
    CHECK_EQ(g.possession, 0);
    CHECK_EQ(g.down, 2);
    CHECK(team_dir(g, 0) < 0);
    // end of the half: the opening receiver kicks off the second half
    GameState h = scrimmage(1, 40, 1, 10, 2, 3);
    h.opening_receiver = 0;
    h.timeouts[0] = 1;
    rules_tick(h, 4);
    CHECK(h.qtr_expired);
    rules_apply(h, ended(h, END_DOWN, 1, 46));
    CHECK(h.events & EV_HALFTIME);
    CHECK_EQ(h.quarter, 3);
    CHECK_EQ(h.phase, PH_KICKOFF);
    CHECK_EQ(h.possession, 0);
    CHECK_EQ(h.timeouts[0], 3);
    CHECK(!h.twomin_done);
}

TEST(a_try_after_time_expires_is_still_played) {
    GameState g = scrimmage(0, 80, 1, 10, 2, 2);
    rules_tick(g, 3);
    rules_apply(g, ended(g, END_TD, 0, 100));
    CHECK_EQ(g.phase, PH_PAT);
    CHECK_EQ(g.quarter, 2);
    // a dead-ball foul on the try does not end the half either
    rules_apply(g, no_play(PEN_FALSE_START, 0));
    CHECK_EQ(g.phase, PH_PAT);
    CHECK_EQ(g.quarter, 2);
    CHECK_NEAR(g.los, 80, 1e-4);
    PlayOutcome xp;
    xp.end = END_XP_GOOD;
    xp.team_with_ball = 0;
    rules_apply(g, xp);
    CHECK_EQ(g.score[0], 7);
    CHECK(g.events & EV_HALFTIME);
    CHECK_EQ(g.quarter, 3);
}

TEST(untimed_down_after_a_defensive_foul) {
    // last play of the half, defensive holding accepted: one more (untimed) down
    GameState g = scrimmage(0, 70, 2, 10, 2, 1);
    rules_tick(g, 2);
    PlayOutcome o = with_pen(ended(g, END_DOWN, 0, 71), PEN_HOLDING_DEF, 1, yl_to_x(g, 0, 72));
    rules_apply(g, o);
    CHECK(g.last_pen_accepted);
    CHECK_EQ(g.quarter, 2);
    CHECK_EQ(g.phase, PH_PLAY);
    CHECK_NEAR(g.clock, 0, 1e-6);
    CHECK_NEAR(g.los, 75, 1e-4);
    // the untimed down is played, then the half ends
    rules_tick(g, 4);
    CHECK_NEAR(g.clock, 0, 1e-6);
    rules_apply(g, ended(g, END_DOWN, 0, 79));
    CHECK(g.events & EV_HALFTIME);
    CHECK_EQ(g.quarter, 3);
    // an offensive foul on the last play does not extend the period
    GameState h = scrimmage(0, 70, 2, 10, 1, 1);
    rules_tick(h, 2);
    rules_apply(h, with_pen(ended(h, END_DOWN, 0, 85), PEN_HOLDING_OFF, 0));
    CHECK_EQ(h.quarter, 2);
}

// ---------------------------------------------------------- end of game, OT
TEST(regulation_ends_with_a_winner) {
    GameState g = scrimmage(0, 40, 1, 10, 4, 3);
    g.score[0] = 17;
    g.score[1] = 10;
    rules_tick(g, 5);
    rules_apply(g, ended(g, END_DOWN, 0, 38));
    CHECK_EQ(g.phase, PH_GAME_OVER);
    CHECK_EQ(g.winner, 0);
    CHECK(g.events & EV_GAME_OVER);
    // nothing changes once the game is over
    rules_apply(g, ended(g, END_TD, 1, 100));
    CHECK_EQ(g.score[1], 10);
    CHECK(!rules_timeout(g, 0));
}

static GameState overtime_start(bool playoff, int qtr_len = 240) {
    GameState g = scrimmage(0, 40, 1, 10, 4, 0);
    g.playoff = playoff;
    g.qtr_len = (uint16_t)qtr_len;
    g.score[0] = g.score[1] = 20;
    rules_end_period(g);
    return g;
}

TEST(tied_regulation_goes_to_overtime) {
    GameState g = overtime_start(false);
    CHECK(g.events & EV_OVERTIME);
    CHECK_EQ(g.quarter, 5);
    CHECK_NEAR(g.clock, 160, 1e-3);   // two thirds of a quarter
    CHECK_EQ(g.timeouts[0], 2);
    CHECK_EQ(g.timeouts[1], 2);
    CHECK_EQ(g.phase, PH_KICKOFF);
    CHECK(g.possession == 0 || g.possession == 1);
    // very short quarters still get a playable overtime
    GameState s = overtime_start(false, 30);
    CHECK_NEAR(s.clock, 40, 1e-3);
}

TEST(regular_season_overtime_can_end_tied) {
    GameState g = overtime_start(false);
    g.phase = PH_PLAY;
    g.clock = 0;
    rules_end_period(g);
    CHECK_EQ(g.phase, PH_GAME_OVER);
    CHECK_EQ(g.winner, -1);
}

TEST(playoff_overtime_continues_until_someone_wins) {
    GameState g = overtime_start(true);
    g.phase = PH_PLAY;
    g.clock = 0;
    rules_end_period(g);
    CHECK(g.phase != PH_GAME_OVER);
    CHECK_EQ(g.quarter, 6);
    CHECK(g.clock > 0);
}

// kickoff touchback for the receiver of overtime
static void ot_touchback(GameState& g) {
    PlayOutcome o;
    o.end = END_KICK_TOUCHBACK;
    o.kick = KK_KICKOFF;
    o.team_with_ball = (int8_t)(1 - g.possession);
    rules_apply(g, o);
}

TEST(overtime_field_goal_then_the_other_team_answers_or_loses) {
    GameState g = overtime_start(false);
    int r = 1 - g.possession, k = g.possession;
    ot_touchback(g);
    CHECK_EQ(g.possession, r);
    PlayOutcome fg;
    fg.end = END_FG_GOOD;
    fg.team_with_ball = (int8_t)r;
    fg.kick = KK_FG;
    rules_apply(g, fg);
    CHECK(g.phase != PH_GAME_OVER);   // the other team gets its possession
    ot_touchback(g);
    CHECK_EQ(g.possession, k);
    // ... and punts it away: game over
    PlayOutcome punt = ended(g, END_DOWN, r, 20);
    punt.kick = KK_PUNT;
    rules_apply(g, punt);
    CHECK_EQ(g.phase, PH_GAME_OVER);
    CHECK_EQ(g.winner, r);
}

TEST(overtime_touchdown_answered_then_sudden_death) {
    GameState g = overtime_start(true);
    int r = 1 - g.possession, k = g.possession;
    ot_touchback(g);
    touchdown_then_kick(g, r);
    CHECK(g.phase != PH_GAME_OVER);
    ot_touchback(g);
    touchdown_then_kick(g, k);
    CHECK(g.phase != PH_GAME_OVER);
    CHECK_EQ(g.score[0], g.score[1]);
    // now any score wins
    ot_touchback(g);
    PlayOutcome fg;
    fg.end = END_FG_GOOD;
    fg.team_with_ball = (int8_t)r;
    fg.kick = KK_FG;
    rules_apply(g, fg);
    CHECK_EQ(g.phase, PH_GAME_OVER);
    CHECK_EQ(g.winner, r);
}

TEST(overtime_second_possession_touchdown_ends_it_without_a_try) {
    GameState g = overtime_start(false);
    int r = 1 - g.possession, k = g.possession;
    ot_touchback(g);
    PlayOutcome fg;
    fg.end = END_FG_GOOD;
    fg.team_with_ball = (int8_t)r;
    fg.kick = KK_FG;
    rules_apply(g, fg);
    ot_touchback(g);
    rules_apply(g, ended(g, END_TD, k, 100));
    CHECK_EQ(g.phase, PH_GAME_OVER);
    CHECK_EQ(g.winner, k);
}

TEST(overtime_defensive_scores_end_it) {
    GameState g = overtime_start(false);
    int r = 1 - g.possession, k = g.possession;
    ot_touchback(g);
    rules_apply(g, ended(g, END_TD, k, 100));   // pick six on the first possession
    CHECK_EQ(g.phase, PH_GAME_OVER);
    CHECK_EQ(g.winner, k);
    GameState s = overtime_start(false);
    r = 1 - s.possession;
    k = s.possession;
    ot_touchback(s);
    rules_apply(s, ended(s, END_DOWN, r, -1));  // safety
    CHECK_EQ(s.phase, PH_GAME_OVER);
    CHECK_EQ(s.winner, k);
}

// -------------------------------------------------------------- penalties
TEST(penalty_catalogue) {
    CHECK_EQ(penalty_yards(PEN_FALSE_START), 5);
    CHECK_EQ(penalty_yards(PEN_HOLDING_OFF), 10);
    CHECK_EQ(penalty_yards(PEN_ROUGHING_PASSER), 15);
    CHECK(penalty_presnap(PEN_OFFSIDE));
    CHECK(!penalty_presnap(PEN_DPI));
    CHECK(penalty_auto_first(PEN_DPI));
    CHECK(penalty_auto_first(PEN_HOLDING_DEF));
    CHECK(!penalty_auto_first(PEN_HOLDING_OFF));
    CHECK(penalty_loss_of_down(PEN_GROUNDING));
    CHECK(penalty_spot_foul(PEN_DPI));
    CHECK(penalty_post_play(PEN_UNSPORTSMANLIKE));
    CHECK_NEAR(penalty_freq_scale(0), 0, 1e-6);
    CHECK(penalty_freq_scale(3) > penalty_freq_scale(2));
    CHECK(penalty_freq_scale(2) > penalty_freq_scale(1));
    for (int t = 0; t < PEN_COUNT; t++) CHECK(penalty_name(t)[0] != 0);
    CHECK_STR(penalty_name(-4), "NONE");
    CHECK_STR(penalty_name(999), "NONE");
}

TEST(presnap_fouls) {
    GameState g = scrimmage(0, 25, 2, 7);
    rules_apply(g, no_play(PEN_FALSE_START, 0));
    CHECK_NEAR(g.los, 20, 1e-4);
    CHECK_EQ(g.down, 2);                 // the down is replayed
    CHECK_NEAR(g.fd, 32, 1e-4);
    CHECK(g.events & EV_PENALTY);
    CHECK(!g.clock_running);
    // half the distance to the goal near the own end zone
    GameState h = scrimmage(0, 4, 1, 10);
    rules_apply(h, no_play(PEN_DELAY_OF_GAME, 0));
    CHECK_NEAR(h.los, 2, 1e-4);
    // offside on 3rd & 3 gives a first down
    GameState d = scrimmage(0, 30, 3, 3);
    rules_apply(d, no_play(PEN_OFFSIDE, 1));
    CHECK_NEAR(d.los, 35, 1e-4);
    CHECK_EQ(d.down, 1);
    CHECK_NEAR(d.fd, 45, 1e-4);
    // encroachment near the goal: half the distance
    GameState e = scrimmage(0, 96, 2, 4);
    rules_apply(e, no_play(PEN_ENCROACHMENT, 1));
    CHECK_NEAR(e.los, 98, 1e-4);
}

TEST(offended_team_accepts_or_declines) {
    // offensive holding on a 12-yard gain: the defense accepts (replay 1st & 20)
    GameState g = scrimmage(0, 25, 1, 10);
    rules_apply(g, with_pen(ended(g, END_DOWN, 0, 37), PEN_HOLDING_OFF, 0));
    CHECK(g.last_pen_accepted);
    CHECK_NEAR(g.los, 15, 1e-4);
    CHECK_EQ(g.down, 1);
    CHECK_NEAR(g.fd, 35, 1e-4);
    CHECK(!(g.events & EV_PEN_DECLINED));
    // holding on a 3rd-down sack: declining leaves 4th & long, so the defense declines
    GameState s = scrimmage(0, 25, 3, 10);
    rules_apply(s, with_pen(ended(s, END_DOWN, 0, 18), PEN_HOLDING_OFF, 0));
    CHECK(!s.last_pen_accepted);
    CHECK(s.events & EV_PEN_DECLINED);
    CHECK_EQ(s.down, 4);
    CHECK_NEAR(s.los, 18, 1e-4);
    // defensive holding on a long gain: the offense declines and keeps the yards
    GameState d = scrimmage(0, 25, 1, 10);
    rules_apply(d, with_pen(ended(d, END_DOWN, 0, 60), PEN_HOLDING_DEF, 1));
    CHECK(d.events & EV_PEN_DECLINED);
    CHECK_NEAR(d.los, 60, 1e-4);
    // ... but accepts it on an incomplete pass: five yards and a first down
    GameState i = scrimmage(0, 25, 3, 10);
    PlayOutcome inc;
    inc.end = END_INCOMPLETE;
    inc.team_with_ball = 0;
    rules_apply(i, with_pen(inc, PEN_HOLDING_DEF, 1));
    CHECK(i.last_pen_accepted);
    CHECK_NEAR(i.los, 30, 1e-4);
    CHECK_EQ(i.down, 1);
    // a defensive foul on an interception: the offense keeps the ball
    GameState t = scrimmage(0, 40, 2, 10);
    rules_apply(t, with_pen(ended(t, END_DOWN, 1, 50), PEN_ROUGHING_PASSER, 1));
    CHECK(t.last_pen_accepted);
    CHECK_EQ(t.possession, 0);
    CHECK_NEAR(t.los, 55, 1e-4);
    CHECK_EQ(t.down, 1);
}

TEST(offensive_pass_interference) {
    // 2nd and 10 at the 40, a 25-yard catch comes back: 10 yards from the
    // previous spot and the down is replayed (2nd and 20)
    GameState g = scrimmage(0, 40, 2, 10);
    rules_apply(g, with_pen(ended(g, END_DOWN, 0, 65), PEN_OPI, 0));
    CHECK(g.last_pen_accepted);
    CHECK_EQ(g.possession, 0);
    CHECK_NEAR(g.los, 30, 1e-4);
    CHECK_EQ(g.down, 2);
    CHECK_NEAR(g.fd, 50, 1e-4);
    CHECK(!(g.events & EV_FIRST_DOWN));
    // intercepted on the same play: the defense keeps the ball and declines
    GameState i = scrimmage(0, 40, 2, 10);
    rules_apply(i, with_pen(ended(i, END_DOWN, 1, 45), PEN_OPI, 0));
    CHECK(!i.last_pen_accepted);
    CHECK(i.events & EV_PEN_DECLINED);
    CHECK_EQ(i.possession, 1);
    // backed up at the 8: half the distance to the goal
    GameState h = scrimmage(0, 8, 1, 10);
    rules_apply(h, with_pen(ended(h, END_DOWN, 0, 30), PEN_OPI, 0));
    CHECK(h.last_pen_accepted);
    CHECK_NEAR(h.los, 4, 1e-4);
    CHECK_EQ(h.down, 1);
}

TEST(spot_fouls_and_half_the_distance) {
    // pass interference 30 yards downfield: ball at the spot, first down
    GameState g = scrimmage(0, 30, 3, 8);
    PlayOutcome inc;
    inc.end = END_INCOMPLETE;
    inc.team_with_ball = 0;
    rules_apply(g, with_pen(inc, PEN_DPI, 1, yl_to_x(g, 0, 60)));
    CHECK_NEAR(g.los, 60, 1e-4);
    CHECK_EQ(g.down, 1);
    CHECK_NEAR(g.fd, 70, 1e-4);
    // interference in the end zone: ball at the 1
    GameState e = scrimmage(0, 80, 2, 10);
    rules_apply(e, with_pen(inc, PEN_DPI, 1, yl_to_x(e, 0, 104)));
    CHECK_NEAR(e.los, 99, 1e-4);
    CHECK_NEAR(e.fd, 100, 1e-4);
    // interference at the line still gains at least a yard
    GameState l = scrimmage(0, 30, 2, 10);
    rules_apply(l, with_pen(inc, PEN_DPI, 1, yl_to_x(l, 0, 29)));
    CHECK_NEAR(l.los, 31, 1e-4);
    // roughing inside the 30: half the distance
    GameState r = scrimmage(0, 90, 3, 10);
    rules_apply(r, with_pen(inc, PEN_ROUGHING_PASSER, 1));
    CHECK_NEAR(r.los, 95, 1e-4);
    CHECK_EQ(r.down, 1);
    // face mask by the defense: 15 yards and a first down
    GameState f = scrimmage(0, 30, 2, 10);
    rules_apply(f, with_pen(ended(f, END_DOWN, 0, 32), PEN_FACEMASK, 1));
    CHECK_NEAR(f.los, 45, 1e-4);
    CHECK_EQ(f.down, 1);
}

TEST(intentional_grounding) {
    // thrown from 4 yards behind the line: 10 yards (the spot is shorter) and loss of down
    GameState g = scrimmage(0, 40, 2, 10);
    PlayOutcome inc;
    inc.end = END_INCOMPLETE;
    inc.team_with_ball = 0;
    rules_apply(g, with_pen(inc, PEN_GROUNDING, 0, yl_to_x(g, 0, 36)));
    CHECK(g.last_pen_accepted);
    CHECK_NEAR(g.los, 30, 1e-4);
    CHECK_EQ(g.down, 3);
    // thrown from 13 yards back: enforced at the spot
    GameState s = scrimmage(0, 40, 2, 10);
    rules_apply(s, with_pen(inc, PEN_GROUNDING, 0, yl_to_x(s, 0, 27)));
    CHECK_NEAR(s.los, 27, 1e-4);
    // on fourth down the loss of down is a turnover on downs
    GameState d = scrimmage(0, 40, 4, 10);
    rules_apply(d, with_pen(inc, PEN_GROUNDING, 0, yl_to_x(d, 0, 35)));
    CHECK(d.events & EV_DOWNS);
    CHECK_EQ(d.possession, 1);
    // grounding from the end zone is a safety
    GameState z = scrimmage(0, 4, 2, 10);
    rules_apply(z, with_pen(inc, PEN_GROUNDING, 0, yl_to_x(z, 0, -3)));
    CHECK(z.events & EV_SAFETY);
    CHECK_EQ(z.score[1], 2);
    CHECK_EQ(z.phase, PH_KICKOFF);
    CHECK_EQ(z.possession, 0);
}

TEST(fouls_after_a_touchdown_move_the_kickoff) {
    // excessive celebration by the scoring team: it kicks off from its 20
    GameState g = scrimmage(0, 90, 1, 10);
    rules_apply(g, with_pen(ended(g, END_TD, 0, 100), PEN_UNSPORTSMANLIKE, 0));
    CHECK_EQ(g.score[0], 6);
    CHECK(g.last_pen_accepted);
    CHECK_EQ(g.phase, PH_PAT);
    PlayOutcome xp;
    xp.end = END_XP_GOOD;
    xp.team_with_ball = 0;
    rules_apply(g, xp);
    CHECK_EQ(g.phase, PH_KICKOFF);
    CHECK_NEAR(g.kick_from, 20, 1e-4);
    // the adjustment is used once
    touchdown_then_kick(g, 0);
    CHECK_NEAR(g.kick_from, 35, 1e-4);
    // by the defense: the scoring team kicks from the 50
    GameState d = scrimmage(0, 90, 1, 10);
    rules_apply(d, with_pen(ended(d, END_TD, 0, 100), PEN_UNSPORTSMANLIKE, 1));
    rules_apply(d, xp);
    CHECK_NEAR(d.kick_from, 50, 1e-4);
    // after a regular play: 15 yards and a first down
    GameState p = scrimmage(0, 30, 3, 9);
    rules_apply(p, with_pen(ended(p, END_DOWN, 0, 33), PEN_UNSPORTSMANLIKE, 1));
    CHECK_NEAR(p.los, 48, 1e-4);
    CHECK_EQ(p.down, 1);
}

TEST(penalty_choice_value_prefers_field_position) {
    GameState a = scrimmage(0, 30), b = scrimmage(0, 60);
    CHECK(rules_value(b, 0) > rules_value(a, 0));
    CHECK(rules_value(b, 1) < rules_value(a, 1));
    GameState c = scrimmage(0, 30, 3, 10), d = scrimmage(0, 30, 1, 10);
    CHECK(rules_value(d, 0) > rules_value(c, 0));
    GameState s = scrimmage(0, 30);
    s.score[0] = 7;
    CHECK(rules_value(s, 0) > rules_value(a, 0));
}

// ------------------------------------------- randomised whole-game invariants
static bool state_ok(const GameState& g, char* why) {
    if (g.phase > PH_GAME_OVER) { strcpy(why, "phase"); return false; }
    if (g.score[0] < 0 || g.score[1] < 0) { strcpy(why, "score"); return false; }
    if (g.timeouts[0] > 3 || g.timeouts[1] > 3) { strcpy(why, "timeouts"); return false; }
    if (g.phase == PH_GAME_OVER) {
        int w = g.score[0] == g.score[1] ? -1 : (g.score[0] > g.score[1] ? 0 : 1);
        if (g.winner != w) { strcpy(why, "winner"); return false; }
        return true;
    }
    if (g.possession < 0 || g.possession > 1) { strcpy(why, "possession"); return false; }
    if (g.quarter < 1 || g.clock < 0 || g.clock > g.qtr_len + 0.01f) { strcpy(why, "clock"); return false; }
    if (g.phase == PH_PLAY) {
        if (g.down < 1 || g.down > 4) { strcpy(why, "down"); return false; }
        if (g.los <= 0 || g.los >= 100) { sprintf(why, "los %.2f", g.los); return false; }
        if (g.fd <= g.los || g.fd > 100) { strcpy(why, "fd"); return false; }
    }
    if (g.phase == PH_PAT && (g.los < 1 || g.los > 99)) { strcpy(why, "pat los"); return false; }
    if (g.phase == PH_KICKOFF && (g.kick_from < 15 || g.kick_from > 50)) { strcpy(why, "kick_from"); return false; }
    return true;
}

// plays one randomised game; returns the number of plays (or -1 on a broken invariant)
static int random_game(uint32_t seed, int qtr_len, bool playoff, GameState& g, char* why) {
    Rng rng(seed);
    rules_init(g, qtr_len, (int)(seed & 1), playoff, seed);
    for (int plays = 0; plays < 4000; plays++) {
        if (!state_ok(g, why)) return -1;
        if (g.phase == PH_GAME_OVER) return plays;
        int off = g.possession, def = 1 - off;
        PlayOutcome o;
        o.team_with_ball = (int8_t)off;
        if (g.phase == PH_KICKOFF) {
            float r = rng.unit();
            if (r < 0.45f) { o.end = END_KICK_TOUCHBACK; o.team_with_ball = (int8_t)def; }
            else if (r < 0.48f) { o.end = END_OOB; o.kick_oob = true; o.team_with_ball = (int8_t)def; o.spot_x = 50; }
            else if (r < 0.50f) o = ended(g, END_TD, def, 100);
            else o = ended(g, END_DOWN, def, rng.frange(8, 45));
            o.kick = KK_KICKOFF;
            rules_tick(g, rng.frange(3, 7));
        } else if (g.phase == PH_PAT) {
            if (rng.chance(0.15f)) rules_set_pat(g, true);
            if (rng.chance(0.03f)) {
                o = no_play(PEN_FALSE_START, off);
            } else if (g.pat_two) {
                o = rng.chance(0.5f) ? ended(g, END_TD, off, 100) : ended(g, END_DOWN, off, 99);
            } else {
                o.end = rng.chance(0.94f) ? END_XP_GOOD : END_XP_MISS;
                o.kick = KK_FG;
            }
        } else {
            rules_runoff(g, rules_huddle_runoff(g));
            if (g.phase != PH_PLAY) continue;   // the game ended during the runoff
            if (rng.chance(0.02f) && g.timeouts[def] > 0) rules_timeout(g, def);
            if (rng.chance(0.04f)) {
                static const int pre[4] = {PEN_FALSE_START, PEN_OFFSIDE, PEN_DELAY_OF_GAME, PEN_ENCROACHMENT};
                int t = pre[rng.range(0, 3)];
                rules_apply(g, no_play(t, (t == PEN_OFFSIDE || t == PEN_ENCROACHMENT) ? def : off));
                continue;
            }
            float togo = g.fd - g.los;
            rules_tick(g, rng.frange(2, 9));
            if (g.down == 4 && togo > 2) {
                if (g.los >= 62) {
                    o.end = rng.chance(0.8f) ? END_FG_GOOD : END_FG_MISS;
                    o.kick = KK_FG;
                    o.kick_spot_x = yl_to_x(g, off, g.los - 7);
                } else {
                    float land = g.los + rng.frange(30, 50);
                    if (land >= 100) { o.end = END_KICK_TOUCHBACK; o.team_with_ball = (int8_t)def; }
                    else o = ended(g, END_DOWN, def, 100 - land + rng.frange(0, 12));
                    o.kick = KK_PUNT;
                }
            } else {
                float r = rng.unit();
                if (r < 0.3f) {
                    o.end = END_INCOMPLETE;
                } else if (r < 0.33f) {
                    o = ended(g, END_DOWN, def, rng.frange(-5, 99));
                    o.turnover = true;
                    o.gained_in_endzone = rng.chance(0.5f);
                } else {
                    float yl = g.los + rng.gauss() * 14 + 4;
                    o = ended(g, rng.chance(0.15f) ? END_OOB : END_DOWN, off, yl);
                    if (yl >= 100) o.end = END_TD;
                }
                if (rng.chance(0.05f)) {
                    static const int live[6] = {PEN_HOLDING_OFF, PEN_HOLDING_DEF, PEN_DPI, PEN_ROUGHING_PASSER, PEN_GROUNDING, PEN_FACEMASK};
                    int t = live[rng.range(0, 5)];
                    bool by_off = t == PEN_HOLDING_OFF || t == PEN_GROUNDING;
                    o = with_pen(o, t, by_off ? off : def, yl_to_x(g, off, g.los + rng.frange(-12, 30)));
                }
            }
        }
        rules_apply(g, o);
    }
    strcpy(why, "game never ended");
    return -1;
}

TEST(randomised_games_always_finish_in_a_valid_state) {
    static const int lens[5] = {60, 120, 240, 480, 720};
    int finished = 0, overtime = 0, ties = 0, playoff_ties = 0;
    for (uint32_t s = 1; s <= 600; s++) {
        char why[64] = "";
        bool playoff = (s % 3) == 0;
        GameState g;
        int n = random_game(s * 2654435761u, lens[s % 5], playoff, g, why);
        if (n < 0) {
            CHECK(n >= 0);
            printf("        seed %u (quarter %d, %d-%d): %s\n", (unsigned)s, g.quarter, g.score[0], g.score[1], why);
            break;
        }
        finished++;
        if (g.quarter >= 5) overtime++;
        if (g.winner < 0) (playoff ? playoff_ties : ties)++;
    }
    CHECK_EQ(finished, 600);
    CHECK(overtime > 0);          // the random games do reach overtime ...
    CHECK_EQ(playoff_ties, 0);    // ... and playoff games never end tied
    CHECK(ties < overtime);
}

// ---------------------------------------------------------- officiating
// Fouls come from what players do (a beaten blocker grabs, a defender plays
// through a receiver, a lineman jumps...). Over a batch of CPU-vs-CPU games at
// the normal penalty setting every behaviour-based foul must actually be
// called, at believable rates for games of about 68 snaps.
TEST(behaviour_based_fouls_are_called_in_real_games) {
    fixture::init_engine();
    const int GAMES = 40;
    long called[PEN_COUNT] = {0};
    static Match m;
    for (int g = 0; g < GAMES; g++) {
        fixture::start_cpu_match(m, g % 32, (g * 7 + 5) % 32, 240, 9000 + g);
        int prev_phase = -1;
        for (long k = 0; k < 400000 && m.phase != MP_OVER; k++) {
            fixture::step(m);
            if (m.phase == MP_RESULT && prev_phase != MP_RESULT && (m.gs.events & EV_PENALTY)) {
                CHECK(m.gs.last_pen.type > PEN_NONE && m.gs.last_pen.type < PEN_COUNT);
                called[m.gs.last_pen.type]++;
            }
            prev_phase = m.phase;
        }
        CHECK_EQ(m.phase, MP_OVER);
    }
    const int behaviour[] = {PEN_FALSE_START, PEN_OFFSIDE, PEN_HOLDING_OFF, PEN_HOLDING_DEF, PEN_DPI, PEN_OPI,
                             PEN_ROUGHING_PASSER, PEN_FACEMASK, PEN_UNSPORTSMANLIKE};
    for (size_t i = 0; i < sizeof behaviour / sizeof behaviour[0]; i++) {
        int t = behaviour[i];
        if (!(called[t] >= 1)) printf("    never called: %s\n", penalty_name(t));
        CHECK(called[t] >= 1);
        CHECK(called[t] <= GAMES * 3 / 2);   // at most 1.5 per game of any one foul
    }
    // a sensible CPU quarterback escapes the pocket instead of grounding it
    CHECK(called[PEN_GROUNDING] <= GAMES / 10);
    long total = 0;
    for (int t = 1; t < PEN_COUNT; t++) total += called[t];
    CHECK(total >= GAMES * 1 && total <= GAMES * 5);   // 1..5 flags per game in all
}

// First and 10 at the offense's 40 with the user on `user_team`; returns once
// both calls are in and the teams are set at the line (MP_PRESNAP).
static bool user_at_the_line(Match& m, int user_team, uint32_t seed) {
    fixture::start_match(m, 5, 20, 240, seed, user_team, 2);
    m.gs.phase = PH_PLAY;
    m.gs.possession = 0;
    m.gs.los = 40;
    m.gs.fd = 50;
    m.gs.down = 1;
    m.gs.clock_running = false;
    for (int i = 0; i < 600 && m.phase != MP_PRESNAP; i++) {
        if (m.needs_user_call()) {
            PlayCall c;
            memset(&c, 0, sizeof c);
            c.kind = CALL_PLAY;
            c.off_play = (int16_t)fixture::find_off_play("FOUR VERTS");
            c.def_play = 0;
            m.submit_call(c);
        }
        fixture::step(m);
    }
    return m.phase == MP_PRESNAP;
}

// steps until the next play call, returning the foul that was enforced
static int enforced_foul(Match& m) {
    int foul = PEN_NONE;
    for (int i = 0; i < 900 && m.phase != MP_CALL; i++) {
        fixture::step(m);
        if (m.phase == MP_RESULT && (m.gs.events & EV_PENALTY)) foul = m.gs.last_pen.type;
    }
    return foul;
}

TEST(the_play_clock_runs_out_on_a_user_who_never_snaps) {
    static Match m;
    CHECK(user_at_the_line(m, 0, 61));
    CHECK_EQ(enforced_foul(m), PEN_DELAY_OF_GAME);
    CHECK_EQ(m.phase, MP_CALL);
    CHECK_NEAR(m.gs.los, 35, 1e-3);      // 5 yards back, down replayed: 1st and 15
    CHECK_EQ(m.gs.down, 1);
    CHECK_NEAR(m.gs.fd, 50, 1e-3);
}

TEST(a_user_defender_across_the_line_before_the_snap) {
    static Match m;
    static const Key dirs[4] = {K_UP, K_DOWN, K_LEFT, K_RIGHT};
    // wide of the line: offside. Over the ball: encroachment (contact with a lineman).
    const float lateral[2] = {9.0f, 0.4f};
    const int want[2] = {PEN_OFFSIDE, PEN_ENCROACHMENT};
    for (int c = 0; c < 2; c++) {
        CHECK(user_at_the_line(m, 1, 70 + c));
        CHECK(m.user_idx >= DEF0);
        // the arrows move relative to the camera: try each until he crosses
        for (int k = 0; k < 4 && m.pen.type == PEN_NONE && m.phase == MP_PRESNAP; k++) {
            m.fp[m.user_idx].p = m.world(0.3f, lateral[c]);
            input::inject(dirs[k], true);
            for (int s2 = 0; s2 < 8 && m.pen.type == PEN_NONE; s2++) fixture::step(m);
            input::inject(dirs[k], false);
            fixture::step(m);
        }
        CHECK_EQ(m.pen.type, want[c]);
        CHECK_EQ(enforced_foul(m), want[c]);
        CHECK_NEAR(m.gs.los, 45, 1e-3);   // 5 yards for the offense: 1st and 5
        CHECK_EQ(m.gs.down, 1);
        CHECK_EQ(m.gs.possession, 0);
    }
}

// Difficulty changes only the CPU's defenders: on HARD they react to the snap
// sooner, on EASY they are slower against a user offense. A user's own defense
// reacts the same at every level.
TEST(difficulty_changes_only_the_cpu_defense_reactions) {
    static Match m;
    for (int side = 0; side < 2; side++) {           // 0: user offense, 1: user defense
        static float react[3][NFP];
        for (int d = 0; d < 3; d++) {
            CHECK(user_at_the_line(m, side, 90));   // same seed: the same snap each time
            CHECK_EQ(m.user_on_offense, side == 0);
            m.cfg.difficulty = d;
            m.snap();
            for (int i = DEF0; i < NFP; i++) react[d][i] = m.fp[i].react;
        }
        int checked = 0;
        for (int i = DEF0; i < NFP; i++) {
            if (m.fp[i].pid < 0) continue;
            CHECK(react[1][i] > 0.1f);
            if (side == 0) {
                CHECK_NEAR(react[2][i], react[1][i] * 0.8f, 1e-5);
                CHECK_NEAR(react[0][i], react[1][i] * 1.35f, 1e-5);
            } else {
                CHECK_NEAR(react[2][i], react[1][i], 1e-6);
                CHECK_NEAR(react[0][i], react[1][i], 1e-6);
            }
            checked++;
        }
        CHECK_EQ(checked, 11);
    }
}

RG_TEST_MAIN("football_rules_tests")
