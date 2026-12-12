#include "franchise.h"
#include "save.h"
#include "settings.h"
#include "../teams/teams.h"
#include <stdarg.h>

Franchise* g_fr = 0;

bool fr_alloc() {
    if (g_fr) return true;
    g_fr = (Franchise*)malloc(sizeof(Franchise));
    if (g_fr) memset(g_fr, 0, sizeof(Franchise));
    return g_fr != 0;
}

void fr_free() {
    free(g_fr);
    g_fr = 0;
}

void fr_news(Franchise& F, const char* fmt, ...) {
    // newest first
    for (int i = FR_NEWS - 1; i > 0; i--) memcpy(F.news[i], F.news[i - 1], sizeof F.news[0]);
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(F.news[0], sizeof F.news[0], fmt, ap);
    va_end(ap);
    if (F.nnews < FR_NEWS) F.nnews++;
}

static int team_conf(int t) { return g_teams[t].conf; }

// The user's depth chart is theirs to arrange: transactions only fill gaps and
// remove departed players. CPU teams re-sort automatically.
static void fix_depth(Franchise& F, int team) {
    if (team == F.user_team) roster_merge_depth(F.league, team);
    else roster_sort_depth(F.league, team);
}
static int team_div(int t) { return g_teams[t].div; }

// ------------------------------------------------------------- schedule
//
// Pairings follow the familiar 17-game formula:
//   6  division games (home and away vs each rival)
//   4  vs a rotating division of the same conference
//   4  vs a rotating division of the other conference
//   2  vs the same-place finishers of the two remaining same-conference divisions
//   1  vs the same-place finisher of a non-rotation division of the other conference
// Weeks are then filled by a randomised matching search, with every team
// getting exactly one bye between weeks 5 and 14.

struct Pair { uint8_t h, a; };

static int build_pairings(const Franchise& F, const uint8_t* place, Pair* out) {
    int n = 0;
    int y = F.year;
    // team at "place" p of a division (place = last season's division finish)
    int by_place[2][4][4];
    for (int t = 0; t < NUM_TEAMS; t++) by_place[team_conf(t)][team_div(t)][place[t] & 3] = t;
    // 1. division home and away
    for (int c = 0; c < 2; c++)
        for (int d = 0; d < 4; d++)
            for (int i = 0; i < 4; i++)
                for (int j = i + 1; j < 4; j++) {
                    int a = team_index_by_div(c, d, i), b = team_index_by_div(c, d, j);
                    out[n].h = (uint8_t)a; out[n].a = (uint8_t)b; n++;
                    out[n].h = (uint8_t)b; out[n].a = (uint8_t)a; n++;
                }
    // 2. intra-conference rotation
    static const int pairs[3][4] = {{0, 1, 2, 3}, {0, 2, 1, 3}, {0, 3, 1, 2}};
    const int* pr = pairs[y % 3];
    for (int c = 0; c < 2; c++)
        for (int k = 0; k < 2; k++) {
            int A = pr[k * 2], B = pr[k * 2 + 1];
            for (int i = 0; i < 4; i++)
                for (int j = 0; j < 4; j++) {
                    int a = team_index_by_div(c, A, i), b = team_index_by_div(c, B, j);
                    bool ah = ((i + j) & 1) == 0;
                    out[n].h = (uint8_t)(ah ? a : b); out[n].a = (uint8_t)(ah ? b : a); n++;
                }
        }
    // 3. inter-conference rotation
    for (int d = 0; d < 4; d++) {
        int e = (d + y) % 4;
        for (int i = 0; i < 4; i++)
            for (int j = 0; j < 4; j++) {
                int a = team_index_by_div(0, d, i), b = team_index_by_div(1, e, j);
                bool ah = ((i + j + y) & 1) == 0;
                out[n].h = (uint8_t)(ah ? a : b); out[n].a = (uint8_t)(ah ? b : a); n++;
            }
    }
    // 4. same place, the two non-rotation divisions of the conference:
    // a host cycle P0 -> Q0 -> P1 -> Q1 -> P0 gives everyone one home game
    for (int c = 0; c < 2; c++) {
        int P0 = pr[0], P1 = pr[1], Q0 = pr[2], Q1 = pr[3];
        int cyc[4] = {P0, Q0, P1, Q1};
        for (int s = 0; s < 4; s++)
            for (int k = 0; k < 4; k++) {
                int hd = cyc[k], ad = cyc[(k + 1) & 3];
                if (y & 1) rg_swap(hd, ad);
                out[n].h = (uint8_t)by_place[c][hd][s];
                out[n].a = (uint8_t)by_place[c][ad][s];
                n++;
            }
    }
    // 5. seventeenth game: same place, other conference, non-rotation division
    for (int d = 0; d < 4; d++) {
        int e = (d + y + 2) % 4;
        for (int s = 0; s < 4; s++) {
            int a = by_place[0][d][s], b = by_place[1][e][s];
            bool ah = (y & 1) == 0;
            out[n].h = (uint8_t)(ah ? a : b); out[n].a = (uint8_t)(ah ? b : a); n++;
        }
    }
    return n;
}

// perfect matching of the teams available this week using unscheduled games
static int s_match_nodes;

static bool match_week(const Pair* P, int np, bool* used, const bool* avail, int* week_of, int week, Rng& rng, int depth) {
    if (++s_match_nodes > 4000) return false;
    // most constrained free team first
    int best_t = -1, best_c = 999;
    bool busy[NUM_TEAMS];
    memset(busy, 0, sizeof busy);
    for (int g = 0; g < np; g++)
        if (used[g] && week_of[g] == week) busy[P[g].h] = busy[P[g].a] = true;
    for (int t = 0; t < NUM_TEAMS; t++) {
        if (!avail[t] || busy[t]) continue;
        int c = 0;
        for (int g = 0; g < np; g++) {
            if (used[g]) continue;
            int o = P[g].h == t ? P[g].a : (P[g].a == t ? P[g].h : -1);
            if (o >= 0 && avail[o] && !busy[o]) c++;
        }
        if (c < best_c) { best_c = c; best_t = t; }
    }
    if (best_t < 0) return true;     // everyone placed
    if (best_c == 0) return false;
    int cand[24], nc = 0;
    for (int g = 0; g < np && nc < 24; g++) {
        if (used[g]) continue;
        int o = P[g].h == best_t ? P[g].a : (P[g].a == best_t ? P[g].h : -1);
        if (o >= 0 && avail[o] && !busy[o]) cand[nc++] = g;
    }
    for (int i = nc - 1; i > 0; i--) rg_swap(cand[i], cand[rng.range(0, i)]);
    for (int k = 0; k < nc; k++) {
        int g = cand[k];
        used[g] = true;
        week_of[g] = week;
        if (match_week(P, np, used, avail, week_of, week, rng, depth + 1)) return true;
        used[g] = false;
        week_of[g] = -1;
    }
    return false;
}

