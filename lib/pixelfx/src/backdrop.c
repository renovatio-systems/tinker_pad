// The backdrops an effect plays in front of: drawn a row at a time straight into the strip.
#include <stdint.h>
#include <string.h>

#include "pixelfx.h"
#include "pixelfx_internal.h"

#define C565(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))

#define SKY_COL    C565(21, 19, 29)
#define FLOOR_EDGE C565(74, 66, 99)
#define FLOOR_COL  C565(43, 38, 57)
#define FLOOR_DARK C565(33, 29, 45)
#define MORTAR     C565(26, 23, 36)
#define LIGHT_COL  C565(235, 232, 240)

// Fills n pixels with one colour, two at a time and eight per pass.
void px_fill16(uint16_t *p, uint16_t c, int n) {
    if (n <= 0) return;
    if ((uintptr_t)p & 2) { *p++ = c; n--; }
    uint32_t c2 = (uint32_t)c | ((uint32_t)c << 16);
    uint32_t *w = (uint32_t *)p;
    int pairs = n >> 1;
    while (pairs >= 4) {
        w[0] = c2; w[1] = c2; w[2] = c2; w[3] = c2;
        w += 4;
        pairs -= 4;
    }
    while (pairs--) *w++ = c2;
    if (n & 1) *(uint16_t *)w = c;
}

// ---- night sky ---------------------------------------------------------------------------
// A dithered gradient from near-black at the top, plus a few stars. The stars are picked once from a
// hash and kept in a table sorted by row, so a row only visits its own.
static const uint8_t bayer[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
typedef struct { uint16_t x; uint16_t col; } star_t;
static star_t stars[1400];
static uint16_t star_row[PX_SCREEN_H + 1]; // index of each row's first star
static int stars_ready;

static uint32_t hash2(uint32_t x, uint32_t y) {
    uint32_t h = x * 374761393u + y * 668265263u + 77u * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

static uint16_t mix565(int r0, int g0, int b0, int r1, int g1, int b1, int k256) {
    return C565(r0 + (r1 - r0) * k256 / 256, g0 + (g1 - g0) * k256 / 256, b0 + (b1 - b0) * k256 / 256);
}

static void make_stars(void) {
    int n = 0;
    for (int y = 0; y < PX_SCREEN_H; y++) {
        star_row[y] = (uint16_t)n;
        for (int x = 0; x < PX_SCREEN_W && n < 1400; x++) {
            uint32_t h = hash2((uint32_t)x, (uint32_t)y) & 0xFFFF;
            if (h > 65536 - 392) { // about 0.6% of the pixels
                int k = 90 + (int)((h - (65536 - 392)) * 150 / 392); // how far towards the star colour, /256
                stars[n].x = (uint16_t)x;
                stars[n].col = mix565(21, 19, 29, 207, 200, 255, k);
                n++;
            }
        }
    }
    star_row[PX_SCREEN_H] = (uint16_t)n;
    stars_ready = 1;
}

static void sky_row(int y, uint16_t *row) {
    int t256 = y * 256 / (PX_SCREEN_H - 1);
    uint16_t c4[4];
    for (int k = 0; k < 4; k++) {
        int step = (t256 * 5 + bayer[((y & 3) << 2) | k] * 16) >> 8; // (t * 5 + bayer / 16), floored
        if (step > 4) step = 4;
        c4[k] = mix565(13, 11, 20, 34, 29, 51, step * 64);
    }
    uint32_t a = (uint32_t)c4[0] | ((uint32_t)c4[1] << 16), b = (uint32_t)c4[2] | ((uint32_t)c4[3] << 16);
    uint32_t *w = (uint32_t *)row;
    for (int x = 0; x < PX_SCREEN_W / 2; x += 4) { // 8 pixels a pass
        w[x] = a; w[x + 1] = b; w[x + 2] = a; w[x + 3] = b;
    }
    if (!stars_ready) make_stars();
    for (int i = star_row[y]; i < star_row[y + 1]; i++) row[stars[i].x] = stars[i].col;
}

// ---- stone floor -------------------------------------------------------------------------
static void ground_row(int y, int ground_y, uint16_t *row) {
    if (y < ground_y) { px_fill16(row, SKY_COL, PX_SCREEN_W); return; }
    int gy = y - ground_y;
    if (gy == 0) { px_fill16(row, FLOOR_EDGE, PX_SCREEN_W); return; }
    int r = (gy - 1) / 5;
    if ((gy - 1) % 5 == 4) { px_fill16(row, MORTAR, PX_SCREEN_W); return; }
    px_fill16(row, gy < 3 ? FLOOR_COL : FLOOR_DARK, PX_SCREEN_W);
    int off = (r & 1) ? 6 : 0;
    for (int x = (12 - off) % 12; x < PX_SCREEN_W; x += 12) row[x] = MORTAR; // a joint every 12 pixels
}

void px_backdrop_row(px_backdrop_t bd, int y, int ground_y, uint16_t *row) {
    switch (bd) {
    case PX_BG_GROUND: ground_row(y, ground_y, row); break;
    case PX_BG_SKY:    sky_row(y, row); break;
    case PX_BG_LIGHT:  px_fill16(row, LIGHT_COL, PX_SCREEN_W); break;
    case PX_BG_BLACK:  px_fill16(row, 0, PX_SCREEN_W); break;
    default:           px_fill16(row, SKY_COL, PX_SCREEN_W); break;
    }
}

void px_draw_backdrop(uint16_t *buf, int y0, int rows, px_backdrop_t bd, int ground_y) {
    for (int r = 0; r < rows; r++) px_backdrop_row(bd, y0 + r, ground_y, buf + r * PX_SCREEN_W);
}

const char *px_backdrop_name(px_backdrop_t bd) {
    static const char *const names[] = {"DARK", "FLOOR", "NIGHT SKY", "LIGHT", "BLACK", "OWN"};
    return (unsigned)bd <= PX_BG_OWN ? names[bd] : "";
}
