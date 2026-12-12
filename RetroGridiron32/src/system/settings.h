// Persistent user settings (RG32_settings.sav.tns).
#pragma once
#include "../common.h"

#define SETTINGS_VERSION 1

struct Settings {
    // PLAY NOW defaults
    uint8_t difficulty;          // 0 easy 1 normal 2 hard
    uint8_t qtr_index;           // index into g_qtr_minutes
    uint8_t pen_freq;            // 0 off 1 low 2 normal 3 high
    uint8_t fatigue, injuries;
    uint8_t home_team, away_team, user_side;   // user_side 0 home 1 away 2 CPU vs CPU
    uint8_t home_uni, away_uni;
    // FRANCHISE defaults (kept separate from PLAY NOW)
    uint8_t fr_difficulty, fr_qtr_index, fr_pen_freq, fr_fatigue, fr_injuries, fr_autosave;
    // presentation / controls
    uint8_t camera;              // CamMode
    uint8_t quality;             // 0 low 1 medium 2 high
    uint8_t show_fps;
    uint8_t rec_numbering;       // 0 left-to-right, 1 by role
    uint8_t play_art;
    uint8_t sub_threshold;       // auto-sub stamina % (0 = off)
    uint8_t crowd;               // crowd detail on/off
    uint8_t hints;               // on-screen control hints during play
    uint8_t reserved[15];
};

extern Settings g_settings;
extern const uint8_t g_qtr_minutes[9];      // 1,2,3,4,5,6,8,10,12
int qtr_seconds(int qtr_index);

void settings_defaults(Settings& s);
int settings_load();                         // SaveResult; defaults on failure
int settings_save();
