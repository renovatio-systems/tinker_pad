// Barrel explosion: an explosive barrel shudders, its lid bulging and spitting flame, then blows: a fireball column,
// staves and the lid flying, burning fuel splashed over the floor.
// Ported from pixelfx/fx/explosions/barrel-explosion.js (Patch, MIT; the blast is adapted from Sprite Fusion's
// open-source explosion, MIT, Copyright (c) 2026 Hugo Duprez).
#include <math.h>
#include <string.h>

#include "px_core.h"
#include "px_explosion.h"
#include "px_paint.h"
#include "px_shapes.h"
#include "px_sim.h"
#include "pixelfx.h"

#define DUR 5.2f
#define SEED 8
#define SIZE_W 300
#define SIZE_H 240
#define ORIGIN_X 150
#define ORIGIN_Y 204
#define BLOW 0.8f
#define BW 8.0f
#define BH 22.0f
#define X0 (-ORIGIN_X + 3)
#define X1 (SIZE_W - ORIGIN_X - 3)
#define Y0 (-ORIGIN_Y + 3)
#define Y1 (SIZE_H - ORIGIN_Y - 3)
#define RNG (&px_ps_shared.R)
#define MAX_POOLS 8

static const px_col F[8] = {PX_HEX(0x4a1712), PX_HEX(0xc9281f), PX_HEX(0xf2561d), PX_HEX(0xff8a2a), PX_HEX(0xffc23d), PX_HEX(0xffe26b), PX_HEX(0xfff3a6), PX_WHITE};
static const px_col BARREL[6] = {PX_HEX(0x1c0a0e), PX_HEX(0x4a1218), PX_HEX(0x7c1a1e), PX_HEX(0xb02a26), PX_HEX(0xd8483a), PX_HEX(0xf08a70)};
static const px_col OIL = PX_HEX(0x221a22), SOOT = PX_HEX(0x1f1a24), ASH = PX_HEX(0x7d7280);
static const px_col OUTLINE_C = PX_HEX(0x1a1422);
static const px_col BAND_RAMP_C[4] = {PX_HEX(0x4a3f69), PX_HEX(0x6e6390), PX_HEX(0xff8a2a), PX_HEX(0xfff3a6)};
static const px_col GRIT_C[3] = {PX_HEX(0x5a4f6b), PX_HEX(0x3e3650), PX_HEX(0x776c88)};
static px_col FR[9], HR[10];

typedef struct { float x, w; } pool_t;
typedef struct { float x, y, vx, vy, a, va; int on, rest; } lid_t;

static px_bits STAVES;
static px_blazes BL;
static px_lights LIGHTS;
static lid_t LID;
static pool_t POOLS[MAX_POOLS];
static int npools;
static float t_;
static int blown;

static void on_land(float x, float y) {
    float life = px_range(RNG, 1.2f, 2.2f);
    float power = px_range(RNG, 0.6f, 1);
    px_blazes_add(&BL, x, y - 0.25f, life, power);
}

