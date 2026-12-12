// Shared 2D interface widgets: animated backgrounds, headers, footers with
// key hints, panels, menu rows, rating bars, lists with key auto-repeat,
// toasts and confirmation prompts. Everything draws straight into gfx::fb.
#pragma once
#include "../platform/display.h"
#include "../platform/input.h"

namespace ui {

void begin_frame(float dt);         // call once per rendered frame after input::poll()
float now();                        // seconds since start (animation)

// navigation with auto-repeat on held arrows
bool up();
bool down();
bool left();
bool right();
bool ok();                          // ENTER or touchpad click
bool back();                        // ESC

void background(int variant);       // animated stadium-night backdrop
void header(const char* title, const char* sub = 0, int team = -1);
void footer(const char* hint);      // "ENTER SELECT  ESC BACK" style key hints
void panel(int x, int y, int w, int h, uint16_t border = 0);
void menu_row(int x, int y, int w, const char* label, bool sel, bool enabled = true, const char* value = 0);
uint16_t rating_color(int v);
void rating_bar(int x, int y, int w, int v);
void rating_box(int x, int y, int v);   // small coloured number box
void team_strip(int team, int x, int y, int w, int h);   // team colour band with emblem
void scroll_bar(int x, int y, int h, int top, int rows, int n);
// word-wrapped text: at most max_chars per line and max_lines lines; returns the lines used
int text_wrap(int x, int y, const char* s, int max_chars, int max_lines, uint16_t c, int line_h = 10);
int wrap_count(const char* s, int max_chars);   // lines text_wrap would need

// Vertical list state: selection with wrap-around, paging and auto-scroll.
struct List {
    int sel, top, n, rows;
    List() : sel(0), top(0), n(0), rows(8) {}
    void set(int count, int visible) { n = count; rows = visible; clamp(); }
    void clamp();
    bool update();                  // returns true when the selection moved
};

// short message that fades out (save results etc.)
void toast(const char* msg, uint16_t color = 0xFFFF);
void draw_toast();

// modal yes/no prompt: open(), then call run() every frame until it returns
// 1 (yes) or -1 (no / ESC); 0 while still open.
struct Confirm {
    bool open_;
    int sel;
    char text[64];
    Confirm() : open_(false), sel(1) { text[0] = 0; }
    void open(const char* t);
    int run();
    void draw();
};
}
