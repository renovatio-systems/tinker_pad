// Grenade: a grenade is lobbed in, bounces, rolls to a stop with its fuse fizzing, shudders, then blows: a white
// flash, shrapnel streaks, sparks, a small fireball and a scorch.
// Ported from pixelfx/fx/explosions/grenade.js (Patch, MIT; the blast is adapted from Sprite Fusion's open-source
// explosion, MIT, Copyright (c) 2026 Hugo Duprez).
#include <math.h>
#include <string.h>

#include "px_core.h"
#include "px_explosion.h"
#include "px_paint.h"
#include "px_shapes.h"
#include "px_sim.h"
#include "pixelfx.h"

#define DUR 4.2f
#define SEED 6
#define SIZE_W 300
#define SIZE_H 200
#define ORIGIN_X 160
#define ORIGIN_Y 170
#define BLOW 1.62f
#define RB 6.2f
#define X0 (-ORIGIN_X + 3)
#define X1 (SIZE_W - ORIGIN_X - 3)
#define Y0 (-ORIGIN_Y + 3)
#define Y1 (SIZE_H - ORIGIN_Y - 3)
#define RNG (&px_ps_shared.R)

static const px_col F[8] = {PX_HEX(0x4a1712), PX_HEX(0xc9281f), PX_HEX(0xf2561d), PX_HEX(0xff8a2a), PX_HEX(0xffc23d), PX_HEX(0xffe26b), PX_HEX(0xfff3a6), PX_WHITE};
static const px_col BODY[5] = {PX_HEX(0x141a10), PX_HEX(0x2c3a1e), PX_HEX(0x4a5c30), PX_HEX(0x6e8446), PX_HEX(0x9ab06a)};
static const px_col DUST = PX_HEX(0x7d7280), METAL[3] = {PX_HEX(0x3a3c46), PX_HEX(0x6a6e7c), PX_HEX(0xa8acb8)};
static const px_col GRIT_C[3] = {PX_HEX(0x5a4f6b), PX_HEX(0x3e3650), PX_HEX(0x776c88)};
static const px_col MOTE_C[3] = {PX_HEX(0xffffff), PX_HEX(0xfff3a6), PX_HEX(0xffe26b)};
static const px_col BAND_RAMP_C[4] = {PX_HEX(0x4a3f69), PX_HEX(0x6e6390), PX_HEX(0xff8a2a), PX_HEX(0xfff3a6)};
static const px_col VAPOUR_C = PX_HEX(0x8a8494);
static px_col FR[9], HR[10];
static const px_col OUTLINE_C = PX_HEX(0x1a1422);
static const px_col M_GREN[4] = {PX_HEX(0x2a2c36), PX_HEX(0x5e6270), PX_HEX(0x9a9eac), PX_HEX(0xd0d4de)};

typedef struct { float x, y, vx, vy, a, va; int rest; } grenade_t;

static grenade_t G;
static px_bits BITS;
static px_lights LIGHTS;
static float t_;
static int blown;
static float bx;

static void start(void) {
    px_ps_init(&px_ps_shared, SEED, 0, (px_col[4]){F[6], F[5], F[3], F[2]});
    px_bits_init(&BITS, 0);
    memset(&LIGHTS, 0, sizeof LIGHTS);
    // the grenade: lobbed from the left, it bounces, rolls and settles
    G = (grenade_t){-140, -70, 168, -150, 0, -9, 0};
    t_ = 0;
    blown = 0;
    bx = 0;
    px_fire_ramp(F, FR);
    px_heat_ramp(FR, HR);
}

