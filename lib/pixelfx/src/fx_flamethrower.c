// Flamethrower: a jet of burning fuel from a nozzle with a blue pilot: a white core in yellow, orange and a red
// skin, surges racing down it, flames licking up off the stream, a curl of fire where it runs out of push, and a
// cough once a loop.
// Ported from pixelfx/fx/fire/flamethrower.js (Patch, MIT; the flame recipe is adapted from Sprite Fusion's
// open-source fire, MIT, Copyright (c) 2026 Hugo Duprez).
#include <math.h>
#include <stdlib.h>

#include "px_core.h"
#include "px_fire.h"
#include "pixelfx.h"

#define DUR 1.6f
#define SEED 3
#define L 112.0f  // reach
#define V 280.0f  // speed
#define COUGH 0.55f
#define HOT px_fire_hot

static const px_col PILOT[3] = {PX_HEX(0x1b2a8a), PX_HEX(0x3a62e0), PX_HEX(0xa8d4ff)};
static const px_col SOOT = PX_HEX(0x2a2430);

static float g_t;
static px_N g_N;
static px_col SMOKE, SPARKS[4];

// the sputter: the jet coughs once a loop, then surges back
static float flow(float te) {
    float u = px_wrap(te, DUR);
    return 1 - px_smooth(COUGH, COUGH + 0.04f, u) * (1 - px_smooth(COUGH + 0.1f, COUGH + 0.16f, u)) + 0.25f * expf(-px_sq((u - COUGH - 0.2f) / 0.05f));
}
// the stream's centre line: dead straight at the nozzle, sagging and wavering as it runs out
static float cy(float x) { return 5 * px_sq(x / L) + px_N_at(&g_N, 1.2f, SEED + 9, x * 0.02f) * 2.2f * powf(x / L, 1.5f); }
static float width(float x) { return (2.1f + 5 * powf(x / L, 0.7f)) * flow(g_t - x / V); }

typedef struct { float life, a0, R, w, up, dx, fl, sl, s, f; } curl_q;
typedef struct { float u, x, y; curl_q q; float k; } item_t;
static item_t fire_l[100], smoke_l[100];
static int nfire, nsmoke;
static void curl_make(px_rng *r, int i, void *vq) {
    (void)i;
    curl_q *q = vq;
    q->a0 = px_range(r, -0.3f, 0.5f);
    q->R = px_range(r, 9, 15);
    q->w = px_range(r, 5, 7.5f);
    q->up = px_range(r, 4, 12);
    q->dx = px_range(r, -6, 2);
    q->fl = px_range(r, 0.38f, 0.62f);
    q->sl = px_range(r, 0.6f, 1.0f);
    q->s = px_range(r, 2.4f, 4.4f);
    q->f = px_next(r);
    q->life = 1.6f;
}
static void curl_draw(const void *vq, float age, int i, void *c) {
    (void)i; (void)c;
    const curl_q *q = vq;
    float tb = g_t - age, k = flow(tb - L / V);
    if (k < 0.4f) return;
    // round a curl: forward, up and back over the top, rising as it goes
    float x0 = L + q->dx, y0 = cy(L), a = fminf(age, q->fl) * q->w + q->a0;
    float x = x0 + q->R * sinf(a), y = y0 - q->R * (1 - cosf(a)) - q->up * age;
    if (age < q->fl) {
        if (nfire < 100) { item_t *it = &fire_l[nfire++]; it->u = age / q->fl; it->x = x; it->y = y; it->q = *q; it->k = k; }
        return;
    }
    if (age - q->fl < q->sl && nsmoke < 100) {
        item_t *it = &smoke_l[nsmoke++];
        it->u = (age - q->fl) / q->sl; it->x = x - (age - q->fl) * 6; it->y = y - (age - q->fl) * 16; it->q = *q;
    }
}

typedef struct { float life, d, vx, vy; } drop_q;
static void drop_make(px_rng *r, int i, void *vq) {
    (void)i;
    drop_q *q = vq;
    q->d = px_range(r, 20, 95);
    q->vx = px_range(r, 0.3f, 0.6f);
    q->vy = px_range(r, -25, 15);
    q->life = px_range(r, 0.35f, 0.6f);
}
static void drop_at(const drop_q *q, float a, float out[4]) { px_drift(q->d, cy(q->d), V * q->vx, q->vy, a, 0, 260, 1.2f, 0.5f, out); }
static void drop_draw(const void *vq, float age, int i, void *c) {
    (void)i; (void)c;
    const drop_q *q = vq;
    float tb = g_t - age;
    if (flow(tb - q->d / V) < 0.5f) return;
    float d[4];
    for (int j = 4; j >= 1; j--) {
        float a = age - j * 0.035f;
        if (a < 0) continue;
        drop_at(q, a, d);
        px_fire_puff(d[0], d[1], 1 - fminf(0.99f, j * 0.18f + age / q->life * 0.4f), 1.8f - j * 0.25f, 0.3f, HOT, 0.06f, 0, -1);
    }
    drop_at(q, age, d);
    float k = 1 - age / q->life;
    pp_px(d[0], d[1], k > 0.5f ? HOT[0] : HOT[2]);
    pp_px(d[0] + 1, d[1], HOT[3]);
    pp_glow(d[0], d[1], 6, HOT[3], 0.45f * k);
}

