// RETRO GRIDIRON 32 - entry point and main loop.
//
// The loop polls the keypad once per frame, advances the current screen
// (menus run once per frame; matches run a fixed 30 Hz simulation inside the
// game screen) and presents the 320x240 RGB565 frame with lcd_blit().
//
// Host-only command line options (PC build, for testing):
//   --bench          run the benchmark, print the report and exit
//   --frames N       exit after N frames
//   --shot FILE.ppm  save the last frame before exiting
#include "common.h"
#include "platform/nspire_platform.h"
#include "platform/display.h"
#include "platform/input.h"
#include "engine/math3d.h"
#include "engine/renderer.h"
#include "entities/player.h"
#include "entities/stadium.h"
#include "interface/app.h"
#include "system/settings.h"
#include "system/save.h"

int main(int argc, char** argv) {
    if (!plat::init(argc, argv)) return 1;
    if (!gfx::init()) {
        plat::shutdown();
        return 1;
    }
    math_init();
    r3d::init();
    characters_init();
    int sres = settings_load();
#ifdef RG_DEBUG
    g_settings.show_fps = 1;   // debug builds start with the performance overlay
#endif
    stadium::set_crowd(g_settings.crowd != 0);
    app::init();
    if (sres == SAVE_CORRUPT || sres == SAVE_OLD_VERSION || sres == SAVE_NEWER_VERSION)
        ui::toast("SETTINGS FILE RESET TO DEFAULTS", gfx::col::yellow);
    else if (sres == SAVE_RESTORED_BACKUP)
        ui::toast("SETTINGS RESTORED FROM BACKUP", gfx::col::yellow);

    long max_frames = -1;
    const char* shot = 0;
    bool bench = false;
#ifndef _TINSPIRE
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--bench")) bench = true;
        else if (!strcmp(argv[i], "--frames") && i + 1 < argc) max_frames = atol(argv[++i]);
        else if (!strcmp(argv[i], "--shot") && i + 1 < argc) shot = argv[++i];
    }
#ifndef RG_SDL2
    // headless host build: never wait forever for keys that cannot arrive
    if (!bench && max_frames < 0) {
        printf("headless build: running 300 frames (use --frames N, --bench, or build with SDL2 to play)\n");
        max_frames = 300;
    }
#endif
    if (bench) app::go(SC_BENCH);
#else
    (void)argc;
#endif

    plat::FrameClock clock;
    clock.step(plat::micros(), plat::precise_timer());
    long frames = 0;
    while (!app::quit && !plat::quit_requested()) {
        input::poll();
        float measured = clock.step(plat::micros(), plat::precise_timer());
        float dt = rg_clamp(measured, 0.001f, 0.25f);   // the simulation's safe range
        ui::begin_frame(dt);
        app::frame(dt, measured);
        plat::present(gfx::fb);
        frames++;
        if (max_frames >= 0 && frames >= max_frames) break;
        if (bench && bench_finished()) break;
    }
#ifndef _TINSPIRE
    if (shot) plat::host_save_ppm(shot, gfx::fb);
#else
    (void)shot;
#endif
    settings_save();
    fr_free();
    gfx::shutdown();
    plat::shutdown();
    return 0;
}
