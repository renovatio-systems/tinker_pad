#include "fireball.h"

#include <math.h>
#include <stdbool.h>
#include <string.h>

#include "game.h"
#include "pico/multicore.h"
#include "pico/stdlib.h"
#include "pixelfx.h"
#include "px_core.h"

// The effect is 136 x 56 with its head at (112, 28). Only the middle part is ever used, so that is what
// is kept: 108 x 40 from (18, 4), with the head at (94, 24) inside it.
#define CROP_X 18
#define CROP_Y 4
#define CROP_W 108
#define CROP_H 40

#define LCELL 3  // the light is kept at a third of the detail
#define FADE  10 // pixels over which the light fades out at the edge of the kept part

extern const px_effect_t px_fx_fireball;

static uint16_t c_buf[CROP_W * CROP_H]; // colour
static uint8_t a_buf[CROP_W * CROP_H];  // opacity
static uint8_t l_buf[46 * 19 * 3];      // light, on a LCELL grid of the whole effect
static int ox, oy;                      // the head, in the crop
static int lw;                          // light cells per row of the effect
static float t;                         // seconds into the effect
static volatile uint8_t want;
static uint32_t core1_stack[1536];      // drawing the effect needs more stack than the default for core 1

static const uint8_t bayer[16] = {0, 4, 1, 5, 6, 2, 7, 3, 1, 5, 0, 4, 7, 3, 6, 2};

static inline void expand(uint16_t c, int *r, int *g, int *b) {
    *r = (c >> 8) & 0xF8;
    *g = (c >> 3) & 0xFC;
    *b = (c << 3) & 0xF8;
}

static inline int screen_blend(int base, int light) { return base + light - ((base * light * 257) >> 16); }

// Draws one moment of the effect and keeps the used part of it, with its light, in the buffers.
static void render(void) {
    const px_effect_t *fx = &px_fx_fireball;
    pp_begin(fx->w, fx->h, fx->ox, fx->oy);
    fx->draw(fmodf(t, fx->duration));
    const uint16_t *cv = pp_canvas();
    const uint8_t *al = pp_alpha();
    const int W = fx->w;
    int cw, ch;
    const uint16_t *lt = pp_lightcells(&cw, &ch);
    for (int y = 0; y < CROP_H; y++) {
        memcpy(c_buf + y * CROP_W, cv + (CROP_Y + y) * W + CROP_X, CROP_W * sizeof(uint16_t));
        memcpy(a_buf + y * CROP_W, al + (CROP_Y + y) * W + CROP_X, CROP_W);
    }
    for (int i = 0; i < cw * ch * 3 && i < (int)sizeof l_buf; i++)
        l_buf[i] = (uint8_t)(lt[i] > 255 ? 255 : lt[i]); // clamped
}

// Drawing the effect takes longer than a frame, so the second core keeps it drawn while a ball is up.
static void core1_main(void) {
    for (;;) {
        if (want) render();
        else sleep_ms(5);
    }
}

void fireball_init(void) {
    static bool started;
    if (started) return;
    started = true;
    ox = px_fx_fireball.ox - CROP_X;
    oy = px_fx_fireball.oy - CROP_Y;
    lw = (px_fx_fireball.w + LCELL - 1) / LCELL;
    render(); // so the first ball is not empty while the other core gets going
    multicore_launch_core1_with_stack(core1_main, core1_stack, sizeof core1_stack);
}

void fireball_tick(void) { t += 1.0f / 30; }

void fireball_want(int on) { want = on ? 1 : 0; }

void fireball_draw(uint16_t *strip, int y0, int rows, int hx, int hy, float scale) {
    int y1 = y0 + rows;
    int left = hx - (int)(ox * scale), top = hy - (int)(oy * scale);
    int dw = (int)(CROP_W * scale), dh = (int)(CROP_H * scale);
    if (top + dh <= y0 || top >= y1 || left + dw <= 0 || left >= GAME_W) return;

    const int32_t inv = (int32_t)(65536.0f / scale);
    int ya = top < y0 ? y0 : top, yb = top + dh > y1 ? y1 : top + dh;
    int xa = left < 0 ? 0 : left, xb = left + dw > GAME_W ? GAME_W : left + dw;
    for (int yy = ya; yy < yb; yy++) {
        int sy = (int)(((yy - top) * (int64_t)inv) >> 16);
        if (sy >= CROP_H) sy = CROP_H - 1;
        const uint16_t *cr = c_buf + sy * CROP_W;
        const uint8_t *ar = a_buf + sy * CROP_W;
        const uint8_t *lr = l_buf + ((CROP_Y + sy) / LCELL) * lw * 3;
        uint16_t *out = strip + (yy - y0) * GAME_W;
        int ey_ = sy < CROP_H - 1 - sy ? sy : CROP_H - 1 - sy;
        for (int dx = xa; dx < xb; dx++) {
            int sx = (int)(((dx - left) * (int64_t)inv) >> 16);
            if (sx >= CROP_W) sx = CROP_W - 1;
            int a = ar[sx];
            const uint8_t *lp = lr + ((CROP_X + sx) / LCELL) * 3;
            // the light is cut off at the edge of the kept part: fade it out over the last few pixels
            int ex = sx < CROP_W - 1 - sx ? sx : CROP_W - 1 - sx;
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
                r += ((cr8 - r) * a) / 255;
                g += ((cg8 - g) * a) / 255;
                b += ((cb8 - b) * a) / 255;
            }
            if (lit) {
                r = screen_blend(r, l[0]);
                g = screen_blend(g, l[1]);
                b = screen_blend(b, l[2]);
            }
            if (a >= 253 && !lit) {
                out[dx] = cr[sx];
                continue;
            }
            int d = bayer[((yy & 3) << 2) | (dx & 3)];
            r = (r + d) >> 3;
            g = (g + (d >> 1)) >> 2;
            b = (b + d) >> 3;
            if (r > 31) r = 31;
            if (g > 63) g = 63;
            if (b > 31) b = 31;
            out[dx] = (uint16_t)(r << 11 | g << 5 | b);
        }
    }
}