void fr_make_schedule(Franchise& F, uint32_t seed) {
    uint8_t place[NUM_TEAMS];
    // last season's division finish; slot order for the first season
    for (int c = 0; c < 2; c++)
        for (int d = 0; d < 4; d++) {
            int o[4];
            if (F.year > 1) fr_division_order(F, c, d, o);
            else for (int s = 0; s < 4; s++) o[s] = team_index_by_div(c, d, s);
            for (int s = 0; s < 4; s++) place[o[s]] = (uint8_t)s;
        }
    static Pair P[FR_GAMES];
    int np = build_pairings(F, place, P);
    static const int bye_count[10] = {2, 4, 4, 4, 4, 4, 4, 2, 2, 2};
    Rng rng(seed ^ (F.year * 2654435761u));
    for (int attempt = 0; attempt < 400; attempt++) {
        int order[NUM_TEAMS];
        for (int t = 0; t < NUM_TEAMS; t++) order[t] = t;
        for (int i = NUM_TEAMS - 1; i > 0; i--) rg_swap(order[i], order[rng.range(0, i)]);
        int bye[NUM_TEAMS];
        int k = 0;
        for (int w = 0; w < 10; w++)
            for (int j = 0; j < bye_count[w]; j++) bye[order[k++]] = 4 + w;
        bool used[FR_GAMES];
        int week_of[FR_GAMES];
        memset(used, 0, sizeof used);
        for (int g = 0; g < np; g++) week_of[g] = -1;
        bool ok = true;
        // fill the bye weeks (fewer teams, more constrained) last
        static const int week_order[FR_WEEKS] = {0, 1, 2, 3, 17, 16, 15, 14, 4, 13, 5, 12, 6, 11, 7, 10, 8, 9};
        for (int wi = 0; wi < FR_WEEKS && ok; wi++) {
            int w = week_order[wi];
            bool avail[NUM_TEAMS];
            for (int t = 0; t < NUM_TEAMS; t++) avail[t] = bye[t] != w;
            s_match_nodes = 0;
            ok = match_week(P, np, used, avail, week_of, w, rng, 0);
        }
        if (!ok) continue;
        for (int g = 0; g < np; g++) {
            FrGame& G = F.games[g];
            memset(&G, 0, sizeof G);
            G.home = P[g].h;
            G.away = P[g].a;
            G.week = (uint8_t)week_of[g];
        }
        // sort by week for display
        for (int i = 1; i < np; i++) {
            FrGame x = F.games[i];
            int j = i - 1;
            while (j >= 0 && F.games[j].week > x.week) { F.games[j + 1] = F.games[j]; j--; }
            F.games[j + 1] = x;
        }
        return;
    }
    // Not reached in testing (tests/schedule_tests.cpp checks many seeds). As a
    // last resort keep the pairings in a valid-count but unordered layout.
    for (int g = 0; g < np; g++) {
        F.games[g].home = P[g].h;
        F.games[g].away = P[g].a;
        F.games[g].week = (uint8_t)(g % FR_WEEKS);
        F.games[g].played = 0;
    }
}

int fr_week_games(const Franchise& F, int week, int* idx, int max) {
    int n = 0;
    for (int g = 0; g < FR_GAMES && n < max; g++)
        if (F.games[g].week == week) idx[n++] = g;
    return n;
}

int fr_team_game(const Franchise& F, int team, int week) {
    for (int g = 0; g < FR_GAMES; g++)
        if (F.games[g].week == week && (F.games[g].home == team || F.games[g].away == team)) return g;
    return -1;
}

int fr_bye_week(const Franchise& F, int team) {
    for (int w = 0; w < FR_WEEKS; w++)
        if (fr_team_game(F, team, w) < 0) return w;
    return -1;
}

bool fr_schedule_valid(const Franchise& F, char* why, size_t n) {
    int games[NUM_TEAMS], home[NUM_TEAMS];
    memset(games, 0, sizeof games);
    memset(home, 0, sizeof home);
    for (int g = 0; g < FR_GAMES; g++) {
        const FrGame& G = F.games[g];
        if (G.home >= NUM_TEAMS || G.away >= NUM_TEAMS || G.home == G.away || G.week >= FR_WEEKS) {
            snprintf(why, n, "BAD GAME %d", g);
            return false;
        }
        games[G.home]++;
        games[G.away]++;
        home[G.home]++;
    }
    for (int t = 0; t < NUM_TEAMS; t++) {
        if (games[t] != FR_GAMES_PER_TEAM) { snprintf(why, n, "TEAM %d HAS %d GAMES", t, games[t]); return false; }
        if (home[t] < 8 || home[t] > 9) { snprintf(why, n, "TEAM %d HAS %d HOME GAMES", t, home[t]); return false; }
        int byes = 0;
        for (int w = 0; w < FR_WEEKS; w++) {
            int c = 0;
            for (int g = 0; g < FR_GAMES; g++)
                if (F.games[g].week == w && (F.games[g].home == t || F.games[g].away == t)) c++;
            if (c > 1) { snprintf(why, n, "TEAM %d PLAYS TWICE IN WEEK %d", t, w + 1); return false; }
            if (c == 0) byes++;
        }
        if (byes != 1) { snprintf(why, n, "TEAM %d HAS %d BYES", t, byes); return false; }
        int bw = fr_bye_week(F, t);
        if (bw < 4 || bw > 13) { snprintf(why, n, "TEAM %d BYE IN WEEK %d", t, bw + 1); return false; }
        // six division games
        int dv = 0;
        for (int g = 0; g < FR_GAMES; g++) {
            const FrGame& G = F.games[g];
            if (G.home != t && G.away != t) continue;
            int o = G.home == t ? G.away : G.home;
            if (team_conf(o) == team_conf(t) && team_div(o) == team_div(t)) dv++;
        }
        if (dv != 6) { snprintf(why, n, "TEAM %d HAS %d DIVISION GAMES", t, dv); return false; }
    }
    if (why && n) why[0] = 0;
    return true;
}

// ------------------------------------------------------------ standings
float fr_win_pct(const FrRecord& r) {
    int g = r.w + r.l + r.t;
    return g ? (r.w + 0.5f * r.t) / g : 0.0f;
}

void fr_record_str(const FrRecord& r, char* buf, size_t n) {
    if (r.t) snprintf(buf, n, "%d-%d-%d", r.w, r.l, r.t);
    else snprintf(buf, n, "%d-%d", r.w, r.l);
}

static int h2h(const Franchise& F, int a, int b) {
    int s = 0;
    for (int g = 0; g < FR_GAMES; g++) {
        const FrGame& G = F.games[g];
        if (!G.played) continue;
        if (!((G.home == a && G.away == b) || (G.home == b && G.away == a))) continue;
        int sa = G.home == a ? G.hs : G.as, sb = G.home == a ? G.as : G.hs;
        s += sa > sb ? 1 : (sa < sb ? -1 : 0);
    }
    return s;
}

static float pct3(int w, int l, int t) { int g = w + l + t; return g ? (w + 0.5f * t) / g : 0.0f; }

