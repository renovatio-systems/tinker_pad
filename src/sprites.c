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
void sp_heart(int x, int y, int scale, int full) {
    (void)scale;
    blit(full ? &sa_heart_full : &sa_heart_empty, x, y);
}
void sp_star(int x, int y) {
    int y0 = gfx_y0(), y1 = y0 + gfx_rows();
    if (y + sa_star.h <= y0 || y >= y1) return;
    for (int r = 0; r < sa_star.h; r++) { // stars are drawn at their own size, they are small
        int yy = y + r;
        if (yy < y0 || yy >= y1) continue;
        uint16_t *out = gfx_row(yy);
        for (int c = 0; c < sa_star.w; c++) {
            uint8_t v = sa_star.px[r * sa_star.w + c];
            int xx = x + c;
            if (v && xx >= 0 && xx < GAME_W) out[xx] = sa_pal[v];
        }
    }
}
void sp_mote(int cx, int cy, int kind, int age) {
    static const sprite_t *const puff[3] = {&sa_puff_1, &sa_puff_2, &sa_puff_3};
    static const sprite_t *const spark[3] = {&sa_sparkle_1, &sa_sparkle_2, &sa_sparkle_3};
    int f = age < 4 ? 0 : age < 8 ? 1 : 2;
    blit(kind == 0 ? puff[f] : spark[f], cx - 12, cy - 12);
}

// ---- The hills ----------------------------------------------------------------------------------------------
void sp_hill_row(uint16_t *out, int row) {
    const uint8_t *src = sa_hill_tile.px + (row * 2 / 3) * sa_hill_tile.w;
    for (int x = 0; x < GAME_W; x++) {
        uint8_t c = src[(x * 2 / 3) % sa_hill_tile.w];
        if (c) out[x] = sa_pal[c];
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
// The cane is put together once from the supplied pieces: one or two striped bars end to end, and the hook turned a quarter turn so its crook
// points up at the far end. It is then drawn turned to the swing angle, still nearest neighbour (each screen pixel looks up the one source
// pixel it lands on).
#define BAR_W 48
#define BAR_H 16
#define HOOK_W 16
#define HOOK_H 20
#define CANE_ROWS 20      // 16 for the bar and 4 more for the hook above it
#define CANE_BAR_Y 4
#define CANE_PIVOT_Y 12   // the middle of the bar, in the cane picture
#define CANE_MAX_W (BAR_W * 2 + HOOK_H)

static uint8_t cane_px[2][CANE_ROWS * CANE_MAX_W];
static sprite_t cane_img[2];
static int cane_ready;

static void cane_build(void) {
    for (int big = 0; big < 2; big++) {
        int bars = big ? 2 : 1, w = bars * BAR_W + HOOK_H;
        uint8_t *px = cane_px[big];
        memset(px, 0, sizeof cane_px[big]);
        for (int b = 0; b < bars; b++)
            for (int r = 0; r < BAR_H; r++)
                memcpy(px + (CANE_BAR_Y + r) * w + b * BAR_W, sa_cane_segment.px + r * BAR_W, BAR_W);
        for (int hy = 0; hy < HOOK_W; hy++) // the hook, a quarter turn clockwise: the new picture's (x, y) is the old one's (y, HOOK_H - 1 - x)
            for (int hx = 0; hx < HOOK_H; hx++) {
                uint8_t c = sa_cane_hook.px[(HOOK_H - 1 - hx) * HOOK_W + hy];
                if (c) px[hy * w + bars * BAR_W + hx] = c;
            }
        cane_img[big] = (sprite_t){(uint8_t)w, CANE_ROWS, px};
    }
    cane_ready = 1;
}

void sp_cane(int px, int py, int angle_deg, int big) {
    if (!cane_ready) cane_build();
    const sprite_t *s = &cane_img[big ? 1 : 0];
    float a = angle_deg * 0.0174533f, ca = cosf(a), sa = sinf(a);
    // the corners of the picture, 3/2 bigger, turned, to know which screen pixels to look at
    float cxs[4] = {0, (float)s->w, 0, (float)s->w}, cys[4] = {-CANE_PIVOT_Y, -CANE_PIVOT_Y, (float)(CANE_ROWS - CANE_PIVOT_Y), (float)(CANE_ROWS - CANE_PIVOT_Y)};
    float minx = 1e9f, maxx = -1e9f, miny = 1e9f, maxy = -1e9f;
    for (int i = 0; i < 4; i++) {
        float lx = cxs[i] * 1.5f, ly = cys[i] * 1.5f;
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
    // screen offset (dx, dy) from the grip -> position along the cane (lx) and across it (ly), then 2/3 to go to source pixels: fixed point 16.16
    const int32_t k = (int32_t)(65536.0f * 2.0f / 3.0f);
    int32_t ux = (int32_t)(ca * k), uy = (int32_t)(sa * k); // one pixel right: lx grows by ux, ly by vx
    int32_t vx = (int32_t)(sa * k), vy = (int32_t)(ca * k); // one pixel down: lx falls by uy, ly grows by vy
    for (int yy = ya; yy < yb; yy++) {
        int dx = xa - px, dy = yy - py;
        int32_t lx = dx * ux - dy * uy + 32768, ly = dx * vx + dy * vy + (CANE_PIVOT_Y << 16) + 32768;
        uint16_t *out = gfx_row(yy);
        for (int xx = xa; xx < xb; xx++, lx += ux, ly += vx) {
            int sx = lx >> 16, sy = ly >> 16;
            if ((unsigned)sx >= s->w || (unsigned)sy >= CANE_ROWS) continue;
            uint8_t c = s->px[sy * s->w + sx];
            if (c) out[xx] = sa_pal[c];
        }
    }
}
