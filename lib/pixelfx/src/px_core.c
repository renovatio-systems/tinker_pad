// pixelfx core: see px_core.h.
#include "px_core.h"

#include <stdlib.h>
#include <string.h>

// ---- hashes, random numbers and noise -----------------------------------------------------
static inline uint32_t hstep(uint32_t h, int n) {
    h = (h ^ (uint32_t)n) * 0x85ebca6bu;
    h ^= h >> 13;
    h *= 0xc2b2ae35u;
    h ^= h >> 16;
    return h;
}
uint32_t px_hash1(int a) { return hstep(0x9e3779b9u, a); }
uint32_t px_hash2(int a, int b) { return hstep(hstep(0x9e3779b9u, a), b); }
uint32_t px_hash3(int a, int b, int c) { return hstep(hstep(hstep(0x9e3779b9u, a), b), c); }

px_rng px_rng_seed(uint32_t seed) { px_rng r = {seed ? seed : 1u}; return r; }
px_rng px_rng2(int a, int b) { return px_rng_seed(px_hash2(a, b)); }
px_rng px_rng3(int a, int b, int c) { return px_rng_seed(px_hash3(a, b, c)); }

float px_next(px_rng *r) {
    uint32_t t = (r->s += 0x6d2b79f5u);
    t = (t ^ (t >> 15)) * (t | 1u);
    t ^= t + (t ^ (t >> 7)) * (t | 61u);
    return px_unit(t ^ (t >> 14));
}

float px_noise(float x, int seed) {
    float fl = floorf(x), f = x - fl, u = f * f * (3 - 2 * f);
    int i = (int)fl;
    return px_lerp(px_rand2(i, seed), px_rand2(i + 1, seed), u) * 2 - 1;
}

static inline int wrap_i(int i, int m) { int r = i % m; return r < 0 ? r + m : r; }

float px_pnoise(float x, int period, int seed) {
    float fl = floorf(x), f = x - fl, u = f * f * (3 - 2 * f);
    int i = (int)fl;
    float a = px_rand2(wrap_i(i, period), seed), b = px_rand2(wrap_i(i + 1, period), seed);
    return (a + (b - a) * u) * 2 - 1;
}

float px_nl(float D, float tt, float rate, int seed, float off) {
    if (D <= 0) return px_noise(tt * rate + off, seed);
    int P = (int)px_round(rate * D);
    if (P < 1) P = 1;
    return px_pnoise((tt / D) * P + off, P, seed);
}

px_col px_mix(px_col a, px_col b, float t) {
    t = px_clamp01(t);
    return px_rgbf(px_cr(a) + (px_cr(b) - px_cr(a)) * t, px_cg(a) + (px_cg(b) - px_cg(a)) * t, px_cb(a) + (px_cb(b) - px_cb(a)) * t);
}

// ---- the canvas ----------------------------------------------------------------------------
static uint16_t cv[PX_CANVAS_MAX];        // colour, RGB565
static uint8_t al[PX_CANVAS_MAX];         // opacity of that colour, 0 = nothing drawn here
// The light is kept at a third of the canvas's detail, in cells of 3 x 3 pixels: it is smooth, and this takes a quarter of the memory. A cell holds the
// sum, over its 9 pixels, of a ninth of each pixel's light, so it is their average; it can pass 255 where lights overlap (see pp_lightcells).
#define LC 3
#define LIGHT_CELLS_MAX 2170 // 62 x 35: the biggest effect (the flamethrower, 184 x 104)
static uint16_t lt[LIGHT_CELLS_MAX * 3];
static int LW, LH;
static int W, H, TX, TY;
#ifdef PX_TRACE
#include <stdio.h>
FILE *px_trace_file;
#define TRACE(...) do { if (px_trace_file) fprintf(px_trace_file, __VA_ARGS__); } while (0)
#else
#define TRACE(...) ((void)0)
#endif
#ifdef PX_TRACE
static void trace_glow(float x, float y, float r, px_col c, float k);
#define TRACE_GLOW(x, y, r, c, k) trace_glow(x, y, r, c, k)
#else
#define TRACE_GLOW(x, y, r, c, k) ((void)0)
#endif
static float light_k = 1;
// The first and last column drawn on in each row this frame (min > max: nothing), so the player only has to look
// at, and the screen only has to be sent, the part that holds something.
#define MAX_ROWS 260
static int16_t xmn[MAX_ROWS], xmx[MAX_ROWS];
static inline void touch(int sx, int sy) {
    if (sx < xmn[sy]) xmn[sy] = (int16_t)sx;
    if (sx > xmx[sy]) xmx[sy] = (int16_t)sx;
}