static void blast(void) {
    blown = 1;
    bx = G.x;
    float y = -5;
    float a, sp, d, life, size, vx, vy, x;
    int flag;
    px_lights_add(&LIGHTS, bx, y - 10, 70, px_mix(F[3], F[6], 0.45f), 0.85f, 0.5f);
    px_lights_add(&LIGHTS, bx, y, 30, PX_WHITE, 0.7f, 0.07f);
    // shrapnel: hot streaks flying straight and far, sparks that fall and bounce
    for (int i = 0; i < 38; i++) {
        a = px_range(RNG, -(float)M_PI + 0.04f, -0.04f);
        sp = px_range(RNG, 380, 640);
        life = px_range(RNG, 0.12f, 0.26f);
        px_col c = MOTE_C[px_int(RNG, 0, 2)];
        size = px_range(RNG, 0.6f, 0.9f);
        px_ps_spawn(&px_ps_shared, PK_MOTE, bx, y, cosf(a) * sp, sinf(a) * sp, life, c, size, 0, 0);
    }
    for (int i = 0; i < 60; i++) {
        a = px_range(RNG, 0, PX_TAU);
        sp = px_range(RNG, 140, 360);
        life = px_range(RNG, 0.2f, 0.55f);
        px_ps_spawn(&px_ps_shared, PK_SPARK, bx, y, cosf(a) * sp, sinf(a) * sp - 60, life, PX_WHITE, 1, 0, 0);
    }
    // a small fireball that cools into smoke
    for (int i = 0; i < 4; i++) {
        x = bx + px_range(RNG, -2, 2);
        float yy = y + px_range(RNG, -2, 2);
        vx = px_range(RNG, -15, 15);
        vy = px_range(RNG, -30, -8);
        life = px_range(RNG, 0.16f, 0.26f);
        size = px_range(RNG, 6, 8);
        px_ps_spawn(&px_ps_shared, PK_FIRE, x, yy, vx, vy, life, 0, size, 0, 0);
    }
    for (int i = 0; i < 16; i++) {
        a = px_range(RNG, -(float)M_PI - 0.2f, 0.2f);
        d = px_range(RNG, 0, 6);
        sp = px_range(RNG, 40, 150);
        life = px_range(RNG, 0.45f, 0.9f);
        size = px_range(RNG, 3.5f, 7);
        flag = px_chance(RNG, 0.5f) ? PF_SMOKES : 0;
        px_ps_spawn(&px_ps_shared, PK_FIRE, bx + cosf(a) * d, y + sinf(a) * d, cosf(a) * sp, sinf(a) * sp * 0.8f - 30, life, 0, size, 0, flag);
    }
    for (int i = 0; i < 9; i++) {
        a = px_range(RNG, -(float)M_PI, 0);
        d = px_range(RNG, 2, 10);
        vy = -px_range(RNG, 20, 60);
        life = px_range(RNG, 1.4f, 2.1f);
        size = px_range(RNG, 6, 10);
        float delay = px_range(RNG, 0.05f, 0.3f);
        px_ps_spawn(&px_ps_shared, PK_SMOKE, bx + cosf(a) * d, y + sinf(a) * d, cosf(a) * 25, vy, life, 0, size, delay, PF_BIG);
    }
    for (int i = 0; i < 30; i++) {
        a = px_range(RNG, 0, PX_TAU);
        sp = px_range(RNG, 30, 120);
        life = px_range(RNG, 0.8f, 1.8f);
        px_ps_spawn(&px_ps_shared, PK_EMBER, bx, y, cosf(a) * sp, sinf(a) * sp - 50, life, F[3], 1, 0, 0);
    }
    // the casing in pieces, and the floor's grit and dust
    for (int i = 0; i < 12; i++) {
        a = px_range(RNG, -(float)M_PI + 0.2f, -0.2f);
        sp = px_range(RNG, 150, 330);
        float life2 = px_range(RNG, 1.4f, 2.1f);
        float ang = px_range(RNG, 0, PX_TAU);
        float va = px_range(RNG, -24, 24);
        float s = px_range(RNG, 2, 3.5f);
        px_col c = METAL[px_int(RNG, 0, 2)];
        px_bits_add(&BITS, bx, y, cosf(a) * sp, sinf(a) * sp, 1, 0.5f, 0.3f, life2, ang, va, s);
        BITS.list[BITS.n - 1].shard = 1;
        BITS.list[BITS.n - 1].col = c;
    }
    for (int i = 0; i < 70; i++) {
        float u = px_range(RNG, -1, 1);
        float aa = -(float)M_PI / 2 + u * 0.8f;
        float spg = px_range(RNG, 100, 300) * (1 - 0.4f * fabsf(u));
        life = px_range(RNG, 1, 1.8f);
        px_col c = GRIT_C[px_int(RNG, 0, 2)];
        float sg = px_chance(RNG, 0.35f) ? 2 : 1;
        px_ps_spawn(&px_ps_shared, PK_GRIT, bx + u * 4, -1, cosf(aa) * spg, sinf(aa) * spg, life, c, sg, 0, 0);
    }
    for (int i = 0; i < 10; i++) {
        float s = px_sign(RNG);
        x = bx + s * px_range(RNG, 0, 6);
        float yy = -px_range(RNG, 1, 4);
        vx = s * px_range(RNG, 60, 180);
        vy = -px_range(RNG, 2, 10);
        life = px_range(RNG, 1, 1.7f);
        size = px_range(RNG, 5, 8);
        float delay = px_range(RNG, 0, 0.05f);
        px_ps_spawn(&px_ps_shared, PK_SMOKE, x, yy, vx, vy, life, DUST, size, delay, PF_BIG);
    }
}

