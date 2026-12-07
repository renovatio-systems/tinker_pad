// Explosion helpers (see px_explosion.h).
// Parts adapted from Sprite Fusion's open-source pixel art VFX (https://www.spritefusion.com/pixel-art-vfx),
// MIT License, Copyright (c) 2026 Hugo Duprez.
#include "px_explosion.h"

#include <math.h>
#include <string.h>

#include "px_fire.h"
#include "px_paint.h"
#include "px_shapes.h"

static const px_col SOOT = PX_HEX(0x0d0a12), SOOT2 = PX_HEX(0x17121d), OUTLINE = PX_HEX(0x1a1422);

static float clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static float signf(float x) { return x > 0 ? 1 : x < 0 ? -1 : 0; }

// ---- ramps ---------------------------------------------------------------------------------------
void px_fire_ramp(const px_col F[8], px_col out[9]) {
    out[0] = F[7]; out[1] = F[6]; out[2] = F[5]; out[3] = F[4]; out[4] = F[3]; out[5] = F[2]; out[6] = F[1];
    out[7] = px_mix(F[1], F[0], 0.5f);
    out[8] = F[0];
}

void px_heat_ramp(const px_col FR[9], px_col out[10]) {
    for (int i = 0; i < 8; i++) out[i] = FR[i];
    out[8] = px_mix(FR[8], SOOT, 0.3f);
    out[9] = px_mix(FR[8], SOOT, 0.65f);
}

// ---- rocks ---------------------------------------------------------------------------------------
px_stone_t px_stone(px_col c) {
    px_stone_t s;
    s.light = px_mix(px_scale(c, 1.35f), PX_WHITE, 0.08f);
    s.body = c;
    s.shade = px_scale(c, 0.64f);
    s.dust = px_mix(px_scale(c, 1.2f), PX_RGB(150, 140, 150), 0.3f);
    return s;
}

typedef struct { const px_bit *b; const px_stone_t *st; const px_col *FR; float r, lx, ly, fade, heat; } rock_ctx;
static px_col rock_shader(float x, float y, pp_out *out, void *ctx) {
    const rock_ctx *c = ctx;
    const px_bit *b = c->b;
    float dx = x - b->x, dy = y - b->y, d = hypotf(dx * 1.15f, dy);
    if (d > c->r + 0.9f) return 0;
    out->a = c->fade;
    if (d > c->r) return OUTLINE;
    float lit = dx * c->lx + dy * c->ly;
    if (c->heat > 0.08f) {
        float g = c->heat * (1.1f - d / (c->r + 0.5f)) + (lit > 0.3f ? c->heat * 0.45f : 0);
        if (g > 0.5f) return c->FR[g > 1 ? 1 : g > 0.8f ? 2 : g > 0.62f ? 3 : 4];
        if (g > 0.32f) return c->FR[5];
    }
    return lit < -0.4f ? c->st->light : lit > 0.6f ? c->st->shade : c->st->body;
}

void px_rock(const px_bit *b, const px_stone_t *st, const px_col *FR) {
    float r = 0.6f + b->s * 0.75f, fade = fminf(1, b->life / 0.5f);
    float lx = cosf(b->a) * r * 0.4f, ly = sinf(b->a) * r * 0.4f, heat = b->heat;
    rock_ctx c = {b, st, FR, r, lx, ly, fade, heat};
    pp_shade(b->x - r - 1, b->y - r - 1, b->x + r + 1, b->y + r + 1, rock_shader, &c);
    if (heat > 0.05f) pp_glow(b->x, b->y, r * 2 + 3, FR[3], 0.32f * heat * fade);
}