typedef struct { float life, born, a, v; } cough_q;
static void cough_make(px_rng *r, int i, void *vq) {
    (void)i;
    cough_q *q = vq;
    q->born = COUGH + px_range(r, 0, 0.08f);
    q->a = px_range(r, -0.8f, 0.8f);
    q->v = px_range(r, 120, 240);
    q->life = px_range(r, 0.2f, 0.45f);
}
static void cough_draw(const void *vq, float age, int i, void *c) {
    (void)i; (void)c;
    const cough_q *q = vq;
    float u = px_wrap(g_t - age, DUR);
    if (fabsf(u - q->born) > 0.06f) return;
    float d[4];
    px_drift(4, 0, cosf(q->a) * q->v, sinf(q->a) * q->v, age, 0, 300, 2.5f, 2.5f, d);
    px_spark(d[0], d[1], d[2], d[3], 1 - age / q->life, SPARKS);
}

typedef struct { float life, born, v, vy, s; } blob_q;
static void blob_make(px_rng *r, int i, void *vq) {
    (void)i;
    blob_q *q = vq;
    q->born = COUGH + px_range(r, 0.01f, 0.1f);
    q->v = px_range(r, 90, 170);
    q->vy = px_range(r, -30, 10);
    q->life = px_range(r, 0.25f, 0.4f);
    q->s = px_range(r, 1.6f, 2.6f);
}
static void blob_draw(const void *vq, float age, int i, void *c) {
    (void)i; (void)c;
    const blob_q *q = vq;
    float u = px_wrap(g_t - age, DUR);
    if (fabsf(u - q->born) > 0.05f) return;
    float d[4];
    px_drift(4, 0, q->v, q->vy, age, 0, 200, 2, 1, d);
    px_fire_puff(d[0], d[1], 1 - age / q->life, q->s, 0.2f, HOT, 0.1f, -0.86f, -0.5f);
}

static void sort_desc(item_t *a, int n) {
    for (int i = 1; i < n; i++) {
        item_t t = a[i];
        int j = i - 1;
        while (j >= 0 && a[j].u < t.u) { a[j + 1] = a[j]; j--; }
        a[j + 1] = t;
    }
}

