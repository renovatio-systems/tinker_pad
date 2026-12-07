// Implosion: everything is sucked in. Streaks and grit rush inward, rings contract and a dark sphere collapses onto a
// crushed white point; a beat of stillness, then a sharp pop.
// Ported from pixelfx/fx/explosions/implosion.js (Patch, MIT; the gathering streaks and the release are adapted from
// Sprite Fusion's open-source energy charge, MIT, Copyright (c) 2026 Hugo Duprez).
#include <math.h>
#include <string.h>

#include "px_core.h"
#include "px_fire.h"
#include "px_paint.h"
#include "px_sim.h"
#include "pixelfx.h"

#define DUR 1.65f
#define SEED 2
#define SUCK 0.8f
#define STILL 1.02f
#define ORIGIN_X 104
#define ORIGIN_Y 92
#define SIZE_W 208
#define SIZE_H 184

static const px_col C2 = PX_HEX(0x3a2470), C3 = PX_HEX(0x6a44c0),
                    C4 = PX_HEX(0xa080f0), C5 = PX_HEX(0xd8c8ff), C6 = PX_WHITE;
static const px_col VOID_ = PX_HEX(0x05040a);

#define PS px_ps_shared
#define GRIT_N 70
typedef struct { float a, d, t0, T, spin; px_col c; } grit_t;
static grit_t grit[GRIT_N];
static px_lights lights;
static px_rng R;
static double t_;
static int popped;

static void start(void) {
    R = px_rng_seed(SEED);
    px_col sparks[4] = {C6, C5, C4, C3};
    px_ps_init(&PS, SEED, 0, sparks);
    memset(&lights, 0, sizeof lights);
    // grit pulled in: specks that spiral toward the middle, faster and faster (the original's order of random draws)
    static const px_col GRIT_PICK[5] = {C2, C3, C4, PX_HEX(0x4a4458), PX_HEX(0x6e6880)};
    for (int i = 0; i < GRIT_N; i++) {
        grit_t *g = &grit[i];
        float t0 = px_range(&R, 0, 0.4f);
        g->a = px_range(&R, 0, PX_TAU);
        g->d = px_range(&R, 40, 86);
        g->t0 = t0;
        g->T = px_range(&R, 0.3f, SUCK - 0.04f - t0);
        float sgn = px_sign(&R);
        g->spin = sgn * px_range(&R, 0.6f, 1.6f);
        g->c = GRIT_PICK[(int)floorf(px_next(&R) * 5)];
    }
    t_ = 0;
    popped = 0;
}

static void cull(px_particles *ps, float x0, float y0, float x1, float y1) {
    int j = 0;
    for (int i = 0; i < ps->n; i++) {
        px_particle *q = &ps->list[i];
        if (q->x < x0 || q->x > x1 || q->y < y0 || q->y > y1) continue;
        ps->list[j++] = *q;
    }
    ps->n = j;
}

static void step(double dt) {
    t_ += dt;
    const double t = t_;
    if (t < SUCK - 0.26) {
        // streaks of light rushing in from all round, accelerating, more of them as it goes
        float k = (float)(t / SUCK);
        int nn = 1 + (int)floorf(k * 4);
        for (int n = 0; n < nn; n++) {
            if (!px_chance(&R, 0.9f)) continue;
            float a = px_range(&R, 0, PX_TAU), D = px_range(&R, 34, 82) * (1 - 0.3f * k), T = px_range(&R, 0.14f, 0.24f);
            float v = (D * 3) / (expf(3 * T) - 1);
            px_col c = px_chance(&R, 0.5f) ? C5 : C4;
            px_ps_spawn(&PS, PK_STREAK, cosf(a) * D, sinf(a) * D, -cosf(a) * v, -sinf(a) * v, T, c, 1, 0, 0);
        }
        // vapour drawn in along the way
        if (px_chance(&R, 14 * (float)dt)) {
            float a = px_range(&R, 0, PX_TAU), D = px_range(&R, 50, 80);
            float life = px_range(&R, 0.4f, 0.6f), size = px_range(&R, 3, 5);
            px_ps_spawn(&PS, PK_VAPOUR, cosf(a) * D, sinf(a) * D, -cosf(a) * 90, -sinf(a) * 90, life, C3, size, 0, 0);
        }
    }
    if (!popped && t >= STILL) {
        popped = 1;
        px_lights_add(&lights, 0, 0, 90, C4, 1, 0.4f);
        px_lights_add(&lights, 0, 0, 30, C6, 0.9f, 0.08f);
        for (int i = 0; i < 34; i++) {
            float a = px_range(&R, 0, PX_TAU), sp = px_range(&R, 120, 330);
            // the original draws: kind (a chance), life, colour (a pick), size
            px_kind kind = px_chance(&R, 0.6f) ? PK_MOTE : PK_STAR;
            float life = px_range(&R, 0.2f, 0.45f);
            px_col pick[3] = {C6, C5, C4};
            px_col c = pick[(int)floorf(px_next(&R) * 3)];
            float size = px_range(&R, 0.8f, 1.8f);
            px_ps_spawn(&PS, kind, 0, 0, cosf(a) * sp, sinf(a) * sp, life, c, size, 0, 0);
        }
    }
    px_ps_update(&PS, (float)dt);
    cull(&PS, -ORIGIN_X + 3, -ORIGIN_Y + 3, SIZE_W - ORIGIN_X - 3, SIZE_H - ORIGIN_Y - 3);
    px_lights_update(&lights, (float)dt);
}

