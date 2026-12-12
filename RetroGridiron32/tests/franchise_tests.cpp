// FRANCHISE mode (system/franchise.cpp): league generation, the season flow,
// standings and tiebreakers, the 14-team playoff, the championship, the
// offseason (progression, retirements, draft, free agency), trades, injuries
// and stat leaders, across several complete seasons.
#include "test_common.h"
#include "system/franchise.h"
#include "system/settings.h"
#include "teams/teams.h"

static Franchise* F;
static const int USER = 5;

static bool roster_has(const League& L, int team, uint16_t pid) {
    for (int i = 0; i < L.rosters[team].count; i++)
        if (L.rosters[team].ids[i] == pid) return true;
    return false;
}

// every invariant a league must keep after any franchise operation; during
// the offseason (before free agency) a team may be short at a position
static bool league_ok(const League& L, char* why, bool lineup = true) {
    for (int t = 0; t < NUM_TEAMS; t++) {
        const TeamRoster& R = L.rosters[t];
        if (R.count < 22 || R.count > ROSTER_MAX) { sprintf(why, "team %d has %d players", t, R.count); return false; }
        for (int i = 0; i < R.count; i++) {
            if (R.ids[i] >= L.nplayers || L.players[R.ids[i]].team != t) { sprintf(why, "team %d roster entry %d", t, i); return false; }
            for (int j = i + 1; j < R.count; j++)
                if (R.ids[i] == R.ids[j]) { sprintf(why, "team %d lists a player twice", t); return false; }
        }
        for (int p = 0; p < P_COUNT; p++)
            for (int d = 0; d < DEPTH_N; d++) {
                uint16_t id = R.depth[p][d];
                if (id != 0xFFFF && (id >= L.nplayers || L.players[id].team != t)) { sprintf(why, "team %d depth chart", t); return false; }
            }
        if (!lineup) continue;
        if (roster_count_pos(L, t, P_QB) < 2 || roster_count_pos(L, t, P_K) < 1 || roster_count_pos(L, t, P_P) < 1) {
            sprintf(why, "team %d short of QB/K/P", t);
            return false;
        }
        if (R.depth[P_QB][0] == 0xFFFF || R.depth[P_K][0] == 0xFFFF) { sprintf(why, "team %d depth chart has no QB/K", t); return false; }
    }
    for (int i = 0; i < L.nplayers; i++) {
        const Player& P = L.players[i];
        if (P.team < NUM_TEAMS && !roster_has(L, P.team, (uint16_t)i)) { sprintf(why, "player %d not on roster", i); return false; }
        if (P.ovr > 99 || P.pos >= P_COUNT) { sprintf(why, "player %d ratings", i); return false; }
    }
    return true;
}

#define CHECK_LEAGUE(L) CHECK_LEAGUE_X(L, true)
#define CHECK_OFFSEASON_LEAGUE(L) CHECK_LEAGUE_X(L, false)
#define CHECK_LEAGUE_X(L, lineup)                          \
    do {                                                   \
        char why_[64] = "";                                \
        bool ok_ = league_ok(L, why_, lineup);             \
        CHECK(ok_);                                        \
        if (!ok_) printf("        %s\n", why_);           \
    } while (0)

static void play_regular_season(Franchise& f) {
    for (int guard = 0; guard < 40 && f.phase == FP_REGULAR; guard++) {
        fr_sim_week(f, true);
        CHECK(fr_week_done(f));
        fr_advance(f);
    }
}

static void play_playoffs(Franchise& f) {
    for (int guard = 0; guard < 10 && f.phase == FP_PLAYOFFS; guard++) {
        fr_sim_week(f, true);
        fr_advance(f);
    }
}