// <0: a ranks ahead of b
static int rank_cmp(const Franchise& F, int a, int b) {
    const FrRecord &A = F.rec[a], &B = F.rec[b];
    float pa = fr_win_pct(A), pb = fr_win_pct(B);
    if (pa != pb) return pa > pb ? -1 : 1;
    int h = h2h(F, a, b);
    if (h) return h > 0 ? -1 : 1;
    if (team_conf(a) == team_conf(b) && team_div(a) == team_div(b)) {
        float da = pct3(A.dw, A.dl, A.dt), db = pct3(B.dw, B.dl, B.dt);
        if (da != db) return da > db ? -1 : 1;
    }
    float ca = pct3(A.cw, A.cl, A.ct), cb = pct3(B.cw, B.cl, B.ct);
    if (ca != cb) return ca > cb ? -1 : 1;
    int pda = A.pf - A.pa, pdb = B.pf - B.pa;
    if (pda != pdb) return pda > pdb ? -1 : 1;
    if (A.pf != B.pf) return A.pf > B.pf ? -1 : 1;
    // coin toss (deterministic per season)
    uint32_t ha = (uint32_t)(a + 1) * 2654435761u ^ F.seed ^ F.year, hb = (uint32_t)(b + 1) * 2654435761u ^ F.seed ^ F.year;
    return ha < hb ? -1 : 1;
}

static void rank_sort(const Franchise& F, int* t, int n) {
    // insertion sort tolerates the non-transitive head-to-head step
    for (int i = 1; i < n; i++) {
        int x = t[i], j = i - 1;
        while (j >= 0 && rank_cmp(F, x, t[j]) < 0) { t[j + 1] = t[j]; j--; }
        t[j + 1] = x;
    }
}

void fr_division_order(const Franchise& F, int conf, int div, int* out4) {
    for (int s = 0; s < 4; s++) out4[s] = team_index_by_div(conf, div, s);
    rank_sort(F, out4, 4);
}

void fr_conference_order(const Franchise& F, int conf, int* out16) {
    for (int i = 0; i < 16; i++) out16[i] = conf * 16 + i;
    rank_sort(F, out16, 16);
}

void fr_compute_seeds(Franchise& F) {
    for (int c = 0; c < 2; c++) {
        int win[4], nw = 0;
        bool is_win[NUM_TEAMS];
        memset(is_win, 0, sizeof is_win);
        for (int d = 0; d < 4; d++) {
            int o[4];
            fr_division_order(F, c, d, o);
            win[nw++] = o[0];
            is_win[o[0]] = true;
        }
        rank_sort(F, win, 4);
        for (int s = 0; s < 4; s++) F.seeds[c][s] = (int8_t)win[s];
        int all[16];
        fr_conference_order(F, c, all);
        int k = 4;
        for (int i = 0; i < 16 && k < 7; i++)
            if (!is_win[all[i]]) F.seeds[c][k++] = (int8_t)all[i];
    }
}

// -------------------------------------------------------------- results
static void injuries_after_sim(Franchise& F, int team, Rng& rng) {
    if (!F.injuries) return;
    const TeamRoster& R = F.league.rosters[team];
    int n = 0;
    while (rng.chance(n == 0 ? 0.28f : 0.12f) && n < 3) {
        n++;
        uint16_t pid = R.ids[rng.range(0, R.count - 1)];
        int pos = F.league.players[pid].pos;
        if (pos == P_K || pos == P_P) continue;
        fr_apply_match_injuries(F, team, pid, rng.chance(0.6f) ? rng.range(1, 2) : rng.range(3, 6));
    }
}

void fr_apply_match_injuries(Franchise& F, int team, uint16_t pid, int weeks) {
    if (pid >= F.league.nplayers) return;
    Player& P = F.league.players[pid];
    if (P.team != team) return;
    // +1: the weekly tick runs before the next game
    P.injury = (uint8_t)rg_min(20, rg_max((int)P.injury, weeks + 1));
    char nm[24];
    player_name(P, nm, sizeof nm);
    if (team == F.user_team) fr_news(F, "%s %s OUT %d WK", g_teams[team].abbr, nm, weeks);
}

static void accumulate(Franchise& F, const GameStats& st, int home, int away) {
    for (int t = 0; t < 2; t++)
        for (int i = 0; i < st.n[t]; i++) {
            uint16_t pid = st.pid[t][i];
            if (pid >= F.league.nplayers) continue;
            PlayerStats g = st.ps[t][i];
            g.gp = 0;
            stats_accumulate(F.season[pid], g);
            // progression points for production
            Player& P = F.league.players[pid];
            int xp = g.pass_yds / 25 + g.pass_td * 4 + g.rush_yds / 10 + g.rush_td * 6 + g.rec_yds / 10 + g.rec_td * 6 +
                     g.tackles * 2 + g.sacks * 6 + g.ints * 8 + g.fgm * 3;
            P.xp = (uint16_t)rg_min(60000, P.xp + rg_max(0, xp));
        }
    for (int s = 0; s < 2; s++) {
        const TeamRoster& R = F.league.rosters[s == 0 ? home : away];
        for (int i = 0; i < R.count; i++)
            if (!F.league.players[R.ids[i]].injury) F.season[R.ids[i]].gp++;
    }
}

static void add_result(FrRecord& r, int pf, int pa, bool div, bool conf) {
    r.pf += (int16_t)pf;
    r.pa += (int16_t)pa;
    if (pf > pa) {
        r.w++;
        if (div) r.dw++;
        if (conf) r.cw++;
        r.streak_w++;
        r.streak_l = 0;
    } else if (pf < pa) {
        r.l++;
        if (div) r.dl++;
        if (conf) r.cl++;
        r.streak_l++;
        r.streak_w = 0;
    } else {
        r.t++;
        if (div) r.dt++;
        if (conf) r.ct++;
        r.streak_w = r.streak_l = 0;
    }
}

void fr_record_game(Franchise& F, int gi, int hs, int as, bool ot, const GameStats& st) {
    FrGame& G = F.games[gi];
    if (G.played) return;
    G.played = 1;
    G.hs = (int16_t)hs;
    G.as = (int16_t)as;
    G.ot = ot;
    bool conf = team_conf(G.home) == team_conf(G.away);
    bool div = conf && team_div(G.home) == team_div(G.away);
    add_result(F.rec[G.home], hs, as, div, conf);
    add_result(F.rec[G.away], as, hs, div, conf);
    accumulate(F, st, G.home, G.away);
    if (G.home == F.user_team || G.away == F.user_team) {
        int me = G.home == F.user_team ? hs : as, them = G.home == F.user_team ? as : hs;
        int opp = G.home == F.user_team ? G.away : G.home;
        fr_news(F, "WK %d: %s %d-%d %s %s", G.week + 1, me > them ? "WIN" : (me < them ? "LOSS" : "TIE"), me, them,
                G.home == F.user_team ? "VS" : "AT", g_teams[opp].abbr);
    }
}

static uint32_t game_seed(const Franchise& F, int gi, int salt) {
    return F.seed * 2246822519u + F.year * 3266489917u + gi * 668265263u + salt * 374761393u + 1;
}

void fr_sim_game(Franchise& F, int gi) {
    FrGame& G = F.games[gi];
    if (G.played) return;
    static SimResult r;
    sim_game(F.league, G.home, G.away, qtr_seconds(F.qtr_index), false, game_seed(F, gi, 1), r);
    Rng rng(game_seed(F, gi, 2));
    fr_record_game(F, gi, r.score[0], r.score[1], r.overtime, r.stats);
    injuries_after_sim(F, G.home, rng);
    injuries_after_sim(F, G.away, rng);
}

