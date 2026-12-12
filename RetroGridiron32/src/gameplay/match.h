// The on-field match simulation: 22 players, ball, referees, AI, user
// control, special teams, penalties and play results. Rendering lives in
// match_render.cpp; the rules engine (rules.h) decides downs and scoring.
#pragma once
#include "rules.h"
#include "ball.h"
#include "passing.h"
#include "tackling.h"
#include "stats.h"
#include "../teams/playbook.h"
#include "../teams/teams.h"
#include "../entities/player.h"
#include "../engine/camera.h"

#define MATCH_VIEW_H 222         // 3D view height: the bottom strip belongs to the scoreboard

#define NFP 22
#define OFF0 0      // indices 0..10: team with the ball at the snap (kicking team on kickoffs)
#define DEF0 11     // indices 11..21: the other team

enum Job {
    J_NONE, J_QB, J_PASS_BLOCK, J_RUN_BLOCK, J_PULL, J_LEAD, J_ROUTE, J_CARRY, J_FAKE, J_BLOCK_RELEASE,
    J_RUSH, J_CONTAIN, J_BLITZ, J_MAN, J_ZONE, J_SPY, J_PURSUE, J_RET_BLOCK,
    J_KICKER, J_HOLDER, J_SNAPPER, J_PUNTER, J_COVER, J_RETURNER, J_KICK_BLOCK, J_KICK_RUSH, J_IDLE
};

enum PState { S_NORMAL, S_ENGAGED, S_GROUND, S_STUMBLE, S_DIVE, S_MOVE, S_CATCH, S_THROW, S_CELEBRATE, S_SET };

struct FieldPlayer {
    int16_t pid;                 // league player id
    int8_t team;                 // 0 home / 1 away
    uint8_t pos, body, number, skin;
    const Player* P;
    Vec2 p, v;                   // position / velocity (yards, yd/s)
    float face;                  // radians
    float top, acc;              // top speed / acceleration from attributes
    Vec2 want;                   // desired velocity this tick
    bool sprint;
    uint8_t st;                  // PState
    float st_t;                  // time in state / remaining
    uint8_t job;
    int8_t tgt;                  // man / block / pursuit target (player index)
    int8_t eng;                  // engaged with (player index), -1 none
    float shed;                  // block shed progress 0..1
    float eng_cool;              // cannot engage again until 0
    int8_t last_eng;
    bool holding;
    bool blocker;                // owns the engagement (the player who threw the block)
    float drive;                 // blocker's drive progress 0..1: at 1 the defender is put on the ground
    // routes
    uint8_t route, wp, nwp;
    Vec2 wps[4];
    bool settle, route_done;
    float release_t;
    int8_t side;                 // lateral sign used by backs' routes
    // coverage
    uint8_t zone;
    float react;                 // reaction delay remaining
    Vec2 seen_v;                 // perceived velocity of the man target
    Vec2 anchor;                 // alignment spot
    int8_t rush_gap2;            // lateral rush lane (half yards, offense-left +)
    // ball carrier / moves
    uint8_t move;
    float move_t, move_cool;
    int8_t move_dir;
    float stamina;
    uint8_t rec_key;             // 1..5 receiver icon (0 = none)
    bool user;
    bool eligible;
    float tackle_cool;
    uint8_t catch_type;
    // animation
    uint8_t anim;
    float anim_t, phase;
    Pose pose;
    float vis_lean;
    int8_t roster_idx;
};

struct Ref {
    Vec2 p, v;
    float face;
    uint8_t anim;
    float anim_t, phase;
    Pose pose;
    Vec2 home;
};

struct Flag {
    Vec3f p, v;
    bool active;
};

enum MatchPhase { MP_CALL, MP_LINEUP, MP_PRESNAP, MP_LIVE, MP_DEAD, MP_RESULT, MP_OVER };
enum CallKind { CALL_PLAY, CALL_PUNT, CALL_FG, CALL_KNEEL, CALL_SPIKE, CALL_KICKOFF, CALL_ONSIDE, CALL_XP, CALL_2PT };

struct PlayCall {
    uint8_t kind;
    int16_t off_play;
    bool flip;
    int16_t def_play;
    bool def_flip;
};

