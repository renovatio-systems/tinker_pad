// Dirt explosion: a buried charge goes off: a flash under the floor, a V of dirt clods and grit thrown high, a brown
// dust plume that billows and settles, and a crater left behind.
// Ported from pixelfx/fx/explosions/dirt-explosion.js (Patch, MIT; the earth recipe is adapted from Sprite Fusion's
// open-source explosion, MIT, Copyright (c) 2026 Hugo Duprez).
#include <math.h>
#include <string.h>

#include "px_core.h"
#include "px_explosion.h"
#include "px_paint.h"
#include "px_shapes.h"
#include "px_sim.h"
#include "pixelfx.h"

#define DUR 3.6f
#define SEED 3
#define SIZE_W 260
#define SIZE_H 240
#define ORIGIN_X 130
#define ORIGIN_Y 206
#define X0 (-ORIGIN_X + 3)
#define X1 (SIZE_W - ORIGIN_X - 3)
#define Y0 (-ORIGIN_Y + 3)
#define Y1 (SIZE_H - ORIGIN_Y - 3)
#define RNG (&px_ps_shared.R)

// the earth ramp (dark to bright), the fire ramp (8), and the colours the clods and dust take
static const px_col E[7] = {PX_HEX(0x1c1610), PX_HEX(0x33281c), PX_HEX(0x4f3f2c), PX_HEX(0x6e5a40), PX_HEX(0x927a58), PX_HEX(0xb89f78), PX_HEX(0xdcc8a2)};
static const px_col F[8] = {PX_HEX(0x4a1712), PX_HEX(0xc9281f), PX_HEX(0xf2561d), PX_HEX(0xff8a2a), PX_HEX(0xffc23d), PX_HEX(0xffe26b), PX_HEX(0xfff3a6), PX_WHITE};
// a random index into n entries, the way the original's R.pick does it
static int px_int_pick(int n) { return (int)floorf(px_next(RNG) * n); }

static px_col DUST, SOIL, DARK;
static px_stone_t CLOD;
static px_col GRIT7[7]; // the fountain's grit colours: E1, E2, E2, E3, E3, E4, E5
static px_bits CLODS;
static px_lights LIGHTS;
static float t_;
static px_col ROCK_TAIL[4];