// where the fuse's tip is: on top of the grenade, turning with it
static void fuse_tip(float gx, float gy, float ga, float *tx, float *ty) {
    *tx = gx + sinf(ga) * 10.4f;
    *ty = gy - cosf(ga) * 10.4f;
}

static void step(double dt) {
    t_ += dt;
    float fdt = (float)dt;
    if (!blown) {
        // the lob, the bounces, the roll
        if (!G.rest) {
            G.vy += 900 * fdt;
            G.x += G.vx * fdt;
            G.y += G.vy * fdt;
            if (G.y >= -RB && G.vy > 0) {
                G.y = -RB;
                if (G.vy > 90) {
                    // a clink, a puff of dust
                    for (int i = 0; i < 4; i++) {
                        float x = G.x + px_range(RNG, -2, 2);
                        float vx = px_sign(RNG) * px_range(RNG, 10, 40);
                        float vy = -px_range(RNG, 4, 16);
                        float life = px_range(RNG, 0.3f, 0.6f);
                        float size = px_range(RNG, 1.5f, 2.6f);
                        px_ps_spawn(&px_ps_shared, PK_DUST, x, -0.5f, vx, vy, life, DUST, size, 0, 0);
                    }
                    for (int i = 0; i < 3; i++) {
                        float vx = px_range(RNG, -60, 60), vy = -px_range(RNG, 40, 120), life = px_range(RNG, 0.08f, 0.16f);
                        px_ps_spawn(&px_ps_shared, PK_SPARK, G.x, -1, vx, vy, life, PX_WHITE, 1, 0, 0);
                    }
                    G.vy = -G.vy * 0.36f;
                    G.vx *= 0.8f;
                } else G.vy = 0;
            }
            if (G.y >= -RB - 0.01f && G.vy == 0) {
                G.vx -= G.vx * 2.4f * fdt;
                G.va = -G.vx / RB;
                if (fabsf(G.vx) < 3) { G.rest = 1; G.vx = 0; }
            }
            G.a += G.va * fdt;
        }
        // the fuse: sparks spitting off its tip, a thread of smoke, faster as it runs down
        float tx, ty;
        fuse_tip(G.x, G.y, G.a, &tx, &ty);
        float hurry = px_smooth(BLOW - 0.5f, BLOW, t_);
        if (px_chance(RNG, (24 + 50 * hurry) * fdt)) {
            float vx = px_range(RNG, -50, 50), vy = -px_range(RNG, 30, 110), life = px_range(RNG, 0.08f, 0.2f);
            px_ps_spawn(&px_ps_shared, PK_SPARK, tx, ty, vx, vy, life, PX_WHITE, 1, 0, 0);
        }
        if (px_chance(RNG, 9 * fdt)) {
            float vx = px_range(RNG, -4, 4), vy = -px_range(RNG, 10, 20), life = px_range(RNG, 0.5f, 0.9f), size = px_range(RNG, 1.2f, 2);
            px_ps_spawn(&px_ps_shared, PK_VAPOUR, tx, ty - 1, vx, vy, life, VAPOUR_C, size, 0, 0);
        }
        if (t_ >= BLOW) blast();
    }
    px_bits_update(&BITS, fdt);
    for (int i = BITS.n - 1; i >= 0; i--) {
        px_bit *b = &BITS.list[i];
        if (b->x < X0 + 3 || b->x > X1 - 3 || b->y < Y0 + 3) {
            memmove(b, b + 1, (size_t)(BITS.n - i - 1) * sizeof *b);
            BITS.n--;
        }
    }
    px_ps_update(&px_ps_shared, fdt);
    px_ps_cull(&px_ps_shared, X0, Y0, X1, Y1);
    px_fade_edges(&px_ps_shared, X0, X1, 24, Y1);
    px_lights_update(&LIGHTS, fdt);
}

typedef struct { float k3, r; } ring_ctx;
static float flash_ring_alpha(float v, float ang, void *ctx) {
    (void)v;
    const ring_ctx *q = ctx;
    return sinf(ang) * q->r > 9 ? 0 : fminf(1, (1 - q->k3) * 1.6f);
}

