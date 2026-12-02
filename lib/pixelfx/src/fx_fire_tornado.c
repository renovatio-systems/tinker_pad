// Fire tornado: a whirling column of fire: a narrow foot flaring at the top, spiral bands turning up it,
// a ring of flame at its foot, embers orbiting, smoke spiralling off the top.
// Ported from pixelfx/fx/fire/fire-tornado.js (Patch, MIT; the flame recipe is adapted from Sprite Fusion's
// open-source fire, MIT, Copyright (c) 2026 Hugo Duprez).
#include <math.h>
#include <stdlib.h>

#include "px_core.h"
#include "px_fire.h"
#include "pixelfx.h"

#define DUR 2.0f
#define SEED 4
#define HT 80.0f
#define SPIN 3 // turns of the surface a loop
#define HOT px_fire_hot

static const px_col SMOKE1 = PX_HEX(0x5b5566);
static float g_t;
static px_N g_N;
static px_col SMOKE, EMB[4];

// the funnel: narrow at the foot, flaring at the top, its spine snaking as it turns
static float cx_at(float v, float tt) { return 3.2f * sinf(v * 4.2f - (tt / DUR) * PX_TAU * 2) * v + 2 * sinf((tt / DUR) * PX_TAU) * v; }
static float rad(float v) { return 3.5f + 15 * powf(v, 1.35f); }
static float spin(float v, float tt) { return (tt / DUR) * PX_TAU * SPIN + v * 5.5f; } // the surface turns, twisted up the column

// embers orbiting: behind the column first, in front after it
typedef struct { float x, y, z, k, vx, vy; } orbit_t;
static orbit_t orbit[40];
static int norbit;
typedef struct { float life, v0, rise, a, w, out; int big; } orb_q;
static void orb_make(px_rng *r, int i, void *vq) {
    (void)i;
    orb_q *q = vq;
    q->v0 = px_range(r, 0.02f, 0.7f);
    q->rise = px_range(r, 0.12f, 0.3f);
    q->a = px_range(r, 0, PX_TAU);
    q->w = px_range(r, 4, 7);
    q->out = px_range(r, 4, 12);
    q->life = px_range(r, 1.2f, 2.4f);
    q->big = px_chance(r, 0.2f);
}
static void orb_draw(const void *vq, float age, int i, void *c) {
    (void)i; (void)c;
    const orb_q *q = vq;
    float v = q->v0 + q->rise * age, vm = fminf(1, v), R = rad(vm) + q->out + age * 4, a = q->a + q->w * age, k = 1 - age / q->life;
    if (norbit < 40) {
        orbit_t *o = &orbit[norbit++];
        o->x = cx_at(vm, g_t) + cosf(a) * R;
        o->y = -v * HT + sinf(a) * R * 0.28f;
        o->z = sinf(a);
        o->k = k;
        o->vx = -sinf(a) * R * q->w;
        o->vy = cosf(a) * R * q->w * 0.28f;
    }
}
typedef struct { px_col c, other; int front; } ec_t;
static px_col ember_line(float u, void *vc) { const ec_t *e = vc; return u > 0.6f ? e->c : e->other; }
static void embers(int front) {
    for (int i = 0; i < norbit; i++) {
        const orbit_t *e = &orbit[i];
        if ((e->z >= 0) != (front != 0) || e->k <= 0) continue;
        float sp = hypotf(e->vx, e->vy);
        if (sp == 0) sp = 1;
        float L = fminf(5, 1 + sp * 0.025f);
        px_col c = e->k > 0.6f ? EMB[0] : e->k > 0.3f ? EMB[1] : EMB[2];
        ec_t ec = {c, front ? EMB[3] : HOT[7], front};
        pp_line_fn(e->x - (e->vx / sp) * L, e->y - (e->vy / sp) * L, e->x, e->y, ember_line, &ec);
        if (front) pp_glow(e->x, e->y, 4, c, 0.4f * e->k);
        else pp_glow(e->x, e->y, 3, c, 0.15f * e->k);
    }
}

// the ring of flame whirling at the foot: tongues round an ellipse, the far half dimmer
static void ring(int front) {
    for (int i = 0; i < 12; i++) {
        float a = (i / 12.0f) * PX_TAU + (g_t / DUR) * PX_TAU * 2, z = sinf(a);
        if ((z >= 0) != (front != 0)) continue;
        int n = (SEED * 3 + i) * 19;
        float R = 12 + 2 * px_N_at(&g_N, 2, n, 0), x = cosf(a) * R, y = z * R * 0.25f;
        float h = (5 + 5 * (0.5f + 0.5f * px_N_at(&g_N, 5, n + 1, 0))) * (front ? 1 : 0.8f);
        px_flame_tongue(x, y, h, 1.6f, -cosf(a + PX_PI / 2) * 3, &g_N, n, HOT, front ? PX_LAYERS : PX_BACK_LAYERS, 4, 0.5f, 1.1f);
    }
}

typedef struct { float life, a, s, vy; } smoke_q;
static void smoke_make(px_rng *r, int i, void *vq) {
    (void)i;
    smoke_q *q = vq;
    q->a = px_range(r, 0, PX_TAU);
    q->life = px_range(r, 1.2f, 2);
    q->s = px_range(r, 2.5f, 4);
    q->vy = -px_range(r, 12, 22);
}
static void smoke_draw(const void *vq, float age, int i, void *c) {
    (void)i; (void)c;
    const smoke_q *q = vq;
    float R = rad(1) * (0.8f + age * 0.5f), a = q->a + age * 3;
    float x = cx_at(1, g_t - age) + cosf(a) * R, y = -HT - 2 + q->vy * age + sinf(a) * R * 0.25f;
    px_smoke_puff(x, y, 1 - age / q->life, q->s, SMOKE, 0, 1);
}

