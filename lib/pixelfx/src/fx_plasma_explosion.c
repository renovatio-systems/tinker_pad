// Plasma explosion: a blue-violet energy blast with no smoke: a white flash, a ball of plasma swelling into a thinning
// shell, shock rings in and out of depth, lightning arcs crackling off it.
// Ported from pixelfx/fx/explosions/plasma-explosion.js (Patch, MIT; the release and the arcs are adapted from Sprite
// Fusion's open-source energy, MIT, Copyright (c) 2026 Hugo Duprez).
// Parts adapted from Sprite Fusion's open-source pixel art VFX (https://www.spritefusion.com/pixel-art-vfx),
// MIT License, Copyright (c) 2026 Hugo Duprez.
#include <math.h>
#include <string.h>

#include "px_core.h"
#include "px_fire.h"
#include "px_paint.h"
#include "px_shapes.h"
#include "px_sim.h"
#include "pixelfx.h"

#define DUR 1.7f
#define SEED 7
#define BALL 0.55f
#define ORIGIN_X 112
#define ORIGIN_Y 100
#define SIZE_W 224
#define SIZE_H 200

// palette: #0a0828 #1a1c6e #2c3cc0 #4a7cf0 #7cc0ff #c8ecff #ffffff; accent: #1c0a30 #4a1a8c #8a3ce0 #c48cff #f0d8ff
static const px_col C[7] = {PX_HEX(0x0a0828), PX_HEX(0x1a1c6e), PX_HEX(0x2c3cc0), PX_HEX(0x4a7cf0), PX_HEX(0x7cc0ff), PX_HEX(0xc8ecff), PX_WHITE};
static const px_col V[5] = {PX_HEX(0x1c0a30), PX_HEX(0x4a1a8c), PX_HEX(0x8a3ce0), PX_HEX(0xc48cff), PX_HEX(0xf0d8ff)};

#define PS px_ps_shared
static px_lights lights;
static px_rng R;
static double t_;
static int seed_strike_count;

static float shell_r(float t) { return 5 + 30 * px_ease_out_cubic(px_clamp01((float)(t / BALL))); }

static void start(void) {
    R = px_rng_seed(SEED);
    px_col sparks[4] = {C[6], C[5], C[4], V[3]};
    px_ps_init(&PS, SEED, 0, sparks);
    memset(&lights, 0, sizeof lights);
    px_lights_add(&lights, 0, 0, 96, C[4], 1, 0.6f);
    px_lights_add(&lights, 0, 0, 40, PX_WHITE, 0.9f, 0.1f);
    px_lights_add(&lights, 0, 0, 70, V[2], 0.5f, 1.1f);
    static const px_col MOTE_PICK[4] = {C[6], C[5], C[4], V[3]}, FLAKE_PICK[3] = {C[5], V[3], V[4]};
    for (int i = 0; i < 46; i++) {
        float a = px_range(&R, 0, PX_TAU), sp = px_range(&R, 140, 360);
        float life = px_range(&R, 0.2f, 0.42f);
        px_col c = MOTE_PICK[(int)floorf(px_next(&R) * 4)];
        float size = px_range(&R, 0.7f, 1.1f);
        px_ps_spawn(&PS, PK_MOTE, cosf(a) * 4, sinf(a) * 4, cosf(a) * sp, sinf(a) * sp, life, c, size, 0, 0);
    }
    for (int i = 0; i < 26; i++) {
        float a = px_range(&R, 0, PX_TAU), sp = px_range(&R, 40, 140);
        float life = px_range(&R, 0.8f, 1.5f);
        px_col c = FLAKE_PICK[(int)floorf(px_next(&R) * 3)];
        float size = px_range(&R, 0.6f, 1.6f);
        px_ps_spawn(&PS, PK_FLAKE, cosf(a) * 10, sinf(a) * 10, cosf(a) * sp, sinf(a) * sp, life, c, size, 0, 0);
    }
    // the shared rng is used by the step; the arcs use their own rng per strike
    t_ = 0;
    seed_strike_count = 0;
}

static void step(double dt) {
    t_ += dt;
    const double t = t_;
    float fdt = (float)dt;
    // the shell sheds sparkles and motes as it thins
    if (t > 0.12 && t < 0.9 && px_chance(&R, 30 * fdt)) {
        float a = px_range(&R, 0, PX_TAU), r = shell_r((float)t);
        float vx = cosf(a) * px_range(&R, 10, 40), vy = sinf(a) * px_range(&R, 10, 40);
        float life = px_range(&R, 0.3f, 0.6f);
        px_col c = px_chance(&R, 0.5f) ? C[5] : V[4];
        float size = px_range(&R, 0.5f, 1.8f);
        px_ps_spawn(&PS, PK_STAR, cosf(a) * r, sinf(a) * r, vx, vy, life, c, size, 0, 0);
    }
    px_ps_update(&PS, fdt);
    px_ps_cull(&PS, -ORIGIN_X + 3, -ORIGIN_Y + 3, SIZE_W - ORIGIN_X - 3, SIZE_H - ORIGIN_Y - 3);
    px_lights_update(&lights, fdt);
}

// a ring on a tilted plane racing out round the blast: far half behind, near half in front
static void tilted(float t, int back) {
    float u = (float)((t - 0.03) / 0.5);
    if (u <= 0 || u >= 1) return;
    px_col ramp[4] = {V[1], V[2], C[4], C[5]};
    px_band(0, 4, 12 + 86 * px_ease_out_cubic(u), 0.28f, fmaxf(1, 4 * (1 - u)), 1.15f - u, ramp, back ? 1 : 2, u < 0.15f);
}