struct MatchSetup {
    League* league;
    int team[2];                 // league team index of home / away
    int uni[2];
    int difficulty;              // 0 easy 1 normal 2 hard
    int qtr_len_s;
    int pen_freq;                // 0..3
    int user_team;               // -1 CPU vs CPU, 0 home, 1 away
    bool fatigue;
    bool injuries;
    bool playoff;
    uint32_t seed;
    int rec_numbering;           // 0 left-to-right, 1 by role
    int camera;                  // CamMode preset
    float sub_threshold;         // auto-substitution stamina threshold (0 = off)
};

enum Notify {
    N_NONE, N_TOUCHDOWN, N_FIRST_DOWN, N_INTERCEPTION, N_SACK, N_FUMBLE, N_RECOVERED, N_FIELD_GOAL, N_NO_GOOD,
    N_INCOMPLETE, N_COMPLETE, N_BIG_HIT, N_PENALTY, N_TWO_MIN, N_GAME_WINNER, N_SAFETY, N_TOUCHBACK, N_TURNOVER_DOWNS,
    N_EXTRA_POINT, N_TWO_POINT, N_KICKOFF, N_END_QUARTER, N_HALFTIME, N_FINAL, N_OVERTIME, N_DELAY, N_TIMEOUT,
    N_FAIR_CATCH, N_INJURY, N_DEFLECTED, N_DROPPED, N_TURNOVER, N_FLAG
};

struct Notice {
    uint8_t kind;
    char text[44];
    char sub[44];
    float t;
    uint16_t color;
};

struct KickMeter {
    uint8_t stage;               // 0 aim, 1 power rising, 2 accuracy, 3 done
    float power, accuracy, t;
    float aim;                   // lateral aim (-1..1)
    bool dir_up;
};

struct Match {
    MatchSetup cfg;
    GameState gs;
    GameStats stats;
    Rng rng;
    Uniform uni[2];
    FieldPlayer fp[NFP];
    Ref refs[3];
    Flag flag;
    Ball ball;
    CameraRig rig;
    int cam_mode;                // user-selected camera preset
    uint8_t phase;
    float phase_t;
    float play_t;                // time since snap
    float play_clock;
    PlayCall call;
    PlayCall last_call[2];
    int8_t carrier;              // player index with the ball (-1)
    int8_t qb;                   // index of the passer
    int8_t user_idx;             // player controlled by the user (-1)
    bool user_on_offense;
    int off_team, def_team;      // team at the snap
    float los_x, dir;            // world x of the LOS and offense attack direction (+1/-1)
    float ball_y;                // lateral ball spot
    // play state
    bool pass_thrown, handed_off, ball_crossed_los, sacked_flag, qb_scramble;
    bool is_run_play, is_kick, play_dead, pending_end;
    float dead_t;
    PlayOutcome out;
    float max_x_gain;
    float release_t;
    int8_t pass_target;
    float pass_air_yards;
    uint8_t pass_type, pass_place;
    float throw_x;               // where the pass was thrown from
    bool in_tackle_box_throw;
    int8_t last_toucher_team;
    int8_t fumble_team;          // team that fumbled (stats)
    int8_t fumbler;
    int8_t kick_returner;
    bool kick_caught, kick_fair, kick_touched_rec, kick_live, kick_onside;
    float kick_x0;
    KickMeter meter;
    bool fg_resolved;
    int hard_counts;
    int audibles;
    float presnap_wait;          // CPU offense snap timer
    bool def_offside_drawn;
    Penalty pen;
    bool flag_thrown;
    int8_t tackler_credit[2];
    bool big_hit;
    float carrier_start_x;
    int8_t rush_count;
    float pump_t;
    int8_t last_carrier;
    bool slide;
    float qb_drop_x, qb_drop_y;
    float pocket_t;
    int8_t read_idx;
    float read_t;
    int8_t reads[5];
    int8_t nreads;
    bool snap_done;
    float snap_t;
    // fatigue per team roster index
    float stamina[2][ROSTER_MAX];
    uint8_t injured[2][ROSTER_MAX];
    float top_acc[2];            // time of possession, seconds
    // notifications
    Notice notes[3];
    int nnotes;
    // presentation
    float excitement;
    bool show_play_art;
    int8_t celebrate_team;
    float user_switch_cool;
    uint32_t frame;
    bool waiting_input;
    bool input_fresh;            // first simulation step of this rendered frame (key edges valid)
    float drop_time;             // seconds until the quarterback is set
    Vec2 drop_pt, mesh_pt;
    float hole_y;                // run aiming point (play-relative lateral)
    bool bite[NFP];              // fell for play action
    bool roughing_checked;
    float kick_power, kick_acc;