typedef struct { float life, v, side, sp, s, f; } fling_q;
static void fling_make(px_rng *r, int i, void *vq) {
    (void)i;
    fling_q *q = vq;
    q->v = px_range(r, 0.05f, 0.95f);
    q->side = px_sign(r);
    q->sp = px_range(r, 20, 50);
    q->life = px_range(r, 0.25f, 0.5f);
    q->s = px_range(r, 1.4f, 2.8f);
    q->f = px_next(r);
}
static void fling_draw(const void *vq, float age, int i, void *c) {
    (void)i; (void)c;
    const fling_q *q = vq;
    float tb = g_t - age, x0 = cx_at(q->v, tb) + q->side * rad(q->v), y0 = -q->v * HT, d[4];
    px_drift(x0, y0, q->side * q->sp, -q->sp * 0.6f, age, 0, -60, 3, 3, d);
    px_fire_puff(d[0], d[1], 1 - age / q->life, q->s, q->f, HOT, 0.1f, -q->side * 0.6f, -0.8f);
}

static void draw(float t) {
    g_t = t;
    g_N.D = DUR; g_N.t = t; g_N.k = 1;
    const px_N *N = &g_N;
    const float ph = t / DUR;
    px_col GLOW = px_mix(px_mix(HOT[3], HOT[4], 0.5f), PX_WHITE, 0.25f);
    SMOKE = px_mix(SMOKE1, HOT[6], 0.25f);
    EMB[0] = HOT[1]; EMB[1] = HOT[2]; EMB[2] = HOT[4]; EMB[3] = HOT[6];

    norbit = 0;
    px_looped(t, DUR, 30, SEED + 500, sizeof(orb_q), orb_make, orb_draw, 0);
    // smoke spiralling off the top
    px_looped(t, DUR, 20, SEED + 300, sizeof(smoke_q), smoke_make, smoke_draw, 0);
    px_floor_light(0, 0.5f, 40, 8, GLOW, 0.4f);
    embers(0);
    ring(0);

    // the column: each pixel's place round the funnel picks its heat; spiral bands turn up it; licks at its edges
    float fl = 0.85f + 0.15f * px_N_at(N, 7, SEED + 1, 0);
    for (int y = 0; y >= (int)ceilf(-HT * 1.2f); y--) {
        float v = -y / HT, vv = fminf(1, v), c = cx_at(vv, t), r = rad(vv) * (1 + 0.08f * px_N_at(N, 3, SEED + 2, y * 0.1f)), sp = spin(v, t);
        // near the top the funnel comes apart into spiral strands of flame climbing past its rim
        float cut = px_clamp01((v - 0.72f) / 0.42f);
        float lickL = 0.3f * fmaxf(0, px_pnoise(-y * 0.22f + ph * 18, 18, SEED + 3)), lickR = 0.3f * fmaxf(0, px_pnoise(-y * 0.22f + ph * 18 + 9, 18, SEED + 4));
        for (int x = (int)floorf(c - r * 1.35f); x <= (int)ceilf(c + r * 1.35f); x++) {
            float dx = (x + 0.5f - c) / r, edge = 1 + (dx < 0 ? lickL : lickR);
            if (fabsf(dx) > edge) continue;
            float th = asinf(px_clamp(dx, -1, 1)), depth = cosf(th), tear = 0.18f * px_pnoise(y * 0.45f + dx * 2 - ph * 30, 30, SEED + 6);
            float band = 0.5f + 0.5f * sinf((th + sp + tear) * 3), streak = band * band * band;
            if (cut > 0 && band < 0.35f + cut * 0.6f + 0.1f * px_pnoise(x * 0.7f + ph * 20, 20, SEED + 5)) continue;
            // a darker body with thin bright streaks spiralling up it, hottest where it faces us, cooling up the column
            float heat = 0.22f + 0.36f * depth + 0.5f * streak - 0.22f * vv + 0.1f * (1 - vv) - 0.25f * cut;
            if (fabsf(dx) > 1) heat = 0.3f - (fabsf(dx) - 1) * 1.5f;
            heat *= fl;
            px_col col = heat > 0.95f ? HOT[0] : heat > 0.82f ? HOT[1] : heat > 0.7f ? HOT[2] : heat > 0.58f ? HOT[3] : heat > 0.46f ? HOT[4] : heat > 0.34f ? HOT[5] : heat > 0.2f ? HOT[6] : HOT[7];
            pp_px((float)x, (float)y, col);
        }
        if (y % 10 == 0 && v <= 1) pp_glow(c, (float)y, r * 2 + 8, GLOW, 0.22f * fl);
    }

    // flame flung off the spinning sides, cooling as it flies, some into smoke
    px_looped(t, DUR, 70, SEED + 200, sizeof(fling_q), fling_make, fling_draw, 0);
    ring(1);
    embers(1);
    // light: the column's own glow and a wash round it
    pp_glow(0, -HT * 0.5f, 80, GLOW, 0.28f * fl);
    pp_glow(0, -6, 18, HOT[2], 0.3f * fl);
}

const px_effect_t px_fx_fire_tornado = {
    .name = "fire tornado", .kind = "fire", .w = 120, .h = 152, .ox = 60, .oy = 136, .duration = DUR, .loop = 1, .bg = PX_BG_GROUND,
    .draw = draw,
};
