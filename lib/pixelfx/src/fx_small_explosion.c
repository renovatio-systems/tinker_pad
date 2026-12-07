// Small explosion: a ground blast. A white flash and shock rings, fire puffs that cool into a rolling smoke column,
// sparks, burning brands that land and keep burning, tumbling rocks and a glowing scorch on the floor.
// Ported from pixelfx/fx/explosions/small-explosion.js (Patch, MIT; the particle recipe is adapted from Sprite Fusion's
// open-source explosion, MIT, Copyright (c) 2026 Hugo Duprez).
#include <math.h>
#include <string.h>

#include "px_core.h"
#include "px_explosion.h"
#include "px_paint.h"
#include "px_shapes.h"
#include "px_sim.h"
#include "pixelfx.h"

#define DUR 5.4f
#define SEED 7
#define SIZE_W 300
#define SIZE_H 240
#define ORIGIN_X 150
#define ORIGIN_Y 196
#define S 1.0f
#define RAD (18.0f * S)
#define POWER (0.9f * 1.0f) // 0.9 * size^0.8, size 1
#define EARTH 1.6f
#define Y (-RAD * 0.3f)
#define MAX_RINGS 4
#define MAX_FLASH 2
#define MAX_BLAZES 24
#define MAX_LIGHTS 8
#define RNG (&px_ps_shared.R)

// the palette (dark to white) and the stone
static const px_col F[8] = {PX_HEX(0x4a1712), PX_HEX(0xc9281f), PX_HEX(0xf2561d), PX_HEX(0xff8a2a), PX_HEX(0xffc23d), PX_HEX(0xffe26b), PX_HEX(0xfff3a6), PX_WHITE};
static const px_col WARM = PX_RGB(255, 176, 96), SOOT = PX_HEX(0x0d0a12), SOOT2 = PX_HEX(0x17121d);
static const px_col DUST_SMOKE_DARK = PX_RGB(34, 29, 38), DUST_SHADE = PX_RGB(150, 140, 150);
// FIRE_RAMP of sim.js: white-hot to smouldering
static const px_col FIRE_RAMP[9] = {PX_WHITE, PX_HEX(0xfff3a6), PX_HEX(0xffe26b), PX_HEX(0xffc23d), PX_HEX(0xff8a2a), PX_HEX(0xf2561d), PX_HEX(0xc9281f), PX_HEX(0x8a1f17), PX_HEX(0x4a1712)};
// the scorch's heat: the palette reversed, white-hot first
static px_col HEAT[8];

typedef struct { float r, life, max; } flash_t;
typedef struct { float r0, r1, life, max, thick; px_col c; } ring_t;

static px_particles *PS = &px_ps_shared;
static px_bits ROCKS;
static px_blazes BL;
static px_lights LIGHTS;
static px_stone_t ST;
static flash_t flashes[MAX_FLASH];
static int nflash;
static ring_t rings[MAX_RINGS];
static int nring;
static float t_;

static void on_land(float x, float y) {
    float life = px_range(RNG, 0.9f, 1.5f);
    float power = px_range(RNG, 0.55f, 0.85f);
    px_blazes_add(&BL, x, y - 0.25f, life, power);
}

// the floor under the blast (scorch of this effect: no cracks, three rows, ry 4)
static void scorch(float t, float rx0, float cool, float fade) {
    if (fade <= 0) return;
    const int n = 8, rows = 3;
    float rx = rx0 * fminf(1, t / 0.08f), ry = 4;
    for (int y = 0; y < rows; y++)
        for (int x = (int)floorf(-rx); x <= (int)ceilf(rx); x++) {
            float dx = (x + 0.5f) / rx, dy = (y + 0.5f) / ry, d = sqrtf(dx * dx + dy * dy);
            if (d > 1) continue;
            float k = px_rand2(x * 31 + y, 3), T = powf(px_clamp01(1 - t / cool), 1.4f) * (1.25f - d) - k * 0.35f;
            if (T > 0.06f) {
                int i = (int)floorf((1 - fminf(1, T)) * (n - 1));
                px_col c = HEAT[i < 0 ? 0 : i > n - 1 ? n - 1 : i];
                pp_dot((float)x, (float)y, c, fade);
                if ((x & 3) == 0) pp_glow(x + 0.5f, (float)y, 6, c, 0.18f * T * fade);
            } else pp_dot((float)x, (float)y, d < 0.5f ? SOOT : SOOT2, (d < 0.95f - k * 0.3f ? 1 : 1 - d) * fade);
        }
}

