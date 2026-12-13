# Design

This document describes how RETRO GRIDIRON 32 is put together, for anyone
reading or changing the code. Players should start with
[README.md](README.md) and [CONTROLS.md](CONTROLS.md). Measured figures are
in [PERFORMANCE.md](PERFORMANCE.md).

## Goals and constraints

- **Target.** The TI-Nspire CX II running Ndless:
  - an ARM926EJ-S CPU with **no floating-point unit**;
  - a 320 × 240 colour screen with 16-bit RGB565 pixels;
  - the keypad as the only input;
  - files stored in the calculator's own file system.
- **Self-contained.** One `.tns` program with no external data files. The
  only files the game writes are its saves and the benchmark report.
- **Original.** Every team, name, colour scheme, emblem, model and animation
  is made for this game. See [ASSETS.md](ASSETS.md).
- **Testable away from the calculator.** The game logic doesn't depend on
  the calculator. The same sources build:
  - a headless PC program, used by the tests, the screen tour and the
    benchmark;
  - an emulated ARM926 program.

## Code map

All of the game's own code is C++11 without exceptions or RTTI. Line counts
include headers.

| Folder | Lines | Contents |
|---|---|---|
| `src/main.cpp` | 88 | Entry point and main loop |
| `src/platform/` | 656 | Screen buffers, 2D drawing and the bitmap font; key input; timer; file paths; free-heap probe. `nspire_platform.cpp` is the only file that touches Ndless or the hardware. |
| `src/engine/` | 790 | 16.16 fixed-point maths; camera and camera rig; scanline rasteriser with a 16-bit depth buffer; 3D front end (clipping, culling, lighting, boxes, ground pass) |
| `src/entities/` | 746 | Articulated player and referee models; the stadium, field markings and crowd |
| `src/animation/` | 653 | 11-bone poses, blending and 75 procedural or key-posed animations |
| `src/teams/` | 1,196 | The 32 teams, uniforms and emblems; players, ratings and the league; offensive and defensive playbooks and routes |
| `src/gameplay/` | 6,888 | Rules engine, penalty catalogue, ball flight, passing and catching models, tackling model, the match (AI, special teams, presentation) and the statistical game simulator |
| `src/system/` | 1,715 | Franchise mode, the save system and settings |
| `src/interface/` | 3,761 | Screen state machine, in-game runner and pause menu, HUD, play calling, front-end menus, franchise screens |
| `tests/` | 3,953 | Eight C++ test suites (141 tests) and the fixture they share |
| `tools/` | 1,024 | `tour.cpp` (end-to-end run of every screen) and `asset_converter.py` |

Dependencies run downwards:

- `interface` uses everything below it, and nothing includes `interface`.
- `system` uses `gameplay`, and nothing below `system` includes it.
- `gameplay` uses `teams`, `entities`, `engine` and `platform`.
- `teams` and `entities` sit side by side: a team's uniform is drawn by the
  character models. They use `animation`, `engine` and `platform`.
- `engine` uses only `platform`, and `platform` uses only `common.h`.
- `gameplay/rules.cpp`, `passing.cpp`, `tackling.cpp` and `penalties.cpp`
  are pure functions with no rendering or global state. That is why the
  tests can drive them directly.

## Main loop and timing

`src/main.cpp` does one thing per frame:

