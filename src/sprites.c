#include "sprites.h"

#include <math.h>
#include <string.h>

#include "gfx.h"
#include "sprite_art.h"

// ---- Drawing a picture at 3/2 size --------------------------------------------------------------------
static void blit(const sprite_t *s, int x, int y) {
    int W = s->w * 3 / 2, H = s->h * 3 / 2;
    int y0 = gfx_y0(), y1 = y0 + gfx_rows();
    int ya = y < y0 ? y0 : y, yb = y + H > y1 ? y1 : y + H;
    int xa = x < 0 ? 0 : x, xb = x + W > GAME_W ? GAME_W : x + W;
    if (ya >= yb || xa >= xb) return;
    for (int yy = ya; yy < yb; yy++) {
        const uint8_t *row = s->px + ((yy - y) * 2 / 3) * s->w;
        uint16_t *out = gfx_row(yy);
        for (int xx = xa; xx < xb; xx++) {
            uint8_t c = row[(xx - x) * 2 / 3];
            if (c) out[xx] = sa_pal[c];
        }
    }
}

// ---- Elves ----------------------------------------------------------------------------------------------
void sp_elf(int x, int y, int kind, int frame, int hp, int spin) {
    if (spin >= 0) { // the knocked-out tumble: three pictures, lined up on the middle of the elf
        static const sprite_t *const ko[3] = {&sa_elf_ko_1, &sa_elf_ko_2, &sa_elf_ko_3};
        static const int8_t dy[3] = {0, 2, 3};
        int k = spin % 3;
        blit(ko[k], x, y + dy[k]);
        return;
    }
    const sprite_t *s;
    int bob = 0;
    if (kind == ELF_RUNNER) s = (frame >> 1) & 1 ? &sa_elf_runner_b : &sa_elf_runner_a; // runners step twice as fast
    else if (kind == ELF_HELMET) { s = &sa_elf_helmet; bob = (frame >> 2) & 1 ? -1 : 0; } // one picture only, so it bobs a little
    else s = (frame >> 2) & 1 ? &sa_elf_walker_b : &sa_elf_walker_a;
    blit(s, x, y + bob);
    if (kind == ELF_HELMET && hp > 0) blit(hp > 1 ? &sa_helmet_box : &sa_helmet_box_dented, x + 3, y - 3 + bob); // worn on the head
}

// ---- Pickups, hearts, puffs, stars ------------------------------------------------------------------------
void sp_cookie(int x, int y) { blit(&sa_cookie, x, y); }
void sp_cocoa(int x, int y, int steam) { blit(steam ? &sa_cocoa_b : &sa_cocoa_a, x, y); }
// The hearts are the plain solid ones drawn in code, 9 x 8 art pixels of 3 x 3 screen pixels (27 x 24).
static const char *const HEART[8] = {
    ".rr...rr.",
    "rrrr.rrrr",
    "rrrrrrrrr",
    "rrrrrrrrr",
    ".rrrrrrr.",
    "..rrrrr..",
    "...rrr...",
    "....r....",
};
static const char *const HEART_EMPTY[8] = {
    ".EE...EE.",
    "E..E.E..E",
    "E.......E",
    "E.......E",
    ".E.....E.",
    "..E...E..",
    "...E.E...",
    "....E....",
};
void sp_heart(int x, int y, int scale, int full) {
    (void)scale;
    const char *const *rows = full ? HEART : HEART_EMPTY;
    uint16_t col = full ? RGB565(214, 40, 48) : RGB565(88, 92, 108);
    for (int r = 0; r < 8; r++)
        for (int c = 0; c < 9; c++)
            if (rows[r][c] != '.') gfx_fill(x + c * 3, y + r * 3, 3, 3, col);
}

// A star is a small white plus.
void sp_star(int x, int y) {
    gfx_fill(x - 1, y, 3, 1, COL_WHITE);
    gfx_fill(x, y - 1, 1, 3, COL_WHITE);
}
void sp_mote(int cx, int cy, int kind, int age) {
    static const sprite_t *const puff[3] = {&sa_puff_1, &sa_puff_2, &sa_puff_3};
    static const sprite_t *const spark[3] = {&sa_sparkle_1, &sa_sparkle_2, &sa_sparkle_3};
    int f = age < 4 ? 0 : age < 8 ? 1 : 2;
    blit(kind == 0 ? puff[f] : spark[f], cx - 12, cy - 12);
}

// ---- The hills ----------------------------------------------------------------------------------------------
void sp_hill_row(uint16_t *out, int row) {
    const uint8_t *src = sa_hill_tile.px + row * sa_hill_tile.w;
    int w = sa_hill_tile.w;
    for (int x = 0, c = 0; x < GAME_W; x++) {
        uint8_t v = src[c];
        if (v) out[x] = sa_pal[v];
        if (++c == w) c = 0;
    }
}