// --------------------------------------------------------------- new league
TEST(new_franchise) {
    fr_new(*F, USER, 2468);
    CHECK_EQ(F->year, 1);
    CHECK_EQ(F->week, 0);
    CHECK_EQ(F->phase, FP_REGULAR);
    CHECK_EQ(F->user_team, USER);
    CHECK_EQ(F->champion, -1);
    CHECK_EQ(F->qtr_index, 3);              // 4-minute quarters by default
    CHECK_EQ(qtr_seconds(F->qtr_index), 240);
    CHECK(fr_sane(*F));
    char why[64];
    CHECK(fr_schedule_valid(*F, why, sizeof why));
    CHECK_LEAGUE(F->league);
    for (int t = 0; t < NUM_TEAMS; t++) {
        int n = F->league.rosters[t].count;
        CHECK(n >= 24 && n <= ROSTER_MAX);
        // enough players to field eleven on each side and the kickers
        CHECK(roster_count_pos(F->league, t, P_QB) >= 1);
        CHECK(roster_count_pos(F->league, t, P_P) >= 1);
        int ol = 0, dl = 0, db = 0;
        for (int p = 0; p < P_COUNT; p++) {
            if (pos_is_ol(p)) ol += roster_count_pos(F->league, t, p);
            if (pos_is_dl(p)) dl += roster_count_pos(F->league, t, p);
            if (pos_is_db(p)) db += roster_count_pos(F->league, t, p);
        }
        CHECK(ol >= 5 && dl >= 4 && db >= 4);
        CHECK(team_ovr(F->league, t) > 50 && team_ovr(F->league, t) < 99);
    }
    // a pool of free agents exists from the start
    uint16_t fa[64];
    CHECK(fr_list_free_agents(*F, fa, 64, -1) > 20);
    CHECK(F->nnews >= 1);
}

TEST(team_identities_are_complete) {
    for (int t = 0; t < NUM_TEAMS; t++) {
        CHECK(g_teams[t].city && g_teams[t].city[0]);
        CHECK(g_teams[t].name && g_teams[t].name[0]);
        CHECK(g_teams[t].abbr && strlen(g_teams[t].abbr) >= 2 && strlen(g_teams[t].abbr) <= 3);
        CHECK(g_teams[t].off_style < OS_COUNT && g_teams[t].def_style < DS_COUNT);
        for (int u = t + 1; u < NUM_TEAMS; u++) {
            CHECK(strcmp(g_teams[t].abbr, g_teams[u].abbr) != 0);
            CHECK(strcmp(g_teams[t].name, g_teams[u].name) != 0);
        }
    }
}

// ------------------------------------------------------------ regular season
TEST(regular_season) {
    fr_new(*F, USER, 1357);
    // the user's game is left for the user when include_user is false
    fr_sim_week(*F, false);
    int ug = fr_team_game(*F, USER, 0);
    if (ug >= 0) {
        CHECK(!F->games[ug].played);
        CHECK(!fr_week_done(*F));
        fr_advance(*F);   // cannot advance past an unplayed game
        CHECK_EQ(F->week, 0);
    }
    play_regular_season(*F);
    CHECK_EQ(F->phase, FP_PLAYOFFS);
    CHECK_EQ(F->week, FR_WEEKS);
    int w = 0, l = 0, t = 0, pf = 0, pa = 0;
    for (int i = 0; i < NUM_TEAMS; i++) {
        const FrRecord& R = F->rec[i];
        CHECK_EQ(R.w + R.l + R.t, FR_GAMES_PER_TEAM);
        CHECK_EQ(R.dw + R.dl + R.dt, 6);
        CHECK_EQ(R.cw + R.cl + R.ct, 12);
        w += R.w;
        l += R.l;
        t += R.t;
        pf += R.pf;
        pa += R.pa;
    }
    CHECK_EQ(w, l);
    CHECK_EQ(t % 2, 0);
    CHECK_EQ(pf, pa);
    for (int g = 0; g < FR_GAMES; g++) {
        CHECK(F->games[g].played);
        CHECK(F->games[g].hs >= 0 && F->games[g].as >= 0);
        CHECK(F->games[g].hs <= 80 && F->games[g].as <= 80);
    }
    // better rosters win more often over a season
    int strong = 0, weak = 0, nstrong = 0, nweak = 0;
    for (int i = 0; i < NUM_TEAMS; i++) {
        int o = team_ovr(F->league, i);
        if (o >= 80) { strong += F->rec[i].w; nstrong++; }
        if (o <= 74) { weak += F->rec[i].w; nweak++; }
    }
    if (nstrong && nweak) CHECK(strong / (float)nstrong > weak / (float)nweak);
    CHECK_LEAGUE(F->league);
    CHECK(fr_sane(*F));
}

