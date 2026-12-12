#include "rules.h"

static const float KICKOFF_TOUCHBACK = 25.0f;
static const float PUNT_TOUCHBACK = 20.0f;
static const float INT_TOUCHBACK = 20.0f;

float team_dir(const GameState& g, int team) {
    // home attacks +x in odd periods, teams switch ends every period
    bool home_pos = (g.quarter & 1) != 0;
    return (team == 0) == home_pos ? 1.0f : -1.0f;
}
float yl_to_x(const GameState& g, int team, float yl) { return team_dir(g, team) > 0 ? yl : 100.0f - yl; }
float x_to_yl(const GameState& g, int team, float x) { return team_dir(g, team) > 0 ? x : 100.0f - x; }
float los_x(const GameState& g) { return yl_to_x(g, g.possession, g.phase == PH_KICKOFF ? g.kick_from : g.los); }
float fd_x(const GameState& g) { return yl_to_x(g, g.possession, g.fd); }

static uint32_t next_rand(GameState& g) {
    uint32_t x = g.rng ? g.rng : 0x2545F491u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    g.rng = x;
    return x;
}

static float ot_length(const GameState& g) {
    float l = g.qtr_len * 2.0f / 3.0f;
    return l < 40 ? 40 : l;
}

static void setup_kickoff(GameState& g, int kicking, float from) {
    g.phase = PH_KICKOFF;
    g.possession = (int8_t)kicking;
    g.kick_from = from;
    g.down = 1;
    g.los = from;
    g.fd = from + 10;
    g.clock_running = false;
}

static void first_down(GameState& g, int team, float yl) {
    g.possession = (int8_t)team;
    g.los = rg_clamp(yl, 1.0f, 99.0f);
    g.down = 1;
    g.fd = rg_min(g.los + 10.0f, 100.0f);
}

void rules_init(GameState& g, int qtr_len_s, int opening_receiver, bool playoff, uint32_t seed) {
    memset((void*)&g, 0, sizeof g);
    g.quarter = 1;
    g.qtr_len = (uint16_t)rg_clamp(qtr_len_s, 30, 900);
    g.clock = g.qtr_len;
    g.timeouts[0] = g.timeouts[1] = 3;
    g.opening_receiver = (int8_t)opening_receiver;
    g.playoff = playoff;
    g.winner = -1;
    g.rng = seed ? seed : 0x12345u;
    g.last_scorer = -1;
    setup_kickoff(g, 1 - opening_receiver, 35);
}

void rules_tick(GameState& g, float dt) {
    if (g.phase == PH_GAME_OVER || g.qtr_expired) return;
    float before = g.clock;
    g.clock -= dt;
    if ((g.quarter == 2 || g.quarter == 4) && !g.twomin_done && before > 120.0f && g.clock <= 120.0f) {
        g.twomin_pending = true;
        g.twomin_done = true;
    }
    if (g.clock <= 0) {
        g.clock = 0;
        g.qtr_expired = true;
    }
}

float rules_huddle_runoff(const GameState& g) {
    if (!g.clock_running || g.phase != PH_PLAY) return 0;
    return rg_clamp(g.qtr_len * 0.075f, 8.0f, 28.0f);
}

static void check_ot_end(GameState& g);

void rules_runoff(GameState& g, float s) {
    if (s <= 0 || g.phase == PH_GAME_OVER || !g.clock_running) return;
    bool twomin_q = (g.quarter == 2 || g.quarter == 4) && !g.twomin_done;
    if (twomin_q && g.clock > 120.0f && g.clock - s <= 120.0f) {
        g.clock = 120.0f;
        g.twomin_done = true;
        g.clock_running = false;
        g.events |= EV_TWO_MIN;
        return;
    }
    g.clock -= s;
    if (g.clock <= 0) {
        g.clock = 0;
        rules_end_period(g);
    }
}

bool rules_timeout(GameState& g, int team) {
    if (team < 0 || team > 1 || g.timeouts[team] == 0 || g.phase == PH_GAME_OVER) return false;
    g.timeouts[team]--;
    g.clock_running = false;
    return true;
}

void rules_set_pat(GameState& g, bool two) {
    if (g.phase != PH_PAT) return;
    g.pat_two = two ? 1 : 0;
    g.los = two ? 98.0f : 85.0f;
    g.fd = 100;
    g.down = 1;
}

