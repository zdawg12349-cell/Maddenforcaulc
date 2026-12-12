#include "sim.h"
#include "../teams/teams.h"

namespace {

enum { U_QB, U_RB, U_WR, U_TE, U_OL, U_DL, U_LB, U_DB, U_K };

struct SimTeam {
    int lt;                      // league team
    float u[9];                  // unit ratings
    float pass_lean;             // style: share of pass calls
    int qb, rb[2], rec[5], k, p;
    float rec_w[5];
    int def[11];
    float def_w[11];
};

struct Sim {
    League* L;
    Rng rng;
    SimTeam t[2];
    GameStats* gs;
    int16_t score[2];
    float form[2];               // game-day form (+ home field), in rating points
};

int dp(const League& L, int team, int pos, int idx) { return depth_player(L, team, pos, idx); }

void build_team(Sim& s, int side, int lt) {
    SimTeam& T = s.t[side];
    const League& L = *s.L;
    T.lt = lt;
    for (int u = 0; u < 9; u++) T.u[u] = (float)unit_rating(L, lt, u);
    switch (g_teams[lt].off_style) {
    case OS_AIR_RAID: T.pass_lean = 0.66f; break;
    case OS_VERTICAL: T.pass_lean = 0.62f; break;
    case OS_WEST_COAST: T.pass_lean = 0.6f; break;
    case OS_GROUND_POUND: T.pass_lean = 0.44f; break;
    case OS_SPREAD_OPTION: T.pass_lean = 0.5f; break;
    default: T.pass_lean = 0.55f; break;
    }
    T.qb = dp(L, lt, P_QB, 0);
    T.rb[0] = dp(L, lt, P_HB, 0);
    T.rb[1] = dp(L, lt, P_HB, 1);
    if (T.rb[1] < 0) T.rb[1] = T.rb[0];
    T.rec[0] = dp(L, lt, P_WR, 0);
    T.rec[1] = dp(L, lt, P_WR, 1);
    T.rec[2] = dp(L, lt, P_WR, 2);
    T.rec[3] = dp(L, lt, P_TE, 0);
    T.rec[4] = T.rb[0];
    static const float base_w[5] = {0.27f, 0.22f, 0.13f, 0.2f, 0.18f};
    for (int i = 0; i < 5; i++) {
        T.rec_w[i] = 0;
        if (T.rec[i] < 0) continue;
        const Player& P = L.players[T.rec[i]];
        T.rec_w[i] = base_w[i] * (0.6f + (P.a[AT_CTH] + P.a[AT_RTE] + P.a[AT_SPD]) / 300.0f * 0.8f);
    }
    T.k = dp(L, lt, P_K, 0);
    T.p = dp(L, lt, P_P, 0);
    static const uint8_t dpos[11] = {P_DE, P_DE, P_DT, P_DT, P_OLB, P_OLB, P_MLB, P_CB, P_CB, P_FS, P_SS};
    static const uint8_t didx[11] = {0, 1, 0, 1, 0, 1, 0, 0, 1, 0, 0};
    static const float dw[11] = {0.06f, 0.06f, 0.06f, 0.05f, 0.11f, 0.1f, 0.16f, 0.09f, 0.08f, 0.11f, 0.12f};
    for (int i = 0; i < 11; i++) {
        T.def[i] = dp(L, lt, dpos[i], didx[i]);
        T.def_w[i] = T.def[i] >= 0 ? dw[i] : 0;
    }
}

PlayerStats* ps(Sim& s, int side, int id) { return id >= 0 ? s.gs->player(side, id) : 0; }

int pick_weighted(Rng& r, const float* w, int n) {
    float tot = 0;
    for (int i = 0; i < n; i++) tot += w[i];
    if (tot <= 0) return -1;
    float x = r.unit() * tot;
    for (int i = 0; i < n; i++) {
        if (x < w[i]) return i;
        x -= w[i];
    }
    return n - 1;
}

// exponential tail for breakaway plays
float expo(Rng& r, float mean) { return -logf(1.0f - r.unit() * 0.999f) * mean; }

void credit_tackle(Sim& s, int dside) {
    SimTeam& D = s.t[dside];
    int i = pick_weighted(s.rng, D.def_w, 11);
    if (i >= 0) {
        PlayerStats* p = ps(s, dside, D.def[i]);
        if (p) p->tackles++;
    }
}

enum DriveEnd { DE_TD, DE_FG, DE_FG_MISS, DE_PUNT, DE_TURNOVER, DE_DOWNS, DE_SAFETY, DE_TIME };

// One possession. yl = start yardline (own goal = 0). Returns how it ended and
// the opponent's next starting yardline in *next_yl.
int drive(Sim& s, int o, int yl0, int max_plays, int* next_yl) {
    int d = 1 - o;
    SimTeam& O = s.t[o];
    SimTeam& D = s.t[d];
    TeamGameStats& TO = s.gs->t[o];
    float yl = (float)yl0;
    int down = 1;
    float togo = 10;
    float ol_dl = (O.u[U_OL] - D.u[U_DL]);
    float pass_edge = (O.u[U_QB] - 75) * 0.5f + (O.u[U_WR] + O.u[U_TE] * 0.4f) / 1.4f - D.u[U_DB] + ol_dl * 0.4f;
    float run_edge = (O.u[U_RB] - 75) * 0.6f + O.u[U_OL] - (D.u[U_DL] * 0.6f + D.u[U_LB] * 0.4f);
    // "any given Sunday": form swings the matchup both ways
    pass_edge = pass_edge * 0.8f + s.form[o] - s.form[d];
    run_edge = run_edge * 0.8f + s.form[o] - s.form[d];
    for (int play = 0; play < max_plays; play++) {
        // fourth down decisions
        if (down == 4) {
            float kick_dist = 100 - yl + 17;
            int kpw = O.k >= 0 ? s.L->players[O.k].a[AT_KPW] : 60;
            float range = 38 + kpw * 0.2f;
            bool short_yd = togo <= 1.5f && yl > 40;
            if (!short_yd && kick_dist <= range) {
                int kac = O.k >= 0 ? s.L->players[O.k].a[AT_KAC] : 60;
                float p = rg_clamp(1.02f - (kick_dist - 20) * 0.011f - (80 - kac) * 0.004f, 0.25f, 0.99f);
                PlayerStats* k = ps(s, o, O.k);
                bool good = s.rng.unit() < p;
                if (k) {
                    k->fga++;
                    if (good) {
                        k->fgm++;
                        if ((int)kick_dist > k->fg_long) k->fg_long = (int16_t)kick_dist;
                    }
                }
                if (good) {
                    s.score[o] += 3;
                    *next_yl = 25;
                    return DE_FG;
                }
                *next_yl = rg_max(20, (int)(100 - yl + 7));
                return DE_FG_MISS;
            }
            if (!short_yd) {
                // punt
                PlayerStats* p = ps(s, o, O.p);
                int kpw2 = O.p >= 0 ? s.L->players[O.p].a[AT_KPW] : 60;
                float gross = 38 + kpw2 * 0.12f + s.rng.gauss() * 10.0f;
                float land = yl + gross;
                int ret = 0;
                if (land >= 100) { land = 80; gross = 80 - yl; }   // touchback
                else {
                    ret = (int)rg_max(0.0f, expo(s.rng, 6.0f) - 1.0f);
                    if (s.rng.chance(0.3f)) ret = 0;                   // fair catch
                    land -= ret;
                }
                if (p) { p->punts++; p->punt_yds += (int16_t)gross; }
                *next_yl = rg_clamp((int)(100 - land), 1, 99);
                return DE_PUNT;
            }
        }
        TO.plays++;
        float pass_p = O.pass_lean + (togo > 7 ? 0.18f : 0) - (togo < 3 ? 0.15f : 0) + (down == 3 && togo > 4 ? 0.15f : 0);
        float gain = 0;
        bool td = false;
        if (s.rng.unit() < pass_p) {
            // ----- pass
            float sack_p = rg_clamp(0.065f - ol_dl * 0.0025f, 0.02f, 0.14f);
            PlayerStats* q = ps(s, o, O.qb);
            if (s.rng.unit() < sack_p) {
                gain = -(4 + s.rng.unit() * 5);
                TO.sacks_allowed++;
                TO.pass_yds += (int16_t)gain;   // team passing yards are net of sacks
                if (q) q->sacked++;
                int pr = pick_weighted(s.rng, D.def_w, 4);
                PlayerStats* sk = ps(s, d, pr >= 0 ? D.def[pr] : -1);
                if (sk) { sk->sacks++; sk->tackles++; }
            } else {
                TO.pass_att++;
                if (q) q->pass_att++;
                int ri = pick_weighted(s.rng, O.rec_w, 5);
                int rid = ri >= 0 ? O.rec[ri] : -1;
                PlayerStats* r = ps(s, o, rid);
                if (r) r->targets++;
                float int_p = rg_clamp(0.024f - pass_edge * 0.0007f, 0.008f, 0.05f);
                float cmp_p = rg_clamp(0.63f + pass_edge * 0.006f - (togo > 10 ? 0.06f : 0), 0.4f, 0.82f);
                float x = s.rng.unit();
                if (x < int_p) {
                    if (q) q->pass_int++;
                    int di = pick_weighted(s.rng, D.def_w + 7, 4);
                    PlayerStats* dd = ps(s, d, di >= 0 ? D.def[7 + di] : -1);
                    if (dd) dd->ints++;
                    TO.turnovers++;
                    float spot = yl + 8 + s.rng.unit() * 12;
                    float ret = expo(s.rng, 7.0f);
                    float nyl = 100 - spot + ret;
                    if (nyl >= 100) {
                        s.score[d] += 7;
                        if (dd) dd->def_td++;
                        *next_yl = 25;
                        return DE_TURNOVER;
                    }
                    *next_yl = rg_clamp((int)nyl, 1, 99);
                    return DE_TURNOVER;
                } else if (x < int_p + cmp_p) {
                    float air = 3 + expo(s.rng, 5.0f + rg_max(0.0f, pass_edge) * 0.08f);
                    float yac = expo(s.rng, 3.5f);
                    gain = air + yac;
                    TO.pass_cmp++;
                    if (q) q->pass_cmp++;
                    if (r) r->rec++;
                    if (yl + gain >= 100) { gain = 100 - yl; td = true; }
                    if (q) q->pass_yds += (int16_t)gain;
                    if (r) r->rec_yds += (int16_t)gain;
                    TO.pass_yds += (int16_t)gain;
                    if (td) {
                        if (q) q->pass_td++;
                        if (r) r->rec_td++;
                    } else credit_tackle(s, d);
                } else {
                    // incomplete; occasionally broken up
                    if (s.rng.chance(0.35f)) {
                        int di = pick_weighted(s.rng, D.def_w + 4, 7);
                        PlayerStats* dd = ps(s, d, di >= 0 ? D.def[4 + di] : -1);
                        if (dd) dd->pd++;
                    }
                }
            }
        } else {
            // ----- run
            int rid = s.rng.chance(0.8f) ? O.rb[0] : (s.rng.chance(0.75f) ? O.rb[1] : O.qb);
            PlayerStats* r = ps(s, o, rid);
            TO.rush_att++;
            if (r) r->rush_att++;
            gain = 3.3f + run_edge * 0.05f + s.rng.gauss() * 5.0f;
            if (s.rng.chance(0.09f)) gain += expo(s.rng, 9.0f);
            gain = rg_max(gain, -4.0f);
            if (yl + gain >= 100) { gain = 100 - yl; td = true; }
            if (r) r->rush_yds += (int16_t)gain;
            TO.rush_yds += (int16_t)gain;
            if (td) {
                if (r) r->rush_td++;
            } else {
                credit_tackle(s, d);
                if (s.rng.chance(0.006f)) {
                    if (r) { r->fumbles++; r->fum_lost++; }
                    int di = pick_weighted(s.rng, D.def_w, 11);
                    PlayerStats* dd = ps(s, d, di >= 0 ? D.def[di] : -1);
                    if (dd) dd->ff++;
                    TO.turnovers++;
                    *next_yl = rg_clamp((int)(100 - (yl + gain)), 1, 99);
                    return DE_TURNOVER;
                }
            }
        }
        TO.total_yds += (int16_t)gain;
        if (td) {
            s.score[o] += 6;
            PlayerStats* k = ps(s, o, O.k);
            if (k) k->xpa++;
            if (s.rng.chance(0.95f)) {
                s.score[o] += 1;
                if (k) k->xpm++;
            }
            *next_yl = 25;
            return DE_TD;
        }
        yl += gain;
        if (yl <= 0) {
            s.score[d] += 2;
            *next_yl = 35;
            return DE_SAFETY;
        }
        togo -= gain;
        if (down == 3) TO.third_att++;
        if (togo <= 0) {
            if (down == 3) TO.third_conv++;
            TO.first_downs++;
            down = 1;
            togo = rg_min(10.0f, 100 - yl);
        } else if (++down > 4) {
            TO.fourth_att++;
            *next_yl = rg_clamp((int)(100 - yl), 1, 99);
            return DE_DOWNS;
        }
    }
    *next_yl = rg_clamp((int)(100 - yl), 1, 99);
    return DE_TIME;
}

} // namespace