TEST(standings_order_and_seeds) {
    // continues from the finished regular season above
    CHECK_EQ(F->phase, FP_PLAYOFFS);
    for (int c = 0; c < 2; c++) {
        bool seen[NUM_TEAMS];
        memset(seen, 0, sizeof seen);
        for (int d = 0; d < 4; d++) {
            int o[4];
            fr_division_order(*F, c, d, o);
            for (int s = 0; s < 4; s++) {
                CHECK_EQ(g_teams[o[s]].conf, c);
                CHECK_EQ(g_teams[o[s]].div, d);
                CHECK(!seen[o[s]]);
                seen[o[s]] = true;
                if (s) CHECK(fr_win_pct(F->rec[o[s - 1]]) >= fr_win_pct(F->rec[o[s]]));
            }
            // the division winner holds one of the top four seeds
            bool seeded = false;
            for (int k = 0; k < 4; k++) if (F->seeds[c][k] == o[0]) seeded = true;
            CHECK(seeded);
        }
        int all[16];
        fr_conference_order(*F, c, all);
        for (int i = 1; i < 16; i++) CHECK(fr_win_pct(F->rec[all[i - 1]]) >= fr_win_pct(F->rec[all[i]]));
        // seven distinct seeds; wild cards ranked by record
        for (int s = 0; s < 7; s++) {
            CHECK(F->seeds[c][s] >= 0 && F->seeds[c][s] < NUM_TEAMS);
            CHECK_EQ(g_teams[F->seeds[c][s]].conf, c);
            for (int k = s + 1; k < 7; k++) CHECK(F->seeds[c][s] != F->seeds[c][k]);
        }
        for (int s = 1; s < 4; s++) CHECK(fr_win_pct(F->rec[F->seeds[c][s - 1]]) >= fr_win_pct(F->rec[F->seeds[c][s]]));
        for (int s = 5; s < 7; s++) CHECK(fr_win_pct(F->rec[F->seeds[c][s - 1]]) >= fr_win_pct(F->rec[F->seeds[c][s]]));
        // no non-playoff team has a better record than the last wild card
        for (int i = 0; i < 16; i++) {
            int t = all[i];
            bool in = false;
            for (int s = 0; s < 7; s++) if (F->seeds[c][s] == t) in = true;
            if (!in) CHECK(fr_win_pct(F->rec[t]) <= fr_win_pct(F->rec[F->seeds[c][6]]));
        }
    }
    char b[16];
    FrRecord r;
    memset(&r, 0, sizeof r);
    r.w = 10;
    r.l = 6;
    r.t = 1;
    fr_record_str(r, b, sizeof b);
    CHECK_STR(b, "10-6-1");
    CHECK_NEAR(fr_win_pct(r), 10.5f / 17, 1e-5);
    r.t = 0;
    fr_record_str(r, b, sizeof b);
    CHECK_STR(b, "10-6");
}

