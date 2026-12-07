// The player: advances an effect, draws its canvas, and puts the canvas over a backdrop.
#include "pixelfx.h"

#include <math.h>
#include <string.h>

#include "px_core.h"
#include "pixelfx_internal.h"

void px_set_speed(px_player_t *p, int percent) {
    p->speed_pct = (uint16_t)(percent < 10 ? 10 : percent > 400 ? 400 : percent);
}

// Per canvas row, the columns that hold something this frame (cur) and, joined with the last frame's, the ones that
// may differ from what is on the screen (changed).
#define ROWS 512 // rows the renderer tracks extents for; must match MAX_ROWS in px_core.c
static int16_t cur_x0[ROWS], cur_x1[ROWS], chg_x0[ROWS], chg_x1[ROWS];
static int fresh = 1; // the first frame of an effect: nothing earlier on the screen to compare with

static void render(const px_player_t *p) {
    const px_effect_t *fx = p->fx;
    if (fx->h <= ROWS) { // keep the last frame's extents before the canvas is cleared
        const int16_t *mn = pp_row_min(), *mx = pp_row_max();
        for (int y = 0; y < fx->h; y++) {
            chg_x0[y] = fresh ? (int16_t)fx->w : mn[y];
            chg_x1[y] = fresh ? (int16_t)-1 : mx[y];
        }
    }
    pp_begin(fx->w, fx->h, fx->ox, fx->oy);
    float t = p->t;
    if (fx->loop) t = fmodf(t, fx->duration);
    else if (t > fx->duration) t = fx->duration;
    fx->draw(t);
    if (fx->h <= ROWS) {
        const int16_t *mn = pp_row_min(), *mx = pp_row_max();
        for (int y = 0; y < fx->h; y++) {
            cur_x0[y] = mn[y];
            cur_x1[y] = mx[y];
            if (cur_x0[y] < chg_x0[y]) chg_x0[y] = cur_x0[y];
            if (cur_x1[y] > chg_x1[y]) chg_x1[y] = cur_x1[y];
        }
    }
    fresh = 0;
}

int px_strip_span(const px_player_t *p, int y0, int rows, int *x0, int *x1) {
    const px_effect_t *fx = p->fx;
    int lo = PX_SCREEN_W, hi = -1;
    for (int r = 0; r < rows; r++) {
        int sy = y0 + r - p->top;
        if (sy < 0 || sy >= fx->h * p->scale) continue;
        sy /= p->scale;
        if (fx->h > ROWS) { lo = p->left; hi = p->left + fx->w * p->scale - 1; break; } // too tall to track: the whole width
        if (chg_x1[sy] < chg_x0[sy]) continue;
        int a = p->left + chg_x0[sy] * p->scale, b = p->left + (chg_x1[sy] + 1) * p->scale - 1;
        if (a < lo) lo = a;
        if (b > hi) hi = b;
    }
    if (hi < lo) return 0;
    *x0 = lo;
    *x1 = hi;
    return 1;
}

void px_start(px_player_t *p, const px_effect_t *fx) {
    if ((uint32_t)fx->w * fx->h > PX_CANVAS_MAX) { // too big for the canvas: nothing plays (see px_draw)
        p->fx = NULL;
        p->t = 0;
        return;
    }
    int s = PX_SCREEN_W / fx->w;
    int sh = PX_SCREEN_H / fx->h;
    if (sh < s) s = sh;
    if (s > 4) s = 4;
    if (s < 1) s = 1;
    p->fx = fx;
    p->t = 0;
    p->scale = (uint8_t)s;
    fresh = 1;
    p->left = (int16_t)((PX_SCREEN_W - fx->w * s) / 2);
    p->top = (int16_t)((PX_SCREEN_H - fx->h * s) / 2);
    if (!p->speed_pct) p->speed_pct = 100;
    if (fx->start) fx->start();
    render(p);
}

int px_update(px_player_t *p, uint32_t dt_us) {
    const px_effect_t *fx = p->fx;
    if (!fx) return 0;
    double dtd = (double)dt_us * 1e-6 * p->speed_pct / 100.0;
    float dt = (float)dtd;
    if (fx->step) { // simulated effects advance in steps of at most 1/120 s, so they look the same at any speed
        int n = (int)ceil(dtd * 120 - 1e-9);
        if (n < 1) n = 1;
        for (int i = 0; i < n; i++) fx->step(dtd / n);
    }
    p->t += dt;
    if (fx->loop && p->t >= fx->duration * 1024) p->t = fmodf(p->t, fx->duration);
    render(p);
    return fx->loop || p->t < fx->duration;
}

