// Flame pillar: the floor cracks and glows, a column of fire erupts white-hot and roars, spewing embers and shedding
// flame, then collapses into rolling smoke.
// Ported from pixelfx/fx/fire/flame-pillar.js (Patch, MIT; the recipes are adapted from Sprite Fusion's open-source
// explosion and holy light, MIT, Copyright (c) 2026 Hugo Duprez).
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "px_core.h"
#include "px_fire.h"
#include "px_sim.h"
#include "pixelfx.h"

#define DUR 5.0f
#define SEED 5
#define S_ (SEED * 13)
#define HMAX 140.0f
#define ERUPT 0.55
#define RISE 0.12
#define FALL 1.95
#define GONE 2.45
#define HOT px_fire_hot

static const px_col SOOT = PX_HEX(0x0d0a12), OUTLINE = PX_HEX(0x1a1422);

typedef struct { px_col light, body, shade, dust; } stone_t;
static stone_t st;

typedef struct { float pts[24][2]; int n; float t0, grow; int w; } crack_t;
static crack_t cracks[18];
static int ncracks;
typedef struct { float o, w, f; } strand_t;
static strand_t strands[7];

#define PS px_ps_shared
static px_bits bits;
static px_lights lights;
static double t_;
static int erupted, fell;
static px_col GLOW_, SPARKS_[4];

static int crack_new(float x, float y, float a, float len, float t0, int w) {
    px_rng *R = &PS.R;
    crack_t *c = &cracks[ncracks];
    c->n = 0;
    c->pts[c->n][0] = x; c->pts[c->n][1] = y; c->n++;
    for (float d = 0; d < len; d += 2) {
        a += px_range(R, -0.55f, 0.55f);
        x += cosf(a) * 2;
        y += sinf(a) * 0.76f;
        if (c->n < 24) { c->pts[c->n][0] = x; c->pts[c->n][1] = y; c->n++; }
    }
    c->t0 = t0; c->grow = px_range(R, 0.22f, 0.36f); c->w = w;
    return ncracks++;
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
    px_bits_init(&bits, 0);
    memset(&lights, 0, sizeof lights);
    px_rng *R = &PS.R;
    // the cracks: jagged lines racing out from the middle across the floor (squashed for perspective), with branches
    ncracks = 0;
    for (int i = 0; i < 9; i++) {
        float a = (i / 9.0f) * PX_TAU + px_range(R, -0.25f, 0.25f);
        float x = px_range(R, -1, 1), y = px_range(R, -0.3f, 0.3f), len = px_range(R, 20, 40), t0 = px_range(R, 0, 0.16f);
        int id = crack_new(x, y, a, len, t0, 1);
        int npts = cracks[id].n;
        int j = 3 + px_int(R, 0, npts - 6);
        if (npts > 8) {
            float sg = px_sign(R), da = px_range(R, 0.5f, 1), l2 = px_range(R, 6, 14), t2 = 0.18f + px_range(R, 0, 0.15f);
            if (j < 0) j = 0;
            crack_new(cracks[id].pts[j][0], cracks[id].pts[j][1], a + sg * da, l2, t2, 0);
        }
    }
    // strands of hotter flame running up the column
    for (int i = 0; i < 7; i++) {
        strands[i].o = (px_rand3(i, S_, 1) - 0.5f) * 1.4f;
        strands[i].w = 0.05f + px_rand3(i, S_, 2) * 0.06f;
        strands[i].f = 1 + px_rand3(i, S_, 3) * 2;
    }
    t_ = 0;
    erupted = fell = 0;
}

static float height_at(float tt) {
    return tt < ERUPT ? 0 : tt < ERUPT + RISE ? HMAX * px_ease_out_cubic((tt - ERUPT) / RISE) : tt < FALL ? HMAX * (1 + 0.05f * px_noise(tt * 3, S_)) : HMAX * (1 - px_ease_in_quad(px_clamp01((tt - FALL) / (GONE - FALL))));
}
static float width_at(float tt) {
    return tt < ERUPT ? 0 : tt < FALL ? 12 * (1 + 0.45f * expf(-(tt - ERUPT) * 7)) * (0.94f + 0.06f * px_noise(tt * 9, S_ + 1))
                                      : 12 * (1 - px_smooth(FALL, GONE, tt)) + 1.5f * (1 - px_smooth(GONE - 0.1f, GONE, tt));
}
static float heat_at(float tt) { return px_smooth(0, ERUPT, tt) * 0.75f + 0.25f * px_smooth(ERUPT - 0.05f, ERUPT + 0.1f, tt) - px_smooth(GONE - 0.3f, DUR - 0.6f, tt) * 1.05f; }

