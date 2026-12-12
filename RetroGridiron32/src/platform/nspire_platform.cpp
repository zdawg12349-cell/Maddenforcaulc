#include "nspire_platform.h"
#include <stdio.h>
#include <stdlib.h>

#ifdef _TINSPIRE
#include <libndls.h>
#include <time.h>

// ---------------------------------------------------------------------------
// Timer: the Ndless SDK's own msleep() (libndls/sleep.c) drives the ARM SP804
// dual timer at 0x900D0000 on all colour models (CX / CX II) using a 32 kHz
// clock (load = 32 * ms). We use the *second* channel of that SP804
// (offset 0x20, per ARM DDI0271) as a free-running 32-bit down counter, save
// its registers first and restore them on exit. If the counter does not move
// we fall back to the RTC seconds register via time(), like nGL does.
// ---------------------------------------------------------------------------
static volatile uint32_t* const T2_LOAD = (volatile uint32_t*)0x900D0020;
static volatile uint32_t* const T2_VALUE = (volatile uint32_t*)0x900D0024;
static volatile uint32_t* const T2_CTRL = (volatile uint32_t*)0x900D0028;
static uint32_t s_saved_load, s_saved_ctrl;
static bool s_sp804 = false;
static uint32_t s_last_raw = 0, s_accum_us = 0, s_frac = 0;
// RTC fallback
static time_t s_rtc_last = 0;
static uint32_t s_rtc_us = 0;

namespace plat {

bool is_calculator() { return true; }

bool init(int argc, char** argv) {
    (void)argc;
    enable_relative_paths(argv);
    if (!lcd_init(SCR_320x240_565)) return false;
    s_saved_load = *T2_LOAD;
    s_saved_ctrl = *T2_CTRL;
    *T2_CTRL = 0;               // disable
    *T2_LOAD = 0xFFFFFFFFu;     // start value
    *T2_CTRL = 0x82;            // enable | 32-bit | free-running | no IRQ | prescale 1
    uint32_t a = *T2_VALUE;
    for (volatile int i = 0; i < 400000; i++) {}
    uint32_t b = *T2_VALUE;
    s_sp804 = (a != b);
    if (!s_sp804) {             // restore immediately, use RTC
        *T2_CTRL = 0;
        *T2_LOAD = s_saved_load;
        *T2_CTRL = s_saved_ctrl;
    }
    s_last_raw = *T2_VALUE;
    s_rtc_last = time(NULL);
    return true;
}

void shutdown() {
    if (s_sp804) {
        *T2_CTRL = 0;
        *T2_LOAD = s_saved_load;
        *T2_CTRL = s_saved_ctrl;
    }
    lcd_init(SCR_TYPE_INVALID);
}

uint32_t micros() {
    if (s_sp804) {
        uint32_t raw = *T2_VALUE;
        uint32_t ticks = s_last_raw - raw;   // down counter
        s_last_raw = raw;
        s_accum_us += ticks32k_to_us(ticks, &s_frac);
        return s_accum_us;
    }
    // RTC fallback: 1 second resolution; the main loop's FrameClock averages it
    time_t now = time(NULL);
    if (now != s_rtc_last) { s_rtc_us += (uint32_t)(now - s_rtc_last) * 1000000u; s_rtc_last = now; }
    return s_rtc_us;
}

bool precise_timer() { return s_sp804; }
const char* time_source() { return s_sp804 ? "SP804 32KHZ" : "RTC 1HZ"; }

void present(const uint16_t* fb) { lcd_blit((void*)fb, SCR_320x240_565); }

bool quit_requested() { return false; }

void data_path(char* out, size_t outsz, const char* base) { snprintf(out, outsz, "%s.tns", base); }

} // namespace plat

#else // ------------------------------- HOST -------------------------------
#include <time.h>
#ifdef RG_SDL2
#include <SDL2/SDL.h>
static SDL_Window* s_win;
static SDL_Renderer* s_ren;
static SDL_Texture* s_tex;
#endif
static bool s_fixed_clock = false;
static uint32_t s_fixed_us = 0, s_fixed_step = 16667;
static bool s_quit = false;
static uint16_t s_last_frame[SCREEN_W * SCREEN_H];

