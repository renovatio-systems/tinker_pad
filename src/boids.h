/*
 * boids.h - flock of swallows and school of fish (C port for microcontrollers)
 *
 * Ported from the Godot 4.6 project in SpriteCook's article
 * "How to add flocks of birds and schools of fish to a 2D game with boids"
 * https://www.spritecook.ai/blog/boids-flocking-birds-fish-2d-game
 * (flock.gd, facing.gd, lake.gd). Same rules, numbers and random draws.
 * NOTE: the original project ships without a license file; check with
 * SpriteCook before redistributing this port.
 *
 * Units: lake pixels (480 x 268 scene, y down), seconds, fixed 60 Hz tick.
 * No allocation. Uses float by default (single-precision FPU on RP2350 /
 * Cortex-M4F/M33); build with -DBOIDS_DOUBLE=1 to match Godot bit-for-bit.
 */
#ifndef BOIDS_H
#define BOIDS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#if defined(BOIDS_DOUBLE) && BOIDS_DOUBLE
typedef double breal;
#else
typedef float breal;
#endif

#define BOIDS_MAX 50          /* largest flock (the lake has 24 birds and up to 50 fish) */
#define BOIDS_DT  ((breal)(1.0 / 60.0))

typedef struct {
    int   count;
    uint32_t seed;
    breal radius, sep_radius;
    breal w_sep, w_ali, w_coh, w_goal, w_avoid, w_flee;
    breal vmin, vmax, acc;
    breal slack, wander, lag;
    breal period, cx, a, cy, b, c;
    breal margin, left, right, top, bottom;
    breal flee_radius, flee_down;
    breal lead_r;                 /* with lead_on: how far from the leader each one stays */
} boids_cfg_t;

typedef struct {
    const boids_cfg_t *cfg;
    int n;
    breal px[BOIDS_MAX], py[BOIDS_MAX], vx[BOIDS_MAX], vy[BOIDS_MAX];
    breal ax[BOIDS_MAX], ay[BOIDS_MAX];
    breal top[BOIDS_MAX], space[BOIDS_MAX], lag[BOIDS_MAX];
    breal wob_k[BOIDS_MAX], wob_px[BOIDS_MAX], wob_py[BOIDS_MAX];
    uint8_t scared[BOIDS_MAX];
    /* facing.gd */
    uint8_t left[BOIDS_MAX];
    int16_t since[BOIDS_MAX];
    int8_t  pitch[BOIDS_MAX];     /* -1 nose up, 0 level, 1 nose down (y is down) */
    /* threat to flee from */
    uint8_t threat_on;
    breal threat_x, threat_y;
    uint64_t rand;
    /* Added for the game (the original has none of this; the defaults leave the sim unchanged) */
    uint8_t alive[BOIDS_MAX];     /* 0 = gone: not simulated, not drawn */
    uint8_t dive[BOIDS_MAX];      /* 1 = the game flies this one by hand (it sets vx, vy) */
    uint8_t lead_on;              /* 1 = follow the leader point instead of the orbit */
    breal lead_x, lead_y, lead_vx, lead_vy;
} flock_t;

typedef struct {
    flock_t birds, fish;
    breal t;
} lake_t;

extern const boids_cfg_t BOIDS_BIRDS, BOIDS_FISH;

void flock_init(flock_t *f, const boids_cfg_t *cfg, breal t0);
void flock_step(flock_t *f, breal t, breal dt);
void facing_update(flock_t *f);

void lake_init(lake_t *l, breal t0, const boids_cfg_t *bird_cfg);
void lake_step(lake_t *l, breal dt);

/* Water surface and soft floor of the scene, lake pixels. */
#define LAKE_W        480
#define LAKE_H        268
#define LAKE_SURFACE  173

#ifdef __cplusplus
}
#endif
#endif
