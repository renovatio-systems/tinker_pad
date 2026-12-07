// Shapes the effects share: lightning bolts and their forks (pixelfx/core/shapes.js), and the cull that drops particles
// outside the canvas (pixelfx/fx/explosions/_lib.js). A C port (Patch, MIT).
#ifndef PX_SHAPES_H
#define PX_SHAPES_H

#include "px_core.h"
#include "px_sim.h"

typedef struct { float x, y; } px_pt;
#define PX_BOLT_MAX 33 // depth 5 gives 2^5 + 1 points

// A jagged path from (x0, y0) to (x1, y1): depth rounds of midpoints pushed off the line by up to jag of its length.
// Writes the points to out (at least PX_BOLT_MAX of them) and returns how many.
int px_bolt(px_rng *r, float x0, float y0, float x1, float y1, float jag, int depth, px_pt *out);

// Forks off a path: count branches, each up to len px long, depth 3. Writes them to out: count rows of PX_BOLT_MAX points
// (only the first 9 of a row are used), and returns the number of points in each.
int px_forks(px_rng *r, const px_pt *path, int npath, int count, float len, float jag, float spread, px_pt out[][PX_BOLT_MAX], int *nout);

// Drops the particles outside the box x0 .. x1, y0 .. y1 (local px).
void px_ps_cull(px_particles *ps, float x0, float y0, float x1, float y1);

#endif
