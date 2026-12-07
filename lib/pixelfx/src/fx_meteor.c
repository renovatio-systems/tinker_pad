// Meteor: a burning rock streaks in from the upper left in a comet of fire and smashes into the floor: a white flash, a
// fireball, rocks and brands thrown, a glowing crater that cools.
// Ported from pixelfx/fx/fire/meteor.js (Patch, MIT; the impact's particle recipe is adapted from Sprite Fusion's
// open-source explosion, MIT, Copyright (c) 2026 Hugo Duprez).
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "px_core.h"
#include "px_fire.h"
#include "px_sim.h"
#include "pixelfx.h"

#define DUR 5.0f
#define SEED 9
#define S_ (SEED * 11)
#define HIT 0.62
#define HOT px_fire_hot

static const float FROM[2] = {-112, -142};
static const px_col SOOT = PX_HEX(0x0d0a12), SOOT2 = PX_HEX(0x17121d), OUTLINE = PX_HEX(0x1a1422);
static const px_col RK[4] = {PX_HEX(0x120e16), PX_HEX(0x2a2230), PX_HEX(0x463a4a), PX_HEX(0x6a5a66)};

typedef struct { px_col light, body, shade, dust; } stone_t;
static stone_t st;
#define PS px_ps_shared
static px_bits bits;
static px_lights lights;
static px_blazes blazes;
static double t_;
static int hit;
static float last_x, last_y, ux, uy;
static px_col GLOW_, SPARKS_[4];

static void on_land(float x, float y) {
    px_rng *R = &PS.R;
    float life = px_range(R, 0.9f, 1.6f), power = px_range(R, 0.5f, 0.85f);
    px_blazes_add(&blazes, x, y - 0.25f, life, power);
}

// the flight: speeding up a touch as it falls
static void pos(double tt, float *x, float *y) {
    double c = tt / HIT;
    c = c < 0 ? 0 : c > 1 ? 1 : c;
    double k = c * c * 0.35 + c * 0.65;
    *x = (float)(FROM[0] * (1 - k));
    *y = (float)(FROM[1] * (1 - k));
}

static void start(void) {
    GLOW_ = px_mix(px_mix(HOT[3], HOT[4], 0.5f), PX_WHITE, 0.25f);
    SPARKS_[0] = HOT[1]; SPARKS_[1] = HOT[2]; SPARKS_[2] = HOT[4]; SPARKS_[3] = HOT[5];
    px_col c = PX_HEX(0x4a3f69);
    st.light = px_mix(px_scale(c, 1.35f), PX_WHITE, 0.08f);
    st.body = c;
    st.shade = px_scale(c, 0.64f);
    st.dust = px_mix(px_scale(c, 1.2f), PX_RGB(150, 140, 150), 0.3f);
    px_ps_init(&PS, SEED, 0, SPARKS_);
    PS.on_land = on_land;
    px_bits_init(&bits, 0);
    memset(&lights, 0, sizeof lights);
    memset(&blazes, 0, sizeof blazes);
    blazes.ps = &px_ps_shared;
    float len = hypotf(FROM[0], FROM[1]);
    ux = -FROM[0] / len;
    uy = -FROM[1] / len;
    t_ = 0;
    hit = 0;
    pos(0, &last_x, &last_y);
}