static void start(void) {
    px_ps_init(PS, SEED, 0, (px_col[4]){F[6], F[5], F[3], F[2]});
    PS->on_land = on_land;
    memset(&BL, 0, sizeof BL);
    BL.ps = PS;
    px_bits_init(&ROCKS, 0);
    memset(&LIGHTS, 0, sizeof LIGHTS);
    for (int i = 0; i < 8; i++) HEAT[i] = F[7 - i];
    ST.light = px_mix(px_scale(PX_HEX(0x4a3f69), 1.35f), PX_WHITE, 0.08f);
    ST.body = PX_HEX(0x4a3f69);
    ST.shade = px_scale(PX_HEX(0x4a3f69), 0.64f);
    ST.dust = px_mix(px_scale(PX_HEX(0x4a3f69), 1.2f), DUST_SHADE, 0.3f);
    t_ = 0;
    nflash = 0;
    nring = 0;

    // the fireball: a flash, two shock rings, a warm light and a white heart of light
    flashes[nflash++] = (flash_t){RAD * 1.05f, 0.06f, 0.06f};
    rings[nring++] = (ring_t){RAD * 0.45f, RAD * 2.7f, 0.34f, 0.34f, 3, F[5]};
    rings[nring++] = (ring_t){RAD * 0.3f, RAD * 1.6f, 0.22f, 0.22f, 1.8f, F[3]};
    px_lights_add(&LIGHTS, 0, Y, RAD * 3.4f, WARM, 0.6f * POWER, 0.7f);
    px_lights_add(&LIGHTS, 0, Y, RAD * 1.6f, PX_WHITE, 0.6f, 0.08f);

    float a, d, sp, x, y, vx, vy, life, size, delay;
    int flag;
    for (int i = 0; i < 5; i++) {
        x = px_range(RNG, -2.5f, 2.5f);
        y = Y + px_range(RNG, -2.5f, 2.5f);
        vx = px_range(RNG, -20, 20);
        vy = px_range(RNG, -40, -10);
        life = px_range(RNG, 0.18f, 0.3f);
        size = px_range(RNG, RAD * 0.4f, RAD * 0.55f);
        px_ps_spawn(PS, PK_FIRE, x, y, vx, vy, life, 0, size, 0, 0);
    }
    for (int i = 0; i < (int)px_round(28 * POWER); i++) {
        a = px_range(RNG, 0, PX_TAU);
        d = px_range(RNG, 0, RAD * 0.55f);
        sp = px_range(RNG, 40, 210) * POWER;
        life = px_range(RNG, 0.55f, 1.15f);
        size = px_range(RNG, RAD * 0.22f, RAD * 0.46f);
        flag = px_chance(RNG, 0.45f) ? PF_SMOKES | PF_BIG : 0;
        px_ps_spawn(PS, PK_FIRE, cosf(a) * d, Y + sinf(a) * d, cosf(a) * sp, sinf(a) * sp * 0.8f - 40, life, 0, size, 0, flag);
    }
    for (int i = 0; i < 5; i++) {
        a = px_range(RNG, 0, PX_TAU);
        d = px_range(RNG, RAD * 0.1f, RAD * 0.5f);
        life = px_range(RNG, 0.9f, 1.5f);
        size = px_range(RNG, RAD * 0.15f, RAD * 0.26f);
        delay = px_range(RNG, 0.06f, 0.2f);
        px_ps_spawn(PS, PK_SMOKE, cosf(a) * d, Y + sinf(a) * d, cosf(a) * 30, sinf(a) * 20 - 30, life, DUST_SMOKE_DARK, size, delay, PF_BIG);
    }
    for (int i = 0; i < 5; i++) {
        x = px_range(RNG, -RAD * 0.25f, RAD * 0.25f);
        vx = px_range(RNG, -12, 12);
        vy = px_range(RNG, -180, -100);
        life = px_range(RNG, 0.8f, 1.3f);
        size = px_range(RNG, RAD * 0.24f, RAD * 0.36f);
        delay = px_range(RNG, 0, 0.1f);
        flag = px_chance(RNG, 0.6f) ? PF_SMOKES | PF_BIG : 0;
        px_ps_spawn(PS, PK_FIRE, x, Y, vx, vy, life, 0, size, delay, flag);
    }
    for (int i = 0; i < (int)px_round(10 * POWER); i++) {
        a = px_range(RNG, 0, PX_TAU);
        d = px_range(RNG, 0, RAD * 0.7f);
        sp = px_range(RNG, 15, 100);
        life = px_range(RNG, 1.8f, 2.8f);
        size = px_range(RNG, RAD * 0.26f, RAD * 0.44f);
        delay = px_range(RNG, 0.12f, 0.45f);
        px_ps_spawn(PS, PK_SMOKE, cosf(a) * d, Y + sinf(a) * d, cosf(a) * sp, sinf(a) * sp * 0.6f - 35, life, 0, size, delay, PF_BIG);
    }
    for (int i = 0; i < (int)px_round(80 * POWER); i++) {
        a = px_range(RNG, 0, PX_TAU);
        sp = px_range(RNG, 140, 380) * POWER;
        life = px_range(RNG, 0.18f, 0.6f);
        px_ps_spawn(PS, PK_SPARK, 0, Y, cosf(a) * sp, sinf(a) * sp - 70, life, PX_WHITE, 1, 0, 0);
    }
    for (int i = 0; i < (int)px_round(40 * POWER); i++) {
        a = px_range(RNG, 0, PX_TAU);
        sp = px_range(RNG, 30, 150);
        life = px_range(RNG, 1.2f, 2.6f);
        px_ps_spawn(PS, PK_EMBER, cosf(a) * RAD * 0.4f, Y + sinf(a) * RAD * 0.4f, cosf(a) * sp, sinf(a) * sp - 75, life, F[3], 1, 0, 0);
    }
    {
        float count = px_range(RNG, 9, 14) * fmaxf(0, POWER - 0.55f);
        for (int i = 0; i < (int)px_round(count); i++) {
            a = -(float)M_PI / 2 + px_range(RNG, -1.35f, 1.35f);
            sp = px_range(RNG, 170, 330);
            life = px_range(RNG, 0.7f, 1.3f);
            px_ps_spawn(PS, PK_BRAND, 0, Y, cosf(a) * sp, sinf(a) * sp, life, PX_WHITE, 1, 0, 0);
        }
    }
    // the ground's part: dust rolling out along the floor, rocks and grit thrown up, a dust column
    for (int i = 0; i < (int)px_round(RAD * 0.5f); i++) {
        float s = px_sign(RNG);
        x = s * px_range(RNG, 0, RAD * 0.6f);
        y = -px_range(RNG, 1, 5 + RAD * 0.04f);
        vx = s * px_range(RNG, 3, 9.5f) * RAD;
        vy = -px_range(RNG, 2, 15);
        life = px_range(RNG, 1.1f, 2.0f);
        size = px_range(RNG, 4, 7) + RAD / 6;
        delay = px_range(RNG, 0, 0.06f);
        px_ps_spawn(PS, PK_SMOKE, x, y, vx, vy, life, ST.dust, size, delay, PF_BIG);
    }
    for (int i = 0; i < 26; i++) {
        float rx = px_range(RNG, -0.4f, 0.4f) * RAD;
        float vxr = px_range(RNG, -9, 9) * RAD * 0.25f;
        float vyr = -px_range(RNG, 7, 16) * RAD * 0.9f;
        float lifer = px_range(RNG, 1.8f, 2.6f);
        float ar = px_range(RNG, 0, PX_TAU);
        float var = px_range(RNG, -16, 16);
        float sr = (float)px_int(RNG, 1, 3);
        px_bits_add(&ROCKS, rx, -3, vxr, vyr, 1, 0.4f, 0.3f, lifer, ar, var, sr);
    }
    for (int i = 0; i < (int)px_round(EARTH * RAD * 4); i++) {
        float u = px_range(RNG, -1, 1);
        float aa = -(float)M_PI / 2 + u * 0.5f;
        float spg = px_range(RNG, 5, 15) * RAD * (1 - 0.45f * fabsf(u));
        float lifeg = px_range(RNG, 1.2f, 2.2f);
        int pick = (int)floorf(px_next(RNG) * 4);
        px_col pc = pick == 0 ? ST.light : pick == 3 ? ST.shade : ST.body;
        float sg = px_chance(RNG, 0.45f) ? 2 : 1;
        px_ps_spawn(PS, PK_GRIT, u * 0.25f * RAD, -1, cosf(aa) * spg, sinf(aa) * spg, lifeg, pc, sg, 0, 0);
    }
    for (int i = 0; i < (int)px_round(EARTH * 12); i++) {
        x = px_range(RNG, -0.3f, 0.3f) * RAD;
        y = -px_range(RNG, 2, RAD * 0.6f);
        vx = px_range(RNG, -15, 15);
        vy = -px_range(RNG, 60, 190) * EARTH * 0.6f;
        life = px_range(RNG, 1.6f, 2.6f);
        size = px_range(RNG, 5, 9) * sqrtf(S) + RAD / 7;
        delay = px_range(RNG, 0, 0.15f);
        px_ps_spawn(PS, PK_SMOKE, x, y, vx, vy, life, ST.dust, size, delay, PF_BIG);
    }
}

