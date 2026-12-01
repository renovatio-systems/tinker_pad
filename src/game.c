// Christmas: Santa, his sleigh and eight reindeer fly across a night sky, "Merry Christmas" appears, and then the sleigh keeps
// flying by at different heights.
//
// A port of xmas93, a Christmas animation Robert Sundling made on Christmas Eve 1993 for MS-DOS
// (https://github.com/RobertSundling/xmas93, MIT licence: his art is in xmas_art.c). The flights, the banner and the
// timing follow his main.c (Santa and the reindeer are drawn twice as big); the 320 x 200 picture is stretched to the
// 480 x 320 screen. His "To Mom From Bob" card and the scene where Santa drops a tree and walks over to it are left out.
//
// Controls: SET or RST plays it again from the start.
//
// How it draws: the background and every sprite are bytes that index a 256-colour palette (0 is transparent in a
// sprite). game_draw() turns one 8-row strip at a time into RGB565, the background first and then the sprites in the
// order they were made, so a later sprite is drawn over an earlier one.

#include "game.h"

#include <stdlib.h>
#include <string.h>

#include "pico/stdlib.h"
#include "xmas_art.h"

#define ORIG_W 320
#define ORIG_H 200
#define STEP_US 50000 // one animation step, the 50 ms the original waits between frames

// ---- Sprites -----------------------------------------------------------------------------
// In drawing order. Deer i has two frames, 2 + 2i and 3 + 2i, and only one of them is shown at a time.
enum { SP_SLEIGH, SP_DEER0, SP_XH = SP_DEER0 + 16, SP_XF, N_SPRITES };

typedef struct {
    const xa_picture_t *pic;
    int x, y; // top-left corner in the original 320 x 200 picture
    int k;    // how many times bigger than the original it is drawn (whole numbers)
    uint8_t shown;
} sprite_t;

// Santa, the sleigh and the reindeer are drawn this many times bigger than in the original, with their spacing and
// speed scaled to match.
#define K 2
#define FLY_SPEED 3                        // original pixels a step (2 in the original, a bit faster to match the bigger team)
#define TEAM_REL(i) (K * (190 - 22 * (i))) // deer i, from the left of the sleigh
#define TRAIN_LEN (K * 206)                // sleigh to the front deer's nose
static sprite_t spr[N_SPRITES];

static uint16_t xmap[GAME_W]; // screen column -> column of the original
static uint8_t ymap[GAME_H];  // screen row -> row of the original

static void sprite_set(int i, const xa_picture_t *pic, int k) {
    spr[i].pic = pic;
    spr[i].x = pic->x;
    spr[i].y = pic->y;
    spr[i].k = k;
    spr[i].shown = 0;
}

// ---- The script ------------------------------------------------------------------------------
enum { P_INTRO, P_FLIGHT1, P_PAUSE1, P_XH, P_XF, P_FLIGHT, P_REST };
static int phase, count; // the phase, and steps taken in it
static int blink;        // the deer's legs alternate each step
static uint64_t last_us, acc_us;
static uint32_t rng_state;

static int random100(void) {
    rng_state = rng_state * 1664525u + 1013904223u;
    return (int)((rng_state >> 16) % 100u);
}

// The sleigh and its reindeer start off the left edge of the picture at height y.
static void start_flight(int y) {
    spr[SP_SLEIGH].x = -TRAIN_LEN;
    spr[SP_SLEIGH].y = y;
    spr[SP_SLEIGH].shown = 1;
    for (int i = 0; i < 8; i++) {
        int d = abs(3 - i); // the middle of the team flies a little lower
        sprite_t *a = &spr[SP_DEER0 + 2 * i], *b = &spr[SP_DEER0 + 2 * i + 1];
        a->x = b->x = spr[SP_SLEIGH].x + TEAM_REL(i);
        a->y = y + K * (2 - d);
        b->y = y + K * (1 - d);
    }
    count = 0;
}

// One step of a flight: everything moves right and the deer change legs.
static void fly_step(void) {
    spr[SP_SLEIGH].x += FLY_SPEED;
    for (int i = 0; i < 8; i++) {
        sprite_t *a = &spr[SP_DEER0 + 2 * i], *b = &spr[SP_DEER0 + 2 * i + 1];
        a->x += FLY_SPEED;
        b->x += FLY_SPEED;
        a->shown = blink ? 1 : 0;
        b->shown = blink ? 0 : 1;
    }
    blink = 1 - blink;
}

