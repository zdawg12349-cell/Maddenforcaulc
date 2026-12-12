// Football rules engine: downs, distance, scoring, possession, kicks, clock,
// two-minute warning, quarters, overtime and penalty enforcement.
// Pure logic, no rendering: exercised directly by tests/football_rules_tests.cpp.
#pragma once
#include "penalties.h"

enum GamePhase { PH_KICKOFF, PH_PLAY, PH_PAT, PH_GAME_OVER };

enum PlayEnd {
    END_DOWN,            // ball carrier down / tackled / knee in the field of play
    END_OOB,             // ball carrier (or loose ball) out of bounds
    END_INCOMPLETE,      // forward pass incomplete (or spike)
    END_TD,              // team_with_ball carried / caught the ball into the opponent end zone
    END_FG_GOOD, END_FG_MISS,
    END_XP_GOOD, END_XP_MISS,
    END_KICK_TOUCHBACK,  // kickoff / punt dead in or through the receiving end zone
    END_NO_PLAY          // dead-ball (pre-snap) penalty, no play
};
enum KickKind { KK_NONE, KK_KICKOFF, KK_PUNT, KK_FG };

struct PlayOutcome {
    uint8_t end;
    int8_t team_with_ball;      // team holding the ball when it became dead
    float spot_x;               // world x of the dead-ball spot
    bool possession_changed;    // INT, fumble recovered by the other team, kick received
    bool turnover;              // counts as a turnover (INT / lost fumble)
    uint8_t kick;               // KickKind of this play
    bool gained_in_endzone;     // possession gained inside the team's own end zone (INT / kick)
    bool kick_oob;              // kickoff out of bounds untouched
    float kick_spot_x;          // where a field goal was kicked from (missed FG spot)
    Penalty pen;
    PlayOutcome()
        : end(END_DOWN), team_with_ball(0), spot_x(0), possession_changed(false), turnover(false), kick(KK_NONE),
          gained_in_endzone(false), kick_oob(false), kick_spot_x(0) {}
};

enum GameEvent {
    EV_TD = 1 << 0, EV_FG = 1 << 1, EV_FG_MISS = 1 << 2, EV_XP = 1 << 3, EV_XP_MISS = 1 << 4, EV_2PT = 1 << 5,
    EV_2PT_FAIL = 1 << 6, EV_SAFETY = 1 << 7, EV_TOUCHBACK = 1 << 8, EV_FIRST_DOWN = 1 << 9, EV_TURNOVER = 1 << 10,
    EV_DOWNS = 1 << 11, EV_TWO_MIN = 1 << 12, EV_END_QTR = 1 << 13, EV_HALFTIME = 1 << 14, EV_GAME_OVER = 1 << 15,
    EV_OVERTIME = 1 << 16, EV_PENALTY = 1 << 17, EV_PEN_DECLINED = 1 << 18, EV_INCOMPLETE = 1 << 19,
    EV_KICK_RECEIVED = 1 << 20, EV_DEF_SCORE = 1 << 21
};

struct GameState {
    int16_t score[2];
    uint8_t quarter;            // 1..4, 5+ = overtime periods
    float clock;                // seconds left in the period
    uint16_t qtr_len;           // seconds per regulation quarter
    int8_t possession;          // team with the ball (kicking team during PH_KICKOFF)
    uint8_t down;
    float los;                  // line of scrimmage: yardline from possession's own goal (0..100)
    float fd;                   // first-down line (yardline), 100 = goal to go
    uint8_t timeouts[2];
    bool clock_running;         // clock runs until the next snap
    bool twomin_pending;        // two-minute warning crossed during the current play
    bool twomin_done;           // already given this half
    bool qtr_expired;           // clock reached 0:00 during the last play
    uint8_t phase;
    float kick_from;            // kickoff yardline (kicking team)
    bool safety_kick;           // free kick after a safety
    int8_t opening_receiver;
    bool playoff;
    uint8_t ot_completed[2];    // completed overtime possessions per team
    int8_t winner;              // after PH_GAME_OVER: 0/1, -1 tie
    uint32_t events;            // GameEvent bits of the last update
    uint32_t rng;
    float last_gain;            // yards gained on the last play (for the HUD)
    Penalty last_pen;
    bool last_pen_accepted;
    int8_t pat_two;             // PAT kind for the current try (0 kick, 1 two-point)
    int8_t last_scorer;
    int8_t kick_adj;            // yards added to the next kickoff spot (a foul after a touchdown)
};

float team_dir(const GameState& g, int team);          // +1 when the team attacks +x
float yl_to_x(const GameState& g, int team, float yl);
float x_to_yl(const GameState& g, int team, float x);
float los_x(const GameState& g);                       // world x of the line of scrimmage
float fd_x(const GameState& g);

void rules_init(GameState& g, int qtr_len_s, int opening_receiver, bool playoff, uint32_t seed);
void rules_tick(GameState& g, float dt);               // live-play clock
float rules_huddle_runoff(const GameState& g);         // seconds that run off between plays
void rules_runoff(GameState& g, float seconds);        // runs the clock before the snap
bool rules_timeout(GameState& g, int team);
void rules_set_pat(GameState& g, bool two_point);
void rules_apply(GameState& g, const PlayOutcome& o);
int rules_value(const GameState& g, int team);         // situation value used for penalty choices
void rules_end_period(GameState& g);                   // called when time expires (exposed for tests)

const char* ordinal(int n);                            // "1ST".."4TH"
void down_str(const GameState& g, char* buf, size_t n); // "3RD & 6", "1ST & GOAL"
void clock_str(float secs, char* buf, size_t n);        // "02:45"
void spot_str(const GameState& g, const char* own, const char* opp, char* buf, size_t n);
const char* quarter_str(int q);                         // "1ST".."4TH","OT","2OT"
