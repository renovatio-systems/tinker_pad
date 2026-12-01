// Campfire: crossed logs on a bed of coals and a lively fire: tongues that lick and leap, popping sparks,
// embers drifting up, smoke curling off, a warm pool of light.
// Ported from pixelfx/fx/fire/campfire.js (Patch, MIT; the flame recipe is adapted from Sprite Fusion's
// open-source fire, MIT, Copyright (c) 2026 Hugo Duprez).
#include <math.h>
#include <stdlib.h>

#include "px_core.h"
#include "px_fire.h"
#include "pixelfx.h"

#define DUR 3.0f
#define SEED 3
#define HC 22.0f
#define HOT px_fire_hot
#define NT 11

static const px_col WOOD[6] = {PX_HEX(0x0e080a), PX_HEX(0x24130f), PX_HEX(0x3b2216), PX_HEX(0x5a3520), PX_HEX(0x8a5a34), PX_HEX(0xb9884f)};
static const px_col ASH[3] = {PX_HEX(0x2a2530), PX_HEX(0x4a4350), PX_HEX(0x6b6270)};
static const px_col SMOKE1 = PX_HEX(0x5b5566);

// the logs, near end first: they cross in an X over the coals, their near ends showing the cut grain and their
// far ends poking out past the flames
static const float LOGS[2][5] = {{-19, 2, 15, -12, 3.4f}, {19, 2, -15, -12, 3.4f}};
#define CROSS 0.56f

// the fire: [x, base, height (share of height), half-width, back row?]
static const float TONGUES[NT][5] = {
    {-7.5f, -7, 0.42f, 1.8f, 1}, {7.5f, -7, 0.46f, 1.8f, 1}, {-3, -9, 0.78f, 2.0f, 1}, {3.2f, -9, 0.82f, 2.0f, 1},
    {-12, -3, 0.14f, 1.3f, 0}, {12.5f, -3, 0.16f, 1.3f, 0}, {-9.5f, -4.5f, 0.3f, 1.9f, 0}, {9.5f, -4.5f, 0.34f, 1.9f, 0},
    {-5, -6, 0.6f, 2.6f, 0}, {5.2f, -6, 0.66f, 2.6f, 0}, {0, -7, 1, 3.4f, 0},
};

typedef struct { float dx, y, h, w; int back; float env; int n; } tongue_t;
static tongue_t T[NT];
static float g_t, g_fl;
static px_N g_N;
static px_col SMOKE, SPARKS[4], EMB[4];

static float fla(float tt) { return 0.74f + 0.16f * px_nl(DUR, tt, 7.3f, SEED + 1, 0) + 0.1f * px_nl(DUR, tt, 19, SEED + 2, 0); }
static float lean(float tt) { return px_nl(DUR, tt, 0.67f, SEED + 90, 0) * 0.12f; }
static float height_at(int i, float tt) {
    float h = T[i].h, leap = fmaxf(0, px_nl(DUR, tt, 2.6f, T[i].n + 70, 0) - 0.55f) * 1.4f;
    return (h + 0.25f * h * px_nl(DUR, tt, 3.3f, T[i].n, 0) + h * leap) * (0.9f + 0.1f * fla(tt));
}
static float sweep_at(int i, float tt, float h) {
    return px_nl(DUR, tt, 2.2f, T[i].n + 40, 0) * (1 + h * 0.08f) + lean(tt) * h * 0.9f - px_clamp(T[i].dx * 0.3f, -2.5f, 2.5f);
}
static void tip_at(int i, float tt, float *x, float *y) {
    float h = height_at(i, tt);
    *x = T[i].dx + sweep_at(i, tt, h) * 0.85f;
    *y = T[i].y - h * 0.88f + 3;
}
static void tongue_at(int i) {
    float h = height_at(i, g_t);
    const px_layer *ly = T[i].back ? PX_BACK_LAYERS : T[i].w > 2.2f ? PX_BIG_LAYERS : PX_LAYERS;
    int nl = T[i].back ? 4 : T[i].w > 2.2f ? 6 : 4;
    px_flame_tongue(T[i].dx, T[i].y, h, T[i].w, sweep_at(i, g_t, h), &g_N, T[i].n, HOT, ly, nl, 0.5f, 1.1f + h * 0.04f);
}