namespace plat {

bool is_calculator() { return false; }

bool init(int argc, char** argv) {
    (void)argc; (void)argv;
#ifdef RG_SDL2
    if (SDL_Init(SDL_INIT_VIDEO) != 0) return false;
    s_win = SDL_CreateWindow(RG_TITLE " (host)", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 960, 720, 0);
    s_ren = SDL_CreateRenderer(s_win, -1, SDL_RENDERER_PRESENTVSYNC);
    s_tex = SDL_CreateTexture(s_ren, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, SCREEN_W, SCREEN_H);
#endif
    return true;
}

void shutdown() {
#ifdef RG_SDL2
    SDL_DestroyTexture(s_tex); SDL_DestroyRenderer(s_ren); SDL_DestroyWindow(s_win); SDL_Quit();
#endif
}

uint32_t micros() {
    if (s_fixed_clock) return s_fixed_us;
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t)((uint64_t)ts.tv_sec * 1000000ull + ts.tv_nsec / 1000);
}
bool precise_timer() { return true; }
const char* time_source() { return s_fixed_clock ? "HOST FIXED" : "HOST"; }

void host_set_fixed_clock(bool on, uint32_t step_us) { s_fixed_clock = on; s_fixed_step = step_us; }
void host_advance_clock(uint32_t us) { s_fixed_us += us ? us : s_fixed_step; }
const uint16_t* host_last_frame() { return s_last_frame; }

void present(const uint16_t* fb) {
    memcpy(s_last_frame, fb, sizeof(s_last_frame));
#ifdef RG_SDL2
    SDL_Event e;
    while (SDL_PollEvent(&e)) if (e.type == SDL_QUIT) s_quit = true;
    SDL_UpdateTexture(s_tex, NULL, fb, SCREEN_W * 2);
    SDL_RenderClear(s_ren);
    SDL_RenderCopy(s_ren, s_tex, NULL, NULL);
    SDL_RenderPresent(s_ren);
#endif
}

bool quit_requested() { return s_quit; }

void data_path(char* out, size_t outsz, const char* base) { snprintf(out, outsz, "%s.tns", base); }

bool host_save_ppm(const char* path, const uint16_t* fb) {
    FILE* f = fopen(path, "wb");
    if (!f) return false;
    fprintf(f, "P6\n%d %d\n255\n", SCREEN_W, SCREEN_H);
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
        uint8_t px[3] = {(uint8_t)c565_r(fb[i]), (uint8_t)c565_g(fb[i]), (uint8_t)c565_b(fb[i])};
        px[0] |= px[0] >> 5; px[1] |= px[1] >> 6; px[2] |= px[2] >> 5;
        fwrite(px, 1, 3, f);
    }
    fclose(f);
    return true;
}

} // namespace plat
#endif

namespace plat {
uint32_t ticks32k_to_us(uint32_t ticks, uint32_t* frac) {
    // us = ticks * 1e6 / 32768 = ticks * 15625 / 512, split so that nothing
    // overflows: whole 512-tick blocks are exactly 15625 us each.
    uint32_t num = (ticks & 511u) * 15625u + *frac;    // < 8,000,512
    *frac = num & 511u;
    return (ticks >> 9) * 15625u + (num >> 9);
}

float FrameClock::step(uint32_t now_us, bool precise) {
    if (!started) {
        started = true;
        last_us = mark_us = now_us;
        frames = 0;
        return avg_s;
    }
    float dt = (now_us - last_us) / 1000000.0f;
    last_us = now_us;
    if (precise) return dt;
    frames++;
    if (now_us != mark_us) {                    // the RTC ticked: average the last second(s)
        avg_s = (now_us - mark_us) / 1000000.0f / (float)frames;
        mark_us = now_us;
        frames = 0;
    }
    return avg_s;
}

uint32_t probe_free_heap(uint32_t cap_bytes) {
    // Binary search the largest single block we can allocate (64 KB granularity).
    uint32_t lo = 0, hi = cap_bytes;
    while (hi - lo > 65536) {
        uint32_t mid = lo + (hi - lo) / 2;
        void* p = malloc(mid);
        if (p) { free(p); lo = mid; } else hi = mid;
    }
    return lo;
}
} // namespace plat

uint32_t rg_crc32(const void* data, size_t len, uint32_t crc) {
    static uint32_t table[256];
    static bool init = false;
    if (!init) {
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t c = i;
            for (int k = 0; k < 8; k++) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            table[i] = c;
        }
        init = true;
    }
    const uint8_t* p = (const uint8_t*)data;
    crc = ~crc;
    while (len--) crc = table[(crc ^ *p++) & 0xFF] ^ (crc >> 8);
    return ~crc;
}

#ifdef RG_DEBUG
static char s_debug_msg[96];
void rg_debug_fail(const char* file, int line, const char* expr) {
    if (s_debug_msg[0]) return;   // keep the first failure
    const char* base = strrchr(file, '/');
    snprintf(s_debug_msg, sizeof s_debug_msg, "CHECK %s:%d %s", base ? base + 1 : file, line, expr);
#ifndef _TINSPIRE
    fprintf(stderr, "%s\n", s_debug_msg);
#endif
}
const char* rg_debug_message() { return s_debug_msg[0] ? s_debug_msg : 0; }
#endif
