// Simulated particles, debris and lights: see px_sim.h.
// Parts adapted from Sprite Fusion's open-source pixel art VFX (https://www.spritefusion.com/pixel-art-vfx),
// MIT License, Copyright (c) 2026 Hugo Duprez.
#include "px_sim.h"
#include "px_paint.h"

#include <string.h>

#include "px_fire.h"

// The particle kinds' own colours (sim.js).
static const px_col BRAND_HOT[4] = {PX_HEX(0xfff3a6), PX_HEX(0xffe26b), PX_HEX(0xff8a2a), PX_HEX(0xf2561d)};
static const px_col SMOKE_RAMP[5] = {PX_HEX(0x7b6f72), PX_HEX(0x5d5660), PX_HEX(0x433d48), PX_HEX(0x2b2630), PX_HEX(0x1a171e)};

px_particles px_ps_shared;

static int is_soft(int k) { return k == PK_VAPOUR || k == PK_DUST || k == PK_SMOKE; }

void px_ps_init(px_particles *ps, uint32_t seed, float ground, const px_col sparks[4]) {
    memset(ps, 0, sizeof *ps);
    ps->R = px_rng_seed(seed);
    ps->ground = ground;
    memcpy(ps->sparks, sparks, 4 * sizeof(px_col));
}

#ifdef PX_TRACE
#include <stdio.h>
extern FILE *px_trace_file;
#endif
void px_ps_spawn(px_particles *ps, px_kind k, float x, float y, float vx, float vy, float life, px_col col, float size, float delay, int flag) {
#ifdef PX_TRACE
    if (px_trace_file) fprintf(px_trace_file, "S %d %.2f %.2f %.2f %.2f %.3f %.2f %.3f %d\n", (int)k, x, y, vx, vy, life, size, delay, flag);
#endif
    float seed = px_next(&ps->R) * 100; // always taken, so the random numbers line up with the original
    if (ps->n >= PX_MAX_PARTICLES) return;
    px_particle *p = &ps->list[ps->n++];
    p->k = (uint8_t)k; p->flag = (uint8_t)flag;
    p->x = x; p->y = y; p->vx = vx; p->vy = vy; p->life = life; p->max = life;
    p->col = col; p->size = size; p->seed = seed; p->delay = delay;
}

static void remove_at(px_particles *ps, int i) {
    memmove(&ps->list[i], &ps->list[i + 1], (size_t)(ps->n - i - 1) * sizeof(px_particle));
    ps->n--;
}

