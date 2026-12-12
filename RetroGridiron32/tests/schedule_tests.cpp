// Franchise schedule (system/franchise.cpp): 17 games in 18 weeks, one bye
// per team between weeks 5 and 14, the 6/4/4/2/1 pairing formula, balanced
// home games, determinism, and valid schedules across many seeds and seasons.
#include "test_common.h"
#include "system/franchise.h"
#include "teams/teams.h"

static Franchise* F;

static bool same_div(int a, int b) { return g_teams[a].conf == g_teams[b].conf && g_teams[a].div == g_teams[b].div; }
static bool same_conf(int a, int b) { return g_teams[a].conf == g_teams[b].conf; }

static void prepare(int year, uint32_t seed) {
    F->year = (uint16_t)year;
    // a plausible previous season so "same place" pairings have standings to use
    Rng rng(seed * 31 + year);
    memset(F->rec, 0, sizeof F->rec);
    memset(F->games, 0, sizeof F->games);
    for (int t = 0; t < NUM_TEAMS; t++) {
        F->rec[t].w = (uint8_t)rng.range(2, 15);
        F->rec[t].l = (uint8_t)(17 - F->rec[t].w);
        F->rec[t].pf = (int16_t)rng.range(250, 450);
        F->rec[t].pa = (int16_t)rng.range(250, 450);
    }
    fr_make_schedule(*F, seed);
}

// checks everything about one schedule; returns false (and reports) on the first problem
static bool check_schedule(int year, uint32_t seed) {
    char why[64];
    bool ok = fr_schedule_valid(*F, why, sizeof why);
    if (!ok) printf("        year %d seed %u: %s\n", year, (unsigned)seed, why);
    CHECK(ok);
    // pairings: rivals twice (home and away), everyone else at most once
    static int meet[NUM_TEAMS][NUM_TEAMS], home_vs[NUM_TEAMS][NUM_TEAMS];
    memset(meet, 0, sizeof meet);
    memset(home_vs, 0, sizeof home_vs);
    int week_games[FR_WEEKS];
    memset(week_games, 0, sizeof week_games);
    for (int g = 0; g < FR_GAMES; g++) {
        const FrGame& G = F->games[g];
        meet[G.home][G.away]++;
        meet[G.away][G.home]++;
        home_vs[G.home][G.away]++;
        week_games[G.week]++;
        if (g > 0 && F->games[g - 1].week > G.week) ok = false;   // stored in week order
        if (G.played) ok = false;
    }
    int byes_in_week[FR_WEEKS];
    memset(byes_in_week, 0, sizeof byes_in_week);
    int total_home = 0;
    for (int t = 0; t < NUM_TEAMS; t++) {
        int conf_games = 0, inter = 0, home = 0;
        for (int o = 0; o < NUM_TEAMS; o++) {
            if (o == t) continue;
            if (same_div(t, o)) {
                if (meet[t][o] != 2 || home_vs[t][o] != 1) ok = false;
            } else if (meet[t][o] > 1) {
                ok = false;
            }
            if (same_conf(t, o)) conf_games += meet[t][o];
            else inter += meet[t][o];
            home += home_vs[t][o];
        }
        total_home += home;
        if (conf_games != 12 || inter != 5) ok = false;
        // the four-game rotations cover a whole division each
        int vs_div[2][4];
        memset(vs_div, 0, sizeof vs_div);
        for (int o = 0; o < NUM_TEAMS; o++)
            if (o != t && !same_div(t, o)) vs_div[g_teams[o].conf][g_teams[o].div] += meet[t][o];
        int full_same = 0, full_other = 0;
        for (int c = 0; c < 2; c++)
            for (int d = 0; d < 4; d++)
                if (vs_div[c][d] == 4) (c == g_teams[t].conf ? full_same : full_other)++;
        if (full_same != 1 || full_other != 1) ok = false;
        int bye = fr_bye_week(*F, t);
        if (bye < 4 || bye > 13) ok = false;
        else byes_in_week[bye]++;
        // lookup helpers agree with the table
        for (int w = 0; w < FR_WEEKS; w++) {
            int g = fr_team_game(*F, t, w);
            if (w == bye) { if (g != -1) ok = false; }
            else if (g < 0 || (F->games[g].home != t && F->games[g].away != t) || F->games[g].week != w) ok = false;
        }
    }
    if (total_home != FR_GAMES) ok = false;
    for (int w = 0; w < FR_WEEKS; w++) {
        if (week_games[w] * 2 + byes_in_week[w] != NUM_TEAMS) ok = false;
        int idx[16];
        if (fr_week_games(*F, w, idx, 16) != week_games[w]) ok = false;
    }
    if (!ok) printf("        year %d seed %u: structure check failed\n", year, (unsigned)seed);
    CHECK(ok);
    return ok;
}