1. Read the keypad once (`input::poll`).
2. Measure the frame's real duration with `plat::FrameClock`, from the SP804
   timer (see [PERFORMANCE.md](PERFORMANCE.md#timer)).
3. Call `app::frame(dt, measured)`:
   - `dt` is clamped to 1–250 ms;
   - `measured` is the unclamped time, which the FPS counter uses.
4. Present the 320 × 240 frame with `lcd_blit`.

Menus update once per frame. A match runs a **fixed 30 Hz simulation**
(`SIM_HZ`, `SIM_DT = 1/30 s`) from an accumulator:

- A frame runs as many steps as have come due, at most four, then renders
  once.
- Only the first step of a frame sees freshly pressed keys
  (`input_fresh`), so one tap never counts twice.

Because the step is fixed, the same inputs and seed give the same game
whatever the frame rate. That is what makes the tests, the benchmark and the
tour repeatable.

## Rendering

**Coordinates.** The field is in yards:

- **x** runs along the field, with goal lines at 0 and 100 and end lines at
  −10 and 110;
- **y** runs across it, with sidelines at 0 and 53.33;
- **z** is up.

### Camera (`engine/camera.*`)

- `CameraRig::update` places the eye and target for the current mode:
  broadcast, QB, running, defense, kick, overview, sideline, menu. It eases
  them towards the target with an exponential filter.
- It also derives the camera's right, up and forward axes. Gameplay maps the
  arrow keys through the right and forward axes, so "up" always means "away
  from the viewer". Keeping them current in the update means steering never
  depends on a frame having been drawn.
- `Camera::setup` adds the projection (focal length from the horizontal FOV)
  and a fixed-point world-to-camera matrix.

### 3D front end (`engine/renderer.*`)

- **Two arithmetic paths:**
  - static geometry (stadium shell, goal posts, scoreboard) uses a float
    path;
  - everything drawn many times per frame (player boxes, crowd) uses a
    16.16 fixed-point path (`M34`, `V3`). The ARM926 has no FPU, so float
    maths there is software-emulated.
- **Clipping.** Polygons are clipped against a near plane at 0.3 yd, and
  against the side planes only when a vertex is outside a guard band.
  Back-faces are culled.
- **Lighting.** Flat-shaded: one light direction, an ambient term and a
  diffuse term, applied per face by scaling the RGB565 colour.
- **The field is drawn first, as a painter's pass** with no depth test:
  turf stripes, end zones, emblem, numbers, lines and shadows. Field
  markings are pre-built rectangles grouped by word and culled per group.
- **Characters** are articulated boxes. Each box can taper, so a torso can be
  wider at the shoulders. Each bone's matrix is combined with the view once
  per character.
  - Players have three levels of detail (11, 19 or 23 boxes); referees have
    16 or 20.
  - The level is chosen by distance and the quality setting.
- **Crowd.** 9,552 spectators, 1 byte each:
  - a shirt colour index plus an animation phase;
  - drawn as depth-tested screen rectangles, one projected point each;
  - they bob in their seats, and raise their arms when a play is exciting.

### Rasteriser (`engine/rasterizer.*`)

- **Triangles.** Scanline triangles with 1/16-pixel sub-pixel precision
  (Q4).
- **Depth.** Depth is a scaled 1/z, which is linear in screen space, so it
  interpolates exactly per span. It is stored in a 16-bit buffer.
- **Rectangles.** `zrect` and `zrect_nowrite` are depth-tested rectangles
  for sprites.
- **Statistics.** The rasteriser counts triangles, rectangles and pixels
  tested. The benchmark reports them.

### 2D (`platform/display.*`)

- **Drawing.** Filled and tinted rectangles, lines, team emblems, and text
  in a 5 × 7 bitmap font at 1× or 2×.
- **Font data.** The font is generated from `assets/fonts/font5x7.png` (see
  [ASSETS.md](ASSETS.md)).
- **Where it's used.** The HUD, the play-calling overlay and every menu.

### What quality changes

Quality changes only drawing: level-of-detail distances, how far away field
text is drawn, hash marks and crowd density. The table is in
[PERFORMANCE.md](PERFORMANCE.md#quality-levels).

## Animation

`animation/` drives an **11-bone skeleton**: pelvis, torso, head, the upper
and lower arms, and the thighs and shins.

- **Poses.** A pose is a set of joint angles plus the body's lean, roll and
  height.
- **Library.** `player_animations.cpp` defines **75 animations**:
  - Locomotion is procedural from speed and a phase: walk, run, sprint,
    backpedal and shuffle.
  - Stances.
  - Blocking and rushing.
  - Throws: normal, bullet, lob, on the run, pump fake, throw-away.
  - Catches: hands, high, low, diving, sideline.
  - Running moves: juke, spin, stiff arm, truck, hurdle, dive.
  - Tackles: wrap, hit stick, dive, low.
  - Falls and get-ups, kicks, celebrations.
  - Eight referee signals.
- **Smooth key poses.** One-shot actions are built from smooth segments
  between key poses (`seg`, `bump`), so they need no keyframe data.
- **Blending.** `match_render.cpp` picks each player's animation from their
  state and job, then blends towards the new pose with a rate based on
  frame time. Transitions never pop.

**Three officials** are drawn with a separate striped model:

- the referee, behind the offense;
- a head linesman, on the near sideline at the line of scrimmage;
- a deep official, downfield.

During the play they follow the ball at a distance. They signal touchdowns,
incompletions, first downs, flags, penalties, clock stops and the end of the
game.

## The match

`gameplay/match.h` holds one `Match`, which is everything about a game in
progress:

- 22 `FieldPlayer`s: indices 0–10 for the offense (the kicking team on
  kicks) and 11–21 for the defense;
- the ball, referees and the flag;
- the rules state (`GameState`), the play call and statistics.

### State machine

```
MP_CALL → MP_LINEUP → MP_PRESNAP → MP_LIVE → MP_DEAD → MP_RESULT → MP_CALL …
                         │                                   │
                         └── pre-snap foul ──► MP_RESULT     └── game over ──► MP_OVER
```

| Phase | What happens | How it always ends |
|---|---|---|
| `MP_CALL` | The CPU calls immediately; a user calls on the play-call screen. Kicks need no defensive call. | Both calls made |
| `MP_LINEUP` | Players jog to their alignment spots | After 1.1 s every player is placed exactly on their spot |
| `MP_PRESNAP` | 20-second play clock, audibles, hard counts, motionless set, pre-snap fouls | Snap. A CPU offense snaps by its own timer or with 2 s left; a user who never snaps draws delay of game. |
| `MP_LIVE` | AI, user control, physics, ball, catches, tackles, penalties | The ball becomes dead, or the **25-second safety valve** ends the play (down if someone holds the ball, incomplete otherwise) |
| `MP_DEAD` | Players slow down and celebrate; the flag and any loose ball settle | After 1.4–2.4 s (longest after a touchdown), `apply_result` |
| `MP_RESULT` | Rules applied, announcement shown, huddle run-off | After 1.1 s, back to `MP_CALL`, or `MP_OVER` |

**Never getting stuck** is guaranteed in three ways:

- Every phase ends on a timer or a condition that is bound to come true.
- Debug builds (`make debug`, or `-DRG_DEBUG`) check invariants every step
  (`Match::check_invariants`):
  - indices in range;
  - a sensible down, clock and line of scrimmage;
  - positions inside the stadium, and no NaNs;
  - a carrier only when the ball is held.

  The first failure is shown on screen.
- The tests and the 48-screen tour play full CPU games and fail if one
  doesn't finish. During development the tour and 200 full CPU games were
  also run with the debug checks compiled in, with no failures.

### Physics

**Movement.**

- Each tick, the AI or user control sets each player's wanted velocity.
- Acceleration limits how fast a player reaches it. Agility softens the
  penalty for sharp cuts at speed, and braking is quicker than speeding up.
- Top speed falls with stamina, by up to about 10%. Stamina never drops
  below 25%.
- Players turn to face their direction of travel. Defensive backs keep
  their eyes upfield early in the play, and a dropping QB keeps facing
  downfield.

**Separation.** Players are 0.7 yd across.

- Any two players closer than that are pushed apart, each by an amount set
  by their body masses. Closing speed is damped.
- Engaged blockers and defenders are exempt, so they can lock up.
- Because bodies never overlap, "contact" (for holding and pass
  interference) means within 0.78 yd.

**Blocking** is an explicit engagement between two players:

- The blocker drives the defender, and the defender works to shed the
  block. The rate depends on the play:
  - against a pass block, the rusher's power moves, block shedding and
    strength take on the blocker's pass blocking, strength and technique;
  - against a run block, block shedding and strength take on run blocking,
    strength and technique.
- Run blocks are shed sooner than pass sets, and a defender next to the ball
  carrier sheds faster to make the play.
- A full drive puts the defender on the ground.

### Ball

`ball.cpp` integrates gravity and drag, and handles ground bounces for
loose balls and kicks. It also solves the launch velocity that reaches a
target point at a given speed. Passes and kicks are real trajectories, so
the ball can be tipped, intercepted or fall short.

### Passing and the receiver buttons

Passing is built around **mandatory receiver buttons**.

**Icons.** At the snap, `assign_receiver_keys` gives each eligible receiver
running a route an icon from **1 to 5**:

- by default, from left to right as seen from behind the offense;
- with the "by role" setting: wide receivers, then tight ends, then backs.

**Throwing.** Pressing a number throws to **exactly that receiver**; nothing
else chooses the target.

- **Tap** (under 0.28 s): a normal pass.
- **Hold and release:** a bullet. Holding past 0.6 s throws the bullet
  automatically.
- **Modifiers, read at the moment of release:**
  - **shift:** lob;
  - **ctrl:** touch;
  - **up / down:** high or low;
  - **left / right:** lead the receiver in or out, judged from the
    receiver's side of the field.
- **0:** throw it away.
- **tab:** pump fake.

**Accuracy** (`passing.cpp`) depends on:

- the QB's short, medium and deep accuracy;
- throw power, throwing on the run, and whether the QB's feet were set;
- pressure, stamina, distance and pass type;
- a difficulty scale.

The resulting error has three parts: along the throw, across it, and in
height. Bullets are faster and less accurate; lobs are slower, higher and
easier to place over coverage.

**Catching** compares the ball's miss distance with the receiver's reach for
the chosen catch type (possession, aggressive, run-after-catch, dive),
against:

- the receiver's ratings;
- the nearest defender;
- a hit arriving with the ball;
- toe-tap rules near the sideline.

Defenders can intercept or deflect, depending on:

- whether they are in front of the receiver or trailing;
- their ratings;
- whether the user plays the ball.

**Throwing it away** must land out of bounds near a receiver, or come from
outside the pocket. Otherwise it is **intentional grounding**. The CPU QB
leaves the pocket before throwing it away, and scrambles when no throw-away
is legal.

### Tackling

`tackling.cpp` resolves each tackle attempt from:

- tackling, hit power, strength and awareness;
- body mass and closing speed;
- the angle (head-on or from behind) and the number of defenders already in
  contact.

Against those, it uses the carrier's balance, trucking, elusiveness, juke,
spin, strength, ball security and agility, plus the timing of any move in
progress.

**Outcomes:**

- a tackle or a broken tackle;
- a big hit;
- a fumble, more likely on big hits and with poor ball security;
- the tackler falling;
- a carrier stumble;
- forward progress, falling forward or being driven back.

A difficulty bias shifts the odds slightly for or against the user.

### Special teams

`match_kick.cpp` covers:

- **Kickoffs:** deep or onside.
- **Punts:** protection, gunners, fair catches, downing the ball and
  touchbacks.
- **Field goals and extra points:** snap, hold and kick against the
  uprights and crossbar, plus blocks.
- **Returns,** with return blocking.

User kicks use a **three-press kick meter**:

1. Aim with left and right, then press ENTER to start the power bar.
2. ENTER again locks the power.
3. ENTER a third time stops the accuracy needle on its way back.

The meter's speed depends on difficulty. Kicks are also less accurate under
a rush, and a late, close field goal adds a little pressure.

### AI

Every player has a job for the play:

- **On offense:** QB, pass block, run block, pull, lead, route, carry, fake,
  block-then-release.
- **On defense:** rush, contain, blitz, man, zone, spy, pursue.
- **On kicks:** kicker, holder, snapper, punter, cover, returner, block,
  rush.

`match_ai.cpp` runs them as follows.

- **QB.** Drops by play type (3, 5 or 7 steps, play-action, bootleg,
  screen), then works through the play's reads in order.
  - For each receiver it predicts where the catch would happen, and how far
    each defender could close in the ball's flight time. Deep balls hang
    longer, so they need more separation.
  - Under pressure the QB takes the best option left, throws it away,
    scrambles or takes the sack.
  - Mobile quarterbacks (fast, or on a spread-option team) scramble more.
- **Runners** follow the designed hole, then choose open-field lanes away
  from pursuit. They use moves by rating and situation.
- **Receivers** run their routes from 25 route definitions, settle in zone
  holes and adjust to the thrown ball.
- **Blockers** use pass-protection slides and run schemes: zone, power,
  counter, toss, sweep and draw. Pullers and lead blockers work to the
  second level.
- **Coverage** is either:
  - man, with a reaction delay and the defender's perceived velocity of the
    receiver; or
  - zone, with landmarks by depth and width, and breaks on the thrown ball.
- **Pursuit** aims ahead of the carrier, leading by more with distance and
  the pursuit rating. Defenders dive at a carrier who is about to escape.

**Play calling** (`playbook.cpp`):

- `ai_pick_offense` weighs every play in the playbook by down, distance,
  field position, score, quarter and clock, and by the team's offensive
  style. For example, it avoids deep shots with no room left, and a
  spread-option team calls QB runs.
- `ai_pick_defense` does the same for defense. On harder difficulty it reads
  the offensive personnel more reliably.
- Easy CPU teams call more randomly.

**Difficulty (Easy / Normal / Hard)** changes:

- CPU play calling;
- the CPU's defenders' reaction and coverage times (the user's own
  defenders react and cover the same at every level);
- catch and tackle bias;
- QB accuracy scale;
- how often man coverage is pressed;
- kick-meter speed;
- the CPU offense's tempo on Easy.

**Team styles** affect:

- play selection;
- how rosters are generated. For example, an air-raid team gets a QB with
  a stronger arm and better deep accuracy, and pass-blocking linemen; a
  ground-and-pound team gets powerful backs and run-blocking linemen;
- press-man use;
- how often a mobile QB scrambles;
- the statistical simulator's model.

There are six offensive styles: balanced, air raid, west coast, ground &
pound, spread option, vertical. There are six defensive styles: balanced,
blitz heavy, cover 2 zone, man press, 3-4 hybrid, bend not break.

### Penalties

Fouls come from **what the players do**, scaled by the penalty-frequency
setting (OFF ×0, LOW ×0.5, NORMAL ×1, HIGH ×1.7):

| Foul | Called when |
|---|---|
| False start | An offensive lineman moves early: likelier with low line awareness, for the road team (crowd noise) and after each hard count. Halved for a user offense on Easy. |
| Offside / encroachment | A user defender moves across the line before the snap (encroachment if within a yard of an offensive lineman). A CPU defensive lineman can also jump unprompted, or be drawn by the user's hard count. |
| Delay of game | The play clock reaches 0 |
| Illegal formation | Rarely, when a CPU offense lines up |
| Holding | A blocker about to be beaten holds on; likelier with poor technique |
| Defensive holding | A defender in contact with a receiver who is pulling away, more than 5 yd downfield, before the throw |
| Pass interference | Contact with the targeted receiver while the ball is in the air, using the 0.78 yd contact distance. It is DPI unless the defender is in front and the receiver plays through them, which is OPI. Likelier with low awareness, with a user steering the defender, or with a user's aggressive catch. |
| Roughing the passer | A hit on the QB more than 0.45 s after the release; likelier when the user steers the defender |
| Intentional grounding | An illegal throw-away (see above); from the end zone it is a safety |
| Face mask | During some tackles |
| Unsportsmanlike conduct | Rarely, for excessive celebration after a touchdown |

Measured over 300 CPU games at NORMAL, fouls run at about 2.5 per game. The
most common are offensive holding (0.69), false start (0.45), defensive
holding (0.38) and DPI (0.35).
`behaviour_based_fouls_are_called_in_real_games` in
`tests/football_rules_tests.cpp` checks this mix on every test run.

**Enforcement** (`rules.cpp`):

- **Pre-snap fouls:** the play never happens.
- **Live-ball fouls:** the offended team takes whichever of the penalty and
  the play leaves it better off. `rules_value` judges this with a situation
  score from points, field position, down and distance. The choice is made
  automatically for both teams, and the announcement says whether the
  penalty was accepted or declined.
- **Distances:**
  - automatic first downs and loss of down follow the catalogue;
  - spot fouls are enforced from the spot;
  - DPI gains at least a yard, and DPI in the end zone puts the ball at
    the 1;
  - half-the-distance applies near either goal line.
- **End of a period:** a period cannot end on an accepted defensive foul;
  one untimed down is played.
- **Unsportsmanlike conduct** is added after the play's result, including
  after a touchdown, when it moves the kickoff.

### Rules engine

`rules.cpp` keeps the `GameState`:

- score, quarter, clock, possession;
- down, line of scrimmage and first-down line, as yard lines from the
  offense's own goal;
- timeouts and the game phase (kickoff, play, try, over).

`rules_apply` takes a `PlayOutcome` and handles:

- **Downs:** first downs, turnovers on downs, touchbacks, safeties,
  touchdowns.
- **Tries:** an extra point from the 15, or two points from the 2.
- **Kickoffs:** from the 35, with a touchback to the 25.
- **Missed field goals:** the ball goes back to the spot of the kick.
- **Change of possession.**
- **Penalties.**

**Clock rules:**

- An in-bounds play keeps the clock running. The huddle run-off is 7.5% of
  the quarter length, between 8 and 28 seconds.
- Out of bounds stops the clock only in the last 2 minutes of the second
  quarter, the last 5 minutes of the fourth, and in overtime.
- Incomplete passes and changes of possession stop it.
- There is a two-minute warning in the second and fourth quarters.
- Each team has three timeouts per half and two in overtime.

**Overtime:**

- An overtime period is two thirds of a quarter, at least 40 seconds.
- Both teams get a possession, then it is sudden death. A defensive score
  ends it at once.
- Regular-season games can end tied; playoff games play further periods.

### The statistical simulator

`sim.cpp` simulates games the user doesn't play: the rest of the league each
franchise week, and **SIM GAME**.

- It plays drive by drive, choosing each play's outcome from the units'
  ratings (QB, receivers, both lines, coverage, kicker) and the team styles.
- The number of possessions scales with quarter length.
- It produces the same `GameStats` box score as a played game, so season
  stats, standings and leaders treat both alike.

## Franchise

`system/franchise.*` keeps the league between games.

### Structure

- **Conferences and divisions.** 2 conferences × 4 divisions × 4 teams.
  Team `t` is in conference `t / 16`, division `(t / 4) % 4`.
- **Season length.** 18 weeks, 17 games per team, one bye.

### Schedule

`fr_make_schedule` uses a 17-game formula:

| Games | Opponents |
|---|---|
| 6 | Division rivals, home and away |
| 4 | A rotating division of the same conference |
| 4 | A rotating division of the other conference |
| 2 | Teams that finished in the same place in the two remaining same-conference divisions |
| 1 | The team that finished in the same place in a non-rotation division of the other conference |

The 272 games are then placed into weeks:

- A randomised search matches teams week by week, starting with the most
  constrained team.
- Byes are spread across weeks 5–14.
- `fr_schedule_valid` checks that every team has:
  - 17 games, 8 or 9 of them at home;
  - 6 division games;
  - no week with two games;
  - exactly one bye, between weeks 5 and 14.

`tests/schedule_tests.cpp` checks many seeds and later seasons.

### Standings

Teams are ranked by:

1. win percentage (ties count half);
2. head-to-head;
3. division record (within a division);
4. conference record;
5. point differential;
6. points scored;
7. a coin toss, deterministic per season.

### Playoffs

- 7 teams per conference: 4 division winners (seeds 1–4) and 3 wild cards.
- The 1 seed has a bye. The wild-card round is 2 v 7, 3 v 6 and 4 v 5.
- The divisional round reseeds so the best seed plays the worst remaining.
- Then the conference finals, and the championship at a neutral site. That
  makes 13 playoff games.

### Playing a week

The user's game is played or simulated; every other game is simulated.

**Fatigue** lasts within a game:

- Players on the field lose stamina each play, more for ball carriers,
  route runners and linemen, and less with a good stamina rating.
- Players on the sideline recover.
- Automatic substitution swaps in a backup below the stamina threshold set
  in Settings.

**Injuries** are optional and rare, after big hits, and last weeks in a
franchise.

### Progression

Players earn experience from production in played and simulated games:
yards, touchdowns, tackles, sacks, interceptions and field goals. In the
offseason each player changes according to:

- **age:** young players improve and players past 29 decline, losing speed
  first;
- **development trait** (until 28);
- **experience;**
- **a random component.**

Old and declining players retire.

### Trades

The user offers players for players.

- **Value.** The CPU values each side by overall rating squared, age,
  development and position (QBs most, kickers least).
- **Acceptance.** It accepts when it gains value, by a margin of 0%, 10% or
  25% depending on difficulty.
- **Refusals.** It refuses trades that would:
  - leave either team without a QB, kicker or punter;
  - push a roster past 34 or below 24 players;
  - include injured players;
  - happen after the week-11 deadline or during the playoffs.

### Free agency and the draft

- **Draft order.** Worst record first; playoff teams come last, in order of
  how far they went.
- **Draft.** 4 rounds from up to 160 generated prospects. The CPU drafts
  for talent, development and positional need. The user makes their own
  picks, or chooses AUTO DRAFT ALL.
- **Free agency.** CPU teams fill every position below its minimum, so no
  team starts a season without a QB, kicker or punter. A replacement-level
  player is created if nobody is available.
- **The user's team.** The user signs and releases players. The user's
  depth chart is theirs to arrange: transactions only fill gaps.

### Saving

The franchise autosaves when this is enabled. It saves after every game,
each week or playoff advance, each roster or depth-chart change, trade,
signing and draft pick, and each settings change. Manual save is in the
franchise hub.

## Save files

`system/save.cpp` writes every file the same way:

```
RG32 magic | format version | kind | payload size | CRC-32 | reserved   (20 bytes)
payload
```

A **write**:

1. Goes to `<name>.tmp`.
2. Is **read back and verified**.
3. Then rotates files: the live file becomes `<name>.bak`, and the temporary
   file becomes the live `<name>.sav`. On the calculator, each name also
   gets `.tns` so the file browser shows it.

A **short write** (storage full) is reported as `SAVE_NO_SPACE`, and the old
save is kept.

A **read** goes through a scratch buffer, so bad data never reaches the game
state:

- **Damaged live file:** the backup (or a complete temporary file left by a
  power cut) is loaded instead, and the player is told.
- **Other format:** older and newer formats are reported as such, never
  mis-read.
- **Checksum is fine but contents aren't:** franchise data must also pass
  range checks (`fr_sane`), or it is treated as damaged.

The messages are listed in
[INSTALL.md](INSTALL.md#troubleshooting).

**Settings** (`RG32_settings`) hold separate defaults for PLAY NOW and
FRANCHISE: difficulty, quarter length, penalties, fatigue, injuries and
autosave. They also hold the presentation options. The settings struct
reserves 15 bytes for future options.

## Testing

| Suite | What it covers |
|---|---|
| `football_rules_tests` | Downs, scoring, kicks, clock, two-minute warning, overtime, every penalty's enforcement, accept or decline, randomised games that must finish in a valid state, and fouls called in real CPU games |
| `physics_tests` | Ball flight, drag, bounces, trajectory solving, player speed limits, frame clock and timer maths |
| `passing_tests` | Throw speeds, ranges and accuracy by rating, pressure and type; placement; interception and deflection odds; football-like completion rates |
| `receiving_tests` | Catch odds; receiver icons and that each number throws to exactly that receiver; pass-type and placement modifiers; pump fake, throw-aways and grounding; every thrown pass is resolved |
| `tackling_tests` | Tackle and fumble odds by rating, angle and moves; statistical checks over many trials |
| `schedule_tests` | Schedule validity for many seeds and seasons |
| `franchise_tests` | Standings, tiebreakers, seeding, playoffs, progression, trades, free agency, draft, multi-season runs |
| `save_tests` | Round trips, damaged, missing, old, newer and wrong-kind files, full storage, interrupted saves, backups |

Other checks:

- **`asset_converter_tests.py`** checks the PNG reader and writer, team
  validation, font conversion, and that the generated files are current.
- **`make tour`** drives every screen end to end, plays full games and saves
  48 screenshots. It checks the screen state machine and that games finish.
- **`make test-arm` and `make tour-arm`** repeat the tests and the tour for
  ARMv5TE under emulation.

**Determinism.**

- Each match and franchise has its own seeded random generator (`Rng`), so a
  seed always gives the same game on a given build.
- Results are **not bit-identical between the PC and ARM builds**:
  - the PC uses SSE floating point, while the ARM build uses software
    floating point that rounds differently;
  - for example, the tour's games run to slightly different lengths: 16,100
    frames on the PC and 16,556 under ARM emulation;
  - every test passes on both.