// ---- scorch --------------------------------------------------------------------------------------
void px_scorch(const px_col *HR, int n, float t, float rx0, float cool, float fade, int rows) {
    if (fade <= 0) return;
    float rx = rx0 * fminf(1, t / 0.08f), ry = rows + 1.5f;
    for (int y = 0; y < rows; y++)
        for (int x = (int)floorf(-rx); x <= (int)ceilf(rx); x++) {
            float dx = (x + 0.5f) / rx, dy = (y + 0.5f) / ry, d = sqrtf(dx * dx + dy * dy);
            if (d > 1) continue;
            float k = px_rand2(x * 31 + y, 3), T = powf(clampf(1 - t / cool, 0, 1), 1.4f) * (1.25f - d) - k * 0.35f;
            float crack = (k > 0.88f && d < 0.85f) ? powf(clampf(1 - t / (cool * 2), 0, 1), 1.2f) * (1.15f - d) * 0.8f : 0;
            float H = fmaxf(T, crack);
            if (H > 0.06f) {
                int idx = (int)floorf((1 - fminf(1, H)) * (n - 1));
                px_col c = HR[idx < 0 ? 0 : idx > n - 1 ? n - 1 : idx];
                pp_dot((float)x, (float)y, c, fade);
                if ((x & 3) == 0 || crack > T) pp_glow(x + 0.5f, (float)y, 6, c, 0.18f * H * fade);
            } else {
                pp_dot((float)x, (float)y, d < 0.5f ? SOOT : SOOT2, (d < 0.95f - k * 0.3f ? 1 : 1 - d) * fade);
            }
        }
}

// ---- drafts, edges and pools ---------------------------------------------------------------------
static int lifts(px_kind k) { return k == PK_SMOKE || k == PK_DUST || k == PK_FIRE || k == PK_EMBER || k == PK_VAPOUR; }

void px_draft(px_particles *ps, float dt, float x, float top, float w, float up, float squeeze, float pull, float low, float reach, float k) {
    if (k <= 0) return;
    for (int i = 0; i < ps->n; i++) {
        px_particle *q = &ps->list[i];
        if (q->delay > 0 || !lifts(q->k) || q->y < top) continue;
        float dx = q->x - x, ax = fabsf(dx), u = ax / w;
        if (u < 1) {
            float f = (1 - u * u) * k;
            q->vy -= up * f * dt;
            q->vx -= dx * squeeze * f * dt;
        }
        if (pull && q->y > -low && ax > w * 0.4f && ax < reach) q->vx -= signf(dx) * pull * k * (1 - ax / reach) * dt;
    }
}

void px_fade_edges(px_particles *ps, float x0, float x1, float w, float y1) {
    int j = 0;
    for (int i = 0; i < ps->n; i++) {
        px_particle *q = &ps->list[i];
        int soft = q->k == PK_SMOKE || q->k == PK_DUST || q->k == PK_VAPOUR;
        if (soft) {
            float r = q->size * 1.65f, e = fminf((fminf(q->x - x0, x1 - q->x) - r) / w, (y1 - q->y - r) / 6);
            if (e <= 0) continue;
            if (e < 1) q->life = fminf(q->life, q->max * 0.42f * e);
        }
        ps->list[j++] = *q;
    }
    ps->n = j;
}

typedef struct { float x, y, rx, ry, k; px_col c; } pool_ctx;
static px_col pool_shader(float px, float py, pp_out *out, void *ctx) {
    const pool_ctx *c = ctx;
    float dx = (px - c->x) / c->rx, dy = (py - c->y) / c->ry, d = dx * dx + dy * dy;
    if (d >= 1) return 0;
    float f = 1 - sqrtf(d);
    out->l = c->c;
    out->k = f * f * c->k;
    return 0;
}

void px_pool(float x, float y, float rx, float ry, px_col c, float k) {
    if (k <= 0.004f || rx < 1 || ry < 0.5f) return;
    pool_ctx s = {x, y, rx, ry, k, c};
    pp_shade(x - rx, y - ry, x + rx, y + ry, pool_shader, &s);
}

// a translucent ellipse, blended cell by cell
void px_haze(float x, float y, float rx, float ry, px_col c, float a) {
    if (rx < 0.5f || ry < 0.5f) return;
    for (int py = (int)floorf(y - ry); py <= (int)ceilf(y + ry); py++)
        for (int px = (int)floorf(x - rx); px <= (int)ceilf(x + rx); px++) {
            float dx = (px + 0.5f - x) / rx, dy = (py + 0.5f - y) / ry, d2 = dx * dx + dy * dy;
            if (d2 > 1) continue;
            pp_blend((float)px, (float)py, c, a);
        }
}

