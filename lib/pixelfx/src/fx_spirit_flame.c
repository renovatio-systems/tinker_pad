// Spirit flame: a cold ghost fire: a teardrop of flame with a wave climbing it, a hollow heart, bright strands drifting
// up through it, curls breaking off the tips and cold sparks that twinkle.
// Ported from pixelfx/fx/fire/spirit-flame.js (Patch, MIT).
// Parts adapted from Sprite Fusion's open-source pixel art VFX (https://www.spritefusion.com/pixel-art-vfx),
// MIT License, Copyright (c) 2026 Hugo Duprez.
#include <math.h>
#include <stdlib.h>

#include "px_core.h"
#include "px_fire.h"
#include "pixelfx.h"

#define DUR 3.0f
#define SEED 7
// the cold teal ramp, hot first
static const px_col HOT[9] = {PX_HEX(0xffffff), PX_HEX(0xc8fff2), PX_HEX(0x7ef0dc), PX_HEX(0x2cc4b4), PX_HEX(0x16908e),
                              PX_HEX(0x0f5e6e), PX_HEX(0x0b3a52), PX_HEX(0x08203a), PX_HEX(0x040a16)};

// inverted layers: the rim burns brightest, a teal band inside it, a dark hollow heart, a pale core low down
static const px_layer GHOST[5] = {{1, 1, 1}, {0.8f, 0.92f, 3}, {0.6f, 0.78f, 6}, {0.3f, 0.42f, 2}, {0.14f, 0.22f, 0}};

static float g_t, g_ph, g_lean;
static px_N g_N;

// the wave: it climbs the flame twice a loop, growing toward the tip, and the whole flame leans with a slow drift
static float wave(float v, float r, float k) {
    return (sinf(r * 0.24f - g_ph * PX_TAU * 2 + k) * 2.2f + sinf(r * 0.11f - g_ph * PX_TAU + k * 0.5f) * 3.2f) * v * v + g_lean * v * v;
}
// the three centre lines a tongue can follow: the body, a wisp on the left and a wisp on the right
static float centre(int which, float v, float r) {
    const float ph = g_ph;
    if (which == 1) return wave(v, r, 2.1f) - 6 * v * v + 3 * sinf(v * 5 - ph * PX_TAU * 2) * v;
    if (which == 2) return wave(v, r, -1.8f) + 6 * v * v - 3 * sinf(v * 5 - ph * PX_TAU * 2 + 1) * v;
    return wave(v, r, 0);
}

// a tongue whose centre line carries a wave climbing it: drawn row by row in layers like a fire tongue
static void ghost_tongue(float x, float y, float h, float w, int which, int n, float jit) {
    for (int li = 0; li < 5; li++) {
        float lw = GHOST[li].w, lh = GHOST[li].h;
        px_col c = HOT[GHOST[li].ri];
        float L = h * lh;
        for (int r = 0; r <= (int)floorf(L); r++) {
            float u = r / fmaxf(1, L), v = r / h;
            // a teardrop: round at the bottom, swelling, then drawn out thin
            float half = w * lw * powf(1 - u, 0.75f) * fminf(1, (r + 1.5f) / 4) + px_N_at(&g_N, 6, n, r * 0.4f) * jit * u;
            if (half < 0.3f) continue;
            float cx = x + centre(which, v, (float)r), Y = px_round(y - r);
            for (int px = (int)px_round(cx - half), x1 = (int)px_round(cx + half); px <= x1; px++) pp_px((float)px, Y, c);
        }
    }
}

static float g_y0, g_H0;
typedef struct { float life, x, y, vx, vy, s, a, w; } curl_q;
static void curl_make(px_rng *r, int i, void *vq) {
    (void)i;
    curl_q *q = vq;
    q->x = px_range(r, -4, 4);
    q->y = -g_H0 * px_range(r, 0.55f, 0.95f);
    q->vx = px_range(r, -7, 7);
    q->vy = -px_range(r, 10, 22);
    q->life = px_range(r, 1, 1.9f);
    q->s = px_range(r, 1.4f, 2.8f);
    q->a = px_range(r, 0, PX_TAU);
    q->w = px_range(r, 2, 3.5f);
}
static void curl_draw(const void *vq, float age, int i, void *c) {
    (void)i; (void)c;
    const curl_q *q = vq;
    float d[4];
    px_drift(q->x + wave(0.9f, 26, 0) * 0.5f, q->y + g_y0, q->vx, q->vy, age, 0, -6, 1.2f, 0.6f, d);
    float k = 1 - age / q->life, cx = d[0] + sinf(age * q->w + q->a) * 3 * (age + 0.2f), a = fminf(1, age * 5) * k;
    pp_soft(cx, d[1], q->s * (0.8f + age * 0.8f), HOT[4], 0.35f * a);
    pp_soft(cx - 0.4f, d[1] - 0.6f, q->s * 0.5f * (0.8f + age * 0.5f), HOT[2], 0.4f * a * k);
    pp_glow(cx, d[1], 6, HOT[3], 0.15f * a);
}

