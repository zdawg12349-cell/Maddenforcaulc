# RETRO GRIDIRON 32

An original, retro-styled 3D American football game for the **TI-Nspire CX
II** graphing calculator, built as an Ndless program.

It is inspired by console football games, but every team, uniform, emblem,
model and line of code was made for it (see [ASSETS.md](ASSETS.md)).

<p>
<img src="screenshots/07_presnap_receiver_icons.png" width="320" alt="Pre-snap view with receiver icons 1 to 5">
<img src="screenshots/09_run_play.png" width="320" alt="A run play from the broadcast camera">
</p>

> **Status.** The calculator program builds with the Ndless SDK and passes
> all its tests on a PC and on an emulated ARM926 CPU. It has **not been run
> on a real CX II yet**, so its frame rate on the calculator is unknown. See
> [Known limitations](#known-limitations) and
> [PERFORMANCE.md](PERFORMANCE.md).

## Features

### On the field

- A 3D software renderer at 320 × 240 in 16-bit colour. It draws:
  - articulated players and three officials;
  - a stadium with 9,552 animated spectators and a scoreboard;
  - field markings, end zones and a midfield emblem.
- **Seven cameras:** broadcast, QB, running, defensive, kicking, overview
  and sideline.
- **Receiver buttons.** Every eligible receiver shows an icon from **1 to
  5**, and pressing a number throws to exactly that receiver.
  - **Pass types:** normal (tap), bullet (hold), lob, touch, high, low, and
    lead inside or outside.
  - Plus throw it away and pump fake.
- **Ball carriers** can sprint, juke, spin, stiff-arm, truck, hurdle, dive,
  slide and protect the ball.
- **On defense** you can:
  - switch players, tackle, dive, use the hit stick;
  - play the ball, swat or intercept;
  - shuffle before the snap.
- **Special teams:** kickoffs (deep and onside), punts, field goals and
  extra points with a three-press kick meter, two-point tries and returns.
- **Playbooks:**
  - **54 offensive plays** in 9 formations: Shotgun, Singleback, I-Form,
    Pistol, Empty, Goal Line, Trips, Bunch and 2 Tight End.
  - **27 defensive plays** in 6 formations: 4-3, 3-4, Nickel, Dime, Goal
    Line and Prevent. Defenses use man and zone coverage and blitzes.
  - 25 routes.
- **Audibles and hard counts** before the snap.
- **A complete rules engine:**
  - downs, scoring, touchbacks and safeties;
  - the game clock and play clock, the two-minute warning and timeouts;
  - overtime, where both teams get the ball and then it's sudden death.
- **Fouls come from what players do,** not from dice rolls, and are
  enforced by the rules. They include false start, offside, encroachment,
  delay of game, holding, defensive holding, pass interference, roughing,
  intentional grounding, face mask and unsportsmanlike conduct.
- **AI for all 22 players.** Easy, Normal and Hard difficulty.
- **Each team plays differently:** 6 offensive and 6 defensive styles shape
  its play calling and its roster.
- **Fatigue and injuries,** both optional, and automatic substitutions.

### Modes

- **PLAY NOW.** Any two of the 32 teams, home, away or alternate uniforms,
  difficulty, and quarters of 1, 2, 3, 4, 5, 6, 8, 10 or 12 minutes. You can
  control either team, or watch the CPU play itself.
- **FRANCHISE.** One team through as many seasons as you like:
  - **League:** 2 conferences of 4 divisions of 4 teams.
  - **Season:** 17 games in 18 weeks with a bye. Play or simulate each
    game, or simulate the rest of the season.
  - **Playoffs:** 14 teams and a championship game.
  - **Team management:** standings, season stats and leaders, roster,
    depth chart, trades (with a deadline), free agency and a four-round
    draft.
  - **Development:** players progress and retire.
  - **Saving:** autosave and manual save.
  - **Settings:** 4-minute quarters by default, with their own difficulty,
    penalty and fatigue settings separate from PLAY NOW.
- **TEAMS:** the 32 teams, their uniforms, styles and rosters.
- **STATISTICS:** the last game, team rankings and franchise leaders.
- **SETTINGS:** difficulty, quarter length, penalties, fatigue, injuries,
  camera, quality, performance overlay, control hints, play art, receiver
  key order, automatic substitutions, crowd. Also the benchmark and memory
  information.
- **CONTROLS:** seven pages showing the real CX II keys. They are also in
  the pause menu.
- **Pause menu and postgame screen.** The postgame screen shows team stats
  and game leaders.

### Built for the calculator

- **Fixed-point 3D** for the CX II's FPU-less ARM926 CPU.
- **HIGH, MEDIUM and LOW quality levels.**
- **On-screen measurements:** an FPS and frame-time overlay, the free heap,
  and a built-in benchmark.
- **Robust saves:**
  - every file is versioned and checksummed;
  - each write is verified before the old save is replaced, and a backup is
    kept;
  - damaged, missing, old-format and newer-format files are detected and
    reported;
  - running out of storage never damages the existing save.

## Playing it

1. **Install.** [INSTALL.md](INSTALL.md) explains how to check your OS
   version, back up, install Ndless and copy `dist/RetroGridiron32.tns` to
   the calculator. It covers a Chromebook, Windows or macOS.
2. **Learn the keys.** [CONTROLS.md](CONTROLS.md) shows every key. The game
   has the same pages under **CONTROLS**.

The quickest start is **PLAY NOW**, then ENTER on **START GAME**. The
defaults are 3-minute quarters at Normal difficulty.

## Building

The ready-made program is `dist/RetroGridiron32.tns`. To build it yourself:

| Command | Result |
|---|---|
| `make` or `make release` | `dist/RetroGridiron32.tns`, using the [Ndless SDK](https://github.com/ndless-nspire/Ndless) (expected in `/opt/ndless/ndless-sdk`; override with `NDLESS_SDK=`) |
| `make debug` | `build/debug/RetroGridiron32.tns`, unoptimised, with symbols and the runtime checks |
| `make test` | Builds and runs all the tests on this computer (needs only `g++`; `python3` for the converter's tests) |
| `make host` | A headless PC build. `make host RG_SDL2=1` gives a window, with the PC keys listed in [CONTROLS.md](CONTROLS.md). |
| `make tour` | Plays through every screen on the PC and saves 48 screenshots |
| `make screenshots` | The tour's screens as PNGs in `screenshots/` |
| `make bench` | The benchmark on the PC (not a calculator result) |
| `make test-arm`, `make tour-arm` | The tests and the tour on an emulated ARM926 (needs `qemu-user` and `g++-arm-linux-gnueabi`) |
| `make assets`, `make check-assets` | Regenerate and check the data generated from `assets/` |
| `make zip` | `dist/RetroGridiron32-src.zip`, a source archive |
| `make clean` | Removes the build output |

Building on a Chromebook, and setting up the SDK, are covered in
[INSTALL.md](INSTALL.md#6-building-from-source-optional).

## Tests

`make test` runs eight C++ suites (141 tests) and the asset converter's
tests:

```
football_rules_tests      48 tests   1139 checks  ok
franchise_tests           16 tests  47244 checks  ok
passing_tests             11 tests    128 checks  ok
physics_tests             16 tests  14279 checks  ok
receiving_tests           15 tests    512 checks  ok
save_tests                16 tests    165 checks  ok
schedule_tests             7 tests    488 checks  ok
tackling_tests            12 tests  46937 checks  ok
asset_converter           19 tests      - checks  ok
ALL TEST SUITES PASSED
```

What each suite covers is listed in [DESIGN.md](DESIGN.md#testing).

## Project layout

```
RetroGridiron32/
├── Makefile
├── README.md  INSTALL.md  CONTROLS.md  PERFORMANCE.md  DESIGN.md  ASSETS.md
├── src/
│   ├── main.cpp      entry point and main loop
│   ├── platform/     screen, keys, timer, files (the only Ndless-specific code)
│   ├── engine/       fixed-point maths, camera, rasteriser, 3D renderer
│   ├── entities/     player and referee models, stadium, crowd
│   ├── animation/    skeleton poses and the animation library
│   ├── teams/        teams, uniforms, rosters, playbooks
│   ├── gameplay/     rules, penalties, ball, passing, tackling, match, AI, kicking, simulator
│   ├── system/       franchise, saves, settings
│   └── interface/    menus, HUD, play calling, franchise screens
├── assets/           teams.json and the pixel font (source data)
├── tools/            asset_converter.py and the screen tour
├── tests/            the eight test suites
├── screenshots/      48 screenshots from the tour
├── build/            build output (not in git)
└── dist/             RetroGridiron32.tns and the source zip
```

## Documentation

| File | For |
|---|---|
| [INSTALL.md](INSTALL.md) | Installing on a CX II, backups, Ndless, saves, troubleshooting, building |
| [CONTROLS.md](CONTROLS.md) | Every key, in every situation |
| [PERFORMANCE.md](PERFORMANCE.md) | How to measure the frame rate, memory use, quality levels |
| [DESIGN.md](DESIGN.md) | How the code works |
| [ASSETS.md](ASSETS.md) | Where the content comes from and how to change it |

## Screenshots

These come from the PC build, which runs the same code as the calculator.
They are the 320 × 240 screen shown at double size. All 48 are in
[`screenshots/`](screenshots).

| | |
|---|---|
| ![Title](screenshots/01_title.png) Title screen | ![Main menu](screenshots/02_main_menu.png) Main menu |
| ![Play Now setup](screenshots/03_play_now_setup.png) PLAY NOW setup | ![Play calling](screenshots/05_playcall_offense.png) Offensive play calling |
| ![Pass in the air](screenshots/08_pass_in_air.png) A pass in the air | ![Kick meter](screenshots/10_kick_meter.png) The kick meter |
| ![Postgame](screenshots/11_postgame_team_stats.png) Postgame team stats | ![Pause menu](screenshots/13_pause_menu.png) Pause menu |
| ![Teams](screenshots/15_teams.png) TEAMS | ![Controls](screenshots/22_controls_passing.png) Passing controls |
| ![Franchise hub](screenshots/26_franchise_hub.png) Franchise hub | ![Standings](screenshots/31_franchise_standings.png) Standings |
| ![Depth chart](screenshots/33_franchise_depth_chart.png) Depth chart | ![Trade](screenshots/36_franchise_trade.png) Trades |
| ![Playoff bracket](screenshots/40_franchise_bracket_final.png) Playoff bracket | ![Draft](screenshots/42_franchise_draft_room.png) Draft room |
| ![Benchmark](screenshots/47_benchmark_results.png) Benchmark results (PC) | ![Memory](screenshots/23_memory.png) Memory screen |

## Known limitations

**Hardware**

- **Not yet run on a real TI-Nspire CX II.** The calculator build compiles
  and links with the Ndless SDK (r2023), and all the game code passes its
  tests on an emulated ARM926 CPU. The Ndless-specific layer has only been
  compiled, never run:
  - LCD output, keypad reading, timer and file paths
    (`src/platform/nspire_platform.cpp`).
- **The frame rate on the calculator is unknown.** Nothing in this project
  states a CX II frame rate. PERFORMANCE.md explains how to measure it with
  the built-in benchmark.
- **The timer is an assumption.** It uses the second channel of the SP804
  timer at the 32 kHz rate the Ndless SDK uses. If that channel doesn't run,
  the game falls back to the 1-second real-time clock: it still plays at the
  right speed, but per-frame timings are not meaningful. See
  [PERFORMANCE.md](PERFORMANCE.md#timer).
- **Ndless r2023 supports CX II OS versions up to 6.4.0.74.** A calculator
  on a newer OS can't run Ndless programs until Ndless supports that OS.
  Nothing in this project changes the calculator's OS or firmware.
- **There is no sound:** the CX II has no built-in speaker.

**Gameplay simplifications**

- Rosters have 30 players (at most 34). There are no contracts, salary cap
  or practice squad. Trades are player-for-player; draft picks can't be
  traded.
- Penalties are accepted or declined automatically, by whichever is better
  for the offended team. There is no prompt to choose.
- Defensive offside and encroachment always stop the play before the snap.
  There is no "free play" after a defender jumps.
- There are no instant replays, coach's challenges or hot routes. Audibles
  change the whole play.
- Games the user doesn't play are simulated statistically, drive by drive.
  The 3D match engine isn't used for them, so their stats follow a model.
- Weather, wind and the time of day don't vary.
- Single player only: one keypad, one player. You can still play either
  side or watch CPU against CPU.
- There is one franchise save slot.

**Other**

- The PC build is a development tool. It is used for the tests, the
  screenshots and the benchmark; its window (with SDL2) uses a keyboard
  mapping of the calculator keys.
- Results aren't bit-identical between the PC and the calculator, because
  floating-point rounding differs. The same seed reproduces a game exactly
  on the same build.
- All text is in capital letters, from a 5 × 7 pixel font.