static const float bayer[16] = {0.5f / 16, 8.5f / 16, 2.5f / 16, 10.5f / 16, 12.5f / 16, 4.5f / 16, 14.5f / 16, 6.5f / 16,
                                3.5f / 16, 11.5f / 16, 1.5f / 16, 9.5f / 16, 15.5f / 16, 7.5f / 16, 13.5f / 16, 5.5f / 16};

static inline uint16_t pack(int r, int g, int b) { return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)); }

void pp_begin(int w, int h, int ox, int oy) {
    W = w; H = h; TX = ox; TY = oy;
    light_k = 1;
    memset(al, 0, (size_t)w * h);
    LW = (w + LC - 1) / LC;
    LH = (h + LC - 1) / LC;
    memset(lt, 0, (size_t)LW * LH * 3 * sizeof(uint16_t));
    for (int y = 0; y < h && y < MAX_ROWS; y++) { xmn[y] = (int16_t)w; xmx[y] = -1; }
}
const int16_t *pp_row_min(void) { return xmn; }
const int16_t *pp_row_max(void) { return xmx; }
const uint16_t *pp_canvas(void) { return cv; }
const uint8_t *pp_alpha(void) { return al; }
const uint16_t *pp_lightcells(int *cells_w, int *cells_h) { *cells_w = LW; *cells_h = LH; return lt; }
int pp_w(void) { return W; }
int pp_h(void) { return H; }

void pp_put(int sx, int sy, px_col c, float a) {
    if (!c) return;
    TRACE("P %d %d %06x %.3f\n", sx, sy, c & 0xFFFFFF, a);
    if (a < 1 && a <= bayer[((sy & 3) << 2) | (sx & 3)]) return;
    if (sx < 0 || sy < 0 || sx >= W || sy >= H) return;
    cv[sy * W + sx] = pack(px_cr(c), px_cg(c), px_cb(c));
    al[sy * W + sx] = 255;
    touch(sx, sy);
}

void pp_add(int sx, int sy, px_col c, float k) {
    TRACE("A %d %d %06x %.3f\n", sx, sy, c & 0xFFFFFF, k);
    k *= light_k;
    if (k <= 0.004f) return;
    if (sx < 0 || sy < 0 || sx >= W || sy >= H) return;
    uint16_t *l = lt + ((sy / LC) * LW + sx / LC) * 3;
    k *= 1.0f / (LC * LC);
    l[0] = (uint16_t)(l[0] + (int)(px_cr(c) * k));
    l[1] = (uint16_t)(l[1] + (int)(px_cg(c) * k));
    l[2] = (uint16_t)(l[2] + (int)(px_cb(c) * k));
    touch(sx, sy);
}

// Blend a colour over what is there at alpha a, keeping the result's own opacity: soft smoke and mist.
void pp_blendpx(int sx, int sy, px_col c, float a) {
    if (!c || a <= 0.004f) return;
    TRACE("B %d %d %06x %.3f\n", sx, sy, c & 0xFFFFFF, a);
    if (sx < 0 || sy < 0 || sx >= W || sy >= H) return;
    if (a > 1) a = 1;
    int i = sy * W + sx;
    uint16_t d = cv[i];
    int dr = (d >> 8) & 0xF8, dg = (d >> 3) & 0xFC, db = (d << 3) & 0xF8;
    dr |= dr >> 5; dg |= dg >> 6; db |= db >> 5; // spread back to 8 bits
    float da = al[i] / 255.0f, oa = a + da * (1 - a), k = a / oa;
    cv[i] = pack((int)(px_cr(c) * k + dr * (1 - k)), (int)(px_cg(c) * k + dg * (1 - k)), (int)(px_cb(c) * k + db * (1 - k)));
    al[i] = (uint8_t)(oa * 255);
    touch(sx, sy);
}

// Whole local pixel cell holding (x, y).
static inline int cellx(float x) { return TX + (int)floorf(x); }
static inline int celly(float y) { return TY + (int)floorf(y); }