static void column(void) {
    const float t = t_;
    float h = height_at(t), w0 = width_at(t);
    if (h < 1 || w0 < 0.3f) return;
    // a crown of tongues where the column breaks into the air, drawn first so the column flows up into them
    if (t < FALL + 0.25f) {
        float k = px_clamp01(w0 / 12);
        px_N NZ = {0, t, 1};
        for (int i = 0; i < 5; i++) {
            int n = (S_ + i) * 17;
            float dx = (i - 2) * w0 * 0.4f, th = (12 + 12 * (0.5f + 0.5f * px_noise(t * 3.3f + i, n))) * k * (i == 2 ? 1.2f : i % 4 == 0 ? 0.6f : 0.9f);
            px_flame_tongue(dx + px_noise(t * 2, n + 2) * 1.5f, -h + 12, th, 3.4f * k * (i % 4 == 0 ? 0.7f : 1), -dx * 0.3f + px_noise(t * 2.2f, n + 1) * 3, &NZ, n, HOT, PX_LAYERS, 4, 0.5f, 1.1f);
        }
    }
    const px_col lvlC[8] = {HOT[0], HOT[1], HOT[2], HOT[3], HOT[4], HOT[5], HOT[6], HOT[7]};
    for (int y = 0; y >= -(int)floorf(h); y--) {
        float v = -y / h, cx = px_noise(-y * 0.04f + t * 1.6f, S_ + 2) * 1.6f * v;
        // licks bulge out of the sides and run up them; a wider splash at the foot; the top thins into tongues
        float foot = 1 + 0.7f * px_sq(fmaxf(0, 1 - (-y) / 12.0f)), top = 1 - px_smooth(0.82f, 1, v) * 0.7f;
        float nl = fmaxf(0, px_noise(y * 0.2f + t * 8, S_ + 3)), nr = fmaxf(0, px_noise(y * 0.2f + t * 8, S_ + 4));
        float wl = w0 * foot * top * (1 + 0.65f * powf(nl, 1.5f)), wr = w0 * foot * top * (1 + 0.65f * powf(nr, 1.5f));
        int pulse = fmodf(-y * 0.032f + t * 3.6f, 1) < 0.09f ? 1 : 0;
        for (int x = (int)floorf(cx - wl * 1.15f); x <= (int)ceilf(cx + wr * 1.15f); x++) {
            float dx = x + 0.5f - cx, q = fabsf(dx) / (dx < 0 ? wl : wr);
            if (q > 1.15f) continue;
            int lvl = q < 0.12f ? 0 : q < 0.26f ? 1 : q < 0.42f ? 2 : q < 0.56f ? 3 : q < 0.7f ? 4 : q < 0.84f ? 5 : q < 0.96f ? 6 : 7;
            for (int si = 0; si < 7; si++)
                if (fabsf(dx / w0 - strands[si].o - 0.06f * sinf(t * strands[si].f * 3 + strands[si].o * 9)) < strands[si].w) lvl = lvl > 0 ? lvl - 1 : 0;
            lvl = lvl - pulse > 0 ? lvl - pulse : 0;
            if (lvl == 7 && px_rand3(x, y, (int)floorf(t * 20)) < 0.5f) continue;
            pp_px((float)x, (float)y, lvlC[lvl]);
        }
        if (y % 12 == 0) pp_glow(cx, (float)y, w0 * 2.4f + 8, GLOW_, 0.28f * px_clamp01(w0 / 12));
    }
    pp_glow(0, -h * 0.45f, 92, GLOW_, 0.3f * px_clamp01(w0 / 12));
}

static void cracks_draw(void) {
    const float t = t_;
    float k = heat_at(t);
    if (k <= -0.05f) return;
    for (int ci = 0; ci < ncracks; ci++) {
        const crack_t *c = &cracks[ci];
        int n = (int)floorf(c->n * px_clamp01((t - c->t0) / c->grow));
        for (int i = 1; i < n; i++) {
            float u = (float)i / c->n, hot = k * (1 - 0.45f * u);
            float x0 = c->pts[i - 1][0], y0 = c->pts[i - 1][1], x1 = c->pts[i][0], y1 = c->pts[i][1];
            if (hot < 0) {
                // cooled: soot that fades away
                float a = 1 + hot * 3;
                if (a > 0) pp_line_alpha(x0, y0, x1, y1, SOOT, a);
                continue;
            }
            px_col col = hot > 0.85f ? HOT[1] : hot > 0.65f ? HOT[2] : hot > 0.45f ? HOT[4] : hot > 0.25f ? HOT[5] : hot > 0.1f ? HOT[6] : HOT[7];
            // the crack: a hot seam with a darker glowing lip, wider near the middle
            if (c->w && i < c->n * 0.5f && hot > 0.2f) {
                pp_line(x0, y0 + 1, x1, y1 + 1, hot > 0.6f ? HOT[5] : HOT[6]);
                pp_line(x0, y0 - 1, x1, y1 - 1, HOT[7]);
            }
            pp_line(x0, y0, x1, y1, col);
            if (i % 2 == 0) pp_glow(x1, y1, 5 + 7 * hot, GLOW_, 0.3f * hot);
        }
    }
    // the floor glows from beneath while it's hot
    if (k > 0) px_floor_light(0, 0.5f, 44, 8, GLOW_, 0.35f * k);
}

