#include "player.h"
#include "../teams/roster.h"
#include "../platform/display.h"

// ----------------------------------------------------------------- body ---
struct BodyDims { float h, w, l; float torso_taper; };
static const BodyDims kBody[BT_COUNT] = {
    {1.00f, 1.00f, 1.00f, 1.30f},  // QB
    {0.95f, 1.07f, 1.16f, 1.28f},  // RB
    {1.02f, 0.92f, 0.88f, 1.30f},  // WR
    {1.03f, 1.15f, 1.10f, 1.22f},  // TE
    {1.03f, 1.36f, 1.30f, 1.02f},  // OL (big belly: little taper)
    {1.03f, 1.28f, 1.24f, 1.10f},  // DL
    {1.00f, 1.16f, 1.12f, 1.25f},  // LB
    {0.97f, 0.94f, 0.92f, 1.30f},  // DB
    {0.96f, 0.90f, 0.90f, 1.25f},  // K
    {0.98f, 0.98f, 0.95f, 1.15f},  // REF
};

enum { SM_T, SM_L, SM_H, SM_P };
struct PartDef {
    uint8_t bone, slot, mode, minLod, maxLod;
    float mn[3], mx[3];
    float taper;   // <=0 : use body torso taper
};
// bones: 0 pelvis 1 torso 2 head 3 Luarm 4 Lfarm 5 Ruarm 6 Rfarm 7 Lthigh 8 Lshin 9 Rthigh 10 Rshin
static const PartDef kPlayerParts[] = {
    {0, U_PANTS, SM_P, 0, 2, {-0.20f, -0.13f, -0.10f}, {0.20f, 0.13f, 0.12f}, 1.05f},
    {1, U_JERSEY, SM_T, 0, 2, {-0.20f, -0.13f, 0.06f}, {0.20f, 0.13f, 0.50f}, -1},
    {1, U_JERSEY, SM_T, 1, 2, {-0.31f, -0.16f, 0.44f}, {0.31f, 0.17f, 0.60f}, 0.85f},
    {1, U_TRIM, SM_T, 2, 2, {-0.315f, -0.03f, 0.50f}, {0.315f, 0.03f, 0.605f}, 1.0f},
    {1, U_NUMBER, SM_T, 2, 2, {-0.08f, 0.150f, 0.19f}, {0.08f, 0.172f, 0.38f}, 1.0f},
    {1, U_NUMBER, SM_T, 2, 2, {-0.08f, -0.172f, 0.19f}, {0.08f, -0.150f, 0.38f}, 1.0f},
    {2, U_HELMET, SM_H, 0, 2, {-0.135f, -0.15f, 0.02f}, {0.135f, 0.14f, 0.31f}, 0.75f},
    {2, U_TRIM, SM_H, 2, 2, {-0.022f, -0.16f, 0.12f}, {0.022f, 0.10f, 0.322f}, 1.0f},
    {2, U_MASK, SM_H, 1, 2, {-0.10f, 0.12f, 0.04f}, {0.10f, 0.19f, 0.19f}, 1.0f},
    // left arm
    {3, U_JERSEY, SM_L, 1, 2, {-0.072f, -0.072f, -0.20f}, {0.072f, 0.072f, 0.03f}, 1.0f},
    {3, U_SKIN, SM_L, 1, 2, {-0.055f, -0.055f, -0.34f}, {0.055f, 0.055f, -0.20f}, 1.0f},
    {3, U_JERSEY, SM_L, 0, 0, {-0.065f, -0.065f, -0.34f}, {0.065f, 0.065f, 0.03f}, 1.0f},
    {4, U_SKIN, SM_L, 1, 2, {-0.05f, -0.05f, -0.29f}, {0.05f, 0.05f, 0.0f}, 1.0f},
    {4, U_GLOVE, SM_L, 1, 2, {-0.045f, -0.04f, -0.38f}, {0.045f, 0.05f, -0.29f}, 1.0f},
    {4, U_SKIN, SM_L, 0, 0, {-0.05f, -0.05f, -0.37f}, {0.05f, 0.05f, 0.0f}, 1.0f},
    // right arm
    {5, U_JERSEY, SM_L, 1, 2, {-0.072f, -0.072f, -0.20f}, {0.072f, 0.072f, 0.03f}, 1.0f},
    {5, U_SKIN, SM_L, 1, 2, {-0.055f, -0.055f, -0.34f}, {0.055f, 0.055f, -0.20f}, 1.0f},
    {5, U_JERSEY, SM_L, 0, 0, {-0.065f, -0.065f, -0.34f}, {0.065f, 0.065f, 0.03f}, 1.0f},
    {6, U_SKIN, SM_L, 1, 2, {-0.05f, -0.05f, -0.29f}, {0.05f, 0.05f, 0.0f}, 1.0f},
    {6, U_GLOVE, SM_L, 1, 2, {-0.045f, -0.04f, -0.38f}, {0.045f, 0.05f, -0.29f}, 1.0f},
    {6, U_SKIN, SM_L, 0, 0, {-0.05f, -0.05f, -0.37f}, {0.05f, 0.05f, 0.0f}, 1.0f},
    // legs
    {7, U_PANTS, SM_L, 0, 2, {-0.088f, -0.092f, -0.48f}, {0.088f, 0.092f, 0.03f}, 1.0f},
    {8, U_SOCKS, SM_L, 1, 2, {-0.066f, -0.07f, -0.43f}, {0.066f, 0.07f, 0.0f}, 1.0f},
    {8, U_SHOES, SM_L, 1, 2, {-0.06f, -0.08f, -0.50f}, {0.06f, 0.17f, -0.43f}, 1.0f},
    {8, U_SOCKS, SM_L, 0, 0, {-0.066f, -0.07f, -0.50f}, {0.066f, 0.12f, 0.0f}, 1.0f},
    {9, U_PANTS, SM_L, 0, 2, {-0.088f, -0.092f, -0.48f}, {0.088f, 0.092f, 0.03f}, 1.0f},
    {10, U_SOCKS, SM_L, 1, 2, {-0.066f, -0.07f, -0.43f}, {0.066f, 0.07f, 0.0f}, 1.0f},
    {10, U_SHOES, SM_L, 1, 2, {-0.06f, -0.08f, -0.50f}, {0.06f, 0.17f, -0.43f}, 1.0f},
    {10, U_SOCKS, SM_L, 0, 0, {-0.066f, -0.07f, -0.50f}, {0.066f, 0.12f, 0.0f}, 1.0f},
};
static const int kNumPlayerParts = sizeof(kPlayerParts) / sizeof(kPlayerParts[0]);