void pp_px(float x, float y, px_col c) { pp_put(cellx(x), celly(y), c, 1); }
void pp_dot(float x, float y, px_col c, float a) { if (a > 0) pp_put(cellx(x), celly(y), c, a); }
void pp_blend(float x, float y, px_col c, float a) { pp_blendpx(cellx(x), celly(y), c, a); }
void pp_light(float x, float y, px_col c, float k) { pp_add(cellx(x), celly(y), c, k); }

// ---- shapes ----------------------------------------------------------------------------------
void pp_shade(float x0, float y0, float x1, float y1, pp_shader fn, void *ctx) {
    int sx0 = (int)floorf(TX + x0), sx1 = (int)ceilf(TX + x1), sy0 = (int)floorf(TY + y0), sy1 = (int)ceilf(TY + y1);
    if (sx0 < 0) sx0 = 0;
    if (sy0 < 0) sy0 = 0;
    if (sx1 > W - 1) sx1 = W - 1;
    if (sy1 > H - 1) sy1 = H - 1;
    for (int sy = sy0; sy <= sy1; sy++)
        for (int sx = sx0; sx <= sx1; sx++) {
            pp_out o = {0, 1, 0, 0};
            px_col c = fn(sx + 0.5f - TX, sy + 0.5f - TY, &o, ctx);
            if (!c) c = o.c;
            if (c) pp_put(sx, sy, c, o.a);
            if (o.k > 0) pp_add(sx, sy, o.l ? o.l : c, o.k);
        }
}

void pp_rect(float x, float y, float w, float h, px_col c) {
    int X0 = (int)px_round(x), Y0 = (int)px_round(y), X1 = (int)px_round(x + w), Y1 = (int)px_round(y + h);
    for (int yy = Y0; yy < Y1; yy++)
        for (int xx = X0; xx < X1; xx++) pp_put(TX + xx, TY + yy, c, 1);
}

void pp_line_fn(float x0, float y0, float x1, float y1, pp_linefn fn, void *ctx) {
    int sx = cellx(x0), sy = celly(y0), ex = cellx(x1), ey = celly(y1);
    int dx = abs(ex - sx), dy = -abs(ey - sy), stepx = sx < ex ? 1 : -1, stepy = sy < ey ? 1 : -1;
    int n = dx > -dy ? dx : -dy;
    if (!n) n = 1;
    int err = dx + dy, i = 0;
    for (;;) {
        float u = (float)i++ / n;
        pp_put(sx, sy, fn(u, ctx), 1);
        if (sx == ex && sy == ey) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; sx += stepx; }
        if (e2 <= dx) { err += dx; sy += stepy; }
    }
}
static px_col line_const(float u, void *ctx) { (void)u; return *(px_col *)ctx; }
void pp_line(float x0, float y0, float x1, float y1, px_col c) { pp_line_fn(x0, y0, x1, y1, line_const, &c); }

// A line at alpha a (0..1): faded by ordered dither.
void pp_line_alpha(float x0, float y0, float x1, float y1, px_col c, float a) {
    int sx = cellx(x0), sy = celly(y0), ex = cellx(x1), ey = celly(y1);
    int dx = abs(ex - sx), dy = -abs(ey - sy), stepx = sx < ex ? 1 : -1, stepy = sy < ey ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        pp_put(sx, sy, c, a);
        if (sx == ex && sy == ey) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; sx += stepx; }
        if (e2 <= dx) { err += dx; sy += stepy; }
    }
}

void pp_ellipse(float cx, float cy, float rx, float ry, pp_colfn fn, void *ctx) {
    if (rx <= 0 || ry <= 0) return;
    int sx0 = (int)floorf(TX + cx - rx), sx1 = (int)ceilf(TX + cx + rx), sy0 = (int)floorf(TY + cy - ry), sy1 = (int)ceilf(TY + cy + ry);
    if (sx0 < 0) sx0 = 0;
    if (sy0 < 0) sy0 = 0;
    if (sx1 > W - 1) sx1 = W - 1;
    if (sy1 > H - 1) sy1 = H - 1;
    for (int sy = sy0; sy <= sy1; sy++)
        for (int sx = sx0; sx <= sx1; sx++) {
            float dx = (sx + 0.5f - TX - cx) / rx, dy = (sy + 0.5f - TY - cy) / ry, d2 = dx * dx + dy * dy;
            if (d2 > 1) continue;
            pp_put(sx, sy, fn(sqrtf(d2), atan2f(dy, dx), ctx), 1);
        }
}
static px_col ell_const(float d, float a, void *ctx) { (void)d; (void)a; return *(px_col *)ctx; }
void pp_ellipse_c(float cx, float cy, float rx, float ry, px_col c) { pp_ellipse(cx, cy, rx, ry, ell_const, &c); }

