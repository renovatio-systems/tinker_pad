// Firework rocket: a rocket fizzes off the ground on a sparkling gold trail, coasts, and bursts into a palm: heavy gold
// fronds arc out, droop on glittering trails and crackle at the tips.
// Ported from pixelfx/fx/explosions/firework-rocket.js (Patch, MIT; the flare, the glitter and the crackle are adapted
// from Sprite Fusion's open-source sparkle, MIT, Copyright (c) 2026 Hugo Duprez).
#include <math.h>
#include <string.h>

#include "px_core.h"
#include "px_paint.h"
#include "px_shapes.h"
#include "px_sim.h"
#include "pixelfx.h"

#define DUR 3.8f
#define SEED 12
#define FLY 1.05
#define HIGH 192.0
#define DRAG 1.35
#define G 105.0
#define TRAIL 1.15
#define ORIGIN_X 150
#define ORIGIN_Y 288
#define SIZE_W 300
#define SIZE_H 300
#define MAX_FRONDS 9
#define MAX_PTS 160
#define MAX_POPS 96

// palette: #2a1406 #6a3a0c #b8701a #f0a830 #ffd860 #fff2b0 #ffffff; tips: #0c2a3a #1a5a78 #36a2c8 #7cd8f0 #c8f4ff #ffffff
static const px_col C[7] = {PX_HEX(0x2a1406), PX_HEX(0x6a3a0c), PX_HEX(0xb8701a), PX_HEX(0xf0a830), PX_HEX(0xffd860), PX_HEX(0xfff2b0), PX_WHITE};
static const px_col T[6] = {PX_HEX(0x0c2a3a), PX_HEX(0x1a5a78), PX_HEX(0x36a2c8), PX_HEX(0x7cd8f0), PX_HEX(0xc8f4ff), PX_WHITE};
static const px_col GREY_VAP = PX_HEX(0x5a5468), GREY_SMOKE = PX_HEX(0x4a4458);
static const px_col ROCKET_BODY = PX_HEX(0x5a4030), ROCKET_RED = PX_HEX(0xb8303a), ROCKET_RED_HI = PX_HEX(0xe86070), ROCKET_CAP = PX_HEX(0xd8d0c0);

typedef struct { float x, y, t; } pt_t;
typedef struct {
    float x, y, vx, vy, age, life, acc, seed;
    int npts;
    pt_t pts[MAX_PTS];
} frond_t;
typedef struct { float x, y, t0, life; px_col c; } pop_t;

#define PS px_ps_shared
static frond_t fronds[MAX_FRONDS];
static int nfronds;
static pop_t pops[MAX_POPS];
static int npops;
static px_lights lights;
static px_rng R;
static double t_;
static int burst;
static float bx, by, acc_;

static void at(double t, float *x, float *y) {
    *x = (float)(sin(t * 8) * 1.6 * (t / FLY));
    *y = (float)(-8 - HIGH * px_ease_out_quad((float)px_clamp01((float)(t / FLY))));
}

static void start(void) {
    R = px_rng_seed(SEED);
    px_col sparks[4] = {C[6], C[5], C[4], C[3]};
    px_ps_init(&PS, SEED, 0, sparks);
    memset(&lights, 0, sizeof lights);
    nfronds = 0;
    npops = 0;
    t_ = 0;
    burst = 0;
    acc_ = 0;
    px_lights_add(&lights, 0, -14, 24, C[4], 0.7f, 0.35f);
    // ignition: a puff of smoke and a spray of sparks off the ground
    for (int i = 0; i < 18; i++) {
        float a = -(float)M_PI / 2 + px_range(&R, -1.2f, 1.2f), sp = px_range(&R, 60, 180);
        float life = px_range(&R, 0.15f, 0.4f);
        px_ps_spawn(&PS, PK_SPARK, 0, -2, cosf(a) * sp, sinf(a) * sp * 0.6f, life, 0, 1, 0, 0);
    }
    for (int i = 0; i < 5; i++) {
        float x = px_range(&R, -3, 3), vx = px_range(&R, -20, 20), vy = -px_range(&R, 2, 10), life = px_range(&R, 0.6f, 1), size = px_range(&R, 3, 5);
        px_ps_spawn(&PS, PK_VAPOUR, x, -2, vx, vy, life, GREY_VAP, size, 0, 0);
    }
}

