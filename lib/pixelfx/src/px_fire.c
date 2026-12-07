// The fire helpers: see px_fire.h.
// Parts adapted from Sprite Fusion's open-source pixel art VFX (https://www.spritefusion.com/pixel-art-vfx),
// MIT License, Copyright (c) 2026 Hugo Duprez.
#include "px_fire.h"

#include <string.h>

// #ffffff #fff3a6 #ffe26b #ffc23d #ff8a2a #f2561d #c9281f #8a1f17 #4a1712
const px_col px_fire_hot[9] = {PX_HEX(0xffffff), PX_HEX(0xfff3a6), PX_HEX(0xffe26b), PX_HEX(0xffc23d), PX_HEX(0xff8a2a),
                               PX_HEX(0xf2561d), PX_HEX(0xc9281f), PX_HEX(0x8a1f17), PX_HEX(0x4a1712)};
static const px_col SMOKE_RAMP[5] = {PX_HEX(0x7b6f72), PX_HEX(0x5d5660), PX_HEX(0x433d48), PX_HEX(0x2b2630), PX_HEX(0x1a171e)};
static const px_col SMOKE1 = PX_HEX(0x5b5566);

const px_layer PX_LAYERS[4] = {{1, 1, 6}, {0.76f, 0.86f, 4}, {0.54f, 0.68f, 2}, {0.3f, 0.42f, 0}};
const px_layer PX_BIG_LAYERS[6] = {{1, 1, 6}, {0.8f, 0.9f, 5}, {0.62f, 0.78f, 4}, {0.44f, 0.6f, 3}, {0.26f, 0.4f, 1}, {0.12f, 0.22f, 0}};
const px_layer PX_BACK_LAYERS[4] = {{1, 1, 7}, {0.76f, 0.86f, 5}, {0.54f, 0.68f, 3}, {0.3f, 0.42f, 2}};

// ---- seamless particles -----------------------------------------------------------------------
void px_looped(float t, float D, int count, int seed, size_t qsize, px_make_fn make, px_live_fn draw, void *ctx) {
    union { float f[24]; uint8_t b[96]; } q;
    (void)qsize;
    for (int i = 0; i < count; i++) {
        px_rng r = px_rng2(seed, i);
        float born = px_next(&r) * D;
        make(&r, i, &q);
        float life = q.f[0];
        for (float age = px_wrap(t - born, D); age < life; age += D) draw(&q, age, i, ctx);
    }
}

// ---- flames ---------------------------------------------------------------------------------------
// (1 - u)^0.85 from a table, because powf is slow and a flame asks for it once a row.
#define POW_N 256
static float pow85_tab[POW_N + 1];
static int pow85_ready;
static inline float pow85(float x) { // x in 0..1
    if (!pow85_ready) {
        for (int i = 0; i <= POW_N; i++) pow85_tab[i] = powf((float)i / POW_N, 0.85f);
        pow85_ready = 1;
    }
    float f = x * POW_N;
    int i = (int)f;
    if (i >= POW_N) return pow85_tab[POW_N];
    return pow85_tab[i] + (pow85_tab[i + 1] - pow85_tab[i]) * (f - i);
}

// The edge noise of a tongue depends only on how far along it you are, not on the layer, so it is worked out once
// per row and shared by the layers (up to MAXR rows; a longer tongue works it out as it goes).
#define MAXR 256

void px_flame_tongue(float x, float y, float h, float w, float sx, const px_N *N, int n, const px_col *H,
                     const px_layer *layers, int nlayers, float jit, float wob) {
    if (h < 1) return;
    float jn[MAXR], wn[MAXR];
    int cached = (int)floorf(h) < MAXR ? (int)floorf(h) + 1 : MAXR;
    for (int r = 0; r < cached; r++) {
        jn[r] = px_N_at(N, 9, n, r * 0.45f) * jit;
        wn[r] = px_N_at(N, 4, n + 7, r * 0.2f);
    }
    for (int li = 0; li < nlayers; li++) {
        float lw = layers[li].w, lh = layers[li].h;
        px_col c = H[layers[li].ri];
        float L = h * lh;
        for (int r = 0; r <= (int)floorf(L); r++) {
            float u = r / fmaxf(1, L);
            float jv = r < cached ? jn[r] : px_N_at(N, 9, n, r * 0.45f) * jit;
            float half = w * lw * pow85(1 - u) * fminf(1, (r + 1.5f) / 3.5f) + jv;
            if (half < 0.3f) continue;
            float wv = r < cached ? wn[r] : px_N_at(N, 4, n + 7, r * 0.2f);
            float cx = x + sx * u * u * lh + wv * u * wob;
            float Y = px_round(y - r);
            for (int px = (int)px_round(cx - half), x1 = (int)px_round(cx + half); px <= x1; px++) pp_px((float)px, Y, c);
        }
    }
}

