#include "passing.h"

float pass_hspeed(int thp, int type) {
    switch (type) {
    case PT_BULLET: return 15.0f + thp * 0.14f;
    case PT_LOB: return 11.0f + thp * 0.06f;
    case PT_TOUCH: return 12.5f + thp * 0.085f;
    default: return 12.0f + thp * 0.11f;
    }
}

float pass_max_range(int thp, int type) {
    float r = 28.0f + thp * 0.42f;
    if (type == PT_BULLET) r *= 0.8f;
    if (type == PT_LOB) r *= 1.05f;
    return r;
}

float pass_target_height(int place) {
    if (place == PP_HIGH) return 2.35f;
    if (place == PP_LOW) return 0.55f;
    return 1.3f;
}

float pass_accuracy_attr(const PassContext& c) {
    // short (<12), medium (12-25) and deep (>25) accuracy blend smoothly
    float d = c.dist;
    float a;
    if (d <= 10) a = c.sac;
    else if (d <= 14) a = rg_lerp((float)c.sac, (float)c.mac, (d - 10) / 4.0f);
    else if (d <= 23) a = c.mac;
    else if (d <= 28) a = rg_lerp((float)c.mac, (float)c.dac, (d - 23) / 5.0f);
    else a = c.dac;
    return a;
}

float pass_error_sigma(const PassContext& c) {
    float acc = pass_accuracy_attr(c) / 100.0f;
    // deep balls get much harder to place past ~15 yards
    float s = (0.25f + c.dist * 0.03f + rg_max(0.0f, c.dist - 15.0f) * 0.035f) * (1.75f - acc * 1.4f);
    s *= 1.0f + c.pressure * (1.3f - c.pmo / 100.0f);
    if (c.qb_speed > 1.0f) s *= 1.0f + (c.qb_speed / 8.0f) * (1.25f - c.tor / 100.0f);
    s *= 1.0f + (1.0f - rg_clamp(c.stamina, 0.0f, 1.0f)) * 0.6f;
    if (c.type == PT_BULLET) s *= 1.15f;
    else if (c.type == PT_TOUCH) s *= 0.95f;
    else if (c.type == PT_LOB) s *= 1.05f;
    if (c.place == PP_HIGH || c.place == PP_LOW) s *= 1.06f;
    if (!c.set_feet) s *= 1.3f;
    s *= c.difficulty_scale > 0 ? c.difficulty_scale : 1.0f;
    return s;
}

Vec3f pass_error(const PassContext& c, Rng& rng) {
    float s = pass_error_sigma(c);
    // rng.gauss() has a standard deviation of 0.5
    return Vec3f(rng.gauss() * 2.0f * s * 1.2f, rng.gauss() * 2.0f * s, rng.gauss() * 2.0f * s * 0.3f);
}

Vec3f pass_place_offset(int place, float dist) {
    float lead = rg_clamp(dist * 0.06f, 0.6f, 2.0f);
    switch (place) {
    case PP_LEAD_OUT: return Vec3f(0.3f, -lead, 0);      // cross sign resolved by caller (towards sideline)
    case PP_LEAD_IN: return Vec3f(0.3f, lead, 0);
    case PP_LEAD_DEEP: return Vec3f(lead * 1.3f, 0, 0.2f);
    case PP_BACK_SHOULDER: return Vec3f(-lead * 0.9f, 0, 0);
    default: return Vec3f(0, 0, 0);
    }
}

float catch_reach(const CatchContext& c) {
    float r = 0.75f + c.jmp * 0.004f;
    if (c.type == CT_AGGRESSIVE) r += 0.2f;
    if (c.type == CT_DIVE) r += 1.1f;
    // balls far above the hands need a jump; very low balls need to bend
    float top = 2.2f + c.jmp * 0.009f + (c.type == CT_AGGRESSIVE ? 0.25f : 0.0f);
    if (c.ball_z > top) r -= (c.ball_z - top) * 1.5f;
    if (c.ball_z < 0.35f && c.type != CT_DIVE) r -= (0.35f - c.ball_z) * 2.0f;
    return r;
}

float catch_probability(const CatchContext& c) {
    float reach = catch_reach(c);
    if (reach <= 0 || c.ball_err > reach) return 0.0f;
    float p = 0.72f + c.cth * 0.0028f;
    float e = c.ball_err / reach;
    p *= 1.0f - 0.45f * e * e;
    // contested catch
    if (c.def_dist < 1.7f) {
        float contest = (1.7f - c.def_dist) / 1.7f;
        int skill = c.cit;
        if (c.type == CT_AGGRESSIVE) skill = rg_max(c.cit, c.spc);
        float red = (0.62f - skill * 0.0038f) * (0.6f + c.def_skill * 0.006f);
        if (c.type == CT_POSSESSION) red *= 0.85f;
        if (c.type == CT_AGGRESSIVE) red *= 0.72f;
        if (c.type == CT_RAC) red *= 1.25f;
        p *= 1.0f - contest * rg_clamp(red, 0.05f, 0.9f);
    }
    switch (c.type) {
    case CT_POSSESSION: p += 0.05f; break;
    case CT_AGGRESSIVE: p -= 0.02f; break;
    case CT_RAC: p -= 0.04f; break;
    case CT_DIVE: p = p * 0.62f + c.spc * 0.002f; break;
    default: break;
    }
    if (c.sideline) p *= 0.55f + c.spc * 0.0045f;
    if (c.ball_speed > 24.0f) p -= (c.ball_speed - 24.0f) * 0.01f * (1.0f - c.cth / 100.0f) * 3.0f;
    if (c.big_hit) p *= 0.72f;
    p *= 0.92f + 0.08f * rg_clamp(c.stamina, 0.0f, 1.0f);
    return rg_clamp(p, 0.02f, 0.985f);
}

int auto_catch_type(float ball_z, float ball_err, float def_dist, bool open_field) {
    if (ball_err > 1.0f || ball_z < 0.45f) return CT_DIVE;
    if (ball_z > 2.4f || def_dist < 0.8f) return def_dist < 0.8f ? CT_POSSESSION : CT_AGGRESSIVE;
    if (open_field) return CT_RAC;
    return CT_POSSESSION;
}

float interception_probability(const DefBallContext& d) {
    float reach = 0.8f + d.jmp * 0.004f + (d.user_play_ball ? 0.25f : 0.0f);
    if (d.dist_to_ball > reach) return 0.0f;
    float p = 0.08f + d.cth * 0.0035f;
    p *= 0.55f + d.cov * 0.0045f;
    p *= 0.3f + 0.7f * rg_clamp(d.position, 0.0f, 1.0f);
    p *= 1.0f - 0.5f * (d.dist_to_ball / reach);
    p *= 0.8f + d.awr * 0.003f;
    if (d.user_play_ball) p *= 1.35f;
    if (d.user_swat) p *= 0.25f;
    p *= 0.6f;   // most balls a defender gets a hand on are knocked down, not caught
    return rg_clamp(p, 0.0f, 0.6f);
}

float deflection_probability(const DefBallContext& d) {
    float reach = 0.9f + d.jmp * 0.005f + (d.user_swat ? 0.3f : 0.0f);
    if (d.dist_to_ball > reach) return 0.0f;
    float p = 0.2f + d.cov * 0.004f;
    p *= 0.35f + 0.65f * rg_clamp(d.position, 0.0f, 1.0f);
    p *= 1.0f - 0.55f * (d.dist_to_ball / reach);
    if (d.user_swat) p *= 1.4f;
    if (d.user_play_ball) p *= 0.85f;
    return rg_clamp(p, 0.0f, 0.75f);
}
