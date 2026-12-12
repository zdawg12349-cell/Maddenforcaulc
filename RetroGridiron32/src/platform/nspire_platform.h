// Platform abstraction. On the calculator this wraps the documented Ndless SDK
// (libndls.h: lcd_init / lcd_blit / isKeyPressed / enable_relative_paths).
// On a PC ("host" build) it provides a headless or SDL2 backend used for
// automated tests, screenshots and development.
#pragma once
#include "../common.h"

namespace plat {

bool init(int argc, char** argv);
void shutdown();

// Monotonic time in microseconds (wraps after ~71 minutes; use differences).
uint32_t micros();
// Which time source is active ("SP804 32KHZ", "RTC 1HZ", "HOST").
const char* time_source();
bool precise_timer();

// Show a 320x240 RGB565 frame.
void present(const uint16_t* fb);

// 32768 Hz timer ticks -> microseconds without 32-bit overflow for any gap up
// to ~71 minutes. *frac carries the sub-microsecond remainder (0..511) between
// calls so no time is lost to rounding.
uint32_t ticks32k_to_us(uint32_t ticks, uint32_t* frac);

// Main-loop frame timing. With a precise timer a frame lasts the time since the
// previous frame. With only the 1 Hz RTC (fallback), frame times would read 0
// most frames and a whole second once per second, so instead each frame gets
// the average frame time of the last completed second.
struct FrameClock {
    uint32_t last_us, mark_us;
    int frames;
    float avg_s;
    bool started;
    FrameClock() : last_us(0), mark_us(0), frames(0), avg_s(1.0f / 20.0f), started(false) {}
    float step(uint32_t now_us, bool precise);   // seconds for the frame that just ended
};

// Free heap estimate (bytes) by probing malloc with a binary search.
// Only called on demand (memory screen / startup), never per frame.
uint32_t probe_free_heap(uint32_t cap_bytes);

// Returns true when the user requested to quit (host window closed).
bool quit_requested();

// Path for a data file next to the program (adds .tns on calculator so the
// file is visible/transferable in the TI file browser).
void data_path(char* out, size_t outsz, const char* base);

bool is_calculator();

#ifndef _TINSPIRE
// Host only: deterministic fixed clock for tests/screenshots.
void host_set_fixed_clock(bool on, uint32_t step_us);
void host_advance_clock(uint32_t us);
const uint16_t* host_last_frame();
bool host_save_ppm(const char* path, const uint16_t* fb);
#endif

} // namespace plat
