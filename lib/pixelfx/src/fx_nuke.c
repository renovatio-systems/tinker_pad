// Nuke: a blinding white frame, then a fireball lifts on a thin stem into a wide rolling cap that glows from inside;
// a white skirt flashes and a dust surge sweeps the floor.
// Ported from pixelfx/fx/explosions/nuke.js (Patch, MIT; the fire puffs, sparks and embers are adapted from Sprite
// Fusion's open-source explosion, MIT, Copyright (c) 2026 Hugo Duprez).
// Parts adapted from Sprite Fusion's open-source pixel art VFX (https://www.spritefusion.com/pixel-art-vfx),
// MIT License, Copyright (c) 2026 Hugo Duprez.
#include <math.h>
#include <string.h>

#include "px_core.h"
#include "px_explosion.h"
#include "px_paint.h"
#include "px_shapes.h"
#include "px_sim.h"
#include "pixelfx.h"

#define DUR 9.0f
#define SEED 5
#define SIZE_W 400
#define SIZE_H 320
#define ORIGIN_X 200
#define ORIGIN_Y 284
#define FLASH 0.05f
#define LIFT 0.07f
#define SKIRT0 0.55f
#define SKIRT1 1.75f
#define X0 (-ORIGIN_X + 3)
#define X1 (SIZE_W - ORIGIN_X - 3)
#define Y0 (-ORIGIN_Y + 3)
#define Y1 (SIZE_H - ORIGIN_Y - 3)
#define RNG (&px_ps_shared.R)
#define N_VEIL 72
#define N_SKIRT 110

static const px_col F[8] = {PX_HEX(0x4a1712), PX_HEX(0xc9281f), PX_HEX(0xf2561d), PX_HEX(0xff8a2a), PX_HEX(0xffc23d), PX_HEX(0xffe26b), PX_HEX(0xfff3a6), PX_WHITE};
// the cap's smoke: a lit crescent, two mid tones, a dark underside, the darkest hollow
static const px_col CAP[5] = {PX_HEX(0xa0918c), PX_HEX(0x7c6f6e), PX_HEX(0x5f5458), PX_HEX(0x40373f), PX_HEX(0x271f27)};
static px_col DUST[5];
static px_col FR[9], HR[10];

typedef struct { float a, s, w, e, dx, dy; } veil_t;
typedef struct { float ph, v, s, w, e, dx, dy; } skirt_t;

static px_plume_t PLUME;
static px_column_t COLUMN;
static px_lights LIGHTS;
static veil_t VEIL[N_VEIL];
static skirt_t SKIRT[N_SKIRT];
static float t_;
static int boomed;

static void on_fray(void *ctx, float x, float y, float r, float ux, float uy) {
    (void)ctx;
    float vx = ux * px_range(RNG, 10, 26);
    float vy = uy * px_range(RNG, 4, 12) - px_range(RNG, 2, 8);
    float life = px_range(RNG, 1, 1.7f);
    int ci = px_int(RNG, 0, 1);
    float size = r * px_range(RNG, 0.3f, 0.45f);
    px_ps_spawn(&px_ps_shared, PK_SMOKE, x, y, vx, vy, life, CAP[ci], size, 0, 0);
}