static void draw(float t) {
    g_t = t;
    g_N.D = DUR; g_N.t = t; g_N.k = 1;
    const px_N *N = &g_N;
    px_col GLOW = px_mix(px_mix(HOT[3], HOT[4], 0.5f), PX_WHITE, 0.25f);
    SMOKE = px_mix(SOOT, HOT[7], 0.3f);
    SPARKS[0] = HOT[1]; SPARKS[1] = HOT[2]; SPARKS[2] = HOT[4]; SPARKS[3] = HOT[5];

    // the curl: where the stream runs out of push, burning fuel rolls up and back on itself and turns to smoke
    nfire = nsmoke = 0;
    px_looped(t, DUR, 80, SEED + 100, sizeof(curl_q), curl_make, curl_draw, 0);
    for (int i = 0; i < nsmoke; i++) px_smoke_puff(smoke_l[i].x, smoke_l[i].y, 1 - smoke_l[i].u, smoke_l[i].q.s * 1.2f, SMOKE, 1, 0.85f);
    sort_desc(fire_l, nfire);
    for (int i = 0; i < nfire; i++)
        px_fire_puff(fire_l[i].x, fire_l[i].y, 1 - fire_l[i].u, fire_l[i].q.s * (0.8f + 1.1f * fire_l[i].u) * fire_l[i].k, fire_l[i].q.f, HOT, 0.1f, 0, -1);

    // flames licking up off the burning fuel, riding along the stream, swept back by the wind of it
    for (int i = 0; i < 13; i++) {
        int n = (SEED * 3 + i) * 19;
        float ph = fmodf(i * 0.618f + t / DUR, 1), x = 10 + ph * (L - 14), k = flow(t - x / V);
        if (k < 0.35f) continue;
        float h = (2 + 11 * (x / L)) * (0.55f + 0.6f * (0.5f + 0.5f * px_N_at(N, 5, n + 1, 0))) * k * fminf(1, (1 - ph) * 6);
        px_flame_tongue(x, cy(x) - width(x) * 0.6f, h, 1.1f + 1.6f * (x / L), -h * 0.55f, N, n, HOT, PX_LAYERS, 4, 0.5f, 1.1f);
    }
    // the stream: a white core in yellow, orange and a red skin, surges racing down it
    const int P = (int)px_round(DUR * 3);
    const px_col ramp[5] = {HOT[0], HOT[2], HOT[4], HOT[6], HOT[7]};
    for (int x = 0; x <= (int)L; x++) {
        float c = cy((float)x), w = width((float)x) * (1 + 0.15f * px_pnoise(x * 0.4f - (t / DUR) * 24, 24, SEED + 4));
        if (w < 0.4f) continue;
        // (a tie at exactly 0.12 is possible here, so this one is worked out in double, like the original)
        int surge = fmod(fmod(x * 0.035 - ((double)t / 1.6) * P, 1) + 1, 1) < 0.12 ? 1 : 0;
        for (int y = (int)floorf(c - w - 1); y <= (int)ceilf(c + w + 1); y++) {
            float q = fabsf(y + 0.5f - c) / w;
            if (q > 1.15f) continue;
            // a white core near the nozzle cooling to yellow down the stream; ragged red skin
            int lvl = (q < 0.3f ? 0 : q < 0.55f ? 1 : q < 0.78f ? 2 : q < 1 ? 3 : 4) + (x > L * 0.45f && q < 0.55f ? 1 : 0);
            lvl -= surge;
            if (lvl < 0) lvl = 0;
            if (lvl > 4) lvl = 4;
            if (lvl == 4 && px_pnoise(x * 0.5f + y * 7.3f - (t / DUR) * 40, 40, SEED + 6) < 0) continue;
            pp_px((float)x, (float)y, ramp[lvl]);
        }
        // two hot strands twisting through the fuel, racing downstream
        for (int s = 0; s < 2; s++) {
            float ph = s ? PX_PI : 0, a = x * 0.22f - (t / DUR) * PX_PI * 2 * 9 + ph, sy = c + sinf(a) * w * 0.55f;
            if (cosf(a) > -0.1f && w > 1.2f) pp_px((float)x, sy, cosf(a) > 0.55f ? HOT[0] : HOT[1]);
        }
    }
    // the pilot at the nozzle: a blue cone of gas where it lights
    float pk = flow(t);
    for (int x = 0; x < 6; x++)
        for (int y = -2; y <= 2; y++)
            if (abs(y) <= 2 - x * 0.3f) pp_px((float)x, (float)y, abs(y) < 1 ? (x < 2 ? PILOT[2] : PILOT[1]) : PILOT[0]);
    pp_solid(1, 0, 1.6f * pk, PX_WHITE);

    // burning drops shaken off the stream: they arc down trailing flame and burn out
    px_looped(t, DUR, 10, SEED + 200, sizeof(drop_q), drop_make, drop_draw, 0);
    // the cough: when the jet sputters the nozzle spits sparks and a puff of smoke
    px_looped(t, DUR, 12, SEED + 300, sizeof(cough_q), cough_make, cough_draw, 0);
    // and spits a few blobs of burning fuel that fall short
    px_looped(t, DUR, 5, SEED + 350, sizeof(blob_q), blob_make, blob_draw, 0);
    {
        float u = px_wrap(t, DUR), a = u - COUGH;
        if (a > 0 && a < 0.7f) px_smoke_puff(8 + a * 20, -a * 18, 1 - a / 0.7f, 3, SMOKE, 0, 0.8f);
    }

    // light: the pilot, the stream, the burning tip
    pp_glow(2, 0, 34 * pk, GLOW, 0.8f * pk);
    pp_glow(2, 0, 9, PILOT[2], 0.45f * pk);
    for (float d = 8; d <= L; d += 8) pp_glow(d, cy(d), 12 + d * 0.16f, GLOW, 0.3f * flow(t - d / V));
    pp_glow(L, cy(L) - 10, 52, GLOW, 0.34f * flow(t - L / V));
}

const px_effect_t px_fx_flamethrower = {
    .name = "flamethrower", .kind = "fire", .w = 184, .h = 104, .ox = 30, .oy = 60, .duration = DUR, .loop = 1, .bg = PX_BG_DARK,
    .draw = draw,
};
