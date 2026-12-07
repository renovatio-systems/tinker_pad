// Smoke bomb: a round canister clinks down, fuse sparking, and pops: thick grey-violet smoke gushes out, rolls along
// the floor, billows into a cloud that hides all, then thins to wisps.
// Ported from pixelfx/fx/explosions/smoke-bomb.js (Patch, MIT).
#include <math.h>
#include <string.h>

#include "px_core.h"
#include "px_explosion.h"
#include "px_paint.h"
#include "px_shapes.h"
#include "px_sim.h"
#include "pixelfx.h"

#define DUR 5.0f
#define SEED 3
#define SIZE_W 260
#define SIZE_H 176
#define ORIGIN_X 130
#define ORIGIN_Y 156
#define POP 0.95f
#define R0 4.0f
#define N_LOBES 52
#define X0 (-ORIGIN_X + 3)
#define X1 (SIZE_W - ORIGIN_X - 3)
#define Y0 (-ORIGIN_Y + 3)
#define Y1 (SIZE_H - ORIGIN_Y - 3)
#define RNG (&px_ps_shared.R)

static const px_col C[7] = {PX_HEX(0x0e0b14), PX_HEX(0x1e1828), PX_HEX(0x30283e), PX_HEX(0x463c58), PX_HEX(0x62567a), PX_HEX(0x867a9e), PX_HEX(0xaea4c4)};
static const px_col K[5] = {PX_HEX(0x16121e), PX_HEX(0x2a2434), PX_HEX(0x443c52), PX_HEX(0x686078), PX_HEX(0x9c94ac)};
static const px_col SPARKS[4] = {PX_HEX(0xfff3a6), PX_HEX(0xffe26b), PX_HEX(0xff8a2a), PX_HEX(0xf2561d)};
static const px_col SM[5] = {C[5], C[4], C[3], C[2], C[1]};
static const px_col BAND[3] = {PX_HEX(0x3a1418), PX_HEX(0x7a2a24), PX_HEX(0xb84a34)};
static const px_col GRIT_C[3] = {PX_HEX(0x5a4f6b), PX_HEX(0x3e3650), PX_HEX(0x776c88)};
static const px_col CANISTER_SMOKE = PX_HEX(0x8a6a48);

typedef struct { float x, y, vx, vy, a, va; int rest; } canister_t;
typedef struct {
    int kind;
    float t0, vx, vh, d, r0, r1, f, wob;
    int on;
    float x, h, age;
} lobe_t;

static canister_t CAN;
static lobe_t LOBES[N_LOBES];
static px_lights LIGHTS;
static float t_;
static int popped;

// the canister's flight: arcs down, bounces with a clink, rolls and stops. returns 1 when it bounces hard
// (*hx: where), as the hit callback did
static int can_step(canister_t *c, float dt, float *hx) {
    if (c->rest) return 0;
    int hit = 0;
    c->vy += 900 * dt;
    c->x += c->vx * dt;
    c->y += c->vy * dt;
    if (c->y >= -R0 && c->vy > 0) {
        c->y = -R0;
        if (c->vy > 80) {
            hit = 1;
            *hx = c->x;
            c->vy = -c->vy * 0.38f;
            c->vx *= 0.78f;
        } else c->vy = 0;
    }
    if (c->vy == 0 && c->y >= -R0 - 0.01f) {
        c->vx -= c->vx * 3 * dt;
        if (fabsf(c->vx) < 2) { c->vx = 0; c->rest = 1; }
    }
    c->a += (c->vy == 0 ? c->vx / R0 : c->va) * dt;
    return hit;
}

static float thin_of(const lobe_t *b) { return px_smooth(2.5f + b->f, 3.9f + b->f * 0.6f, t_); }
static float radius_of(const lobe_t *b) {
    return (b->r0 + (b->r1 - b->r0) * (1 - expf(-b->age / 0.28f))) * (1 + 0.05f * sinf(t_ * 3 + b->wob)) * (1 + 0.35f * thin_of(b));
}