static void start(void) {
    px_ps_init(&px_ps_shared, SEED, 0, (px_col[4]){F[6], F[5], F[3], F[2]});
    memset(&LIGHTS, 0, sizeof LIGHTS);
    t_ = 0;
    boomed = 0;
    px_fire_ramp(F, FR);
    px_heat_ramp(FR, HR);
    // the dust colours: a light tint, the dust, and three darker mixes
    px_col dust = PX_HEX(0x8a7466);
    DUST[0] = px_mix(dust, PX_WHITE, 0.22f);
    DUST[1] = dust;
    DUST[2] = px_mix(dust, PX_HEX(0x3a3040), 0.35f);
    DUST[3] = px_mix(dust, PX_HEX(0x2a2330), 0.6f);
    DUST[4] = px_mix(dust, PX_HEX(0x1c1720), 0.8f);
    // the plume and the column are made before any blast, so their draws come first (as in the original)
    px_plume_defaults(&PLUME);
    PLUME.x = 0; PLUME.y = -26; PLUME.rise = 152; PLUME.tau = 1.7f; PLUME.drift = 3;
    PLUME.tube[0] = 14; PLUME.tube[1] = 26; PLUME.ring[0] = 4; PLUME.ring[1] = 46; PLUME.grow = 1.6f; PLUME.n = 50;
    PLUME.size[0] = 9.5f; PLUME.size[1] = 14.5f; PLUME.swell = 0.45f;
    PLUME.spin = 2.4f; PLUME.spinTau = 2.4f; PLUME.heat = 1.25f; PLUME.cool = 0.42f; PLUME.under = 0.6f; PLUME.tilt = 0.16f;
    PLUME.squash = 0.48f; PLUME.fade[0] = 6.0f; PLUME.fade[1] = 8.3f; PLUME.spread = 26;
    PLUME.style = 1; PLUME.inner = 1; PLUME.hollow = 1;
    PLUME.has_fray = 1; PLUME.fray_t0 = 4; PLUME.fray_rate = 1.6f; PLUME.fray_t1 = 6.4f;
    PLUME.on_fray = on_fray;
    PLUME.fray_ctx = NULL;
    px_plume_init(&PLUME, RNG);
    px_column_init(&COLUMN, RNG, 84, 125, 5.5f, 7, 3.5f, 22, 1);
    COLUMN.sway = 1.4f;
    // the condensation skirt: a veil arching over the cap and a bell flaring round the stem
    for (int i = 0; i < N_VEIL; i++) {
        veil_t *v = &VEIL[i];
        v->a = -(float)M_PI * ((i + px_range(RNG, 0.2f, 0.8f)) / N_VEIL);
        v->s = px_range(RNG, 6, 10);
        v->w = px_range(RNG, 0.97f, 1.06f);
        v->e = px_range(RNG, 0.6f, 1.3f);
        v->dx = px_range(RNG, -1, 1);
        v->dy = px_range(RNG, -1, 0.2f);
    }
    for (int i = 0; i < N_SKIRT; i++) {
        skirt_t *q = &SKIRT[i];
        q->ph = px_range(RNG, 0, PX_TAU);
        q->v = px_range(RNG, 0, 1);
        q->s = px_range(RNG, 5, 9);
        q->w = px_range(RNG, 0.9f, 1.06f);
        q->e = px_range(RNG, 0.6f, 1.3f);
        q->dx = px_range(RNG, -1, 1);
        q->dy = px_range(RNG, -1, 0.4f);
    }
}

static void boom(void) {
    px_lights_add(&LIGHTS, 0, -60, 150, F[4], 0.7f, 1.6f);
    // the fireball's first fire, sparks and embers
    for (int i = 0; i < 26; i++) {
        float a = px_range(RNG, -(float)M_PI, 0), d = px_range(RNG, 4, 22), sp = px_range(RNG, 40, 160);
        float life = px_range(RNG, 0.6f, 1.1f), size = px_range(RNG, 7, 12);
        int flag = px_chance(RNG, 0.5f) ? PF_SMOKES | PF_BIG : 0;
        px_ps_spawn(&px_ps_shared, PK_FIRE, cosf(a) * d, -26 + sinf(a) * d, cosf(a) * sp, sinf(a) * sp * 0.7f - 30, life, 0, size, 0, flag);
    }
    for (int i = 0; i < 90; i++) {
        float a = px_range(RNG, -(float)M_PI - 0.3f, 0.3f), sp = px_range(RNG, 200, 420);
        float life = px_range(RNG, 0.3f, 0.8f);
        px_ps_spawn(&px_ps_shared, PK_SPARK, cosf(a) * 18, -26 + sinf(a) * 18, cosf(a) * sp, sinf(a) * sp - 60, life, PX_WHITE, 1, 0, 0);
    }
    for (int i = 0; i < 50; i++) {
        float a = px_range(RNG, -(float)M_PI, 0), sp = px_range(RNG, 30, 140);
        float life = px_range(RNG, 1.6f, 3.4f);
        px_ps_spawn(&px_ps_shared, PK_EMBER, cosf(a) * 20, -26 + sinf(a) * 20, cosf(a) * sp, sinf(a) * sp - 60, life, F[3], 1, 0, 0);
    }
    // the base surge: dust thrown out along the floor in every direction, racing to the edges; a slower ring behind
    for (int i = 0; i < 120; i++) {
        int slow = i >= 92;
        float a = px_range(RNG, 0, PX_TAU), c = cosf(a), s = sinf(a);
        float sp = slow ? px_range(RNG, 110, 200) : px_range(RNG, 240, 440);
        float yy = s * 14 * 0.16f - px_range(RNG, 1, 3);
        float vy = s * sp * (s > 0 ? 0.06f : 0.14f) - px_range(RNG, 0, slow ? 6 : 3);
        float life = px_range(RNG, 1.8f, 3);
        float size = slow ? px_range(RNG, 8, 11) : px_range(RNG, 5, 9);
        float delay = px_range(RNG, 0.05f, 0.2f);
        px_ps_spawn(&px_ps_shared, PK_SMOKE, c * 14, yy, c * sp, vy, life, DUST[1], size, delay, 0);
    }
    for (int i = 0; i < 40; i++) {
        float u = px_range(RNG, -1, 1), a = -(float)M_PI / 2 + u * 0.7f, sp = px_range(RNG, 150, 380) * (1 - 0.4f * fabsf(u));
        float life = px_range(RNG, 1.2f, 2);
        px_col pc = DUST[(int)floorf(px_next(RNG) * 3)];
        float sg = px_chance(RNG, 0.4f) ? 2 : 1;
        px_ps_spawn(&px_ps_shared, PK_GRIT, u * 12, -1, cosf(a) * sp, sinf(a) * sp, life, pc, sg, 0, 0);
    }
}