// Referee: striped shirt, white pants, black cap. Slots reuse the uniform
// table of a fixed referee uniform (JERSEY=white, TRIM=black).
static const PartDef kRefParts[] = {
    {0, U_PANTS, SM_P, 0, 2, {-0.19f, -0.12f, -0.10f}, {0.19f, 0.12f, 0.10f}, 1.0f},
    {1, U_JERSEY, SM_T, 0, 0, {-0.19f, -0.12f, 0.05f}, {0.19f, 0.12f, 0.58f}, 1.15f},
    {1, U_JERSEY, SM_T, 1, 2, {-0.19f, -0.12f, 0.05f}, {-0.095f, 0.12f, 0.58f}, 1.0f},
    {1, U_TRIM, SM_T, 1, 2, {-0.095f, -0.122f, 0.05f}, {0.0f, 0.122f, 0.58f}, 1.0f},
    {1, U_JERSEY, SM_T, 1, 2, {0.0f, -0.12f, 0.05f}, {0.095f, 0.12f, 0.58f}, 1.0f},
    {1, U_TRIM, SM_T, 1, 2, {0.095f, -0.122f, 0.05f}, {0.19f, 0.122f, 0.58f}, 1.0f},
    {2, U_SKIN, SM_H, 0, 2, {-0.105f, -0.115f, 0.03f}, {0.105f, 0.115f, 0.26f}, 0.9f},
    {2, U_HELMET, SM_H, 0, 2, {-0.115f, -0.125f, 0.2f}, {0.115f, 0.125f, 0.30f}, 0.85f},
    {2, U_HELMET, SM_H, 1, 2, {-0.09f, 0.10f, 0.2f}, {0.09f, 0.22f, 0.225f}, 1.0f},
    {3, U_TRIM, SM_L, 0, 2, {-0.06f, -0.06f, -0.18f}, {0.06f, 0.06f, 0.03f}, 1.0f},
    {3, U_SKIN, SM_L, 0, 2, {-0.05f, -0.05f, -0.34f}, {0.05f, 0.05f, -0.18f}, 1.0f},
    {4, U_SKIN, SM_L, 0, 2, {-0.045f, -0.045f, -0.37f}, {0.045f, 0.045f, 0.0f}, 1.0f},
    {5, U_TRIM, SM_L, 0, 2, {-0.06f, -0.06f, -0.18f}, {0.06f, 0.06f, 0.03f}, 1.0f},
    {5, U_SKIN, SM_L, 0, 2, {-0.05f, -0.05f, -0.34f}, {0.05f, 0.05f, -0.18f}, 1.0f},
    {6, U_SKIN, SM_L, 0, 2, {-0.045f, -0.045f, -0.37f}, {0.045f, 0.045f, 0.0f}, 1.0f},
    {7, U_PANTS, SM_L, 0, 2, {-0.08f, -0.085f, -0.48f}, {0.08f, 0.085f, 0.03f}, 1.0f},
    {8, U_SOCKS, SM_L, 0, 2, {-0.06f, -0.065f, -0.43f}, {0.06f, 0.065f, 0.0f}, 1.0f},
    {8, U_SHOES, SM_L, 0, 2, {-0.06f, -0.08f, -0.50f}, {0.06f, 0.16f, -0.43f}, 1.0f},
    {9, U_PANTS, SM_L, 0, 2, {-0.08f, -0.085f, -0.48f}, {0.08f, 0.085f, 0.03f}, 1.0f},
    {10, U_SOCKS, SM_L, 0, 2, {-0.06f, -0.065f, -0.43f}, {0.06f, 0.065f, 0.0f}, 1.0f},
    {10, U_SHOES, SM_L, 0, 2, {-0.06f, -0.08f, -0.50f}, {0.06f, 0.16f, -0.43f}, 1.0f},
};
static const int kNumRefParts = sizeof(kRefParts) / sizeof(kRefParts[0]);