int rules_value(const GameState& g, int team) {
    int other = 1 - team;
    float v = 15.0f * (g.score[team] - g.score[other]);
    if (g.phase == PH_GAME_OVER) return (int)(v * 10);
    if (g.phase == PH_PAT) {
        v += g.possession == team ? 6.0f : -6.0f;
        return (int)v;
    }
    if (g.phase == PH_KICKOFF) {
        v += g.possession == team ? -25.0f : 25.0f;
        return (int)v;
    }
    float s = g.los + 20.0f - 3.0f * (g.down - 1) - 0.5f * (g.fd - g.los);
    if (g.down >= 4) s -= 6.0f;
    v += g.possession == team ? s : -s;
    return (int)v;
}

// ---------------------------------------------------------------- period
void rules_end_period(GameState& g) {
    g.qtr_expired = false;
    g.twomin_pending = false;
    g.events |= EV_END_QTR;
    g.clock_running = false;
    if (g.quarter == 1 || g.quarter == 3) {
        g.quarter++;
        g.clock = g.qtr_len;
        if (g.quarter == 3) g.twomin_done = false;
        return;
    }
    if (g.quarter == 2) {
        g.events |= EV_HALFTIME;
        g.quarter = 3;
        g.clock = g.qtr_len;
        g.timeouts[0] = g.timeouts[1] = 3;
        g.twomin_done = false;
        setup_kickoff(g, g.opening_receiver, 35);
        return;
    }
    if (g.score[0] != g.score[1]) {
        g.phase = PH_GAME_OVER;
        g.winner = g.score[0] > g.score[1] ? 0 : 1;
        g.events |= EV_GAME_OVER;
        return;
    }
    if (g.quarter >= 5 && !g.playoff) {   // regular-season overtime ends tied
        g.phase = PH_GAME_OVER;
        g.winner = -1;
        g.events |= EV_GAME_OVER;
        return;
    }
    if (g.quarter == 4) {
        g.events |= EV_OVERTIME;
        g.quarter = 5;
        g.clock = ot_length(g);
        g.timeouts[0] = g.timeouts[1] = 2;
        g.ot_completed[0] = g.ot_completed[1] = 0;
        int receiver = (int)(next_rand(g) >> 7) & 1;
        setup_kickoff(g, 1 - receiver, 35);
        return;
    }
    // playoff: another overtime period, play continues
    g.events |= EV_OVERTIME;
    g.quarter++;
    g.clock = ot_length(g);
    g.timeouts[0] = g.timeouts[1] = 2;
}

// Overtime: both teams get a possession, then sudden death. A defensive
// score always ends it.
static void check_ot_end(GameState& g) {
    if (g.quarter < 5 || g.phase == PH_GAME_OVER) return;
    if (g.score[0] == g.score[1]) return;
    int lead = g.score[0] > g.score[1] ? 0 : 1, trail = 1 - lead;
    bool sudden = g.ot_completed[0] >= 1 && g.ot_completed[1] >= 1;
    int next_ball = g.phase == PH_KICKOFF ? 1 - g.possession : g.possession;
    if (sudden || (g.ot_completed[trail] >= 1 && next_ball != trail) || (g.events & EV_DEF_SCORE)) {
        g.phase = PH_GAME_OVER;
        g.winner = (int8_t)lead;
        g.events |= EV_GAME_OVER;
    }
}

static void ot_complete(GameState& g, int team) {
    if (g.quarter >= 5 && g.ot_completed[team] < 250) g.ot_completed[team]++;
}

// ------------------------------------------------------------- results
static void score_td(GameState& g, int team, int offense_at_snap) {
    g.score[team] += 6;
    g.events |= EV_TD;
    g.last_scorer = (int8_t)team;
    if (team != offense_at_snap) {
        g.events |= EV_DEF_SCORE;
        ot_complete(g, offense_at_snap);
    }
    g.phase = PH_PAT;
    g.possession = (int8_t)team;
    g.pat_two = 0;
    g.los = 85;
    g.fd = 100;
    g.down = 1;
    g.clock_running = false;
    if (g.quarter >= 5) {
        // a touchdown that puts the scoring team ahead after the other team
        // has had its possession ends the game without a try
        int other = 1 - team;
        if (g.score[team] > g.score[other] && (g.ot_completed[other] >= 1 || (g.events & EV_DEF_SCORE))) {
            g.phase = PH_GAME_OVER;
            g.winner = (int8_t)team;
            g.events |= EV_GAME_OVER;
        }
    }
}

