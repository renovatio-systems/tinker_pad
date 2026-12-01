// Torch: a wall torch on an iron bracket: a licking flame leaping off a pitch-soaked wrap, licks and puffs torn
// off its tips, smoke, embers, a flickering light on the wall.
// Ported from pixelfx/fx/fire/torch.js (Patch, MIT; the flame recipe is adapted from Sprite Fusion's
// open-source fire, MIT, Copyright (c) 2026 Hugo Duprez).
#include <math.h>

#include "px_core.h"
#include "px_fire.h"
#include "pixelfx.h"

#define DUR 2.0f
#define SEED 4
#define BASE (-16)

static const px_col WOOD[6] = {PX_HEX(0x0e080a), PX_HEX(0x24130f), PX_HEX(0x3b2216), PX_HEX(0x5a3520), PX_HEX(0x8a5a34), PX_HEX(0xb9884f)};
static const px_col IRON[5] = {PX_HEX(0x0d0b12), PX_HEX(0x1e1b26), PX_HEX(0x363242), PX_HEX(0x5b5566), PX_HEX(0x8a8396)};
#define HOT px_fire_hot

// the flame: [x, y from the wrap's top, height share, half-width, back row?]
static const float TONGUES[5][5] = {
    {-1.9f, -1, 0.74f, 2.0f, 1}, {2.1f, -1, 0.7f, 2.0f, 1}, {-3.4f, 0.5f, 0.42f, 1.6f, 0},
    {3.6f, 0.5f, 0.46f, 1.6f, 0}, {0, 0, 1, 2.9f, 0},
};

typedef struct { float fl, t; } ctx_t;

// the bracket: a bevelled iron plate on the wall with two rivets
static px_col plate_fn(float x, float y, pp_out *out, void *vc) {
    (void)out;
    const ctx_t *c = vc;
    if (x < -5 || x > 5 || y < -5 || y > 11) return IRON[0];
    int rv = fabsf(x) < 0.6f && (fabsf(y + 3.5f) < 0.6f || fabsf(y - 9.5f) < 0.6f);
    if (rv) return px_mix(IRON[4], HOT[3], 0.35f * c->fl);
    if (y < -4 || x < -4) return px_mix(IRON[3], HOT[4], 0.3f * c->fl);
    if (y > 10 || x > 4) return IRON[1];
    return y < 2 ? IRON[2] : IRON[1];
}

static px_col handle_fn(float x, float y, pp_out *out, void *vc) {
    (void)out; (void)vc;
    float half = 1.3f + px_clamp01((14 - y) / 26) * 0.9f;
    if (fabsf(x) > half + 0.5f || y > 14.5f) return 0;
    if (fabsf(x) > half - 0.5f || y > 13.5f) return WOOD[0];
    float g = px_rand3((int)floorf(y / 3), (int)px_round(x), 9);
    return x < -0.3f ? (g < 0.3f ? WOOD[2] : WOOD[4]) : g < 0.4f ? WOOD[1] : WOOD[2];
}

// the head: rags bound with cord and soaked in pitch, flaring into a cup at the top, charred where it burns
// with embers breathing in the folds
static px_col wrap_fn(float x, float y, pp_out *out, void *vc) {
    const ctx_t *c = vc;
    float v = (y - (BASE - 1.5f)) / 7.5f, half = 4.6f - v * 1.9f;
    if (fabsf(x) > half + 0.5f || y < BASE - 1.5f || y > -9.5f) return 0;
    if (fabsf(x) > half - 0.5f || y > -10.5f) return WOOD[0];
    int cord = ((int)floorf(y - x * 0.6f + 40)) % 3 == 0;
    float h = px_rand3((int)floorf(x), (int)floorf(y), 31);
    if (v < 0.45f) {
        if (h < 0.42f) {
            float g = 0.5f + 0.5f * sinf((c->t / DUR) * PX_PI * 4 + h * 40);
            out->k = 0.3f * g;
            return g > 0.66f ? HOT[2] : g > 0.33f ? HOT[4] : HOT[5];
        }
        return h < 0.75f ? WOOD[0] : WOOD[1];
    }
    if (cord) return IRON[2];
    return x < -1 ? WOOD[3] : x < 1.5f ? WOOD[2] : WOOD[1];
}

static void mid(float fl, void *vc) {
    (void)fl;
    pp_shade(-6, BASE - 2, 6, -9, wrap_fn, vc);
}

static void draw(float t) {
    ctx_t c = {0.74f + 0.16f * px_nl(DUR, t, 7.3f, SEED + 1, 0) + 0.1f * px_nl(DUR, t, 19, SEED + 2, 0), t};
    pp_shade(-5.5f, -5.5f, 5.5f, 11.5f, plate_fn, &c);
    pp_shade(-3, -12, 3, 15, handle_fn, &c);
    pp_rect(-3, -2, 7, 4, IRON[0]);
    pp_rect(-2, -1, 5, 1, px_mix(IRON[4], HOT[3], 0.3f * c.fl));
    pp_rect(-2, 0, 5, 1, IRON[2]);
    px_burn_t o;
    px_burn_defaults(&o);
    o.H = HOT; o.D = DUR; o.S = SEED; o.x = 0; o.y = BASE; o.height = 20; o.lean = 0.12f; o.spread = 4;
    o.puffs = 10; o.licks = 5; o.smoke = 7; o.smokeSize = 2.3f; o.smokeLife0 = 1.3f; o.smokeLife1 = 2.1f;
    o.embers = 7; o.glowR = 48; o.glow = 1.25f; o.wind = 2;
    o.mid = mid; o.mid_ctx = &c;
    px_burn(t, TONGUES, 5, &o);
}

const px_effect_t px_fx_torch = {
    .name = "torch", .kind = "fire", .w = 72, .h = 120, .ox = 36, .oy = 94, .duration = DUR, .loop = 1, .bg = PX_BG_DARK,
    .draw = draw,
};