// the meteor: a lumpy rock, white-hot on its leading face, cracks glowing over the dark back, an outline
typedef struct { float x, y, R0, cool, alpha; } meteor_c;
static px_col meteor_fn(float px, float py, pp_out *out, void *vc) {
    const meteor_c *m = vc;
    out->a = m->alpha;
    float dx = px - m->x, dy = py - m->y, d = hypotf(dx, dy), a = atan2f(dy, dx);
    float rr = m->R0 * (1 + 0.18f * px_noise(a * 2.2f + 3, S_) + 0.1f * px_noise(a * 5, S_ + 1));
    if (d > rr + 1) return 0;
    if (d > rr) return OUTLINE;
    float face = (dx * ux + dy * uy) / fmaxf(1, d), heat = (1 - m->cool) * (face * 0.6f + 0.5f - (d / rr) * 0.25f);
    if (heat > 0.62f) return heat > 0.85f ? HOT[0] : heat > 0.74f ? HOT[1] : HOT[2];
    if (heat > 0.42f) return HOT[4];
    float h = px_rand3((int)floorf(px - m->x), (int)floorf(py - m->y), S_ + 3);
    if (h < 0.22f * (1 - m->cool * 0.7f)) return (1 - m->cool) > 0.5f ? HOT[4] : HOT[6];
    return dx * -0.6f + dy * -0.8f > 0 ? RK[2] : d / rr > 0.6f ? RK[0] : RK[1];
}
static void meteor(float x, float y, float R0, float cool, float alpha) {
    meteor_c m = {x, y, R0, cool, alpha};
    pp_shade(x - R0 - 2, y - R0 - 2, x + R0 + 2, y + R0 + 2, meteor_fn, &m);
}

// the crater: hot rock pooled in the dent cooling to soot, a lip of broken floor
static void crater(void) {
    const double t = t_;
    if (t < HIT) return;
    float a = (float)(t - HIT), end = 1 - px_smooth(DUR - 1, DUR - 0.15f, (float)t), rx = 36 * fminf(1, a / 0.08f), ry = 6;
    for (int y = -1; y <= 3; y++)
        for (int x = (int)floorf(-rx); x <= (int)ceilf(rx); x++) {
            float dx = (x + 0.5f) / rx, dy = (y + 0.5f) / ry, d = sqrtf(dx * dx + dy * dy);
            if (d > 1) continue;
            float k = px_rand2(x * 31 + y, S_ + 5), T = powf(px_clamp01(1 - a / 2.6f), 1.3f) * (1.25f - d) - k * 0.35f;
            if (T > 0.06f) {
                int ci = (int)floorf((1 - fminf(1, T)) * 8);
                if (ci > 8) ci = 8;
                px_col c = HOT[ci];
                pp_dot((float)x, (float)y, c, end);
                if ((x & 3) == 0) pp_glow(x + 0.5f, (float)y, 7, c, 0.2f * T * end);
            } else pp_dot((float)x, (float)y, d < 0.55f ? SOOT : SOOT2, (d < 0.95f - k * 0.3f ? 1 : 1 - d) * end);
        }
    // the lip: broken floor heaped round the edge, lit by the glow inside
    for (int x = -40; x <= 40; x++) {
        float e = fabsf((float)x) / 40, hh = e < 0.7f ? 0 : px_round(2.4f * sinf(((e - 0.7f) / 0.3f) * PX_PI) * (0.6f + 0.4f * px_rand2(x, S_ + 7)));
        for (int j = 0; j < (int)hh; j++) pp_dot((float)x, (float)(-1 - j), j == (int)hh - 1 ? px_mix(st.light, HOT[4], 0.5f * px_clamp01(1 - a / 2)) : st.shade, end);
        if (hh) pp_dot((float)x, 0, OUTLINE, end);
    }
}

static px_col rock_fn(float x, float y, pp_out *out, void *vc) {
    const px_bit *b = vc;
    float r = 0.6f + b->s * 0.75f, fade = fminf(1, b->life / 0.5f), lx = cosf(b->a) * r * 0.4f, ly = sinf(b->a) * r * 0.4f;
    float dx = x - b->x, dy = y - b->y, d = hypotf(dx * 1.15f, dy);
    if (d > r + 0.9f) return 0;
    float lit = dx * lx + dy * ly;
    out->c = d > r ? OUTLINE : lit < -0.4f ? st.light : lit > 0.6f ? st.shade : st.body;
    out->a = fade;
    return 0;
}
static void rock(const px_bit *b) {
    float r = 0.6f + b->s * 0.75f;
    pp_shade(b->x - r - 1, b->y - r - 1, b->x + r + 1, b->y + r + 1, rock_fn, (void *)b);
}