// Precomputed fixed-point geometry per body type
struct PartFix { V3 mn, mx; fix taper; uint8_t bone, slot, minLod, maxLod; };
struct BodyFix {
    PartFix parts[32];
    int nparts;
    fix neck_z, sh_x, sh_z, uarm, hip_x, thigh, farm_hand;
    float leg, foot;
};
static BodyFix s_body[BT_COUNT];

static void build_body(int bt) {
    const BodyDims& d = kBody[bt];
    BodyFix& B = s_body[bt];
    const PartDef* defs = bt == BT_REF ? kRefParts : kPlayerParts;
    int n = bt == BT_REF ? kNumRefParts : kNumPlayerParts;
    B.nparts = n;
    for (int i = 0; i < n; i++) {
        const PartDef& P = defs[i];
        float sx = 1, sy = 1, sz = 1;
        switch (P.mode) {
        case SM_T: sx = d.w; sy = 0.8f + 0.2f * d.w; sz = d.h; break;
        case SM_P: sx = 0.85f + 0.15f * d.w; sy = 0.8f + 0.25f * d.w; sz = d.h; break;
        case SM_L: sx = sy = d.l; sz = d.h; break;
        case SM_H: sx = sy = 1.0f + (d.w - 1.0f) * 0.1f; sz = 1.0f; break;
        }
        PartFix& F = B.parts[i];
        F.mn = v3f(P.mn[0] * sx, P.mn[1] * sy, P.mn[2] * sz);
        F.mx = v3f(P.mx[0] * sx, P.mx[1] * sy, P.mx[2] * sz);
        F.taper = f2x(P.taper > 0 ? P.taper : d.torso_taper);
        F.bone = P.bone; F.slot = P.slot; F.minLod = P.minLod; F.maxLod = P.maxLod;
    }
    B.neck_z = f2x(0.58f * d.h);
    B.sh_x = f2x(0.255f * d.w);
    B.sh_z = f2x(0.53f * d.h);
    B.uarm = f2x(0.34f * d.h);
    B.hip_x = f2x(0.105f * (0.85f + 0.15f * d.w));
    B.thigh = f2x(0.48f * d.h);
    B.farm_hand = f2x(0.36f * d.h);
    B.leg = 0.48f * d.h;
    B.foot = 0.07f * d.h;
}

static Uniform s_refUni;