// a log from its near end (x0, y0) to its far end, radius r, drawn between u0 and u1 along it: a 1 px dark rim,
// a lit top, grooves running along the grain, a shadowed underside; charred with glowing cracks in the fire
typedef struct { float x0, y0, ax, ay, nx, ny, r, len, rim, u0, u1; int S; } log_t;
static px_col log_fn(float x, float y, pp_out *out, void *vc) {
    const log_t *L = vc;
    float along = (x - L->x0) * L->ax + (y - L->y0) * L->ay, u = along / L->len, s = ((x - L->x0) * L->nx + (y - L->y0) * L->ny) / L->r;
    if (u < L->u0 || u > L->u1 || fabsf(s) > 1) return 0;
    float burn = px_clamp01(1.2f - fabsf(x) / 8);
    int lane = (int)px_round(s * L->r * 0.85f);
    float run = px_rand3((int)floorf(along / 3), lane, L->S);
    if (fabsf(s) > L->rim || along > L->len - 1) return s < 0 && burn > 0.4f ? HOT[7] : WOOD[0];
    if (burn > 0.35f && lane < 2) {
        // charred: black, with embers breathing in the cracks along the grain
        if (run < 0.55f && lane > -2) {
            float g = 0.5f + 0.5f * sinf((g_t / DUR) * PX_PI * 6 + px_rand3((int)floorf(along / 2), lane, L->S + 1) * 6.3f);
            out->k = 0.3f * burn * g;
            return g > 0.72f ? HOT[3] : g > 0.4f ? HOT[4] : HOT[5];
        }
        return lane < -1 ? WOOD[1] : WOOD[0];
    }
    if (lane <= -2) return run < 0.25f ? WOOD[2] : px_mix(WOOD[3], HOT[4], 0.45f * burn);
    if (lane == -1) return run < 0.45f ? WOOD[1] : WOOD[2];
    if (lane == 0) return run < 0.2f ? WOOD[1] : WOOD[2];
    return run < 0.4f ? WOOD[0] : WOOD[1];
}
static px_col log_end(float d, float a, void *c) {
    (void)a; (void)c;
    return d > 0.78f ? WOOD[0] : d > 0.56f ? WOOD[5] : d > 0.32f ? WOOD[4] : WOOD[3];
}
static void draw_log(const float *Lg, float u0, float u1, int S) {
    log_t L;
    float x0 = Lg[0], y0 = Lg[1], x1 = Lg[2], y1 = Lg[3], r = Lg[4], dx = x1 - x0, dy = y1 - y0;
    L.len = hypotf(dx, dy);
    L.ax = dx / L.len; L.ay = dy / L.len;
    L.nx = -L.ay; L.ny = L.ax;
    if (L.ny < 0) { L.nx = -L.nx; L.ny = -L.ny; }
    L.x0 = x0; L.y0 = y0; L.r = r; L.rim = 1 - 1.05f / r; L.u0 = u0; L.u1 = u1; L.S = S;
    pp_shade(fminf(x0, x1) - r - 1, fminf(y0, y1) - r - 1, fmaxf(x0, x1) + r + 1, fmaxf(y0, y1) + r + 1, log_fn, &L);
    // the near end's cut face: a dark rim, pale sapwood, growth rings round a dark heart
    if (u0 <= 0) pp_ellipse(x0, y0, r * 0.62f, r + 0.2f, log_end, 0);
}