void fr_sim_week(Franchise& F, bool include_user) {
    if (F.phase == FP_PLAYOFFS) { fr_sim_po_round(F, include_user); return; }
    if (F.phase != FP_REGULAR) return;
    int idx[16];
    int n = fr_week_games(F, F.week, idx, 16);
    for (int i = 0; i < n; i++) {
        const FrGame& G = F.games[idx[i]];
        if (!include_user && (G.home == F.user_team || G.away == F.user_team)) continue;
        fr_sim_game(F, idx[i]);
    }
}

bool fr_week_done(const Franchise& F) {
    if (F.phase == FP_PLAYOFFS) {
        int r = fr_po_round(F);
        return r > 3 || fr_po_round_done(F, r);
    }
    if (F.phase != FP_REGULAR) return true;
    int idx[16];
    int n = fr_week_games(F, F.week, idx, 16);
    for (int i = 0; i < n; i++)
        if (!F.games[idx[i]].played) return false;
    return true;
}

void fr_weekly_injury_tick(Franchise& F) {
    for (int i = 0; i < F.league.nplayers; i++)
        if (F.league.players[i].injury) F.league.players[i].injury--;
}

// -------------------------------------------------------------- playoffs
const char* po_round_name(int r) {
    static const char* n[4] = {"WILD CARD", "DIVISIONAL", "CONFERENCE", "CHAMPIONSHIP"};
    return n[rg_clamp(r, 0, 3)];
}

static int seed_of(const Franchise& F, int team) {
    for (int c = 0; c < 2; c++)
        for (int s = 0; s < 7; s++)
            if (F.seeds[c][s] == team) return s + 1;
    return 9;
}

static void add_po(Franchise& F, int a, int b, int round, int conf) {
    if (F.npo >= FR_PO_GAMES) return;
    FrPoGame& G = F.po[F.npo++];
    memset(&G, 0, sizeof G);
    int sa = seed_of(F, a), sb = seed_of(F, b);
    bool a_home = sa < sb;
    if (round == PR_FINAL) a_home = rank_cmp(F, a, b) < 0;   // neutral site: better record is "home"
    G.home = (uint8_t)(a_home ? a : b);
    G.away = (uint8_t)(a_home ? b : a);
    G.hseed = (uint8_t)seed_of(F, G.home);
    G.aseed = (uint8_t)seed_of(F, G.away);
    G.round = (uint8_t)round;
    G.conf = (uint8_t)conf;
}

static int po_winner(const FrPoGame& G) { return G.hs > G.as ? G.home : G.away; }

void fr_po_setup_round(Franchise& F, int round) {
    if (round == PR_WILDCARD) {
        F.npo = 0;
        for (int c = 0; c < 2; c++) {
            add_po(F, F.seeds[c][1], F.seeds[c][6], round, c);
            add_po(F, F.seeds[c][2], F.seeds[c][5], round, c);
            add_po(F, F.seeds[c][3], F.seeds[c][4], round, c);
        }
        return;
    }
    if (round == PR_FINAL) {
        int champs[2] = {-1, -1};
        for (int i = 0; i < F.npo; i++)
            if (F.po[i].round == PR_CONFERENCE && F.po[i].played) champs[F.po[i].conf] = po_winner(F.po[i]);
        if (champs[0] >= 0 && champs[1] >= 0) add_po(F, champs[0], champs[1], round, 2);
        return;
    }
    for (int c = 0; c < 2; c++) {
        int alive[4], n = 0;
        if (round == PR_DIVISIONAL) alive[n++] = F.seeds[c][0];
        for (int i = 0; i < F.npo; i++)
            if (F.po[i].round == round - 1 && F.po[i].conf == c && F.po[i].played && n < 4) alive[n++] = po_winner(F.po[i]);
        // reseed: best seed plays the worst remaining
        for (int i = 1; i < n; i++) {
            int x = alive[i], j = i - 1;
            while (j >= 0 && seed_of(F, alive[j]) > seed_of(F, x)) { alive[j + 1] = alive[j]; j--; }
            alive[j + 1] = x;
        }
        if (n == 4) {
            add_po(F, alive[0], alive[3], round, c);
            add_po(F, alive[1], alive[2], round, c);
        } else if (n == 2) {
            add_po(F, alive[0], alive[1], round, c);
        }
    }
}

int fr_po_round(const Franchise& F) {
    int r = -1;
    bool all = true;
    for (int i = 0; i < F.npo; i++) {
        if (F.po[i].round > r) { r = F.po[i].round; all = true; }
        if (F.po[i].round == r && !F.po[i].played) all = false;
    }
    if (r < 0) return 0;
    if (r == PR_FINAL && all) return 4;
    return r;
}

bool fr_po_round_done(const Franchise& F, int round) {
    bool any = false;
    for (int i = 0; i < F.npo; i++) {
        if (F.po[i].round != round) continue;
        any = true;
        if (!F.po[i].played) return false;
    }
    return any;
}

int fr_po_current(const Franchise& F) {
    int r = fr_po_round(F);
    int first = -1;
    for (int i = 0; i < F.npo; i++) {
        if (F.po[i].round != r || F.po[i].played) continue;
        if (F.po[i].home == F.user_team || F.po[i].away == F.user_team) return i;
        if (first < 0) first = i;
    }
    return first;
}

void fr_record_po(Franchise& F, int idx, int hs, int as, const GameStats& st) {
    FrPoGame& G = F.po[idx];
    if (G.played) return;
    if (hs == as) hs++;   // playoff games always produce a winner
    G.played = 1;
    G.hs = (int16_t)hs;
    G.as = (int16_t)as;
    accumulate(F, st, G.home, G.away);
    int w = po_winner(G), l = w == G.home ? G.away : G.home;
    if (w == F.user_team || l == F.user_team)
        fr_news(F, "%s: %s %d-%d, %s", po_round_name(G.round), w == F.user_team ? "WON" : "LOST", rg_max(G.hs, G.as),
                rg_min(G.hs, G.as), w == F.user_team ? (G.round == PR_FINAL ? "CHAMPIONS!" : "ADVANCE") : "SEASON OVER");
}

void fr_sim_po_round(Franchise& F, bool include_user) {
    int r = fr_po_round(F);
    if (r > 3) return;
    for (int i = 0; i < F.npo; i++) {
        FrPoGame& G = F.po[i];
        if (G.round != r || G.played) continue;
        if (!include_user && (G.home == F.user_team || G.away == F.user_team)) continue;
        static SimResult res;
        sim_game(F.league, G.home, G.away, qtr_seconds(F.qtr_index), true, game_seed(F, 400 + i, 1), res);
        fr_record_po(F, i, res.score[0], res.score[1], res.stats);
    }
}

// --------------------------------------------------------- the season flow
void fr_new(Franchise& F, int user_team, uint32_t seed) {
    memset(&F, 0, sizeof F);
    F.year = 1;
    F.week = 0;
    F.phase = FP_REGULAR;
    F.user_team = (uint8_t)user_team;
    F.seed = seed;
    F.champion = -1;
    F.difficulty = 1;
    F.qtr_index = 3;
    F.pen_freq = 2;
    F.fatigue = 1;
    F.injuries = 1;
    F.autosave = 1;
    memset(F.seeds, -1, sizeof F.seeds);
    league_generate(F.league, seed);
    fr_make_schedule(F, seed);
    fr_news(F, "SEASON %d BEGINS: %s %s", F.year, g_teams[user_team].city, g_teams[user_team].name);
}