static void step(double dt) {
    px_rng *R = &PS.R;
    t_ += dt;
    const double t = t_;
    if (t < HIT) {
        // the flight: a comet of fire shed behind, smoke, sparks, embers
        float x, y;
        pos(t, &x, &y);
        float vx = (float)((x - last_x) / dt), vy = (float)((y - last_y) / dt);
        last_x = x; last_y = y;
        for (int i = 0; i < 3; i++) {
            if (!px_chance(R, (float)(0.8 * dt * 60))) continue;
            float fx = x - ux * px_range(R, 2, 8) + px_range(R, -3, 3), fy = y - uy * px_range(R, 2, 8) + px_range(R, -3, 3);
            float fvx = vx * 0.15f + px_range(R, -20, 20), fvy = vy * 0.15f + px_range(R, -30, 10), life = px_range(R, 0.3f, 0.6f), size = px_range(R, 3, 6);
            int flag = px_chance(R, 0.65f) ? (PF_SMOKES | PF_BIG) : 0;
            px_ps_spawn(&PS, PK_FIRE, fx, fy, fvx, fvy, life, 0, size, 0, flag);
        }
        if (px_chance(R, (float)(0.6 * dt * 60))) {
            float svx = vx * 0.35f + px_range(R, -80, 80), svy = vy * 0.35f + px_range(R, -80, 40), life = px_range(R, 0.2f, 0.5f);
            px_ps_spawn(&PS, PK_SPARK, x, y, svx, svy, life, PX_WHITE, 1, 0, 0);
        }
        if (px_chance(R, (float)(0.3 * dt * 60))) {
            float evx = vx * 0.1f + px_range(R, -30, 30), evy = vy * 0.1f + px_range(R, -40, 0), life = px_range(R, 0.8f, 1.6f);
            float size = px_chance(R, 0.2f) ? 2 : 1;
            px_ps_spawn(&PS, PK_EMBER, x, y, evx, evy, life, HOT[3], size, 0, 0);
        }
    } else if (!hit) {
        hit = 1;
        // the impact: flash, fireball thrown up and forward with the rock's momentum, a column, smoke, sparks
        px_lights_add(&lights, 0, -40, 100, PX_RGB(255, 176, 96), 0.95f, 0.9f);
        px_lights_add(&lights, 0, -20, 46, PX_WHITE, 0.9f, 0.12f);
        for (int i = 0; i < 34; i++) {
            float a = -PX_PI / 2 + px_range(R, -1.3f, 1.3f) + 0.25f, sp = px_range(R, 50, 210);
            float x = px_range(R, -6, 6), y = -px_range(R, 2, 10), life = px_range(R, 0.5f, 1.1f), size = px_range(R, 5, 9);
            int flag = px_chance(R, 0.5f) ? (PF_SMOKES | PF_BIG) : 0;
            px_ps_spawn(&PS, PK_FIRE, x, y, cosf(a) * sp, sinf(a) * sp * 0.75f - 30, life, 0, size, 0, flag);
        }
        for (int i = 0; i < 9; i++) {
            float x = px_range(R, -6, 6), vx = px_range(R, -14, 14), vy = -px_range(R, 130, 220), life = px_range(R, 0.8f, 1.2f), size = px_range(R, 6, 8.5f), delay = px_range(R, 0, 0.12f);
            px_ps_spawn(&PS, PK_FIRE, x, -6, vx, vy, life, 0, size, delay, PF_SMOKES | PF_BIG);
        }
        for (int i = 0; i < 20; i++) {
            float a = px_range(R, -PX_PI, 0), d = px_range(R, 4, 18);
            float y = -px_range(R, 6, 24), vx = cosf(a) * px_range(R, 10, 40), vy = -px_range(R, 30, 110), life = px_range(R, 1.8f, 2.8f), size = px_range(R, 8, 12), delay = px_range(R, 0.15f, 0.5f);
            px_ps_spawn(&PS, PK_SMOKE, cosf(a) * d, y, vx, vy, life, 0, size, delay, PF_BIG);
        }
        for (int i = 0; i < 16; i++) {
            float s = px_sign(R);
            float x = s * px_range(R, 4, 18), y = -px_range(R, 1, 5), vx = s * px_range(R, 60, 130) + 10, vy = -px_range(R, 2, 12), life = px_range(R, 1.2f, 2.0f), size = px_range(R, 5, 8), delay = px_range(R, 0, 0.06f);
            px_ps_spawn(&PS, PK_SMOKE, x, y, vx, vy, life, st.dust, size, delay, PF_BIG);
        }
        for (int i = 0; i < 90; i++) {
            float a = -PX_PI / 2 + px_range(R, -1.3f, 1.3f) + 0.15f, sp = px_range(R, 100, 300), life = px_range(R, 0.2f, 0.7f);
            px_ps_spawn(&PS, PK_SPARK, 0, -4, cosf(a) * sp, sinf(a) * sp, life, PX_WHITE, 1, 0, 0);
        }
        for (int i = 0; i < 36; i++) {
            float a = px_range(R, 0, PX_TAU), sp = px_range(R, 40, 150), life = px_range(R, 1.2f, 2.6f);
            px_ps_spawn(&PS, PK_EMBER, cosf(a) * 8, -8 + sinf(a) * 6, cosf(a) * sp, sinf(a) * sp - 70, life, HOT[3], 1, 0, 0);
        }
        for (int i = 0; i < 10; i++) {
            float a = -PX_PI / 2 + px_range(R, -1, 1.05f), sp = px_range(R, 130, 240), life = px_range(R, 0.7f, 1.3f);
            px_ps_spawn(&PS, PK_BRAND, 0, -6, cosf(a) * sp, sinf(a) * sp, life, PX_WHITE, 1, 0, 0);
        }
        for (int i = 0; i < 28; i++) {
            float x = px_range(R, -8, 8), vx = px_range(R, -80, 110), vy = -px_range(R, 140, 340), life = px_range(R, 1.8f, 2.8f), a = px_range(R, 0, PX_TAU), va = px_range(R, -16, 16);
            float s = (float)px_int(R, 1, 3);
            px_bits_add(&bits, x, -3, vx, vy, 1, 0.4f, 0.3f, life, a, va, s);
        }
        for (int i = 0; i < 80; i++) {
            float u = px_range(R, -1, 1), a = -PX_PI / 2 + u * 0.7f + 0.15f, sp = px_range(R, 90, 270) * (1 - 0.4f * fabsf(u));
            float life = px_range(R, 1.2f, 2.2f);
            px_col cols[4] = {st.light, st.body, st.body, st.shade};
            px_col c = cols[(int)floorf(px_next(R) * 4)];
            float size = px_chance(R, 0.45f) ? 2 : 1;
            px_ps_spawn(&PS, PK_GRIT, u * 6, -1, cosf(a) * sp, sinf(a) * sp, life, c, size, 0, 0);
        }
    }
    px_bits_update(&bits, (float)dt);
    for (int i = 0; i < bits.n; i++) {
        px_bit *b = &bits.list[i];
        if (b->rest && !b->dusted) {
            b->dusted = 1;
            for (int j = 0; j < 3; j++) {
                float x = b->x + px_range(R, -1.5f, 1.5f), vx = px_sign(R) * px_range(R, 8, 35), vy = -px_range(R, 2, 18), life = px_range(R, 0.3f, 0.6f), size = px_range(R, 1.3f, 2.6f);
                px_ps_spawn(&PS, PK_DUST, x, -0.5f, vx, vy, life, st.dust, size, 0, 0);
            }
        }
    }
    px_blazes_update(&blazes, (float)dt);
    px_ps_update(&PS, (float)dt);
    px_lights_update(&lights, (float)dt);
}