static void blow(void) {
    blown = 1;
    float y = -BH * 0.5f;
    float a, sp, d, x, vx, vy, life, size, delay;
    int flag;
    px_lights_add(&LIGHTS, 0, y - 20, 90, px_mix(F[3], F[6], 0.45f), 0.85f, 0.9f);
    px_lights_add(&LIGHTS, 0, y, 44, PX_WHITE, 0.7f, 0.09f);
    // the fireball: bursting out, then a column of fire driven up out of the drum
    for (int i = 0; i < 5; i++) {
        x = px_range(RNG, -3, 3);
        float yy = y + px_range(RNG, -3, 3);
        vx = px_range(RNG, -20, 20);
        vy = px_range(RNG, -40, -10);
        life = px_range(RNG, 0.18f, 0.28f);
        size = px_range(RNG, 9, 12);
        px_ps_spawn(&px_ps_shared, PK_FIRE, x, yy, vx, vy, life, 0, size, 0, 0);
    }
    for (int i = 0; i < 30; i++) {
        a = px_range(RNG, -(float)M_PI - 0.15f, 0.15f);
        d = px_range(RNG, 0, 8);
        sp = px_range(RNG, 50, 190);
        life = px_range(RNG, 0.55f, 1.05f);
        size = px_range(RNG, 5, 10);
        flag = px_chance(RNG, 0.5f) ? PF_SMOKES | PF_BIG : 0;
        px_ps_spawn(&px_ps_shared, PK_FIRE, cosf(a) * d, y + sinf(a) * d, cosf(a) * sp, sinf(a) * sp * 0.8f - 40, life, 0, size, 0, flag);
    }
    for (int i = 0; i < 12; i++) {
        x = px_range(RNG, -6, 6);
        float yy = y - px_range(RNG, 0, 10);
        vx = px_range(RNG, -14, 14);
        vy = -px_range(RNG, 170, 300);
        life = px_range(RNG, 0.7f, 1.15f);
        size = px_range(RNG, 6, 10);
        delay = px_range(RNG, 0, 0.12f);
        flag = px_chance(RNG, 0.7f) ? PF_SMOKES | PF_BIG : 0;
        px_ps_spawn(&px_ps_shared, PK_FIRE, x, yy, vx, vy, life, 0, size, delay, flag);
    }
    // oily black smoke
    for (int i = 0; i < 12; i++) {
        a = px_range(RNG, -(float)M_PI, 0);
        d = px_range(RNG, 4, 16);
        vy = -px_range(RNG, 30, 90);
        life = px_range(RNG, 1.6f, 2.6f);
        size = px_range(RNG, 8, 13);
        delay = px_range(RNG, 0.1f, 0.4f);
        px_ps_spawn(&px_ps_shared, PK_SMOKE, cosf(a) * d, y + sinf(a) * d, cosf(a) * 30, vy, life, SOOT, size, delay, PF_BIG);
    }
    for (int i = 0; i < 90; i++) {
        a = px_range(RNG, 0, PX_TAU);
        sp = px_range(RNG, 160, 400);
        life = px_range(RNG, 0.2f, 0.6f);
        px_ps_spawn(&px_ps_shared, PK_SPARK, 0, y, cosf(a) * sp, sinf(a) * sp - 70, life, PX_WHITE, 1, 0, 0);
    }
    for (int i = 0; i < 40; i++) {
        a = px_range(RNG, 0, PX_TAU);
        sp = px_range(RNG, 30, 140);
        life = px_range(RNG, 1.2f, 2.6f);
        px_ps_spawn(&px_ps_shared, PK_EMBER, cosf(a) * 8, y + sinf(a) * 8, cosf(a) * sp, sinf(a) * sp - 70, life, F[3], 1, 0, 0);
    }
    // burning fuel flung out in arcs: it lands and keeps burning
    for (int i = 0; i < 14; i++) {
        a = -(float)M_PI / 2 + px_range(RNG, -1.2f, 1.2f);
        sp = px_range(RNG, 120, 300);
        x = px_range(RNG, -4, 4);
        life = px_range(RNG, 0.8f, 1.4f);
        px_ps_spawn(&px_ps_shared, PK_BRAND, x, y, cosf(a) * sp, sinf(a) * sp, life, PX_WHITE, 1, 0, 0);
    }
    // the staves: the drum's plates torn off and thrown out, tumbling
    for (int i = 0; i < 9; i++) {
        float side = i % 2 ? 1.0f : -1.0f;
        a = -(float)M_PI / 2 + side * px_range(RNG, 0.25f, 1.15f);
        sp = px_range(RNG, 170, 330);
        float sx = side * px_range(RNG, 2, 6);
        float sy = -px_range(RNG, 4, BH - 4);
        life = px_range(RNG, 3, 3.8f);
        float ang = px_range(RNG, 0, PX_TAU);
        float va = px_range(RNG, -16, 16);
        float s = px_range(RNG, 9, 13);
        float heat = px_range(RNG, 0.4f, 0.9f);
        px_bits_add(&STAVES, sx, sy, cosf(a) * sp, sinf(a) * sp, 1, 0.5f, 0.35f, life, ang, va, s);
        STAVES.list[STAVES.n - 1].heat = heat;
    }
    // the lid, flung high and spinning
    {
        float lvx = px_range(RNG, -40, 40);
        float lvy = -px_range(RNG, 430, 480);
        float sgn = px_sign(RNG);
        float lva = sgn * px_range(RNG, 10, 14);
        LID = (lid_t){0, -BH, lvx, lvy, 0, lva, 1, 0};
    }
    // the fuel on the floor, and the floor's own dust and grit
    for (int i = 0; i < 7; i++) {
        x = px_range(RNG, -34, 34);
        float w = px_range(RNG, 5, 10);
        if (npools < MAX_POOLS) POOLS[npools++] = (pool_t){x, w};
        float bl = px_range(RNG, 2.2f, 3);
        float bp = px_range(RNG, 0.8f, 1.3f);
        px_blazes_add(&BL, x, -0.25f, bl, bp);
    }
    for (int i = 0; i < 12; i++) {
        float s = px_sign(RNG);
        x = s * px_range(RNG, 0, 10);
        float yy = -px_range(RNG, 1, 4);
        vx = s * px_range(RNG, 80, 220);
        vy = -px_range(RNG, 2, 12);
        life = px_range(RNG, 1.1f, 1.8f);
        size = px_range(RNG, 6, 9);
        delay = px_range(RNG, 0, 0.05f);
        px_ps_spawn(&px_ps_shared, PK_SMOKE, x, yy, vx, vy, life, ASH, size, delay, PF_BIG);
    }
    for (int i = 0; i < 60; i++) {
        float u = px_range(RNG, -1, 1);
        float aa = -(float)M_PI / 2 + u * 0.7f;
        float spg = px_range(RNG, 120, 330) * (1 - 0.4f * fabsf(u));
        life = px_range(RNG, 1.1f, 1.9f);
        px_col pc = GRIT_C[px_int(RNG, 0, 2)];
        float sg = px_chance(RNG, 0.4f) ? 2 : 1;
        px_ps_spawn(&px_ps_shared, PK_GRIT, u * 6, -1, cosf(aa) * spg, sinf(aa) * spg, life, pc, sg, 0, 0);
    }
}

