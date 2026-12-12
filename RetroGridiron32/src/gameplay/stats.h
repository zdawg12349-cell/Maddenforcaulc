// Box score: team and per-player game statistics.
#pragma once
#include "../teams/roster.h"

struct TeamGameStats {
    int16_t first_downs, plays, total_yds, pass_yds, rush_yds;
    int16_t pass_att, pass_cmp, rush_att, turnovers, sacks_allowed;
    int16_t penalties, pen_yds, third_att, third_conv, fourth_att, fourth_conv;
    int16_t top_s, score_q[8];
};

struct GameStats {
    TeamGameStats t[2];
    uint16_t pid[2][ROSTER_MAX];
    PlayerStats ps[2][ROSTER_MAX];
    uint8_t n[2];
    void reset() { memset(this, 0, sizeof *this); }
    PlayerStats* player(int team, int id) {
        if (id < 0 || team < 0 || team > 1) return 0;
        for (int i = 0; i < n[team]; i++) if (pid[team][i] == id) return &ps[team][i];
        if (n[team] >= ROSTER_MAX) return 0;
        pid[team][n[team]] = (uint16_t)id;
        memset(&ps[team][n[team]], 0, sizeof(PlayerStats));
        return &ps[team][n[team]++];
    }
};

// adds a game's player lines to season totals
void stats_accumulate(PlayerStats& season, const PlayerStats& g);
// passer rating (NFL formula)
float passer_rating(int att, int cmp, int yds, int td, int ints);
