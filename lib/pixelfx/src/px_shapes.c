#include "px_shapes.h"

#include <math.h>

int px_bolt(px_rng *r, float x0, float y0, float x1, float y1, float jag, int depth, px_pt *out) {
    // pts starts as the two ends; each round puts a jagged midpoint between every pair of neighbours
    px_pt cur[PX_BOLT_MAX], next[PX_BOLT_MAX];
    int n = 2;
    cur[0] = (px_pt){x0, y0};
    cur[1] = (px_pt){x1, y1};
    for (int d = 0; d < depth; d++) {
        int m = 0;
        next[m++] = cur[0];
        for (int i = 1; i < n; i++) {
            float ax = cur[i - 1].x, ay = cur[i - 1].y, bx = cur[i].x, by = cur[i].y;
            float dx = bx - ax, dy = by - ay, L = hypotf(dx, dy);
            float off = (px_next(r) * 2 - 1) * jag * L;
            float Ls = L > 0 ? L : 1;
            next[m++] = (px_pt){(ax + bx) / 2 + (-dy / Ls) * off, (ay + by) / 2 + (dx / Ls) * off};
            next[m++] = cur[i];
        }
        n = m;
        for (int i = 0; i < n; i++) cur[i] = next[i];
    }
    for (int i = 0; i < n; i++) out[i] = cur[i];
    return n;
}

int px_forks(px_rng *r, const px_pt *path, int npath, int count, float len, float jag, float spread, px_pt out[][PX_BOLT_MAX], int *nout) {
    for (int k = 0; k < count; k++) {
        int i = 1 + (int)floorf(px_next(r) * (npath - 2));
        float x = path[i].x, y = path[i].y, px_ = path[i - 1].x, py = path[i - 1].y;
        // the random draws in the original's order: the side, then the turn, then the length
        float side = px_next(r) < 0.5f ? -1.0f : 1.0f;
        float turn = spread * (0.4f + 0.6f * px_next(r));
        float a = atan2f(y - py, x - px_) + side * turn;
        float l = len * (0.4f + 0.6f * px_next(r));
        nout[k] = px_bolt(r, x, y, x + cosf(a) * l, y + sinf(a) * l, jag, 3, out[k]);
    }
    return count;
}

void px_ps_cull(px_particles *ps, float x0, float y0, float x1, float y1) {
    int j = 0;
    for (int i = 0; i < ps->n; i++) {
        px_particle *q = &ps->list[i];
        if (q->x < x0 || q->x > x1 || q->y < y0 || q->y > y1) continue;
        ps->list[j++] = *q;
    }
    ps->n = j;
}
