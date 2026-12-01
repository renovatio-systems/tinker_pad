// Fire ring: a white flash at the feet, then flames race outward along the floor in a ring, flaring as the front passes
// and burning down behind it over a smouldering scorch.
// Ported from pixelfx/fx/fire/fire-ring.js (Patch, MIT; the flame-puff, smoke, spark and floor-ring recipes are
// adapted from Sprite Fusion's open-source explosion and fire, MIT, Copyright (c) 2026 Hugo Duprez).
// (The original also draws a stand-in character at the middle; this port leaves it out.)
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "px_core.h"
#include "px_fire.h"
#include "px_sim.h"
#include "pixelfx.h"

#define DUR 3.9f
#define SEED 6
#define REACH 92.0f
#define SY 0.2f
#define CHARGE 0.32
#define SPREAD 0.75
#define S_ (SEED * 7)
#define HOT px_fire_hot
#define MAX_SITES 400

static const px_col SOOT = PX_HEX(0x0d0a12), SOOT2 = PX_HEX(0x17121d);
// the dying flames: deep orange and red, no white heart
static const px_layer EMBER_LAYERS[3] = {{1, 1, 7}, {0.7f, 0.8f, 6}, {0.4f, 0.55f, 5}};

typedef struct { float x, y; int back; float t0, life, h, w; int n; } site_t;
static site_t sites[MAX_SITES];
static int nsites;
#define PS px_ps_shared
static px_lights lights;
static double t_;
static int burst;
static px_col GLOW_, SPARKS_[4];

static float front(float t) { return REACH * px_ease_out_cubic(px_clamp01((t - CHARGE) / SPREAD)); }
static float reached_at(float d) { return CHARGE + SPREAD * (1 - cbrtf(1 - fminf(1, d / REACH))); }

static void start(void) {
    GLOW_ = px_mix(px_mix(HOT[3], HOT[4], 0.5f), PX_WHITE, 0.25f);
    SPARKS_[0] = HOT[1]; SPARKS_[1] = HOT[2]; SPARKS_[2] = HOT[4]; SPARKS_[3] = HOT[5];
    px_ps_init(&PS, SEED, 0, SPARKS_);
    px_rng *R = &PS.R;
    memset(&lights, 0, sizeof lights);
    nsites = 0;
    // the flames: rings of tongues on the floor, each lit as the front reaches it, flaring then burning down
    for (float r = 10; r <= REACH; r += 9) {
        float per = PX_TAU * sqrtf((r * r + px_sq(r * SY)) / 2);
        int n = (int)px_round(per / 8.5f);
        if (n < 5) n = 5;
        for (int k = 0; k < n; k++) {
            float a = ((k + px_range(R, 0.15f, 0.85f)) / n) * PX_TAU, rr = r + px_range(R, -3, 3), q = fminf(1, rr / REACH);
            if (nsites >= MAX_SITES) break;
            site_t *s = &sites[nsites++];
            // near the middle they flash and go out as the front passes; the rim, where it stops, burns on and down
            s->x = cosf(a) * rr;
            s->y = sinf(a) * rr * SY;
            s->back = sinf(a) < 0;
            s->t0 = reached_at(rr) + px_range(R, 0, 0.04f);
            s->life = (0.3f + 1.0f * q * q) * px_range(R, 0.85f, 1.2f);
            s->h = px_range(R, 9, 15) * (0.6f + 0.55f * q);
            s->w = px_range(R, 1.8f, 2.7f) * (0.75f + 0.3f * q);
            s->n = px_int(R, 0, 100000);
        }
    }
    for (int i = 1; i < nsites; i++) { // sorted by y, a stable sort
        site_t v = sites[i];
        int j = i - 1;
        while (j >= 0 && sites[j].y > v.y) { sites[j + 1] = sites[j]; j--; }
        sites[j + 1] = v;
    }
    t_ = 0;
    burst = 0;
}