void game_init(void) {
    sprite_set(SP_SLEIGH, &xa_reins, K);
    for (int i = 0; i < 8; i++) {
        sprite_set(SP_DEER0 + 2 * i, &xa_deer1, K);
        sprite_set(SP_DEER0 + 2 * i + 1, &xa_deer2, K);
    }
    sprite_set(SP_XH, &xa_xmash, 1);
    sprite_set(SP_XF, &xa_xmasf, 1);
    for (int x = 0; x < GAME_W; x++) xmap[x] = (uint16_t)(x * ORIG_W / GAME_W);
    for (int y = 0; y < GAME_H; y++) ymap[y] = (uint8_t)(y * ORIG_H / GAME_H);
    phase = P_INTRO;
    count = 0;
    blink = 0;
    last_us = time_us_64();
    acc_us = 0;
    rng_state = (uint32_t)last_us | 1u;
}

// One animation step: the original's loops, one pass at a time.
static void step(void) {
    switch (phase) {
    case P_INTRO: // the empty night sky for two seconds
        if (++count >= 40) { start_flight(81); phase = P_FLIGHT1; }
        break;

    case P_FLIGHT1:
        fly_step();
        if (++count >= 280) { count = 0; phase = P_PAUSE1; }
        break;

    case P_PAUSE1:
        if (++count >= 8) { count = 0; spr[SP_XH].shown = 1; phase = P_XH; } // the dark banner flashes up
        break;

    case P_XH:
        if (++count >= 5) { // then the red one stays
            count = 0;
            spr[SP_XH].shown = 0;
            spr[SP_XF].shown = 1;
            phase = P_XF;
        }
        break;

    case P_XF: // (the original shows a "To Mom From Bob" card here for six seconds)
        if (++count >= 120) { start_flight(86 + random100() - 50); phase = P_FLIGHT; }
        break;

    case P_FLIGHT: // from now on the sleigh keeps flying by at a different height each time
        fly_step();
        if (++count >= 290) { count = 0; phase = P_REST; }
        break;

    case P_REST:
        if (++count >= 100) { start_flight(86 + random100() - 50); phase = P_FLIGHT; }
        break;
    }
}

void game_update(uint8_t held, uint8_t pressed) {
    (void)held;
    if (pressed & (JOY_SET | JOY_RESET)) {
        game_init();
        return;
    }
    uint64_t now = time_us_64();
    acc_us += now - last_us;
    last_us = now;
    if (acc_us > 4 * STEP_US) acc_us = 4 * STEP_US; // after a stall, don't rush to catch up
    while (acc_us >= STEP_US) {
        acc_us -= STEP_US;
        step();
    }
}

// ---- Drawing -----------------------------------------------------------------------------------
void game_draw(uint16_t *buf, int y0, int rows) {
    const uint16_t *pal = xa_pal;
    for (int r = 0; r < rows; r++) {
        int y = y0 + r, sy = ymap[y];
        uint16_t *out = buf + r * GAME_W;
        const uint8_t *bg = xa_back.px + sy * ORIG_W;
        for (int x = 0; x < GAME_W; x++) out[x] = pal[bg[xmap[x]]];
        for (int i = 0; i < N_SPRITES; i++) {
            const sprite_t *s = &spr[i];
            if (!s->shown) continue;
            int ly = sy - s->y;
            if (ly < 0 || ly >= s->pic->h * s->k) continue;
            const uint8_t *row = s->pic->px + (ly / s->k) * s->pic->w;
            int x0 = (s->x * GAME_W) / ORIG_W - 1, x1 = ((s->x + s->pic->w * s->k) * GAME_W) / ORIG_W + 1;
            if (x0 < 0) x0 = 0;
            if (x1 > GAME_W) x1 = GAME_W;
            for (int x = x0; x < x1; x++) {
                int lx = xmap[x] - s->x;
                if (lx < 0 || lx >= s->pic->w * s->k) continue;
                lx /= s->k;
                uint8_t v = row[lx];
                if (v) out[x] = pal[v];
            }
        }
    }
}