static void update(double dt) {
    float fdt = (float)dt;
    t_ += fdt;
    if (!boomed && t_ >= LIFT) { boomed = 1; boom(); }
    if (t_ >= LIFT) px_plume_update(&PLUME, fdt);
    float sx, sy, stube, sring, sg;
    px_plume_shape(&PLUME, PLUME.t, &sx, &sy, &stube, &sring, &sg);
    float hot = px_plume_hot(&PLUME);
    px_column_update(&COLUMN, fdt, sy + stube * 0.3f, t_ > 0.35f && t_ < 4.9f ? 1 : 0);
    // afterwinds: dust drawn in along the floor and up the stem
    if (t_ > 0.9f && t_ < 4.6f && px_chance(RNG, 9 * fdt)) {
        float s = px_sign(RNG);
        float x = s * px_range(RNG, 50, 160), y = -px_range(RNG, 2, 6);
        float vx = -s * px_range(RNG, 20, 45), vy = -px_range(RNG, 0, 6);
        float life = px_range(RNG, 1.2f, 1.8f), size = px_range(RNG, 5, 8);
        px_ps_spawn(&px_ps_shared, PK_VAPOUR, x, y, vx, vy, life, DUST[1], size, 0, 0);
    }
    if (t_ > 0.3f && t_ < 3.4f && px_chance(RNG, 14 * hot * fdt)) {
        float a = px_range(RNG, 0, PX_TAU);
        float vx = cosf(a) * px_range(RNG, 30, 80), vy = -px_range(RNG, 10, 50), life = px_range(RNG, 1.4f, 2.6f);
        px_ps_spawn(&px_ps_shared, PK_EMBER, sx + cosf(a) * (sring + stube), sy + sinf(a) * stube * 0.5f, vx, vy, life, F[3], 1, 0, 0);
    }
    px_draft(&px_ps_shared, fdt, 0, sy + stube * 0.3f, 9, 160, 4, 120, 14, 170, 1 - px_smooth(4.4f, 5.4f, t_));
    px_ps_update(&px_ps_shared, fdt);
    px_ps_cull(&px_ps_shared, X0, Y0, X1, Y1);
    px_fade_edges(&px_ps_shared, X0, X1, 34, Y1);
    px_lights_update(&LIGHTS, fdt);
}

