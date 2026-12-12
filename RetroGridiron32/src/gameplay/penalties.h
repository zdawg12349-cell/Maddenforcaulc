// Penalty catalogue: names, yardage and enforcement properties.
#pragma once
#include "../common.h"

enum PenaltyType {
    PEN_NONE,
    PEN_FALSE_START,       // offense, pre-snap, 5 yds
    PEN_OFFSIDE,           // defense, pre-snap, 5 yds
    PEN_ENCROACHMENT,      // defense, pre-snap, 5 yds
    PEN_DELAY_OF_GAME,     // offense, pre-snap, 5 yds
    PEN_ILLEGAL_FORMATION, // offense, pre-snap (enforced dead), 5 yds
    PEN_HOLDING_OFF,       // offense, 10 yds from previous spot
    PEN_HOLDING_DEF,       // defense, 5 yds + automatic first down
    PEN_DPI,               // defense, spot foul + automatic first down
    PEN_OPI,               // offense, 10 yds
    PEN_ROUGHING_PASSER,   // defense, 15 yds + automatic first down
    PEN_GROUNDING,         // offense, loss of down, 10 yds or spot of foul
    PEN_FACEMASK,          // either, 15 yds
    PEN_UNSPORTSMANLIKE,   // either, 15 yds (post-play)
    PEN_COUNT
};

struct Penalty {
    uint8_t type;          // PenaltyType
    int8_t team;           // offending team (0 home / 1 away), -1 none
    uint8_t player_num;    // jersey number for the announcement
    float spot_x;          // world x of a spot foul (DPI, grounding)
    Penalty() : type(PEN_NONE), team(-1), player_num(0), spot_x(0) {}
};

const char* penalty_name(int type);
int penalty_yards(int type);
bool penalty_presnap(int type);     // dead-ball foul: the play never happens
bool penalty_auto_first(int type);  // when committed by the defense
bool penalty_loss_of_down(int type);
bool penalty_spot_foul(int type);
bool penalty_post_play(int type);   // added after the play result (unsportsmanlike)
// frequency setting: 0 OFF, 1 LOW, 2 NORMAL, 3 HIGH
float penalty_freq_scale(int setting);