static void start(void) {
    px_ps_init(&px_ps_shared, SEED, 0, SPARKS);
    memset(&LIGHTS, 0, sizeof LIGHTS);
    t_ = 0;
    popped = 0;
    // thrown in from the left so that it comes to rest on the anchor: run its path once to see where it stops
    canister_t start = {-70, -60, 125, -80, 0, 7, 0};
    canister_t sim = start;
    float dummy;
    for (int i = 0; i < 2400 && !sim.rest; i++) can_step(&sim, 1.0f / 240, &dummy);
    CAN = start;
    CAN.x = start.x - sim.x;
    // the smoke lobes: each takes four speed draws and four radius draws (the JS builds both arrays whole), in order
    for (int i = 0; i < N_LOBES; i++) {
        lobe_t *b = &LOBES[i];
        memset(b, 0, sizeof *b);
        int kinds[6] = {0, 0, 1, 1, 2, 3};
        b->kind = kinds[i % 6];
        float side = px_sign(RNG);
        float ang;
        if (b->kind == 0 || b->kind == 3) {
            float rr = px_range(RNG, 0, 0.25f);
            ang = side > 0 ? -rr : (float)M_PI + rr;
        } else ang = -(float)M_PI / 2 + px_range(RNG, -0.6f, 0.6f);
        float sp4[4], r14[4];
        sp4[0] = px_range(RNG, 70, 170);
        sp4[1] = px_range(RNG, 0, 25);
        sp4[2] = px_range(RNG, 45, 95);
        sp4[3] = px_range(RNG, 20, 60);
        r14[0] = px_range(RNG, 12, 17);
        r14[1] = px_range(RNG, 16, 22);
        r14[2] = px_range(RNG, 13, 18);
        r14[3] = px_range(RNG, 14, 19);
        float sp = sp4[b->kind];
        b->r1 = r14[b->kind];
        if (b->kind == 3) b->t0 = POP + px_range(RNG, 0.45f, 1.5f);
        else {
            float tt = powf(i / (float)(N_LOBES - 1), 1.6f);
            b->t0 = POP + 0.6f * tt + px_range(RNG, 0, 0.03f);
        }
        b->vx = cosf(ang) * sp;
        b->vh = -sinf(ang) * sp;
        b->d = px_range(RNG, -1, 1);
        b->r0 = px_range(RNG, 5, 8);
        b->f = px_range(RNG, -0.45f, 0.4f);
        b->wob = px_range(RNG, 0, PX_TAU);
    }
}