static void flames(int back) {
    px_N NZ = {0, t_, 1};
    for (int i = 0; i < nsites; i++) {
        const site_t *s = &sites[i];
        if ((s->back != 0) != (back != 0)) continue;
        float age = t_ - s->t0;
        if (age < 0 || age > s->life) continue;
        float u = age / s->life, rise = px_ease_out_back(px_clamp01(age / 0.08f), 2), fade = 1 - powf(fmaxf(0, (u - 0.1f) / 0.9f), 1.3f);
        float h = s->h * rise * fade * (0.85f + 0.15f * px_noise(t_ * 3.3f, s->n)) * (1 + 0.5f * fmaxf(0, px_noise(t_ * 2.6f, s->n + 70) - 0.55f));
        if (h < 1) continue;
        // fresh flames white-hot, then cooling as they burn down; the far ones a step dimmer
        const px_layer *L = u < 0.3f ? (back ? PX_BACK_LAYERS : PX_LAYERS) : u < 0.65f ? PX_BACK_LAYERS : EMBER_LAYERS;
        int nl = u < 0.3f ? 4 : u < 0.65f ? 4 : 3;
        px_flame_tongue(s->x, s->y, h, s->w * (0.6f + 0.4f * fade), px_N_at(&NZ, 2.2f, s->n + 40, 0) * 1.5f - s->x * 0.02f, &NZ, s->n, HOT, L, nl, 0.5f, 1.1f);
    }
}

// the scorch: a translucent stain of soot where the fire has crossed, sparse embers cooling in it
static void scorch(void) {
    float fr = front(t_), end = 1 - px_smooth(DUR - 1.2f, DUR - 0.15f, t_);
    if (fr < 1 || end <= 0) return;
    for (int y = (int)floorf(-fr * SY); y <= (int)ceilf(fr * SY); y++)
        for (int x = (int)floorf(-fr); x <= (int)ceilf(fr); x++) {
            float d = hypotf(x + 0.5f, (y + 0.5f) / SY);
            if (d > fr) continue;
            float since = t_ - reached_at(d), h = px_rand3(x, y, S_), hot = 1 - since / (1.2f + h * 0.9f);
            if (hot > 0 && h < 0.03f + 0.06f * hot) {
                pp_px((float)x, (float)y, hot > 0.7f ? HOT[3] : hot > 0.45f ? HOT[4] : hot > 0.2f ? HOT[5] : HOT[6]);
                pp_light((float)x, (float)y, HOT[4], 0.3f * hot);
                continue;
            }
            pp_blend((float)x, (float)y, h < 0.5f ? SOOT : SOOT2, fminf(1, since * 3) * (0.55f - (d / REACH) * 0.25f) * end);
        }
}

static void ring(int back) {
    double k = (t_ - CHARGE) / (SPREAD + 0.1);
    if (k < 0 || k >= 1) return;
    px_col ramp[4] = {HOT[6], HOT[4], HOT[2], HOT[1]};
    px_band(0, 0, front(t_) + 1.5f, SY, fmaxf(1.5f, 6 * (1 - (float)k)), k < 0.75 ? 1 : (float)((1 - k) / 0.25), ramp, back ? 1 : 2, k < 0.12);
}