// light over most of the canvas, brightest near (cx, cy), falling to nothing just inside the canvas edges
typedef struct { float cx, cy, rx, up, down, k; px_col c; } wash_ctx;
static px_col wash_shader(float x, float y, pp_out *out, void *ctx) {
    const wash_ctx *w = ctx;
    float d = hypotf((x - w->cx) / w->rx, (y - w->cy) / (y < w->cy ? w->up : w->down));
    out->l = w->c;
    out->k = w->k * (1 - px_smooth(0, 1, d));
    return 0;
}
static void wash(float cx, float cy, px_col c, float k) {
    float rx = fminf(ORIGIN_X + cx, SIZE_W - ORIGIN_X - cx) - 4, up = ORIGIN_Y + cy - 4, down = SIZE_H - ORIGIN_Y - cy - 4;
    wash_ctx w = {cx, cy, rx, up, down, k, c};
    pp_shade(-ORIGIN_X, -ORIGIN_Y, SIZE_W - ORIGIN_X - 1, SIZE_H - ORIGIN_Y - 1, wash_shader, &w);
}

static float lerpf(float a, float b, float t) { return a + (b - a) * t; }

// the condensation skirt: a white veil that flashes over the cap and a bell that flares round the stem, edged with a
// crisp white rim, then evaporates into wisps that drift apart and thin; far half behind the cloud, near in front
static void skirt_draw(float t, float sy, float stube, float sring, int back) {
    float u = (t - SKIRT0) / (SKIRT1 - SKIRT0);
    if (u <= 0 || u >= 1) return;
    float a = fminf(1, u / 0.06f) * powf(1 - u, 1.5f) * 0.6f, capR = (sring + stube) * 1.1f;
    float y0 = sy + stube * 0.3f, y1 = sy * 0.55f;
    if (!back) {
        for (int i = 0; i < N_VEIL; i++) {
            const veil_t *q = &VEIL[i];
            float ev = u * u * q->e, R = capR * q->w * (1 + ev * 0.2f);
            pp_disc_c(cosf(q->a) * R + q->dx * ev * 10, sy + sinf(q->a) * (stube * 1.15f + 6) * q->w + q->dy * ev * 8, q->s * (1 - 0.5f * u), PX_WHITE, a * 0.38f);
        }
    }
    for (int i = 0; i < N_SKIRT; i++) {
        const skirt_t *q = &SKIRT[i];
        float z = sinf(q->ph);
        if ((z < 0) != (back != 0)) continue;
        float R = lerpf(capR * 0.82f, 13, powf(q->v, 0.6f)) * q->w, ev = u * u * q->e;
        float x = cosf(q->ph) * R * (1 + ev * 0.25f) + q->dx * ev * 10, y = lerpf(y0, y1, q->v) + z * R * 0.18f + q->dy * ev * 8;
        pp_disc_c(x, y, q->s * (1 - 0.55f * u), PX_WHITE, a * (back ? 0.3f : 0.55f) * (1 - q->v * 0.3f));
    }
    // the bell's crisp lower edge, dithering away as it evaporates
    if (u < 0.7f) {
        float R = 13 * 1.25f, k = 1 - u / 0.7f;
        for (int i = 0; i < 64; i++) {
            float g = ((float)i / 64) * PX_TAU, z = sinf(g);
            if ((z < 0) != (back != 0)) continue;
            pp_dot(cosf(g) * R * (1 + u * 0.6f), y1 + 2 + z * R * 0.22f, PX_WHITE, k * (back ? 0.6f : 1));
        }
    }
}

// the haze under the cap, its heart still warm while the inside glows
typedef struct { float E, gone; } haze_ctx;
static px_col haze_col(float d, void *ctx) {
    const haze_ctx *h = ctx;
    return d < 0.55f * h->E ? px_mix(CAP[4], FR[d < 0.3f * h->E ? 5 : 6], 0.75f * h->E) : CAP[4];
}
static float haze_alpha(float d, void *ctx) {
    const haze_ctx *h = ctx;
    return (d < 0.6f ? 0.8f : d < 0.85f ? 0.5f : 0.22f) * (1 - h->gone);
}

// the ring of the shock in the air: cut off by the floor and the canvas
typedef struct { float cy, r, u; } shock_ctx;
static float shock_alpha(float v, float a, void *ctx) {
    (void)v;
    const shock_ctx *s = ctx;
    float y = s->cy + sinf(a) * s->r;
    int out = y > 0 || fabsf(cosf(a) * s->r) > ORIGIN_X - 3 || y < 3 - ORIGIN_Y;
    return out ? 0 : 1.1f - s->u;
}