void characters_init() {
    for (int i = 0; i < BT_COUNT; i++) build_body(i);
    s_refUni.c[U_HELMET] = rgb565(20, 20, 24);
    s_refUni.c[U_MASK] = rgb565(20, 20, 24);
    s_refUni.c[U_JERSEY] = rgb565(245, 245, 245);
    s_refUni.c[U_TRIM] = rgb565(16, 16, 18);
    s_refUni.c[U_PANTS] = rgb565(235, 235, 235);
    s_refUni.c[U_SOCKS] = rgb565(16, 16, 18);
    s_refUni.c[U_SHOES] = rgb565(10, 10, 10);
    s_refUni.c[U_SKIN] = rgb565(220, 175, 140);
    s_refUni.c[U_GLOVE] = rgb565(220, 175, 140);
    s_refUni.c[U_NUMBER] = rgb565(16, 16, 18);
}

size_t character_memory_bytes() { return sizeof(s_body) + sizeof(kPlayerParts) + sizeof(kRefParts); }

uint16_t skin_color(int tone) {
    static const uint8_t k[4][3] = {{236, 196, 160}, {198, 146, 104}, {150, 100, 64}, {96, 62, 40}};
    tone &= 3;
    return rgb565(k[tone][0], k[tone][1], k[tone][2]);
}

// ------------------------------------------------------------ skeleton ---
static inline int A(float r) { return ang_from_rad(r); }

static void make_bone(M34& out, const M34& parent, fix tx, fix ty, fix tz, int yaw, int pitch, int roll) {
    M34 local;
    m34_rotation(local, yaw, pitch, roll);
    m34_set_translation(local, tx, ty, tz);
    m34_mul(out, parent, local);
}

static void build_skeleton(const CharacterVisual& v, const BodyFix& B, M34* bones) {
    const Pose& p = v.pose;
    float extL = B.leg * (cosf(p.l_hip_p) * cosf(p.l_hip_r) + cosf(p.l_hip_p - p.l_knee));
    float extR = B.leg * (cosf(p.r_hip_p) * cosf(p.r_hip_r) + cosf(p.r_hip_p - p.r_knee));
    float hipz = (rg_max(extL, extR) + B.foot) * cosf(p.root_pitch) * cosf(p.root_roll) + p.root_z;
    if (hipz < 0.1f) hipz = 0.1f;
    M34 root;
    m34_rotation(root, A(v.facing + p.root_yaw) - ANG_FULL / 4, A(p.root_pitch), A(p.root_roll));
    m34_set_translation(root, f2x(v.x), f2x(v.y), f2x(hipz));
    bones[0] = root;
    make_bone(bones[1], bones[0], 0, 0, 0, A(p.torso_twist), A(-p.torso_lean), A(p.torso_side));
    make_bone(bones[2], bones[1], 0, 0, B.neck_z, A(p.head_yaw), A(-p.head_pitch), 0);
    make_bone(bones[3], bones[1], -B.sh_x, 0, B.sh_z, 0, A(p.l_sh_p), A(p.l_sh_r));
    make_bone(bones[4], bones[3], 0, 0, -B.uarm, 0, A(p.l_el), 0);
    make_bone(bones[5], bones[1], B.sh_x, 0, B.sh_z, 0, A(p.r_sh_p), A(-p.r_sh_r));
    make_bone(bones[6], bones[5], 0, 0, -B.uarm, 0, A(p.r_el), 0);
    make_bone(bones[7], bones[0], -B.hip_x, 0, 0, 0, A(p.l_hip_p), A(p.l_hip_r));
    make_bone(bones[8], bones[7], 0, 0, -B.thigh, 0, A(-p.l_knee), 0);
    make_bone(bones[9], bones[0], B.hip_x, 0, 0, 0, A(p.r_hip_p), A(-p.r_hip_r));
    make_bone(bones[10], bones[9], 0, 0, -B.thigh, 0, A(-p.r_knee), 0);
}

Vec3f character_hand_pos(const CharacterVisual& v) {
    M34 bones[11];
    const BodyFix& B = s_body[v.body];
    build_skeleton(v, B, bones);
    V3 h = m34_apply(bones[6], v3(0, f2x(0.03f), -B.farm_hand + f2x(0.04f)));
    return Vec3f(x2f(h.x), x2f(h.y), x2f(h.z));
}