static void score_safety(GameState& g, int conceding) {
    int scorer = 1 - conceding;
    g.score[scorer] += 2;
    g.events |= EV_SAFETY;
    g.last_scorer = (int8_t)scorer;
    if (g.quarter >= 5) {
        g.events |= EV_DEF_SCORE;
        ot_complete(g, conceding);
    }
    setup_kickoff(g, conceding, 20);
    g.safety_kick = true;
}

// Applies a play result without considering penalties.
static void apply_result(GameState& g, const PlayOutcome& o) {
    int off = g.possession;          // offense (or kicking team) at the snap
    int tb = o.team_with_ball;
    g.last_gain = 0;
    g.safety_kick = false;

    if (g.phase == PH_PAT) {
        int scorer = off;
        if (o.end == END_XP_GOOD) { g.score[off] += 1; g.events |= EV_XP; }
        else if (o.end == END_XP_MISS) g.events |= EV_XP_MISS;
        else if (o.end == END_TD && tb == off && g.pat_two) { g.score[off] += 2; g.events |= EV_2PT; }
        else if (o.end == END_TD && tb != off) { g.score[tb] += 2; g.events |= EV_2PT_FAIL; }   // defensive return
        else g.events |= g.pat_two ? EV_2PT_FAIL : EV_XP_MISS;
        ot_complete(g, scorer);
        // a foul after the touchdown is enforced on the kickoff
        setup_kickoff(g, scorer, rg_clamp(35.0f + g.kick_adj, 15.0f, 50.0f));
        g.kick_adj = 0;
        check_ot_end(g);
        return;
    }

    if (g.phase == PH_KICKOFF || o.kick == KK_PUNT) {
        int kicking = off, receiving = 1 - off;
        g.phase = PH_PLAY;
        g.events |= EV_KICK_RECEIVED;
        if (o.kick_oob) { first_down(g, receiving, 40); ot_complete(g, kicking); check_ot_end(g); return; }
        if (o.end == END_KICK_TOUCHBACK) {
            first_down(g, receiving, o.kick == KK_PUNT ? PUNT_TOUCHBACK : KICKOFF_TOUCHBACK);
            g.events |= EV_TOUCHBACK;
            if (o.kick == KK_PUNT) ot_complete(g, kicking);
            check_ot_end(g);
            return;
        }
        float yl = x_to_yl(g, tb, o.spot_x);
        if (o.end == END_TD || yl >= 100.0f) {
            if (o.kick == KK_PUNT && tb == receiving) ot_complete(g, kicking);
            score_td(g, tb, tb == receiving ? receiving : kicking);
            if (tb == receiving) g.events &= ~EV_DEF_SCORE;   // return TD is not a defensive score
            return;
        }
        if (yl <= 0.0f) {
            if (o.gained_in_endzone) {
                first_down(g, tb, o.kick == KK_PUNT ? PUNT_TOUCHBACK : KICKOFF_TOUCHBACK);
                g.events |= EV_TOUCHBACK;
            } else {
                score_safety(g, tb);
                return;
            }
        } else {
            first_down(g, tb, yl);
        }
        if (o.kick == KK_PUNT && tb == receiving) ot_complete(g, kicking);
        g.clock_running = false;
        check_ot_end(g);
        return;
    }

    if (o.end == END_FG_GOOD) {
        g.score[off] += 3;
        g.events |= EV_FG;
        g.last_scorer = (int8_t)off;
        ot_complete(g, off);
        setup_kickoff(g, off, 35);
        check_ot_end(g);
        return;
    }
    if (o.end == END_FG_MISS) {
        float spot = x_to_yl(g, off, o.kick_spot_x);
        g.events |= EV_FG_MISS;
        ot_complete(g, off);
        first_down(g, 1 - off, rg_max(100.0f - spot, 20.0f));
        g.clock_running = false;
        check_ot_end(g);
        return;
    }

    if (o.end == END_INCOMPLETE) {
        g.events |= EV_INCOMPLETE;
        g.clock_running = false;
        g.down++;
        if (g.down > 4) {
            g.events |= EV_DOWNS;
            ot_complete(g, off);
            first_down(g, 1 - off, 100.0f - g.los);
        }
        check_ot_end(g);
        return;
    }

    float yl = x_to_yl(g, tb, o.spot_x);
    if (o.end == END_TD || yl >= 100.0f) {
        if (tb != off) { g.events |= EV_TURNOVER; }
        score_td(g, tb, off);
        return;
    }
    if (yl <= 0.0f) {
        if (tb != off && o.gained_in_endzone) {
            g.events |= EV_TURNOVER | EV_TOUCHBACK;
            ot_complete(g, off);
            first_down(g, tb, INT_TOUCHBACK);
            g.clock_running = false;
            check_ot_end(g);
            return;
        }
        if (tb != off) ot_complete(g, off);
        score_safety(g, tb);
        check_ot_end(g);
        return;
    }

    if (tb != off) {   // turnover
        g.events |= EV_TURNOVER;
        ot_complete(g, off);
        first_down(g, tb, yl);
        g.clock_running = false;
        check_ot_end(g);
        return;
    }

    g.last_gain = yl - g.los;
    if (yl >= g.fd) {
        first_down(g, off, yl);
        g.events |= EV_FIRST_DOWN;
    } else {
        g.los = yl;
        g.down++;
        if (g.down > 4) {
            g.events |= EV_DOWNS;
            ot_complete(g, off);
            first_down(g, 1 - off, 100.0f - yl);
            g.clock_running = false;
            check_ot_end(g);
            return;
        }
    }
    // clock: in-bounds plays keep it running; out of bounds stops it only
    // late in a half (otherwise it restarts when the ball is spotted)
    if (o.end == END_OOB) {
        bool late = (g.quarter == 2 && g.clock <= 120) || (g.quarter >= 4 && g.clock <= 300) || g.quarter >= 5;
        g.clock_running = !late;
    } else {
        g.clock_running = true;
    }
}