static void pop_add(float x, float y, float t0, float life, px_col c) {
    if (npops >= MAX_POPS) return;
    pops[npops++] = (pop_t){x, y, t0, life, c};
}

static void step(double dt) {
    t_ += dt;
    const double t = t_;
    float fdt = (float)dt;
    if (t < FLY) {
        // the climb: a hot tail spitting gold sparks, glitter left hanging, a thread of smoke
        float x, y, x2, y2;
        at(t, &x, &y);
        at(t - 0.02 > 0 ? t - 0.02 : 0, &x2, &y2);
        float vy = (y - y2) / 0.02f, vx = (x - x2) / 0.02f;
        acc_ += fdt * 90;
        for (; acc_ > 1; acc_--) {
            float a = (float)M_PI / 2 + px_range(&R, -0.45f, 0.45f), sp = px_range(&R, 30, 110);
            float life = px_range(&R, 0.15f, 0.4f);
            px_ps_spawn(&PS, PK_SPARK, x, y + 4, cosf(a) * sp + vx * 0.2f, sinf(a) * sp + vy * 0.15f, life, 0, 1, 0, 0);
            if (px_chance(&R, 0.25f)) {
                float sx = x + px_range(&R, -1.5f, 1.5f), sy = y + px_range(&R, 2, 6), svx = px_range(&R, -6, 6), svy = px_range(&R, 5, 20);
                float slife = px_range(&R, 0.4f, 0.9f);
                px_col c = px_chance(&R, 0.5f) ? C[5] : PX_WHITE;
                float size = px_chance(&R, 0.15f) ? 1.2f : 0.5f;
                px_ps_spawn(&PS, PK_STAR, sx, sy, svx, svy, slife, c, size, 0, 0);
            }
            if (px_chance(&R, 0.18f)) {
                float vx2 = px_range(&R, -4, 4), vy2 = px_range(&R, 4, 12), vlife = px_range(&R, 0.6f, 1.1f), vsize = px_range(&R, 1.2f, 2.2f);
                px_ps_spawn(&PS, PK_VAPOUR, x, y + 5, vx2, vy2, vlife, GREY_SMOKE, vsize, 0, 0);
            }
        }
    } else if (!burst) {
        burst = 1;
        at(FLY, &bx, &by);
        px_lights_add(&lights, bx, by, 82, C[4], 0.8f, 1.6f);
        px_lights_add(&lights, bx, by, 40, PX_WHITE, 0.6f, 0.08f);
        // the palm: heavy comets thrown up and out, a few low ones to the sides
        for (int i = 0; i < 9; i++) {
            float a = -(float)M_PI / 2 + ((i - 4) / 4.0f) * 1.4f + px_range(&R, -0.1f, 0.1f);
            float sp = px_range(&R, 180, 210) * (1 - 0.12f * fabsf((float)(i - 4)) / 4);
            frond_t *f = &fronds[nfronds++];
            memset(f, 0, sizeof *f);
            f->x = bx; f->y = by;
            f->vx = cosf(a) * sp;
            f->vy = sinf(a) * sp;
            f->life = px_range(&R, 1.8f, 2.15f);
            f->acc = px_next(&R);
            f->seed = px_range(&R, 0, 100);
        }
        for (int i = 0; i < 6; i++) {
            float x = bx + px_range(&R, -4, 4), y = by + px_range(&R, -4, 4), vx = px_range(&R, -20, 20), vy = px_range(&R, -15, 15);
            float life = px_range(&R, 1.8f, 2.6f), size = px_range(&R, 6, 10);
            px_ps_spawn(&PS, PK_VAPOUR, x, y, vx, vy, life, GREY_SMOKE, size, 0, 0);
        }
        for (int i = 0; i < 30; i++) {
            float a = px_range(&R, 0, PX_TAU), sp = px_range(&R, 40, 160);
            float life = px_range(&R, 0.15f, 0.35f);
            px_ps_spawn(&PS, PK_SPARK, bx, by, cosf(a) * sp, sinf(a) * sp, life, 0, 1, 0, 0);
        }
    }
    for (int i = nfronds - 1; i >= 0; i--) {
        frond_t *f = &fronds[i];
        f->age += fdt;
        float k = f->age / f->life;
        if (k >= 1) {
            for (int j = 0; j < 4; j++) {
                float x = f->x + px_range(&R, -5, 5), y = f->y + px_range(&R, -5, 5), t0 = (float)t + px_range(&R, 0, 0.2f), life = px_range(&R, 0.06f, 0.12f);
                px_col c = px_chance(&R, 0.5f) ? PX_WHITE : T[3];
                pop_add(x, y, t0, life, c);
            }
            memmove(&fronds[i], &fronds[i + 1], (size_t)(nfronds - i - 1) * sizeof(frond_t));
            nfronds--;
            continue;
        }
        f->vx -= f->vx * DRAG * fdt;
        f->vy -= f->vy * DRAG * fdt - G * fdt;
        f->x += f->vx * fdt;
        f->y += f->vy * fdt;
        if (f->npts < MAX_PTS) f->pts[f->npts++] = (pt_t){f->x, f->y, (float)t};
        else { memmove(&f->pts[0], &f->pts[1], (MAX_PTS - 1) * sizeof(pt_t)); f->pts[MAX_PTS - 1] = (pt_t){f->x, f->y, (float)t}; }
        while (f->npts > 3 && t - f->pts[0].t > TRAIL) { memmove(&f->pts[0], &f->pts[1], (size_t)(f->npts - 1) * sizeof(pt_t)); f->npts--; }
        // glitter shed all along: specks that hang, twinkle and drift down
        f->acc += fdt * 34;
        for (; f->acc > 1; f->acc--) {
            float x = f->x + px_range(&R, -1, 1), y = f->y + px_range(&R, -1, 1);
            float vx = f->vx * 0.1f + px_range(&R, -5, 5), vy = px_range(&R, 0, 14), life = px_range(&R, 0.5f, 1.1f);
            px_col c = px_chance(&R, 0.6f) ? C[5] : PX_WHITE;
            float size = px_chance(&R, 0.12f) ? px_range(&R, 1, 1.5f) : 0.5f;
            px_ps_spawn(&PS, PK_STAR, x, y, vx, vy, life, c, size, 0, 0);
        }
    }
    for (int i = npops - 1; i >= 0; i--)
        if (t > pops[i].t0 + pops[i].life) { memmove(&pops[i], &pops[i + 1], (size_t)(npops - i - 1) * sizeof(pop_t)); npops--; }
    px_ps_update(&PS, fdt);
    px_ps_cull(&PS, -ORIGIN_X + 2, -ORIGIN_Y + 2, SIZE_W - ORIGIN_X - 2, SIZE_H - ORIGIN_Y - 2);
    px_lights_update(&lights, fdt);
}