void fr_advance(Franchise& F) {
    switch (F.phase) {
    case FP_REGULAR:
        if (!fr_week_done(F)) return;
        fr_weekly_injury_tick(F);
        F.week++;
        if (F.week >= FR_WEEKS) {
            fr_compute_seeds(F);
            F.phase = FP_PLAYOFFS;
            fr_po_setup_round(F, PR_WILDCARD);
            int s = seed_of(F, F.user_team);
            if (s <= 7) fr_news(F, "PLAYOFFS! %s ARE THE #%d SEED", g_teams[F.user_team].name, s);
            else fr_news(F, "%s MISS THE PLAYOFFS", g_teams[F.user_team].name);
        }
        break;
    case FP_PLAYOFFS: {
        int r = fr_po_round(F);
        if (r <= 3 && !fr_po_round_done(F, r)) return;
        fr_weekly_injury_tick(F);
        if (r >= PR_FINAL) {
            const FrPoGame* fin = 0;
            for (int i = 0; i < F.npo; i++) if (F.po[i].round == PR_FINAL) fin = &F.po[i];
            if (fin) {
                F.champion = (int8_t)po_winner(*fin);
                F.titles[F.champion]++;
                fr_news(F, "%s %s WIN THE CHAMPIONSHIP!", g_teams[F.champion].city, g_teams[F.champion].name);
            }
            F.phase = FP_SEASON_OVER;
        } else {
            fr_po_setup_round(F, r + 1);
        }
        break;
    }
    case FP_SEASON_OVER:
        // offseason: age and develop, retire, then the draft
        fr_progression(F);
        fr_retirements(F);
        league_compact(F.league);
        memset(F.season, 0, sizeof F.season);
        for (int i = 0; i < F.league.nplayers; i++) F.league.players[i].injury = 0;
        fr_make_prospects(F);
        fr_make_draft_order(F);
        F.draft_pick = 0;
        F.phase = FP_DRAFT;
        fr_news(F, "THE DRAFT IS ON: %d ROUNDS", FR_DRAFT_ROUNDS);
        break;
    case FP_DRAFT:
        if (F.draft_pick < FR_DRAFT_PICKS) return;
        // undrafted prospects: the best stay as free agents
        {
            int kept = 0;
            for (int i = 0; i < F.nprospects; i++) {
                uint16_t pid = F.prospects[i];
                if (pid == 0xFFFF) continue;
                Player& P = F.league.players[pid];
                if (P.team != TEAM_PROSPECT) continue;
                if (kept < 24) { P.team = TEAM_FA; kept++; }
                else P.team = TEAM_RETIRED;
            }
        }
        F.phase = FP_FREE_AGENCY;
        fr_news(F, "FREE AGENCY OPENS");
        break;
    case FP_FREE_AGENCY:
        fr_free_agency_ai(F);
        fr_start_new_season(F);
        break;
    default: break;
    }
}

void fr_start_new_season(Franchise& F) {
    // keep standings for "same place" scheduling, then reset
    F.year++;
    fr_make_schedule(F, F.seed + F.year * 7919u);
    memset(F.rec, 0, sizeof F.rec);
    memset(F.seeds, -1, sizeof F.seeds);
    F.npo = 0;
    F.week = 0;
    F.phase = FP_REGULAR;
    F.user_trades = 0;
    F.nprospects = 0;
    F.draft_pick = 0;
    memset(F.draft_log, 0xFF, sizeof F.draft_log);
    league_compact(F.league);
    memset(F.season, 0, sizeof F.season);
    for (int t = 0; t < NUM_TEAMS; t++) fix_depth(F, t);
    for (int i = 0; i < F.league.nplayers; i++) F.league.players[i].xp = 0;
    fr_news(F, "SEASON %d KICKS OFF", F.year);
}

// ------------------------------------------------------------ offseason
void fr_progression(Franchise& F) {
    Rng rng(F.seed ^ (F.year * 40503u));
    League& L = F.league;
    for (int i = 0; i < L.nplayers; i++) {
        Player& P = L.players[i];
        if (P.team == TEAM_RETIRED || P.team == TEAM_PROSPECT) continue;
        int age = P.age;
        float d;
        if (age <= 23) d = 1.6f;
        else if (age <= 26) d = 0.8f;
        else if (age <= 29) d = -0.4f;
        else if (age <= 31) d = -2.0f;
        else if (age <= 33) d = -3.5f;
        else d = -5.0f;
        if (age <= 28) d += P.dev * 0.9f;
        d += rg_min(1.5f, P.xp / 200.0f);
        d += rng.gauss() * 3.0f;
        int delta = rg_clamp((int)floorf(d + 0.5f), -9, 9);
        for (int a = 0; a < AT_COUNT; a++) {
            if (P.a[a] < 45) continue;   // only the attributes that matter for the position
            int v = P.a[a] + delta + rng.range(-1, 1);
            if ((a == AT_SPD || a == AT_ACC || a == AT_AGI) && age >= 29) v -= rng.range(0, 2);
            P.a[a] = (uint8_t)rg_clamp(v, 15, 99);
        }
        int before = P.ovr;
        P.ovr = (uint8_t)compute_ovr(P);
        P.age++;
        P.xp = 0;
        if (P.team == F.user_team && rg_abs(P.ovr - before) >= 5) {
            char nm[24];
            player_name(P, nm, sizeof nm);
            fr_news(F, "%s %s %d -> %d", pos_name(P.pos), nm, before, P.ovr);
        }
    }
}

void fr_retirements(Franchise& F) {
    Rng rng(F.seed ^ (F.year * 9973u));
    League& L = F.league;
    for (int i = 0; i < L.nplayers; i++) {
        Player& P = L.players[i];
        if (P.team == TEAM_RETIRED || P.team == TEAM_PROSPECT) continue;
        float p = 0;
        if (P.age >= 36) p = 0.85f;
        else if (P.age >= 34) p = P.ovr < 78 ? 0.55f : 0.25f;
        else if (P.age >= 31 && P.ovr < 60) p = 0.4f;
        if (P.team == TEAM_FA) p += P.age >= 30 ? 0.4f : 0.15f;
        if (rng.unit() < p) {
            if (P.team < NUM_TEAMS) {
                if (P.team == F.user_team) {
                    char nm[24];
                    player_name(P, nm, sizeof nm);
                    fr_news(F, "%s %s RETIRES", pos_name(P.pos), nm);
                }
                roster_remove(L, P.team, (uint16_t)i);
            }
            P.team = TEAM_RETIRED;
        }
    }
}