static void step(double dt) {
    px_rng *R = &PS.R;
    t_ += dt;
    const double t = t_;
    // the charge: streaks of fire spiral in to the feet, heat building there
    if (t < CHARGE - 0.05f && px_chance(R, 0.9f * dt * 60)) {
        float a = px_range(R, 0, PX_TAU), d = px_range(R, 26, 54), T = px_range(R, 0.18f, 0.26f), v = (d * 3) / (expf(3 * T) - 1);
        float x = cosf(a) * d, y = fminf(-2, -6 + sinf(a) * d * 0.45f), l = hypotf(x, y + 4);
        if (l == 0) l = 1;
        px_col c = px_chance(R, 0.5f) ? HOT[2] : HOT[3];
        px_ps_spawn(&PS, PK_STREAK, x, y, (-x / l) * v, ((-4 - y) / l) * v, T, c, 1, 0, 0);
    }
    if (t < CHARGE && px_chance(R, 0.5f * dt * 60 * (t / CHARGE))) {
        float x = px_range(R, -4, 4), vx = px_range(R, -8, 8), vy = -px_range(R, 20, 40), life = px_range(R, 0.12f, 0.24f), size = px_range(R, 1, 2.2f);
        px_ps_spawn(&PS, PK_FIRE, x, -1, vx, vy, life, 0, size, 0, 0);
    }
    if (!burst && t >= CHARGE) {
        burst = 1;
        px_lights_add(&lights, 0, -18, 64, PX_RGB(255, 176, 96), 0.85f, 0.5f);
        px_lights_add(&lights, 0, -6, 30, PX_WHITE, 0.8f, 0.08f);
        for (int i = 0; i < 40; i++) {
            float a = px_range(R, 0, PX_TAU), sp = px_range(R, 80, 220);
            float vy = sinf(a) * sp * 0.4f - px_range(R, 40, 120), life = px_range(R, 0.2f, 0.5f);
            px_ps_spawn(&PS, PK_SPARK, cosf(a) * 3, -2, cosf(a) * sp, vy, life, PX_WHITE, 1, 0, 0);
        }
    }
    // fire shed off the burning ring: puffs that rise and some cool into smoke, and embers
    if (t > CHARGE && t < CHARGE + SPREAD + 1.2f)
        for (int i = 0; i < 3; i++) {
            if (!px_chance(R, 0.75f * dt * 60)) continue;
            const site_t *s = &sites[(int)floorf(px_next(R) * nsites)];
            float age = t - s->t0;
            if (age < 0 || age > s->life * 0.7f) continue;
            float x = s->x + px_range(R, -1, 1), vx = px_range(R, -5, 5), vy = -px_range(R, 20, 40), life = px_range(R, 0.2f, 0.4f), size = px_range(R, 1.2f, 2.4f);
            int flag = px_chance(R, 0.5f) ? (PF_SMOKES | (s->back ? PF_BACK : 0)) : (s->back ? PF_BACK : 0);
            px_ps_spawn(&PS, PK_FIRE, x, s->y - s->h * 0.6f, vx, vy, life, 0, size, 0, flag);
            if (px_chance(R, 0.12f)) {
                float evx = px_range(R, -15, 15), evy = -px_range(R, 30, 70), el = px_range(R, 0.6f, 1.3f);
                px_ps_spawn(&PS, PK_EMBER, s->x, s->y - s->h * 0.5f, evx, evy, el, HOT[3], 1, 0, s->back ? PF_BACK : 0);
            }
        }
    px_ps_update(&PS, dt);
    px_lights_update(&lights, dt);
}

static void draw(float t_arg) {
    (void)t_arg;
    const double t = t_; // double, like the original: some of the tests below land exactly on a boundary
    // ---- the back layer
    scorch();
    ring(1);
    flames(1);
    px_sim_draw(&PS, HOT, 0);
    // light on the floor running with the front
    {
        float fr = front(t), k = t < CHARGE ? 0 : 1 - px_smooth(CHARGE + SPREAD, CHARGE + SPREAD + 1.4f, t);
        if (k > 0) for (int i = 0; i < 16; i++) pp_glow(cosf((i / 16.0f) * PX_TAU) * fr, sinf((i / 16.0f) * PX_TAU) * fr * SY - 3, 16, GLOW_, 0.2f * k);
    }
    // ---- the front layer
    ring(0);
    flames(0);
    px_sim_draw(&PS, HOT, 1);
    // the charge glowing at the feet, then the white flash as it goes
    if (t < CHARGE) pp_glow(0, -3, 8 + 22 * (t / CHARGE), GLOW_, 0.6f * (t / CHARGE));
    if (t >= CHARGE && t < CHARGE + 0.1) {
        float k = (float)(1 - (t - CHARGE) / 0.1);
        pp_ellipse_c(0, -1, 14 * (0.6f + 0.4f * k), 4, HOT[2]);
        pp_ellipse_c(0, -1, 9 * (0.6f + 0.4f * k), 2.6f, k > 0.5f ? PX_WHITE : HOT[1]);
    }
    float k = px_smooth((float)(CHARGE - 0.05), (float)CHARGE, (float)t) * (1 - px_smooth((float)(CHARGE + SPREAD * 0.5), (float)(CHARGE + SPREAD + 1.2), (float)t));
    if (k > 0) pp_glow(0, -6, 92, GLOW_, 0.3f * k);
    px_lights_draw(&lights);
}

const px_effect_t px_fx_fire_ring = {
    .name = "fire ring", .kind = "fire", .w = 224, .h = 128, .ox = 112, .oy = 92, .duration = DUR, .loop = 0, .bg = PX_BG_GROUND,
    .draw = draw, .start = start, .step = step,
};