void px_flame_blade(float x, float y, float ux, float uy, float len, float w, float bend, const px_N *N, int n,
                    const px_col *H, const px_layer *layers, int nlayers, float jit, float wob) {
    if (len < 1) return;
    float jn[MAXR], wn[MAXR];
    int cached = (int)floorf(len * 2) + 1 < MAXR ? (int)floorf(len * 2) + 1 : MAXR; // r moves in half pixels
    for (int i = 0; i < cached; i++) {
        float r = i * 0.5f;
        jn[i] = px_N_at(N, 9, n, r * 0.45f) * jit;
        wn[i] = px_N_at(N, 4, n + 7, r * 0.2f);
    }
    float nx = -uy, ny = ux;
    for (int li = 0; li < nlayers; li++) {
        float lw = layers[li].w, lh = layers[li].h;
        px_col c = H[layers[li].ri];
        float L = len * lh;
        int i = 0;
        for (float r = 0; r <= L; r += 0.5f, i++) {
            float u = r / fmaxf(1, L);
            float jv = i < cached ? jn[i] : px_N_at(N, 9, n, r * 0.45f) * jit;
            float half = w * lw * pow85(1 - u) * fminf(1, (r + 1.5f) / 3.5f) + jv;
            if (half < 0.3f) continue;
            float wv = i < cached ? wn[i] : px_N_at(N, 4, n + 7, r * 0.2f);
            float off = bend * u * u * lh + wv * u * wob;
            float cx = x + ux * r + nx * off, cy = y + uy * r + ny * off;
            for (float q = -half; q <= half; q += 0.5f) pp_px(cx + nx * q, cy + ny * q, c);
        }
    }
}

void px_fire_puff(float x, float y, float k, float size, float frac, const px_col *H, float glowK, float tx, float ty) {
    const int n = 9;
    float age = 1 - k, heat = fminf(0.999f, powf(age, 0.62f) + frac * 0.1f);
    int idx = (int)floorf(heat * (n - 1));
    if (idx > n - 2) idx = n - 2;
    float r = size * (0.55f + 0.45f * fminf(1, age * 7)) * (1 - age * 0.55f);
    px_col c = H[idx];
    if (idx >= n - 2) { pp_soft(x, y, r, c, fminf(1, k * 3) * 0.85f); return; }
    pp_solid(x, y, r, H[idx + 2 < n - 1 ? idx + 2 : n - 1]);
    if (r > 1.6f && ty > -0.99f) pp_solid(x + tx * r * 1.5f, y + ty * r * 1.5f, r * 0.3f, H[idx + 1 < n - 1 ? idx + 1 : n - 1]);
    pp_solid(x - r * 0.16f, y - r * 0.22f, r * 0.78f, c);
    if (r > 1.6f) pp_solid(x + tx * r * 0.9f, y + ty * r * 0.9f, r * 0.42f, c);
    if (idx <= 3 && r > 1.8f) pp_solid(x - r * 0.28f, y - r * 0.34f, r * 0.36f, H[idx - 1 > 0 ? idx - 1 : 0]);
    if (idx < 6) pp_glow(x, y, r * 2.4f + 2, c, glowK * k);
}

void px_lick(float x, float y, float k, float s, const px_col *H) {
    float r = s * (0.4f + 0.6f * k);
    pp_solid(x, y, r + 0.6f, k > 0.5f ? H[5] : H[6]);
    if (k > 0.35f) pp_solid(x, y - 0.3f, r * 0.6f, k > 0.7f ? H[2] : H[4]);
}