void sim_game(League& L, int home, int away, int qtr_len_s, bool playoff, uint32_t seed, SimResult& out) {
    memset(&out, 0, sizeof out);
    Sim s;
    s.L = &L;
    s.rng = Rng(seed ? seed : 1);
    s.gs = &out.stats;
    s.score[0] = s.score[1] = 0;
    build_team(s, 0, home);
    build_team(s, 1, away);
    s.form[0] = s.rng.gauss() * 2.0f * 3.5f + 1.5f;   // home field
    s.form[1] = s.rng.gauss() * 2.0f * 3.5f;
    // every dressed starter gets a game played
    for (int side = 0; side < 2; side++) {
        int lt = side == 0 ? home : away;
        const TeamRoster& R = L.rosters[lt];
        for (int i = 0; i < R.count; i++) {
            const Player& P = L.players[R.ids[i]];
            if (P.injury) continue;
            PlayerStats* p = s.gs->player(side, R.ids[i]);
            if (p) p->gp = 1;
        }
    }
    float qmin = qtr_len_s / 60.0f;
    int drives = (int)(2.5f + qmin * 0.65f + 0.5f);
    drives = rg_clamp(drives + s.rng.range(-1, 1), 3, 13);
    int max_plays = rg_clamp((int)(qmin * 2.2f + 6), 7, 16);
    int poss = s.rng.range(0, 1);
    int yl = 25;
    for (int dr = 0; dr < drives * 2; dr++) {
        int q = 1 + dr * 4 / (drives * 2);
        int before[2] = {s.score[0], s.score[1]};
        int next = 25;
        drive(s, poss, yl, max_plays, &next);
        for (int t = 0; t < 2; t++) {
            int add = s.score[t] - before[t];
            if (add) out.stats.t[t].score_q[rg_clamp(q - 1, 0, 3)] += (int16_t)add;
        }
        // second-half kickoff goes to the other team
        if (dr == drives - 1) { poss = 1 - poss; yl = 25; continue; }
        poss = 1 - poss;
        yl = next;
    }
    // overtime: each side gets a possession; sudden death after that
    int ot_rounds = playoff ? 20 : 2;
    for (int r = 0; r < ot_rounds && s.score[0] == s.score[1]; r++) {
        out.overtime = true;
        for (int k = 0; k < 2; k++) {
            int before[2] = {s.score[0], s.score[1]};
            int next;
            drive(s, (r + k) & 1, 25, max_plays, &next);
            for (int t = 0; t < 2; t++) {
                int add = s.score[t] - before[t];
                if (add) out.stats.t[t].score_q[4] += (int16_t)add;
            }
            if (r > 0 && s.score[0] != s.score[1]) break;
        }
    }
    if (playoff && s.score[0] == s.score[1]) {
        // never leave a playoff game tied
        int w = s.rng.range(0, 1);
        s.score[w] += 3;
        out.stats.t[w].score_q[4] += 3;
    }
    out.score[0] = s.score[0];
    out.score[1] = s.score[1];
    for (int t = 0; t < 2; t++) out.stats.t[t].top_s = (int16_t)(qtr_len_s * 2 + s.rng.range(-60, 60) * (t ? -1 : 1));
}