TEST(playoff_bracket) {
    CHECK_EQ(F->phase, FP_PLAYOFFS);
    CHECK_EQ(fr_po_round(*F), PR_WILDCARD);
    // wild card: 2v7, 3v6, 4v5 in each conference; the top seed rests
    CHECK_EQ(F->npo, 6);
    for (int i = 0; i < 6; i++) {
        const FrPoGame& G = F->po[i];
        CHECK_EQ(G.round, PR_WILDCARD);
        CHECK_EQ(G.hseed + G.aseed, 9);
        CHECK(G.hseed < G.aseed);   // the better seed is at home
        CHECK(G.home != F->seeds[G.conf][0] && G.away != F->seeds[G.conf][0]);
    }
    int idx = fr_po_current(*F);
    CHECK(idx >= 0 && idx < F->npo);
    play_playoffs(*F);
    CHECK_EQ(F->phase, FP_SEASON_OVER);
    CHECK_EQ(F->npo, FR_PO_GAMES);   // 6 + 4 + 2 + 1 games
    int per_round[4] = {0, 0, 0, 0};
    for (int i = 0; i < F->npo; i++) {
        const FrPoGame& G = F->po[i];
        CHECK(G.played);
        CHECK(G.hs != G.as);         // playoff games always have a winner
        per_round[G.round]++;
        if (G.round == PR_DIVISIONAL) {
            // the top seed hosts the lowest remaining seed
            if (G.home == F->seeds[G.conf][0]) {
                for (int k = 0; k < F->npo; k++)
                    if (F->po[k].round == PR_DIVISIONAL && F->po[k].conf == G.conf && k != i) CHECK(F->po[k].aseed < G.aseed);
            }
        }
    }
    CHECK_EQ(per_round[0], 6);
    CHECK_EQ(per_round[1], 4);
    CHECK_EQ(per_round[2], 2);
    CHECK_EQ(per_round[3], 1);
    const FrPoGame& fin = F->po[FR_PO_GAMES - 1];
    CHECK_EQ(fin.round, PR_FINAL);
    CHECK(g_teams[fin.home].conf != g_teams[fin.away].conf);   // one champion from each conference
    int winner = fin.hs > fin.as ? fin.home : fin.away;
    CHECK_EQ(F->champion, winner);
    CHECK_EQ(F->titles[winner], 1);
    CHECK_EQ(fr_po_round(*F), 4);
    CHECK_STR(po_round_name(PR_FINAL), "CHAMPIONSHIP");
}

TEST(season_stats_and_leaders) {
    for (int c = 0; c < FR_LEADER_CATS; c++) {
        uint16_t top[10];
        int n = fr_stat_leaders(*F, c, top, 10);
        CHECK(n > 0);
        for (int i = 0; i < n; i++) {
            CHECK(fr_leader_value(*F, c, top[i]) > 0);
            if (i) CHECK(fr_leader_value(*F, c, top[i - 1]) >= fr_leader_value(*F, c, top[i]));
        }
        CHECK(fr_leader_category(c)[0] != 0);
    }
    // a starting quarterback threw for thousands of yards over 17 games + playoffs
    uint16_t qb[1];
    CHECK_EQ(fr_stat_leaders(*F, 0, qb, 1), 1);
    CHECK(F->season[qb[0]].pass_yds > 1500);
    CHECK(F->season[qb[0]].pass_att >= F->season[qb[0]].pass_cmp);
}

// ------------------------------------------------------------------ offseason
TEST(offseason_progression_and_draft) {
    CHECK_EQ(F->phase, FP_SEASON_OVER);
    int champion = F->champion;
    static uint8_t age_before[MAX_PLAYERS];
    int n_before = F->league.nplayers;
    for (int i = 0; i < n_before; i++) age_before[i] = F->league.players[i].age;
    (void)age_before;
    fr_advance(*F);   // progression, retirements, prospects, draft order
    CHECK_EQ(F->phase, FP_DRAFT);
    CHECK(F->nprospects > 100);
    CHECK_OFFSEASON_LEAGUE(F->league);
    // draft order: every team once, the champion last
    bool seen[NUM_TEAMS];
    memset(seen, 0, sizeof seen);
    for (int i = 0; i < NUM_TEAMS; i++) {
        CHECK(F->draft_order[i] < NUM_TEAMS);
        CHECK(!seen[F->draft_order[i]]);
        seen[F->draft_order[i]] = true;
    }
    CHECK_EQ(F->draft_order[NUM_TEAMS - 1], champion);
    // the first pick belongs to a team that missed the playoffs
    int first = F->draft_order[0];
    for (int c = 0; c < 2; c++)
        for (int s = 0; s < 7; s++) CHECK(F->seeds[c][s] != first);
    for (int i = 0; i < F->nprospects; i++) {
        const Player& P = F->league.players[F->prospects[i]];
        CHECK_EQ(P.team, TEAM_PROSPECT);
        CHECK(P.age >= 21 && P.age <= 23);
    }
    // the CPU picks until it is the user's turn; the user picks; repeat
    int user_picks = 0;
    while (F->draft_pick < FR_DRAFT_PICKS) {
        fr_draft_auto_until_user(*F);
        if (F->draft_pick >= FR_DRAFT_PICKS) break;
        CHECK_EQ(fr_draft_current_team(*F), USER);
        int slot = fr_ai_draft_choice(*F, USER);
        CHECK(slot >= 0);
        uint16_t pid = F->prospects[slot];
        int before = F->draft_pick;
        fr_draft_pick(*F, slot);
        CHECK_EQ(F->draft_pick, before + 1);
        CHECK_EQ(F->league.players[pid].team, USER);
        CHECK(roster_has(F->league, USER, pid));
        // a player can only be drafted once
        fr_draft_pick(*F, slot);
        user_picks++;
    }
    CHECK_EQ(user_picks, FR_DRAFT_ROUNDS);
    CHECK_EQ(fr_draft_current_team(*F), -1);
    for (int i = 0; i < FR_DRAFT_PICKS; i++) {
        uint16_t pid = F->draft_log[i];
        CHECK(pid < F->league.nplayers);
        CHECK_EQ(F->league.players[pid].team, F->draft_order[i % NUM_TEAMS]);
    }
    CHECK_OFFSEASON_LEAGUE(F->league);
    fr_advance(*F);
    CHECK_EQ(F->phase, FP_FREE_AGENCY);
    for (int i = 0; i < F->nprospects; i++) CHECK(F->league.players[F->prospects[i]].team != TEAM_PROSPECT);
}

