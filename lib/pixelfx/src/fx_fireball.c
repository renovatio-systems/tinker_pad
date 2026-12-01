// Fireball: a fireball flying right: a churning white-hot head with a corona of flame, a long torn tail of flame
// puffs cooling into smoke, embers shed behind.
// Ported from pixelfx/fx/fire/fireball.js (Patch, MIT; the flame-puff, smoke and spark recipe is adapted from
// Sprite Fusion's open-source explosion, MIT, Copyright (c) 2026 Hugo Duprez).
#include <math.h>
#include <stdlib.h>

#include "px_core.h"
#include "px_fire.h"
#include "pixelfx.h"

#define DUR 1.2f
#define SEED 5
#define R0 5.0f
#define V 120.0f
#define HOT px_fire_hot

static const px_col SMOKE1 = PX_HEX(0x5b5566);
// the comet body: tongues rooted in the head streaming back, the longest behind [length, half-width, y offset]
static const float BODY[4][3] = {{30, 4.2f, 0}, {23, 4.4f, -1.6f}, {22, 4.4f, 1.6f}, {15, 4.6f, 0}};
// the corona: thin licks peeling back off the head [angle on the head (0 is the nose), length, half-width]
static const float CORONA[6][3] = {{-1.3f, 6, 1.1f}, {-1.8f, 8, 1.2f}, {-2.3f, 7, 1.1f}, {1.3f, 6, 1.1f}, {1.8f, 8, 1.2f}, {2.3f, 7, 1.1f}};

static float g_t, g_hx, g_hy;
static px_N g_N;
static px_col SMOKE, SPARKS[4], EMB[4];

// the head: a ball whose outline churns and whose heat swirls in a spiral, white at the heart, swept back
static px_col head_fn(float x, float y, pp_out *out, void *c) {
    (void)out; (void)c;
    float ph = g_t / DUR;
    x -= g_hx;
    y -= g_hy;
    float d = hypotf(x, y), th = atan2f(y, x), back = fmaxf(0, -cosf(th)), a = th / PX_TAU;
    float bump = 0.55f * px_pnoise(a * 9 + ph * 9, 9, SEED) + 0.35f * px_pnoise(a * 5 - ph * 10, 5, SEED + 1);
    float rim = R0 * (1 + 0.55f * back * back) + bump;
    if (d > rim) return 0;
    float swirl = px_pnoise(a * 5 - ph * 10 + d * 0.45f, 5, SEED + 2);
    float h = 1 - d / rim + 0.26f * swirl + 0.1f * (1 - back);
    // the leading edge: a crisp hot rim where it cuts the air
    if (rim - d < 1 && back < 0.3f) return h > 0.3f ? HOT[3] : HOT[5];
    return h > 0.74f ? HOT[0] : h > 0.58f ? HOT[1] : h > 0.42f ? HOT[2] : h > 0.27f ? HOT[4] : h > 0.13f ? HOT[5] : HOT[6];
}

typedef struct { float life, x, y, v, vy, fl; int sm; float sl, s, f; } tail_q;
typedef struct { float age; float x, y; tail_q q; } tail_item;
static tail_item fire_l[160], smoke_l[160];
static int nfire, nsmoke;
static void tail_make(px_rng *r, int i, void *vq) {
    (void)i;
    tail_q *q = vq;
    float fl = px_range(r, 0.22f, 0.55f);
    int sm = px_chance(r, 0.55f);
    float x = -px_range(r, 2, 24);
    q->x = x;
    q->y = px_range(r, -1, 1) * (R0 - 0.1f * -x);
    q->v = V * px_range(r, 0.3f, 0.6f);
    q->vy = px_range(r, -16, 16);
    q->fl = fl; q->sm = sm;
    q->sl = px_range(r, 0.25f, 0.45f);
    q->s = px_range(r, 1.3f, 2.9f);
    q->f = px_next(r) * 0.5f + 0.5f * (-x / 24);
    q->life = fl + (sm ? 0.45f : 0);
}
static void tail_draw(const void *vq, float age, int i, void *c) {
    (void)i; (void)c;
    const tail_q *q = vq;
    float ta = fminf(age, q->fl), d[4];
    px_drift(0, q->y, q->v, q->vy, ta, 0, -70, 4.5f, 3, d);
    float x = q->x + d[0] - V * ta, y = d[1];
    if (age < q->fl) {
        if (nfire < 160) { tail_item *it = &fire_l[nfire++]; it->age = age; it->x = x; it->y = y; it->q = *q; }
        return;
    }
    if (!q->sm || age - q->fl > q->sl) return;
    float sa = age - q->fl, s[4];
    px_drift(x, y, d[2] - V, d[3] * 0.6f - 6, sa, V * 2, -30, 2, 1.2f, s);
    if (nsmoke < 160) { tail_item *it = &smoke_l[nsmoke++]; it->age = sa; it->x = s[0]; it->y = s[1]; it->q = *q; }
}

typedef struct { float life, a, v; } mote_q;
static void mote_make(px_rng *r, int i, void *vq) {
    (void)i;
    mote_q *q = vq;
    q->a = px_range(r, -2.4f, 2.4f);
    q->v = px_range(r, 30, 70);
    q->life = px_range(r, 0.08f, 0.18f);
}
static void mote_draw(const void *vq, float age, int i, void *c) {
    (void)i; (void)c;
    const mote_q *q = vq;
    float ca = cosf(q->a), sa = sinf(q->a), d = R0 * 0.9f + q->v * age, x = g_hx + ca * d - V * 0.4f * age, y = g_hy + sa * d;
    float k = 1 - age / q->life, L = 1 + 2 * k;
    pp_line(x - ca * L + V * 0.02f, y - sa * L, x, y, k > 0.5f ? HOT[1] : HOT[3]);
    pp_glow(x, y, 3, HOT[2], 0.4f * k);
}

