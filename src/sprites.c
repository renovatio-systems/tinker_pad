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