void px_ps_update(px_particles *ps, float dt) {
    ps->t += dt;
    px_rng *R = &ps->R;
    const float t = ps->t;
    for (int i = ps->n - 1; i >= 0; i--) {
        px_particle *p = &ps->list[i];
        if (p->delay > 0) { p->delay -= dt; continue; }
        if ((p->life -= dt) <= 0) {
            if (p->k == PK_FIRE && (p->flag & PF_SMOKES)) {
                int big = p->flag & PF_BIG;
                float life = big ? px_range(R, 1.3f, 2.3f) : px_range(R, 0.8f, 1.4f);
                float px_ = p->x, py_ = p->y, pvx = p->vx, pvy = p->vy, ps_ = p->size;
                px_ps_spawn(ps, PK_SMOKE, px_, py_, pvx * 0.6f, pvy * 0.6f - 6, life, 0, ps_ * (big ? 0.85f : 0.7f), 0, big ? PF_BIG : 0);
                p = &ps->list[i];
            }
            remove_at(ps, i);
            continue;
        }
        switch (p->k) {
        case PK_FIRE:
            p->vy -= 95 * dt;
            p->vx += sinf(t * 17 + p->seed) * 30 * dt;
            p->vx -= p->vx * 5 * dt;
            p->vy -= p->vy * 3.2f * dt;
            break;
        case PK_GRIT: {
            p->vy += PX_GRAVITY * dt;
            p->vx -= p->vx * 0.8f * dt;
            float g = ps->ground, ny = p->y + p->vy * dt;
            p->x += p->vx * dt;
            if (p->vy > 0 && p->y <= g && ny >= g) {
                p->y = g - 0.25f;
                if (p->vy > 130 && px_chance(R, 0.4f)) { p->vy = -p->vy * 0.25f; p->vx = p->vx * 0.5f + px_range(R, -10, 10); }
                else { p->vx = p->vy = 0; if (p->life > 0.5f) p->life = 0.5f; }
            } else p->y = ny;
            continue;
        }
        case PK_BRAND: {
            // a burning chunk: arcs, trails flame, and starts a little fire where it lands
            p->vy += PX_GRAVITY * 0.8f * dt;
            p->vx -= p->vx * 0.9f * dt;
            if (px_chance(R, 0.9f * fminf(1, dt * 60))) {
                float vx = p->vx * 0.1f + px_range(R, -7, 7), vy = p->vy * 0.1f - 10;
                float life = px_range(R, 0.16f, 0.32f);
                float size = px_range(R, 0.9f, 1.7f) * (0.5f + (p->life / p->max) * 0.6f);
                int flag = px_chance(R, 0.4f) ? PF_SMOKES : 0;
                float x = p->x, y = p->y;
                px_ps_spawn(ps, PK_FIRE, x, y, vx, vy, life, 0, size, 0, flag);
                p = &ps->list[i];
            }
            float g = ps->ground, ny = p->y + p->vy * dt;
            p->x += p->vx * dt;
            if (p->vy > 0 && p->y <= g && ny >= g) {
                if (ps->on_land) ps->on_land(p->x, g);
                remove_at(ps, i);
            } else p->y = ny;
            continue;
        }
        case PK_SPARK: {
            p->vy += PX_GRAVITY * 0.45f * dt;
            p->vx -= p->vx * 2.2f * dt;
            p->vy -= p->vy * 2.2f * dt;
            float g = ps->ground, ny = p->y + p->vy * dt;
            p->x += p->vx * dt;
            if (p->vy > 0 && p->y <= g && ny >= g) { p->vy = -p->vy * 0.45f; p->vx *= 0.7f; p->y = g - 0.25f; }
            else p->y = ny;
            continue;
        }
        case PK_STREAK: p->vx += p->vx * 3 * dt; p->vy += p->vy * 3 * dt; break;
        case PK_FLAKE:
            p->vx -= p->vx * 2.2f * dt;
            p->vy -= p->vy * 2.2f * dt - 35 * dt;
            p->x += sinf(ps->t * 2.5f + p->seed) * 7 * dt;
            break;
        case PK_EMBER:
            p->vy += (-30 + sinf(t * 3 + p->seed) * 20) * dt;
            p->vx += cosf(t * 2.3f + p->seed) * 45 * dt;
            p->vx -= p->vx * 1.6f * dt;
            p->vy -= p->vy * 1.6f * dt;
            break;
        case PK_SMOKE: {
            int big = p->flag & PF_BIG;
            p->vy -= (big ? 23 : 16) * dt;
            p->vx += sinf(t * 1.3f + p->seed) * 8 * dt;
            p->vx -= p->vx * 1.6f * dt;
            p->vy -= p->vy * 1.2f * dt;
            break;
        }
        case PK_MOTE: p->vx -= p->vx * 0.6f * dt; p->vy -= p->vy * 0.6f * dt; break;
        default: {
            float drag = is_soft(p->k) ? 4 : 1.6f;
            p->vx -= p->vx * drag * dt;
            p->vy -= p->vy * drag * dt + 5 * dt;
        }
        }
        p->x += p->vx * dt;
        p->y += p->vy * dt;
    }
}

static px_col ramp_at(const px_col *r, int n, float t) {
    int i = (int)floorf(t * n);
    return r[i < 0 ? 0 : i > n - 1 ? n - 1 : i];
}

// Draws the non-FIRE particles that belong to a layer (back: soft kinds and BACK-flagged; front: the rest).
void px_ps_draw(const px_particles *ps, int back_layer) { px_ps_draw_except(ps, back_layer, -1); }

