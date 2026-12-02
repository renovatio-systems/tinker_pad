// Shared by the fire effects: flame tongues, licks, flame puffs that cool into smoke, embers and sparks,
// with their motion in closed form so a looping effect can be drawn from t alone and stay seamless.
// A C port of pixelfx/fx/fire/_lib.js (Patch, MIT; the recipes are adapted from Sprite Fusion's open-source
// fire, MIT, Copyright (c) 2026 Hugo Duprez).
#ifndef PX_FIRE_H
#define PX_FIRE_H

#include <stddef.h>

#include "px_core.h"

// The fire palette, hot first: H[0] white .. H[8] smouldering.
extern const px_col px_fire_hot[9];

// A noise function bound to an effect and a moment: N(rate, seed, off) is px_nl(D, t, rate, seed, off).
typedef struct { float D, t, k; } px_N; // k scales every rate (1 normally)
static inline float px_N_at(const px_N *n, float rate, int seed, float off) { return px_nl(n->D, n->t, rate * n->k, seed, off); }

// A layer of a flame: [width share, height share, step of the hot-first ramp].
typedef struct { float w, h; int ri; } px_layer;
extern const px_layer PX_LAYERS[4], PX_BIG_LAYERS[6], PX_BACK_LAYERS[4];

// Seamless particles for a loop D seconds long: `count` particles, each born at its own phase and reborn every
// D. make(r, i, q) fills in particle i from its own rng (the same every frame); q's first member must be a
// float `life` (which may be longer than D). draw(q, age, i, ctx) is called for every live copy.
typedef void (*px_make_fn)(px_rng *r, int i, void *q);
typedef void (*px_live_fn)(const void *q, float age, int i, void *ctx);
void px_looped(float t, float D, int count, int seed, size_t qsize, px_make_fn make, px_live_fn draw, void *ctx);

void px_flame_tongue(float x, float y, float h, float w, float sx, const px_N *N, int n, const px_col *H,
                     const px_layer *layers, int nlayers, float jit, float wob);
void px_flame_blade(float x, float y, float ux, float uy, float len, float w, float bend, const px_N *N, int n,
                    const px_col *H, const px_layer *layers, int nlayers, float jit, float wob);
void px_fire_puff(float x, float y, float k, float size, float frac, const px_col *H, float glowK, float tx, float ty);
void px_lick(float x, float y, float k, float s, const px_col *H);
void px_smoke_puff(float x, float y, float k, float size, px_col col, int big, float aMul);
void px_ember(float x, float y, float k, float size, const px_col *cols, float ph);
void px_spark(float x, float y, float vx, float vy, float k, const px_col *cols);
void px_floor_light(float x, float y, float rx, float ry, px_col c, float k);

// Where a body is t seconds after launch from (x, y) at (vx, vy), under acceleration (ax, ay) px/s^2 and linear
// drag kx, ky (1/s): out = {x, y, vx, vy}.
void px_drift(float x, float y, float vx, float vy, float t, float ax, float ay, float kx, float ky, float out[4]);
// A spark's flight: falls, drags, and bounces off the floor at y = floor.
void px_spark_at(float x, float y, float vx, float vy, float t, float floor, float out[4]);

// A fire for loops, drawn from t alone (see _lib.js burn()).
typedef struct {
    const px_col *H;
    float D;
    int S;
    float x, y, height, lean, spread, glow, glowR, wind;
    float puffs, licks, smoke, embers; // per second
    float smokeSize, smokeLife0, smokeLife1;
    void (*mid)(float fl, void *ctx); // called after the tongues, before what flies off them
    void *mid_ctx;
} px_burn_t;
typedef struct { float dx, y, h, w; int back; float env; int n; } px_tongue_t;
void px_burn_defaults(px_burn_t *o);
void px_burn(float t, const float (*T)[5], int nT, const px_burn_t *o);

#endif