typedef struct { px_col c; } line_ctx;
static px_col grit_line(float u, void *ctx) { const grit_t *g = ctx; return u < 0.5f ? px_mix(g->c, VOID_, 0.4f) : g->c; }

static void draw(float t_arg) {
    (void)t_arg;
    const double t = t_;
    float k = px_clamp01((float)(t / SUCK));
    if (t < STILL) {
        // the void: a dark sphere edged with light, collapsing onto the core
        float vr = 64 * (1 - px_ease_in_cubic(k)) + 3;
        if (k < 1) {
            pp_disc_c(0, 0, vr, VOID_, 0.35f + 0.35f * k);
            pp_ring_c(0, 0, vr + 1, 1, k < 0.5f ? C3 : C4, 0.5f + 0.5f * k);
            pp_glow_ring(0, 0, vr, 5, C4, 0.18f + 0.3f * k);
        }
        // rings pulled in after it, one after another, brighter as they go
        for (int i = 0; i < 4; i++) {
            float u = (float)((t - i * 0.17) / 0.34);
            if (u <= 0 || u >= 1) continue;
            float r = (70 - i * 8) * (1 - u * u) + 2;
            pp_ring_c(0, 0, r, u > 0.7f ? 2 : 1, u > 0.6f ? C5 : C3, 0.4f + 0.6f * u);
        }
        // the grit, spiralling in
        for (int i = 0; i < GRIT_N; i++) {
            const grit_t *g = &grit[i];
            float u = (float)((t - g->t0) / g->T);
            if (u <= 0 || u >= 1) continue;
            float d = g->d * (1 - px_ease_in_cubic(u)), a = g->a + g->spin * u * u * 2;
            float x = cosf(a) * d, y = sinf(a) * d;
            float dd = d + 4 * u * u + 0.5f;
            float x2 = cosf(a - g->spin * 0.1f) * dd, y2 = sinf(a - g->spin * 0.1f) * dd;
            pp_line_fn(x2, y2, x, y, grit_line, (void *)g);
        }
        // the core: growing hotter as it's crushed, then a white point trembling in the stillness
        int still = t > SUCK;
        float jit = still ? ((((int)floor(t * 40)) % 2) ? 0.5f : -0.5f) : 0;
        float cr = still ? 1.6f : 1 + 3.5f * (1 - k) * k * 4;
        pp_disc_c(jit, 0, cr + 3.5f, VOID_, 0.85f);
        pp_circle_c(jit, 0, cr + 1.2f, C4);
        pp_circle_c(jit, 0, cr, C6);
        pp_glow(0, 0, 10 + 26 * k, C4, 0.3f + 0.5f * k);
        if (still) pp_glow(0, 0, 8, C6, (float)(0.4 + 0.2 * sin(t * 60)));
    } else {
        // the pop: a white point bursting, a cross flare, a fast thin ring and a slower one
        float q = (float)((t - STILL) / 0.5), e = px_ease_out_cubic(px_clamp01(q));
        if (q < 0.08f) pp_circle_c(0, 0, 6 * (1 - q / 0.08f) + 1, C6);
        if (q < 0.35f) {
            float L = (1 - q / 0.35f) * 34 + 3;
            for (int i = 0; i < 4; i++) {
                float a = (i * PX_TAU) / 4 + (float)M_PI / 4;
                for (float d = 0; d <= L; d += 0.5f)
                    pp_dot(cosf(a) * d, sinf(a) * d, d < L * 0.4f ? C6 : C5, d < L * 0.7f ? 1 : 1 - (d / L - 0.7f) / 0.3f);
            }
            for (int i = 0; i < 4; i++) {
                float a = (i * PX_TAU) / 4 + (float)M_PI / 4 + (float)M_PI / 4;
                for (float d = 0; d <= L * 0.45f; d += 0.5f) pp_dot(cosf(a) * d, sinf(a) * d, C5, 1 - d / (L * 0.45f));
            }
        }
        if (q < 1) {
            pp_ring_c(0, 0, 4 + 74 * e, fmaxf(1, 2.5f * (1 - q)), q < 0.2f ? C6 : C5, 1.15f - q);
            pp_ring_c(0, 0, 2 + 40 * px_ease_out_cubic(px_clamp01(q * 1.4f)), 1, C4, 1 - q);
        }
        if (q < 0.6f) pp_sparkle(0, 0, 5 * (1 - q / 0.6f), C6, C5, 0.6f);
    }
    px_sim_draw(&PS, px_fire_hot, 0);
    px_sim_draw(&PS, px_fire_hot, 1);
    px_lights_draw(&lights);
}

const px_effect_t px_fx_implosion = {
    .name = "implosion", .kind = "explosion", .w = SIZE_W, .h = SIZE_H, .ox = ORIGIN_X, .oy = ORIGIN_Y, .duration = DUR,
    .loop = 0, .bg = PX_BG_DARK, .draw = draw, .start = start, .step = step,
};