static void step(double dt) {
    float fdt = (float)dt;
    t_ += fdt;
    float hx = 0;
    if (can_step(&CAN, fdt, &hx)) {
        // a clink: a few bright specks and a puff of dust
        for (int i = 0; i < 3; i++) {
            float vx = px_range(RNG, -70, 70), vy = -px_range(RNG, 40, 110), life = px_range(RNG, 0.06f, 0.14f);
            px_ps_spawn(&px_ps_shared, PK_SPARK, hx, -1, vx, vy, life, PX_WHITE, 1, 0, 0);
        }
        for (int i = 0; i < 3; i++) {
            float x = hx + px_range(RNG, -2, 2);
            float vx = px_sign(RNG) * px_range(RNG, 10, 40);
            float vy = -px_range(RNG, 4, 14);
            float life = px_range(RNG, 0.3f, 0.55f), size = px_range(RNG, 1.4f, 2.4f);
            px_ps_spawn(&px_ps_shared, PK_DUST, x, -0.5f, vx, vy, life, GRIT_C[2], size, 0, 0);
        }
    }
    if (t_ < POP) {
        // the fuse: sparks spitting off its tip, quicker as it burns down, and a thread of smoke
        float fx = CAN.x + sinf(CAN.a) * (R0 + 2.5f), fy = CAN.y - cosf(CAN.a) * (R0 + 2.5f);
        float hurry = px_smooth(POP - 0.4f, POP, t_);
        if (px_chance(RNG, (26 + 50 * hurry) * fdt)) {
            float vx = px_range(RNG, -50, 50), vy = -px_range(RNG, 30, 100), life = px_range(RNG, 0.08f, 0.18f);
            px_ps_spawn(&px_ps_shared, PK_SPARK, fx, fy, vx, vy, life, PX_WHITE, 1, 0, 0);
        }
        if (px_chance(RNG, 8 * fdt)) {
            float vx = px_range(RNG, -4, 4), vy = -px_range(RNG, 10, 18), life = px_range(RNG, 0.5f, 0.8f), size = px_range(RNG, 1, 1.8f);
            px_ps_spawn(&px_ps_shared, PK_VAPOUR, fx, fy - 1, vx, vy, life, C[5], size, 0, 0);
        }
    } else if (!popped) {
        popped = 1;
        // the pop: a flash, a soft light that dies fast, sparks and grit, the canister jolted
        px_lights_add(&LIGHTS, CAN.x, -9, 64, C[6], 0.75f, 0.22f);
        px_lights_add(&LIGHTS, CAN.x, -5, 22, PX_WHITE, 0.7f, 0.06f);
        for (int i = 0; i < 30; i++) {
            float a = px_range(RNG, -(float)M_PI - 0.35f, 0.35f), sp = px_range(RNG, 120, 300);
            float life = px_range(RNG, 0.15f, 0.4f);
            px_ps_spawn(&px_ps_shared, PK_SPARK, CAN.x, -5, cosf(a) * sp, sinf(a) * sp - 40, life, PX_WHITE, 1, 0, 0);
        }
        for (int i = 0; i < 26; i++) {
            float u = px_range(RNG, -1, 1), a = -(float)M_PI / 2 + u * 0.9f, sp = px_range(RNG, 80, 220) * (1 - 0.35f * fabsf(u));
            float life = px_range(RNG, 0.9f, 1.6f);
            px_col pc = GRIT_C[px_int(RNG, 0, 2)];
            float sg = px_chance(RNG, 0.35f) ? 2 : 1;
            px_ps_spawn(&px_ps_shared, PK_GRIT, CAN.x + u * 4, -1, cosf(a) * sp, sinf(a) * sp, life, pc, sg, 0, 0);
        }
        CAN.vy = -95;
        CAN.vx = px_range(RNG, -25, 25);
        CAN.va = px_sign(RNG) * 9;
        CAN.rest = 0;
    }
    // the cloud: lobes slide out low, slow, then rise as they billow; a breeze takes them late on
    float wind = 6 * px_smooth(1.8f, 3.2f, t_);
    for (int i = 0; i < N_LOBES; i++) {
        lobe_t *b = &LOBES[i];
        if (!b->on) {
            if (t_ < b->t0) continue;
            b->on = 1;
            b->x = CAN.x + px_range(RNG, -2, 2);
            b->h = 1;
        }
        b->age += fdt;
        b->vx -= b->vx * 2.4f * fdt;
        // rollers hug the floor for a while; everything rises as it billows, gently
        float push;
        switch (b->kind) {
            case 0: push = 14 * px_smooth(0.7f, 1.6f, b->age); break;
            case 1: push = 3 + 9 * px_smooth(0.8f, 1.8f, b->age); break;
            case 2: push = 6 + 12 * px_smooth(0.3f, 1.4f, b->age); break;
            default: push = 10 * px_smooth(0.8f, 1.6f, b->age); break;
        }
        b->vh += push * fdt;
        b->vh -= b->vh * 1.6f * fdt;
        b->x += (b->vx + wind) * fdt;
        b->h = fmaxf(0, b->h + b->vh * fdt);
        // thinning, it sheds wisps that drift off
        float k = thin_of(b);
        if (k > 0.12f && k < 0.85f && px_chance(RNG, 1.8f * fdt)) {
            float r = radius_of(b);
            float life = fminf(px_range(RNG, 1, 1.6f), DUR - 0.15f - t_);
            if (life > 0.3f) {
                float x = b->x + px_range(RNG, -r, r) * 0.5f;
                float y = -(b->h + r * 1.4f);
                float vx = wind + px_range(RNG, -6, 10);
                float vy = -px_range(RNG, 8, 20);
                float size = r * px_range(RNG, 0.3f, 0.45f);
                px_ps_spawn(&px_ps_shared, PK_VAPOUR, x, y, vx, vy, life, C[4], size, 0, 0);
            }
        }
    }
    // the spent canister keeps smoking a little
    if (t_ > POP + 0.5f && t_ < 4.1f && px_chance(RNG, 4 * fdt)) {
        float vx = px_range(RNG, -3, 3), vy = -px_range(RNG, 8, 16), life = px_range(RNG, 0.6f, 0.9f), size = px_range(RNG, 1.5f, 2.5f);
        px_ps_spawn(&px_ps_shared, PK_VAPOUR, CAN.x, CAN.y - 3, vx, vy, life, C[4], size, 0, 0);
    }
    px_ps_update(&px_ps_shared, fdt);
    px_ps_cull(&px_ps_shared, X0, Y0, X1, Y1);
    px_fade_edges(&px_ps_shared, X0, X1, 20, Y1);
    px_lights_update(&LIGHTS, fdt);
}