typedef struct { const px_bit *b; } rock_c;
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
    // the charge: the crust in the middle glows, little flames lick out of it, heat leaks up the cracks
    if (t < ERUPT && px_chance(R, 0.6f * dt * 60 * px_smooth(0.15f, ERUPT, t))) {
        float x = px_range(R, -5, 5), vx = px_range(R, -6, 6), vy = -px_range(R, 20, 45), life = px_range(R, 0.15f, 0.3f), size = px_range(R, 1, 2.2f);
        px_ps_spawn(&PS, PK_FIRE, x, -1, vx, vy, life, 0, size, 0, 0);
    }
    if (t < ERUPT && px_chance(R, 0.5f * dt * 60 * px_smooth(0, ERUPT, t))) {
        const crack_t *c = &cracks[(int)floorf(px_next(R) * ncracks)];
        int i = px_int(R, 0, (int)floorf(c->n * px_clamp01((t - c->t0) / c->grow)) - 1);
        if (i >= 0) {
            float x = c->pts[i][0], y = c->pts[i][1];
            if (px_chance(R, 0.5f)) {
                float vx = px_range(R, -5, 5), vy = -px_range(R, 15, 35), life = px_range(R, 0.15f, 0.3f), size = px_range(R, 0.8f, 1.6f);
                px_ps_spawn(&PS, PK_FIRE, x, y - 1, vx, vy, life, 0, size, 0, 0);
            } else {
                float vx = px_range(R, -15, 15), vy = -px_range(R, 30, 70), life = px_range(R, 0.5f, 1);
                px_ps_spawn(&PS, PK_EMBER, x, y - 1, vx, vy, life, HOT[3], 1, 0, 0);
            }
        }
    }
    if (!erupted && t >= ERUPT) {
        erupted = 1;
        px_lights_add(&lights, 0, -40, 90, PX_RGB(255, 176, 96), 0.7f, 0.6f);
        px_lights_add(&lights, 0, -8, 44, PX_WHITE, 0.7f, 0.1f);
        for (int i = 0; i < 70; i++) {
            float a = -PX_PI / 2 + px_range(R, -1.1f, 1.1f), sp = px_range(R, 100, 260);
            float x = px_range(R, -4, 4), life = px_range(R, 0.25f, 0.7f);
            px_ps_spawn(&PS, PK_SPARK, x, -2, cosf(a) * sp, sinf(a) * sp, life, PX_WHITE, 1, 0, 0);
        }
        for (int i = 0; i < 18; i++) {
            float x = px_range(R, -6, 6), vx = px_range(R, -110, 110), vy = -px_range(R, 150, 330), life = px_range(R, 1.6f, 2.4f), a = px_range(R, 0, PX_TAU), va = px_range(R, -16, 16);
            float s = (float)px_int(R, 1, 3);
            px_bits_add(&bits, x, -2, vx, vy, 1, 0.4f, 0.3f, life, a, va, s);
        }
        for (int i = 0; i < 60; i++) {
            float a = -PX_PI / 2 + px_range(R, -0.9f, 0.9f), sp = px_range(R, 80, 260);
            float x = px_range(R, -5, 5), life = px_range(R, 1, 1.8f);
            px_col cols[4] = {st.light, st.body, st.body, st.shade};
            px_col c = cols[(int)floorf(px_next(R) * 4)];
            float size = px_chance(R, 0.4f) ? 2 : 1;
            px_ps_spawn(&PS, PK_GRIT, x, -1, cosf(a) * sp, sinf(a) * sp, life, c, size, 0, 0);
        }
        for (int i = 0; i < 14; i++) {
            float s = px_sign(R);
            float x = s * px_range(R, 2, 10), y = -px_range(R, 1, 4), vx = s * px_range(R, 40, 110), vy = -px_range(R, 2, 10), life = px_range(R, 1, 1.8f), size = px_range(R, 4, 7), delay = px_range(R, 0, 0.06f);
            px_ps_spawn(&PS, PK_SMOKE, x, y, vx, vy, life, st.dust, size, delay, PF_BIG);
        }
    }
    // the roar: flame shed off the sides, a billowing cap, embers spewed high
    float h = height_at(t), w = width_at(t);
    if (t > ERUPT && t < GONE && h > 4) {
        if (px_chance(R, 0.9f * dt * 60)) {
            float s = px_sign(R), y = -px_range(R, 4, h * 0.9f);
            float x = s * w * px_range(R, 0.7f, 1.1f), vx = s * px_range(R, 15, 40), vy = -px_range(R, 30, 70), life = px_range(R, 0.25f, 0.5f), size = px_range(R, 1.6f, 3.2f);
            int flag = px_chance(R, 0.35f) ? PF_SMOKES : 0;
            px_ps_spawn(&PS, PK_FIRE, x, y, vx, vy, life, 0, size, 0, flag);
        }
        if (px_chance(R, 0.7f * dt * 60)) {
            float x = px_range(R, -w, w), y = -h + px_range(R, 0, 6), vx = px_range(R, -20, 20), vy = -px_range(R, 30, 80), life = px_range(R, 0.35f, 0.7f), size = px_range(R, 3, 5.5f);
            int flag = px_chance(R, 0.6f) ? (PF_SMOKES | (t < FALL - 0.3f ? PF_BIG : 0)) : 0;
            px_ps_spawn(&PS, PK_FIRE, x, y, vx, vy, life, 0, size, 0, flag);
        }
        if (t < FALL && px_chance(R, 0.5f * dt * 60)) {
            float x = px_range(R, -w, w) * 0.6f, vx = px_range(R, -60, 60), vy = -px_range(R, 50, 110), life = px_range(R, 0.7f, 1.3f);
            float size = px_chance(R, 0.2f) ? 2 : 1;
            px_ps_spawn(&PS, PK_EMBER, x, -h + 4, vx, vy, life, HOT[3], size, 0, 0);
        }
    }
    // the collapse: the falling top breaks into puffs that roll off as smoke
    if (t >= FALL && !fell) fell = 1;
    if (fell && t < GONE - 0.1f && px_chance(R, 1.6f * dt * 60)) {
        float x = px_range(R, -w - 2, w + 2), y = -h - px_range(R, 0, 8), vx = px_range(R, -30, 30), vy = -px_range(R, 10, 50), life = px_range(R, 0.4f, 0.75f), size = px_range(R, 3.5f, 6.5f);
        px_ps_spawn(&PS, PK_FIRE, x, y, vx, vy, life, 0, size, 0, PF_SMOKES);
    }
    px_bits_update(&bits, dt);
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
    px_ps_update(&PS, dt);
    px_lights_update(&lights, dt);
}

