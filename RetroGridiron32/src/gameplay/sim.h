// Fast statistical game simulation for franchise games the user does not
// play (and for "SIM GAME"). Drive-by-drive, play-by-play outcomes are drawn
// from unit ratings (QB, receivers, line play, coverage, kicker) and team
// style, so better and better-matched rosters win more often. Produces a
// full box score in the same GameStats format as a played match.
#pragma once
#include "stats.h"
#include "../teams/roster.h"

struct SimResult {
    int16_t score[2];            // 0 home, 1 away
    bool overtime;
    GameStats stats;
};

// qtr_len_s scales the number of possessions to match played games of that length.
void sim_game(League& L, int home, int away, int qtr_len_s, bool playoff, uint32_t seed, SimResult& out);