static void start(void) {
    px_ps_init(&px_ps_shared, SEED, 0, (px_col[4]){F[6], F[5], F[3], F[2]});
    // the palette mixes of the original: mix(E4, rgb(150,140,150), .2), mix(E3, rgb(90,80,90), .2), mix(E2, rgb(60,52,60), .3)
    DUST = px_mix(E[4], PX_RGB(150, 140, 150), 0.2f);
    SOIL = px_mix(E[3], PX_RGB(90, 80, 90), 0.2f);
    DARK = px_mix(E[2], PX_RGB(60, 52, 60), 0.3f);
    CLOD.light = E[5];
    CLOD.body = E[3];
    CLOD.shade = E[2];
    CLOD.dust = E[3];
    GRIT7[0] = E[1]; GRIT7[1] = E[2]; GRIT7[2] = E[2]; GRIT7[3] = E[3]; GRIT7[4] = E[3]; GRIT7[5] = E[4]; GRIT7[6] = E[5];
    px_bits_init(&CLODS, 0);
    memset(&LIGHTS, 0, sizeof LIGHTS);
    t_ = 0;
    ROCK_TAIL[0] = E[2];
    ROCK_TAIL[1] = E[4];
    ROCK_TAIL[2] = E[5];
    ROCK_TAIL[3] = E[6];

    px_lights_add(&LIGHTS, 0, -10, 56, F[4], 0.7f, 0.22f);
    px_lights_add(&LIGHTS, 0, -4, 26, PX_WHITE, 0.6f, 0.06f);
    // the charge: a few sparks out of the hole
    for (int i = 0; i < 14; i++) {
        float a = -(float)M_PI / 2 + px_range(RNG, -0.7f, 0.7f), sp = px_range(RNG, 160, 320);
        float life = px_range(RNG, 0.15f, 0.35f);
        px_ps_spawn(&px_ps_shared, PK_SPARK, 0, -2, cosf(a) * sp, sinf(a) * sp, life, PX_WHITE, 1, 0, 0);
    }
    // the fountain: grit in a V, clods thrown high, a few pebbles
    for (int i = 0; i < 300; i++) {
        float side = px_sign(RNG);
        float a = -(float)M_PI / 2 + side * px_range(RNG, 0.05f, 0.62f);
        float sp = px_range(RNG, 150, 470) * (1 - 0.3f * fabsf(a + (float)M_PI / 2));
        float x = px_range(RNG, -4, 4);
        float life = px_range(RNG, 1.2f, 2.2f);
        px_col c = GRIT7[px_int_pick(7)];
        float sg = px_chance(RNG, 0.45f) ? 2 : 1;
        float delay = px_range(RNG, 0, 0.06f);
        px_ps_spawn(&px_ps_shared, PK_GRIT, x, -1, cosf(a) * sp, sinf(a) * sp, life, c, sg, delay, 0);
    }
    for (int i = 0; i < 30; i++) {
        float side = px_sign(RNG);
        float a = -(float)M_PI / 2 + side * px_range(RNG, 0.1f, 0.6f), sp = px_range(RNG, 200, 430);
        float x = px_range(RNG, -5, 5);
        float life = px_range(RNG, 2.2f, 3);
        float ang = px_range(RNG, 0, PX_TAU), va = px_range(RNG, -12, 12);
        float s = i < 12 ? px_range(RNG, 2.6f, 3.8f) : px_range(RNG, 1.4f, 2.4f);
        px_bits_add(&CLODS, x, -2, cosf(a) * sp, sinf(a) * sp, 1, 0.35f, 0.25f, life, ang, va, s);
    }
    // the dust: a plume punched straight up, two lobes riding the V, and a skirt rolling out along the floor
    for (int i = 0; i < 22; i++) {
        float x = px_range(RNG, -7, 7), y = -px_range(RNG, 2, 12), vx = px_range(RNG, -25, 25), vy = -px_range(RNG, 70, 180);
        float life = px_range(RNG, 1.8f, 2.6f);
        px_col c = px_chance(RNG, 0.6f) ? SOIL : DUST;
        float size = px_range(RNG, 9, 14), delay = px_range(RNG, 0, 0.14f);
        px_ps_spawn(&px_ps_shared, PK_SMOKE, x, y, vx, vy, life, c, size, delay, PF_BIG);
    }
    for (int i = 0; i < 14; i++) {
        float side = px_sign(RNG);
        float a = -(float)M_PI / 2 + side * px_range(RNG, 0.35f, 0.6f), sp = px_range(RNG, 110, 210);
        float x = side * px_range(RNG, 2, 8), y = -px_range(RNG, 2, 8);
        float life = px_range(RNG, 1.6f, 2.4f);
        px_col c = px_chance(RNG, 0.5f) ? SOIL : DUST;
        float size = px_range(RNG, 8, 12), delay = px_range(RNG, 0.02f, 0.1f);
        px_ps_spawn(&px_ps_shared, PK_SMOKE, x, y, cosf(a) * sp, sinf(a) * sp, life, c, size, delay, PF_BIG);
    }
    for (int i = 0; i < 16; i++) {
        float s = px_sign(RNG);
        float x = s * px_range(RNG, 4, 16), y = -px_range(RNG, 1, 5), vx = s * px_range(RNG, 70, 200), vy = -px_range(RNG, 2, 12);
        float life = px_range(RNG, 1.4f, 2.2f), size = px_range(RNG, 6, 9), delay = px_range(RNG, 0.02f, 0.1f);
        px_ps_spawn(&px_ps_shared, PK_SMOKE, x, y, vx, vy, life, DUST, size, delay, PF_BIG);
    }
    // dark soil thrown up with it, heavier and lower
    for (int i = 0; i < 8; i++) {
        float x = px_range(RNG, -8, 8), y = -px_range(RNG, 2, 8), vx = px_range(RNG, -40, 40), vy = -px_range(RNG, 40, 110);
        float life = px_range(RNG, 1.2f, 1.8f), size = px_range(RNG, 6, 9), delay = px_range(RNG, 0, 0.05f);
        px_ps_spawn(&px_ps_shared, PK_SMOKE, x, y, vx, vy, life, DARK, size, delay, 0);
    }
}