typedef struct { float x, y, R, w, k, x0, y0, x1, y1; px_col c; } dome_glow_ctx;
static px_col glow_dome_shader(float px, float py, pp_out *out, void *ctx) {
    const dome_glow_ctx *g = ctx;
    float d = fabsf(hypotf(px - g->x, py - g->y) - g->R) / g->w;
    if (d >= 1) return 0;
    out->l = g->c;
    out->k = (1 - d) * (1 - d) * g->k;
    return 0;
}

void px_glow_dome(float x, float y, float R, float w, px_col c, float k, float x0, float y0, float x1, float y1) {
    if (k <= 0.004f || w < 1) return;
    dome_glow_ctx g = {x, y, R, w, k, x0, y0, x1, y1, c};
    float sx0 = fmaxf(x0, x - R - w), sy0 = fmaxf(y0, y - R - w), sx1 = fminf(x1, x + R + w), sy1 = fminf(y1, y + 0.5f);
    pp_shade(sx0, sy0, sx1, sy1, glow_dome_shader, &g);
}

void px_dome(const px_col F[8], float x, float r, float k) {
    float e = 1.4f / r;
    // a hemisphere: the orange rim, the hot body, the white core, shaded by how far out the pixel is
    for (int py = (int)floorf(-r - 1.5f); py <= (int)ceilf(0.5f); py++)
        for (int px = (int)floorf(x - r - 1.5f); px <= (int)ceilf(x + r + 1.5f); px++) {
            float cx = px + 0.5f, cy = py + 0.5f;
            float d = hypotf(cx - x, cy) / r;
            if (d > 1 + e) continue;
            px_col c = d > 1 ? F[2] : d > 0.8f ? (k > 0.45f ? F[6] : F[5]) : d > 0.5f ? (k > 0.45f ? PX_WHITE : F[6]) : k > 0.2f ? PX_WHITE : F[6];
            pp_px((float)px, (float)py, c);
        }
}

void px_crater(const px_col *E, int n, float x, float r, float k, float a) {
    if (k <= 0 || a <= 0) return;
    float rx = r * k, ry = fmaxf(1.5f, r * 0.17f * k);
    for (int py = -1; py <= (int)ceilf(ry) + 1; py++)
        for (int px = (int)floorf(-rx - 1); px <= (int)ceilf(rx + 1); px++) {
            float dx = (px + 0.5f) / rx, dy = (py + 0.5f - ry * 0.35f) / ry, d = sqrtf(dx * dx + dy * dy);
            if (d > 1.08f) continue;
            // the pit: darkest at its far side under the lit rim, the near wall a step lighter
            px_col c = d > 0.92f ? (dy < 0 ? E[n - 2] : E[2]) : dy < -0.2f ? E[0] : dy < 0.35f ? E[1] : E[2];
            pp_dot(x + px, (float)py, c, a);
        }
    // the lip: dirt heaped up either side, lit on top, and a scatter of loose earth
    for (int si = 0; si < 2; si++) {
        float s = si ? 1.0f : -1.0f;
        for (int i = 0; i < 9; i++) {
            float u = i / 8.0f;
            float rnd = px_rand2(i, si ? 3 : 4) < 0.4f ? 1 : 0;
            int h = (int)px_round(sinf((float)M_PI * u) * 2.2f * k + rnd * k);
            float hx = x + s * (rx * 0.82f + u * r * 0.55f);
            for (int j = 0; j <= h; j++) pp_dot(hx, (float)-j, j == h ? E[n - 2] : j == h - 1 ? E[3] : E[2], a);
        }
    }
    for (int i = 0; i < 26; i++) {
        float s = px_rand2(i, 7) < 0.5f ? -1.0f : 1.0f, d = rx * (1.05f + px_rand2(i, 8) * 1.4f), y = (float)((int)px_round(px_rand2(i, 9) * 3) - 1);
        if (px_rand2(i, 10) < k) pp_dot(x + s * d, y, px_rand2(i, 11) < 0.5f ? E[3] : E[2], a);
    }
}

// ---- lobes, plumes and columns -------------------------------------------------------------------
static px_col smoke_at(const px_col *SM, int nsm, int i) { return SM[i < 0 ? 0 : i >= nsm ? nsm - 1 : i]; }