// the blast's own shapes ----------------------------------------------------------------------

static px_col barrel_lid_fn(float d, float ang, void *ctx) {
    const px_col *C = ctx;
    return d > 0.7f ? (sinf(ang) < 0 ? C[4] : C[2]) : C[1];
}
static px_col lid_fn(float d, float ang, void *ctx) {
    const px_col *C = ctx;
    return d > 0.65f ? (sinf(ang) < 0 ? C[4] : C[2]) : C[3];
}
static px_col solid_outline(float d, float ang, void *ctx) { (void)d; (void)ang; (void)ctx; return OUTLINE_C; }

typedef struct { float x, y, bw, bh; const px_col *C; } drum_ctx;
static px_col drum_shader(float px, float py, pp_out *out, void *ctx) {
    (void)out;
    const drum_ctx *q = ctx;
    float dx = (px - q->x) / q->bw, v = (q->y - py) / q->bh;
    if (fabsf(dx) > 1.1f || v < 0 || v > 1.05f) return 0;
    int edge = fabsf(dx) > 0.92f || v > 0.97f || v < 0.04f;
    if (edge) return OUTLINE_C;
    int rib = fabsf(v - 0.33f) < 0.035f || fabsf(v - 0.67f) < 0.035f;
    int ribLit = fabsf(v - 0.31f) < 0.03f || fabsf(v - 0.65f) < 0.03f;
    int band = v > 0.44f && v < 0.56f;
    float lit = -dx;
    int i = lit > 0.55f ? 5 : lit > 0.15f ? 4 : lit > -0.35f ? 3 : lit > -0.75f ? 2 : 1;
    if (band) return lit > 0.3f ? PX_HEX(0xe8d8b0) : lit > -0.4f ? PX_HEX(0xb8a888) : PX_HEX(0x6e6050);
    if (rib) i = i - 2 > 1 ? i - 2 : 1;
    else if (ribLit) i = i + 1 < 5 ? i + 1 : 5;
    return q->C[i];
}

