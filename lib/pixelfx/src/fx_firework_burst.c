// Firework burst: a shell climbs, slows and bursts into a sphere of coloured trailing stars round a gold core; they
// droop, crackle into white pops and fade, leaving glitter.
// Ported from pixelfx/fx/explosions/firework-burst.js (Patch, MIT; the flare, the twinkling crosses and the glitter
// are adapted from Sprite Fusion's open-source sparkle, MIT, Copyright (c) 2026 Hugo Duprez).
#include <math.h>
#include <string.h>

#include "px_core.h"
#include "px_paint.h"
#include "px_sim.h"
#include "pixelfx.h"

#define DUR 3.6f
#define SEED 9
#define RISE 0.42
#define Y0 72.0
#define DRAG 2.6
#define G 88.0
#define TRAIL 0.34
#define TURN 0.22
#define MAX_STARS 96
#define MAX_PTS 48
#define MAX_POPS 256

static const px_col C[7] = {PX_HEX(0x3d0a33), PX_HEX(0x701560), PX_HEX(0xb0228f), PX_HEX(0xf53cd1), PX_HEX(0xff86e6), PX_HEX(0xffd2f6), PX_WHITE};
static const px_col K[7] = {PX_HEX(0x4a2c08), PX_HEX(0x86520c), PX_HEX(0xc48412), PX_HEX(0xf0b424), PX_HEX(0xffe066), PX_HEX(0xfff6c4), PX_WHITE};
static const px_col GREY = PX_HEX(0x4a4458);

typedef struct { float x, y, t; } pt_t;
typedef struct {
    float x, y, vx, vy, life, age;
    const px_col *ramp, *first;
    int big;
    pt_t pts[MAX_PTS];
    int npts;
    float acc, seed;
} star_t;
typedef struct { float x, y, t0, life; px_col c; } pop_t;

#define PS px_ps_shared
static star_t stars[MAX_STARS];
static int nstars;
static pop_t pops[MAX_POPS];
static int npops;
static px_lights lights;
static px_rng R;
static double t_;
static int burst;

static void shell(int n, float speed, const px_col *ramp, float lo, float hi, const px_col *first) {
    for (int i = 0; i < n && nstars < MAX_STARS; i++) {
        float z = px_range(&R, -1, 1), a = px_range(&R, 0, PX_TAU), s = sqrtf(1 - z * z), v = speed * px_range(&R, 0.93f, 1.05f);
        star_t *st = &stars[nstars++];
        memset(st, 0, sizeof *st);
        st->vx = cosf(a) * s * v;
        st->vy = sinf(a) * s * v;
        st->life = px_range(&R, lo, hi);
        st->ramp = ramp;
        st->first = first;
        st->big = px_chance(&R, 0.2f);
        st->acc = px_next(&R);
        st->seed = px_range(&R, 0, 100);
    }
}

static void pop_add(float x, float y, float t0, float life, px_col c) {
    if (npops >= MAX_POPS) return;
    pops[npops++] = (pop_t){x, y, t0, life, c};
}

static void start(void) {
    R = px_rng_seed(SEED);
    px_col sparks[4] = {K[6], K[5], K[4], K[3]};
    px_ps_init(&PS, SEED, 0, sparks);
    memset(&lights, 0, sizeof lights);
    nstars = 0;
    npops = 0;
    t_ = 0;
    burst = 0;
}

