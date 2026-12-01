#include "fires.h"

#include <math.h>
#include <string.h>

#include "dirty.h"
#include "game.h"
#include "gfx.h"
#include "pico/multicore.h"
#include "pico/stdlib.h"
#include "pixelfx.h"
#include "px_core.h"

// ---- Tuning ------------------------------------------------------------------------------------------
#define FIRE_SPAWN_MIN_S 4.0f   // seconds until the next fire turns up, at least...
#define FIRE_SPAWN_MAX_S 11.0f  // ...and at most
#define FIRE_SCROLL     1.0f   // how fast they slide, as a share of the road's speed
#define FIRE_GAP        170     // a new fire waits until the last one is this far in from the right edge
#define FIRE_MAX        3

// The effects are drawn at their own size, but only the part of the canvas that ever has anything on it is kept (the brazier is 112 x 148 on its
// canvas, 72 x 129 of that is used). The light is kept at a third of the detail: it is smooth anyway.
#define LCELL 3
#define FADE 10 // pixels over which the light fades out at the edge of the kept part

extern const px_effect_t px_fx_brazier;
extern const px_effect_t px_fx_campfire;
extern const px_effect_t px_fx_fireball;

enum { T_BRAZIER, T_CAMPFIRE, T_FIREBALL, T_COUNT };

typedef struct {
    const px_effect_t *fx;
    int cx, cy, w, h;           // the part of the canvas that is kept
    int ox, oy;                 // where the effect's feet (the fireball's head) are in that part
    int lw, lh;                 // the light plane's size, in cells of LCELL x LCELL canvas pixels
    float t;                    // seconds into the effect
    uint16_t *c;                // colour
    uint8_t *a;                 // opacity
    uint8_t *l;                 // light, to put on whatever is behind
} ftype_t;
static ftype_t types[T_COUNT];

// the buffers, each as big as its picture
static uint16_t c_brazier[72 * 129], c_campfire[72 * 100], c_fireball[108 * 40];
static uint8_t a_brazier[72 * 129], a_campfire[72 * 100], a_fireball[108 * 40];
static uint8_t l_brazier[38 * 50 * 3], l_campfire[43 * 43 * 3], l_fireball[46 * 19 * 3];

typedef struct { uint8_t on, type, flip; float x; } inst_t; // x: where the fire's feet are, across the screen
static inst_t inst[FIRE_MAX];
static volatile uint8_t want[T_COUNT]; // which effects the other core should keep drawing
static uint32_t core1_stack[1536];     // drawing an effect needs more stack than the default for the second core
static int feet;
static float spawn_t;
static uint32_t rng = 12345;

static float frand(void) {
    rng = rng * 1664525u + 1013904223u;
    return (float)(rng >> 8) / 16777216.0f;
}

static inline void expand(uint16_t c, int *r, int *g, int *b) { *r = (c >> 8) & 0xF8; *g = (c >> 3) & 0xFC; *b = (c << 3) & 0xF8; }

// Draws one moment of the effect and keeps the used part of the canvas, and the light as a small plane.
static void render(ftype_t *ty) {
    const px_effect_t *fx = ty->fx;
    pp_begin(fx->w, fx->h, fx->ox, fx->oy);
    fx->draw(fmodf(ty->t, fx->duration));
    const uint16_t *cv = pp_canvas();
    const uint8_t *al = pp_alpha();
    const int W = fx->w;
    int cw, ch;
    const uint16_t *lt = pp_lightcells(&cw, &ch);
    for (int y = 0; y < ty->h; y++) {
        memcpy(ty->c + y * ty->w, cv + (ty->cy + y) * W + ty->cx, ty->w * sizeof(uint16_t));
        memcpy(ty->a + y * ty->w, al + (ty->cy + y) * W + ty->cx, ty->w);
    }
    for (int i = 0; i < cw * ch * 3; i++) ty->l[i] = (uint8_t)(lt[i] > 255 ? 255 : lt[i]); // the light cells, clamped
}

// Drawing an effect takes a good 30 ms, more than a whole frame, so the second core does it: it draws the pictures over and over for the effects
// that are on the screen, and the first core puts whatever picture is there on the screen. A picture may change while it is being put on the
// screen; the next one is nearly the same, so nobody sees it.
static void core1_main(void) {
    for (;;) {
        int idle = 1;
        for (int i = 0; i < T_COUNT; i++)
            if (want[i]) { render(&types[i]); idle = 0; }
        if (idle) sleep_ms(5);
    }
}

