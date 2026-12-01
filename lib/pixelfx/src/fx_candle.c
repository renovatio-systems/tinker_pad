// Candle: a wax candle in a brass dish: a calm flame with a blue root that sways and stretches, a halo of light,
// motes drifting in it, a bead of wax running down a drip.
// Ported from pixelfx/fx/fire/candle.js (Patch, MIT; the flame is adapted from Sprite Fusion's open-source fire,
// MIT, Copyright (c) 2026 Hugo Duprez).
#include <math.h>
#include <stdlib.h>

#include "px_core.h"
#include "px_fire.h"
#include "pixelfx.h"

#define DUR 4.0f
#define SEED 2
#define TOP (-16)
#define WICK (TOP - 3)
#define HOT px_fire_hot

static const px_col ROOT[3] = {PX_HEX(0x1b2a8a), PX_HEX(0x3a62e0), PX_HEX(0x7fb4ff)};
static const px_col WAX[6] = {PX_HEX(0x2e201e), PX_HEX(0x5e4436), PX_HEX(0x8e6e58), PX_HEX(0xb8957a), PX_HEX(0xd8b896), PX_HEX(0xf0dcc0)};
static const px_col BRASS[5] = {PX_HEX(0x2a1a10), PX_HEX(0x6a4a1e), PX_HEX(0xb4862e), PX_HEX(0xe8c060), PX_HEX(0xfff0b0)};
// a calm flame: an orange rim round gold, yellow, a pale heart and a small white core low down
static const px_layer CALM[5] = {{1, 1, 5}, {0.8f, 0.88f, 3}, {0.6f, 0.72f, 2}, {0.38f, 0.52f, 1}, {0.18f, 0.3f, 0}};
// the bead runs down this drip, from the rim to its bulb
#define DRIP_X 4
#define DRIP_Y0 (TOP + 2)
#define DRIP_Y1 (-7)

static float g_t, g_fl, g_sway, g_h, g_cy;

static px_col dish_fn(float d, float a, void *c) {
    (void)c;
    return d > 0.82f ? BRASS[0] : sinf(a) < -0.2f ? (d > 0.6f ? px_mix(BRASS[3], HOT[3], 0.3f * g_fl) : BRASS[2]) : d > 0.55f ? BRASS[1] : BRASS[2];
}

// the candle: a wax pillar with a dark outline, a highlight band on the lit side, a shadow side, a pool of
// melted wax lit by the flame, a long glossy drip down the right ending in a bulb and a short one on the left
static void candle(void) {
    const float fl = g_fl;
    const int L = TOP;
    const px_col *X = WAX;
    px_col cols[9] = {X[1], X[4], X[5], X[4], X[4], X[3], X[3], X[2], X[0]};
    for (int i = 0; i < 9; i++) {
        int x = i - 4;
        pp_rect(x, L + 1, 1, -L - 2, cols[i]);
        if (i == 2) pp_rect(x, -8, 1, 7, X[4]);
    }
    pp_rect(-3, -1, 7, 1, X[2]);
    pp_px(-4, -1, X[0]);
    pp_px(4, -1, X[0]);
    // the rim and the pool of melted wax round the wick, lit by the flame
    pp_rect(-3, L, 7, 1, px_mix(X[5], HOT[2], 0.25f * fl));
    pp_px(-4, L, X[1]);
    pp_px(4, L, X[1]);
    pp_rect(-2, L + 1, 5, 1, px_mix(X[5], HOT[1], 0.5f * fl));
    pp_rect(-1, L + 1, 3, 1, px_mix(X[4], HOT[2], 0.45f * fl));
    // the long drip: a lighter, glossy run down the right that bulges past the side into a bulb
    const int y1 = DRIP_Y1;
    pp_rect(3, L + 1, 1, y1 - L - 1, X[4]);
    pp_rect(4, L + 2, 1, y1 - L - 2, X[3]);
    pp_px(5, L + 3, X[0]);
    pp_rect(5, L + 4, 1, y1 - L - 4, X[0]);
    pp_rect(3, y1, 2, 2, X[4]);
    pp_px(5, y1, X[3]);
    pp_px(5, y1 + 1, X[2]);
    pp_px(6, y1, X[0]);
    pp_px(6, y1 + 1, X[0]);
    pp_rect(3, y1 + 2, 3, 1, X[0]);
    pp_px(3, L + 2, X[5]);
    // the short drip on the left
    pp_rect(-4, L + 1, 1, 4, X[4]);
    pp_px(-5, L + 3, X[1]);
    pp_px(-5, L + 4, X[1]);
    pp_px(-4, L + 5, X[3]);
}

typedef struct { float life, vx, vy, s; } smoke_q;
static void smoke_make(px_rng *r, int i, void *vq) {
    (void)i;
    smoke_q *q = vq;
    q->vx = px_range(r, -1.5f, 1.5f);
    q->vy = -px_range(r, 8, 12);
    q->life = px_range(r, 1.4f, 2.2f);
    q->s = px_range(r, 0.8f, 1.2f);
}
static void smoke_draw(const void *vq, float age, int i, void *c) {
    (void)i; (void)c;
    const smoke_q *q = vq;
    float d[4];
    px_drift(g_sway, WICK - g_h, q->vx, q->vy, age, 1, -6, 1, 0.8f, d);
    px_smoke_puff(d[0] + px_nl(DUR, g_t - age, 0.6f, SEED + 60, 0) * (1 + age * 2), d[1], 1 - age / q->life, q->s, 0, 0, 0.6f);
}