static void apply_penalty(GameState& g, const PlayOutcome& o) {
    const Penalty& p = o.pen;
    int off = g.possession;
    int yards = penalty_yards(p.type);
    g.last_gain = 0;
    if (p.team == off) {
        if (penalty_loss_of_down(p.type)) {
            float spot = x_to_yl(g, off, p.spot_x);
            if (penalty_spot_foul(p.type) && spot <= 0.0f && g.phase == PH_PLAY) {
                score_safety(g, off);   // grounding from the end zone
                return;
            }
            float nl = rg_min(g.los - rg_min((float)yards, g.los * 0.5f), spot);
            g.los = rg_max(nl, 1.0f);
            g.down++;
            if (g.down > 4) {
                g.events |= EV_DOWNS;
                ot_complete(g, off);
                first_down(g, 1 - off, 100.0f - g.los);
            }
        } else {
            g.los = rg_max(1.0f, g.los - rg_min((float)yards, g.los * 0.5f));
        }
    } else {
        if (penalty_spot_foul(p.type)) {
            float spot = x_to_yl(g, off, p.spot_x);
            g.los = spot >= 100.0f ? 99.0f : rg_max(g.los + 1.0f, spot);
        } else {
            g.los = rg_min(99.0f, g.los + rg_min((float)yards, (100.0f - g.los) * 0.5f));
        }
        if (g.phase == PH_PLAY && (penalty_auto_first(p.type) || g.los >= g.fd)) {
            g.down = 1;
            g.fd = rg_min(g.los + 10.0f, 100.0f);
            g.events |= EV_FIRST_DOWN;
        }
    }
    if (g.phase == PH_PAT) { g.down = 1; g.fd = 100; }
    g.clock_running = false;
}