// ---- Santa and the bike -------------------------------------------------------------------------------------
// The bike picture has its two wheels drawn in (a thick tyre and a still hub); the spinning wheel pictures are drawn over the hubs, centred
// on them. Their places are in source pixels, both even so the 3/2 stretch lines up with the bike's.
#define WHEEL_REAR_X 2
#define WHEEL_FRONT_X 34
#define WHEEL_Y 16

void sp_santa(int x, int y, int wheel) {
    static const sprite_t *const wh[4] = {&sa_wheel_1, &sa_wheel_2, &sa_wheel_3, &sa_wheel_4};
    blit(&sa_santa_bike, x, y);
    blit(wh[wheel & 3], x + WHEEL_REAR_X * 3 / 2, y + WHEEL_Y * 3 / 2);
    blit(wh[(wheel + 2) & 3], x + WHEEL_FRONT_X * 3 / 2, y + WHEEL_Y * 3 / 2); // the other wheel is two steps on, so they do not turn in step
}

// ---- The candy cane ------------------------------------------------------------------------------------------
// The cane is the supplied hook picture on its own (a whole little candy cane), turned a quarter turn so it points forward with the crook up
// at the far end, then drawn bigger and turned to the swing angle. Still nearest neighbour: each screen pixel looks up the one source pixel
// it lands on, so the pixels just get bigger.
#define HOOK_W 16
#define HOOK_H 20
#define CANE_PIVOT_Y 12 // the middle of the shaft, in the turned picture: where it is held
#define CANE_SCALE 3.5f // screen pixels per picture pixel; about 70 px long
#define CANE_SCALE_BIG 5.5f // with the cocoa

static uint8_t cane_px[HOOK_W * HOOK_H];
static sprite_t cane_img;
static int cane_ready;

static void cane_build(void) {
    for (int y = 0; y < HOOK_W; y++) // a quarter turn clockwise: the new picture's (x, y) is the old one's (y, HOOK_H - 1 - x)
        for (int x = 0; x < HOOK_H; x++) cane_px[y * HOOK_H + x] = sa_cane_hook.px[(HOOK_H - 1 - x) * HOOK_W + y];
    cane_img = (sprite_t){HOOK_H, HOOK_W, cane_px};
    cane_ready = 1;
}

void sp_cane(int px, int py, int angle_deg, int big) {
    if (!cane_ready) cane_build();
    const sprite_t *s = &cane_img;
    float scale = big ? CANE_SCALE_BIG : CANE_SCALE;
    float a = angle_deg * 0.0174533f, ca = cosf(a), sa = sinf(a);
    // the corners of the picture, bigger and turned, to know which screen pixels to look at
    float cxs[4] = {0, (float)s->w, 0, (float)s->w}, cys[4] = {-CANE_PIVOT_Y, -CANE_PIVOT_Y, (float)(HOOK_W - CANE_PIVOT_Y), (float)(HOOK_W - CANE_PIVOT_Y)};
    float minx = 1e9f, maxx = -1e9f, miny = 1e9f, maxy = -1e9f;
    for (int i = 0; i < 4; i++) {
        float lx = cxs[i] * scale, ly = cys[i] * scale;
        float sx = lx * ca + ly * sa, sy = -lx * sa + ly * ca;
        if (sx < minx) minx = sx;
        if (sx > maxx) maxx = sx;
        if (sy < miny) miny = sy;
        if (sy > maxy) maxy = sy;
    }
    int y0 = gfx_y0(), y1 = y0 + gfx_rows();
    int ya = py + (int)miny - 1, yb = py + (int)maxy + 2, xa = px + (int)minx - 1, xb = px + (int)maxx + 2;
    if (ya < y0) ya = y0;
    if (yb > y1) yb = y1;
    if (xa < 0) xa = 0;
    if (xb > GAME_W) xb = GAME_W;
    if (ya >= yb || xa >= xb) return;
    // screen offset (dx, dy) from the grip -> position along the cane (lx) and across it (ly), then back to picture pixels: fixed point 16.16
    const int32_t k = (int32_t)(65536.0f / scale);
    int32_t ux = (int32_t)(ca * k), uy = (int32_t)(sa * k); // one pixel right: lx grows by ux, ly by vx
    int32_t vx = (int32_t)(sa * k), vy = (int32_t)(ca * k); // one pixel down: lx falls by uy, ly grows by vy
    for (int yy = ya; yy < yb; yy++) {
        int dx = xa - px, dy = yy - py;
        int32_t lx = dx * ux - dy * uy + 32768, ly = dx * vx + dy * vy + (CANE_PIVOT_Y << 16) + 32768;
        uint16_t *out = gfx_row(yy);
        for (int xx = xa; xx < xb; xx++, lx += ux, ly += vx) {
            int sx = lx >> 16, sy = ly >> 16;
            if ((unsigned)sx >= s->w || (unsigned)sy >= HOOK_W) continue;
            uint8_t c = s->px[sy * s->w + sx];
            if (c) out[xx] = sa_pal[c];
        }
    }
}
