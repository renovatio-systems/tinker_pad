// pixelfx core: numbers, colours and a painter, for the effects in lib/pixelfx. A C port of the engine in
// pixelfx (Patch, MIT: https://github.com/patch-gg/pixelfx; parts adapted from Hugo Duprez's open-source
// pixel art VFX, MIT). The random numbers and noise use the same integer hashes as the original, so an
// effect with the same seed draws the same picture.
#ifndef PX_CORE_H
#define PX_CORE_H

#include <math.h>
#include <stdint.h>

#define PX_TAU 6.28318530717958647692f
#define PX_PI  3.14159265358979323846f

// ---- numbers -----------------------------------------------------------------------------
static inline float px_clamp(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static inline float px_clamp01(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
static inline float px_lerp(float a, float b, float t) { return a + (b - a) * t; }
static inline float px_round(float x) { return floorf(x + 0.5f); } // like Math.round: halves go up
static inline float px_wrap(float x, float m) { x = fmodf(x, m); return x < 0 ? x + m : x; }
static inline float px_seg(float t, float t0, float t1) { return px_clamp01((t - t0) / (t1 - t0)); }
static inline float px_smooth(float e0, float e1, float x) { float t = px_seg(x, e0, e1); return t * t * (3 - 2 * t); }
static inline float px_sq(float x) { return x * x; }

uint32_t px_hash1(int a);
uint32_t px_hash2(int a, int b);
uint32_t px_hash3(int a, int b, int c);
// A hash as a number in [0, 1). Taken from the top 24 bits and scaled in single precision: the board has no double
// precision hardware, and a double divide costs about a hundred cycles.
static inline float px_unit(uint32_t h) { return (float)(h >> 8) * (1.0f / 16777216.0f); }
static inline float px_rand1(int a) { return px_unit(px_hash1(a)); }
static inline float px_rand2(int a, int b) { return px_unit(px_hash2(a, b)); }
static inline float px_rand3(int a, int b, int c) { return px_unit(px_hash3(a, b, c)); }

// A seeded random generator (mulberry32), the same sequence as the original's Rng.
typedef struct { uint32_t s; } px_rng;
px_rng px_rng2(int a, int b);            // rng(a, b)
px_rng px_rng3(int a, int b, int c);     // rng(a, b, c)
px_rng px_rng_seed(uint32_t seed);       // new Rng(seed)
float px_next(px_rng *r);                // 0 .. 1
static inline float px_range(px_rng *r, float a, float b) { return a + (b - a) * px_next(r); }
static inline int px_int(px_rng *r, int a, int b) { return (int)floorf(px_range(r, (float)a, (float)b + 1)); }
static inline int px_chance(px_rng *r, float p) { return px_next(r) < p; }
static inline float px_sign(px_rng *r) { return px_next(r) < 0.5f ? -1.0f : 1.0f; }

float px_noise(float x, int seed);                  // smooth value noise, -1 .. 1
float px_pnoise(float x, int period, int seed);     // the same, repeating every `period` cells
// Noise for a loop D seconds long: wobbles about `rate` times a second and is the same at tt and tt + D.
// D = 0 for one-shots (plain noise).
float px_nl(float D, float tt, float rate, int seed, float off);

// ---- colours -----------------------------------------------------------------------------
// A colour is 0xFFRRGGBB. 0 means "no colour": drawing it does nothing.
typedef uint32_t px_col;
#define PX_RGB(r, g, b) ((px_col)(0xFF000000u | ((uint32_t)(r) << 16) | ((uint32_t)(g) << 8) | (uint32_t)(b)))
#define PX_HEX(v) ((px_col)(0xFF000000u | (uint32_t)(v)))   // PX_HEX(0xff8a2a)
#define PX_WHITE PX_HEX(0xFFFFFF)
static inline int px_cr(px_col c) { return (int)((c >> 16) & 255); }
static inline int px_cg(px_col c) { return (int)((c >> 8) & 255); }
static inline int px_cb(px_col c) { return (int)(c & 255); }
static inline px_col px_rgbf(float r, float g, float b) {
    int ri = (int)(r < 0 ? 0 : r > 255 ? 255 : r), gi = (int)(g < 0 ? 0 : g > 255 ? 255 : g), bi = (int)(b < 0 ? 0 : b > 255 ? 255 : b);
    return PX_RGB(ri, gi, bi);
}
px_col px_mix(px_col a, px_col b, float t);

// ---- the canvas and the painter ----------------------------------------------------------
// An effect draws into a small canvas (its own pixels, not the screen's): a colour with an opacity for each
// pixel, plus a separate layer of light that is added on top when the canvas is put over a backdrop.
// Effects draw in local coordinates around their origin.
// The biggest canvas, in pixels, that the board holds (6 bytes a pixel). An effect bigger than this is not played (px_start
// leaves it out). The PC test build may set it higher with -DPX_CANVAS_MAX=...
#ifndef PX_CANVAS_MAX
#define PX_CANVAS_MAX 51240 // 244 x 210 (the meteor), the biggest the fire effects need
#endif

void pp_begin(int w, int h, int ox, int oy);      // clears the canvas, puts the origin at (ox, oy)
const uint16_t *pp_canvas(void);                  // w * h RGB565 colours
const uint8_t *pp_alpha(void);                    // w * h opacities, 0 = nothing
const uint8_t *pp_lightplane(void);               // w * h * 3 light, r g b
const int16_t *pp_row_min(void);                  // per row: the first column drawn on this frame (> max: none)
const int16_t *pp_row_max(void);                  // per row: the last column drawn on
int pp_w(void);
int pp_h(void);

void pp_put(int sx, int sy, px_col c, float a);   // canvas pixel, alpha by ordered dither
void pp_blendpx(int sx, int sy, px_col c, float a); // canvas pixel, true alpha
void pp_add(int sx, int sy, px_col c, float k);   // add light
void pp_px(float x, float y, px_col c);           // one opaque pixel at a local point
void pp_dot(float x, float y, px_col c, float a);
void pp_blend(float x, float y, px_col c, float a);
void pp_light(float x, float y, px_col c, float k);

// Colour for a shape that varies: given d (0 centre .. 1 rim) and the angle, return a colour (0 = skip).
typedef px_col (*pp_colfn)(float d, float ang, void *ctx);
// What a shader writes for a pixel: colour c (return value or out.c), alpha a, light colour l and light k.
typedef struct { px_col c; float a; px_col l; float k; } pp_out;
typedef px_col (*pp_shader)(float x, float y, pp_out *out, void *ctx);

void pp_shade(float x0, float y0, float x1, float y1, pp_shader fn, void *ctx);
void pp_rect(float x, float y, float w, float h, px_col c);
void pp_line(float x0, float y0, float x1, float y1, px_col c);
void pp_line_alpha(float x0, float y0, float x1, float y1, px_col c, float a);
typedef px_col (*pp_linefn)(float u, void *ctx);
void pp_line_fn(float x0, float y0, float x1, float y1, pp_linefn fn, void *ctx);
void pp_ellipse(float cx, float cy, float rx, float ry, pp_colfn fn, void *ctx);
void pp_ellipse_c(float cx, float cy, float rx, float ry, px_col c);
void pp_glow(float x, float y, float r, px_col c, float k);
void pp_glow_line(float x0, float y0, float x1, float y1, float r, px_col c, float k);
void pp_glow_ring(float x, float y, float R, float r, px_col c, float k);

// A solid disc and a translucent disc, straight in canvas space.
void pp_solid(float x, float y, float r, px_col c);
void pp_soft(float x, float y, float r, px_col c, float a);

#endif