static void step(double dt) {
    t_ += dt;
    const double t = t_;
    float fdt = (float)dt;
    // the shell climbs, slowing, shedding a fizz of gold sparks
    if (t < RISE) {
        float y = Y0 * (1 - px_ease_out_cubic((float)(t / RISE)));
        if (px_chance(&R, 50 * fdt)) {
            float x = px_range(&R, -0.5f, 0.5f), vx = px_range(&R, -25, 25), vy = px_range(&R, 20, 70), life = px_range(&R, 0.15f, 0.35f);
            px_ps_spawn(&PS, PK_SPARK, x, (float)y + 2, vx, vy, life, 0, 1, 0, 0);
        }
        if (px_chance(&R, 14 * fdt)) {
            float x = px_range(&R, -1, 1), vx = px_range(&R, -3, 3), vy = px_range(&R, 5, 15), life = px_range(&R, 0.5f, 0.8f), size = px_range(&R, 1.5f, 2.5f);
            px_ps_spawn(&PS, PK_VAPOUR, x, (float)y + 3, vx, vy, life, GREY, size, 0, 0);
        }
    }
    if (!burst && t >= RISE) {
        burst = 1;
        px_lights_add(&lights, 0, 0, 110, C[4], 0.6f, 1.5f);
        px_lights_add(&lights, 0, 0, 30, PX_WHITE, 0.5f, 0.07f);
        shell(66, 236, C, 1.35f, 1.9f, K);
        shell(26, 120, K, 1.0f, 1.4f, K);
        // the burst charge's smoke, drifting where the shell broke
        for (int i = 0; i < 7; i++) {
            float a = px_range(&R, 0, PX_TAU), d = px_range(&R, 0, 8);
            float vx = cosf(a) * px_range(&R, 10, 30), vy = sinf(a) * px_range(&R, 10, 30);
            float life = px_range(&R, 2.2f, 3), size = px_range(&R, 6, 11);
            px_ps_spawn(&PS, PK_VAPOUR, cosf(a) * d, sinf(a) * d, vx, vy, life, GREY, size, 0, 0);
        }
        for (int i = 0; i < 24; i++) {
            float a = px_range(&R, 0, PX_TAU), sp = px_range(&R, 40, 140);
            float life = px_range(&R, 0.15f, 0.35f);
            px_ps_spawn(&PS, PK_SPARK, 0, 0, cosf(a) * sp, sinf(a) * sp, life, 0, 1, 0, 0);
        }
    }
    for (int i = nstars - 1; i >= 0; i--) {
        star_t *s = &stars[i];
        s->age += fdt;
        float k = s->age / s->life;
        if (k >= 1) {
            // the star crackles out in a few white pops
            int np = 2 + (s->big ? 1 : 0);
            for (int j = 0; j < np; j++) {
                float x = s->x + px_range(&R, -3, 3), y = s->y + px_range(&R, -3, 3), t0 = (float)t + px_range(&R, 0, 0.18f), life = px_range(&R, 0.06f, 0.12f);
                px_col c = px_chance(&R, 0.6f) ? PX_WHITE : s->ramp[5];
                pop_add(x, y, t0, life, c);
            }
            memmove(&stars[i], &stars[i + 1], (size_t)(nstars - i - 1) * sizeof(star_t));
            nstars--;
            continue;
        }
        s->vx -= s->vx * DRAG * fdt;
        s->vy -= s->vy * DRAG * fdt - G * fdt;
        s->x += s->vx * fdt;
        s->y += s->vy * fdt;
        // the trail: points, oldest dropped once they are TRAIL seconds old
        if (s->npts < MAX_PTS) s->pts[s->npts++] = (pt_t){s->x, s->y, (float)t};
        else { memmove(&s->pts[0], &s->pts[1], (MAX_PTS - 1) * sizeof(pt_t)); s->pts[MAX_PTS - 1] = (pt_t){s->x, s->y, (float)t}; }
        while (s->npts > 3 && t - s->pts[0].t > TRAIL) { memmove(&s->pts[0], &s->pts[1], (size_t)(s->npts - 1) * sizeof(pt_t)); s->npts--; }
        // glitter shed along the way: specks that hang, twinkle and fall
        s->acc += fdt * (k < 0.25f ? 4 : 11);
        for (; s->acc > 1; s->acc--) {
            float vx = s->vx * 0.15f + px_range(&R, -6, 6), vy = s->vy * 0.15f + px_range(&R, 0, 10), life = px_range(&R, 0.35f, 0.8f);
            px_col c = px_chance(&R, 0.5f) ? K[5] : PX_WHITE;
            float size = px_chance(&R, 0.15f) ? px_range(&R, 1, 1.6f) : 0.5f;
            px_ps_spawn(&PS, PK_STAR, s->x, s->y, vx, vy, life, c, size, 0, 0);
        }
    }
    for (int i = npops - 1; i >= 0; i--)
        if (t > pops[i].t0 + pops[i].life) { memmove(&pops[i], &pops[i + 1], (size_t)(npops - i - 1) * sizeof(pop_t)); npops--; }
    px_ps_update(&PS, fdt);
    px_lights_update(&lights, fdt);
}