// a steel drum standing on the floor at x: red, two ribs, a lit left side, a dark right side, an outline, a pale band;
// the lid bulges with k
static void draw_barrel(const px_col *C, float x, float y, float k) {
    float bulge = px_round(k * k * 2);
    drum_ctx q = {x, y, BW, BH, C};
    pp_shade(x - BW - 1, y - BH - 3, x + BW + 1, y + 0.5f, drum_shader, &q);
    px_ellipse(x, y - BH - bulge * 0.5f, BW - 0.5f, 2.2f + bulge * 0.4f, barrel_lid_fn, (void *)C, 1);
}

// a stave: a curved plate torn from the drum, its painted face and its dark inside showing as it turns; hot edges glow
static void draw_stave(const px_bit *b, const px_col *C, const px_col *FRr) {
    float fade = fminf(1, b->life / 0.5f), ca = cosf(b->a), sa = sinf(b->a), L = b->s;
    int face = cosf(b->a * 1.7f) > 0;
    for (float d = -L / 2; d <= L / 2 + 1e-4f; d += 0.5f) {
        float bow = (1 - powf(2 * d / L, 2)) * 1.2f, x = b->x + ca * d - sa * bow, y = b->y + sa * d + ca * bow;
        int hot = b->heat > 0.3f && fabsf(d) > L / 2 - 1;
        pp_dot(x + sa, y - ca, OUTLINE_C, fade);
        pp_dot(x, y, hot ? FRr[b->heat > 0.6f ? 3 : 5] : face ? C[4] : C[1], fade);
        pp_dot(x - sa, y + ca, face ? C[2] : OUTLINE_C, fade);
    }
    if (b->heat > 0.3f) pp_glow(b->x, b->y, 6, FRr[4], 0.25f * b->heat * fade);
}

// the lid: a disc turning as it flies (an ellipse whose width follows its spin), lying flat once it lands
static void draw_lid(const px_col *C, const lid_t *l, float a) {
    float w = fmaxf(0.8f, fabsf(cosf(l->a)) * 7.5f), h = fmaxf(1.2f, fabsf(sinf(l->a)) * 7.5f);
    float rx = l->rest ? 7.5f : w, ry = l->rest ? 1.6f : h;
    float cy = l->y - (l->rest ? 0.5f : 0);
    px_ellipse(l->x, cy, rx + 0.8f, ry + 0.8f, solid_outline, NULL, a);
    px_ellipse(l->x, cy, rx, ry, lid_fn, (void *)C, a);
}

static void start(void) {
    px_ps_init(&px_ps_shared, SEED, 0, (px_col[4]){F[6], F[5], F[3], F[2]});
    px_ps_shared.on_land = on_land;
    memset(&BL, 0, sizeof BL);
    BL.ps = &px_ps_shared;
    px_bits_init(&STAVES, 0);
    memset(&LIGHTS, 0, sizeof LIGHTS);
    memset(&LID, 0, sizeof LID);
    npools = 0;
    t_ = 0;
    blown = 0;
    px_fire_ramp(F, FR);
    px_heat_ramp(FR, HR);
}