void px_lobe(float x, float y, float r, const px_col *FR, int nfr, const px_col *SM, int nsm, float fire, float glow, float a, float z, int dark, int style) {
    if (r < 0.7f || a <= 0.01f) return;
    // z: -1 far .. 1 near; the far side sits a step darker
    int back = z < -0.35f ? 1 : 0;
    float rim = 1 - fminf(0.35f, 1.6f / r), seam = 1 - fminf(0.3f, 1.3f / r);
    float soft = 0.55f + 0.4f * (1 - fminf(1, a));
    int m = nsm, n = nfr;
    for (int py = (int)floorf(y - r); py <= (int)ceilf(y + r); py++)
        for (int px = (int)floorf(x - r); px <= (int)ceilf(x + r); px++) {
            float lx = px + 0.5f, ly = py + 0.5f;
            float dx = (lx - x) / r, dy = (ly - y) / r, d2 = dx * dx + dy * dy;
            if (d2 > 1) continue;
            float d = sqrtf(d2), nz = sqrtf(1 - d2), sky = -0.5f * dx - 0.66f * dy + 0.56f * nz;
            float v = fire * (1.32f - 0.78f * d) + 0.14f * sky * fire;
            px_col c = 0;
            float k = 0;
            int solid = 0;
            // D(i): the smoke ramp, offset by the back and dark steps
            #define D(i) smoke_at(SM, m, (i) + back + dark)
            if (v > 0.44f) {
                int i = (int)floorf((1.3f - v) * (n - 1) * 0.78f);
                if (i > n - 3) i = n - 3;
                if (i < 0) i = 0;
                if (d > seam) { i += 2; if (i > 6) i = 6; if (i < 4) i = 4; }
                else if (d > seam - 0.22f) { i += 1; if (i > n - 3) i = n - 3; }
                c = FR[i];
                k = 0.05f * fire;
                solid = 1;
            } else if (style) {
                float lam = -0.42f * dx - 0.78f * dy + 0.46f * nz;
                if (lam > 0.66f && d > 0.4f) c = D(0);
                else if (lam > 0.16f) c = D(1);
                else if (lam > -0.3f) c = D(2);
                else {
                    c = D(lam < -0.64f ? 4 : 3);
                    float g = glow * (0.6f + 0.4f * dy);
                    if (g > 0.55f) { c = FR[g > 0.8f ? 5 : 6]; k = 0.08f * g; }
                    else if (g > 0.34f) c = px_mix(c, FR[6], 0.6f);
                    else if (g > 0.16f) c = px_mix(c, FR[7], 0.45f);
                }
            } else {
                float g = glow * (0.82f * dy + 0.3f * nz);
                if (g > 0.45f) { c = FR[g > 0.66f ? 4 : 5]; k = 0.1f * glow; }
                else if (g > 0.3f) c = FR[6];
                else if (g > 0.2f) c = FR[7];
                else {
                    float s = sky * 0.5f + 0.5f;
                    c = D(s > 0.8f ? 0 : s > 0.62f ? 1 : s > 0.42f ? 2 : s > 0.22f ? 3 : 4);
                }
            }
            #undef D
            pp_blend((float)px, (float)py, c, solid || d <= rim ? a : a * soft);
            if (k > 0) pp_light((float)px, (float)py, c, k);
        }
}

static const float PLUME_DEFAULT_TUBE[2] = {8, 20};

void px_plume_defaults(px_plume_t *p) {
    memset(p, 0, sizeof *p);
    p->x = 0; p->y = -20;
    p->rise = 100; p->tau = 1.2f; p->drift = 4;
    p->tube[0] = PLUME_DEFAULT_TUBE[0]; p->tube[1] = PLUME_DEFAULT_TUBE[1];
    p->ring[0] = 1; p->ring[1] = 18; p->grow = 0.9f; p->size[0] = 5; p->size[1] = 10; p->swell = 0.5f;
    p->spin = 2.4f; p->spinTau = 1.6f; p->heat = 1.15f; p->cool = 0.45f; p->under = 0.5f; p->tilt = 0.2f; p->squash = 0.7f;
    p->fade[0] = 4; p->fade[1] = 6; p->glow = 1; p->spread = 10; p->style = 0; p->inner = 0; p->hollow = 0;
    p->n = 40;
}