// an 8-ray flare: long rays on the axes with a white core and tinted ends, short gold diagonals, turning slowly
static void flare_rays(float L, float ang) {
    if (L < 1) return;
    for (int i = 0; i < 8; i++) {
        int diag = i % 2 == 1;
        float an = ang + (i * PX_TAU) / 8, len = diag ? L * 0.42f : L, ca = cosf(an), sa = sinf(an);
        for (float d = 0; d <= len; d += 0.5f) {
            float u = d / len;
            px_col c = diag ? (u < 0.5f ? K[5] : K[4]) : u < 0.3f ? PX_WHITE : u < 0.65f ? C[5] : C[4];
            pp_dot(ca * d, sa * d, c, u < 0.7f ? 1 : 1 - (u - 0.7f) / 0.35f);
        }
    }
    pp_glow(0, 0, 4 + L * 1.2f, C[4], 0.3f);
    pp_glow(0, 0, 2 + L * 0.3f, PX_WHITE, 0.25f);
}

typedef struct { px_col a, b; } two_t;
static px_col shell_dot_colour(float q, void *ctx) { const two_t *c = ctx; return q < 0.3f ? c->a : c->b; }

static void draw(float t_arg) {
    (void)t_arg;
    const double t = t_;
    // the back layer: the smoke and the back sparks
    px_ps_draw(&PS, 1);
    if (t < RISE) {
        // the shell: a hot dot with a short tail
        float u = (float)(t / RISE), y = (float)(Y0 * (1 - px_ease_out_cubic(u)));
        two_t cols = {K[5], K[3]};
        pp_line_fn(0, y, 0, y + 3 + 6 * (1 - u), shell_dot_colour, &cols);
        pp_px(0, y, PX_WHITE);
        pp_glow(0, y, 7, K[4], 0.5f);
    }
    for (int si = 0; si < nstars; si++) {
        const star_t *s = &stars[si];
        float k = s->age / s->life;
        // the trail: a 1 px line from the head back along where it has been, cooling and dithering out; the part laid
        // while the star burned gold stays gold
        for (int j = s->npts - 1; j > 0; j--) {
            float u = (float)((t - s->pts[j].t) / TRAIL);
            if (u >= 1) break;
            const px_col *ramp = s->age - (t - s->pts[j].t) < TURN ? s->first : s->ramp;
            px_col c = u < 0.3f ? ramp[5] : u < 0.6f ? ramp[4] : ramp[3];
            pp_line_alpha(s->pts[j].x, s->pts[j].y, s->pts[j - 1].x, s->pts[j - 1].y, c, powf(1 - u, 0.8f) * (1.3f - k * 0.6f));
        }
        // the head: white-hot, then its colour; late on it flickers before it crackles out
        if (k > 0.72f && sinf((float)t * 60 + s->seed) < -0.2f) continue;
        const px_col *ramp = s->age < TURN ? s->first : s->ramp;
        px_col head = s->age < 0.04f ? PX_WHITE : k < 0.55f ? ramp[s->age < TURN ? 5 : 6] : ramp[5];
        pp_px(s->x, s->y, head);
        if (s->big && k < 0.6f && s->age > 0.06f) {
            static const int DX[4] = {1, -1, 0, 0}, DY[4] = {0, 0, 1, -1};
            for (int i = 0; i < 4; i++) pp_px(s->x + DX[i], s->y + DY[i], ramp[5]);
        }
        pp_glow(s->x, s->y, s->big ? 7 : 5, ramp[4], (s->big ? 0.7f : 0.5f) * (1 - k * 0.6f) * fminf(1, s->age / 0.2f));
    }
    for (int i = 0; i < npops; i++) {
        const pop_t *q = &pops[i];
        float u = (float)((t - q->t0) / q->life);
        if (u < 0 || u > 1) continue;
        // mix(c, C3, 0.5)
        pp_sparkle(q->x, q->y, 2.6f * sinf((float)M_PI * u), q->c, px_mix(q->c, C[3], 0.5f), 0.5f);
    }
    // the burst: a flare and a white heart, the sky lit up behind it
    double b = t - RISE;
    if (b >= 0 && b < 0.28) {
        float u = (float)(b / 0.28), L = 32 * powf(1 - u, 1.3f);
        flare_rays(L, u * 0.6f);
        if (b < 0.07) pp_circle_c(0, 0, 2.6f - (float)b * 20, PX_WHITE);
    }
    px_ps_draw(&PS, 0);
    px_lights_draw(&lights);
}

const px_effect_t px_fx_firework_burst = {
    .name = "firework burst", .kind = "explosion", .w = 240, .h = 248, .ox = 120, .oy = 100, .duration = DUR,
    .loop = 0, .bg = PX_BG_SKY, .draw = draw, .start = start, .step = step,
};