void px_ps_draw_except(const px_particles *ps, int back_layer, int skip) {
    const px_col *S = ps->sparks;
    for (int i = 0; i < ps->n; i++) {
        const px_particle *q = &ps->list[i];
        if (q->k == PK_FIRE || (int)q->k == skip) continue;
        if (q->delay > 0) continue;
        int is_back = is_soft(q->k) || (q->flag & PF_BACK);
        if (is_back != (back_layer != 0)) continue;
        float k = q->life / q->max, x = q->x, y = q->y, sp = hypotf(q->vx, q->vy);
        if (sp == 0) sp = 1;
        float ux = q->vx / sp, uy = q->vy / sp;
        switch (q->k) {
        case PK_SPARK: {
            px_col head = k > 0.6f ? S[0] : k > 0.3f ? S[1] : S[2];
            float len = fminf(9, 1 + sp * 0.022f);
            pp_line(x - ux * len, y - uy * len, x - ux * len * 0.4f, y - uy * len * 0.4f, k > 0.5f ? head : S[3]);
            pp_line(x - ux * len * 0.45f, y - uy * len * 0.45f, x, y, head);
            pp_glow(x, y, 3, head, 0.45f * k);
            break;
        }
        case PK_STREAK: {
            float L = px_clamp(sp / 30, 1, 7);
            for (float d = L; d >= 0; d -= 0.5f)
                pp_dot(x - ux * d, y - uy * d, d < 1 ? PX_WHITE : d < L * 0.5f ? q->col : px_scale(q->col, 0.6f), d < L * 0.5f ? 1 : 1.2f - d / L);
            pp_glow(x, y, 4, q->col, 0.4f);
            break;
        }
        case PK_DUST: pp_soft(x, y, q->size * (0.6f + (1 - k) * 0.9f), q->col, powf(k, 1.3f) * 0.7f); break;
        case PK_SMOKE: {
            // three soft discs: a body, a denser core sitting low, a lit cap while it's young
            float age = 1 - k;
            int big = q->flag & PF_BIG;
            float r = q->size * (0.65f + fminf(1, age * 2.5f) * 0.45f + age * (big ? 0.5f : 0.4f));
            float a = fminf(1, age * 12) * fminf(1, k * 2.4f) * (big ? 0.7f : 0.58f);
            px_col c = q->col ? px_mix(q->col, ramp_at(SMOKE_RAMP, 5, age), age) : ramp_at(SMOKE_RAMP, 5, age * 1.05f);
            pp_soft(x, y, r, c, a * 0.45f);
            pp_soft(x + r * 0.05f, y + r * 0.06f, r * 0.74f, c, a * 0.62f);
            if (age < 0.5f) pp_soft(x - r * 0.22f, y - r * 0.3f, r * 0.5f, px_mix(c, PX_WHITE, 0.12f), a * 0.4f * (1 - age * 2));
            break;
        }
        case PK_BRAND:
            pp_circle(x, y, 1.6f, BRAND_HOT[3]);
            pp_px(x, y, sinf(ps->t * 40 + q->seed) > 0 ? BRAND_HOT[0] : BRAND_HOT[1]);
            pp_px(x + 1, y, BRAND_HOT[1]);
            pp_glow(x, y, 7, BRAND_HOT[2], 0.45f);
            break;
        case PK_GRIT:
            if (k > 0.25f || k * 4 > 0.5f) {
                pp_px(x, y, q->col);
                if (q->size >= 2) { pp_px(x + 1, y, q->col); pp_px(x, y + 1, px_scale(q->col, 0.8f)); pp_px(x + 1, y + 1, px_scale(q->col, 0.7f)); }
            }
            break;
        case PK_EMBER: {
            px_col c = k > 0.6f ? S[0] : k > 0.3f ? S[1] : S[2];
            if (k < 0.25f && sinf(ps->t * 40 + q->seed) < 0) break;
            pp_px(x, y, c);
            if (q->size > 1.5f) pp_px(x, y + 1, S[3]);
            pp_glow(x, y, 3 + q->size, c, 0.35f * k);
            break;
        }
        case PK_MOTE: {
            float len = fminf(16, 0.5f + sp * 0.026f) * q->size, a = k < 0.35f ? k / 0.35f : 1;
            pp_line_alpha(x - ux * len, y - uy * len, x - ux * len * 0.35f, y - uy * len * 0.35f, px_scale(q->col, 0.55f), a);
            pp_line_alpha(x - ux * len * 0.4f, y - uy * len * 0.4f, x, y, q->col, a);
            pp_glow(x, y, 2.5f + q->size, q->col, 0.4f * k);
            break;
        }
        case PK_FLAKE: {
            float a = fminf(1, k * 3);
            pp_dot(x, y, q->col, a);
            if (q->size > 1.3f) {
                static const int CX[4] = {1, -1, 0, 0}, CY[4] = {0, 0, 1, -1};
                for (int i = 0; i < 4; i++) pp_dot(x + CX[i], y + CY[i], px_scale(q->col, 0.8f), a * 0.8f);
            }
            break;
        }
        case PK_VAPOUR: {
            float r = q->size * (0.6f + (1 - k) * 0.9f);
            pp_disc_c(x, y, r, q->col, powf(k, 1.3f) * 0.45f);
            break;
        }
        case PK_STAR: { // a twinkling cross, arms set by size
            float tw = 0.6f + 0.4f * sinf(ps->t * (8 + fmodf(q->seed, 5)) + q->seed);
            if (q->size < 1) {
                if (tw * k > 0.25f) pp_px(x, y, tw > 0.8f ? PX_WHITE : q->col);
                pp_glow(x, y, 3, q->col, 0.4f * k * tw);
                break;
            }
            pp_sparkle(x, y, q->size * tw * fminf(1, k * 3), q->col, px_scale(q->col, 0.75f), 0.5f * k * tw);
            break;
        }
        default: break;
        }
    }
}

