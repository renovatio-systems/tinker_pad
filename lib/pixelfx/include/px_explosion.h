// Shared by the explosions: fireballs, rocks, scorch, the rolling fireball and the rising column, craters and domes, and
// the soft pools and hazes. A C port of pixelfx/fx/explosions/_lib.js (Patch, MIT; the fireballs, rocks and scorch are
// adapted from Sprite Fusion's open-source explosion, MIT, Copyright (c) 2026 Hugo Duprez).
#ifndef PX_EXPLOSION_H
#define PX_EXPLOSION_H

#include "px_core.h"
#include "px_sim.h"

#define PX_PLUME_MAX 64
#define PX_COLUMN_MAX 128

// a fire ramp of 9 steps from an 8-colour palette (dark to bright), and a heat ramp of 10 (the fire ramp, then cinders)
void px_fire_ramp(const px_col F[8], px_col out[9]);
void px_heat_ramp(const px_col FR[9], px_col out[10]);


typedef struct { px_col light, body, shade, dust; } px_stone_t;
px_stone_t px_stone(px_col c);
// a rock (a debris bit): a lit side, a shaded side, an outline; molten when b->heat > 0
void px_rock(const px_bit *b, const px_stone_t *st, const px_col *FR);

// the floor under a blast: a burn that spreads out in a blink and cools through the heat ramp HR (n steps) to soot
void px_scorch(const px_col *HR, int n, float t, float rx0, float cool, float fade, int rows);

// an updraft column at x (see draft() in _lib.js)
void px_draft(px_particles *ps, float dt, float x, float top, float w, float up, float squeeze, float pull, float low, float reach, float k);
// soft particles fade out near the sides x0 and x1 (and the bottom y1)
void px_fade_edges(px_particles *ps, float x0, float x1, float w, float y1);

// soft light on the floor (an ellipse rx by ry), a translucent ellipse
void px_pool(float x, float y, float rx, float ry, px_col c, float k);
void px_haze(float x, float y, float rx, float ry, px_col c, float a);
// the same with the colour and the alpha each a function of d (0 centre .. 1 rim)
typedef px_col (*px_haze_col)(float d, void *ctx);
typedef float (*px_haze_alpha)(float d, void *ctx);
void px_haze_fn(float x, float y, float rx, float ry, px_haze_col cfn, px_haze_alpha afn, void *ctx);
// light hugging the upper half of a circle of radius R at (x, y), falling off over w; box: x0, y0, x1, y1 (local)
void px_glow_dome(float x, float y, float R, float w, px_col c, float k, float x0, float y0, float x1, float y1);
// a hemisphere of white-hot air on the floor
void px_dome(const px_col F[8], float x, float r, float k);
// a crater in the floor: E is an earth ramp of n >= 5 steps
void px_crater(const px_col *E, int n, float x, float r, float k, float a);

// a lobe of a billowing cloud (see lobe() in _lib.js); FR fire ramp (9), SM smoke ramp (light to dark)
void px_lobe(float x, float y, float r, const px_col *FR, int nfr, const px_col *SM, int nsm, float fire, float glow, float a, float z, int dark, int style);

// a rolling fireball: lobes ride a vortex ring (see Plume in _lib.js)
typedef struct {
    float x, y, rise, tau, drift, tube[2], ring[2], grow, swell, spin, spinTau, heat, cool, under, tilt, squash, fade[2], glow, spread;
    int n, style, inner, hollow;
    float size[2];
    // state
    float t, roll;
    px_rng *R;
    // the rim frays (fray [t0, rate, t1] in _lib.js): late on, lobes on the outside shed puffs through on_fray
    int has_fray;
    float fray_t0, fray_rate, fray_t1;
    void (*on_fray)(void *ctx, float x, float y, float r, float ux, float uy);
    void *fray_ctx;
    struct { float th, ph, j, s, h, dx, dy, f, gv; } lobes[PX_PLUME_MAX];
} px_plume_t;
// the defaults of Plume in _lib.js: call before setting the caller's own fields, then px_plume_init for the lobes
void px_plume_defaults(px_plume_t *p);
void px_plume_init(px_plume_t *p, px_rng *R);
void px_plume_update(px_plume_t *p, float dt);
// the draw: FR fire ramp, SM smoke ramp, and mid() is drawn between the far and near lobes (or NULL)
void px_plume_draw(px_plume_t *p, const px_col FR[9], const px_col *SM, int nsm, void (*mid)(void *), void *ctx);
// the centre and radii of its shape at its time
void px_plume_shape(const px_plume_t *p, float t, float *x, float *y, float *tube, float *ring, float *g);
float px_plume_hot(const px_plume_t *p);
float px_plume_ember(const px_plume_t *p);

// a ring from r - w to r, coloured c, with per-pixel alpha alpha(v, angle, ctx) (v: 0 inner to 1 outer)
typedef float (*px_ring_alpha)(float v, float ang, void *ctx);
void px_ring_fa(float cx, float cy, float r, float w, px_col c, px_ring_alpha alpha, void *ctx);

// the particles of one layer with the grit drawn as dirt in flight (streaks with a darker tail, or chips); back: no grit
void px_dirt(const px_particles *ps, int back);

// an ellipse coloured by fn(d, angle) with alpha a (the painter's ellipse, with its alpha)
typedef px_col (*px_ell_fn)(float d, float ang, void *ctx);
void px_ellipse(float cx, float cy, float rx, float ry, px_ell_fn fn, void *ctx, float a);

// a rising column of lobes (see Column in _lib.js)
typedef struct { float y, x, s, ph, a, v; } px_col_lobe;
typedef struct {
    float w, foot, speed, sway, fade, size[2];
    int n, style;
    px_rng *R;
    float t, acc;
    int nl;
    px_col_lobe lobes[PX_COLUMN_MAX];
} px_column_t;
void px_column_init(px_column_t *c, px_rng *R, int n, float speed, float size0, float size1, float w, float foot, int style);
void px_column_update(px_column_t *c, float dt, float top, float feed);
void px_column_draw(px_column_t *c, float top, const px_col FR[9], const px_col *SM, int nsm, float fire, float glow);

// a burning thing's trail (see trail() in _lib.js): pts oldest first, each (x, y, t)
typedef struct { float x, y, t; } px_trail_pt;
void px_trail(const px_trail_pt *pts, int n, float t, const px_col FR[9], const px_col *SM, int nsm, float life, float w, float heat);

#endif