static px_col ramp_at(const px_col *r, int n, float t) {
    int i = (int)floorf(t * n);
    return r[i < 0 ? 0 : i > n - 1 ? n - 1 : i];
}

void px_smoke_puff(float x, float y, float k, float size, px_col col, int big, float aMul) {
    float age = 1 - k;
    float r = size * (0.65f + fminf(1, age * 2.5f) * 0.45f + age * (big ? 0.5f : 0.4f));
    float a = fminf(1, age * 12) * fminf(1, k * 2.4f) * (big ? 0.7f : 0.58f) * aMul;
    px_col c = col ? px_mix(col, ramp_at(SMOKE_RAMP, 5, age), age) : ramp_at(SMOKE_RAMP, 5, age * 1.05f);
    pp_soft(x, y, r, c, a * 0.45f);
    pp_soft(x + r * 0.05f, y + r * 0.06f, r * 0.74f, c, a * 0.62f);
    if (age < 0.5f) pp_soft(x - r * 0.22f, y - r * 0.3f, r * 0.5f, px_mix(c, PX_WHITE, 0.12f), a * 0.4f * (1 - age * 2));
}

void px_ember(float x, float y, float k, float size, const px_col *cols, float ph) {
    if (k < 0.25f && sinf(ph) < 0) return;
    px_col c = k > 0.6f ? cols[0] : k > 0.3f ? cols[1] : cols[2];
    if (size >= 2) {
        px_col rim = k > 0.45f ? cols[2] : cols[3];
        pp_px(x - 1, y, rim); pp_px(x + 1, y, rim); pp_px(x, y - 1, rim); pp_px(x, y + 1, rim);
        pp_px(x, y, c);
        pp_glow(x, y, 8, c, 0.4f * k);
        return;
    }
    pp_px(x, y, c);
    if (size > 1.4f) pp_px(x, y + 1, cols[3]);
    pp_glow(x, y, 3 + size, c, 0.35f * k);
}

void px_spark(float x, float y, float vx, float vy, float k, const px_col *cols) {
    float sp = hypotf(vx, vy);
    if (sp == 0) sp = 1;
    float ux = vx / sp, uy = vy / sp, len = fminf(9, 1 + sp * 0.022f);
    px_col head = k > 0.6f ? cols[0] : k > 0.3f ? cols[1] : cols[2];
    pp_line(x - ux * len, y - uy * len, x - ux * len * 0.4f, y - uy * len * 0.4f, k > 0.5f ? head : cols[3]);
    pp_line(x - ux * len * 0.45f, y - uy * len * 0.45f, x, y, head);
    pp_glow(x, y, 3, head, 0.45f * k);
}

void px_floor_light(float x, float y, float rx, float ry, px_col c, float k) {
    if (k <= 0.004f || rx < 1 || ry < 0.5f) return;
    // an ellipse of glow: k at its middle falling to 0 at its rim, in whole canvas pixels
    int x0 = (int)floorf(x - rx), x1 = (int)ceilf(x + rx), y0 = (int)floorf(y - ry), y1 = (int)ceilf(y + ry);
    for (int sy = y0; sy <= y1; sy++)
        for (int sx = x0; sx <= x1; sx++) {
            float px = sx + 0.5f, py = sy + 0.5f;
            float dx = (px - x) / rx, dy = (py - y) / ry, d = dx * dx + dy * dy;
            if (d >= 1) continue;
            float f = 1 - sqrtf(d);
            pp_light(px, py, c, f * f * k);
        }
}

// ---- motion --------------------------------------------------------------------------------------
static void along(float x, float v, float a, float k, float t, float *px, float *pv) {
    if (k <= 0) { *px = x + v * t + 0.5f * a * t * t; *pv = v + a * t; return; }
    float e = expf(-k * t), vt = a / k;
    *px = x + vt * t + ((v - vt) * (1 - e)) / k;
    *pv = vt + (v - vt) * e;
}
void px_drift(float x, float y, float vx, float vy, float t, float ax, float ay, float kx, float ky, float out[4]) {
    along(x, vx, ax, kx, t, &out[0], &out[2]);
    along(y, vy, ay, ky, t, &out[1], &out[3]);
}

