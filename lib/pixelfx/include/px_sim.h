// Simulated particles, debris and lights for the effects that want real physics: sparks that bounce off the floor,
// rocks that tumble and settle, smoke that swells and thins, lights that flare and die. A C port of
// pixelfx/core/sim.js (Patch, MIT; adapted from Hugo Duprez's open-source pixel art VFX, MIT, Copyright (c) 2026
// Hugo Duprez). Units are effect pixels and seconds.
// Parts adapted from Sprite Fusion's open-source pixel art VFX (https://www.spritefusion.com/pixel-art-vfx),
// MIT License, Copyright (c) 2026 Hugo Duprez.
#ifndef PX_SIM_H
#define PX_SIM_H

#include "px_core.h"

#define PX_GRAVITY 950.0f

typedef enum { PK_SPARK, PK_MOTE, PK_STREAK, PK_FLAKE, PK_VAPOUR, PK_DUST, PK_STAR, PK_EMBER, PK_SMOKE, PK_FIRE, PK_BRAND, PK_GRIT } px_kind;
enum { PF_SMOKES = 1, PF_BIG = 2, PF_BACK = 4 }; // a FIRE puff leaves smoke when it dies; bigger, slower smoke; draw behind

typedef struct {
    uint8_t k, flag;
    float x, y, vx, vy, life, max, size, seed, delay;
    px_col col;
} px_particle;

#define PX_MAX_PARTICLES 640
typedef struct {
    px_rng R;
    px_particle list[PX_MAX_PARTICLES];
    int n;
    float t;
    px_col sparks[4];           // head .. tail colours for SPARK and EMBER
    float ground;               // the floor's y (sparks and debris bounce on it)
    void (*on_land)(float x, float y); // a BRAND hit the floor
} px_particles;

// One particle system is shared by the effects that simulate, because only one plays at a time.
extern px_particles px_ps_shared;
void px_ps_init(px_particles *ps, uint32_t seed, float ground, const px_col sparks[4]);
// delay: seconds before it appears; col 0 lets FIRE and SMOKE use their own ramps.
void px_ps_spawn(px_particles *ps, px_kind k, float x, float y, float vx, float vy, float life, px_col col, float size, float delay, int flag);
void px_ps_update(px_particles *ps, float dt);
// Draws the particles of one layer ("back": soft kinds and BACK-flagged; front: the rest) without the FIRE puffs,
// which px_sim_draw() recolours down the effect's own ramp.
void px_ps_draw(const px_particles *ps, int back_layer);
// the same, leaving out every particle of kind skip (pass -1 to leave out none)
void px_ps_draw_except(const px_particles *ps, int back_layer, int skip);
// Draws everything in the original order: smoke and back particles, then the flames, then sparks and the rest.
// layer: 0 back, 1 front (a particle system is drawn in both layers by the effect).
void px_sim_draw(const px_particles *ps, const px_col *H, int front);

// Rigid debris that tumbles, bounces and settles (the chunk kind).
typedef struct { float x, y, vx, vy, a, va, s, g, drag, bounce, life, max, heat, pvy; uint8_t rest, dusted, shard, thud; px_col col; uint32_t id; } px_bit; // heat: 0..1, a molten rock; shard: a thin bit in col
#define PX_MAX_BITS 48
typedef struct { px_bit list[PX_MAX_BITS]; int n; float ground; } px_bits;
void px_bits_init(px_bits *b, float ground);
void px_bits_add(px_bits *b, float x, float y, float vx, float vy, float g, float drag, float bounce, float life, float a, float va, float s);
void px_bits_update(px_bits *b, float dt);
// the thin shards (a line of dots, a white tip) of the bits flagged shard
void px_bits_draw_shards(const px_bits *b);

// Lights that flare and die.
typedef struct { float x, y, r, k, life, max; px_col color; } px_light;
typedef struct { px_light list[8]; int n; } px_lights;
void px_lights_add(px_lights *l, float x, float y, float r, px_col color, float k, float life);
void px_lights_update(px_lights *l, float dt);
void px_lights_draw(const px_lights *l);

// Little fires burning where something landed.
typedef struct { float x, y, life, max, acc, power; } px_blaze;
typedef struct { px_particles *ps; px_blaze list[24]; int n; } px_blazes;
void px_blazes_add(px_blazes *b, float x, float y, float life, float power);
void px_blazes_update(px_blazes *b, float dt);
void px_blazes_draw_back(const px_blazes *b);

// A ring on a tilted plane (sy squashes it), thickness th inward, alpha k, coloured by depth through the band
// with ramp (dark to bright, 4 colours). half: 0 the whole ring, 1 the far half, 2 the near half.
void px_band(float cx, float cy, float r, float sy, float th, float k, const px_col ramp[4], int half, int hot);
// An 8-ray flare, ramp dark to bright (4 colours).
// ramp: n steps, dark to bright; the far ray colours come from the second and third from the top (as in sim.js).
void px_flare(float x, float y, float L, float k, const px_col *ramp, int n);
// A filled disc, coloured c (the circle of the original).
void pp_circle(float cx, float cy, float r, px_col c);

static inline float px_ease_out_cubic(float t) { float u = 1 - t; return 1 - u * u * u; }
static inline float px_ease_in_quad(float t) { return t * t; }
static inline float px_ease_out_back(float t, float s) {
    if (t <= 0) return 0;
    if (t >= 1) return 1;
    float u = t - 1;
    return 1 + (s + 1) * u * u * u + s * u * u;
}
static inline px_col px_scale(px_col c, float k) { return px_rgbf(px_cr(c) * k, px_cg(c) * k, px_cb(c) * k); }

#endif
