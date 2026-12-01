// Brazier: an iron brazier on a tripod, heaped with coals and a big fire that throws sparks up in the draught.
// Ported from pixelfx/fx/fire/brazier.js (Patch, MIT; the flame is adapted from Sprite Fusion's open-source
// fire, MIT, Copyright (c) 2026 Hugo Duprez).
#include <math.h>
#include <stdlib.h>

#include "px_core.h"
#include "px_fire.h"
#include "pixelfx.h"

#define DUR 3.0f
#define SEED 8
#define RIM (-25)
#define RX 15
#define RY 3
#define HOT px_fire_hot

static const px_col IRON[5] = {PX_HEX(0x0b0910), PX_HEX(0x1c1924), PX_HEX(0x302c3a), PX_HEX(0x4c4658), PX_HEX(0x78708a)};
// the fire: [x, y from the rim, height share, half-width, back row?]
static const float TONGUES[11][5] = {
    {-7, -1.5f, 0.5f, 2.0f, 1}, {7.2f, -1.5f, 0.55f, 2.0f, 1}, {-3, -2.5f, 0.84f, 2.2f, 1}, {3.3f, -2.5f, 0.86f, 2.2f, 1},
    {-11.5f, 0.5f, 0.2f, 1.5f, 0}, {11.5f, 0.5f, 0.22f, 1.5f, 0}, {-8.3f, 0, 0.34f, 2.0f, 0}, {8.5f, 0, 0.38f, 2.0f, 0},
    {-4.7f, -0.5f, 0.6f, 2.8f, 0}, {4.9f, -0.5f, 0.64f, 2.8f, 0}, {0, -1, 1, 3.6f, 0},
};

static float g_fl, g_t;
static px_col SPARKS[4], EMB[4];

static px_col ring_back(float d, float a, void *c) {
    (void)c;
    return sinf(a) < 0 && d > 0.7f ? (d > 0.88f ? IRON[0] : px_mix(IRON[3], HOT[4], 0.3f * g_fl)) : 0;
}
static px_col ring_front(float d, float a, void *c) {
    (void)c;
    return sinf(a) > 0 && d > 0.55f ? (d > 0.85f ? IRON[0] : IRON[3]) : 0;
}
static px_col ring_far(float d, float a, void *c) {
    (void)a; (void)c;
    return d > 0.6f ? IRON[2] : 0;
}

static void leg(float x0, float y0, float x1, float y1) {
    pp_line(x0, y0, x1, y1, IRON[0]);
    pp_line(x0 + 1, y0, x1 + 1, y1, IRON[2]);
    pp_line(x0 + 2, y0, x1 + 2, y1, IRON[0]);
}

// the tripod: two legs splayed out and one coming at us, curled feet, a ring holding them together
static void stand(void) {
    pp_ellipse(0, -9, 9, 1.8f, ring_far, 0); // the ring: its far half behind the front leg
    leg(-6, -17, -12, -1);
    leg(4, -17, 10, -1);
    pp_rect(-14, -1, 5, 1, IRON[2]); pp_rect(-15, 0, 6, 1, IRON[0]); pp_px(-15, -1, IRON[3]);
    pp_rect(9, -1, 5, 1, IRON[2]); pp_rect(9, 0, 6, 1, IRON[0]); pp_px(13, -1, IRON[3]);
    pp_rect(-1, -16, 3, 15, IRON[0]);
    pp_rect(0, -16, 1, 15, px_mix(IRON[3], HOT[4], 0.15f * g_fl));
    pp_rect(-2, -1, 5, 1, IRON[2]); pp_rect(-2, 0, 5, 1, IRON[0]);
    pp_ellipse(0, -9, 9, 1.8f, ring_front, 0);
}

// the bowl, front half: a band of rivets under a rim lit by the fire, rounding down to a dark belly
static px_col bowl_fn(float x, float y, pp_out *out, void *c) {
    (void)out; (void)c;
    float v = (y - RIM) / 9, hw = RX * sqrtf(fmaxf(0, 1 - v * v * 0.9f)) - (v > 0.5f ? (v - 0.5f) * 6 : 0);
    if (fabsf(x) > hw + 0.5f || y < RIM) return 0;
    if (fabsf(x) > hw - 0.5f || v > 0.92f) return IRON[0];
    if (y < RIM + 1) return px_mix(IRON[3], HOT[4], 0.5f * g_fl);
    if (y < RIM + 2) return IRON[2];
    if (y < RIM + 3) return ((int)px_round(x)) % 4 == 0 ? px_mix(IRON[4], HOT[4], 0.25f * g_fl) : IRON[0];
    return x < -RX * 0.45f ? IRON[2] : x < RX * 0.25f ? IRON[1] : IRON[0];
}

