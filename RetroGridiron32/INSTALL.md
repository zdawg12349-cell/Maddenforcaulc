# Installing RETRO GRIDIRON 32

RETRO GRIDIRON 32 is a native program for the **TI-Nspire CX II** and needs
**Ndless**, the community program loader. This guide covers:

1. checking the calculator,
2. backing it up,
3. installing Ndless (a decision for the calculator's owner),
4. copying the game over from a Chromebook or another computer,
5. saves, removal and troubleshooting,
6. building the game from source (optional).

> **Hardware status.** The game builds with the real Ndless SDK and passes its
> tests on a PC and on an emulated ARM926 CPU. It has **not been run on a real
> CX II yet**. See [Known limitations](README.md#known-limitations).

> **Firmware.** Nothing in this project changes the calculator's operating
> system, boot code or Ndless installation. Installing Ndless or updating the OS
> is something you do yourself, on your own calculator, following the official
> instructions. Read their warnings first.

---

## 1. What you need

| | |
|---|---|
| Calculator | TI-Nspire **CX II** (the target). Ndless also supports the CX II-T and CX II CAS, and the game uses nothing CAS-specific, but those models have not been tried either. The original CX (non-II) is not a target. |
| Operating system | One that Ndless supports. The Ndless r2023 sources this game was built against list **5.2.0.771, 5.3.0.564, 6.2.0.333 and 6.4.0.74** for the CX II family. |
| Ndless | Installed and running (step 3). |
| The game | `dist/RetroGridiron32.tns` (about 478 KB). |
| Free storage | about 0.5 MB for the game, plus up to about 0.55 MB for saves (step 5). |
| A USB cable | the one that came with the calculator. |

## 2. Check your OS version and back up first

**Find your OS version.** On the calculator, open **Home → Settings →
Status**, then **About**. The Ndless guide gives the keys for this as `[Home]`
`[5]` `[4]`; the numbering can differ slightly between OS versions. Compare the
version shown with the list above.

* **Your version is on the list.** Continue.
* **Your version is newer.** The Ndless release used here does not support it.
  Check [ndless.me](http://ndless.me) for a newer Ndless release. This project
  gives no instructions for downgrading the OS: a downgrade is a firmware
  change, can fail or be blocked by the calculator, and is a decision for the
  owner.
* **To keep Ndless working,** don't accept OS updates (from TI software or the
  calculator) until you have confirmed Ndless supports the new version.

**Back up your documents** before installing anything. Connect the calculator
to a computer with TI's software and copy every folder from the calculator to
the computer:

* **Chromebook:** *TI-Nspire CX II Connect*, TI's browser-based tool for Chrome
  (at the time of writing at `nspireconnect.ti.com`).
* **Windows or macOS:** *TI-Nspire CX Student Software* or *TI-Nspire Computer
  Link*.

Keep that copy until you are happy with the result. A full reset of the
calculator erases documents. Some fixes below mention a reset, so the copy
matters.

## 3. Install Ndless (owner's decision)

Ndless is a third-party project, not part of this game. Get it only from its
official sources, and follow their current guide, which is the authority:

* Website: <http://ndless.me>
* Source code and releases: <https://github.com/ndless-nspire/Ndless>
* User guide: <https://tiplanet.org/ndless>

For the CX II family, the Ndless r2023 README describes the **standard**
installation as follows (shortened here, so check the official text):

| OS | Files to transfer into a top-level folder named `ndless` |
|---|---|
| 5.2.0.771 / 5.3.0.564 | `ndless_installer_5.2.0-5.3.0.tns` and `ndless_resources.tns` |
| 6.2.0.333 / 6.4.0.74 | `ndless_installer_4.5.5-6.2.0-6.4.0.tns` and `ndless_resources.tns` |

Then open the installer on the calculator and wait. For OS 6.x the README says
to press an alphanumeric key, and to retry if it fails or reboots.

Things to know before you choose:

* **The standard installation is not permanent.** It is lost when the
  calculator reboots, for example after the reset button, a battery swap or a
  crash. You then open the installer again. Your documents are not affected.
* **The persistent installation** loads Ndless automatically at every start.
  The Ndless README warns that its team is not responsible for data loss or
  reboot loops, and explains how to recover: hold **[esc]** while it starts,
  and as a last resort reformat from the maintenance menu, which erases
  documents. If you are unsure, use the standard installation.

## 4. Copy the game to the calculator

You only need one file: **`RetroGridiron32.tns`**.

### Get the file

* **Ready-made:** the repository includes the built program at
  `RetroGridiron32/dist/RetroGridiron32.tns`. On GitHub, open the file and use
  **Download raw file**.
* **Built yourself:** see step 6. The output is the same path.

### From a Chromebook

1. Open *TI-Nspire CX II Connect* in Chrome and connect the calculator with
   the USB cable. The calculator must be switched on and unlocked.
2. Open the calculator's files in the app, and pick or create a folder such
   as `games`.
3. Send `RetroGridiron32.tns` to that folder.
4. If the app offers an **OS update**, decline it unless you have confirmed
   that Ndless supports the new version.

### From Windows or macOS

Open *TI-Nspire CX Student Software* or *TI-Nspire Computer Link*, show the
calculator's documents, and drag `RetroGridiron32.tns` into a folder on the
calculator.

The `.tns` extension is required. Ndless programs and the game's save files
all end in `.tns`, so the calculator's file browser shows them.

## 5. Play, saves and removal

**Start the game.** With Ndless running, open **My Documents**, go to the
folder, select `RetroGridiron32` and press **enter**. To leave, choose
**QUIT** on the main menu, or press **esc** there and confirm.

**Save files.** These are written in the same folder as the game:

| File | What it is | Size |
|---|---|---|
| `RG32_settings.sav.tns` | settings | 59 bytes |
| `RG32_settings.bak.tns` | the previous settings | 59 bytes |
| `RG32_franchise.sav.tns` | the franchise | 170,908 bytes |
| `RG32_franchise.bak.tns` | the previous franchise save, used if the main one is damaged | 170,908 bytes |
| `RG32_franchise.tmp.tns` | only present while saving, or after an interrupted save | 170,908 bytes |
| `RG32_bench.txt.tns` | the last benchmark result, as text | < 1 KB |

How saves are protected:

* **Each save** writes to the `.tmp` file first, reads it back, and checks its
  checksum. Only then does it become the live save; the old live file becomes
  the `.bak`.
* **When loading,** a missing or damaged save falls back to the newest good
  copy (`.tmp`, then `.bak`), and the game shows a message when it does.
* **When storage is full,** you see **NOT ENOUGH STORAGE** and the previous
  save is kept.
* **Saves from another version** are detected and refused with a message, not
  loaded as garbage.

**Back up saves** by copying the `RG32_*.tns` files to your computer the same
way you copied the game. **Start over** by deleting them. Don't rename them.

**Remove the game** by deleting `RetroGridiron32.tns` and the `RG32_*.tns`
files. Nothing else is installed.

### Troubleshooting

| Problem | What to do |
|---|---|
| "This document format is not supported" when opening the game | Ndless is not running, usually after a reboot with the standard installation. Open the Ndless installer again (step 3). |
| The calculator freezes or reboots in the game | Press the reset button on the back. Documents are kept, but with a standard installation you must reinstall Ndless afterwards. Please report the screen and what you were doing: the game has not yet been tested on hardware. |
| "SETTINGS RESTORED FROM BACKUP" or "SAVE DAMAGED: BACKUP RESTORED" | The main save was damaged and the newest good copy (`.tmp` or `.bak`) was loaded. Nothing to do. |
| "NOT ENOUGH STORAGE" when saving | Delete unneeded documents. The previous save was kept. |
| "SAVE FILE DAMAGED", "OLD SAVE FORMAT" or "SAVE FROM NEWER VERSION" on the franchise screen | That file can't be used by this version of the game, and it is left untouched. Start a new franchise, or restore a copy you backed up. |
| The game is slow | Settings → QUALITY → MEDIUM or LOW, and/or CROWD → OFF. Run Settings → RUN BENCHMARK to measure (see [PERFORMANCE.md](PERFORMANCE.md)). |

## 6. Building from source (optional)

Everything below happens on a computer. Nothing is sent to the calculator
until you copy the `.tns` file yourself.

### On a Chromebook

1. Turn on Linux: **Settings → About ChromeOS → Developers → Linux development
   environment** (older ChromeOS versions: Settings → Advanced → Developers).
2. In the Linux terminal:

   ```bash
   sudo apt update
   ```

   ```bash
   sudo apt install build-essential git python3
   ```

3. Get the source, either by cloning the repository or by unzipping
   `RetroGridiron32-src.zip` (made with `make zip`). Then, in the
   `RetroGridiron32` folder:

   ```bash
   make test
   ```

   ```bash
   make host
   ```

   `make test` runs every unit test suite. `make host` builds a PC version
   that runs headless. For a playable window, install `libsdl2-dev` and run
   `make host RG_SDL2=1`, then `build/host-sdl/rg32`.

### The calculator build (needs the Ndless SDK)

`make` (same as `make release`) needs the **Ndless SDK**, which includes the
`nspire-g++` compiler and the `genzehn` and `make-prg` tools.

* **Getting the SDK.** Build it from the Ndless sources
  (<https://github.com/ndless-nspire/Ndless>), following the project's SDK
  instructions. Its `ndless-sdk/toolchain/build_toolchain.sh` builds the
  ARM GCC toolchain, which takes a long time. The Debian packages it needs
  are listed in `ndless-sdk/Dockerfile.arm-gcc`.
* **Where the Makefile looks.** It expects the SDK in `/opt/ndless/ndless-sdk`.
  Point it elsewhere with:

  ```bash
  make NDLESS_SDK=/path/to/ndless-sdk
  ```

* **What `make` produces.** `dist/RetroGridiron32.tns`. `make debug` produces
  an unoptimised build with run-time checks enabled.
* **The SDK used here.** The calculator build in this repository was made with
  Ndless r2023 (commit 37d61aa, November 2026) and arm-none-eabi GCC 13.2.1.
  It completed with no warnings.

Other targets: `make test-arm` (unit tests on an emulated ARM926 with
`qemu-arm`), `make tour` (drives every screen headlessly),
`make screenshots`, `make bench`, `make assets`, `make zip` and `make clean`.
The top of the [Makefile](Makefile) describes them all.