void fr_make_prospects(Franchise& F) {
    Rng rng(F.seed ^ (F.year * 1299709u));
    static const uint8_t mix[] = {P_QB, P_HB, P_WR, P_WR, P_TE, P_LT, P_LG, P_C, P_RG, P_RT, P_DE, P_DT, P_OLB, P_MLB,
                                  P_CB, P_CB, P_FS, P_SS, P_WR, P_DE, P_HB, P_OLB, P_DT, P_CB, P_K, P_P};
    F.nprospects = 0;
    for (int i = 0; i < FR_MAX_PROSPECTS; i++) {
        int pos = mix[rng.range(0, (int)sizeof(mix) - 1)];
        if ((pos == P_K || pos == P_P) && rng.chance(0.5f)) pos = P_WR;
        float r = rng.unit();
        int tier = r < 0.08f ? 1 : (r < 0.45f ? 2 : (r < 0.8f ? 3 : 4));
        uint16_t id = generate_player(F.league, rng, pos, tier, TEAM_PROSPECT, rng.range(21, 23));
        if (id == 0xFFFF) break;
        Player& P = F.league.players[id];
        // prospects carry more upside
        if (rng.chance(0.3f)) P.dev = (uint8_t)rg_min(3, P.dev + 1);
        F.prospects[F.nprospects++] = id;
    }
}

void fr_make_draft_order(Franchise& F) {
    int t[NUM_TEAMS];
    for (int i = 0; i < NUM_TEAMS; i++) t[i] = i;
    // worst record first; playoff teams after non-playoff teams, deeper runs later
    int depth[NUM_TEAMS];
    for (int i = 0; i < NUM_TEAMS; i++) depth[i] = seed_of(F, i) <= 7 ? 1 : 0;
    for (int i = 0; i < F.npo; i++) {
        const FrPoGame& G = F.po[i];
        if (!G.played) continue;
        int w = po_winner(G);
        depth[w] = rg_max(depth[w], 2 + G.round);
    }
    for (int i = 1; i < NUM_TEAMS; i++) {
        int x = t[i], j = i - 1;
        while (j >= 0) {
            int y = t[j];
            bool before = depth[x] < depth[y] || (depth[x] == depth[y] && rank_cmp(F, x, y) > 0);
            if (!before) break;
            t[j + 1] = t[j];
            j--;
        }
        t[j + 1] = x;
    }
    for (int i = 0; i < NUM_TEAMS; i++) F.draft_order[i] = (uint8_t)t[i];
}

int fr_draft_current_team(const Franchise& F) {
    if (F.draft_pick >= FR_DRAFT_PICKS) return -1;
    return F.draft_order[F.draft_pick % NUM_TEAMS];
}

static int pos_need(const League& L, int team, int pos) {
    static const int want[P_COUNT] = {2, 2, 0, 4, 1, 1, 2, 1, 1, 1, 2, 2, 2, 2, 3, 1, 1, 1, 1};
    return want[pos] - roster_count_pos(L, team, pos);
}

int fr_ai_draft_choice(const Franchise& F, int team) {
    int best = -1;
    float bs = -1e9f;
    for (int i = 0; i < F.nprospects; i++) {
        uint16_t pid = F.prospects[i];
        if (pid == 0xFFFF) continue;
        const Player& P = F.league.players[pid];
        if (P.team != TEAM_PROSPECT) continue;
        float s = P.ovr + P.dev * 3.0f + rg_max(0, pos_need(F.league, team, P.pos)) * 6.0f;
        if (P.pos == P_QB) s += 3;
        if (P.pos == P_K || P.pos == P_P) s -= 8;
        if (s > bs) { bs = s; best = i; }
    }
    return best;
}

// The fewest players at each position a team needs to field its lineups
// (QB HB FB WR TE LT LG C RG RT DE DT OLB MLB CB FS SS K P).
static const int8_t s_required[P_COUNT] = {2, 1, 0, 3, 1, 1, 1, 1, 1, 1, 2, 2, 2, 1, 2, 1, 1, 1, 1};

static uint16_t weakest_player(const League& L, int team) {
    const TeamRoster& R = L.rosters[team];
    uint16_t w = 0xFFFF;
    int wv = 1 << 30;
    for (int i = 0; i < R.count; i++) {
        const Player& P = L.players[R.ids[i]];
        if (roster_count_pos(L, team, P.pos) <= rg_max(1, (int)s_required[P.pos])) continue;   // keep every spot covered
        int v = fr_trade_value(P);
        if (v < wv) { wv = v; w = R.ids[i]; }
    }
    return w;
}

void fr_draft_pick(Franchise& F, int slot) {
    int team = fr_draft_current_team(F);
    if (team < 0 || slot < 0 || slot >= F.nprospects) return;
    uint16_t pid = F.prospects[slot];
    if (pid == 0xFFFF || F.league.players[pid].team != TEAM_PROSPECT) return;
    League& L = F.league;
    if (L.rosters[team].count >= ROSTER_MAX) {
        uint16_t cut = weakest_player(L, team);
        if (cut != 0xFFFF) {
            roster_remove(L, team, cut);
            L.players[cut].team = TEAM_FA;
        }
    }
    roster_add(L, team, pid);
    Rng rng(F.seed ^ pid);
    player_fix_number(L, team, pid, rng);
    fix_depth(F, team);
    F.draft_log[F.draft_pick] = pid;
    if (team == F.user_team) {
        char nm[24];
        player_name(L.players[pid], nm, sizeof nm);
        fr_news(F, "RD %d PK %d: %s %s", F.draft_pick / NUM_TEAMS + 1, F.draft_pick % NUM_TEAMS + 1, pos_name(L.players[pid].pos), nm);
    }
    F.draft_pick++;
}

void fr_draft_auto_until_user(Franchise& F) {
    while (F.draft_pick < FR_DRAFT_PICKS) {
        int t = fr_draft_current_team(F);
        if (t == F.user_team) return;
        int c = fr_ai_draft_choice(F, t);
        if (c < 0) { F.draft_pick = FR_DRAFT_PICKS; return; }
        fr_draft_pick(F, c);
    }
}

int fr_list_free_agents(const Franchise& F, uint16_t* out, int max, int pos_filter) {
    int n = 0;
    for (int i = 0; i < F.league.nplayers && n < max; i++) {
        const Player& P = F.league.players[i];
        if (P.team != TEAM_FA) continue;
        if (pos_filter >= 0 && P.pos != pos_filter) continue;
        out[n++] = (uint16_t)i;
    }
    // best first
    for (int i = 1; i < n; i++) {
        uint16_t x = out[i];
        int j = i - 1;
        while (j >= 0 && F.league.players[out[j]].ovr < F.league.players[x].ovr) { out[j + 1] = out[j]; j--; }
        out[j + 1] = x;
    }
    return n;
}

bool fr_sign_free_agent(Franchise& F, int team, uint16_t pid) {
    League& L = F.league;
    if (pid >= L.nplayers || L.players[pid].team != TEAM_FA) return false;
    if (L.rosters[team].count >= ROSTER_MAX) return false;
    roster_add(L, team, pid);
    Rng rng(F.seed ^ (pid * 31u));
    player_fix_number(L, team, pid, rng);
    fix_depth(F, team);
    return true;
}

bool fr_release_player(Franchise& F, int team, uint16_t pid) {
    League& L = F.league;
    if (pid >= L.nplayers || L.players[pid].team != team) return false;
    if (L.rosters[team].count <= 22) return false;
    int pos = L.players[pid].pos;
    if (roster_count_pos(L, team, pos) <= 1 && (pos == P_QB || pos == P_K || pos == P_P)) return false;
    roster_remove(L, team, pid);
    L.players[pid].team = TEAM_FA;
    fix_depth(F, team);
    return true;
}