// Compositing works in 8 bits a channel and ends by rounding to RGB565.
//
// Light is put on with a screen blend, base + light - base * light / 255, not a plain add: where the picture is
// already bright the light brightens it less, so a flame with a glow on it blooms toward white instead of
// clipping to a flat yellow, and dark areas take the full light.
//
// The smooth parts (light and translucent smoke) are dithered at the size of a screen pixel with a 4 x 4 ordered
// pattern, which hides the banding from the panel's few bits per colour. The solid pixels are not dithered, so
// the pixel art itself stays crisp.
#ifndef PX_DITHER
#define PX_DITHER 1
#endif
static const uint8_t bayer8[16] = {0, 4, 1, 5, 6, 2, 7, 3, 1, 5, 0, 4, 7, 3, 6, 2}; // 0..7
// Plain shifts, not bit replication, so a colour with no light on it dithers back to exactly itself.
static inline void expand(uint16_t c, int *r, int *g, int *b) {
    *r = (c >> 8) & 0xF8; *g = (c >> 3) & 0xFC; *b = (c << 3) & 0xF8;
}
static inline uint16_t pack_round(int r, int g, int b) {
    r = (r + 4) >> 3; g = (g + 2) >> 2; b = (b + 4) >> 3;
    if (r > 31) r = 31;
    if (g > 63) g = 63;
    if (b > 31) b = 31;
    return (uint16_t)(r << 11 | g << 5 | b);
}
static inline uint16_t pack_dither(int r, int g, int b, int sx, int sy) {
    int d = bayer8[((sy & 3) << 2) | (sx & 3)];
    r = (r + d) >> 3; g = (g + (d >> 1)) >> 2; b = (b + d) >> 3;
    if (r > 31) r = 31;
    if (g > 63) g = 63;
    if (b > 31) b = 31;
    return (uint16_t)(r << 11 | g << 5 | b);
}
static inline int screen_blend(int base, int light) { return base + light - ((base * light * 257) >> 16); }

void px_draw(const px_player_t *p, uint16_t *buf, int y0, int rows, px_backdrop_t bd) {
    const px_effect_t *fx = p->fx;
    if (!fx) { // no effect (too big for the canvas): the backdrop alone, black when none is given
        memset(buf, 0, (size_t)rows * PX_SCREEN_W * sizeof *buf);
        return;
    }
    if (bd == PX_BG_OWN) bd = (px_backdrop_t)fx->bg;
    const int scale = p->scale, w = fx->w, h = fx->h;
    const int ground_y = p->top + fx->oy * scale;
    const uint16_t *cv = pp_canvas();
    const uint8_t *al = pp_alpha(), *lt = pp_lightplane();
    // Each effect pixel covers `scale` rows. When the backdrop is the same on the next of those rows and nothing in
    // the row is dithered (a dither pattern differs from row to row), the row is copied instead of worked out again.
    static uint16_t bg_a[PX_SCREEN_W], bg_b[PX_SCREEN_W];
    uint16_t *bg = bg_a, *bg_prev = bg_b;
    int prev_sy = -1, prev_smooth = 0;

    for (int r = 0; r < rows; r++) {
        int y = y0 + r;
        uint16_t *row = buf + r * PX_SCREEN_W;
        px_backdrop_row(bd, y, ground_y, bg);
        int sy = y - p->top;
        if (sy < 0 || sy >= h * scale) {
            memcpy(row, bg, sizeof bg_a);
            prev_sy = -1;
            continue;
        }
        sy /= scale;
        int smooth_row = 0;
        if (sy == prev_sy && !prev_smooth && memcmp(bg, bg_prev, sizeof bg_a) == 0) {
            memcpy(row, row - PX_SCREEN_W, sizeof bg_a);
        } else {
            memcpy(row, bg, sizeof bg_a);
            const uint16_t *cr = cv + sy * w;
            const uint8_t *ar = al + sy * w, *lr = lt + sy * w * 3;
            uint16_t *d = row + p->left;
            int xa = 0, xb = w - 1;
            if (h <= ROWS) { xa = cur_x0[sy]; xb = cur_x1[sy]; }
            d += xa * scale;
            for (int x = xa; x <= xb; x++, d += scale) {
                int a = ar[x];
                const uint8_t *l = lr + x * 3;
                int lr_ = l[0], lg_ = l[1], lb_ = l[2];
                int lit = lr_ | lg_ | lb_;
                if (!a && !lit) continue;
                int cr8 = 0, cg8 = 0, cb8 = 0;
                if (a) expand(cr[x], &cr8, &cg8, &cb8);
                int smooth = PX_DITHER && (lit || a < 253);
                smooth_row |= smooth;
                // The backdrop under a block of pixels is usually one colour, so one blend serves the block.
                uint16_t last_bg = 0, last_out = 0;
                int pr = 0, pg = 0, pb = 0;
                for (int k = 0; k < scale; k++) {
                    uint16_t bg565 = d[k];
                    if (!k || bg565 != last_bg) {
                        expand(bg565, &pr, &pg, &pb);
                        if (a >= 253) { pr = cr8; pg = cg8; pb = cb8; }
                        else if (a) { pr += ((cr8 - pr) * a) / 255; pg += ((cg8 - pg) * a) / 255; pb += ((cb8 - pb) * a) / 255; }
                        if (lit) { pr = screen_blend(pr, lr_); pg = screen_blend(pg, lg_); pb = screen_blend(pb, lb_); }
                        last_bg = bg565;
                        if (!smooth) last_out = a >= 253 ? cr[x] : pack_round(pr, pg, pb); // solid colours go through untouched
                    }
                    d[k] = smooth ? pack_dither(pr, pg, pb, p->left + x * scale + k, y) : last_out;
                }
            }
        }
        prev_sy = sy;
        prev_smooth = smooth_row;
        uint16_t *t_ = bg; bg = bg_prev; bg_prev = t_;
    }
}

// For tests on a computer: draws the canvas for the player's current time without advancing it.
void px_render_for_test(const px_player_t *p) { render(p); }