TEST(new_season_starts_clean) {
    CHECK_EQ(F->phase, FP_FREE_AGENCY);
    fr_advance(*F);
    CHECK_EQ(F->phase, FP_REGULAR);
    CHECK_EQ(F->year, 2);
    CHECK_EQ(F->week, 0);
    CHECK_EQ(F->npo, 0);
    char why[64];
    CHECK(fr_schedule_valid(*F, why, sizeof why));
    for (int t = 0; t < NUM_TEAMS; t++) CHECK_EQ(F->rec[t].w + F->rec[t].l + F->rec[t].t, 0);
    for (int g = 0; g < FR_GAMES; g++) CHECK(!F->games[g].played);
    for (int i = 0; i < F->league.nplayers; i++) {
        CHECK(F->league.players[i].team != TEAM_RETIRED);   // compacted away
        CHECK_EQ(F->season[i].gp, 0);
    }
    CHECK_LEAGUE(F->league);
    CHECK(fr_sane(*F));
    CHECK_EQ(F->titles[F->champion], 1);   // history carries over
}

TEST(progression_by_age) {
    // young high-potential players improve, veterans decline (on average)
    fr_new(*F, USER, 4242);
    static uint8_t ovr0[MAX_PLAYERS], age0[MAX_PLAYERS];
    for (int i = 0; i < F->league.nplayers; i++) {
        ovr0[i] = F->league.players[i].ovr;
        age0[i] = F->league.players[i].age;
    }
    fr_progression(*F);
    double young = 0, old = 0;
    int ny = 0, no = 0;
    for (int i = 0; i < F->league.nplayers; i++) {
        const Player& P = F->league.players[i];
        CHECK_EQ(P.age, age0[i] + 1);
        CHECK_EQ(P.ovr, compute_ovr(P));
        int d = (int)P.ovr - ovr0[i];
        if (age0[i] <= 23 && P.dev >= 1) { young += d; ny++; }
        if (age0[i] >= 31) { old += d; no++; }
        for (int a = 0; a < AT_COUNT; a++) CHECK(P.a[a] <= 99);
    }
    CHECK(ny > 5 && no > 5);
    CHECK(young / ny > 1.0);
    CHECK(old / no < -1.0);
}

TEST(retirements) {
    fr_new(*F, USER, 99);
    // make a few veterans 37 years old: almost all of them retire
    int vets = 0, retired = 0;
    for (int i = 0; i < F->league.nplayers && vets < 40; i += 17) {
        Player& P = F->league.players[i];
        if (P.team >= NUM_TEAMS || P.pos == P_QB || P.pos == P_K) continue;
        P.age = 37;
        vets++;
    }
    fr_retirements(*F);
    for (int i = 0; i < F->league.nplayers; i++)
        if (F->league.players[i].age == 37 && F->league.players[i].team == TEAM_RETIRED) retired++;
    CHECK(retired > vets * 6 / 10);
    league_compact(F->league);
    for (int t = 0; t < NUM_TEAMS; t++) {
        const TeamRoster& R = F->league.rosters[t];
        for (int i = 0; i < R.count; i++) CHECK(F->league.players[R.ids[i]].team == t);
    }
}