// Signs the best free agent at every position where `team` is below the
// minimum, cutting its weakest surplus player when the roster is full. When
// nobody is available at a position a replacement-level player is created, so
// no team ever starts a season without a quarterback, kicker or punter.
static void fill_required(Franchise& F, int team) {
    League& L = F.league;
    static uint16_t fa[MAX_PLAYERS];
    Rng rng(F.seed ^ (F.year * 7717u + team));
    for (int p = 0; p < P_COUNT; p++) {
        for (int guard = 0; guard < 4 && roster_count_pos(L, team, p) < s_required[p]; guard++) {
            uint16_t pick = 0xFFFF;
            if (fr_list_free_agents(F, fa, MAX_PLAYERS, p) > 0) pick = fa[0];
            else pick = generate_player(L, rng, p, 3, TEAM_FA, rng.range(25, 30));
            if (pick == 0xFFFF) break;
            if (L.rosters[team].count >= ROSTER_MAX) {
                uint16_t cut = weakest_player(L, team);
                if (cut == 0xFFFF) break;
                roster_remove(L, team, cut);
                L.players[cut].team = TEAM_FA;
            }
            if (!fr_sign_free_agent(F, team, pick)) break;
            if (team == F.user_team) {
                char nm[24];
                player_name(L.players[pick], nm, sizeof nm);
                fr_news(F, "SIGNED %s %s (NEEDED)", pos_name(p), nm);
            }
        }
    }
}

void fr_free_agency_ai(Franchise& F) {
    League& L = F.league;
    static uint16_t fa[MAX_PLAYERS];
    for (int t = 0; t < NUM_TEAMS; t++) {
        if (t == F.user_team) continue;
        // trim to the maximum, then fill needs up to the standard roster size
        while (L.rosters[t].count > ROSTER_MAX - 2) {
            uint16_t cut = weakest_player(L, t);
            if (cut == 0xFFFF) break;
            roster_remove(L, t, cut);
            L.players[cut].team = TEAM_FA;
        }
        for (int guard = 0; guard < 12 && L.rosters[t].count < ROSTER_SIZE; guard++) {
            int need_pos = -1, need = 0;
            for (int p = 0; p < P_COUNT; p++) {
                int n = pos_need(L, t, p);
                if (n > need) { need = n; need_pos = p; }
            }
            int n = fr_list_free_agents(F, fa, MAX_PLAYERS, need_pos);
            if (n == 0) n = fr_list_free_agents(F, fa, MAX_PLAYERS, -1);
            if (n == 0) break;
            fr_sign_free_agent(F, t, fa[0]);
        }
        fill_required(F, t);
        roster_sort_depth(L, t);
    }
    // the user's team is never left short at a position either
    fill_required(F, F.user_team);
    // and never short-handed: top the user's roster up to a playable size
    for (int guard = 0; guard < 12 && L.rosters[F.user_team].count < ROSTER_SIZE - 4; guard++) {
        int need_pos = -1, need = 0;
        for (int p = 0; p < P_COUNT; p++) {
            int n = pos_need(L, F.user_team, p);
            if (n > need) { need = n; need_pos = p; }
        }
        int n = fr_list_free_agents(F, fa, MAX_PLAYERS, need_pos);
        if (n == 0) n = fr_list_free_agents(F, fa, MAX_PLAYERS, -1);
        if (n == 0 || !fr_sign_free_agent(F, F.user_team, fa[0])) break;
        char nm[24];
        player_name(L.players[fa[0]], nm, sizeof nm);
        fr_news(F, "SIGNED %s %s (DEPTH)", pos_name(L.players[fa[0]].pos), nm);
    }
    // keep the free-agent pool bounded
    int nfa = fr_list_free_agents(F, fa, MAX_PLAYERS, -1);
    for (int i = 90; i < nfa; i++) L.players[fa[i]].team = TEAM_RETIRED;
}

// ------------------------------------------------------------------ trades
int fr_trade_value(const Player& p) {
    int o = rg_max(0, (int)p.ovr - 45);
    float v = o * o / 8.0f;
    if (p.age <= 25) v *= 1.2f;
    else if (p.age >= 32) v *= 0.55f;
    else if (p.age >= 30) v *= 0.8f;
    v *= 1.0f + p.dev * 0.12f;
    switch (p.pos) {
    case P_QB: v *= 1.6f; break;
    case P_K: case P_P: v *= 0.35f; break;
    case P_DE: case P_LT: case P_CB: case P_WR: v *= 1.15f; break;
    case P_FB: v *= 0.6f; break;
    default: break;
    }
    return (int)v + 1;
}

bool fr_trade_accept(const Franchise& F, int other, const uint16_t* give, int ng, const uint16_t* get, int nget, char* why, size_t n) {
    const League& L = F.league;
    if (other == F.user_team || other < 0 || other >= NUM_TEAMS) { snprintf(why, n, "PICK ANOTHER TEAM"); return false; }
    if (F.phase == FP_REGULAR && F.week >= FR_TRADE_DEADLINE_WEEK) { snprintf(why, n, "TRADE DEADLINE HAS PASSED"); return false; }
    if (F.phase == FP_PLAYOFFS) { snprintf(why, n, "NO TRADES IN THE PLAYOFFS"); return false; }
    if (ng == 0 || nget == 0) { snprintf(why, n, "BOTH SIDES MUST INCLUDE A PLAYER"); return false; }
    int vg = 0, vr = 0;
    for (int i = 0; i < ng; i++) {
        if (give[i] >= L.nplayers || L.players[give[i]].team != F.user_team) { snprintf(why, n, "INVALID PLAYER"); return false; }
        for (int k = 0; k < i; k++)
            if (give[k] == give[i]) { snprintf(why, n, "INVALID PLAYER"); return false; }
        vg += fr_trade_value(L.players[give[i]]);
    }
    for (int i = 0; i < nget; i++) {
        if (get[i] >= L.nplayers) { snprintf(why, n, "INVALID PLAYER"); return false; }
        for (int k = 0; k < i; k++)
            if (get[k] == get[i]) { snprintf(why, n, "INVALID PLAYER"); return false; }
    }
    // neither side may be left without a quarterback, kicker or punter
    static const uint8_t critical[3] = {P_QB, P_K, P_P};
    for (int c = 0; c < 3; c++) {
        int p = critical[c], out_u = 0, out_o = 0;
        for (int i = 0; i < ng; i++) if (L.players[give[i]].pos == p) out_u++;
        for (int i = 0; i < nget; i++) if (L.players[get[i]].pos == p) out_o++;
        if (roster_count_pos(L, F.user_team, p) - out_u + out_o < 1) {
            snprintf(why, n, "YOU WOULD HAVE NO %s", pos_name(p));
            return false;
        }
        if (roster_count_pos(L, other, p) - out_o + out_u < 1) {
            snprintf(why, n, "%s WON'T TRADE THEIR ONLY %s", g_teams[other].abbr, pos_name(p));
            return false;
        }
    }
    for (int i = 0; i < nget; i++) {
        const Player& P = L.players[get[i]];
        if (P.team != other) { snprintf(why, n, "INVALID PLAYER"); return false; }
        if (P.injury) { snprintf(why, n, "PLAYER IS INJURED"); return false; }
        vr += fr_trade_value(P);
    }
    int oc = L.rosters[other].count - nget + ng, uc = L.rosters[F.user_team].count - ng + nget;
    if (oc > ROSTER_MAX || uc > ROSTER_MAX) { snprintf(why, n, "ROSTER WOULD BE OVER %d", ROSTER_MAX); return false; }
    if (oc < 24 || uc < 24) { snprintf(why, n, "ROSTER WOULD BE TOO SMALL"); return false; }
    static const float margin[3] = {1.0f, 1.1f, 1.25f};
    if (vg < (int)(vr * margin[rg_clamp((int)F.difficulty, 0, 2)])) {
        snprintf(why, n, "%s WANTS MORE VALUE (%d VS %d)", g_teams[other].abbr, vg, vr);
        return false;
    }
    snprintf(why, n, "%s WILL ACCEPT THIS TRADE", g_teams[other].abbr);
    return true;
}