static void fire_puffs(const px_particles *ps, const px_col *H, int back) {
    for (int i = 0; i < ps->n; i++) {
        const px_particle *q = &ps->list[i];
        if (q->k != PK_FIRE || q->delay > 0) continue;
        if (((q->flag & PF_BACK) != 0) != (back != 0)) continue;
        px_fire_puff(q->x, q->y, q->life / q->max, q->size, fmodf(q->seed, 1), H, 0.18f, 0, -1);
    }
}

void px_sim_draw(const px_particles *ps, const px_col *H, int front) {
    if (!front) { px_ps_draw(ps, 1); fire_puffs(ps, H, 1); }
    else { fire_puffs(ps, H, 0); px_ps_draw(ps, 0); }
}

// ---- debris ------------------------------------------------------------------------------------
void px_bits_init(px_bits *b, float ground) { memset(b, 0, sizeof *b); b->ground = ground; }
void px_bits_add(px_bits *b, float x, float y, float vx, float vy, float g, float drag, float bounce, float life, float a, float va, float s) {
    if (b->n >= PX_MAX_BITS) return;
    px_bit *q = &b->list[b->n++];
    memset(q, 0, sizeof *q);
    q->x = x; q->y = y; q->vx = vx; q->vy = vy; q->g = g; q->drag = drag; q->bounce = bounce; q->life = q->max = life; q->a = a; q->va = va; q->s = s;
}
void px_bits_update(px_bits *b, float dt) {
    for (int i = b->n - 1; i >= 0; i--) {
        px_bit *q = &b->list[i];
        if ((q->life -= dt) <= 0) {
            memmove(q, q + 1, (size_t)(b->n - i - 1) * sizeof *q);
            b->n--;
            continue;
        }
        if (q->rest) continue;
        q->vy += PX_GRAVITY * q->g * dt;
        q->vx -= q->vx * q->drag * dt;
        q->vy -= q->vy * q->drag * dt;
        q->x += q->vx * dt;
        q->y += q->vy * dt;
        q->a += q->va * dt;
        float floor_ = b->ground, sp = q->vy;
        if (q->g <= 0 || q->y < floor_ || sp <= 0) continue;
        q->y = floor_ - 0.01f;
        if (q->bounce > 0 && sp > 70) { q->vy = -sp * q->bounce; q->vx *= 0.7f; q->va *= 0.6f; }
        else { q->rest = 1; q->vx = q->vy = 0; }
    }
}

// ---- lights --------------------------------------------------------------------------------------
void px_lights_add(px_lights *l, float x, float y, float r, px_col color, float k, float life) {
    if (l->n >= 8) return;
    px_light *q = &l->list[l->n++];
    q->x = x; q->y = y; q->r = r; q->color = color; q->k = k; q->life = q->max = life;
}
void px_lights_update(px_lights *l, float dt) {
    for (int i = l->n - 1; i >= 0; i--)
        if ((l->list[i].life -= dt) <= 0) {
            memmove(&l->list[i], &l->list[i + 1], (size_t)(l->n - i - 1) * sizeof(px_light));
            l->n--;
        }
}
void px_lights_draw(const px_lights *l) {
    for (int i = 0; i < l->n; i++) {
        const px_light *q = &l->list[i];
        float k = q->life / q->max;
        pp_glow(q->x, q->y, q->r * (0.55f + 0.45f * k), q->color, q->k * k * k);
    }
}