// far lobes behind, near ones in front; each a cel-shaded ball. The cloud is lit from above, so lobes low in it sit in its
// shadow a step darker; anything nearing the top of the canvas thins out
static void clouds(int back) {
    int any = 0;
    float top = 0;
    for (int i = 0; i < N_LOBES; i++) {
        const lobe_t *b = &LOBES[i];
        if (!b->on) continue;
        any = 1;
        float t2 = -(b->h + radius_of(b) * 1.92f);
        if (t2 < top) top = t2;
    }
    if (!any) return;
    // draw the lobes of this side, nearest the far end first (sorted by d)
    int order[N_LOBES], n = 0;
    for (int i = 0; i < N_LOBES; i++) {
        const lobe_t *b = &LOBES[i];
        if (!b->on) continue;
        if ((b->d < -0.35f) != (back != 0)) continue;
        order[n++] = i;
    }
    for (int i = 1; i < n; i++) {
        int v = order[i], j = i - 1;
        while (j >= 0 && LOBES[order[j]].d > LOBES[v].d) { order[j + 1] = order[j]; j--; }
        order[j + 1] = v;
    }
    for (int q = 0; q < n; q++) {
        const lobe_t *b = &LOBES[order[q]];
        float r = radius_of(b), y = -(b->h + r * 0.92f) + b->d * 2.5f, k = thin_of(b);
        float a = fminf(1, b->age / 0.05f) * powf(1 - k, 1.4f) * 0.97f * (1 - px_smooth(-ORIGIN_Y + 34, -ORIGIN_Y + 6, y - r));
        if (a <= 0.01f) continue;
        float shade = (y - top) / fmaxf(20, -top) > 0.55f ? 1 : 0;
        float dark = fminf(2, shade + (k > 0.6f ? 1 : 0));
        px_lobe(b->x, y, r, SM, 5, SM, 5, 0, 0, a, b->d, (int)dark, 1);
    }
}

// a round canister turned by its roll: dark metal lit from the top left, a red band, an outline, and a fuse on top
// while it's live (spent, its cap is blown off)
typedef struct { float x, y, sa, ca, a; int live; } can_ctx;
static px_col can_shader(float px, float py, pp_out *out, void *ctx) {
    const can_ctx *c = ctx;
    float dx = px - c->x, dy = py - c->y, d = hypotf(dx, dy);
    if (d > R0 + 1) return 0;
    out->a = c->a;
    if (d > R0) return PX_HEX(0x1a1422);
    float v = -dx * c->sa + dy * c->ca, lit = -(dx * 0.6f + dy * 0.8f) / R0;
    if (fabsf(v) < 0.9f) return BAND[lit > 0.3f ? 2 : lit > -0.4f ? 1 : 0];
    if (d < R0 * 0.5f && lit > 0.45f) return K[4];
    return K[lit > 0.5f ? 3 : lit > 0 ? 2 : lit > -0.5f ? 1 : 0];
}

static void draw_canister(int live, float a) {
    const canister_t *c = &CAN;
    float ca = cosf(c->a), sa = sinf(c->a);
    can_ctx cc = {c->x, c->y, sa, ca, a, live};
    pp_shade(c->x - R0 - 2, c->y - R0 - 2, c->x + R0 + 2, c->y + R0 + 2, can_shader, &cc);
    float cx = c->x + sa * R0, cy = c->y - ca * R0;
    if (live) pp_line_alpha(cx, cy, cx + sa * 2.5f, cy - ca * 2.5f, CANISTER_SMOKE, a);
    else pp_dot(cx, cy, K[0], a);
}

static void draw(float unused) {
    (void)unused;
    const float t = t_;
    // back: the soft smoke and the back lobes
    px_sim_draw(&px_ps_shared, SM, 0);
    clouds(1);

    // the canister: live with its fuse burning, then spent; it fades as the last smoke clears
    float fade = 1 - px_smooth(4.3f, 4.8f, t);
    if (fade > 0) draw_canister(t < POP, fade);
    if (t < POP) {
        float fx = CAN.x + sinf(CAN.a) * (R0 + 2.5f), fy = CAN.y - cosf(CAN.a) * (R0 + 2.5f);
        pp_px(fx, fy, sinf(t * 50) > 0 ? PX_WHITE : SPARKS[1]);
        pp_glow(fx, fy, 6, SPARKS[2], 0.45f + 0.2f * sinf(t * 37));
    }
    clouds(0);
    px_sim_draw(&px_ps_shared, SM, 1);
    // the flash of the pop
    float u = t - POP;
    if (u >= 0 && u < 0.067f) {
        pp_circle_c(CAN.x, -5, 6.5f, C[5]);
        pp_circle_c(CAN.x, -5, 4.5f, PX_WHITE);
    }
    if (u >= 0 && u < 0.16f) {
        px_col fr[4] = {C[3], C[4], C[5], C[6]};
        px_flare(CAN.x, -5, 22 * (1 - u / 0.16f), 1 - u / 0.16f, fr, 4);
    }
    if (u >= 0 && u < 0.35f) px_pool(CAN.x, 1, 50, 8, C[6], 0.5f * (1 - u / 0.35f));
    px_lights_draw(&LIGHTS);
}

const px_effect_t px_fx_smoke_bomb = {
    .name = "smoke bomb", .kind = "explosion", .w = SIZE_W, .h = SIZE_H, .ox = ORIGIN_X, .oy = ORIGIN_Y, .duration = DUR,
    .loop = 0, .bg = PX_BG_GROUND, .draw = draw, .start = start, .step = step,
};