void px_plume_init(px_plume_t *p, px_rng *R) {
    // the lobes spread over the ring by a golden-ratio walk
    p->t = 0; p->roll = 0;
    p->R = R;
    for (int i = 0; i < p->n; i++) {
        float th = 2 * (float)M_PI * fmodf(i * 0.618034f + px_range(R, -0.08f, 0.08f), 1);
        float ph = 2 * (float)M_PI * (i + px_range(R, -0.35f, 0.35f)) / p->n;
        float j = px_range(R, -0.55f, 0.12f), s = px_range(R, p->size[0], p->size[1]), h = px_range(R, -0.22f, 0.08f);
        float dx = px_range(R, -1, 1), dy = px_range(R, -1, 0.4f), f = px_range(R, -0.9f, 0.5f), gv = px_range(R, 0.55f, 1.15f);
        p->lobes[i].th = th; p->lobes[i].ph = ph; p->lobes[i].j = j; p->lobes[i].s = s; p->lobes[i].h = h;
        p->lobes[i].dx = dx; p->lobes[i].dy = dy; p->lobes[i].f = f; p->lobes[i].gv = gv;
    }
}

void px_plume_shape(const px_plume_t *p, float t, float *x, float *y, float *tube, float *ring, float *g) {
    float u = fmaxf(0, t);
    float gg = 1 - expf(-u / p->grow);
    *x = p->x;
    *y = p->y - p->rise * (1 - expf(-u / p->tau)) - p->drift * u;
    *tube = p->tube[0] + (p->tube[1] - p->tube[0]) * gg;
    *ring = p->ring[0] + (p->ring[1] - p->ring[0]) * gg;
    *g = gg;
}

float px_plume_hot(const px_plume_t *p) { return clampf(p->heat - p->cool * p->t + 0.3f, 0, 1); }
float px_plume_ember(const px_plume_t *p) { return clampf((p->heat - p->cool * p->t + 1) / 1.1f, 0, 1); }

typedef struct { float x, y, z, up, out, heat, fade, r, d, c; int li; } lobe_at_t;

// where every lobe is at time t, far to near
static int plume_lobes_at(const px_plume_t *p, float t, lobe_at_t *list) {
    float sx, sy, stube, sring, sg;
    px_plume_shape(p, t, &sx, &sy, &stube, &sring, &sg);
    float base = p->heat - p->cool * t, span = (sring + stube) != 0 ? sring + stube : 1;
    int nl = 0;
    for (int i = 0; i < p->n; i++) {
        float fade = 1 - px_smooth(p->fade[0] + p->lobes[i].f, p->fade[1] + p->lobes[i].f * 0.5f, t);
        float loose = powf(px_smooth(p->fade[0] - 1.8f + p->lobes[i].f, p->fade[1], t), 1.5f) * p->spread;
        if (fade <= 0) continue;
        float th = p->lobes[i].th - p->roll, rt = stube * (1 + p->lobes[i].j), rho = sring + rt * cosf(th), up = sinf(th);
        float X = rho * cosf(p->lobes[i].ph), Z = rho * sinf(p->lobes[i].ph);
        // the outside cools first; the underside keeps its heat, fed from below
        float heat = base + p->lobes[i].h - 0.18f * fmaxf(0, cosf(th)) * clampf(t * 2, 0, 1) + p->under * fmaxf(0, -up) * clampf(base + 0.6f, 0, 1);
        float r = p->lobes[i].s * (0.5f + 0.5f * sg) * (1 + p->swell * clampf(1 - heat, 0, 1)) * (1 + 0.35f * (1 - fade));
        lobe_at_t *e = &list[nl++];
        e->x = sx + X + p->lobes[i].dx * loose;
        e->y = sy - rt * up * p->squash + Z * p->tilt + p->lobes[i].dy * loose;
        e->z = Z / span;
        e->up = up;
        e->out = cosf(th);
        e->heat = heat;
        e->fade = fade;
        e->r = r;
        e->d = hypotf(X, Z) / span;
        e->c = 1 - fminf(1, fabsf(X) / span);
        e->li = i;
    }
    // sort far to near (insertion sort: a few dozen lobes)
    for (int i = 1; i < nl; i++) {
        lobe_at_t v = list[i];
        int j = i - 1;
        while (j >= 0 && list[j].z > v.z) { list[j + 1] = list[j]; j--; }
        list[j + 1] = v;
    }
    return nl;
}

