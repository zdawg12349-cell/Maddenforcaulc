#include "stats.h"

void stats_accumulate(PlayerStats& s, const PlayerStats& g) {
    int16_t* a = (int16_t*)&s;
    const int16_t* b = (const int16_t*)&g;
    int n = (int)(sizeof(PlayerStats) / sizeof(int16_t));
    for (int i = 0; i < n; i++) {
        if (&a[i] == &s.fg_long) { if (b[i] > a[i]) a[i] = b[i]; continue; }
        int v = a[i] + b[i];
        a[i] = (int16_t)rg_clamp(v, -32000, 32000);
    }
}

float passer_rating(int att, int cmp, int yds, int td, int ints) {
    if (att <= 0) return 0;
    float a = rg_clamp(((float)cmp / att - 0.3f) * 5.0f, 0.0f, 2.375f);
    float b = rg_clamp(((float)yds / att - 3.0f) * 0.25f, 0.0f, 2.375f);
    float c = rg_clamp((float)td / att * 20.0f, 0.0f, 2.375f);
    float d = rg_clamp(2.375f - (float)ints / att * 25.0f, 0.0f, 2.375f);
    return (a + b + c + d) / 6.0f * 100.0f;
}