void px_spark_at(float x, float y, float vx, float vy, float t, float floor_, float out[4]) {
    const float g = 427, k = 2.2f;
    float s[4] = {x, y, vx, vy}, left = t, e[4];
    for (int b = 0; b < 3; b++) {
        px_drift(s[0], s[1], s[2], s[3], left, 0, g, k, k, e);
        if (e[1] < floor_ || s[1] >= floor_) { memcpy(out, e, sizeof e); return; }
        float lo = 0, hi = left, c[4];
        for (int i = 0; i < 16; i++) {
            float m = (lo + hi) / 2;
            px_drift(s[0], s[1], s[2], s[3], m, 0, g, k, k, c);
            if (c[1] < floor_) lo = m; else hi = m;
        }
        px_drift(s[0], s[1], s[2], s[3], hi, 0, g, k, k, c);
        s[0] = c[0]; s[1] = floor_ - 0.25f; s[2] = c[2] * 0.7f; s[3] = -fabsf(c[3]) * 0.45f;
        left -= hi;
    }
    px_drift(s[0], s[1], s[2], s[3], left, 0, g, k, k, e);
    if (e[1] < floor_) { memcpy(out, e, sizeof e); return; }
    out[0] = e[0]; out[1] = floor_ - 0.25f; out[2] = e[2]; out[3] = 0;
}

// ---- burn: a fire for loops ---------------------------------------------------------------------
void px_burn_defaults(px_burn_t *o) {
    memset(o, 0, sizeof *o);
    o->lean = 0.1f; o->spread = 6; o->glow = 1; o->glowR = 46; o->wind = 3;
    o->puffs = 8; o->licks = 4; o->smoke = 12; o->embers = 8;
    o->smokeSize = 3; o->smokeLife0 = 1.6f; o->smokeLife1 = 2.6f;
}

#define MAX_T 16
typedef struct {
    const px_burn_t *o;
    px_N N;
    float t;
    px_tongue_t TT[MAX_T];
    int nT;
    px_col SMOKE, EMB[4];
    float puffs[480][5]; // x, y, k, size, frac
    int npuffs;
} burn_ctx;

static float fla(const burn_ctx *b, float tt) {
    return 0.74f + 0.16f * px_nl(b->o->D, tt, 7.3f, b->o->S + 1, 0) + 0.1f * px_nl(b->o->D, tt, 19, b->o->S + 2, 0);
}
static float lean_at(const burn_ctx *b, float tt) { return px_nl(b->o->D, tt, 0.67f, b->o->S + 90, 0) * b->o->lean; }
static float height_at(const burn_ctx *b, int i, float tt) {
    const px_tongue_t *q = &b->TT[i];
    float leap = fmaxf(0, px_nl(b->o->D, tt, 2.6f, q->n + 70, 0) - 0.55f) * 1.4f;
    return (q->h + 0.25f * q->h * px_nl(b->o->D, tt, 3.3f, q->n, 0) + q->h * leap) * (0.9f + 0.1f * fla(b, tt));
}
static float sweep_at(const burn_ctx *b, int i, float tt, float h) {
    const px_tongue_t *q = &b->TT[i];
    return px_nl(b->o->D, tt, 2.2f, q->n + 40, 0) * (1 + h * 0.08f) + lean_at(b, tt) * h * 0.9f - px_clamp(q->dx * 0.3f, -2.5f, 2.5f);
}
static void tip_at(const burn_ctx *b, int i, float tt, float *x, float *y) {
    float h = height_at(b, i, tt);
    *x = b->o->x + b->TT[i].dx + sweep_at(b, i, tt, h) * 0.85f;
    *y = b->o->y + b->TT[i].y - h * 0.88f + 3;
}

typedef struct { float life, x, y, vx, vy, s; } smoke_q;
// The looped callbacks need the burn context, so it is passed through a file-scope pointer.
static burn_ctx *cur;