void px_plume_update(px_plume_t *p, float dt) {
    p->t += dt;
    p->roll += p->spin * (0.12f + 0.88f * expf(-p->t / p->spinTau)) * dt;
    // late on, the rim frays: lobes on the outside shed small puffs that drift off and thin
    if (p->has_fray && p->on_fray && p->t > p->fray_t0 && p->t < p->fray_t1) {
        float sx, sy, stube, sring, sg;
        px_plume_shape(p, p->t, &sx, &sy, &stube, &sring, &sg);
        float k = p->fray_rate * dt * px_smooth(p->fray_t0, p->fray_t0 + 1, p->t);
        lobe_at_t list[PX_PLUME_MAX];
        int nl = plume_lobes_at(p, p->t, list);
        for (int i = 0; i < nl; i++) {
            const lobe_at_t *e = &list[i];
            if (e->out < 0.2f || !px_chance(p->R, k * e->fade)) continue;
            float ux = e->x - sx, uy = e->y - sy, l = hypotf(ux, uy);
            if (l == 0) l = 1;
            p->on_fray(p->fray_ctx, e->x + (ux / l) * e->r * 0.6f, e->y + (uy / l) * e->r * 0.6f, e->r, ux / l, uy / l);
        }
    }
}

void px_plume_draw(px_plume_t *p, const px_col FR[9], const px_col *SM, int nsm, void (*mid)(void *), void *ctx) {
    float t = p->t;
    if (t >= p->fade[1] + 0.5f) return;
    float sx, sy, stube, sring, sg;
    px_plume_shape(p, t, &sx, &sy, &stube, &sring, &sg);
    float span = (sring + stube) != 0 ? sring + stube : 1;
    float base = p->heat - p->cool * t;
    float age = clampf(t / p->fade[1], 0, 1);
    float E = px_plume_ember(p), reach = 0.3f + 1.15f * E;
    lobe_at_t list[PX_PLUME_MAX];
    int nl = plume_lobes_at(p, t, list);
    int drawn = 0;
    for (int i = 0; i < nl; i++) {
        const lobe_at_t *e = &list[i];
        if (!drawn && e->z >= 0 && mid) { drawn = 1; mid(ctx); }
        float h = e->heat, fade = e->fade, fire = clampf((h - 0.2f) / 0.75f, 0, 1);
        // the glow from inside: strongest under the middle, uneven from lobe to lobe
        float gv = p->lobes[e->li].gv;
        float glow = p->inner
            ? E * clampf((reach - e->d) / 0.45f, 0, 1) * (0.45f + 0.55f * fmaxf(0, -e->up)) * gv * p->glow
            : clampf((base + 0.45f) / 0.85f, 0, 1) * p->glow * (0.4f + 0.35f * fmaxf(0, -e->up) + 0.4f * e->c) * gv;
        px_lobe(e->x, e->y, e->r, FR, 9, SM, nsm, fire, glow, fade * (0.82f + 0.18f * fire), e->z,
                (age > 0.72f ? 1 : 0) + (p->hollow && e->up < -0.35f ? 1 : 0), p->style);
        if (fire > 0.25f) pp_glow(e->x, e->y, e->r * 1.25f + 2, FR[2], 0.07f * fire);
    }
    if (!drawn && mid) mid(ctx);
    float hot = px_plume_hot(p);
    if (hot > 0) pp_glow(sx, sy, span * 1.8f + 14, FR[3], 0.32f * hot * p->glow);
    if (p->inner && E > 0.05f) pp_glow(sx, sy + stube * 0.3f, span * (0.5f + 0.7f * E) + 8, FR[4], 0.22f * E * E);
}

void px_column_init(px_column_t *c, px_rng *R, int n, float speed, float size0, float size1, float w, float foot, int style) {
    memset(c, 0, sizeof *c);
    c->R = R; c->n = n; c->speed = speed; c->size[0] = size0; c->size[1] = size1;
    c->w = w; c->foot = foot; c->sway = 2.5f; c->fade = 0.5f; c->style = style;
}