typedef struct { float life, x, y, vx, vy, ph; } mote_q;
static void mote_make(px_rng *r, int i, void *vq) {
    (void)i;
    mote_q *q = vq;
    q->x = px_range(r, -20, 20);
    q->y = px_range(r, -44, -8);
    q->vx = px_range(r, -3, 3);
    q->vy = px_range(r, -4, 2);
    q->life = px_range(r, 2.5f, 4);
    q->ph = px_range(r, 0, 6.3f);
}
static void mote_draw(const void *vq, float age, int i, void *c) {
    (void)i; (void)c;
    const mote_q *q = vq;
    float x = q->x + q->vx * age + sinf(age * 1.3f + q->ph) * 2, y = q->y + q->vy * age, d = hypotf(x, y - g_cy);
    float k = fminf(fminf(1, age * 2), (q->life - age) * 2) * px_clamp01(1.2f - d / 26);
    if (k > 0.15f) {
        pp_dot(x, y, k > 0.6f ? HOT[1] : HOT[3], k);
        pp_glow(x, y, 3, HOT[2], 0.2f * k);
    }
}

static void draw(float t) {
    const float S_ = SEED;
    (void)S_;
    g_t = t;
    px_N N = {DUR, t, 0.35f}; // calm: everything moves slowly
    g_fl = 0.86f + 0.08f * px_nl(DUR, t, 2, SEED + 1, 0) + 0.06f * px_nl(DUR, t, 7, SEED + 2, 0);
    float stretch = fmaxf(0, px_nl(DUR, t, 0.75f, SEED + 3, 0) - 0.3f) * 0.6f;
    g_h = 12 * (1 + stretch) * (0.94f + 0.06f * g_fl);
    g_sway = px_nl(DUR, t, 0.5f, SEED + 4, 0) * 1.6f + px_nl(DUR, t, 1.5f, SEED + 5, 0) * 0.5f;
    px_col GLOW = px_mix(px_mix(HOT[3], HOT[4], 0.5f), PX_WHITE, 0.3f);
    g_cy = WICK - g_h * 0.4f;
    const float fl = g_fl, sway = g_sway, h = g_h;

    // a pool of warm light on the floor and the halo behind the flame
    px_floor_light(0, 1, 26, 5, GLOW, 0.3f * fl);
    pp_glow(sway * 0.3f, g_cy, 38 * fl, GLOW, 0.42f * fl);
    pp_glow_ring(sway * 0.3f, g_cy, 10, 4, HOT[2], 0.12f * fl);
    pp_ellipse(0, 1, 10, 2.6f, dish_fn, 0);
    pp_rect(-8, 2, 17, 1, BRASS[1]);
    pp_rect(-7, 3, 15, 1, BRASS[0]);
    candle();
    // the bead of wax: it swells at the rim, runs down the drip and sets into its bulb
    float run = fmodf(t, DUR) / DUR, swell = px_smooth(0, 0.3f, run), slide = px_smooth(0.3f, 0.85f, run), set = px_smooth(0.85f, 1, run);
    if (set < 1 && swell > 0.15f) {
        float by = px_round(DRIP_Y0 + (DRIP_Y1 - DRIP_Y0) * slide);
        pp_px(DRIP_X, by, px_mix(WAX[5], HOT[1], 0.4f * fl));
        if (swell > 0.6f && set < 0.5f) { pp_px(DRIP_X + 1, by, WAX[4]); pp_px(DRIP_X + 1, by + 1, WAX[2]); }
    }
    // the wick, glowing at its tip
    pp_line(0, TOP, 0, WICK + 1, WAX[0]);
    pp_px(0, WICK + 1, HOT[4]);
    // the flame and its blue root
    px_flame_tongue(0, WICK + 1, h, 2.6f, sway, &N, SEED * 31, HOT, CALM, 5, 0.25f, 0.6f);
    for (int dx = -2; dx <= 2; dx++) {
        float a = 1 - abs(dx) * 0.2f;
        pp_dot(dx, WICK + 1, abs(dx) == 2 ? ROOT[0] : ROOT[1], a);
        if (abs(dx) <= 1) pp_dot(dx, WICK + 2, ROOT[0], 0.7f);
    }
    pp_px(0, WICK, ROOT[2]);
    // a thread of smoke now and then off the tip
    px_looped(t, DUR, 6, SEED + 300, sizeof(smoke_q), smoke_make, smoke_draw, 0);
    // motes drifting in the candlelight, catching it as they pass close
    px_looped(t, DUR, 10, SEED + 400, sizeof(mote_q), mote_make, mote_draw, 0);
    // the hot core of the light
    pp_glow(sway * 0.5f, WICK - h * 0.3f, 10, HOT[1], 0.35f * fl);
}

const px_effect_t px_fx_candle = {
    .name = "candle", .kind = "fire", .w = 56, .h = 76, .ox = 28, .oy = 64, .duration = DUR, .loop = 1, .bg = PX_BG_GROUND,
    .draw = draw,
};