typedef struct { float life, x, y, v, vy; int big; float ph; } emb_q;
static void emb_make(px_rng *r, int i, void *vq) {
    (void)i;
    emb_q *q = vq;
    q->x = -px_range(r, 2, 16);
    q->y = px_range(r, -3, 3);
    q->v = V * px_range(r, 0.3f, 0.8f);
    q->vy = px_range(r, -20, 20);
    q->life = px_range(r, 0.25f, 0.55f);
    q->big = px_chance(r, 0.25f);
    q->ph = px_range(r, 0, 6.3f);
}
static void emb_draw(const void *vq, float age, int i, void *c) {
    (void)i; (void)c;
    const emb_q *q = vq;
    float d[4];
    px_drift(0, q->y, q->v, q->vy, age, 0, 50, 3, 2, d);
    float x = q->x + d[0] - V * age, k = 1 - age / q->life;
    if (q->big) px_ember(x, d[1], k, 2, EMB, age * 40 + q->ph);
    else px_spark(x, d[1], d[2] - V, d[3], k, SPARKS);
}

static void sort_desc(tail_item *a, int n) { // by age, oldest first; stable
    for (int i = 1; i < n; i++) {
        tail_item t = a[i];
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
    // the head bobs a hair as it flies
    g_hx = px_N_at(N, 3, SEED + 50, 0) * 0.5f;
    g_hy = px_N_at(N, 2.5f, SEED + 51, 0) * 0.7f;
    const float hx = g_hx, hy = g_hy;

    // the tail: flame puffs thrown off the back that the head leaves behind; they cool, swell, rise and some
    // burn out into smoke. Positions are relative to the head, which outruns them.
    nfire = nsmoke = 0;
    px_looped(t, DUR, 130, SEED + 100, sizeof(tail_q), tail_make, tail_draw, 0);
    for (int i = 0; i < nsmoke; i++) px_smoke_puff(smoke_l[i].x, smoke_l[i].y, 1 - smoke_l[i].age / smoke_l[i].q.sl, smoke_l[i].q.s * 0.9f, SMOKE, 0, 1);
    sort_desc(fire_l, nfire);
    for (int i = 0; i < nfire; i++) {
        float u = fire_l[i].age / fire_l[i].q.fl;
        px_fire_puff(fire_l[i].x, fire_l[i].y, 1 - u, fire_l[i].q.s * (1 + 1.3f * u), fire_l[i].q.f, HOT, 0.07f, -0.86f, -0.5f);
    }

    // the body: tongues of flame rooted in the head streaming back, and a corona licking round it
    for (int i = 0; i < 4; i++) {
        float len = BODY[i][0], w = BODY[i][1], dy = BODY[i][2];
        int n = (SEED * 5 + i) * 17;
        float L = len * (0.82f + 0.25f * px_N_at(N, 4, n, 0)) * (1 + 0.3f * fmaxf(0, px_N_at(N, 2.4f, n + 3, 0)));
        px_flame_blade(hx + 1, hy + dy * 0.5f, -1, dy * 0.02f, L, w * R0 / 5, px_N_at(N, 3, n + 5, 0) * 3 + dy, N, n, HOT, PX_LAYERS, 4, 0.5f, 1.1f + L * 0.05f);
    }
    for (int i = 0; i < 6; i++) {
        float a = CORONA[i][0], len = CORONA[i][1], w = CORONA[i][2];
        int n = (SEED * 5 + i + 20) * 17;
        float L = len * (0.7f + 0.4f * (0.5f + 0.5f * px_N_at(N, 6, n, 0))), ox = cosf(a) * R0 * 0.85f, oy = sinf(a) * R0 * 0.85f;
        float dx = cosf(a) * 0.55f - 1, dy = sinf(a) * 0.55f, l = hypotf(dx, dy);
        px_flame_blade(hx + ox, hy + oy, dx / l, dy / l, L, w, -(a > 0 ? 1.0f : a < 0 ? -1.0f : 0.0f) * 1.5f, N, n, HOT, PX_LAYERS, 4, 0.5f, 1.1f);
    }
    pp_shade(hx - R0 * 2.4f, hy - R0 * 1.7f, hx + R0 * 1.5f, hy + R0 * 1.7f, head_fn, 0);

    // motes flicked off the head's skin: short hot streaks that die at once
    px_looped(t, DUR, 26, SEED + 200, sizeof(mote_q), mote_make, mote_draw, 0);
    // embers left behind: streaks that the head outruns, falling as they cool
    px_looped(t, DUR, 30, SEED + 300, sizeof(emb_q), emb_make, emb_draw, 0);

    // light: a hot heart, a warm halo, light running down the tail
    float fl = 0.85f + 0.15f * px_N_at(N, 9, SEED + 7, 0);
    pp_glow_line(hx - 6, hy, -50, -2, 12, GLOW, 0.2f * fl);
    pp_glow(hx - 2, hy, 42, GLOW, 0.42f * fl);
    pp_glow(hx, hy, 13, HOT[1], 0.3f * fl);
}

const px_effect_t px_fx_fireball = {
    .name = "fireball", .kind = "fire", .w = 136, .h = 56, .ox = 112, .oy = 28, .duration = DUR, .loop = 1, .bg = PX_BG_DARK,
    .draw = draw,
};