static void column_spawn(px_column_t *c, float y) {
    if (c->nl >= PX_COLUMN_MAX) return;
    px_col_lobe *b = &c->lobes[c->nl++];
    b->y = y;
    b->x = px_range(c->R, -1, 1);
    b->s = px_range(c->R, c->size[0], c->size[1]);
    b->ph = px_range(c->R, 0, 2 * (float)M_PI);
    b->a = 0;
    b->v = px_range(c->R, 0.8f, 1.2f);
}

void px_column_update(px_column_t *c, float dt, float top, float feed) {
    float L = fmaxf(10, -top);
    c->t += dt;
    if (feed > 0) {
        c->acc += dt * feed * c->n * (c->speed / L);
        while (c->acc > 1) { column_spawn(c, -1); c->acc -= 1; }
    }
    for (int i = c->nl - 1; i >= 0; i--) {
        px_col_lobe *b = &c->lobes[i];
        float u = clampf(-b->y / L, 0, 1);
        b->y -= c->speed * b->v * (0.45f + 0.55f * fminf(1, -b->y / 24)) * dt;
        b->a = fminf(1, b->a + dt * 4);
        int gone = b->y < top;
        if (!gone && feed <= 0) { b->a -= dt * (2 - u); gone = b->a <= 0; }
        if (gone) { memmove(&c->lobes[i], &c->lobes[i + 1], (size_t)(c->nl - i - 1) * sizeof(px_col_lobe)); c->nl--; }
    }
}

void px_column_draw(px_column_t *c, float top, const px_col FR[9], const px_col *SM, int nsm, float fire, float glow) {
    float L = fmaxf(10, -top);
    // draw from the top down so the foot sits in front: sort by y, the highest (smallest y) first
    px_col_lobe order[PX_COLUMN_MAX];
    int n = c->nl;
    memcpy(order, c->lobes, (size_t)n * sizeof(px_col_lobe));
    for (int i = 1; i < n; i++) {
        px_col_lobe v = order[i];
        int j = i - 1;
        while (j >= 0 && order[j].y > v.y) { order[j + 1] = order[j]; j--; }
        order[j + 1] = v;
    }
    for (int i = 0; i < n; i++) {
        const px_col_lobe *b = &order[i];
        float u = clampf(-b->y / L, 0, 1), foot = powf(1 - u, 4), w = c->w + c->foot * foot;
        float x = b->x * w * 0.45f + sinf(c->t * 1.7f + b->ph + u * 3) * c->sway * u;
        float r = b->s * (0.75f + 0.5f * foot + 0.35f * u) * fminf(1, b->a * 1.5f);
        float end = 1 - px_smooth(0.85f, 1, u);
        px_lobe(x, b->y - r * 0.3f * foot, r, FR, 9, SM, nsm, clampf(fire * (1.1f - u * 0.9f), 0, 1), glow * px_smooth(0.55f, 1, u),
                fminf(1, b->a) * end * 0.9f, 0, u > 0.5f ? 0 : 1, c->style);
    }
}

void px_trail(const px_trail_pt *pts, int n, float t, const px_col FR[9], const px_col *SM, int nsm, float life, float w, float heat) {
    float lx = NAN, ly = NAN;
    for (int i = n - 1; i >= 0; i--) {
        const px_trail_pt *q = &pts[i];
        float age = (t - q->t) / life;
        if (age >= 1) break;
        if (hypotf(q->x - lx, q->y - ly) < 1.6f) continue;
        lx = q->x;
        ly = q->y;
        float r = w * (0.7f + age * 2.6f);
        if (age < 0.12f * heat) pp_circle_c(q->x, q->y - age * 6, r * 0.8f, FR[age < 0.05f ? 3 : 5]);
        else {
            int si = 1 + (int)floorf(age * 3);
            pp_disc_c(q->x, q->y - age * 6, r, smoke_at(SM, nsm, si), 0.55f * (1 - age));
        }
    }
}