typedef struct { px_col a, b; } two_t;
static px_col pick_two(float u, void *ctx) { const two_t *c = ctx; return u < 0.5f ? c->a : c->b; }

static void draw(float t_arg) {
    (void)t_arg;
    const double t = t_;
    px_ps_draw(&PS, 1); // the back layer
    if (t < FLY) {
        // the rocket: a little tube on a stick, a white-hot tail flickering under it
        float x, y;
        at(t, &x, &y);
        pp_line(x, y + 4, x, y + 12, ROCKET_BODY);
        pp_rect(x - 1, y - 3, 3, 7, ROCKET_RED);
        pp_px(x - 1, y - 3, ROCKET_RED_HI);
        pp_px(x, y - 4, ROCKET_CAP);
        float fl = 2 + (sin(t * 70) > 0 ? 1 : 0);
        two_t fc = {PX_WHITE, C[5]};
        pp_line_fn(x, y + 4, x, y + 4 + fl, pick_two, &fc);
        pp_glow(x, y + 5, 9, C[4], 0.6f);
    }
    for (int fi = 0; fi < nfronds; fi++) {
        const frond_t *f = &fronds[fi];
        float k = f->age / f->life;
        // the frond: a thick gold trail, hot near the head, cooling and dithering out behind
        for (int j = f->npts - 1; j > 0; j--) {
            float u = (float)((t - f->pts[j].t) / TRAIL);
            if (u >= 1) break;
            px_col c = u < 0.08f ? C[6] : u < 0.25f ? C[5] : u < 0.5f ? C[4] : u < 0.75f ? C[3] : C[2];
            float a = powf(1 - u, 0.6f) * (1.25f - k * 0.45f);
            pp_line_alpha(f->pts[j].x, f->pts[j].y, f->pts[j - 1].x, f->pts[j - 1].y, c, a);
            if (u < 0.7f) pp_line_alpha(f->pts[j].x + 1, f->pts[j].y, f->pts[j - 1].x + 1, f->pts[j - 1].y, u < 0.25f ? C[5] : u < 0.5f ? C[3] : C[2], a * 0.85f);
            if (u < 0.35f) pp_line_alpha(f->pts[j].x, f->pts[j].y + 1, f->pts[j - 1].x, f->pts[j - 1].y + 1, C[3], a * 0.6f);
        }
        if (k > 0.8f && sinf((float)t * 55 + f->seed) < 0) continue;
        pp_rect(f->x - 0.5f, f->y - 0.5f, 2, 2, k < 0.5f ? PX_WHITE : C[6]);
        if (k < 0.6f) {
            static const int DX[4] = {-1, 2, 0, 0}, DY[4] = {0, 0, -1, 2};
            for (int i = 0; i < 4; i++) pp_px(f->x + DX[i], f->y + DY[i], C[5]);
        }
        pp_glow(f->x, f->y, 10, C[4], 0.6f * (1 - k * 0.5f));
    }
    for (int i = 0; i < npops; i++) {
        const pop_t *q = &pops[i];
        float u = (float)((t - q->t0) / q->life);
        if (u < 0 || u > 1) continue;
        pp_sparkle(q->x, q->y, 2.8f * sinf((float)M_PI * u), q->c, T[2], 0.5f);
    }
    // the burst: a white heart for two frames, a flare turning
    double b = t - FLY;
    if (b >= 0 && b < 0.26) {
        float u = (float)(b / 0.26), L = 30 * powf(1 - u, 1.3f);
        for (int i = 0; i < 8; i++) {
            int diag = i % 2 == 1;
            float an = u * 0.5f + (i * PX_TAU) / 8, len = diag ? L * 0.45f : L, ca = cosf(an), sa = sinf(an);
            for (float d = 0; d <= len; d += 0.5f) {
                float v = d / len;
                pp_dot(bx + ca * d, by + sa * d, v < 0.3f ? PX_WHITE : v < 0.65f ? C[5] : C[4], v < 0.7f ? 1 : 1 - (v - 0.7f) / 0.35f);
            }
        }
        if (b < 0.07) pp_circle_c(bx, by, 2.5f, PX_WHITE);
        pp_glow(bx, by, 4 + L * 1.2f, C[4], 0.35f);
    }
    px_ps_draw(&PS, 0);
    px_lights_draw(&lights);
}

const px_effect_t px_fx_firework_rocket = {
    .name = "firework rocket", .kind = "explosion", .w = SIZE_W, .h = SIZE_H, .ox = ORIGIN_X, .oy = ORIGIN_Y, .duration = DUR,
    .loop = 0, .bg = PX_BG_SKY, .draw = draw, .start = start, .step = step,
};