static void draw(float unused) {
    (void)unused;
    const float t = t_;
    if (t >= FLASH) {
        // back: the shock along the floor, the back fire, the far skirt, the cap, the haze and the stem, the near skirt
        float sx, sy, stube, sring, sg;
        px_plume_shape(&PLUME, PLUME.t, &sx, &sy, &stube, &sring, &sg);
        float k = (t - LIFT) / 0.8f;
        px_col ground_ramp[4] = {DUST[2], DUST[0], F[5], F[7]};
        if (k > 0 && k < 1) px_band(0, 0.5f, 196 * px_ease_out_cubic(k), 0.16f, fmaxf(1, 5 * (1 - k)), 1.15f - k, ground_ramp, 1, 0);
        px_sim_draw(&px_ps_shared, FR, 0);
        skirt_draw(t, sy, stube, sring, 1);
        px_plume_draw(&PLUME, FR, CAP, 5, NULL, NULL);
        // the dark hollow under the cap where the stem goes in
        float E = px_plume_ember(&PLUME);
        float gone = px_smooth(PLUME.fade[0], PLUME.fade[1] - 0.6f, t - LIFT);
        if (gone < 1) {
            float hy = sy + stube * 0.42f, rx = sring * 0.7f + 5, ry = stube * 0.28f + 2;
            haze_ctx hc = {E, gone};
            px_haze_fn(0, hy, rx, ry, haze_col, haze_alpha, &hc);
        }
        float top = sy + stube * 0.3f;
        px_column_draw(&COLUMN, top, FR, DUST, 5, fminf(1, fmaxf(0, 1 - t / 1.8f)), E * 0.8f);
        skirt_draw(t, sy, stube, sring, 0);
        px_pool(0, 1, 140, 16, F[3], 0.3f * px_plume_hot(&PLUME));
    } else {
        // the blinding frame: a white-hot core in a wash of white light that fades out before the canvas edges
        wash(0, -40, PX_WHITE, 1.6f);
        pp_circle_c(0, -40, 64, PX_WHITE);
        return;
    }
    // front: the crisp white-hot sphere, the fireball's fire, the shock in the air, the light of it
    float k = (t - LIFT) / 0.8f;
    px_col ground_ramp[4] = {DUST[2], DUST[0], F[5], F[7]};
    if (k > 0 && k < 1) px_band(0, 0.5f, 196 * px_ease_out_cubic(k), 0.16f, fmaxf(1, 5 * (1 - k)), 1.15f - k, ground_ramp, 2, 0);
    float f = (t - FLASH) / 0.13f;
    if (f < 1) {
        float r = 22 + 8 * f;
        pp_circle_c(0, -26, r + 1.5f, F[2]);
        pp_circle_c(0, -26, r, f < 0.5f ? F[6] : F[5]);
        pp_circle_c(0, -26, r * 0.62f, f < 0.5f ? PX_WHITE : F[6]);
    }
    px_sim_draw(&px_ps_shared, FR, 1);
    float u = (t - FLASH) / 0.7f;
    if (u < 1) {
        float r = 30 + 250 * px_ease_out_cubic(u), cy = -26;
        shock_ctx sc = {cy, r, u};
        px_col rc = u < 0.3f ? PX_WHITE : F[6];
        px_ring_fa(0, cy, r, fmaxf(1, 2.5f * (1 - u)), rc, shock_alpha, &sc);
        px_glow_dome(0, cy, r, 7, F[5], 0.3f * (1 - u), 3 - ORIGIN_X, 3 - ORIGIN_Y, SIZE_W - ORIGIN_X - 4, 0);
    }
    float w = expf(-(t - FLASH) / 0.13f);
    if (w > 0.02f) wash(0, -40, PX_WHITE, 0.9f * w);
    px_lights_draw(&LIGHTS);
}

const px_effect_t px_fx_nuke = {
    .name = "nuke", .kind = "explosion", .w = SIZE_W, .h = SIZE_H, .ox = ORIGIN_X, .oy = ORIGIN_Y, .duration = DUR,
    .loop = 0, .bg = PX_BG_GROUND, .draw = draw, .start = start, .step = update,
};