typedef struct { float cx, cy, rx, ry, a; px_ell_fn fn; void *ctx; } ell_ctx;
static px_col ell_shader(float x, float y, pp_out *out, void *ctx) {
    const ell_ctx *e = ctx;
    float dx = (x - e->cx) / e->rx, dy = (y - e->cy) / e->ry, d2 = dx * dx + dy * dy;
    if (d2 > 1) return 0;
    float d = sqrtf(d2), ang = atan2f(dy, dx);
    out->a = e->a;
    return e->fn(d, ang, e->ctx);
}

void px_ellipse(float cx, float cy, float rx, float ry, px_ell_fn fn, void *ctx, float a) {
    if (rx <= 0 || ry <= 0) return;
    ell_ctx e = {cx, cy, rx, ry, a, fn, ctx};
    pp_shade(cx - rx, cy - ry, cx + rx, cy + ry, ell_shader, &e);
}

typedef struct { float cx, cy, r, r0, w; px_col c; px_ring_alpha alpha; void *ctx; } ringfa_ctx;
static px_col ringfa_shader(float x, float y, pp_out *out, void *ctx) {
    const ringfa_ctx *q = ctx;
    float dx = x - q->cx, dy = y - q->cy, d2 = dx * dx + dy * dy;
    if (d2 > q->r * q->r || d2 < q->r0 * q->r0) return 0;
    float denom = q->r - q->r0;
    float v = q->w > 0 ? (sqrtf(d2) - q->r0) / (denom ? denom : 1) : 1, ang = atan2f(dy, dx);
    out->a = q->alpha(v, ang, q->ctx);
    return q->c;
}

void px_ring_fa(float cx, float cy, float r, float w, px_col c, px_ring_alpha alpha, void *ctx) {
    float r0 = fmaxf(0, r - w);
    ringfa_ctx q = {cx, cy, r, r0, w, c, alpha, ctx};
    pp_shade(cx - r, cy - r, cx + r, cy + r, ringfa_shader, &q);
}

// the grit in flight: fast bits stretch into short streaks (a darker tail, the bit at the head), slow ones are 1 or 2 px chips
typedef struct { px_col c; } tail_ctx;
static px_col tail_fn(float u, void *ctx) {
    const tail_ctx *q = ctx;
    return u < 0.5f ? px_scale(q->c, 0.7f) : q->c;
}

void px_dirt(const px_particles *ps, int back) {
    px_ps_draw_except(ps, back, PK_GRIT);
    if (back) return;
    for (int i = 0; i < ps->n; i++) {
        const px_particle *q = &ps->list[i];
        if (q->k != PK_GRIT || q->delay > 0) continue;
        float k = q->life / q->max, sp = hypotf(q->vx, q->vy);
        if (k < 0.25f && k * 4 < 0.5f) continue;
        if (sp > 140) {
            float L = fminf(5, sp * 0.012f), ux = q->vx / sp, uy = q->vy / sp;
            tail_ctx tc = {q->col};
            pp_line_fn(q->x - ux * L, q->y - uy * L, q->x, q->y, tail_fn, &tc);
        } else {
            pp_px(q->x, q->y, q->col);
            if (q->size >= 2) {
                pp_px(q->x + 1, q->y, q->col);
                pp_px(q->x, q->y + 1, px_scale(q->col, 0.8f));
                pp_px(q->x + 1, q->y + 1, px_scale(q->col, 0.7f));
            }
        }
    }
}

typedef struct { float x, y, rx, ry; px_haze_col cfn; px_haze_alpha afn; void *ctx; } haze_fn_ctx;
void px_haze_fn(float x, float y, float rx, float ry, px_haze_col cfn, px_haze_alpha afn, void *ctx) {
    if (rx < 0.5f || ry < 0.5f) return;
    for (int py = (int)floorf(y - ry); py <= (int)ceilf(y + ry); py++)
        for (int px = (int)floorf(x - rx); px <= (int)ceilf(x + rx); px++) {
            float dx = (px + 0.5f - x) / rx, dy = (py + 0.5f - y) / ry, d2 = dx * dx + dy * dy;
            if (d2 > 1) continue;
            float d = sqrtf(d2);
            pp_blend((float)px, (float)py, cfn(d, ctx), afn(d, ctx));
        }
}