// ------------------------------------------------------- trades / free agents
static uint16_t best_at(const League& L, int team, int pos) {
    int d = depth_player(L, team, pos, 0);
    return d < 0 ? 0xFFFF : (uint16_t)d;
}

TEST(trade_values) {
    Player p;
    memset(&p, 0, sizeof p);
    p.pos = P_WR;
    p.age = 27;
    p.ovr = 70;
    int v70 = fr_trade_value(p);
    p.ovr = 90;
    int v90 = fr_trade_value(p);
    CHECK(v90 > v70 * 2);
    p.pos = P_QB;
    CHECK(fr_trade_value(p) > v90);
    p.pos = P_K;
    CHECK(fr_trade_value(p) < v90);
    p.pos = P_WR;
    p.age = 23;
    CHECK(fr_trade_value(p) > v90);
    p.age = 33;
    CHECK(fr_trade_value(p) < v90);
    p.age = 27;
    p.dev = 3;
    CHECK(fr_trade_value(p) > v90);
    p.ovr = 30;
    CHECK(fr_trade_value(p) >= 1);
}

TEST(trades) {
    fr_new(*F, USER, 31337);
    int other = (USER + 9) % NUM_TEAMS;
    char why[64];
    // a lopsided request is refused with a reason
    uint16_t my_k = best_at(F->league, USER, P_K), their_wr = best_at(F->league, other, P_WR);
    int backup = depth_player(F->league, USER, P_WR, 3);
    CHECK(backup >= 0);
    uint16_t my_backup = (uint16_t)backup;
    CHECK(!fr_trade_accept(*F, other, &my_backup, 1, &their_wr, 1, why, sizeof why));
    CHECK(strstr(why, "WANTS MORE VALUE") != 0);
    // offering more value than asked is accepted and executed
    uint16_t my_qb = best_at(F->league, USER, P_QB), their_hb = best_at(F->league, other, P_HB);
    bool ok = fr_trade_accept(*F, other, &my_qb, 1, &their_hb, 1, why, sizeof why);
    if (F->league.players[my_qb].ovr > F->league.players[their_hb].ovr) {
        CHECK(ok);
        CHECK(strstr(why, "ACCEPT") != 0);
        int uc = F->league.rosters[USER].count, oc = F->league.rosters[other].count;
        CHECK(fr_trade_execute(*F, other, &my_qb, 1, &their_hb, 1));
        CHECK_EQ(F->league.players[my_qb].team, other);
        CHECK_EQ(F->league.players[their_hb].team, USER);
        CHECK(roster_has(F->league, other, my_qb) && !roster_has(F->league, USER, my_qb));
        CHECK(roster_has(F->league, USER, their_hb) && !roster_has(F->league, other, their_hb));
        CHECK_EQ(F->league.rosters[USER].count, uc);
        CHECK_EQ(F->league.rosters[other].count, oc);
        CHECK_EQ(F->user_trades, 1);
        CHECK_LEAGUE(F->league);
    }
    // invalid requests
    CHECK(!fr_trade_accept(*F, USER, &my_k, 1, &their_wr, 1, why, sizeof why));
    CHECK(!fr_trade_accept(*F, other, &my_k, 0, &their_wr, 1, why, sizeof why));
    uint16_t not_mine = best_at(F->league, other, P_C);
    CHECK(!fr_trade_accept(*F, other, &not_mine, 1, &their_wr, 1, why, sizeof why));
    CHECK(strstr(why, "INVALID") != 0);
    // injured players and the only kicker are off the table
    uint16_t their_k = best_at(F->league, other, P_K);
    if (roster_count_pos(F->league, other, P_K) == 1) {
        uint16_t my_wr = best_at(F->league, USER, P_WR);
        CHECK(!fr_trade_accept(*F, other, &my_wr, 1, &their_k, 1, why, sizeof why));
        CHECK(strstr(why, "ONLY") != 0);
    }
    if (roster_count_pos(F->league, USER, P_K) == 1) {
        uint16_t big[1] = {best_at(F->league, other, P_WR)};
        CHECK(!fr_trade_accept(*F, other, &my_k, 1, big, 1, why, sizeof why));
        uint16_t my_two[2] = {my_k, best_at(F->league, USER, P_HB)};
        uint16_t their_p = best_at(F->league, other, P_P);
        CHECK(!fr_trade_accept(*F, other, my_two, 2, &their_p, 1, why, sizeof why));
        CHECK(strstr(why, "YOU WOULD HAVE NO K") != 0);
    }
    // the same player twice is not a trade
    uint16_t dup[2] = {my_k, my_k};
    CHECK(!fr_trade_accept(*F, other, dup, 2, &their_wr, 1, why, sizeof why));
    uint16_t their_te = best_at(F->league, other, P_TE);
    F->league.players[their_te].injury = 3;
    uint16_t my_wr = best_at(F->league, USER, P_WR);
    CHECK(!fr_trade_accept(*F, other, &my_wr, 1, &their_te, 1, why, sizeof why));
    CHECK(strstr(why, "INJURED") != 0);
    F->league.players[their_te].injury = 0;
    // the deadline and the playoffs
    F->week = FR_TRADE_DEADLINE_WEEK;
    CHECK(!fr_trade_accept(*F, other, &my_wr, 1, &their_te, 1, why, sizeof why));
    CHECK(strstr(why, "DEADLINE") != 0);
    F->week = 0;
    F->phase = FP_PLAYOFFS;
    CHECK(!fr_trade_accept(*F, other, &my_wr, 1, &their_te, 1, why, sizeof why));
    F->phase = FP_REGULAR;
    // a refused trade changes nothing
    int before = F->league.players[my_wr].team;
    CHECK(!fr_trade_execute(*F, other, &my_k, 1, &their_wr, 1));
    CHECK_EQ(F->league.players[my_wr].team, before);
}