// one arc: a soft glow along it, a cyan halo line, a white core
static void arc(const px_pt *path, int n, float k) {
    if (k <= 0.05f) return;
    for (int i = 1; i < n; i++) {
        float ax = path[i - 1].x, ay = path[i - 1].y, bx = path[i].x, by = path[i].y;
        pp_glow_line(ax, ay, bx, by, 5, V[2], 0.18f * k);
        pp_line_alpha(ax + 1, ay, bx + 1, by, C[4], k * 0.8f);
        pp_line_alpha(ax, ay, bx, by, i < n * 0.6f ? PX_WHITE : C[5], fminf(1, k * 1.4f));
    }
}

typedef struct { float u, t, u2; } ball_t;
static px_col ball_shader(float x, float y, pp_out *o, void *ctx) {
    const ball_t *b = ctx;
    float t = b->t, u = b->u;
    float r = shell_r(t), hollow = px_smooth(0.35f, 1, u), boil = floorf(t * 20);
    float d = hypotf(x, y), a = atan2f(y, x), edge = r * (1 + 0.1f * px_noise(a * 3 + boil * 0.7f, 3));
    if (d > edge) return 0;
    float v = d / edge;
    if (v < hollow * 0.92f) return 0;
    // turbulent bands swirling round the heart, and bright filaments twisting through them
    float n = px_noise(a * 4 + d * 0.25f + boil * 0.5f, 5), w = v + n * 0.14f;
    int fil = fabsf(sinf(a * 5 + d * 0.32f - t * 14 + n * 2.5f)) < 0.1f;
    o->k = 0.25f * (1 - u);
    if (v > 0.9f) return V[2];
    if (fil && v > 0.3f) return u < 0.5f ? PX_WHITE : C[5];
    return w < 0.32f - u * 0.25f ? PX_WHITE : w < 0.52f ? C[5] : w < 0.72f ? C[4] : w < 0.86f ? (u < 0.5f ? C[3] : V[3]) : V[2];
}

static void draw(float t_arg) {
    (void)t_arg;
    const double t = t_;
    tilted((float)t, 1); // the tilted ring's far half, behind the ball
    // the ball: a white heart, cyan and blue bands, a violet rim boiling at the edge; it swells, then hollows out
    if (t < BALL) {
        float u = (float)(t / BALL), r = shell_r((float)t);
        ball_t b = {u, (float)t, 0};
        pp_shade(-r - 3, -r - 3, r + 3, r + 3, ball_shader, &b);
        pp_glow(0, 0, r * 1.6f + 6, C[4], 0.6f * (1 - u));
    }
    if (t < 0.07) pp_circle_c(0, 0, 9 - (float)t * 60, PX_WHITE);
    if (t < 0.25) {
        px_col fr[4] = {0, C[4], C[5], 0};
        px_flare(0, 0, 52 * powf(1 - (float)t / 0.25f, 1.3f), 1 - (float)t / 0.25f, fr, 4);
    }
    // shock rings: a fast bright one, a slower violet one
    float u1 = (float)(t / 0.42);
    if (u1 < 1) {
        float rr = 8 + 84 * px_ease_out_cubic(u1);
        pp_ring_c(0, 0, rr, fmaxf(1, 3 * (1 - u1)), u1 < 0.25f ? PX_WHITE : C[5], 1.15f - u1);
        pp_glow_ring(0, 0, rr, 5, C[4], 0.35f * (1 - u1));
    }
    float u2 = (float)((t - 0.06) / 0.6);
    if (u2 > 0 && u2 < 1) pp_ring_c(0, 0, 6 + 60 * px_ease_out_cubic(u2), fmaxf(1, 2 * (1 - u2)), V[3], 1.1f - u2);
    // arcs: lightning crackling out of the heart, re-struck every few frames, shorter as the charge runs out
    float left = 1 - px_smooth(0.15f, 0.85f, (float)t);
    int strike = (int)floorf((float)t * 18);
    if (left > 0) {
        px_rng r = px_rng3(SEED, strike, 17);
        int n = 2 + (int)px_round(4 * left);
        for (int i = 0; i < n; i++) {
            float a = px_range(&r, 0, PX_TAU), L = px_range(&r, 26, 58) * (0.45f + 0.55f * left);
            px_pt path[PX_BOLT_MAX];
            int np = px_bolt(&r, 0, 0, cosf(a) * L, sinf(a) * L, 0.28f, 4, path);
            arc(path, np, 0.8f * left);
            if (px_chance(&r, 0.5f)) {
                px_pt fk[3][PX_BOLT_MAX];
                int fn[3];
                px_forks(&r, path, np, 1, 14, 0.35f, 0.9f, fk, fn);
                arc(fk[0], fn[0], 0.5f * left);
            }
        }
        // and little arcs crawling over the shell
        float rs = shell_r((float)t);
        for (int i = 0; i < 3; i++) {
            float a = px_range(&r, 0, PX_TAU);
            float b = a + px_range(&r, 0.3f, 0.6f);
            px_pt path[PX_BOLT_MAX];
            int np = px_bolt(&r, cosf(a) * rs, sinf(a) * rs, cosf(b) * rs, sinf(b) * rs, 0.4f, 3, path);
            arc(path, np, 0.6f * left);
        }
    }
    tilted((float)t, 0);
    px_sim_draw(&PS, px_fire_hot, 0);
    px_sim_draw(&PS, px_fire_hot, 1);
    px_lights_draw(&lights);
}

const px_effect_t px_fx_plasma_explosion = {
    .name = "plasma explosion", .kind = "explosion", .w = SIZE_W, .h = SIZE_H, .ox = ORIGIN_X, .oy = ORIGIN_Y, .duration = DUR,
    .loop = 0, .bg = PX_BG_DARK, .draw = draw, .start = start, .step = step,
};
