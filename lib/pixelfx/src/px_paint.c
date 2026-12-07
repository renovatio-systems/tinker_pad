// Painter shapes for the effects (see px_paint.h).
#include "px_paint.h"

#include <math.h>

// ---- constant colour circle / disc / ring / arc ---------------------------------------------------
typedef struct { float cx, cy, r, w, r0; px_col c; float a; float a0, a1, span; } shape_t;

static px_col circle_shader(float x, float y, pp_out *o, void *ctx) {
    const shape_t *s = ctx;
    float dx = x - s->cx, dy = y - s->cy;
    if (dx * dx + dy * dy > s->r * s->r) return 0;
    o->a = 1;
    return s->c;
}

void pp_circle_c(float cx, float cy, float r, px_col c) {
    if (r < 0.6f) { pp_dot(cx, cy, c, 1); return; }
    shape_t s = {.cx = cx, .cy = cy, .r = r, .c = c};
    pp_shade(cx - r, cy - r, cx + r, cy + r, circle_shader, &s);
}

// A translucent disc is blended, pixel by pixel, the way the original's disc() does it.
void pp_disc_c(float cx, float cy, float r, px_col c, float a) {
    if (r < 0.5f) { pp_blend(cx, cy, c, a); return; }
    int x0 = (int)floorf(cx - r), x1 = (int)ceilf(cx + r), y0 = (int)floorf(cy - r), y1 = (int)ceilf(cy + r);
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
            if (dx * dx + dy * dy > r * r) continue;
            pp_blend((float)x, (float)y, c, a); // the local cell (x, y), as the original blends it
        }
}

static px_col ring_shader(float x, float y, pp_out *o, void *ctx) {
    const shape_t *s = ctx;
    float dx = x - s->cx, dy = y - s->cy, d2 = dx * dx + dy * dy;
    if (d2 > s->r * s->r || d2 < s->r0 * s->r0) return 0;
    o->a = s->a;
    return s->c;
}

void pp_ring_c(float cx, float cy, float r, float w, px_col c, float a) {
    float r0 = fmaxf(0, r - w);
    shape_t s = {.cx = cx, .cy = cy, .r = r, .r0 = r0, .c = c, .a = a};
    pp_shade(cx - r, cy - r, cx + r, cy + r, ring_shader, &s);
}

static px_col arc_shader(float x, float y, pp_out *o, void *ctx) {
    const shape_t *s = ctx;
    float dx = x - s->cx, dy = y - s->cy, d = sqrtf(dx * dx + dy * dy);
    if (d > s->r) return 0;
    float ang = atan2f(dy, dx) - s->a0;
    ang -= floorf(ang / (2 * (float)M_PI)) * 2 * (float)M_PI;
    if (ang > s->span) return 0;
    if (d < s->r - s->w) return 0;
    o->a = s->a;
    return s->c;
}

void pp_arc_c(float cx, float cy, float r, float w, float a0, float a1, px_col c, float a) {
    shape_t s = {.cx = cx, .cy = cy, .r = r, .w = w, .a0 = a0, .span = a1 - a0, .c = c, .a = a};
    pp_shade(cx - r, cy - r, cx + r, cy + r, arc_shader, &s);
}

// ---- sparkle (sim.js) ---------------------------------------------------------------------------
static const int CROSS_X[4] = {1, -1, 0, 0}, CROSS_Y[4] = {0, 0, 1, -1};
static const int DIAG_X[4] = {1, 1, -1, -1}, DIAG_Y[4] = {1, -1, 1, -1};

void pp_sparkle(float x, float y, float arm, px_col c, px_col tip, float k) {
    int n = (int)roundf(arm);
    if (n < 1) return;
    int X = (int)floorf(x), Y = (int)floorf(y);
    for (int d = 1; d <= n; d++) {
        px_col cc = d > n * 0.6f ? tip : c;
        for (int i = 0; i < 4; i++) pp_px((float)(X + CROSS_X[i] * d), (float)(Y + CROSS_Y[i] * d), cc);
    }
    if (n >= 3) for (int i = 0; i < 4; i++) pp_px((float)(X + DIAG_X[i]), (float)(Y + DIAG_Y[i]), c);
    if (n >= 6) for (int i = 0; i < 4; i++) pp_px((float)(X + DIAG_X[i] * 2), (float)(Y + DIAG_Y[i] * 2), tip);
    pp_px((float)X, (float)Y, PX_WHITE);
    pp_glow(x, y, 4 + n * 2, c, k);
}