void fires_init(int feet_y) {
    feet = feet_y;
    types[T_BRAZIER].fx = &px_fx_brazier;
    types[T_CAMPFIRE].fx = &px_fx_campfire;
    types[T_FIREBALL].fx = &px_fx_fireball;
    // the used part of the canvas: x, y, width, height
    static const int crop[T_COUNT][4] = {{20, 10, 72, 129}, {27, 28, 72, 100}, {18, 4, 108, 40}};
    types[T_BRAZIER].c = c_brazier;   types[T_BRAZIER].a = a_brazier;   types[T_BRAZIER].l = l_brazier;
    types[T_CAMPFIRE].c = c_campfire; types[T_CAMPFIRE].a = a_campfire; types[T_CAMPFIRE].l = l_campfire;
    types[T_FIREBALL].c = c_fireball; types[T_FIREBALL].a = a_fireball; types[T_FIREBALL].l = l_fireball;
    for (int i = 0; i < T_COUNT; i++) {
        ftype_t *ty = &types[i];
        ty->cx = crop[i][0]; ty->cy = crop[i][1]; ty->w = crop[i][2]; ty->h = crop[i][3];
        ty->ox = ty->fx->ox - ty->cx;
        ty->oy = ty->fx->oy - ty->cy;
        ty->lw = (ty->fx->w + LCELL - 1) / LCELL;
        ty->lh = (ty->fx->h + LCELL - 1) / LCELL;
        ty->t = 0;
    }
    memset(inst, 0, sizeof inst);
    rng ^= (uint32_t)time_us_64() | 1u;
    spawn_t = 1.0f + frand() * 2.0f;
    memset((void *)want, 0, sizeof want);
    static int started;
    if (!started) {
        started = 1;
        render(&types[T_FIREBALL]); // so the first fireball is not empty while the other core gets going
        multicore_launch_core1_with_stack(core1_main, core1_stack, sizeof core1_stack);
    }
}

static int on_screen(int type) {
    for (int i = 0; i < FIRE_MAX; i++) if (inst[i].on && inst[i].type == type) return 1;
    return 0;
}

void fires_update(float scroll) {
    for (int i = 0; i < T_COUNT; i++) types[i].t += 1.0f / 30;
    for (int i = 0; i < 2; i++) want[i] = (uint8_t)on_screen(i);

    for (int i = 0; i < FIRE_MAX; i++) {
        inst_t *f = &inst[i];
        if (!f->on) continue;
        f->x -= scroll * FIRE_SCROLL;
        if (f->x + types[f->type].w - types[f->type].ox < 0) f->on = 0;
    }

    spawn_t -= 1.0f / 30;
    if (spawn_t <= 0) {
        int slot = -1, clear = 1;
        for (int i = 0; i < FIRE_MAX; i++) {
            if (!inst[i].on) slot = i;
            else if (inst[i].x > GAME_W - FIRE_GAP) clear = 0;
        }
        if (slot >= 0 && clear) {
            int type = frand() < 0.5f ? T_BRAZIER : T_CAMPFIRE;
            want[type] = 1;
            inst[slot] = (inst_t){1, (uint8_t)type, (uint8_t)(frand() < 0.5f), (float)(GAME_W + types[type].ox + 4)};
            spawn_t = FIRE_SPAWN_MIN_S + frand() * (FIRE_SPAWN_MAX_S - FIRE_SPAWN_MIN_S);
        } else {
            spawn_t = 0.4f; // try again soon
        }
    }
}

void fireball_want(int on) { want[T_FIREBALL] = (uint8_t)on; }

// ---- Telling the screen where things are --------------------------------------------------------------------
static void mark_type(const ftype_t *ty, int x, int y, int flip, float scale) { // x, y: where the effect's origin is on the screen
    int ox = flip ? ty->w - 1 - ty->ox : ty->ox;
    int left = x - (int)(ox * scale), top = y - (int)(ty->oy * scale);
    dirty_mark(left - 1, top - 1, left + (int)(ty->w * scale) + 2, top + (int)(ty->h * scale) + 2);
}

void fires_mark(void) {
    for (int i = 0; i < FIRE_MAX; i++)
        if (inst[i].on) mark_type(&types[inst[i].type], (int)inst[i].x, feet, inst[i].flip, 1.0f);
}