void draw_character(CharacterVisual& v) {
    v.out_visible = false;
    Vec3f center(v.x, v.y, 0.9f);
    if (!r3d::sphere_visible(center, 1.6f)) {
        v.out_hand_r = Vec3f(v.x, v.y, 1.2f);
        v.out_head_top = Vec3f(v.x, v.y, 2.1f);
        return;
    }
    float d = r3d::cam_distance(center);
    int lod;
    if (r3d::quality >= 2) lod = d < 34 ? 2 : (d < 70 ? 1 : 0);
    else if (r3d::quality == 1) lod = d < 22 ? 2 : (d < 48 ? 1 : 0);
    else lod = d < 16 ? 1 : 0;

    const BodyFix& B = s_body[v.body];
    M34 bones[11], mc[11];
    build_skeleton(v, B, bones);
    for (int i = 0; i < 11; i++) m34_mul(mc[i], r3d::cam->view, bones[i]);

    const Uniform& U = v.body == BT_REF ? s_refUni : *v.uni;
    uint16_t cols[U_COUNT];
    for (int i = 0; i < U_COUNT; i++) cols[i] = U.c[i];
    if (v.body != BT_REF) { cols[U_SKIN] = skin_color(v.skin_tone); }
    if (v.highlight) cols[U_HELMET] = c565_mix(cols[U_HELMET], 0xFFFF, 60);

    for (int i = 0; i < B.nparts; i++) {
        const PartFix& P = B.parts[i];
        if (lod < P.minLod || lod > P.maxLod) continue;
        r3d::box_mc(mc[P.bone], bones[P.bone], P.mn, P.mx, cols[P.slot], P.taper);
    }
    V3 h = m34_apply(bones[6], v3(0, f2x(0.03f), -B.farm_hand + f2x(0.04f)));
    v.out_hand_r = Vec3f(x2f(h.x), x2f(h.y), x2f(h.z));
    V3 t = m34_apply(bones[2], v3(0, 0, f2x(0.34f)));
    v.out_head_top = Vec3f(x2f(t.x), x2f(t.y), x2f(t.z));
    v.out_visible = true;
}

// -------------------------------------------------------------- football ---
static V3 s_ballV[8];
static const uint8_t s_ballT[12][3] = {
    // tip at +y (0), ring 2..7, tip at -y (1). Outward CCW.
    {0, 3, 2}, {0, 4, 3}, {0, 5, 4}, {0, 6, 5}, {0, 7, 6}, {0, 2, 7},
    {1, 2, 3}, {1, 3, 4}, {1, 4, 5}, {1, 5, 6}, {1, 6, 7}, {1, 7, 2},
};
static uint16_t s_ballC[12];
static bool s_ballInit = false;

void draw_football(const Vec3f& p, float yaw, float pitch, float spin) {
    if (!s_ballInit) {
        s_ballV[0] = v3f(0, 0.17f, 0);
        s_ballV[1] = v3f(0, -0.17f, 0);
        for (int i = 0; i < 6; i++) {
            float a = i * RG_PI / 3;
            s_ballV[2 + i] = v3f(cosf(a) * 0.1f, 0, sinf(a) * 0.1f);
        }
        for (int i = 0; i < 12; i++) s_ballC[i] = (i == 1 || i == 7) ? rgb565(235, 235, 225) : rgb565(150, 72, 30);
        s_ballInit = true;
    }
    if (!r3d::sphere_visible(p, 0.3f)) return;
    M34 m;
    m34_rotation(m, A(yaw) - ANG_FULL / 4, A(pitch), A(spin));
    m34_set_translation(m, f2x(p.x), f2x(p.y), f2x(p.z));
    r3d::mesh(m, s_ballV, 8, s_ballT, s_ballC, 12);
}

void draw_flag(const Vec3f& p) {
    float sx, sy, z;
    if (!r3d::project(p, &sx, &sy, &z)) return;
    int s = rg_max(2, (int)(0.35f * r3d::cam->focal / z));
    uint16_t d = (uint16_t)rg_min(65535.0f, 67108864.0f / z / 4096.0f + 4);
    rast::zrect((int)sx - s / 2, (int)sy - s / 2, (int)sx + s / 2 + 1, (int)sy + s / 2 + 1, d, rgb565(255, 220, 0));
}

int body_for_pos(int pos) {
    switch (pos) {
    case P_QB: return BT_QB;
    case P_HB: case P_FB: return BT_RB;
    case P_WR: return BT_WR;
    case P_TE: return BT_TE;
    case P_DE: case P_DT: return BT_DL;
    case P_OLB: case P_MLB: return BT_LB;
    case P_CB: case P_FS: case P_SS: return BT_DB;
    case P_K: case P_P: return BT_K;
    default: return BT_OL;
    }
}
