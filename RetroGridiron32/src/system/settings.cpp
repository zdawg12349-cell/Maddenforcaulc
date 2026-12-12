#include "settings.h"
#include "save.h"
#include "../engine/camera.h"

Settings g_settings;
const uint8_t g_qtr_minutes[9] = {1, 2, 3, 4, 5, 6, 8, 10, 12};

int qtr_seconds(int qi) { return g_qtr_minutes[rg_clamp(qi, 0, 8)] * 60; }

void settings_defaults(Settings& s) {
    memset(&s, 0, sizeof s);
    s.difficulty = 1;
    s.qtr_index = 2;             // 3-minute quarters for a quick PLAY NOW game
    s.pen_freq = 2;
    s.fatigue = 1;
    s.injuries = 1;
    s.home_team = 4;
    s.away_team = 21;
    s.user_side = 0;
    s.home_uni = 0;
    s.away_uni = 1;
    s.fr_difficulty = 1;
    s.fr_qtr_index = 3;          // franchise default: 4-minute quarters
    s.fr_pen_freq = 2;
    s.fr_fatigue = 1;
    s.fr_injuries = 1;
    s.fr_autosave = 1;
    s.camera = CAM_BROADCAST;
    s.quality = 1;
    s.show_fps = 0;
    s.rec_numbering = 0;
    s.play_art = 1;
    s.sub_threshold = 60;
    s.crowd = 1;
    s.hints = 1;
}

static void sanitize(Settings& s) {
    if (s.difficulty > 2) s.difficulty = 1;
    if (s.fr_difficulty > 2) s.fr_difficulty = 1;
    if (s.qtr_index > 8) s.qtr_index = 2;
    if (s.fr_qtr_index > 8) s.fr_qtr_index = 3;
    if (s.pen_freq > 3) s.pen_freq = 2;
    if (s.fr_pen_freq > 3) s.fr_pen_freq = 2;
    if (s.home_team > 31) s.home_team = 0;
    if (s.away_team > 31) s.away_team = 1;
    if (s.user_side > 2) s.user_side = 0;
    if (s.home_uni > 2) s.home_uni = 0;
    if (s.away_uni > 2) s.away_uni = 1;
    if (s.camera > CAM_SIDELINE || s.camera == CAM_KICK) s.camera = CAM_BROADCAST;
    if (s.quality > 2) s.quality = 1;
    if (s.rec_numbering > 1) s.rec_numbering = 0;
    if (s.sub_threshold > 90) s.sub_threshold = 60;
    if (s.hints > 1) s.hints = 1;
    if (s.show_fps > 1) s.show_fps = 1;
    if (s.play_art > 1) s.play_art = 1;
    if (s.crowd > 1) s.crowd = 1;
}

int settings_load() {
    Settings tmp;
    int r = save::read("RG32_settings", SK_SETTINGS, SETTINGS_VERSION, SETTINGS_VERSION, &tmp, sizeof tmp);
    if (save::result_ok(r)) {
        sanitize(tmp);
        g_settings = tmp;
    } else {
        settings_defaults(g_settings);
    }
    return r;
}

int settings_save() {
    return save::write("RG32_settings", SK_SETTINGS, SETTINGS_VERSION, &g_settings, sizeof g_settings);
}