TEST(free_agents_sign_and_release) {
    fr_new(*F, USER, 555);
    static uint16_t fa[MAX_PLAYERS];
    int n = fr_list_free_agents(*F, fa, MAX_PLAYERS, -1);
    CHECK(n > 0);
    for (int i = 1; i < n; i++) CHECK(F->league.players[fa[i - 1]].ovr >= F->league.players[fa[i]].ovr);
    int nqb = fr_list_free_agents(*F, fa, MAX_PLAYERS, P_QB);
    for (int i = 0; i < nqb; i++) CHECK_EQ(F->league.players[fa[i]].pos, P_QB);
    n = fr_list_free_agents(*F, fa, MAX_PLAYERS, -1);
    uint16_t pid = fa[0];
    int count = F->league.rosters[USER].count;
    CHECK(fr_sign_free_agent(*F, USER, pid));
    CHECK_EQ(F->league.players[pid].team, USER);
    CHECK_EQ(F->league.rosters[USER].count, count + 1);
    CHECK(!fr_sign_free_agent(*F, USER, pid));   // not a free agent any more
    // jersey numbers stay unique on the team
    const TeamRoster& R = F->league.rosters[USER];
    for (int i = 0; i < R.count; i++)
        for (int j = i + 1; j < R.count; j++) CHECK(F->league.players[R.ids[i]].number != F->league.players[R.ids[j]].number);
    CHECK(fr_release_player(*F, USER, pid));
    CHECK_EQ(F->league.players[pid].team, TEAM_FA);
    CHECK(!fr_release_player(*F, USER, pid));
    // the last quarterback cannot be released
    while (roster_count_pos(F->league, USER, P_QB) > 1) {
        uint16_t q = best_at(F->league, USER, P_QB);
        CHECK(fr_release_player(*F, USER, q));
    }
    CHECK(!fr_release_player(*F, USER, best_at(F->league, USER, P_QB)));
    if (roster_count_pos(F->league, USER, P_P) == 1) CHECK(!fr_release_player(*F, USER, best_at(F->league, USER, P_P)));
    // a full roster cannot sign anyone
    n = fr_list_free_agents(*F, fa, MAX_PLAYERS, -1);
    int k = 0;
    while (F->league.rosters[USER].count < ROSTER_MAX && k < n) fr_sign_free_agent(*F, USER, fa[k++]);
    n = fr_list_free_agents(*F, fa, MAX_PLAYERS, -1);
    if (n > 0) CHECK(!fr_sign_free_agent(*F, USER, fa[0]));
    CHECK_LEAGUE(F->league);
}