static void smoke_make2(px_rng *r, int i, void *vq) {
    (void)i;
    smoke_q *q = vq;
    const px_burn_t *o = cur->o;
    float W = o->spread, HC = o->height;
    q->x = px_range(r, -W, W) * 0.7f;
    q->y = -HC * 0.8f - px_range(r, 0, 6);
    q->vx = px_range(r, -2, 2);
    q->vy = -px_range(r, 10, 17);
    q->life = px_range(r, o->smokeLife0, o->smokeLife1);
    q->s = px_range(r, 0.7f, 1.1f) * o->smokeSize;
}
static void smoke_draw(const void *vq, float age, int i, void *ctx) {
    (void)i; (void)ctx;
    const smoke_q *q = vq;
    const px_burn_t *o = cur->o;
    float out[4];
    px_drift(q->x, q->y, q->vx, q->vy, age, o->wind, -20, 1.6f, 1, out);
    px_smoke_puff(o->x + out[0] + px_nl(o->D, cur->t - age, 0.8f, o->S + 60, 0) * (1.5f + 2.5f * age), o->y + out[1],
                  1 - age / q->life, q->s, cur->SMOKE, 0, 1);
}

typedef struct { float life; int i; float fire; int smokes; float sl, ox, oy, vx, vy, s, f; } puff_q;
static void puff_make(px_rng *r, int j, void *vq) {
    puff_q *q = vq;
    int i = j % cur->nT;
    float fire = px_range(r, 0.14f, 0.3f);
    int smokes = px_chance(r, 0.45f);
    q->i = i; q->fire = fire; q->smokes = smokes;
    q->sl = px_range(r, 0.8f, 1.4f);
    q->ox = px_range(r, -1, 1);
    q->oy = px_range(r, 0, 4);
    q->vx = px_range(r, -4, 4);
    q->vy = -px_range(r, 15, 30);
    q->s = px_range(r, 0.8f, 1.6f) * (0.8f + 0.6f * cur->TT[i].env);
    q->f = px_next(r);
    q->life = fire + (smokes ? 1.4f : 0);
}
static void puff_draw(const void *vq, float age, int j, void *ctx) {
    (void)j; (void)ctx;
    const puff_q *q = vq;
    float tx, ty, d[4];
    tip_at(cur, q->i, cur->t - age, &tx, &ty);
    px_drift(tx + q->ox, ty + q->oy, q->vx, q->vy, fminf(age, q->fire), 0, -95, 5, 3.2f, d);
    if (age < q->fire) {
        if (cur->npuffs < 480) {
            float *p = cur->puffs[cur->npuffs++];
            p[0] = d[0]; p[1] = d[1]; p[2] = 1 - age / q->fire; p[3] = q->s; p[4] = q->f;
        }
        return;
    }
    if (age - q->fire > q->sl) return;
    float s[4];
    px_drift(d[0], d[1], d[2] * 0.6f, d[3] * 0.6f - 6, age - q->fire, cur->o->wind, -16, 1.6f, 1.2f, s);
    px_smoke_puff(s[0], s[1], 1 - (age - q->fire) / q->sl, q->s * 0.7f, 0, 0, 1);
}

typedef struct { float life; int i; float vx, vy, s; } lick_q;
static void lick_make(px_rng *r, int j, void *vq) {
    lick_q *q = vq;
    q->i = j % cur->nT;
    q->vx = px_range(r, -3, 3);
    q->vy = -px_range(r, 12, 22);
    q->s = px_range(r, 0.9f, 1.6f) * (0.8f + 0.5f * cur->TT[q->i].env);
    q->life = 0.26f;
}
static void lick_draw(const void *vq, float age, int j, void *ctx) {
    (void)j; (void)ctx;
    const lick_q *q = vq;
    float tx, ty;
    tip_at(cur, q->i, cur->t - age, &tx, &ty);
    px_lick(tx + q->vx * age, ty - 2 + q->vy * age, 1 - age / q->life, q->s, cur->o->H);
}