typedef struct { float x, y, ca, sa; const px_col *G; } gren_ctx;
static px_col grenade_shader(float px, float py, pp_out *out, void *ctx) {
    (void)out;
    const gren_ctx *g = ctx;
    const px_col *M = M_GREN;
    float dx = px - g->x, dy = py - g->y, u = dx * g->ca + dy * g->sa, v = -dx * g->sa + dy * g->ca;
    // the cap, its ring, and the lever pressed down the side
    if (v < -5 && v > -10.2f && fabsf(u) < 2.4f) return (v < -9.4f || fabsf(u) > 1.7f) ? M[0] : u < -0.6f ? M[3] : M[2];
    float rr = hypotf(u + 3.4f, v + 8);
    if (rr < 1.9f && rr > 0.9f) return M[2];
    if (u > 2.2f && u < 3.6f && v > -8.6f && v < 2) return u > 3 ? M[0] : M[1];
    float e = powf(u / 5.1f, 2) + powf((v - 0.6f) / 6.4f, 2);
    if (e > 1.2f) return 0;
    if (e > 1) return OUTLINE_C;
    // grooves cut the body into knobbly segments; light from the top left in world space
    float lit = -(dx * 0.6f + dy * 0.8f) / 6;
    float mv = fmodf(v + 30, 3.1f), mu = fmodf(u + 30, 3.4f);
    int gv = fabsf(mv - 1.55f) < 0.45f, gu = fabsf(mu - 1.7f) < 0.45f;
    int i = (int)px_round(2 + lit * 1.7f - (gv || gu ? 1 : 0) + (e < 0.3f && lit > 0.3f ? 1 : 0));
    if (i < 0) i = 0;
    if (i > 4) i = 4;
    return g->G[i];
}

static void draw_grenade(const px_col *G, float x, float y, float a) {
    gren_ctx c = {x, y, cosf(a), sinf(a), G};
    pp_shade(x - 13, y - 13, x + 13, y + 13, grenade_shader, &c);
}

static void draw(float unused) {
    (void)unused;
    const float t = t_;
    // back: the scorch, the far half of the flash's band, the fire and smoke behind
    if (blown) {
        float u = t - BLOW;
        px_scorch(HR, 10, u, 22, 1.6f, 1 - px_smooth(DUR - BLOW - 0.8f, DUR - BLOW - 0.15f, u), 2);
        float k = u / 0.4f;
        if (k < 1) px_band(bx, 0.5f, 70 * px_ease_out_cubic(k), 0.16f, fmaxf(1, 3.5f * (1 - k)), 1.15f - k, BAND_RAMP_C, 1, 0);
    }
    px_sim_draw(&px_ps_shared, FR, 0);
    if (!blown) {
        // the grenade, shuddering in its last half second, the fuse glowing
        float shake = px_smooth(BLOW - 0.45f, BLOW, t), jx = shake * sinf(t * 90) * 0.8f;
        draw_grenade(BODY, G.x + jx, G.y, G.a);
        float tx, ty;
        fuse_tip(G.x + jx, G.y, G.a, &tx, &ty);
        pp_px(tx, ty, sinf(t * 50) > 0 ? F[6] : F[5]);
        pp_glow(tx, ty, 6 + 3 * shake, F[4], 0.5f + 0.3f * sinf(t * 37));
    } else {
        float u = t - BLOW, k = u / 0.4f;
        if (k < 1) px_band(bx, 0.5f, 70 * px_ease_out_cubic(k), 0.16f, fmaxf(1, 3.5f * (1 - k)), 1.15f - k, BAND_RAMP_C, 2, 0);
    }
    px_bits_draw_shards(&BITS);
    px_sim_draw(&px_ps_shared, FR, 1);
    if (blown) {
        float u = t - BLOW;
        // the flash: a hot disc for two frames, a flare, a ring of light
        if (u < 0.07f) {
            float k2 = 1 - u / 0.07f, r = 11 * (0.8f + 0.2f * k2);
            pp_circle_c(bx, -6, r + 1.2f, F[2]);
            pp_circle_c(bx, -6, r, k2 > 0.45f ? F[6] : F[5]);
            pp_circle_c(bx, -6, r * 0.6f, k2 > 0.45f ? PX_WHITE : F[6]);
        }
        if (u < 0.2f) px_flare(bx, -6, 40 * powf(1 - u / 0.2f, 1.4f), 1 - u / 0.2f, F, 8);
        if (u < 0.3f) {
            float k3 = u / 0.3f, e = 1 - powf(1 - k3, 3);
            float r = 8 + 40 * e;
            ring_ctx rc = {k3, r};
            px_ring_fa(bx, -6, r, fmaxf(1, 2.5f * (1 - k3) + 0.4f), F[5], flash_ring_alpha, &rc);
        }
        px_pool(bx, 1, 70, 12, F[3], 0.55f * fmaxf(0, 1 - u / 0.6f));
    }
    px_lights_draw(&LIGHTS);
}

const px_effect_t px_fx_grenade = {
    .name = "grenade", .kind = "explosion", .w = SIZE_W, .h = SIZE_H, .ox = ORIGIN_X, .oy = ORIGIN_Y, .duration = DUR,
    .loop = 0, .bg = PX_BG_GROUND, .draw = draw, .start = start, .step = step,
};
