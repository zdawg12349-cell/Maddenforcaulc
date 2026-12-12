#include "tackling.h"
#include "../entities/player.h"

float body_mass(int bt) {
    switch (bt) {
    case BT_QB: return 1.0f;
    case BT_RB: return 0.98f;
    case BT_WR: return 0.86f;
    case BT_TE: return 1.12f;
    case BT_OL: return 1.4f;
    case BT_DL: return 1.32f;
    case BT_LB: return 1.08f;
    case BT_DB: return 0.88f;
    case BT_K: return 0.85f;
    default: return 1.0f;
    }
}

static float momentum_adv(const TackleContext& c) {
    float pt = c.mass_t * (1.0f + c.speed_t) * (0.7f + c.str_t * 0.004f);
    float pc = c.mass_c * (1.0f + c.speed_c) * (0.7f + c.str_c * 0.004f);
    return (pt - pc) / (pt + pc + 0.01f);
}

float tackle_probability(const TackleContext& c) {
    float carrier_skill = c.bal * 0.6f + c.str_c * 0.2f + c.elu * 0.2f;
    float p = 0.79f + 0.0075f * (c.tak - carrier_skill);
    p += momentum_adv(c) * 0.22f;
    p += c.angle * 0.06f;
    p += rg_min(c.helpers, 3) * 0.13f;
    p += (c.awr_t - 70) * 0.002f;
    if (c.type == TT_WRAP) p += 0.04f;
    if (c.type == TT_HIT) p -= 0.08f;
    if (c.type == TT_DIVE) p -= 0.14f;
    p -= (1.0f - rg_clamp(c.stamina_t, 0.0f, 1.0f)) * 0.10f;
    p += (1.0f - rg_clamp(c.stamina_c, 0.0f, 1.0f)) * 0.10f;
    float t = rg_clamp(c.move_timing, 0.0f, 1.0f);
    switch (c.move) {
    case MV_JUKE:
        if (c.angle < 0.6f) p -= (c.juk / 100.0f) * (c.agi / 100.0f) * t * 0.62f;
        break;
    case MV_SPIN:
        p -= (c.spn / 100.0f) * t * 0.5f;
        if (c.angle > 0.5f) p += 0.05f;
        break;
    case MV_STIFF:
        // best against tacklers arriving from the side
        p -= ((c.trk * 0.5f + c.str_c * 0.5f) - c.str_t * 0.6f) * 0.006f * t * (0.6f + 0.4f * (1.0f - fabsf(c.angle - 0.5f) * 2.0f));
        break;
    case MV_TRUCK:
        if (c.angle < 0.4f) p -= ((c.trk - c.tak * 0.5f - c.str_t * 0.3f) * 0.008f + momentum_adv(c) * -0.25f) * t;
        else p += 0.05f;
        break;
    case MV_HURDLE:
        if (c.type == TT_DIVE) p -= 0.45f * t;
        else p += 0.25f;   // hurdling into a standing tackler is a bad idea
        break;
    case MV_PROTECT: p += 0.08f; break;
    case MV_DIVE: p += 0.3f; break;
    default: break;
    }
    p += c.difficulty_bias;
    return rg_clamp(p, 0.05f, 0.98f);
}

float fumble_probability(const TackleContext& c) {
    float f = 0.0085f * (1.55f - c.car / 100.0f);
    f *= 0.6f + c.pow * 0.006f;
    if (c.type == TT_HIT) f *= 3.0f;
    if (c.type == TT_DIVE) f *= 0.6f;
    if (c.helpers > 0) f *= 1.35f;
    if (c.move == MV_PROTECT) f *= 0.3f;
    if (c.move == MV_TRUCK || c.move == MV_SPIN) f *= 1.4f;
    f *= 0.7f + 0.6f * (1.0f - rg_clamp(c.stamina_c, 0.0f, 1.0f)) + 0.3f;
    return rg_clamp(f, 0.0f, 0.25f);
}

TackleResult resolve_tackle(const TackleContext& c, Rng& rng) {
    TackleResult r;
    memset(&r, 0, sizeof r);
    float p = tackle_probability(c);
    r.tackled = rng.unit() < p;
    float adv = momentum_adv(c);
    if (r.tackled) {
        r.fumble = rng.unit() < fumble_probability(c);
        r.big_hit = c.type == TT_HIT && adv > -0.05f && c.speed_t > 4.0f;
        // forward progress: a carrier with the momentum edge falls forward
        float fp = (-adv) * 2.4f + c.speed_c * 0.12f - (c.helpers > 0 ? 0.4f : 0.0f);
        if (r.big_hit) fp -= 0.8f;
        if (c.move == MV_DIVE) fp += 1.2f;
        r.forward_progress = rg_clamp(fp + rng.frange(-0.3f, 0.3f), -1.5f, 2.5f);
    } else {
        r.tackler_falls = c.type != TT_WRAP || rng.chance(0.3f) || c.move == MV_TRUCK;
        float stumble = 0.45f - c.bal * 0.004f + (c.type == TT_HIT ? 0.2f : 0.0f) - (c.move == MV_SPIN ? 0.05f : 0.0f);
        r.carrier_stumbles = rng.unit() < rg_clamp(stumble, 0.03f, 0.6f);
    }
    return r;
}
