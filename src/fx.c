#include "fx.h"

#include <math.h>
#include <string.h>

#include "game.h"
#include "pico/multicore.h"
#include "pico/stdlib.h"
#include "pixelfx.h"
#include "px_core.h"

// The light is kept at a third of the detail: it is smooth anyway. This matches the light cells of px_core.c.
#define LCELL 3
#define FADE 10 // pixels over which the light fades out at the edge of the picture

extern const px_effect_t px_fx_torch;
extern const px_effect_t px_fx_flamethrower;
extern const px_effect_t px_fx_fireball;
extern const px_effect_t px_fx_fire_breath;
extern const px_effect_t px_fx_fire_tornado;

#define T_TORCH   FX_TORCH
#define T_COUNT   FX_COUNT

typedef struct {
    const px_effect_t *fx;
    int w, h;                   // the picture is the whole canvas of the effect
    int ox, oy;                 // where the effect's origin is in it
    int lw, lh;                 // the light plane's size, in cells of LCELL x LCELL canvas pixels
    float t;                    // seconds into the effect
    uint16_t *c;                // colour
    uint8_t *a;                 // opacity
    uint8_t *l;                 // light, to put on whatever is behind
} ftype_t;
static ftype_t types[T_COUNT];

// the buffers, each as big as its effect's canvas (the light is a cell for every 3 x 3 canvas pixels)
#define BUF(name, w, h) static uint16_t c_##name[(w) * (h)]; static uint8_t a_##name[(w) * (h)], l_##name[(((w) + 2) / 3) * (((h) + 2) / 3) * 3];
BUF(torch, 72, 120)
BUF(jet, 184, 104)
BUF(breath, 160, 116)
BUF(bolt, 136, 56)
BUF(tornado, 120, 152)

static volatile uint8_t want[T_COUNT];  // which effects the other core should keep drawing
static uint32_t core1_stack[1536];      // drawing an effect needs more stack than the default for the second core

static inline void expand(uint16_t c, int *r, int *g, int *b) { *r = (c >> 8) & 0xF8; *g = (c >> 3) & 0xFC; *b = (c << 3) & 0xF8; }

// Draws one moment of the effect and keeps its canvas, and the light as a small plane.
static void render(ftype_t *ty) {
    const px_effect_t *fx = ty->fx;
    pp_begin(fx->w, fx->h, fx->ox, fx->oy);
    fx->draw(fmodf(ty->t, fx->duration));
    memcpy(ty->c, pp_canvas(), ty->w * ty->h * sizeof(uint16_t));
    memcpy(ty->a, pp_alpha(), ty->w * ty->h);
    int cw, ch;
    const uint16_t *lt = pp_lightcells(&cw, &ch);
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

void fx_init(void) {
#define SET(k, name, fxname) types[k].fx = &fxname; types[k].c = c_##name; types[k].a = a_##name; types[k].l = l_##name
    SET(FX_TORCH, torch, px_fx_torch);
    SET(FX_JET, jet, px_fx_flamethrower);
    SET(FX_BREATH, breath, px_fx_fire_breath);
    SET(FX_BOLT, bolt, px_fx_fireball);
    SET(FX_TORNADO, tornado, px_fx_fire_tornado);
    for (int i = 0; i < T_COUNT; i++) {
        ftype_t *ty = &types[i];
        ty->w = ty->fx->w; ty->h = ty->fx->h;
        ty->ox = ty->fx->ox; ty->oy = ty->fx->oy;
        ty->lw = (ty->w + LCELL - 1) / LCELL;
        ty->lh = (ty->h + LCELL - 1) / LCELL;
        ty->t = 0;
    }
    memset((void *)want, 0, sizeof want);
    static int started;
    if (!started) {
        started = 1;
        for (int i = 0; i < T_COUNT; i++) render(&types[i]); // so nothing is empty while the other core gets going
        multicore_launch_core1_with_stack(core1_main, core1_stack, sizeof core1_stack);
    }
}

static const int16_t *draw_torch_x;    // the torches of the level, set by fx_update()
static int draw_torch_n;

void fx_update(int cam_x, const int16_t *torch_x, int n) {
    for (int i = 0; i < T_COUNT; i++) types[i].t += 1.0f / 30;
    draw_torch_x = torch_x;
    draw_torch_n = n;
    int seen = 0;
    for (int i = 0; i < n; i++) {
        int sx = torch_x[i] - cam_x;
        if (sx > -types[T_TORCH].ox && sx < GAME_W + types[T_TORCH].w) seen = 1;
    }
    want[T_TORCH] = (uint8_t)seen;
}

void fx_want(fx_kind_t kind, int on) { want[kind] = (uint8_t)on; }

// ---- Putting an effect over the strip ---------------------------------------------------------------------
// The same blending as the pixelfx player: the effect's colour over the screen by its opacity, then its light screened on, dithered with a 4 x 4
// pattern where it is smooth (light or see-through) so the glow does not band. `scale` makes it bigger or smaller, nearest neighbour.
static const uint8_t bayer[16] = {0, 4, 1, 5, 6, 2, 7, 3, 1, 5, 0, 4, 7, 3, 6, 2};
static inline int screen_blend(int base, int light) { return base + light - ((base * light * 257) >> 16); }

static void draw_type(const ftype_t *ty, uint16_t *strip, int y0, int rows, int x, int y, int flip, float scale) {
    int y1 = y0 + rows;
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
        const uint8_t *ar = ty->a + sy * ty->w, *lr = ty->l + (sy / LCELL) * ty->lw * 3;
        uint16_t *out = strip + (yy - y0) * GAME_W;
        int ey_ = sy < ty->h - 1 - sy ? sy : ty->h - 1 - sy;
        for (int dx = xa; dx < xb; dx++) {
            int sx = (int)(((dx - left) * (int64_t)inv) >> 16);
            if (sx >= ty->w) sx = ty->w - 1;
            if (flip) sx = ty->w - 1 - sx;
            int a = ar[sx];
            const uint8_t *lp = lr + (sx / LCELL) * 3;
            // the light is cut off at the edge of the canvas: fade it out over the last few pixels so there is no edge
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

void fx_draw_torches(uint16_t *strip, int y0, int rows, int cam_x, int feet, float scale) {
    for (int i = 0; i < draw_torch_n; i++)
        draw_type(&types[T_TORCH], strip, y0, rows, draw_torch_x[i] - cam_x, feet, i & 1, scale);
}

void fx_draw(fx_kind_t kind, uint16_t *strip, int y0, int rows, int x, int y, int facing, float scale) {
    draw_type(&types[kind], strip, y0, rows, x, y, facing < 0, scale);
}