static void step(double dt) {
    t_ += dt;
    float fdt = (float)dt;
    // the flash and the rings die
    int j = 0;
    for (int i = 0; i < nflash; i++) { flashes[i].life -= fdt; if (flashes[i].life > 0) flashes[j++] = flashes[i]; }
    nflash = j;
    j = 0;
    for (int i = 0; i < nring; i++) { rings[i].life -= fdt; if (rings[i].life > 0) rings[j++] = rings[i]; }
    nring = j;
    px_bits_update(&ROCKS, fdt);
    // rocks that hit hard kick up dust
    for (int i = 0; i < ROCKS.n; i++) {
        px_bit *b = &ROCKS.list[i];
        if (!b->rest || b->dusted) continue;
        b->dusted = 1;
        for (int k = 0; k < 3; k++) {
            float x = b->x + px_range(RNG, -1.5f, 1.5f);
            float vx = px_sign(RNG) * px_range(RNG, 10, 55) * 0.6f;
            float vy = -px_range(RNG, 2, 22);
            float life = px_range(RNG, 0.3f, 0.65f);
            float size = px_range(RNG, 1.3f, 2.8f);
            px_ps_spawn(PS, PK_DUST, x, -0.5f, vx, vy, life, ST.dust, size, 0, 0);
        }
    }
    px_blazes_update(&BL, fdt);
    px_ps_update(PS, fdt);
    px_lights_update(&LIGHTS, fdt);
}

