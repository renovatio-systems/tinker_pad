// Fire breath: a dragon's breath: a cone of fire blown out of a mouth, rolling billows that tear into tongues,
// a white-hot jet at the lips, sparks flung ahead and falling, embers lifting off the far end.
// Ported from pixelfx/fx/fire/fire-breath.js (Patch, MIT; the flame-puff, smoke and spark recipe is adapted
// from Sprite Fusion's open-source explosion, MIT, Copyright (c) 2026 Hugo Duprez).
#include <math.h>
#include <stdlib.h>

#include "px_core.h"
#include "px_fire.h"
#include "pixelfx.h"

#define DUR 1.5f
#define SEED 6
#define A 0.24f   // spread
#define V 320.0f  // speed
#define HOT px_fire_hot

static const px_col SMOKE1 = PX_HEX(0x5b5566);
// the dying licks: red and deep orange, no white heart
static const px_layer COOL_LAYERS[3] = {{1, 1, 7}, {0.72f, 0.82f, 6}, {0.44f, 0.58f, 5}};
// the jet at the lips: [length, half-width, angle]
static const float JET[4][3] = {{42, 4.2f, 0}, {32, 3.8f, -0.08f}, {30, 3.8f, 0.08f}, {20, 4.6f, 0}};

static float g_t;
static px_N g_N;
static px_col SMOKE, SPARKS[4], EMB[4];

static float roar(float tt) { return 0.85f + 0.15f * px_nl(DUR, tt, 3, SEED + 1, 0); }
static float sway(float tt) { return px_nl(DUR, tt, 1.3f, SEED + 2, 0) * 0.05f; }

typedef struct { float life, e, sp, fl; int sm; float sl, s, f, ox; } cone_q;
typedef struct { float age, x, y; cone_q q; } item_t;
static item_t fire_l[300], smoke_l[300];
static int nfire, nsmoke;

static void cone_make(px_rng *r, int i, void *vq) {
    (void)i;
    cone_q *q = vq;
    float e = px_range(r, -1, 1), fl = px_range(r, 0.42f, 0.8f) * (1 - 0.3f * fabsf(e)), sm = (float)px_chance(r, 0.2f + 0.4f * fabsf(e));
    q->e = e;
    q->sp = px_range(r, 0.75f, 1.1f);
    q->fl = fl; q->sm = (int)sm;
    q->sl = px_range(r, 0.5f, 0.85f);
    q->s = px_range(r, 3, 5.2f);
    q->f = px_next(r);
    q->ox = px_range(r, 4, 10);
    q->life = fl + (q->sm ? 0.85f : 0);
}
static void cone_draw(const void *vq, float age, int i, void *c) {
    (void)i; (void)c;
    const cone_q *q = vq;
    float tb = g_t - age, a = q->e * A + sway(tb) - 0.04f, v = V * q->sp * roar(tb);
    float ta = fminf(age, q->fl), d[4];
    px_drift(q->ox, q->e * 1.5f, cosf(a) * v, sinf(a) * v, ta, 0, -100, 2, 2.4f, d);
    if (age < q->fl) {
        if (nfire < 300) { item_t *it = &fire_l[nfire++]; it->age = age; it->x = d[0]; it->y = d[1]; it->q = *q; }
        return;
    }
    if (!q->sm || age - q->fl > q->sl) return;
    float sa = age - q->fl, s[4];
    px_drift(d[0], d[1], d[2] * 0.5f, d[3] * 0.6f - 8, sa, 0, -26, 1.8f, 1.2f, s);
    if (nsmoke < 300) { item_t *it = &smoke_l[nsmoke++]; it->age = sa; it->x = s[0]; it->y = s[1]; it->q = *q; }
}