static void step(double dt) {
    t_ += dt;
    float fdt = (float)dt;
    if (!blown) {
        // the drum strains: flame and smoke spitting from the seam under the lid, quicker as it goes
        float k = t_ / BLOW;
        if (px_chance(RNG, (6 + 30 * k * k) * fdt)) {
            float s = px_sign(RNG);
            float x = s * px_range(RNG, 4, 7);
            float vx = s * px_range(RNG, 20, 60);
            float vy = -px_range(RNG, 20, 60);
            float life = px_range(RNG, 0.15f, 0.3f);
            float size = px_range(RNG, 1.5f, 3);
            px_ps_spawn(&px_ps_shared, PK_FIRE, x, -BH + 1, vx, vy, life, 0, size, 0, 0);
            float sx = s * 6;
            float svx = s * px_range(RNG, 40, 140);
            float svy = -px_range(RNG, 20, 120);
            float slife = px_range(RNG, 0.1f, 0.25f);
            px_ps_spawn(&px_ps_shared, PK_SPARK, sx, -BH + 1, svx, svy, slife, PX_WHITE, 1, 0, 0);
        }
        if (px_chance(RNG, 10 * fdt)) {
            float x = px_range(RNG, -5, 5);
            float vx = px_range(RNG, -8, 8);
            float vy = -px_range(RNG, 15, 35);
            float life = px_range(RNG, 0.8f, 1.3f);
            float size = px_range(RNG, 2.5f, 4);
            px_ps_spawn(&px_ps_shared, PK_SMOKE, x, -BH, vx, vy, life, 0, size, 0, 0);
        }
        if (t_ >= BLOW) blow();
    }
    if (LID.on && !LID.rest) {
        LID.vy += 950 * fdt;
        LID.vx -= LID.vx * 0.4f * fdt;
        LID.x += LID.vx * fdt;
        LID.y += LID.vy * fdt;
        LID.a += LID.va * fdt;
        if (LID.y >= -1 && LID.vy > 0) {
            // a clank: sparks and dust where it lands, then it bounces flat and settles
            for (int i = 0; i < 6; i++) {
                float svx = px_range(RNG, -90, 90), svy = -px_range(RNG, 40, 140), life = px_range(RNG, 0.1f, 0.25f);
                px_ps_spawn(&px_ps_shared, PK_SPARK, LID.x, -1, svx, svy, life, PX_WHITE, 1, 0, 0);
            }
            for (int i = 0; i < 5; i++) {
                float x = LID.x + px_range(RNG, -4, 4);
                float vx = px_sign(RNG) * px_range(RNG, 15, 60);
                float vy = -px_range(RNG, 4, 18);
                float life = px_range(RNG, 0.35f, 0.7f);
                float size = px_range(RNG, 1.8f, 3);
                px_ps_spawn(&px_ps_shared, PK_DUST, x, -0.5f, vx, vy, life, ASH, size, 0, 0);
            }
            LID.y = -1;
            if (LID.vy > 160) { LID.vy *= -0.3f; LID.vx *= 0.5f; LID.va *= 0.5f; }
            else { LID.rest = 1; LID.a = (float)M_PI / 2; }
        }
    }
    px_bits_update(&STAVES, fdt);
    for (int i = STAVES.n - 1; i >= 0; i--) {
        px_bit *b = &STAVES.list[i];
        if (b->x < X0 + 8 || b->x > X1 - 8) {
            memmove(b, b + 1, (size_t)(STAVES.n - i - 1) * sizeof *b);
            STAVES.n--;
        } else if (b->heat > 0) b->heat = fmaxf(0, b->heat - fdt * 0.35f);
    }
    px_blazes_update(&BL, fdt);
    px_ps_update(&px_ps_shared, fdt);
    px_ps_cull(&px_ps_shared, X0, Y0, X1, Y1);
    px_fade_edges(&px_ps_shared, X0, X1, 24, Y1);
    px_lights_update(&LIGHTS, fdt);
}

