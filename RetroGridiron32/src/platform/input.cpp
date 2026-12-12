#include "input.h"
#include "nspire_platform.h"
#ifdef _TINSPIRE
#include <libndls.h>
#elif defined(RG_SDL2)
#include <SDL2/SDL.h>
#endif

static bool s_cur[K_COUNT], s_prev[K_COUNT], s_inj[K_COUNT];
static uint32_t s_down_at[K_COUNT], s_held[K_COUNT];
static bool s_inject_only = false;

static const char* const kNames[K_COUNT] = {
    "UP", "DOWN", "LEFT", "RIGHT", "UR", "DR", "DL", "UL", "CLICK",
    "ENTER", "ESC", "TAB", "CTRL", "SHIFT", "DEL", "VAR", "MENU", "DOC", "SCRATCH",
    "0", "1", "2", "3", "4", "5", "6", "7", "8", "9",
    ".", "(-)", "+", "-", "x", "/", "=",
    "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M",
    "N", "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z",
    "SPACE", "RET"};

#ifdef _TINSPIRE
static void read_hw(bool* st) {
#define RK(k, c) st[k] = isKeyPressed(c)
    RK(K_UP, KEY_NSPIRE_UP); RK(K_DOWN, KEY_NSPIRE_DOWN); RK(K_LEFT, KEY_NSPIRE_LEFT); RK(K_RIGHT, KEY_NSPIRE_RIGHT);
    RK(K_UPRIGHT, KEY_NSPIRE_UPRIGHT); RK(K_RIGHTDOWN, KEY_NSPIRE_RIGHTDOWN);
    RK(K_DOWNLEFT, KEY_NSPIRE_DOWNLEFT); RK(K_LEFTUP, KEY_NSPIRE_LEFTUP); RK(K_CLICK, KEY_NSPIRE_CLICK);
    RK(K_ENTER, KEY_NSPIRE_ENTER); RK(K_ESC, KEY_NSPIRE_ESC); RK(K_TAB, KEY_NSPIRE_TAB);
    RK(K_CTRL, KEY_NSPIRE_CTRL); RK(K_SHIFT, KEY_NSPIRE_SHIFT); RK(K_DEL, KEY_NSPIRE_DEL);
    RK(K_VAR, KEY_NSPIRE_VAR); RK(K_MENU, KEY_NSPIRE_MENU); RK(K_DOC, KEY_NSPIRE_DOC);
    RK(K_SCRATCH, KEY_NSPIRE_SCRATCHPAD);
    RK(K_0, KEY_NSPIRE_0); RK(K_1, KEY_NSPIRE_1); RK(K_2, KEY_NSPIRE_2); RK(K_3, KEY_NSPIRE_3);
    RK(K_4, KEY_NSPIRE_4); RK(K_5, KEY_NSPIRE_5); RK(K_6, KEY_NSPIRE_6); RK(K_7, KEY_NSPIRE_7);
    RK(K_8, KEY_NSPIRE_8); RK(K_9, KEY_NSPIRE_9);
    RK(K_PERIOD, KEY_NSPIRE_PERIOD); RK(K_NEGATIVE, KEY_NSPIRE_NEGATIVE); RK(K_PLUS, KEY_NSPIRE_PLUS);
    RK(K_MINUS, KEY_NSPIRE_MINUS); RK(K_MULTIPLY, KEY_NSPIRE_MULTIPLY); RK(K_DIVIDE, KEY_NSPIRE_DIVIDE);
    RK(K_EQU, KEY_NSPIRE_EQU);
    RK(K_A, KEY_NSPIRE_A); RK(K_B, KEY_NSPIRE_B); RK(K_C, KEY_NSPIRE_C); RK(K_D, KEY_NSPIRE_D);
    RK(K_E, KEY_NSPIRE_E); RK(K_F, KEY_NSPIRE_F); RK(K_G, KEY_NSPIRE_G); RK(K_H, KEY_NSPIRE_H);
    RK(K_I, KEY_NSPIRE_I); RK(K_J, KEY_NSPIRE_J); RK(K_K, KEY_NSPIRE_K); RK(K_L, KEY_NSPIRE_L);
    RK(K_M, KEY_NSPIRE_M); RK(K_N, KEY_NSPIRE_N); RK(K_O, KEY_NSPIRE_O); RK(K_P, KEY_NSPIRE_P);
    RK(K_Q, KEY_NSPIRE_Q); RK(K_R, KEY_NSPIRE_R); RK(K_S, KEY_NSPIRE_S); RK(K_T, KEY_NSPIRE_T);
    RK(K_U, KEY_NSPIRE_U); RK(K_V, KEY_NSPIRE_V); RK(K_W, KEY_NSPIRE_W); RK(K_X, KEY_NSPIRE_X);
    RK(K_Y, KEY_NSPIRE_Y); RK(K_Z, KEY_NSPIRE_Z); RK(K_SPACE, KEY_NSPIRE_SPACE); RK(K_RET, KEY_NSPIRE_RET);
#undef RK
}
#elif defined(RG_SDL2)
static void read_hw(bool* st) {
    SDL_PumpEvents();
    const Uint8* ks = SDL_GetKeyboardState(NULL);
    st[K_UP] = ks[SDL_SCANCODE_UP]; st[K_DOWN] = ks[SDL_SCANCODE_DOWN];
    st[K_LEFT] = ks[SDL_SCANCODE_LEFT]; st[K_RIGHT] = ks[SDL_SCANCODE_RIGHT];
    st[K_ENTER] = ks[SDL_SCANCODE_RETURN]; st[K_ESC] = ks[SDL_SCANCODE_ESCAPE];
    st[K_TAB] = ks[SDL_SCANCODE_TAB]; st[K_CTRL] = ks[SDL_SCANCODE_LCTRL];
    st[K_SHIFT] = ks[SDL_SCANCODE_LSHIFT]; st[K_DEL] = ks[SDL_SCANCODE_BACKSPACE];
    // calculator keys without a PC equivalent: F1 menu, F2 doc, F3 scratchpad, F4 var
    st[K_MENU] = ks[SDL_SCANCODE_F1]; st[K_DOC] = ks[SDL_SCANCODE_F2];
    st[K_SCRATCH] = ks[SDL_SCANCODE_F3]; st[K_VAR] = ks[SDL_SCANCODE_F4];
    // SDL scancodes run 1..9 then 0 (SDL_SCANCODE_1 .. SDL_SCANCODE_0)
    for (int i = 0; i < 10; i++) st[K_0 + i] = ks[i == 0 ? SDL_SCANCODE_0 : SDL_SCANCODE_1 + (i - 1)];
    st[K_PERIOD] = ks[SDL_SCANCODE_PERIOD]; st[K_MINUS] = ks[SDL_SCANCODE_MINUS];
    st[K_PLUS] = ks[SDL_SCANCODE_EQUALS];
    for (int i = 0; i < 26; i++) st[K_A + i] = ks[SDL_SCANCODE_A + i];
    st[K_SPACE] = ks[SDL_SCANCODE_SPACE];
}
#else
static void read_hw(bool* st) { (void)st; }
#endif