typedef struct { float life, e, v, l; } roar_q;
static void roar_make(px_rng *r, int i, void *vq) {
    (void)i;
    roar_q *q = vq;
    q->e = px_range(r, -0.6f, 0.6f);
    q->v = px_range(r, 330, 470);
    q->life = px_range(r, 0.12f, 0.26f);
    q->l = px_range(r, 4, 9);
}
typedef struct { float k; } streak_c;
static px_col streak_fn(float u, void *vc) {
    float k = ((streak_c *)vc)->k;
    return u > 0.6f ? (k > 0.5f ? HOT[0] : HOT[1]) : k > 0.5f ? HOT[2] : HOT[3];
}
static void roar_draw(const void *vq, float age, int i, void *c) {
    (void)i; (void)c;
    const roar_q *q = vq;
    float a = q->e * A - 0.03f, d[4];
    px_drift(6, q->e * 2, cosf(a) * q->v, sinf(a) * q->v, age, 0, -60, 2, 2, d);
    float sp = hypotf(d[2], d[3]), L = q->l * (sp / 400);
    streak_c sc = {1 - age / q->life};
    pp_line_fn(d[0] - (d[2] / sp) * L, d[1] - (d[3] / sp) * L, d[0], d[1], streak_fn, &sc);
}

typedef struct { float life, d, e, v; } fl_q;
static void fl_make(px_rng *r, int i, void *vq) {
    (void)i;
    fl_q *q = vq;
    q->d = px_range(r, 4, 60);
    q->e = px_range(r, -1, 1);
    q->v = px_range(r, 140, 280);
    q->life = px_range(r, 0.25f, 0.55f);
}
static void fl_draw(const void *vq, float age, int i, void *c) {
    (void)i; (void)c;
    const fl_q *q = vq;
    float a = q->e * A * 1.8f - 0.12f, d[4];
    px_drift(q->d, q->e * q->d * A, cosf(a) * q->v, sinf(a) * q->v - 30, age, 0, 190, 2, 2, d);
    px_spark(d[0], d[1], d[2], d[3], 1 - age / q->life, SPARKS);
}

typedef struct { float life, x, y, vx, vy; float s, ph; } emb_q;
static void emb_make(px_rng *r, int i, void *vq) {
    (void)i;
    emb_q *q = vq;
    q->x = px_range(r, 50, 100);
    q->y = px_range(r, -14, 6);
    q->vx = px_range(r, 10, 40);
    q->vy = -px_range(r, 20, 50);
    q->life = px_range(r, 0.8f, 1.4f);
    q->s = px_chance(r, 0.2f) ? 2 : 1;
    q->ph = px_range(r, 0, 6.3f);
}
static void emb_draw(const void *vq, float age, int i, void *c) {
    (void)i; (void)c;
    const emb_q *q = vq;
    float d[4];
    px_drift(q->x, q->y, q->vx, q->vy, age, 0, -30, 1.6f, 1.6f, d);
    px_ember(d[0] + 5 * (sinf(age * 2.3f + q->ph) - sinf(q->ph)), d[1], 1 - age / q->life, q->s, EMB, age * 40 + q->ph);
}

static void sort_desc(item_t *a, int n) {
    for (int i = 1; i < n; i++) {
        item_t t = a[i];
        int j = i - 1;
        while (j >= 0 && a[j].age < t.age) { a[j + 1] = a[j]; j--; }
        a[j + 1] = t;
    }
}