bool fr_trade_execute(Franchise& F, int other, const uint16_t* give, int ng, const uint16_t* get, int nget) {
    char why[64];
    if (!fr_trade_accept(F, other, give, ng, get, nget, why, sizeof why)) return false;
    League& L = F.league;
    Rng rng(F.seed ^ (F.year * 131u + F.week));
    for (int i = 0; i < ng; i++) {
        roster_remove(L, F.user_team, give[i]);
        roster_add(L, other, give[i]);
        player_fix_number(L, other, give[i], rng);
    }
    for (int i = 0; i < nget; i++) {
        roster_remove(L, other, get[i]);
        roster_add(L, F.user_team, get[i]);
        player_fix_number(L, F.user_team, get[i], rng);
    }
    fix_depth(F, other);
    fix_depth(F, F.user_team);
    char a[24], b[24];
    player_name(L.players[give[0]], a, sizeof a);
    player_name(L.players[get[0]], b, sizeof b);
    fr_news(F, "TRADE: %s TO %s FOR %s", a, g_teams[other].abbr, b);
    F.user_trades++;
    return true;
}

// ----------------------------------------------------------- leaders
const char* fr_leader_category(int c) {
    static const char* n[FR_LEADER_CATS] = {"PASSING YARDS", "PASSING TD", "RUSHING YARDS", "RECEIVING YARDS",
                                            "RECEPTIONS", "TACKLES", "SACKS", "INTERCEPTIONS"};
    return n[rg_clamp(c, 0, FR_LEADER_CATS - 1)];
}

int fr_leader_value(const Franchise& F, int c, uint16_t pid) {
    const PlayerStats& s = F.season[pid];
    switch (c) {
    case 0: return s.pass_yds;
    case 1: return s.pass_td;
    case 2: return s.rush_yds;
    case 3: return s.rec_yds;
    case 4: return s.rec;
    case 5: return s.tackles;
    case 6: return s.sacks;
    default: return s.ints;
    }
}

int fr_stat_leaders(const Franchise& F, int c, uint16_t* out, int max) {
    int n = 0;
    for (int i = 0; i < F.league.nplayers; i++) {
        int v = fr_leader_value(F, c, (uint16_t)i);
        if (v <= 0) continue;
        // insert in descending order, keep the top max
        int j;
        if (n < max) j = n++;
        else {
            if (fr_leader_value(F, c, out[max - 1]) >= v) continue;
            j = max - 1;
        }
        while (j > 0 && fr_leader_value(F, c, out[j - 1]) < v) { out[j] = out[j - 1]; j--; }
        out[j] = (uint16_t)i;
    }
    return n;
}

// -------------------------------------------------------------- saving
int fr_save(const Franchise& F) {
    return save::write("RG32_franchise", SK_FRANCHISE, FR_VERSION, &F, sizeof F);
}

// Defensive checks on a file whose checksum is fine but whose contents could
// still crash the game (indices out of range): treat it as corrupt.
bool fr_sane(const Franchise& F) {
    const League& L = F.league;
    if (F.user_team >= NUM_TEAMS || L.nplayers > MAX_PLAYERS || F.phase > FP_FREE_AGENCY || F.week > FR_WEEKS) return false;
    if (F.npo > FR_PO_GAMES || F.nprospects > FR_MAX_PROSPECTS || F.draft_pick > FR_DRAFT_PICKS || F.nnews > FR_NEWS) return false;
    if (F.difficulty > 2 || F.qtr_index > 8 || F.pen_freq > 3 || F.year == 0) return false;
    if (F.champion < -1 || F.champion >= NUM_TEAMS) return false;
    for (int i = 0; i < NUM_TEAMS; i++)
        if (F.draft_order[i] >= NUM_TEAMS) return false;
    for (int i = 0; i < F.draft_pick; i++)
        if (F.draft_log[i] != 0xFFFF && F.draft_log[i] >= L.nplayers) return false;
    for (int i = 0; i < FR_NEWS; i++)
        if (memchr(F.news[i], 0, sizeof F.news[i]) == 0) return false;   // unterminated text
    for (int g = 0; g < FR_GAMES; g++) {
        const FrGame& G = F.games[g];
        if (G.home >= NUM_TEAMS || G.away >= NUM_TEAMS || G.week >= FR_WEEKS) return false;
    }
    for (int i = 0; i < F.npo; i++)
        if (F.po[i].home >= NUM_TEAMS || F.po[i].away >= NUM_TEAMS || F.po[i].round > PR_FINAL) return false;
    for (int t = 0; t < NUM_TEAMS; t++) {
        const TeamRoster& R = L.rosters[t];
        if (R.count > ROSTER_MAX) return false;
        for (int i = 0; i < R.count; i++)
            if (R.ids[i] >= L.nplayers || L.players[R.ids[i]].team != t) return false;
        for (int p = 0; p < P_COUNT; p++)
            for (int d = 0; d < DEPTH_N; d++)
                if (R.depth[p][d] != 0xFFFF && R.depth[p][d] >= L.nplayers) return false;
    }
    for (int i = 0; i < L.nplayers; i++) {
        const Player& P = L.players[i];
        if (P.pos >= P_COUNT) return false;
        if (P.team >= NUM_TEAMS && P.team != TEAM_FA && P.team != TEAM_PROSPECT && P.team != TEAM_RETIRED) return false;
    }
    for (int i = 0; i < F.nprospects; i++)
        if (F.prospects[i] != 0xFFFF && F.prospects[i] >= L.nplayers) return false;
    for (int c = 0; c < 2; c++)
        for (int s = 0; s < 7; s++)
            if (F.seeds[c][s] < -1 || F.seeds[c][s] >= NUM_TEAMS) return false;
    return true;
}

int fr_load(Franchise& F) {
    int r = save::read("RG32_franchise", SK_FRANCHISE, FR_VERSION, FR_VERSION, &F, sizeof F);
    if (save::result_ok(r) && !fr_sane(F)) {
        // intact file, impossible contents: the previous save may still be good
        if (r == SAVE_OK && save::read_backup("RG32_franchise", SK_FRANCHISE, FR_VERSION, FR_VERSION, &F, sizeof F) == SAVE_RESTORED_BACKUP &&
            fr_sane(F))
            return SAVE_RESTORED_BACKUP;
        return SAVE_CORRUPT;
    }
    return r;
}

bool fr_save_exists() { return save::exists("RG32_franchise"); }
void fr_delete_save() { save::remove_all("RG32_franchise"); }