// the bed of coals under the logs: coals that breathe in the heat, grey ash round the rim
static px_col coals_fn(float x, float y, pp_out *out, void *c) {
    (void)c;
    float dx = x / 14, dy = (y + 0.3f) / 2.2f, d = dx * dx + dy * dy;
    if (d > 1) return 0;
    float h = px_rand3((int)floorf(x / 2), (int)floorf(y), SEED + 20);
    if (d > 0.55f && h < 0.55f) return ASH[h < 0.15f ? 2 : h < 0.32f ? 1 : 0];
    if (h > 0.5f) {
        float g = (0.5f + 0.5f * sinf((g_t / DUR) * PX_PI * 4 + h * 40)) * (1.1f - d);
        out->k = 0.35f * g;
        return g > 0.7f ? HOT[2] : g > 0.5f ? HOT[3] : g > 0.3f ? HOT[4] : HOT[5];
    }
    return h > 0.3f ? WOOD[1] : WOOD[0];
}

// ---- particles -------------------------------------------------------------------------------
typedef struct { float life, x, y, vx, vy, s; } smoke_q;
static void smoke_make(px_rng *r, int i, void *vq) {
    (void)i;
    smoke_q *q = vq;
    q->x = px_range(r, -5, 5);
    q->y = -HC * 0.8f - px_range(r, 0, 8);
    q->vx = px_range(r, -2, 2);
    q->vy = -px_range(r, 10, 17);
    q->life = px_range(r, 2, 2.9f);
    q->s = px_range(r, 2.4f, 3.8f);
}
static void smoke_draw(const void *vq, float age, int i, void *c) {
    (void)i; (void)c;
    const smoke_q *q = vq;
    float d[4];
    px_drift(q->x, q->y, q->vx, q->vy, age, 4, -20, 1.6f, 1, d);
    px_smoke_puff(d[0] + px_nl(DUR, g_t - age, 0.8f, SEED + 60, 0) * (2 + 3 * age), d[1], 1 - age / q->life, q->s, SMOKE, 0, 1);
}

static float puffs[600][5];
static int npuffs;
typedef struct { float life; int i; float fire; int smokes; float sl, ox, oy, vx, vy, s, f; } puff_q;
static void puff_make(px_rng *r, int j, void *vq) {
    puff_q *q = vq;
    int i = j % NT;
    float fire = px_range(r, 0.14f, 0.3f);
    int smokes = px_chance(r, 0.45f);
    q->i = i; q->fire = fire; q->smokes = smokes;
    q->sl = px_range(r, 0.8f, 1.4f);
    q->ox = px_range(r, -1, 1);
    q->oy = px_range(r, 0, 4);
    q->vx = px_range(r, -4, 4);
    q->vy = -px_range(r, 15, 30);
    q->s = px_range(r, 0.8f, 1.6f) * (0.8f + 0.6f * T[i].env);
    q->f = px_next(r);
    q->life = fire + (smokes ? 1.4f : 0);
}
static void puff_draw(const void *vq, float age, int j, void *c) {
    (void)j; (void)c;
    const puff_q *q = vq;
    float tx, ty, d[4];
    tip_at(q->i, g_t - age, &tx, &ty);
    px_drift(tx + q->ox, ty + q->oy, q->vx, q->vy, fminf(age, q->fire), 0, -95, 5, 3.2f, d);
    if (age < q->fire) {
        if (npuffs < 600) {
            float *p = puffs[npuffs++];
            p[0] = d[0]; p[1] = d[1]; p[2] = 1 - age / q->fire; p[3] = q->s; p[4] = q->f;
        }
        return;
    }
    if (age - q->fire > q->sl) return;
    float s[4];
    px_drift(d[0], d[1], d[2] * 0.6f, d[3] * 0.6f - 6, age - q->fire, 2, -16, 1.6f, 1.2f, s);
    px_smoke_puff(s[0], s[1], 1 - (age - q->fire) / q->sl, q->s * 0.7f, 0, 0, 1);
}

typedef struct { float life, x, y, vx, vy, s, f; } flick_q;
static void flick_make(px_rng *r, int i, void *vq) {
    (void)i;
    flick_q *q = vq;
    q->x = px_range(r, -10, 10);
    q->y = -px_range(r, 3, 8);
    q->vx = px_range(r, -5, 5);
    q->vy = -px_range(r, 20, 40);
    q->life = px_range(r, 0.16f, 0.3f);
    q->s = px_range(r, 1, 1.8f);
    q->f = px_next(r);
}
static void flick_draw(const void *vq, float age, int i, void *c) {
    (void)i; (void)c;
    const flick_q *q = vq;
    float d[4];
    px_drift(q->x, q->y, q->vx, q->vy, age, 0, -95, 5, 3.2f, d);
    px_fire_puff(d[0], d[1], 1 - age / q->life, q->s, q->f, HOT, 0.18f, 0, -1);
}

