// Input: physical TI-Nspire CX II keys read with libndls isKeyPressed()
// (constants from the SDK's keys.h). All keys listed here exist on the CX II
// keypad; arrows come from the touchpad's 8 arrow zones (UP, UPRIGHT, ...).
#pragma once
#include "../common.h"

enum Key {
    K_UP, K_DOWN, K_LEFT, K_RIGHT, K_UPRIGHT, K_RIGHTDOWN, K_DOWNLEFT, K_LEFTUP, K_CLICK,
    K_ENTER, K_ESC, K_TAB, K_CTRL, K_SHIFT, K_DEL, K_VAR, K_MENU, K_DOC, K_SCRATCH,
    K_0, K_1, K_2, K_3, K_4, K_5, K_6, K_7, K_8, K_9,
    K_PERIOD, K_NEGATIVE, K_PLUS, K_MINUS, K_MULTIPLY, K_DIVIDE, K_EQU,
    K_A, K_B, K_C, K_D, K_E, K_F, K_G, K_H, K_I, K_J, K_K, K_L, K_M,
    K_N, K_O, K_P, K_Q, K_R, K_S, K_T, K_U, K_V, K_W, K_X, K_Y, K_Z,
    K_SPACE, K_RET,
    K_COUNT
};

namespace input {
void poll();                       // read hardware once per frame
bool down(Key k);                  // currently held
bool pressed(Key k);               // went down this frame
bool released(Key k);              // went up this frame
uint32_t held_ms(Key k);           // how long it has been held (or was held, on release)
// Direction from the arrow keys/diagonals: x = right(+), y = up(+). Values -1..1.
void direction(int* dx, int* dy);
bool any_pressed();
const char* key_name(Key k);       // label printed on HUD icons ("1", "CTRL", ...)
void clear();                      // drop all edges (e.g. after screen change)
// Host/test injection (also usable on calc for demo playback)
void inject(Key k, bool isdown);
void set_injection_only(bool on);  // ignore hardware, use injected state
}
