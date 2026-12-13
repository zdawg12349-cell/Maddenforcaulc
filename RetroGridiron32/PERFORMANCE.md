# Performance

> **TI-Nspire CX II frame rate: UNTESTED.**
> The game has not been run on a real CX II, so no calculator frame rate is
> known and none is estimated here. Every number below says where it was
> measured. The game includes a benchmark that measures the real figure on a
> calculator (see [Measuring on a CX II](#measuring-on-a-cx-ii)).

## CX II results

To be filled in from **Settings → RUN BENCHMARK** on real hardware:

| Quality | Avg FPS | Worst frame | 3D ms | Sim ms | Timer | OS / Ndless | Date |
|---|---|---|---|---|---|---|---|
| LOW    | UNTESTED | UNTESTED | UNTESTED | UNTESTED | | | |
| MEDIUM | UNTESTED | UNTESTED | UNTESTED | UNTESTED | | | |
| HIGH   | UNTESTED | UNTESTED | UNTESTED | UNTESTED | | | |

Also unknown until run on hardware:

- whether the SP804 timer works as expected on the CX II;
- the free heap the OS leaves to a program;
- the time `lcd_blit` takes.

## Measuring on a CX II

### The benchmark

**Settings → RUN BENCHMARK** plays a fixed CPU-vs-CPU exhibition and times it
at each quality level in turn:

- The game is always the same, so every device sees the same plays:
  - Team 0 hosts team 17, at Normal difficulty, with 2-minute quarters,
    normal penalties and fatigue on.
  - The random seed is `0xBE7C4`.
  - 20 simulated seconds are skipped first, which passes the coin toss and
    the opening kickoff.
- Each level (LOW, then MEDIUM, then HIGH) runs **240 frames**.
- Each frame advances exactly one 30 Hz simulation step, and the crowd's
  animation one step with it. So the work per frame doesn't depend on how
  fast the device is.
- The camera changes every 60 frames: broadcast, sideline, overview,
  running.
- **ESC** stops the benchmark and restores your quality setting.

The results screen and the report file show these figures:

| Figure | Meaning |
|---|---|
| AVG FPS | 1000 ÷ the mean whole-frame time over the 239 intervals between the 240 frames. A whole frame is simulation, 3D, HUD, LCD transfer and the main loop. |
| WORST | The slowest single frame, as FPS (the report also gives it in ms) |
| 3D MS | Mean time in `Match::render`: field, stadium, crowd, players, referees and ball. It excludes the HUD and the LCD transfer. |
| SIM MS | Mean time of one simulation step |
| TRIANGLES / RECTS / PIXELS | Mean per-frame rasteriser workload; see [Workload per frame](#workload-per-frame) |

The same text is written next to the game as `RG32_bench.txt.tns`. It is a
plain text file with a `.tns` suffix so the calculator's file browser lists it;
copy it to a computer and open it in a text editor. Its first line names the
device and the timer, for example:

```
RETRO GRIDIRON 32 BENCHMARK (CALCULATOR, timer SP804 32KHZ)
```

### The performance overlay

Turn on **Settings → PERFORMANCE OVERLAY**, or **PERFORMANCE** in the pause
menu, to show three lines in the top-right corner during play:

```
FPS 24.0   41.7MS        frames per second and whole-frame time
SIM  1.2  3D  30.0       ms per frame in the simulation and in 3D rendering
FREE 1234K  HIGH         largest free heap block, current quality
```

- **Smoothing.** FPS and frame time come from the measured frame time,
  smoothed as an exponential average where each frame contributes 10%.
- **Colour.** The FPS line is green at 20 FPS and above, yellow from 12 to
  20, and red below 12.
- **FREE.** The largest single block that `malloc` can return. It is found by
  binary search in 64 KB steps, capped at 64 MB. It is measured at start-up
  and whenever the Memory screen opens, not every frame.

**Settings → MEMORY INFO** shows the game's main buffers and the probed free
heap. ENTER measures again.

### Frame rate and game speed

The simulation always advances in fixed 1/30-second steps. When the display
runs slower than 30 FPS, a single frame runs several steps to catch up, so
the game keeps its real-time speed.

The catch-up is limited to 4 steps per frame, which stops a slow frame from
making the next one slower still. Below 7.5 FPS the game therefore plays in
slow motion rather than skipping time. The main loop also clamps the step it
passes on to between 1 ms and 250 ms. The benchmark and the overlay report
the unclamped frame time.

### Timer

The game reads the calculator's timer through `plat::micros()`
(`src/platform/nspire_platform.cpp`).

- **SP804 32KHZ.** This is the normal source.
  - It is the second channel of the ARM SP804 dual timer at `0x900D0000`.
    The Ndless SDK's own `msleep()` drives the first channel of that timer
    with a 32 kHz clock.
  - The game runs the second channel as a free-running 32-bit down counter.
    That gives a resolution of about 30.5 µs.
  - The channel's registers are saved at start-up and restored on exit.
  - Tick counts are converted to µs exactly, with the remainder carried
    forward, so no drift builds up.
- **RTC 1HZ.** This is the fallback, used if the counter doesn't move during
  a short start-up test. It reads the real-time clock, which counts whole
  seconds.
  - The main loop then uses the average frame time over the last second, so
    the game still runs at the right speed.
  - The benchmark's average FPS stays usable, within the error of a 1-second
    clock.
  - Its WORST, 3D MS and SIM MS columns, and the overlay's per-frame
    figures, are not meaningful with this source.

The timer source is shown on the results screen and in the report.

**Checking the timer with a stopwatch.** Start a Play Now game and let your
offense break the huddle without snapping. Time the play clock at the bottom
right of the scoreboard while it runs from 20 to 0, and compare it with a
real stopwatch. If the timer runs at the expected rate, the two agree. The
check needs at least 7.5 FPS (see above).

## Host measurements (not a CX II result)

These come from the headless PC build (`make bench`), which uses the same
code with the host's wall-clock timer. The PC is far faster than the
calculator's ARM926 and has a floating-point unit, which the ARM926 lacks. So
the figures only show the relative cost of the quality levels, and that
nothing in a frame is pathologically slow. **They do not predict the CX II
frame rate.** No conversion factor is implied.

The machine was an Intel Xeon @ 2.30 GHz (4 vCPU cloud VM). The game was
built with g++ 13.3.0 at `-O2` and timed with the `HOST` timer. There were
three runs of `build/host/rg32 --bench`:

| Quality | Avg frame time | Avg FPS | Worst frame | 3D ms | Sim ms |
|---|---|---|---|---|---|
| LOW    | 0.24–0.25 ms | 4,030–4,145 | 0.50–0.78 ms | 0.22–0.23 | < 0.01 |
| MEDIUM | 0.34 ms | 2,900–2,926 | 0.75–1.57 ms | 0.32–0.33 | < 0.01 |
| HIGH   | 0.41–0.42 ms | 2,384–2,433 | 0.73–1.27 ms | 0.39–0.40 | < 0.01 |

The host build doesn't open a window, so these times leave out the cost of
showing the picture. The worst-frame column varies most between runs,
because other work on a shared cloud machine interrupts single frames.

## Workload per frame

The benchmark counts what the rasteriser does each frame. The figures depend
only on the fixed game and the quality level, not on how fast the device is.

- The crowd's animation clock restarts at each level and advances one
  simulation step per frame.
- The PC build gives identical counts with its real timer and with the
  tour's fixed clock.
- Every calculator should do the same work. The PC's game may differ
  slightly, because its floating point rounds differently from the
  calculator's (see [DESIGN.md](DESIGN.md#testing)).

| Quality | Triangles drawn | Rectangles | Pixels tested |
|---|---|---|---|
| LOW    | 1,754 | 694   | 123.0 K |
| MEDIUM | 2,589 | 2,005 | 128.0 K |
| HIGH   | 3,026 | 2,623 | 130.1 K |

- **Triangles** are those left after clipping and back-face culling.
- **Rectangles** are depth-tested screen rectangles: crowd sprites and
  billboard details.
- **Pixels tested** are the pixels covered by triangles and rectangles,
  each depth-tested once. The 3D view is 320 × 222 = 71,040 pixels; the
  bottom strip is the scoreboard. That makes about 1.7 pixels tested per
  view pixel at LOW and 1.8 at HIGH, so overdraw is low.

## Quality levels

Change the level in **Settings → QUALITY**, or during a game in the pause
menu. Gameplay is identical at every level.

| | HIGH | MEDIUM | LOW |
|---|---|---|---|
| Player detail (boxes per player) | 23 within 34 yd of the camera, 19 within 70 yd, 11 beyond | 23 within 22 yd, 19 within 48 yd, 11 beyond | 19 within 16 yd, 11 beyond |
| Yard numbers and end-zone lettering | within 75 yd | within 50 yd | within 30 yd |
| Hash marks and 2-point marks | yes | yes | no |
| Sideline ticks | yes | no | no |
| Crowd | every seat | every seat on even rows, every second seat on odd rows | every second row and seat |

**Settings → CROWD OFF** removes the crowd sprites entirely at any level. The
stands themselves are still drawn.

If the game feels slow, turn on the performance overlay first:

- **If 3D is most of the frame:** lower the quality, or switch the crowd off.
- **If SIM is a large share:** the quality level won't help, because the
  simulation's cost doesn't depend on it.

## Memory

Measured with `sizeof` and the game's own counters, built for the calculator
(ARMv5TE).

| Item | Bytes | Where it lives |
|---|---|---|
| Frame buffer + depth buffer (320 × 240 × 16 bit, each) | 307,200 | heap, at start-up |
| League: 32 teams, rosters, Play Now data | 79,544 | heap, at start-up |
| Franchise: league, schedule, standings, stats, history | 170,888 | heap, only while a franchise is loaded |
| Match state | 12,320 (12,416 on the 64-bit PC) | static |
| Game statistics | 4,454 | static |
| Crowd: 9,552 people at 1 byte each, plus section data | 13,416 | heap (people), static (sections) |
| Character models (players and referees, fixed point) | 12,440 | static |
| Settings | 39 | static |

Loading a save reads the file into a scratch buffer of the same size, checks
its CRC, then copies it in. A damaged file therefore never overwrites the data
in use. For a franchise, that scratch buffer adds 170,888 bytes while loading.

Adding up the allocations gives about **0.72 MB of heap at the peak**, which
is loading a franchise. That is a sum of allocation sizes, not a calculator
measurement. MEMORY INFO shows how much heap is actually free on your
calculator.

The release program (`make release`, `nspire-g++ -O2`) has these sizes:

| Section | Bytes |
|---|---|
| text (code and constant data) | 436,824 |
| data | 38,188 |
| bss | 75,760 |
| `dist/RetroGridiron32.tns` | 489,976 |

## Emulated ARM runs

`make test-arm` and `make tour-arm` build the game code for ARMv5TE with
software floating point. That is the CX II's CPU class. They then run it
under `qemu-arm -cpu arm926` (qemu 8.2.2). Both pass:

- every unit test;
- the full 48-screen tour.

These runs check **correctness on the calculator's kind of CPU**: unsigned
`char`, soft-float rounding, alignment and structure sizes. **They do not
measure speed.** qemu translates the instructions to the host CPU and doesn't
model the CX II's caches, memory or LCD, so their timings say nothing about
the calculator. They also use Linux's C library instead of the Nspire OS, so
the Ndless platform layer (`src/platform/nspire_platform.cpp`) is only built
for the calculator, never run there.