static void draw(float unused) {
    (void)unused;
    const float t = t_;
    float fade = 1 - px_smooth(DUR - 1.2f, DUR - 0.2f, t);
    // back: the scorch, the soft smoke and fire behind, the burning brands, the far half of the shock dome
    scorch(t, 22 * S, 1.2f + RAD / 14, fade);
    px_sim_draw(PS, FIRE_RAMP, 0);
    px_blazes_draw_back(&BL);
    float k = t / 0.5f;
    px_col ramp[4] = {ST.body, ST.light, F[3], F[6]};
    if (k < 1) px_band(0, 0.5f, 80 * S * px_ease_out_cubic(k), 0.16f, fmaxf(1, (2 + RAD / 9) * (1 - k)), 1.15f - k, ramp, 1, 0);
    // front: the near half of the dome, the rocks, the front fire, the flash and the rings, the lights
    if (k < 1) px_band(0, 0.5f, 80 * S * px_ease_out_cubic(k), 0.16f, fmaxf(1, (2 + RAD / 9) * (1 - k)), 1.15f - k, ramp, 2, 0);
    for (int i = 0; i < ROCKS.n; i++) px_rock(&ROCKS.list[i], &ST, FIRE_RAMP);
    px_sim_draw(PS, FIRE_RAMP, 1);
    for (int i = 0; i < nflash; i++) {
        float k2 = flashes[i].life / 0.06f, r = flashes[i].r * (0.8f + 0.2f * k2);
        pp_circle_c(0, Y, r + 1.2f, F[2]);
        pp_circle_c(0, Y, r, k2 > 0.45f ? F[6] : F[5]);
        pp_circle_c(0, Y, r * 0.6f, k2 > 0.45f ? PX_WHITE : F[6]);
    }
    for (int i = 0; i < nring; i++) {
        const ring_t *q = &rings[i];
        float k2 = q->life / q->max, e = 1 - powf(k2, 3);
        pp_ring_c(0, Y, q->r0 + (q->r1 - q->r0) * e, fmaxf(1, q->thick * k2 + 0.4f), q->c, fminf(1, k2 * 1.6f));
    }
    px_lights_draw(&LIGHTS);
}

const px_effect_t px_fx_small_explosion = {
    .name = "small explosion", .kind = "explosion", .w = SIZE_W, .h = SIZE_H, .ox = ORIGIN_X, .oy = ORIGIN_Y, .duration = DUR,
    .loop = 0, .bg = PX_BG_GROUND, .draw = draw, .start = start, .step = step,
};