typedef struct { float life, x, y, vx, vy, s, a, b; } ember_q;
static void ember_make(px_rng *r, int i, void *vq) {
    (void)i;
    ember_q *q = vq;
    float W = cur->o->spread, HC = cur->o->height;
    q->x = px_range(r, -W, W);
    q->y = -px_range(r, HC * 0.3f, HC * 0.8f);
    q->vx = px_range(r, -15, 15);
    q->vy = -px_range(r, 25, 60);
    q->life = px_range(r, 1.1f, 2.4f);
    q->s = px_chance(r, 0.15f) ? 2 : px_range(r, 1, 1.6f);
    q->a = px_range(r, 0, 6.3f);
    q->b = px_range(r, 0, 6.3f);
}
static void ember_draw(const void *vq, float age, int i, void *ctx) {
    (void)i; (void)ctx;
    const ember_q *q = vq;
    float d[4];
    px_drift(q->x, q->y, q->vx, q->vy, age, 0, -30, 1.6f, 1.6f, d);
    px_ember(cur->o->x + d[0] + 7 * (sinf(age * 2.3f + q->a) - sinf(q->a)), cur->o->y + d[1] + 2 * (sinf(age * 3 + q->b) - sinf(q->b)),
             1 - age / q->life, q->s, cur->EMB, age * 40 + q->a);
}

void px_burn(float t, const float (*T)[5], int nT, const px_burn_t *o) {
    static burn_ctx b;
    b.o = o; b.t = t; b.N.D = o->D; b.N.t = t; b.N.k = 1; b.nT = nT; b.npuffs = 0;
    const px_col *H = o->H;
    cur = &b;
    float D = o->D, HC = o->height, X = o->x, Y = o->y, G = o->glow;
    int S = o->S;
    float fl = fla(&b, t);
    b.SMOKE = px_mix(SMOKE1, H[6], 0.25f);
    b.EMB[0] = H[1]; b.EMB[1] = H[2]; b.EMB[2] = H[4]; b.EMB[3] = H[6];
    px_col GLOW = px_mix(px_mix(H[3], H[4], 0.5f), PX_WHITE, 0.25f);
    px_rng R = px_rng2(S, 77);
    for (int i = 0; i < nT && i < MAX_T; i++) {
        px_tongue_t *q = &b.TT[i];
        q->dx = T[i][0] + px_range(&R, -0.3f, 0.3f);
        q->y = T[i][1];
        q->h = 2 + HC * T[i][2] * px_range(&R, 0.92f, 1.08f);
        q->w = T[i][3] * px_range(&R, 0.92f, 1.08f);
        q->back = T[i][4] != 0;
        q->env = T[i][2];
        q->n = (S * 7 + i) * 13;
    }
    #define COUNT(rate) ((int)px_round((rate) * D))
    px_looped(t, D, COUNT(o->smoke), S + 300, sizeof(smoke_q), smoke_make2, smoke_draw, 0);
    px_looped(t, D, nT * COUNT(o->puffs), S + 200, sizeof(puff_q), puff_make, puff_draw, 0);
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < nT; i++) {
            if ((b.TT[i].back != 0) != (pass == 0)) continue;
            const px_tongue_t *q = &b.TT[i];
            float h = height_at(&b, i, t);
            const px_layer *ly = q->back ? PX_BACK_LAYERS : q->w > 2.2f ? PX_BIG_LAYERS : PX_LAYERS;
            int nl = q->back ? 4 : q->w > 2.2f ? 6 : 4;
            px_flame_tongue(X + q->dx, Y + q->y, h, q->w, sweep_at(&b, i, t, h), &b.N, q->n, H, ly, nl, 0.5f, 1.1f + h * 0.04f);
        }
    if (o->mid) o->mid(fl, o->mid_ctx);
    px_looped(t, D, nT * COUNT(o->licks), S + 220, sizeof(lick_q), lick_make, lick_draw, 0);
    for (int i = 0; i < b.npuffs; i++) px_fire_puff(b.puffs[i][0], b.puffs[i][1], b.puffs[i][2], b.puffs[i][3], b.puffs[i][4], H, 0.18f, 0, -1);
    px_looped(t, D, COUNT(o->embers), S + 500, sizeof(ember_q), ember_make, ember_draw, 0);
    if (G > 0) {
        float R1 = o->glowR, lx = X + lean_at(&b, t) * 12;
        pp_glow(lx, Y - HC * 0.35f, R1 * 1.5f, GLOW, 0.22f * fl * G);
        pp_glow(lx, Y - HC * 0.75f, R1, GLOW, 0.34f * fl * G);
        pp_glow(X, Y - HC * 0.2f, R1 * 0.32f, H[2], 0.2f * fl * G);
        pp_glow(X, Y - 2, 8, H[0], 0.14f * fl * G);
    }
    #undef COUNT
}