static void draw(float t_arg) {
    (void)t_arg;
    const double t = t_; // double, like the original: some of the tests below land exactly on a boundary
    px_col ramp[4] = {st.body, st.light, HOT[4], HOT[1]};
    // ---- back
    cracks_draw();
    px_sim_draw(&PS, HOT, 0);
    double k = (t - ERUPT) / 0.45;
    if (k > 0 && k < 1) px_band(0, 0.5f, 84 * px_ease_out_cubic((float)k), 0.18f, fmaxf(1, 4 * (1 - (float)k)), 1.15f - (float)k, ramp, 1, 0);
    // ---- front
    column();
    for (int i = 0; i < bits.n; i++) rock(&bits.list[i]);
    px_sim_draw(&PS, HOT, 1);
    if (k > 0 && k < 1) px_band(0, 0.5f, 84 * px_ease_out_cubic((float)k), 0.18f, fmaxf(1, 4 * (1 - (float)k)), 1.15f - (float)k, ramp, 2, k < 0.15);
    // the eruption's white flash at the foot
    double f = (t - ERUPT) / 0.08;
    if (f > 0 && f < 1) {
        pp_ellipse_c(0, -2, 16 * (1 - (float)f * 0.3f), 6, HOT[2]);
        pp_ellipse_c(0, -3, 11 * (1 - (float)f * 0.3f), 4, f < 0.5 ? PX_WHITE : HOT[1]);
    }
    px_lights_draw(&lights);
}

const px_effect_t px_fx_flame_pillar = {
    .name = "flame pillar", .kind = "fire", .w = 184, .h = 256, .ox = 92, .oy = 232, .duration = DUR, .loop = 0, .bg = PX_BG_GROUND,
    .draw = draw, .start = start, .step = step,
};