// ---- blazes ---------------------------------------------------------------------------------------
void px_blazes_add(px_blazes *b, float x, float y, float life, float power) {
    float acc = px_next(&b->ps->R);
    if (b->n >= 24) return;
    px_blaze *q = &b->list[b->n++];
    q->x = x; q->y = y; q->life = q->max = life; q->acc = acc; q->power = power;
}
void px_blazes_update(px_blazes *b, float dt) {
    px_particles *ps = b->ps;
    px_rng *R = &ps->R;
    static const px_col ember_col = PX_HEX(0xff8a2a);
    for (int i = b->n - 1; i >= 0; i--) {
        px_blaze *q = &b->list[i];
        if ((q->life -= dt) <= 0) {
            memmove(q, q + 1, (size_t)(b->n - i - 1) * sizeof *q);
            b->n--;
            continue;
        }
        float k = q->life / q->max, intensity = q->power * (k > 0.7f ? 1 : 0.35f + (k / 0.7f) * 0.65f);
        for (q->acc += dt * (6 + 16 * intensity); q->acc > 1; q->acc--) {
            float s = px_range(R, 1.2f, 2.8f) * intensity;
            float x = q->x + px_range(R, -1.5f, 1.5f), y = q->y - s * 0.6f, vx = px_range(R, -6, 6), vy = px_range(R, -30, -12), life = px_range(R, 0.28f, 0.6f);
            int flag = PF_BACK | (px_chance(R, 0.3f) ? PF_SMOKES : 0);
            px_ps_spawn(ps, PK_FIRE, x, y, vx, vy, life, 0, s, 0, flag);
            if (px_chance(R, 0.06f)) {
                float ex = q->x, ey = q->y - 1.5f, evx = px_range(R, -15, 15), evy = px_range(R, -45, -15), el = px_range(R, 0.6f, 1.4f);
                px_ps_spawn(ps, PK_EMBER, ex, ey, evx, evy, el, ember_col, 1, 0, PF_BACK);
            }
        }
    }
}
void px_blazes_draw_back(const px_blazes *b) {
    for (int i = 0; i < b->n; i++) {
        const px_blaze *q = &b->list[i];
        float k = q->life / q->max;
        pp_px(q->x, q->y, k > 0.4f ? (sinf(q->life * 31 + q->x) > 0 ? BRAND_HOT[1] : BRAND_HOT[2]) : BRAND_HOT[3]);
        pp_glow(q->x, q->y, 6 + 5 * k * q->power, BRAND_HOT[2], 0.3f * k * q->power);
    }
}

// ---- shapes ----------------------------------------------------------------------------------------
void pp_circle(float cx, float cy, float r, px_col c) {
    if (r < 0.6f) { pp_dot(cx, cy, c, 1); return; }
    pp_solid(cx, cy, r, c);
}

void px_band(float cx, float cy, float r, float sy, float th, float k, const px_col ramp[4], int half, int hot) {
    if (r <= 0 || k <= 0) return;
    int m = (int)ceilf(r * PX_TAU * 1.2f);
    for (int j = 0; j < m; j++) {
        float ang = ((float)j / m) * PX_TAU, ca = cosf(ang), sa = sinf(ang);
        if (half == 1 && !(sinf(ang) < 0)) continue;
        if (half == 2 && !(sinf(ang) >= 0)) continue;
        for (float o = th; o >= 0; o -= 0.5f) {
            float u = o / th;
            px_col c = u < 0.15f ? (hot ? PX_WHITE : ramp[3]) : u < 0.4f ? ramp[2] : u < 0.7f ? ramp[1] : ramp[0];
            pp_dot(cx + ca * (r - o), cy + sa * (r - o) * sy, c, k * (u < 0.4f ? 1.2f : 1.15f - u));
        }
    }
}

void px_flare(float x, float y, float L, float k, const px_col *ramp, int n) {
    if (L < 1) return;
    for (int i = 0; i < 8; i++) {
        float an = i * PX_PI / 4, len = i % 4 == 0 ? L : i % 2 == 0 ? L * 0.6f : L * 0.3f, ca = cosf(an), sa = sinf(an);
        for (float d = 0; d <= len; d += 0.5f) {
            float u = d / len;
            pp_dot(x + ca * d, y + sa * d, u < 0.35f ? PX_WHITE : u < 0.7f ? ramp[n - 2] : ramp[n - 3], u < 0.6f ? 1 : k * 1.5f * (1 - u) + 0.2f);
        }
    }
}

void px_bits_draw_shards(const px_bits *b) {
    for (int i = 0; i < b->n; i++) {
        const px_bit *q = &b->list[i];
        if (!q->shard) continue;
        float a = fminf(1, q->life / 0.4f), ca = cosf(q->a), sa = sinf(q->a);
        for (float d = -q->s / 2; d <= q->s / 2 + 1e-4f; d += 0.5f)
            pp_dot(q->x + ca * d, q->y + sa * d, d > q->s / 2 - 0.6f ? PX_WHITE : q->col, a);
    }
}