static void draw(float t) {
    g_t = t;
    g_N.D = DUR; g_N.t = t; g_N.k = 1;
    const px_N *N = &g_N;
    px_col GLOW = px_mix(px_mix(HOT[3], HOT[4], 0.5f), PX_WHITE, 0.25f);
    SMOKE = px_mix(SMOKE1, HOT[6], 0.3f);
    SPARKS[0] = HOT[1]; SPARKS[1] = HOT[2]; SPARKS[2] = HOT[4]; SPARKS[3] = HOT[5];
    EMB[0] = HOT[1]; EMB[1] = HOT[2]; EMB[2] = HOT[4]; EMB[3] = HOT[6];

    // the cone: puffs of flame blown out of the mouth that slow, swell, rise and cool; those near the edges
    // cool first, and many burn out into rolling smoke
    nfire = nsmoke = 0;
    px_looped(t, DUR, 260, SEED + 100, sizeof(cone_q), cone_make, cone_draw, 0);
    for (int i = 0; i < nsmoke; i++) {
        float sa = smoke_l[i].age;
        px_smoke_puff(smoke_l[i].x, smoke_l[i].y, 1 - sa / smoke_l[i].q.sl, smoke_l[i].q.s * 1.1f, SMOKE, 1, 0.7f);
    }
    sort_desc(fire_l, nfire);
    for (int i = 0; i < nfire; i++) {
        const cone_q *q = &fire_l[i].q;
        float age = fire_l[i].age, u = age / q->fl, edge = fabsf(q->e), size = q->s * (0.75f + 1.6f * u);
        // the heart of the stream stays hot longer than its edges
        float heat = fminf(0.999f, powf(u, 1.5f) * (0.85f + 0.2f * edge) + 0.3f * edge * edge);
        // near the mouth the fire rolls in round billows; further out each billow tears into a tongue licking up
        // and back, thinning to a lick as it cools, before the smoke takes it
        float tear = px_clamp01((u - 0.32f) / 0.2f);
        px_fire_puff(fire_l[i].x, fire_l[i].y, 1 - heat, size * (1 - 0.55f * tear), q->f, HOT, 0.1f, -0.5f, -0.86f);
        if (tear > 0) {
            int n = (int)floorf(q->f * 1e5f);
            float h = size * (1.5f + 0.5f * px_N_at(N, 4, n, 0)) * (1.2f - heat * 0.6f) * tear;
            const px_layer *ly = heat < 0.45f ? PX_LAYERS : heat < 0.72f ? PX_BACK_LAYERS : COOL_LAYERS;
            int nl = heat < 0.45f ? 4 : heat < 0.72f ? 4 : 3;
            px_flame_tongue(fire_l[i].x, fire_l[i].y + size * 0.3f, h, size * 0.5f * (1.1f - heat * 0.5f), -h * 0.4f + px_N_at(N, 2.5f, n + 1, 0) * 2, N, n, HOT, ly, nl, 0.5f, 1.1f);
        }
    }
    // licks curling off the edges of the cone
    for (int i = 0; i < 6; i++) {
        int n = (SEED * 3 + i) * 19;
        float side = (i % 2) ? 1 : -1, d = 18 + (i >> 1) * 16 + px_N_at(N, 2, n, 0) * 4;
        float L = (9 + 5 * (0.5f + 0.5f * px_N_at(N, 5, n + 1, 0))) * (1 - d / 120);
        float ex = d, ey = side * d * A * 0.85f - d * 0.06f;
        px_flame_blade(ex, ey, 0.75f, side * 0.45f - 0.48f, L, 1.6f + L * 0.08f, -side * 3, N, n, HOT, PX_LAYERS, 4, 0.5f, 1.1f);
    }
    // the roar: bright streaks racing out through the heart of the cone
    px_looped(t, DUR, 70, SEED + 250, sizeof(roar_q), roar_make, roar_draw, 0);
    // the jet at the lips: white-hot, overlapping tongues that flutter as the breath roars
    for (int i = 0; i < 4; i++) {
        float len = JET[i][0], w = JET[i][1], a = JET[i][2];
        int n = (SEED * 5 + i) * 17;
        float L = len * roar(t) * (0.85f + 0.2f * px_N_at(N, 5, n, 0)), aa = a + sway(t);
        px_flame_blade(0, 0, cosf(aa), sinf(aa), L, w, px_N_at(N, 3, n + 3, 0) * 3, N, n, HOT, PX_LAYERS, 4, 0.5f, 1.5f);
    }
    // sparks flung out ahead and falling; embers lifting off the far end
    px_looped(t, DUR, 40, SEED + 300, sizeof(fl_q), fl_make, fl_draw, 0);
    px_looped(t, DUR, 18, SEED + 400, sizeof(emb_q), emb_make, emb_draw, 0);

    // light: a flare at the lips, light all along the cone widening with it, a broad halo
    float k = roar(t);
    pp_glow(3, 0, 34 * k, GLOW, 0.75f * k);
    pp_glow(3, 0, 10, HOT[0], 0.55f);
    for (float d = 10; d < 126; d += 8) pp_glow(d, -d * 0.1f, 10 + d * 0.2f, GLOW, 0.32f * k * (1 - d / 150));
    pp_glow(64, -12, 96, GLOW, 0.16f * k);
}

const px_effect_t px_fx_fire_breath = {
    .name = "fire breath", .kind = "fire", .w = 160, .h = 116, .ox = 12, .oy = 72, .duration = DUR, .loop = 1, .bg = PX_BG_DARK,
    .draw = draw,
};