static void step(double dt) {
    float fdt = (float)dt;
    t_ += fdt;
    for (int i = 0; i < CLODS.n; i++) CLODS.list[i].pvy = CLODS.list[i].vy;
    px_bits_update(&CLODS, fdt);
    // clods thud down: a puff of dust and a spray of crumbs where they land, the big ones break up
    for (int i = CLODS.n - 1; i >= 0; i--) {
        px_bit *b = &CLODS.list[i];
        if (b->x < X0 + 4 || b->x > X1 - 4) {
            memmove(b, b + 1, (size_t)(CLODS.n - i - 1) * sizeof *b);
            CLODS.n--;
            continue;
        }
        int landed = (b->pvy > 0 && b->vy <= 0) || (b->rest && !b->thud);
        if (!landed || b->pvy < 80) {
            if (b->rest) b->thud = 1;
            continue;
        }
        b->thud = b->rest;
        int nd = 2 + (int)px_round(b->s);
        for (int j = 0; j < nd; j++) {
            float x = b->x + px_range(RNG, -2, 2);
            float vx = px_sign(RNG) * px_range(RNG, 15, 55);
            float vy = -px_range(RNG, 4, 22);
            float life = px_range(RNG, 0.35f, 0.7f);
            float size = px_range(RNG, 1.6f, 1.2f + b->s);
            px_ps_spawn(&px_ps_shared, PK_DUST, x, -0.5f, vx, vy, life, DUST, size, 0, 0);
        }
        int ng = (int)px_round(b->s * 3);
        for (int j = 0; j < ng; j++) {
            float vx = px_range(RNG, -70, 70), vy = -px_range(RNG, 40, 140), life = px_range(RNG, 0.8f, 1.4f);
            int pick = px_int_pick(3);
            px_col c = pick == 0 ? E[2] : pick == 1 ? E[3] : E[4];
            px_ps_spawn(&px_ps_shared, PK_GRIT, b->x, -1, vx, vy, life, c, 1, 0, 0);
        }
        if (b->s > 2.2f && b->pvy > 200) b->s *= 0.6f;
    }
    px_ps_update(&px_ps_shared, fdt);
    px_ps_cull(&px_ps_shared, X0, Y0, X1, Y1);
    px_fade_edges(&px_ps_shared, X0, X1, 24, Y1);
    px_lights_update(&LIGHTS, fdt);
}

static void draw(float unused) {
    (void)unused;
    const float t = t_;
    // back: the crater, the far half of the band, the dust behind
    px_crater(E, 7, 0, 28, px_ease_out_cubic(fminf(1, t / 0.12f)), 1 - px_smooth(DUR - 0.7f, DUR - 0.1f, t));
    float k = t / 0.45f;
    if (k < 1) px_band(0, 0.5f, 90 * px_ease_out_cubic(k), 0.16f, fmaxf(1, 3 * (1 - k)), 1.1f - k, ROCK_TAIL, 1, 0);
    px_dirt(&px_ps_shared, 1);
    // front: the near half of the band, the flash out of the ground, the clods, the dust, the light on the floor
    if (k < 1) px_band(0, 0.5f, 90 * px_ease_out_cubic(k), 0.16f, fmaxf(1, 3 * (1 - k)), 1.1f - k, ROCK_TAIL, 2, 0);
    if (t < 0.09f) px_dome(F, 0, 15 * (1 - t * 3), 1 - t / 0.09f);
    for (int i = 0; i < CLODS.n; i++) px_rock(&CLODS.list[i], &CLOD, F);
    px_dirt(&px_ps_shared, 0);
    px_pool(0, 1, 60, 10, F[3], 0.5f * fmaxf(0, 1 - t / 0.3f));
    px_lights_draw(&LIGHTS);
}

const px_effect_t px_fx_dirt_explosion = {
    .name = "dirt explosion", .kind = "explosion", .w = SIZE_W, .h = SIZE_H, .ox = ORIGIN_X, .oy = ORIGIN_Y, .duration = DUR,
    .loop = 0, .bg = PX_BG_GROUND, .draw = draw, .start = start, .step = step,
};
