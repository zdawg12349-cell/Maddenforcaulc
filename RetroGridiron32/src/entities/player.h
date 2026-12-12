// Character visuals: low-poly articulated football players and referees.
#pragma once
#include "../engine/renderer.h"
#include "../animation/animation.h"

enum BodyType { BT_QB, BT_RB, BT_WR, BT_TE, BT_OL, BT_DL, BT_LB, BT_DB, BT_K, BT_REF, BT_COUNT };

enum UniSlot { U_HELMET, U_MASK, U_JERSEY, U_TRIM, U_PANTS, U_SOCKS, U_SHOES, U_SKIN, U_GLOVE, U_NUMBER, U_COUNT };
struct Uniform { uint16_t c[U_COUNT]; };

struct CharacterVisual {
    float x, y;          // feet position (yards)
    float facing;        // radians, 0 = +x
    Pose pose;
    BodyType body;
    const Uniform* uni;
    uint8_t skin_tone;   // 0..3
    bool highlight;      // user-controlled marker
    // outputs filled by draw_character
    Vec3f out_hand_r, out_head_top;
    bool out_visible;
};

void characters_init();
int body_for_pos(int pos);       // league position (Pos) -> BodyType
void draw_character(CharacterVisual& v);
// position of the right hand without drawing (for ball attachment of off-screen carriers)
Vec3f character_hand_pos(const CharacterVisual& v);
void draw_football(const Vec3f& p, float yaw, float pitch, float spin);
void draw_flag(const Vec3f& p);   // penalty flag
size_t character_memory_bytes();
uint16_t skin_color(int tone);
