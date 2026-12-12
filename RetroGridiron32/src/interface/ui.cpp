#include "ui.h"
#include "../teams/teams.h"

using namespace gfx;

namespace ui {

static float s_time;
static float s_rep[4];              // auto-repeat timers for up/down/left/right
static bool s_fire[4];
static char s_toast[48];
static uint16_t s_toast_col;
static float s_toast_t;

float now() { return s_time; }

void begin_frame(float dt) {
    s_time += dt;
    static const Key keys[4] = {K_UP, K_DOWN, K_LEFT, K_RIGHT};
    for (int i = 0; i < 4; i++) {
        s_fire[i] = false;
        if (input::pressed(keys[i])) {
            s_fire[i] = true;
            s_rep[i] = 0.36f;       // initial delay
        } else if (input::down(keys[i])) {
            s_rep[i] -= dt;
            if (s_rep[i] <= 0) {
                s_fire[i] = true;
                s_rep[i] = 0.085f;  // repeat rate
            }
        }
    }
    if (s_toast_t > 0) s_toast_t -= dt;
}

bool up() { return s_fire[0]; }
bool down() { return s_fire[1]; }
bool left() { return s_fire[2]; }
bool right() { return s_fire[3]; }
bool ok() { return input::pressed(K_ENTER) || input::pressed(K_CLICK); }
bool back() { return input::pressed(K_ESC); }

void background(int variant) {
    // night sky gradient + moving diagonal turf stripes + light beams
    uint16_t top = variant == 1 ? rgb565(30, 8, 12) : rgb565(6, 10, 28);
    uint16_t bot = variant == 1 ? rgb565(70, 20, 20) : rgb565(16, 40, 70);
    gradient_v(0, 0, SCREEN_W, SCREEN_H, top, bot);
    int off = (int)(s_time * 14.0f) % 40;
    for (int k = -2; k < 14; k++) {
        int x0 = k * 40 - off;
        uint16_t c = (k & 1) ? rgb565(14, 58, 26) : rgb565(18, 70, 32);
        // parallelogram stripe on the lower third
        for (int y = 168; y < SCREEN_H; y++) {
            int sh = (y - 168) / 2;
            hline(x0 + sh, x0 + sh + 39, y, c);
        }
    }
    hline(0, SCREEN_W - 1, 168, rgb565(70, 120, 80));   // faint sideline: it runs behind menu text
    // stadium light glows
    for (int i = 0; i < 4; i++) {
        int cx = 30 + i * 87;
        float f = 0.6f + 0.4f * sinf(s_time * 1.3f + i);
        tint_rect(cx - 14, 20, 28, 8, rgb565(255, 250, 220), (int)(120 * f));
        for (int j = 0; j < 4; j++) fill_circle(cx - 9 + j * 6, 24, 2, rgb565(255, 255, 230));
    }
}

void header(const char* title, const char* sub, int team) {
    uint16_t c1 = col::navy, c2 = col::panel2;
    if (team >= 0) {
        c1 = c565_scale(g_teams[team].primary, 160);
        c2 = g_teams[team].primary;
    }
    gradient_v(0, 0, SCREEN_W, 26, c2, c1);
    hline(0, SCREEN_W - 1, 26, col::gold);
    int x = 8;
    if (team >= 0) {
        draw_team_emblem(team, 16, 13, 10);
        x = 32;
    }
    text_shadow(x, 4, title, col::white, 2);
    if (sub) text_right(SCREEN_W - 6, 10, sub, col::lgray);
}

void footer(const char* hint) {
    fill_rect(0, SCREEN_H - 13, SCREEN_W, 13, rgb565(8, 10, 20));
    hline(0, SCREEN_W - 1, SCREEN_H - 14, col::panel2);
    // highlight key names: words in the hint that are all key labels are drawn
    // in gold, the descriptions in grey. Format: "KEY desc  KEY desc".
    int x = 5;
    const char* p = hint;
    bool key = true;
    char word[32];
    while (*p && x < SCREEN_W) {
        int n = 0;
        while (*p == ' ') {
            if (p[1] == ' ') key = true;
            x += 3;
            p++;
        }
        while (*p && *p != ' ' && n < 31) word[n++] = *p++;
        word[n] = 0;
        if (!n) break;
        x = text(x, SCREEN_H - 10, word, key ? col::gold : col::lgray);
        key = false;
    }
}

void panel(int x, int y, int w, int h, uint16_t border) {
    tint_rect(x, y, w, h, col::panel, 215);
    rect(x, y, w, h, border ? border : col::panel2);
}

void menu_row(int x, int y, int w, const char* label, bool sel, bool enabled, const char* value) {
    uint16_t tc = enabled ? col::white : col::gray;
    if (sel) {
        float pulse = 0.5f + 0.5f * sinf(s_time * 6.0f);
        gradient_v(x, y, w, 14, rgb565(250, 200, 60), rgb565(200, 130, 20));
        rect(x, y, w, 14, c565_mix(col::white, col::gold, (int)(pulse * 256)));
        tc = enabled ? col::black : col::dgray;
        text(x + 3, y + 4, "\x83", col::black);   // right arrow glyph
    } else {
        tint_rect(x, y, w, 14, col::panel2, 140);
    }
    text(x + 12, y + 4, label, tc);
    if (value) text_right(x + w - 5, y + 4, value, sel ? col::black : col::yellow);
}

uint16_t rating_color(int v) {
    if (v >= 90) return rgb565(80, 230, 120);
    if (v >= 80) return rgb565(150, 220, 70);
    if (v >= 70) return rgb565(240, 210, 60);
    if (v >= 60) return rgb565(240, 150, 40);
    return rgb565(230, 70, 60);
}

void rating_bar(int x, int y, int w, int v) {
    fill_rect(x, y, w, 5, rgb565(30, 34, 50));
    int f = w * rg_clamp(v, 0, 99) / 99;
    fill_rect(x, y, f, 5, rating_color(v));
}

void rating_box(int x, int y, int v) {
    fill_rect(x, y, 17, 10, rating_color(v));
    char b[4];
    snprintf(b, sizeof b, "%d", rg_clamp(v, 0, 99));
    text_center(x + 9, y + 2, b, col::black, 1, false);
}

void team_strip(int team, int x, int y, int w, int h) {
    const TeamInfo& t = g_teams[team & 31];
    gradient_v(x, y, w, h, t.primary, c565_scale(t.primary, 150));
    fill_rect(x, y + h - 3, w, 3, t.secondary);
    int r = rg_min(h / 2 - 2, 14);
    draw_team_emblem(team, x + r + 4, y + h / 2, r);
}

// lines of at most max_chars, breaking at spaces; draws them when draw is set
static int wrap_impl(int x, int y, const char* s, int max_chars, int max_lines, uint16_t c, int line_h, bool draw) {
    char line[64];
    max_chars = rg_clamp(max_chars, 1, (int)sizeof line - 1);
    int lines = 0;
    while (*s && lines < max_lines) {
        while (*s == ' ') s++;
        int len = (int)strlen(s);
        int take = len;
        if (len > max_chars) {
            // break at the last space that fits; a single long word is cut
            take = max_chars;
            for (int i = max_chars; i > 0; i--)
                if (s[i] == ' ') { take = i; break; }
        }
        if (take <= 0) break;
        if (draw) {
            memcpy(line, s, (size_t)take);
            line[take] = 0;
            text(x, y + lines * line_h, line, c);
        }
        lines++;
        s += take;
    }
    return lines;
}

int text_wrap(int x, int y, const char* s, int max_chars, int max_lines, uint16_t c, int line_h) {
    return wrap_impl(x, y, s, max_chars, max_lines, c, line_h, true);
}

int wrap_count(const char* s, int max_chars) { return wrap_impl(0, 0, s, max_chars, 1000, 0, 0, false); }

void scroll_bar(int x, int y, int h, int top, int rows, int n) {
    if (n <= rows) return;
    fill_rect(x, y, 3, h, rgb565(30, 34, 50));
    int bh = rg_max(6, h * rows / n);
    int by = y + (h - bh) * top / rg_max(1, n - rows);
    fill_rect(x, by, 3, bh, col::gold);
}

void List::clamp() {
    if (n <= 0) { sel = top = 0; return; }
    sel = rg_clamp(sel, 0, n - 1);
    if (sel < top) top = sel;
    if (sel >= top + rows) top = sel - rows + 1;
    top = rg_clamp(top, 0, rg_max(0, n - rows));
}

bool List::update() {
    if (n <= 0) return false;
    int old = sel;
    if (ui::up()) sel = sel > 0 ? sel - 1 : n - 1;
    if (ui::down()) sel = sel < n - 1 ? sel + 1 : 0;
    clamp();
    return sel != old;
}

void toast(const char* msg, uint16_t color) {
    snprintf(s_toast, sizeof s_toast, "%s", msg);
    s_toast_col = color;
    s_toast_t = 2.2f;
}

void draw_toast() {
    if (s_toast_t <= 0) return;
    int w = text_width(s_toast) + 16;
    int x = (SCREEN_W - w) / 2, y = 34;
    panel(x, y, w, 16, s_toast_col);
    text_center(SCREEN_W / 2, y + 5, s_toast, s_toast_col, 1, false);
}

void Confirm::open(const char* t) {
    snprintf(text, sizeof text, "%s", t);
    open_ = true;
    sel = 1;
}

int Confirm::run() {
    if (!open_) return 0;
    if (ui::left() || ui::right() || ui::up() || ui::down()) sel ^= 1;
    if (ui::back()) { open_ = false; return -1; }
    if (ui::ok()) {
        open_ = false;
        return sel == 0 ? 1 : -1;
    }
    return 0;
}

void Confirm::draw() {
    if (!open_) return;
    darken_rect(0, 0, SCREEN_W, SCREEN_H);
    panel(40, 84, 240, 70, col::gold);
    text_center(160, 98, text, col::white);
    menu_row(70, 124, 80, "YES", sel == 0);
    menu_row(170, 124, 80, "NO", sel == 1);
}

}   // namespace ui