void fireball_mark(int hx, int hy, float scale) { mark_type(&types[T_FIREBALL], hx, hy, 0, scale); }

// ---- Putting an effect over the screen ----------------------------------------------------------------------
// The same blending as the pixelfx player: the effect's colour over the screen by its opacity, then its light screened on, dithered with a 4 x 4
// pattern where it is smooth (light or see-through) so the glow does not band. `scale` makes it bigger, nearest neighbour.
static const uint8_t bayer[16] = {0, 4, 1, 5, 6, 2, 7, 3, 1, 5, 0, 4, 7, 3, 6, 2};
static inline int screen_blend(int base, int light) { return base + light - ((base * light * 257) >> 16); }

static void draw_type(const ftype_t *ty, int x, int y, int flip, float scale) {
    int y0 = gfx_y0(), y1 = y0 + gfx_rows();
    int ox = flip ? ty->w - 1 - ty->ox : ty->ox;
    int left = x - (int)(ox * scale), top = y - (int)(ty->oy * scale);
    int dw = (int)(ty->w * scale), dh = (int)(ty->h * scale);
    if (top + dh <= y0 || top >= y1 || left + dw <= 0 || left >= GAME_W) return;
    const int32_t inv = (int32_t)(65536.0f / scale);
    int ya = top < y0 ? y0 : top, yb = top + dh > y1 ? y1 : top + dh;
    int xa = left < 0 ? 0 : left, xb = left + dw > GAME_W ? GAME_W : left + dw;
    for (int yy = ya; yy < yb; yy++) {
        int sy = (int)(((yy - top) * (int64_t)inv) >> 16);
        if (sy >= ty->h) sy = ty->h - 1;
        const uint16_t *cr = ty->c + sy * ty->w;
        const uint8_t *ar = ty->a + sy * ty->w, *lr = ty->l + ((ty->cy + sy) / LCELL) * ty->lw * 3;
        uint16_t *out = gfx_row(yy);
        int ey_ = sy < ty->h - 1 - sy ? sy : ty->h - 1 - sy;
        for (int dx = xa; dx < xb; dx++) {
            int sx = (int)(((dx - left) * (int64_t)inv) >> 16);
            if (sx >= ty->w) sx = ty->w - 1;
            if (flip) sx = ty->w - 1 - sx;
            int a = ar[sx];
            const uint8_t *lp = lr + ((ty->cx + sx) / LCELL) * 3;
            // the light is cut off at the edge of the kept part of the canvas: fade it out over the last few pixels so there is no edge
            int ex = sx < ty->w - 1 - sx ? sx : ty->w - 1 - sx;
            int fade = (ex < ey_ ? ex : ey_) + 1;
            if (fade > FADE) fade = FADE;
            uint8_t l[3] = {(uint8_t)(lp[0] * fade / FADE), (uint8_t)(lp[1] * fade / FADE), (uint8_t)(lp[2] * fade / FADE)};
            int lit = l[0] | l[1] | l[2];
            if (!a && !lit) continue;
            int r, g, b;
            expand(out[dx], &r, &g, &b);
            if (a >= 253) {
                expand(cr[sx], &r, &g, &b);
            } else if (a) {
                int cr8, cg8, cb8;
                expand(cr[sx], &cr8, &cg8, &cb8);
                r += ((cr8 - r) * a) / 255; g += ((cg8 - g) * a) / 255; b += ((cb8 - b) * a) / 255;
            }
            if (lit) { r = screen_blend(r, l[0]); g = screen_blend(g, l[1]); b = screen_blend(b, l[2]); }
            if (a >= 253 && !lit) { out[dx] = cr[sx]; continue; }
            int d = bayer[((yy & 3) << 2) | (dx & 3)];
            r = (r + d) >> 3; g = (g + (d >> 1)) >> 2; b = (b + d) >> 3;
            if (r > 31) r = 31;
            if (g > 63) g = 63;
            if (b > 31) b = 31;
            out[dx] = (uint16_t)(r << 11 | g << 5 | b);
        }
    }
}

void fires_draw(void) {
    for (int i = 0; i < FIRE_MAX; i++)
        if (inst[i].on) draw_type(&types[inst[i].type], (int)inst[i].x, feet, inst[i].flip, 1.0f);
}

void fireball_draw(int hx, int hy, float scale) { draw_type(&types[T_FIREBALL], hx, hy, 0, scale); }