typedef struct { float life; int i; float vx, vy, s; } lick_q;
static void lick_make(px_rng *r, int j, void *vq) {
    lick_q *q = vq;
    q->i = j % NT;
    q->vx = px_range(r, -3, 3);
    q->vy = -px_range(r, 12, 22);
    q->s = px_range(r, 0.9f, 1.6f) * (0.8f + 0.5f * T[q->i].env);
    q->life = 0.26f;
}
static void lick_draw(const void *vq, float age, int j, void *c) {
    (void)j; (void)c;
    const lick_q *q = vq;
    float tx, ty;
    tip_at(q->i, g_t - age, &tx, &ty);
    px_lick(tx + q->vx * age, ty - 2 + q->vy * age, 1 - age / q->life, q->s, HOT);
}

// pops: a crack, a flash, and a fistful of sparks thrown up out of the wood that bounce on the floor
typedef struct { float life, x, y; int n, seed; } pop_q;
static void pop_make(px_rng *r, int i, void *vq) {
    (void)i;
    pop_q *q = vq;
    q->x = px_range(r, -9, 9);
    q->y = -px_range(r, 4, 9);
    q->n = px_int(r, 3, 5);
    q->seed = px_int(r, 0, 1000000);
    q->life = 0.7f;
}
static void pop_draw(const void *vq, float age, int i, void *c) {
    (void)i; (void)c;
    const pop_q *q = vq;
    if (age < 0.08f) {
        pp_px(q->x, q->y, PX_WHITE);
        pp_glow(q->x, q->y, 12, HOT[1], 0.7f * (1 - age / 0.08f));
    }
    px_rng r = px_rng_seed((uint32_t)q->seed);
    for (int j = 0; j < q->n; j++) {
        float a = -PX_PI / 2 + px_range(&r, -0.8f, 0.8f), sp = px_range(&r, 110, 220), life = px_range(&r, 0.25f, 0.6f);
        if (age >= life) continue;
        float d[4];
        px_spark_at(q->x, q->y, cosf(a) * sp, sinf(a) * sp, age, 0, d);
        px_spark(d[0], d[1], d[2], d[3], 1 - age / life, SPARKS);
    }
}

typedef struct { float life, x, y, vx, vy, s, a, b; } ember_q;
static void ember_make(px_rng *r, int i, void *vq) {
    (void)i;
    ember_q *q = vq;
    q->x = px_range(r, -7, 7);
    q->y = -px_range(r, 8, 18);
    q->vx = px_range(r, -15, 15);
    q->vy = -px_range(r, 25, 60);
    q->life = px_range(r, 1.1f, 2.5f);
    q->s = px_chance(r, 0.15f) ? 2 : px_range(r, 1, 1.6f);
    q->a = px_range(r, 0, 6.3f);
    q->b = px_range(r, 0, 6.3f);
}
static void ember_draw(const void *vq, float age, int i, void *c) {
    (void)i; (void)c;
    const ember_q *q = vq;
    float d[4];
    px_drift(q->x, q->y, q->vx, q->vy, age, 0, -30, 1.6f, 1.6f, d);
    px_ember(d[0] + 7 * (sinf(age * 2.3f + q->a) - sinf(q->a)), d[1] + 2 * (sinf(age * 3 + q->b) - sinf(q->b)), 1 - age / q->life, q->s, EMB, age * 40 + q->a);
}

