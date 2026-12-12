#include "penalties.h"

struct PenInfo { const char* name; uint8_t yards, presnap, auto_first, loss_down, spot, post; };
static const PenInfo s_pen[PEN_COUNT] = {
    {"NONE", 0, 0, 0, 0, 0, 0},
    {"FALSE START", 5, 1, 0, 0, 0, 0},
    {"OFFSIDE", 5, 1, 0, 0, 0, 0},
    {"ENCROACHMENT", 5, 1, 0, 0, 0, 0},
    {"DELAY OF GAME", 5, 1, 0, 0, 0, 0},
    {"ILLEGAL FORMATION", 5, 1, 0, 0, 0, 0},
    {"HOLDING", 10, 0, 0, 0, 0, 0},
    {"DEFENSIVE HOLDING", 5, 0, 1, 0, 0, 0},
    {"PASS INTERFERENCE", 0, 0, 1, 0, 1, 0},
    {"OFFENSIVE PASS INTERFERENCE", 10, 0, 0, 0, 0, 0},
    {"ROUGHING THE PASSER", 15, 0, 1, 0, 0, 0},
    {"INTENTIONAL GROUNDING", 10, 0, 0, 1, 1, 0},
    {"FACE MASK", 15, 0, 1, 0, 0, 0},
    {"UNSPORTSMANLIKE CONDUCT", 15, 0, 1, 0, 0, 1},
};

static const PenInfo& info(int t) { return s_pen[(t >= 0 && t < PEN_COUNT) ? t : 0]; }
const char* penalty_name(int t) { return info(t).name; }
int penalty_yards(int t) { return info(t).yards; }
bool penalty_presnap(int t) { return info(t).presnap != 0; }
bool penalty_auto_first(int t) { return info(t).auto_first != 0; }
bool penalty_loss_of_down(int t) { return info(t).loss_down != 0; }
bool penalty_spot_foul(int t) { return info(t).spot != 0; }
bool penalty_post_play(int t) { return info(t).post != 0; }
float penalty_freq_scale(int s) {
    static const float k[4] = {0.0f, 0.5f, 1.0f, 1.7f};
    return k[rg_clamp(s, 0, 3)];
}