static void draw(float t_arg) {
    (void)t_arg;
    const double t = t_; // double, like the original: some of the tests below land exactly on a boundary
    px_col ramp[4] = {st.body, st.light, HOT[4], HOT[1]};
    double k = (t - HIT) / 0.5;
    // ---- back
    crater();
    px_sim_draw(&PS, HOT, 0);
    px_blazes_draw_back(&blazes);
    if (k > 0 && k < 1) px_band(0, 0.5f, 110 * px_ease_out_cubic((float)k), 0.16f, fmaxf(1, 5 * (1 - (float)k)), 1.15f - (float)k, ramp, 1, 0);
    // ---- front
    if (k > 0 && k < 1) px_band(0, 0.5f, 110 * px_ease_out_cubic((float)k), 0.16f, fmaxf(1, 5 * (1 - (float)k)), 1.15f - (float)k, ramp, 2, k < 0.12);
    for (int i = 0; i < bits.n; i++) rock(&bits.list[i]);
    if (t < HIT) {
        // the comet: tongues of flame streaming back off the rock, the rock, its light; the floor lights up below
        float x, y;
        pos(t, &x, &y);
        px_N NZ = {0, (float)t, 1};
        float tt = (float)(t / HIT);
        px_floor_light(0, 0.5f, 30 + 40 * tt, 7, GLOW_, 0.5f * px_sq(tt));
        static const float BL[4][3] = {{36, 7, 0}, {26, 7.5f, -2.5f}, {26, 7.5f, 2.5f}, {16, 8, 0}};
        for (int i = 0; i < 4; i++) {
            int n = (S_ + i) * 13;
            float L = BL[i][0], w = BL[i][1], off = BL[i][2];
            px_flame_blade(x - uy * off, y + ux * off, -ux, -uy, L * (0.85f + 0.25f * px_N_at(&NZ, 5, n, 0)), w, px_N_at(&NZ, 3, n + 3, 0) * 3, &NZ, n, HOT, PX_LAYERS, 4, 0.5f, 1.6f);
        }
        meteor(x, y, 6.5f, 0, 1);
        pp_glow(x, y, 46, GLOW_, 0.55f);
        pp_glow(x, y, 12, HOT[1], 0.4f);
    } else {
        // the core of the meteor sits half-buried in the crater, cooling
        float a = (float)(t - HIT), cool = px_clamp01(a / 2.8f), end = 1 - px_smooth(DUR - 1.1f, DUR - 0.2f, (float)t);
        if (end > 0) {
            meteor(0, 0, 5.5f, cool, end);
            pp_glow(0, -2, 22, GLOW_, 0.4f * (1 - cool) * end);
        }
    }
    px_sim_draw(&PS, HOT, 1);
    // the hero frame: a white-hot flash and a flare of rays
    double f = (t - HIT) / 0.08;
    if (f > 0 && f < 1) {
        float ff = (float)f;
        pp_circle(0, -6, 11 * (1 - ff * 0.3f) + 1.5f, HOT[3]);
        pp_circle(0, -6, 11 * (1 - ff * 0.3f), f < 0.5 ? HOT[1] : HOT[2]);
        pp_circle(0, -6, 7 * (1 - ff * 0.3f), f < 0.5 ? PX_WHITE : HOT[1]);
    }
    double fr = (t - HIT) / 0.24;
    if (fr > 0 && fr < 1) {
        px_col fl[4] = {HOT[6], HOT[4], HOT[2], HOT[1]};
        px_flare(0, -6, 44 * powf(1 - (float)fr, 1.4f), 1 - (float)fr, fl, 4);
    }
    px_lights_draw(&lights);
}

const px_effect_t px_fx_meteor = {
    .name = "meteor", .kind = "fire", .w = 244, .h = 210, .ox = 133, .oy = 190, // the original canvas is 272 x 232; this is the part of it that is ever drawn on .duration = DUR, .loop = 0, .bg = PX_BG_GROUND,
    .draw = draw, .start = start, .step = step,
};
