#include "dirty.h"

#include "game.h"

#define STRIPS (GAME_H / GAME_STRIP_ROWS)
#define TILES  (GAME_W / GAME_TILE_W)
#define ALL    ((1u << TILES) - 1)

static uint32_t now_[STRIPS], prev_[STRIPS], out_[STRIPS];

void dirty_mark(int x0, int y0, int x1, int y1) {
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > GAME_W - 1) x1 = GAME_W - 1;
    if (y1 > GAME_H - 1) y1 = GAME_H - 1;
    if (x0 > x1 || y0 > y1) return;
    uint32_t m = 0;
    for (int t = x0 / GAME_TILE_W; t <= x1 / GAME_TILE_W; t++) m |= 1u << t;
    for (int s = y0 / GAME_STRIP_ROWS; s <= y1 / GAME_STRIP_ROWS; s++) now_[s] |= m;
}

void dirty_all(void) {
    for (int s = 0; s < STRIPS; s++) now_[s] = ALL;
}

const uint32_t *dirty_tiles(void) {
    for (int s = 0; s < STRIPS; s++) {
        out_[s] = now_[s] | prev_[s];
        prev_[s] = now_[s];
        now_[s] = 0;
    }
    return out_;
}