// coals heaped in the bowl, showing over the rim, breathing in the heat
static px_col coals_fn(float x, float y, pp_out *out, void *c) {
    (void)c;
    // a mound: highest in the middle, standing proud of the rim
    float top = RIM - 1 - 4 * fmaxf(0, 1 - px_sq(x / (RX - 1)));
    if (y < top || y > RIM + 0.5f || fabsf(x) > RX - 0.5f) return 0;
    float lump = px_rand3((int)floorf((x + floorf(y) * 1.5f) / 3), (int)floorf(y / 2), SEED + 20);
    int edge = y < top + 1;
    // the gaps between lumps stay dark; the lumps breathe, hottest deep in the heap
    if (px_rand3((int)floorf(x), (int)floorf(y), SEED + 21) < 0.16f || (edge && lump < 0.3f)) return IRON[0];
    float g = (0.5f + 0.5f * sinf((g_t / DUR) * PX_PI * 4 + lump * 40)) * (edge ? 0.7f : 1);
    out->k = 0.3f * g;
    return g > 0.72f ? HOT[2] : g > 0.5f ? HOT[3] : g > 0.3f ? HOT[4] : g > 0.15f ? HOT[5] : HOT[6];
}

static void mid(float fl, void *c) {
    (void)fl; (void)c;
    pp_shade(-RX, RIM - 6, RX, RIM + 1, coals_fn, 0);
    pp_shade(-RX - 1, RIM - 1, RX + 1, RIM + 9, bowl_fn, 0);
}

// sparks streaming up in the draught: fast streaks that slow, wander and cool to embers high above
typedef struct { float life, x, y, vx, vy, a, w, m; int big; } spark_q;
static void spark_make(px_rng *r, int i, void *vq) {
    (void)i;
    spark_q *q = vq;
    float side = px_range(r, -1, 1);
    q->x = side * 8;
    q->y = RIM - px_range(r, 4, 18);
    q->vx = side * px_range(r, 10, 40);
    q->vy = -px_range(r, 70, 150);
    q->life = px_range(r, 0.7f, 1.7f);
    q->a = px_range(r, 0, 6.3f);
    q->w = px_range(r, 1.8f, 3.2f);
    q->m = px_range(r, 3, 8);
    q->big = px_chance(r, 0.12f);
}
static void spark_draw(const void *vq, float age, int i, void *c) {
    (void)i; (void)c;
    const spark_q *q = vq;
    float d[4];
    px_drift(q->x, q->y, q->vx, q->vy, age, 0, -22, 1.9f, 1.9f, d);
    float k = 1 - age / q->life;
    // they bend and wander as the draught slows them
    float wob = q->m * (sinf(age * q->w + q->a) - sinf(q->a)) * fminf(1, age * 1.5f);
    float wv = q->m * q->w * cosf(age * q->w + q->a) * fminf(1, age * 1.5f);
    if (hypotf(d[2] + wv, d[3]) > 40) px_spark(d[0] + wob, d[1], d[2] + wv, d[3], k, SPARKS);
    else px_ember(d[0] + wob, d[1], k, q->big ? 2 : 1, EMB, age * 40 + q->a);
}

static void draw(float t) {
    g_t = t;
    g_fl = 0.74f + 0.16f * px_nl(DUR, t, 7.3f, SEED + 1, 0) + 0.1f * px_nl(DUR, t, 19, SEED + 2, 0);
    px_col GLOW = px_mix(px_mix(HOT[3], HOT[4], 0.5f), PX_WHITE, 0.25f);
    SPARKS[0] = HOT[1]; SPARKS[1] = HOT[2]; SPARKS[2] = HOT[4]; SPARKS[3] = HOT[5];
    EMB[0] = HOT[1]; EMB[1] = HOT[2]; EMB[2] = HOT[4]; EMB[3] = HOT[6];
    px_floor_light(0, 0.5f, 40, 7, GLOW, 0.32f * g_fl);
    stand();
    // the back of the rim, behind the fire
    pp_ellipse(0, RIM, RX, RY, ring_back, 0);
    px_burn_t o;
    px_burn_defaults(&o);
    o.H = HOT; o.D = DUR; o.S = SEED; o.x = 0; o.y = RIM; o.height = 32; o.lean = 0.1f; o.spread = 7;
    o.puffs = 8; o.licks = 4; o.smoke = 14; o.smokeSize = 3; o.smokeLife0 = 1.6f; o.smokeLife1 = 2.4f;
    o.embers = 10; o.glowR = 58; o.glow = 1.4f; o.wind = 3;
    o.mid = mid;
    px_burn(t, TONGUES, 11, &o);
    px_looped(t, DUR, 60, SEED + 600, sizeof(spark_q), spark_make, spark_draw, 0);
}

const px_effect_t px_fx_brazier = {
    .name = "brazier", .kind = "fire", .w = 112, .h = 148, .ox = 56, .oy = 136, .duration = DUR, .loop = 1, .bg = PX_BG_GROUND,
    .draw = draw,
};