static void draw(float unused) {
    (void)unused;
    const float t = t_;
    if (blown) {
        float u = t - BLOW, out = 1 - px_smooth(DUR - BLOW - 1, DUR - BLOW - 0.2f, u);
        px_scorch(HR, 10, u, 30, 2.2f, out, 3);
        // the spilled fuel: a dark slick on the floor, lit by its own fire, shrinking as it burns off
        float left = 1 - px_smooth(1.6f, 3.4f, u);
        if (left > 0)
            for (int i = 0; i < npools; i++) {
                const pool_t *q = &POOLS[i];
                for (int x = (int)floorf(-q->w * left); x <= (int)ceilf(q->w * left); x++) {
                    float e = fabsf((float)x) / (q->w * left + 0.01f);
                    int hx = (int)floorf(q->x + x);
                    px_col c = px_rand2(hx, (int)floorf(t * 12)) < 0.25f ? F[4] : OIL;
                    pp_dot(q->x + x, 1, c, out * (e < 0.8f ? 1 : 0.6f));
                    if (e < 0.6f) pp_dot(q->x + x, 2, OIL, out * 0.8f);
                }
            }
        float k = u / 0.45f;
        if (k < 1) px_band(0, 0.5f, 100 * px_ease_out_cubic(k), 0.16f, fmaxf(1, 4.5f * (1 - k)), 1.15f - k, BAND_RAMP_C, 1, 0);
    }
    px_sim_draw(&px_ps_shared, FR, 0);
    px_blazes_draw_back(&BL);

    if (!blown) {
        // the barrel, shaking harder, its lid bulging
        float k = t / BLOW, jx = sinf(t * 70) * k * k * 1.4f, jy = fabsf(sinf(t * 53)) * k * k * 0.8f;
        draw_barrel(BARREL, jx, -jy, k);
        pp_glow(0, -BH, 10 + 8 * k, F[4], 0.25f + 0.35f * k * k * (0.6f + 0.4f * sinf(t * 40)));
    } else {
        float u = t - BLOW, k = u / 0.45f;
        if (k < 1) px_band(0, 0.5f, 100 * px_ease_out_cubic(k), 0.16f, fmaxf(1, 4.5f * (1 - k)), 1.15f - k, BAND_RAMP_C, 2, 0);
    }
    px_sim_draw(&px_ps_shared, FR, 1);
    for (int i = 0; i < STAVES.n; i++) draw_stave(&STAVES.list[i], BARREL, FR);
    if (LID.on) draw_lid(BARREL, &LID, fminf(1, (DUR - t) / 0.4f));
    if (blown) {
        float u = t - BLOW;
        if (u < 0.08f) {
            float k2 = 1 - u / 0.08f, r = 18 * (0.85f + 0.15f * k2), y = -BH * 0.5f;
            pp_circle_c(0, y, r + 1.4f, F[2]);
            pp_circle_c(0, y, r, k2 > 0.45f ? F[6] : F[5]);
            pp_circle_c(0, y, r * 0.6f, k2 > 0.45f ? PX_WHITE : F[6]);
        }
        if (u < 0.22f) px_flare(0, -BH * 0.5f, 54 * powf(1 - u / 0.22f, 1.4f), 1 - u / 0.22f, F, 8);
        // the burning fuel lights the floor
        px_pool(0, 1, 90, 14, F[3], 0.5f * fmaxf(0, 1 - u / 0.7f) + 0.22f * (1 - px_smooth(1.6f, 3.4f, u)));
    }
    px_lights_draw(&LIGHTS);
}

const px_effect_t px_fx_barrel_explosion = {
    .name = "barrel explosion", .kind = "explosion", .w = SIZE_W, .h = SIZE_H, .ox = ORIGIN_X, .oy = ORIGIN_Y, .duration = DUR,
    .loop = 0, .bg = PX_BG_GROUND, .draw = draw, .start = start, .step = step,
};
