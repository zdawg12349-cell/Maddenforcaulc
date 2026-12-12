// Shared setup for tests that run the real on-field simulation (Match):
// headless engine initialisation, a generated league and CPU-vs-CPU games.
#pragma once
#include "test_common.h"
#include "platform/nspire_platform.h"
#include "platform/display.h"
#include "platform/input.h"
#include "engine/renderer.h"
#include "engine/math3d.h"
#include "entities/stadium.h"
#include "entities/player.h"
#include "gameplay/match.h"
#include "teams/teams.h"

namespace fixture {

inline void init_engine() {
    static bool done = false;
    if (done) return;
    done = true;
    static char arg0[] = "rg32_tests";
    char* argv[2] = {arg0, 0};
    plat::init(1, argv);
    gfx::init();
    math_init();
    r3d::init();
    characters_init();
    input::set_injection_only(true);   // no keyboard: the CPU plays both sides
}

inline League& league() {
    static League L;
    static bool made = false;
    if (!made) {
        league_generate(L, 777);
        made = true;
    }
    return L;
}

// user_team -1: the CPU plays both sides; 0 / 1: that side waits for test input
inline void start_match(Match& m, int home, int away, int qtr_len_s, uint32_t seed, int user_team, int pen_freq,
                        bool playoff = false) {
    init_engine();
    MatchSetup s;
    memset(&s, 0, sizeof s);
    s.league = &league();
    s.team[0] = home;
    s.team[1] = away;
    s.uni[0] = UNI_HOME;
    s.uni[1] = UNI_AWAY;
    s.difficulty = 1;
    s.qtr_len_s = qtr_len_s;
    s.pen_freq = pen_freq;
    s.user_team = user_team;
    s.fatigue = true;
    s.injuries = true;
    s.playoff = playoff;
    s.seed = seed;
    s.camera = CAM_BROADCAST;
    s.sub_threshold = 0.6f;
    StadiumStyle st;
    memset(&st, 0, sizeof st);
    stadium::init(st, seed);
    m.start(s);
    m.auto_play_all(user_team < 0);
}

inline void start_cpu_match(Match& m, int home, int away, int qtr_len_s, uint32_t seed, bool playoff = false) {
    start_match(m, home, away, qtr_len_s, seed, -1, 2, playoff);
}

// One fixed simulation step, as the game loop runs it: the (fixed) test clock
// advances one frame, the keys are read, then the match updates.
inline void step(Match& m) {
    plat::host_set_fixed_clock(true, 33333);
    plat::host_advance_clock(0);
    input::poll();
    m.input_fresh = true;
    m.update(SIM_DT);
}

inline void steps(Match& m, int n) {
    for (int i = 0; i < n; i++) step(m);
}

// press and release a key over two frames (a quick tap)
inline void tap(Match& m, Key k) {
    input::inject(k, true);
    step(m);
    input::inject(k, false);
    step(m);
}

inline int find_off_play(const char* name) {
    for (int i = 0; i < num_off_plays(); i++)
        if (strcmp(g_off_plays[i].name, name) == 0) return i;
    return -1;
}

}  // namespace fixture
