# Controls

Every control uses a real key on the **TI-Nspire CX II** keypad. The same
seven pages appear in the game under **CONTROLS** on the main menu, and under
**CONTROLS** in the pause menu during a game.

![Controls, general page](screenshots/21_controls_general.png)
![Controls, passing page](screenshots/22_controls_passing.png)

## Where the keys are on the CX II

| Name in game | Key on the calculator |
|---|---|
| ↑ ↓ ← → | the **touchpad** edges (the diagonal zones move diagonally) |
| CLICK | press the **centre of the touchpad** (same as ENTER in menus) |
| ENTER | **enter** key, bottom right |
| ESC | **esc** key, top left |
| TAB | **tab** key, top row |
| MENU | **menu** key, top row |
| CTRL | **ctrl** key, left side |
| SHIFT | **shift** key (⇧), left side |
| DEL | **del** key, right side |
| VAR | **var** key, left of the number pad |
| 0 – 9, `.` | the **number pad** |
| letters (C, F, P, G, K, S, T) | the **letter keys** |

Movement uses the touchpad's arrow zones, not finger tracking. Hold an edge to
keep moving.

## 1/7 General

| Key | Action |
|---|---|
| ↑↓←→ | touchpad arrows: move / menus |
| ENTER | select, snap, switch player |
| CLICK | select (touchpad centre) |
| ESC | back / pause menu |
| C | cycle camera in game |
| TAB | next tab in stat screens |
| F | flip play (play call) |
| MENU | audible at the line |
| DEL | toggle play art before the snap |

## 2/7 Play calling & presnap

| Key | Action |
|---|---|
| ← → | change formation |
| ↑ ↓ | choose play |
| ENTER | call the play |
| F | flip the play |
| P | punt |
| G | field goal |
| K | QB kneel |
| S | spike the ball |
| T | call timeout |
| MENU | audible (up to 3 per play) |
| TAB | hard count (presnap) |
| ENTER | snap the ball |

The play clock, at the bottom right, starts at 20 when the players are set.
If you don't snap before it reaches 0, it's **delay of game**, a 5-yard
penalty.

A hard count can draw a CPU defender **offside**: up to 3 per play. Each one
also makes your own linemen a little likelier to jump, which is a **false
start**.

## 3/7 Passing: the receiver buttons

When your quarterback has the ball, a numbered icon **1–5** is drawn above each
eligible receiver. Pressing a number throws to **exactly that receiver**. The
game never re-targets the pass to someone else.

![Receiver icons before the snap](screenshots/07_presnap_receiver_icons.png)

| Key | Action |
|---|---|
| 1-5 | throw to that receiver icon |
| tap | normal pass |
| hold (0.3 s+) | bullet pass |
| SHIFT + 1-5 | lob / high arc |
| CTRL + 1-5 | touch pass |
| ↑ + 1-5 | high pass |
| ↓ + 1-5 | low pass |
| ← / → + 1-5 | lead inside / outside |
| 0 | throw it away |
| TAB | pump fake |
| arrows | scramble / move in the pocket |

Details:

* **Tap or hold.** A press shorter than 0.28 s is a normal pass. Holding
  longer, then releasing, throws a bullet. After 0.6 s the bullet comes out
  even if you are still holding.
* **Combining keys.** A modifier is read the moment the ball is released, so
  you can hold SHIFT, CTRL or an arrow first and then press the number.
* **Icon numbering.** Two orders are available in *Settings → Receiver keys*:
  - **LEFT-RIGHT** (the default) numbers receivers across the field from left
    to right as you look at it.
  - **BY ROLE** numbers wide receivers first, then tight ends, then backs.
* **Icon colours.** Each icon has a colour, and the receiver's route in the
  play art is drawn in the same colour, so you can see who runs what.
* **Off-screen receivers.** If a receiver is off the screen, its icon stays
  pinned to the screen edge with an arrow pointing towards them, so all five
  are always visible.

## 4/7 Ball carrier

| Key | Action |
|---|---|
| arrows | run |
| CTRL (hold) | sprint |
| 7 / 9 | juke left / right |
| SHIFT | juke away from your direction |
| 5 / TAB | spin |
| 4 / 6, VAR | stiff arm left / right |
| 2 | truck |
| 8 | hurdle |
| 1 / DEL | dive forward |
| 3 / `.` | protect the ball |
| 0 | QB slide |

## 5/7 Receiving (while the ball is in the air)

| Key | Action |
|---|---|
| 8 (hold) | aggressive catch |
| 5 (hold) | possession catch |
| 2 (hold) | run after catch |
| 1 (hold) | diving catch |
| arrows | steer the receiver |
| no input | the receiver adjusts to the ball automatically |

## 6/7 Defense

| Key | Action |
|---|---|
| ENTER | switch to the player nearest the ball |
| arrows | move (presnap: shift the defender) |
| CTRL | sprint |
| 1 | dive tackle |
| 8 | hit stick (big hit) |
| 7 | swat the pass |
| 9 | play the ball / intercept |
| 4 / 6 | pass rush swim / bull |
| ENTER | presnap: cycle defenders |

Before the snap you can shift your defender, but don't cross the line of
scrimmage. The moment you do, it's **offside**, or **encroachment** if within
a yard of an offensive lineman. Either is 5 yards and no play.

## 7/7 Kicking

| Key | Action |
|---|---|
| ← → | aim the kick |
| ENTER | 1: start the power bar |
| ENTER | 2: lock power |
| ENTER | 3: stop the needle on the gold line |
| – | above the line = hook, below = slice |
| 0 | returner: fair catch / touchback |
| arrows | return the kick |

The kick meter is used for kickoffs, punts, field goals and extra points.
After a touchdown, the try menu offers **EXTRA POINT** or **GO FOR TWO**. Going
for two snaps from the 2-yard line with any offensive play from the playbook.

![Kick meter](screenshots/10_kick_meter.png)

## Pause menu (ESC during a game)

RESUME · CAMERA · PLAY ART · CONTROL HINTS · PERFORMANCE (FPS / frame time /
memory overlay) · QUALITY (LOW / MEDIUM / HIGH) · CONTROLS · SIM TO END ·
QUIT GAME. In a franchise game, the last item is SIM & EXIT: it simulates the
rest of the game so the season stays consistent.

## Cameras

Press **C** in a game to cycle cameras. The default is set in Settings.

* BROADCAST
* QB
* RUNNING
* DEFENSE
* KICK (field goal / kicking)
* OVERVIEW
* SIDELINE

## Playing on a PC (development build)

`make host RG_SDL2=1` builds a desktop version with a window. It maps the
calculator keys to a PC keyboard like this:

| Calculator | PC keyboard |
|---|---|
| touchpad arrows | arrow keys (two at once for diagonals) |
| CLICK | – (use ENTER, which does the same) |
| ENTER / ESC / TAB | Enter / Esc / Tab |
| CTRL / SHIFT | left Ctrl / left Shift |
| DEL | Backspace |
| MENU / DOC / scratchpad / VAR | F1 / F2 / F3 / F4 |
| 0 – 9, `.` | number row, `.` |
| letters | letters |
