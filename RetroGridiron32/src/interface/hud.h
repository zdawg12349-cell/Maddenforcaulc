// In-game heads-up display: the bottom scoreboard strip, play notifications,
// kick meter, pre-snap / live control hints and the performance overlay.
#pragma once
#include "../gameplay/match.h"

struct PerfStats {
    float fps;                   // frames per second (smoothed)
    float frame_ms;              // full frame time
    float sim_ms, render_ms;     // simulation and 3D render time per frame
    uint32_t heap_free;          // measured free heap (bytes) at the last probe
    uint32_t app_bytes;          // static buffers owned by the game
    int quality;
};

namespace hud {
void draw(const Match& m, bool hints);
void scoreboard(const Match& m);
void notifications(const Match& m);
void kick_meter(const Match& m);
void perf(const PerfStats& p);
}