// ---- light -------------------------------------------------------------------------------------
// The glow's falloff, (1 - d)^2 for d from 0 to 1, as a 12-bit table so the loop needs no square root and works
// in whole numbers.
#define FALL_N 1024
static uint16_t fall_tab[FALL_N + 1];
static int fall_ready;
static void fall_init(void) {
    for (int i = 0; i <= FALL_N; i++) { float f = 1 - sqrtf((float)i / FALL_N); fall_tab[i] = (uint16_t)(f * f * 4095 + 0.5f); }
    fall_ready = 1;
}

// Radial glow: k at the centre falling to 0 at radius r. The hot loop of the library, so: no square root per
// pixel, whole-number light, only the rows and columns inside the circle, and a radius cut down to where the
// glow still adds at least one level.
void pp_glow(float x, float y, float r, px_col c, float k) {
    k *= light_k;
    if (r < 1 || k <= 0.004f) return;
    int cmax = px_cr(c);
    if (px_cg(c) > cmax) cmax = px_cg(c);
    if (px_cb(c) > cmax) cmax = px_cb(c);
    float kk = cmax * k;
    if (kk < 1) return; // adds less than one level anywhere
    if (!fall_ready) fall_init();
    TRACE_GLOW(x, y, r, c, k);
    const float cx = TX + x, cy = TY + y;
    // beyond this fraction of r the glow adds less than one level to every channel
    float reff = r * (1 - 1 / sqrtf(kk));
    if (reff < 0.5f) reff = 0.5f;
    const uint32_t KR = (uint32_t)(px_cr(c) * k * 64 + 0.5f), KG = (uint32_t)(px_cg(c) * k * 64 + 0.5f), KB = (uint32_t)(px_cb(c) * k * 64 + 0.5f);
    const float inv2 = (float)FALL_N / (r * r), reff2 = reff * reff;
    int y0 = (int)floorf(cy - reff), y1 = (int)ceilf(cy + reff);
    if (y0 < 0) y0 = 0;
    if (y1 > H - 1) y1 = H - 1;
    for (int sy = y0; sy <= y1; sy++) {
        float dy = sy + 0.5f - cy, dy2 = dy * dy, rem = reff2 - dy2;
        if (rem <= 0) continue;
        float half = sqrtf(rem);
        int x0 = (int)ceilf(cx - half - 0.5f), x1 = (int)floorf(cx + half - 0.5f);
        if (x0 < 0) x0 = 0;
        if (x1 > W - 1) x1 = W - 1;
        if (x0 > x1) continue;
        touch(x0, sy);
        touch(x1, sy);
        uint16_t *crow = lt + (sy / LC) * LW * 3;
        float dx = x0 + 0.5f - cx;
        for (int sx = x0; sx <= x1; sx++, dx += 1.0f) {
            uint32_t w = fall_tab[(int)((dx * dx + dy2) * inv2)];
            uint16_t *row = crow + (sx / LC) * 3;
            row[0] = (uint16_t)(row[0] + (int)(((KR * w) >> 18) * 7282u >> 16)); // a ninth of the pixel's light
            row[1] = (uint16_t)(row[1] + (int)(((KG * w) >> 18) * 7282u >> 16));
            row[2] = (uint16_t)(row[2] + (int)(((KB * w) >> 18) * 7282u >> 16));
        }
    }
}

