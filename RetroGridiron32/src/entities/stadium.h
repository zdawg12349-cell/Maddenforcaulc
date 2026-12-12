// Stadium & field. Field coordinates (yards): x along the field, goal lines at
// x=0 and x=100, end lines at -10 and 110; y across, sidelines at 0 and 53.33.
#pragma once
#include "../engine/renderer.h"

#define FIELD_W 53.333f
#define HASH_Y0 23.58f
#define HASH_Y1 29.75f

struct StadiumStyle {
    uint16_t home_primary, home_secondary, away_primary, away_secondary;
    char home_name[16];
    int home_logo;          // emblem shape id
};

namespace stadium {
void init(const StadiumStyle& st, uint32_t seed);
// Crowd memory in bytes (reported in the performance overlay / tests).
size_t crowd_memory_bytes();
int crowd_count();
void set_excitement(float e);     // 0..1, crowd cheering
void set_crowd(bool on);          // crowd sprites on/off (setting)
void update(float dt);            // crowd animation clock; excitement fades
void reset_clock();               // crowd clock and excitement back to 0 (repeatable benchmark)

void draw_sky_ground();           // clears colour (sky/apron) and depth
void draw_field(float los_x, float first_down_x, bool show_lines);
void draw_structures(int home_score, int away_score, const char* home_abbr, const char* away_abbr);
void draw_crowd();
}