TEST(league_structure) {
    // 2 conferences x 4 divisions x 4 teams
    int count[2][4];
    memset(count, 0, sizeof count);
    for (int t = 0; t < NUM_TEAMS; t++) {
        CHECK(g_teams[t].conf < 2);
        CHECK(g_teams[t].div < 4);
        count[g_teams[t].conf][g_teams[t].div]++;
    }
    for (int c = 0; c < 2; c++)
        for (int d = 0; d < 4; d++) {
            CHECK_EQ(count[c][d], 4);
            for (int s = 0; s < 4; s++) {
                int t = team_index_by_div(c, d, s);
                CHECK(t >= 0 && t < NUM_TEAMS);
                CHECK_EQ(g_teams[t].conf, c);
                CHECK_EQ(g_teams[t].div, d);
            }
        }
    CHECK_EQ(FR_GAMES, 272);
    CHECK_EQ(FR_WEEKS, 18);
}

TEST(first_season_schedule) {
    prepare(1, 12345);
    check_schedule(1, 12345);
}

TEST(valid_for_many_seeds_and_seasons) {
    // the pairing rotations repeat every 12 seasons
    int good = 0, total = 0;
    for (int year = 1; year <= 12; year++)
        for (uint32_t s = 0; s < 10; s++) {
            uint32_t seed = 1000 + s * 7919 + year;
            prepare(year, seed);
            total++;
            if (check_schedule(year, seed)) good++;
            else return;
        }
    CHECK_EQ(good, total);
}

TEST(schedules_are_deterministic) {
    static FrGame a[FR_GAMES];
    prepare(3, 99);
    memcpy(a, F->games, sizeof a);
    prepare(3, 99);
    CHECK(memcmp(a, F->games, sizeof a) == 0);
    prepare(3, 100);
    CHECK(memcmp(a, F->games, sizeof a) != 0);   // another seed reshuffles the weeks
}

TEST(rotations_change_between_seasons) {
    // the intra-conference rotation opponent of team 0 differs over three seasons
    int rot_div[3];
    for (int y = 1; y <= 3; y++) {
        prepare(y, 5);
        int vs[4] = {0, 0, 0, 0};
        for (int g = 0; g < FR_GAMES; g++) {
            const FrGame& G = F->games[g];
            int o = G.home == 0 ? G.away : (G.away == 0 ? G.home : -1);
            if (o >= 0 && same_conf(0, o) && !same_div(0, o)) vs[g_teams[o].div]++;
        }
        rot_div[y - 1] = -1;
        for (int d = 0; d < 4; d++) if (vs[d] == 4) rot_div[y - 1] = d;
    }
    CHECK(rot_div[0] >= 0 && rot_div[1] >= 0 && rot_div[2] >= 0);
    CHECK(rot_div[0] != rot_div[1] && rot_div[1] != rot_div[2] && rot_div[0] != rot_div[2]);
}

TEST(same_place_games_follow_last_seasons_standings) {
    prepare(2, 77);
    // each team's two same-conference non-rotation games are against teams that
    // finished in the same place of their divisions
    for (int t = 0; t < NUM_TEAMS; t++) {
        int c = g_teams[t].conf, mine[4];
        fr_division_order(*F, c, g_teams[t].div, mine);
        int my_place = 0;
        for (int s = 0; s < 4; s++) if (mine[s] == t) my_place = s;
        int vs[4] = {0, 0, 0, 0};
        for (int g = 0; g < FR_GAMES; g++) {
            const FrGame& G = F->games[g];
            int o = G.home == t ? G.away : (G.away == t ? G.home : -1);
            if (o >= 0 && same_conf(t, o) && !same_div(t, o)) vs[g_teams[o].div]++;
        }
        for (int g = 0; g < FR_GAMES; g++) {
            const FrGame& G = F->games[g];
            int o = G.home == t ? G.away : (G.away == t ? G.home : -1);
            if (o < 0 || !same_conf(t, o) || vs[g_teams[o].div] != 1) continue;
            int theirs[4];
            fr_division_order(*F, c, g_teams[o].div, theirs);
            int their_place = -1;
            for (int s = 0; s < 4; s++) if (theirs[s] == o) their_place = s;
            CHECK_EQ(their_place, my_place);
        }
    }
}

TEST(schedule_validation_catches_mistakes) {
    char why[64];
    prepare(1, 4);
    CHECK(fr_schedule_valid(*F, why, sizeof why));
    CHECK_EQ(why[0], 0);
    FrGame saved = F->games[10];
    F->games[10].away = F->games[10].home;   // a team playing itself
    CHECK(!fr_schedule_valid(*F, why, sizeof why));
    CHECK(why[0] != 0);
    F->games[10] = saved;
    F->games[10].week = 30;                  // no such week
    CHECK(!fr_schedule_valid(*F, why, sizeof why));
    F->games[10] = saved;
    // move a game into its home team's bye week: plays twice somewhere or no bye
    int t = F->games[10].home;
    F->games[10].week = (uint8_t)fr_bye_week(*F, t);
    CHECK(!fr_schedule_valid(*F, why, sizeof why));
    F->games[10] = saved;
    CHECK(fr_schedule_valid(*F, why, sizeof why));
}

static int run_all() {
    F = (Franchise*)malloc(sizeof(Franchise));
    if (!F) {
        printf("schedule_tests: out of memory\n");
        return 1;
    }
    memset(F, 0, sizeof *F);
    int r = rgtest::run("schedule_tests");
    free(F);
    return r;
}

int main() { return run_all(); }