namespace input {

void poll() {
    memcpy(s_prev, s_cur, sizeof(s_cur));
    bool hw[K_COUNT];
    memset(hw, 0, sizeof(hw));
    if (!s_inject_only) read_hw(hw);
    uint32_t now = plat::micros() / 1000;
    for (int k = 0; k < K_COUNT; k++) {
        s_cur[k] = hw[k] || s_inj[k];
        if (s_cur[k] && !s_prev[k]) s_down_at[k] = now;
        if (s_cur[k] || s_prev[k]) s_held[k] = now - s_down_at[k];
    }
}

bool down(Key k) { return s_cur[k]; }
bool pressed(Key k) { return s_cur[k] && !s_prev[k]; }
bool released(Key k) { return !s_cur[k] && s_prev[k]; }
uint32_t held_ms(Key k) { return s_held[k]; }

void direction(int* dx, int* dy) {
    int x = 0, y = 0;
    if (s_cur[K_UP] || s_cur[K_UPRIGHT] || s_cur[K_LEFTUP]) y++;
    if (s_cur[K_DOWN] || s_cur[K_RIGHTDOWN] || s_cur[K_DOWNLEFT]) y--;
    if (s_cur[K_RIGHT] || s_cur[K_UPRIGHT] || s_cur[K_RIGHTDOWN]) x++;
    if (s_cur[K_LEFT] || s_cur[K_LEFTUP] || s_cur[K_DOWNLEFT]) x--;
    *dx = rg_clamp(x, -1, 1);
    *dy = rg_clamp(y, -1, 1);
}

bool any_pressed() {
    for (int k = 0; k < K_COUNT; k++) if (pressed((Key)k)) return true;
    return false;
}

const char* key_name(Key k) { return (unsigned)k < (unsigned)K_COUNT ? kNames[k] : "?"; }

void clear() { memcpy(s_prev, s_cur, sizeof(s_cur)); }

void inject(Key k, bool isdown) { s_inj[k] = isdown; }
void set_injection_only(bool on) { s_inject_only = on; if (on) memset(s_inj, 0, sizeof(s_inj)); }

} // namespace input