static void draw(float t) {
    g_t = t;
    g_N.D = DUR; g_N.t = t; g_N.k = 1;
    g_fl = fla(t);
    const float fl = g_fl;
    px_col GLOW = px_mix(px_mix(HOT[3], HOT[4], 0.5f), PX_WHITE, 0.25f);
    SMOKE = px_mix(SMOKE1, HOT[6], 0.25f);
    SPARKS[0] = HOT[1]; SPARKS[1] = HOT[2]; SPARKS[2] = HOT[4]; SPARKS[3] = HOT[5];
    EMB[0] = HOT[1]; EMB[1] = HOT[2]; EMB[2] = HOT[4]; EMB[3] = HOT[6];

    px_rng R = px_rng_seed(SEED);
    for (int i = 0; i < NT; i++) {
        T[i].dx = TONGUES[i][0] + px_range(&R, -0.4f, 0.4f);
        T[i].y = TONGUES[i][1];
        T[i].h = 3 + HC * TONGUES[i][2] * px_range(&R, 0.92f, 1.08f);
        T[i].w = TONGUES[i][3] * px_range(&R, 0.9f, 1.1f);
        T[i].back = TONGUES[i][4] != 0;
        T[i].env = TONGUES[i][2];
        T[i].n = (SEED * 7 + i) * 13;
    }
    npuffs = 0;

    // smoke curling off the top, behind everything
    px_looped(t, DUR, 48, SEED + 300, sizeof(smoke_q), smoke_make, smoke_draw, 0);
    // flame puffs shed from the tips: they burn out above the fire, some into smoke
    px_looped(t, DUR, NT * 24, SEED + 200, sizeof(puff_q), puff_make, puff_draw, 0);

    pp_shade(-15, -3, 15, 2, coals_fn, 0);
    for (int k = 0; k < 2; k++) draw_log(LOGS[k], CROSS, 1, SEED + 11);
    for (int i = 0; i < NT; i++) if (T[i].back) tongue_at(i);
    // flames licking up off the burning wood
    px_looped(t, DUR, 90, SEED + 210, sizeof(flick_q), flick_make, flick_draw, 0);
    for (int i = 0; i < NT; i++) if (!T[i].back) tongue_at(i);
    // licks torn off the tips, rising and shrinking
    px_looped(t, DUR, NT * 12, SEED + 220, sizeof(lick_q), lick_make, lick_draw, 0);
    for (int i = 0; i < npuffs; i++) px_fire_puff(puffs[i][0], puffs[i][1], puffs[i][2], puffs[i][3], puffs[i][4], HOT, 0.18f, 0, -1);
    for (int k = 0; k < 2; k++) draw_log(LOGS[k], 0, CROSS, SEED + 11);

    px_looped(t, DUR, 4, SEED + 400, sizeof(pop_q), pop_make, pop_draw, 0);
    // embers carried up by the heat, wandering and cooling
    px_looped(t, DUR, 36, SEED + 500, sizeof(ember_q), ember_make, ember_draw, 0);

    // light: a big warm room light, a hot heart, a pool on the floor, all breathing with the flames
    float br = 0.92f + 0.08f * px_nl(DUR, t, 0.67f, SEED + 3, 0);
    float lx = lean(t) * 12;
    pp_glow(lx, -8, 74 * br * (0.9f + 0.1f * fl), GLOW, 0.3f * fl);
    static const float LT[3][3] = {{-6, -17, 0.85f}, {0, -21, 1}, {6, -17, 0.85f}};
    for (int i = 0; i < 3; i++) {
        pp_glow(LT[i][0] + lx, LT[i][1], 46 * br, GLOW, 0.3f * LT[i][2] * fl);
        pp_glow(LT[i][0] * 0.6f, LT[i][1] + 13, 15, HOT[2], 0.16f * LT[i][2] * fl);
    }
    pp_glow(0, -3, 9, HOT[0], 0.16f * fl);
    px_floor_light(0, 0.5f, 48, 8, GLOW, 0.3f * fl);
}

const px_effect_t px_fx_campfire = {
    .name = "campfire", .kind = "fire", .w = 128, .h = 128, .ox = 64, .oy = 112, .duration = DUR, .loop = 1, .bg = PX_BG_GROUND,
    .draw = draw,
};