void pp_glow_line(float x0, float y0, float x1, float y1, float r, px_col c, float k) {
    if (r < 1 || k <= 0.004f) return;
    float ax = TX + x0, ay = TY + y0, bx = TX + x1, by = TY + y1, dx = bx - ax, dy = by - ay, L2 = dx * dx + dy * dy;
    if (L2 < 1e-9f) L2 = 1e-9f;
    int X0 = (int)floorf((ax < bx ? ax : bx) - r), X1 = (int)ceilf((ax > bx ? ax : bx) + r);
    int Y0 = (int)floorf((ay < by ? ay : by) - r), Y1 = (int)ceilf((ay > by ? ay : by) + r);
    if (X0 < 0) X0 = 0;
    if (Y0 < 0) Y0 = 0;
    if (X1 > W - 1) X1 = W - 1;
    if (Y1 > H - 1) Y1 = H - 1;
    for (int sy = Y0; sy <= Y1; sy++)
        for (int sx = X0; sx <= X1; sx++) {
            float px = sx + 0.5f, py = sy + 0.5f, u = px_clamp01(((px - ax) * dx + (py - ay) * dy) / L2);
            float ex = ax + dx * u - px, ey = ay + dy * u - py, d = sqrtf(ex * ex + ey * ey) / r;
            if (d >= 1) continue;
            float f = 1 - d;
            pp_add(sx, sy, c, f * f * k);
        }
}

void pp_glow_ring(float x, float y, float R, float r, px_col c, float k) {
    if (r < 1 || k <= 0.004f) return;
    float cx = TX + x, cy = TY + y, E = R + r;
    int y0 = (int)floorf(cy - E), y1 = (int)ceilf(cy + E), x0 = (int)floorf(cx - E), x1 = (int)ceilf(cx + E);
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > W - 1) x1 = W - 1;
    if (y1 > H - 1) y1 = H - 1;
    for (int sy = y0; sy <= y1; sy++)
        for (int sx = x0; sx <= x1; sx++) {
            float d = fabsf(hypotf(sx + 0.5f - cx, sy + 0.5f - cy) - R) / r;
            if (d >= 1) continue;
            float f = 1 - d;
            pp_add(sx, sy, c, f * f * k);
        }
}

void pp_solid(float x, float y, float r, px_col c) {
    if (r < 0.6f) { pp_px(x, y, c); return; }
    float cx = TX + x, cy = TY + y, r2 = r * r;
    for (int sy = (int)floorf(cy - r); sy <= (int)ceilf(cy + r); sy++) {
        float dy = sy + 0.5f - cy, s2 = r2 - dy * dy;
        if (s2 < 0) continue;
        float s = sqrtf(s2);
        for (int sx = (int)ceilf(cx - s - 0.5f); sx <= (int)floorf(cx + s - 0.5f); sx++) pp_put(sx, sy, c, 1);
    }
}

void pp_soft(float x, float y, float r, px_col c, float a) {
    if (a <= 0.004f) return;
    if (r < 0.5f) { pp_blend(x, y, c, a); return; }
    float cx = TX + x, cy = TY + y, r2 = r * r;
    for (int sy = (int)floorf(cy - r); sy <= (int)ceilf(cy + r); sy++) {
        float dy = sy + 0.5f - cy, s2 = r2 - dy * dy;
        if (s2 < 0) continue;
        float s = sqrtf(s2);
        for (int sx = (int)ceilf(cx - s - 0.5f); sx <= (int)floorf(cx + s - 0.5f); sx++) pp_blendpx(sx, sy, c, a);
    }
}

#ifdef PX_TRACE
// For the tests that compare with the original: logs a glow the way the original's per-pixel adds would.
static void trace_glow(float x, float y, float r, px_col c, float k) {
    if (!px_trace_file) return;
    float cx = TX + x, cy = TY + y;
    int x0 = (int)floorf(cx - r), x1 = (int)ceilf(cx + r), y0 = (int)floorf(cy - r), y1 = (int)ceilf(cy + r);
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > W - 1) x1 = W - 1;
    if (y1 > H - 1) y1 = H - 1;
    for (int sy = y0; sy <= y1; sy++) {
        float dy = (sy + 0.5f - cy) / r;
        for (int sx = x0; sx <= x1; sx++) {
            float dx = (sx + 0.5f - cx) / r, d = dx * dx + dy * dy;
            if (d >= 1) continue;
            float f = 1 - sqrtf(d);
            fprintf(px_trace_file, "A %d %d %06x %.3f\n", sx, sy, c & 0xFFFFFF, f * f * k);
        }
    }
}
#endif