    void start(const MatchSetup& s);
    void update(float dt);                 // fixed-step simulation (call at SIM_HZ)
    void check_invariants() const;         // debug builds: state sanity checks
    void render();                         // 3D scene
    void submit_call(const PlayCall& c);   // the user's play call (CPU calls itself)
    bool needs_user_call() const;          // waiting in MP_CALL for the user's selection
    int user_side_call() const;            // 0 offense, 1 defense, -1 none
    void cpu_call(int side, PlayCall& c);
    bool call_timeout(int team);
    bool can_audible() const;              // user may change the play at the line now
    bool audible(const PlayCall& c);       // offense: off_play/flip, defense: def_play/def_flip
    void notify(int kind, const char* text, const char* sub = 0);
    int user_team() const { return cfg.user_team; }
    const Player& player(int idx) const { return *fp[idx].P; }
    bool over() const { return gs.phase == PH_GAME_OVER && phase == MP_OVER; }
    void auto_play_all(bool on) { cpu_only = on; }
    bool cpu_only;
    bool user_steered;           // the user moved their player with the arrows this tick

    // internals (match.cpp / match_ai.cpp / match_kick.cpp)
    void begin_lineup();
    void setup_scrimmage();
    void setup_kickoff();
    void setup_punt();
    void setup_fg();
    void place_player(int i, int team, int pid, int pos, float x_rel, float y_rel);
    int choose_personnel(int team, int pos, int depth, bool* used_roster);
    void assign_receiver_keys();
    void snap();
    void step_live(float dt);
    void step_presnap(float dt);
    void step_dead(float dt);
    void ai_player(int i, float dt);
    void ai_qb(int i, float dt);
    void ai_carrier(int i, float dt);
    void ai_blocker(int i, float dt);
    void ai_rusher(int i, float dt);
    void ai_coverage(int i, float dt);
    void ai_route(int i, float dt);
    void pass_interference_checks(float dt);   // contact before a pass arrives (both sides)
    void ai_pursuit(int i, float dt);
    void ai_kick(int i, float dt);
    void user_control(float dt);
    void physics(float dt);
    void engagements(float dt);
    void ball_update(float dt);
    void resolve_catch();
    void check_tackles(float dt);
    void check_boundaries();
    void handoff_logic(float dt);
    void throw_pass(int target, int type, int place);
    void throw_away();
    bool throw_away_target(Vec2* out) const;   // where a throw-away goes; false = it would be grounding
    void kick_ball(float power, float accuracy);
    void punt_logic(float dt);
    void kickoff_logic(float dt);
    void fg_logic(float dt);
    void end_play(int end_type);
    void fumble(int i, const Vec2& dir);
    void give_ball(int i);
    void change_possession_jobs();
    void finish_play();
    void apply_result();
    void update_refs(float dt);
    void update_anim(float dt);
    void pick_user_player(bool nearest_ball);
    void stats_play_end();
    void substitutions();
    int roster_index(int team, int pid) const;
    int L_pos(int pid) const;                        // league position of a player id
    Vec2 world(float x_rel, float y_rel) const;      // play-relative -> world
    Vec2 rel(const Vec2& w) const;                   // world -> play-relative
    float yards_past_los(const Vec2& w) const { return (w.x - los_x) * dir; }
    int nearest_opponent(int i, float* dist) const;
    int nearest_player_to(const Vec2& p, int team, float* dist, int exclude = -1) const;
    bool is_offense(int i) const { return i < DEF0; }
    void throw_flag(int type, int team, int num, float spot_x);
    void maybe_presnap_penalty();
};

extern Match g_match;

void engage(Match& m, int blocker, int defender);
void start_move(Match& m, int i, int move, int mdir);
void reset_catch_attempts();
void pass_pro_assign(Match& m);
void run_block_assign(Match& m);
Vec2 predict_receiver(const Match& m, int i, float T);
void kick_stats(Match& m);
float receiver_openness(const Match& m, int i, float* T_out);

#define SIM_HZ 30
#define SIM_DT (1.0f / SIM_HZ)