typedef struct { float life, x, y, vx, vy, a; } spark_q;
static void spark_make(px_rng *r, int i, void *vq) {
    (void)i;
    spark_q *q = vq;
    q->x = px_range(r, -7, 7);
    q->y = -px_range(r, 4, 28);
    q->vx = px_range(r, -12, 12);
    q->vy = -px_range(r, 14, 34);
    q->life = px_range(r, 0.9f, 1.8f);
    q->a = px_range(r, 0, PX_TAU);
}
static void spark_draw(const void *vq, float age, int i, void *c) {
    (void)i; (void)c;
    const spark_q *q = vq;
    float d[4];
    px_drift(q->x, q->y + g_y0, q->vx, q->vy, age, 0, -10, 1.2f, 1.2f, d);
    float k = 1 - age / q->life, tw = 0.5f + 0.5f * sinf(age * 14 + q->a), sx = d[0] + sinf(age * 3 + q->a) * 3, y = d[1];
    if (k * (0.4f + 0.6f * tw) < 0.2f) return;
    pp_px(sx, y, tw > 0.7f && k > 0.5f ? HOT[0] : k > 0.5f ? HOT[1] : HOT[3]);
    if (tw > 0.85f && k > 0.6f) { pp_px(sx - 1, y, HOT[3]); pp_px(sx + 1, y, HOT[3]); pp_px(sx, y - 1, HOT[3]); pp_px(sx, y + 1, HOT[3]); }
    pp_glow(sx, y, 4, HOT[2], 0.3f * k);
}

static void draw(float t) {
    g_t = t;
    g_N.D = DUR; g_N.t = t; g_N.k = 1;
    const px_N *N = &g_N;
    const float ph = t / DUR;
    g_ph = ph;
    px_col COLD = px_mix(HOT[3], PX_WHITE, 0.15f);
    float bob = sinf(ph * PX_TAU) * 1.5f;
    g_lean = px_N_at(N, 0.67f, SEED + 2, 0) * 3;
    float H0 = 44 * (0.92f + 0.08f * px_N_at(N, 1.3f, SEED + 3, 0)), y0 = bob;
    g_H0 = H0; g_y0 = y0;

    // the glow it casts, cold and slow
    float br = 0.9f + 0.1f * px_N_at(N, 2, SEED + 4, 0);
    pp_glow(0, y0 - 16, 60, COLD, 0.36f * br);
    pp_glow(wave(0.5f, 20, 0) * 0.5f, y0 - 20, 26, HOT[2], 0.2f * br);
    // curls breaking off the tips and drifting up, thinning out
    px_looped(t, DUR, 40, SEED + 300, sizeof(curl_q), curl_make, curl_draw, 0);
    // two thin wisps trailing off the sides, then the body
    float wl = fmaxf(0, 0.25f + 0.55f * px_N_at(N, 1.7f, SEED + 6, 0)), wr = fmaxf(0, 0.25f + 0.55f * px_N_at(N, 1.7f, SEED + 7, 0));
    if (wl > 0.12f) ghost_tongue(-4, y0 - 4, H0 * wl, 2.4f, 1, SEED * 11 + 1, 0.5f);
    if (wr > 0.12f) ghost_tongue(4.2f, y0 - 4, H0 * wr, 2.4f, 2, SEED * 11 + 2, 0.5f);
    ghost_tongue(0, y0, H0, 8.6f, 0, SEED * 11, 0.6f);
    // bright strands drifting up through the hollow heart
    for (int k = 0; k < 2; k++) {
        for (int r = 4; r < H0 * 0.72f; r++) {
            float v = r / H0, x = wave(v, (float)r, 0) + sinf(r * 0.35f - ph * PX_TAU * 3 + k * PX_PI) * 2.2f * (1 - v);
            int on = sinf(r * 0.2f - ph * PX_TAU * 4 + k * 2) > 0.2f;
            if (on) pp_px(x, y0 - r, k ? HOT[2] : HOT[1]);
        }
    }
    // light along the body
    static const float VS[3] = {0.2f, 0.45f, 0.7f};
    for (int i = 0; i < 3; i++) pp_glow(wave(VS[i], H0 * VS[i], 0), y0 - H0 * VS[i], 12, HOT[2], 0.16f * br);
    // the pale heart breathing low in the flame
    pp_glow(0, y0 - 4, 9, HOT[1], 0.22f + 0.06f * px_N_at(N, 3, SEED + 5, 0));
    // cold sparks rising off it, twinkling
    px_looped(t, DUR, 34, SEED + 400, sizeof(spark_q), spark_make, spark_draw, 0);
}

const px_effect_t px_fx_spirit_flame = {
    .name = "spirit flame", .kind = "fire", .w = 80, .h = 124, .ox = 40, .oy = 94, .duration = DUR, .loop = 1, .bg = PX_BG_DARK,
    .draw = draw,
};