void rules_apply(GameState& g, const PlayOutcome& o) {
    g.events = 0;
    g.last_pen = o.pen;
    g.last_pen_accepted = false;
    if (g.phase == PH_GAME_OVER) return;

    if (o.end == END_NO_PLAY) {
        if (o.pen.type != PEN_NONE) {
            apply_penalty(g, o);
            g.events |= EV_PENALTY;
            g.last_pen_accepted = true;
        }
        if (g.twomin_pending) { g.twomin_pending = false; g.events |= EV_TWO_MIN; g.clock_running = false; }
        // time can only have expired before a try or an untimed down: that
        // down is still played after a dead-ball foul
        return;
    }

    bool live_pen = o.pen.type != PEN_NONE && !penalty_post_play(o.pen.type) && g.phase != PH_KICKOFF;
    bool untimed_down = false;
    if (live_pen) {
        int off_at_snap = g.possession;
        GameState acc = g, dec = g;
        apply_penalty(acc, o);
        acc.events |= EV_PENALTY;
        apply_result(dec, o);
        int offended = 1 - o.pen.team;
        if (rules_value(acc, offended) > rules_value(dec, offended)) {
            g = acc;
            g.last_pen_accepted = true;
            // a period cannot end on an accepted defensive foul: one untimed down
            untimed_down = o.pen.team != off_at_snap && g.phase == PH_PLAY;
        } else {
            g = dec;
            g.events |= EV_PENALTY | EV_PEN_DECLINED;
        }
    } else {
        apply_result(g, o);
        if (o.pen.type != PEN_NONE && penalty_post_play(o.pen.type) && g.phase != PH_GAME_OVER) {
            g.events |= EV_PENALTY;
            g.last_pen_accepted = true;
            int yards = penalty_yards(o.pen.type);
            if (g.phase == PH_KICKOFF) {
                // enforced on the kickoff
                g.kick_from += (o.pen.team == g.possession) ? -yards : yards;
                g.kick_from = rg_clamp(g.kick_from, 15.0f, 50.0f);
                g.los = g.kick_from;
            } else if (g.phase == PH_PAT) {
                // after a touchdown: moves the ensuing kickoff
                g.kick_adj = (int8_t)((o.pen.team == g.possession) ? -yards : yards);
            } else if (g.phase == PH_PLAY) {
                if (o.pen.team == g.possession) g.los = rg_max(1.0f, g.los - rg_min((float)yards, g.los * 0.5f));
                else {
                    g.los = rg_min(99.0f, g.los + rg_min((float)yards, (100.0f - g.los) * 0.5f));
                    g.down = 1;
                    g.fd = rg_min(g.los + 10.0f, 100.0f);
                }
                g.clock_running = false;
            }
        }
    }
    g.last_pen = o.pen;

    if (g.twomin_pending) {
        g.twomin_pending = false;
        g.events |= EV_TWO_MIN;
        g.clock_running = false;
    }
    // the period ends after the play (a try after a touchdown is still played)
    if (g.qtr_expired && g.phase != PH_PAT && g.phase != PH_GAME_OVER && !untimed_down) rules_end_period(g);
    else if (g.qtr_expired && g.phase == PH_GAME_OVER) g.qtr_expired = false;
}

// ---------------------------------------------------------------- strings
const char* ordinal(int n) {
    static const char* s[5] = {"", "1ST", "2ND", "3RD", "4TH"};
    return s[rg_clamp(n, 0, 4)];
}
void down_str(const GameState& g, char* buf, size_t n) {
    if (g.phase == PH_KICKOFF) { snprintf(buf, n, g.safety_kick ? "FREE KICK" : "KICKOFF"); return; }
    if (g.phase == PH_PAT) { snprintf(buf, n, g.pat_two ? "2-PT TRY" : "EXTRA PT"); return; }
    if (g.phase == PH_GAME_OVER) { snprintf(buf, n, "FINAL"); return; }
    float togo = g.fd - g.los;
    if (g.fd >= 100.0f) snprintf(buf, n, "%s & GOAL", ordinal(g.down));
    else if (togo < 0.95f) snprintf(buf, n, "%s & INCHES", ordinal(g.down));
    else snprintf(buf, n, "%s & %d", ordinal(g.down), (int)(togo + 0.5f));
}
void clock_str(float secs, char* buf, size_t n) {
    int s = (int)ceilf(rg_max(secs, 0.0f));
    snprintf(buf, n, "%02d:%02d", s / 60, s % 60);
}
void spot_str(const GameState& g, const char* own, const char* opp, char* buf, size_t n) {
    float yl = g.phase == PH_KICKOFF ? g.kick_from : g.los;
    int y = (int)(yl + 0.5f);
    if (y == 50) snprintf(buf, n, "50");
    else if (y < 50) snprintf(buf, n, "%s %d", own, y);
    else snprintf(buf, n, "%s %d", opp, 100 - y);
}
const char* quarter_str(int q) {
    static const char* s[] = {"", "1ST", "2ND", "3RD", "4TH", "OT", "2OT", "3OT", "4OT", "5OT"};
    return s[rg_clamp(q, 0, 9)];
}