TEST(injuries_heal_week_by_week) {
    fr_new(*F, USER, 808);
    uint16_t hb = best_at(F->league, USER, P_HB);
    // out 3 games: stored as 4 because the weekly tick runs before the next game
    fr_apply_match_injuries(*F, USER, hb, 3);
    CHECK_EQ(F->league.players[hb].injury, 4);
    // an injured starter leaves the top of the depth chart
    CHECK(depth_player(F->league, USER, P_HB, 0) != hb);
    for (int w = 0; w < 3; w++) fr_weekly_injury_tick(*F);
    CHECK_EQ(F->league.players[hb].injury, 1);
    CHECK(depth_player(F->league, USER, P_HB, 0) != hb);
    fr_weekly_injury_tick(*F);
    CHECK_EQ(F->league.players[hb].injury, 0);
    CHECK_EQ(depth_player(F->league, USER, P_HB, 0), hb);   // back in the lineup
    fr_weekly_injury_tick(*F);
    CHECK_EQ(F->league.players[hb].injury, 0);
    // a shorter injury never shortens a longer one
    fr_apply_match_injuries(*F, USER, hb, 5);
    fr_apply_match_injuries(*F, USER, hb, 1);
    CHECK_EQ(F->league.players[hb].injury, 6);
}

TEST(news_feed) {
    fr_new(*F, USER, 11);
    for (int i = 0; i < 25; i++) fr_news(*F, "ITEM %d", i);
    CHECK_EQ(F->nnews, FR_NEWS);
    CHECK_STR(F->news[0], "ITEM 24");   // newest first
    // long items are cut, never overflow
    fr_news(*F, "%s", "AN EXTREMELY LONG HEADLINE THAT GOES ON AND ON FOR FAR TOO MANY CHARACTERS");
    CHECK(strlen(F->news[0]) < sizeof F->news[0]);
}

TEST(several_complete_seasons_stay_consistent) {
    fr_new(*F, USER, 2024);
    for (int season = 0; season < 3; season++) {
        play_regular_season(*F);
        CHECK_EQ(F->phase, FP_PLAYOFFS);
        play_playoffs(*F);
        CHECK_EQ(F->phase, FP_SEASON_OVER);
        CHECK(F->champion >= 0);
        fr_advance(*F);
        CHECK_EQ(F->phase, FP_DRAFT);
        fr_draft_auto_until_user(*F);
        while (F->draft_pick < FR_DRAFT_PICKS) {
            fr_draft_pick(*F, fr_ai_draft_choice(*F, fr_draft_current_team(*F)));
            fr_draft_auto_until_user(*F);
        }
        fr_advance(*F);
        fr_advance(*F);
        CHECK_EQ(F->phase, FP_REGULAR);
        CHECK_EQ(F->year, season + 2);
        CHECK(fr_sane(*F));
        CHECK_LEAGUE(F->league);
        char why[64];
        CHECK(fr_schedule_valid(*F, why, sizeof why));
        CHECK(F->league.nplayers < MAX_PLAYERS - 200);   // the player table does not fill up
    }
    int titles = 0;
    for (int t = 0; t < NUM_TEAMS; t++) titles += F->titles[t];
    CHECK_EQ(titles, 3);
}

static int run_all() {
    if (!fr_alloc()) {
        printf("franchise_tests: out of memory\n");
        return 1;
    }
    F = g_fr;
    int r = rgtest::run("franchise_tests");
    fr_free();
    return r;
}

int main() { return run_all(); }
