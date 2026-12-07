// Painter shapes and easings the explosions and the other effects use, on top of the core painter (px_core.h).
// A C port of the matching methods of pixelfx/core/painter.js and the helpers of pixelfx/core/sim.js and math.js
// (Patch, MIT). Coordinates are local to the effect, as in the original.
#ifndef PX_PAINT_H
#define PX_PAINT_H

#include <math.h>

#include "px_core.h"

// A filled circle of radius r (opaque), a translucent disc, and a ring from r - w to r, all in one colour.
void pp_circle_c(float cx, float cy, float r, px_col c);
void pp_disc_c(float cx, float cy, float r, px_col c, float a);
void pp_ring_c(float cx, float cy, float r, float w, px_col c, float a);
// The band of a ring from angle a0 to a1 (radians), radius r - w to r.
void pp_arc_c(float cx, float cy, float r, float w, float a0, float a1, px_col c, float a);
// A sparkle: a little four-armed star with a white heart and a glow (sim.js sparkle()).
void pp_sparkle(float x, float y, float arm, px_col c, px_col tip, float k);

static inline float px_ease_in_cubic(float t) { return t * t * t; }
static inline float px_ease_in_back(float t, float s) {
    if (t <= 0) return 0;
    if (t >= 1) return 1;
    return (s + 1) * t * t * t - s * t * t;
}
static inline float px_ease_out_quad(float t) { return 1 - (1 - t) * (1 - t); }
static inline float px_ease_in_out_cubic(float t) { return t < 0.5f ? 4 * t * t * t : 1 - powf(-2 * t + 2, 3) / 2; }
static inline float px_ease_out_quart(float t) { float u = 1 - t; return 1 - u * u * u * u; }

#endif
