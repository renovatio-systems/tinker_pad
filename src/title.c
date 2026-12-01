// The title scene: see title.h.
//
// The 320 x 200 xmas93 picture is stretched to the 480 x 320 screen. The background and every sprite are bytes that index a 256-colour palette
// (0 is transparent in a sprite); title_draw() turns one 8-row strip at a time into RGB565, the background first and then the sprites in the
// order they were made, so a later sprite is drawn over an earlier one. The scene order and timing follow the original's main.c, with Santa and
// the reindeer drawn twice as big, and the game's name, in solid red, in place of the original "Merry Christmas" lettering.

#include "title.h"
#include "title_name.h"

#include <stdlib.h>
#include <string.h>

#include "dirty.h"
#include "game.h"
#include "gfx.h"
#include "pico/stdlib.h"
#include "xmas_art.h"

#define ORIG_W 320
#define ORIG_H 200
#define STEP_US 50000 // one animation step, the 50 ms the original waits between frames

// ---- Sprites -----------------------------------------------------------------------------
// Deer i has two frames, 2 + 2i and 3 + 2i, and only one of them is shown at a time.
enum { SP_SLEIGH, SP_DEER0, N_SPRITES = SP_DEER0 + 16 };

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

// ---- The name -------------------------------------------------------------------------------------
// The name is two blackletter bitmaps (title_name.h): "Santa's Candy Cane" and "RAMPAGE!".
#define NAME3_Y 20  // "Merry Christmas", big, on top
#define NAME1_Y 90  // then the name: "Santa's Candy Cane"
#define NAME2_Y 126 // and "RAMPAGE!"
#define PROMPT "Press Set"
#define PROMPT_Y 250

// ---- The script ------------------------------------------------------------------------------
enum { P_INTRO, P_FLIGHT1, P_PAUSE1, P_FLASH, P_NAME, P_FLIGHT, P_REST };
static int phase, count; // the phase, and steps taken in it
static int blink;        // the deer's legs alternate each step
static int name_shown;   // 0 not yet, 1 the dark flash, 2 the red name
static int prompt_on;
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

void title_init(void) {
    sprite_set(SP_SLEIGH, &xa_reins, K);
    for (int i = 0; i < 8; i++) {
        sprite_set(SP_DEER0 + 2 * i, &xa_deer1, K);
        sprite_set(SP_DEER0 + 2 * i + 1, &xa_deer2, K);
    }
    for (int x = 0; x < GAME_W; x++) xmap[x] = (uint16_t)(x * ORIG_W / GAME_W);
    for (int y = 0; y < GAME_H; y++) ymap[y] = (uint8_t)(y * ORIG_H / GAME_H);
    phase = P_INTRO;
    count = 0;
    blink = 0;
    name_shown = 0;
    prompt_on = 0;
    last_us = time_us_64();
    acc_us = 0;
    rng_state = (uint32_t)last_us | 1u;
    dirty_all();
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
        if (++count >= 8) { count = 0; name_shown = 1; phase = P_FLASH; } // the dark name flashes up
        break;

    case P_FLASH:
        if (++count >= 5) { // then the red one stays
            count = 0;
            name_shown = 2;
            phase = P_NAME;
        }
        break;

    case P_NAME:
        if (++count >= 40) { start_flight(86 + random100() - 50); phase = P_FLIGHT; }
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

void title_update(void) {
    uint64_t now = time_us_64();
    acc_us += now - last_us;
    last_us = now;
    if (acc_us > 4 * STEP_US) acc_us = 4 * STEP_US; // after a stall, don't rush to catch up
    int before = name_shown;
    while (acc_us >= STEP_US) {
        acc_us -= STEP_US;
        step();
    }
    if (name_shown != before) dirty_mark(0, NAME3_Y - 4, GAME_W - 1, NAME2_Y + NAME_LINE2_H + 4);

    // the prompt blinks once the name is up
    int on = name_shown == 2 && ((now / 500000) & 1);
    if (on != prompt_on) {
        prompt_on = on;
        dirty_mark(0, PROMPT_Y - 2, GAME_W - 1, PROMPT_Y + gothic_small.height + 2);
    }

    // whatever flies is redrawn where it is (and, from the last tick's marks, where it was)
    if (spr[SP_SLEIGH].shown) {
        int x0 = GAME_W, x1 = -1, y0 = GAME_H, y1 = -1;
        for (int i = 0; i < N_SPRITES; i++) {
            const sprite_t *s = &spr[i];
            if (!s->shown) continue;
            int a = s->x * GAME_W / ORIG_W - 2, b = (s->x + s->pic->w * s->k) * GAME_W / ORIG_W + 2;
            int c = s->y * GAME_H / ORIG_H - 2, d = (s->y + s->pic->h * s->k) * GAME_H / ORIG_H + 2;
            if (a < x0) x0 = a;
            if (b > x1) x1 = b;
            if (c < y0) y0 = c;
            if (d > y1) y1 = d;
        }
        if (x1 >= 0) dirty_mark(x0, y0, x1, y1);
    }
}

// ---- Drawing -----------------------------------------------------------------------------------
void title_draw(uint16_t *buf, int y0, int rows) {
    gfx_begin(buf, y0, rows);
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
                uint8_t v = row[lx / s->k];
                if (v) out[x] = pal[v];
            }
        }
    }
    if (name_shown) { // the game's name, centred on two lines: a dark red flash first, then solid red
        uint16_t c = name_shown == 1 ? COL_DKRED : COL_RED;
        gfx_bitmap((GAME_W - NAME_LINE1_W) / 2, NAME1_Y, name_line1, NAME_LINE1_W, NAME_LINE1_H, c);
        gfx_bitmap((GAME_W - NAME_LINE2_W) / 2, NAME2_Y, name_line2, NAME_LINE2_W, NAME_LINE2_H, c);
        gfx_bitmap((GAME_W - NAME_LINE3_W) / 2, NAME3_Y, name_line3, NAME_LINE3_W, NAME_LINE3_H, name_shown == 1 ? COL_DKRED : COL_WHITE);
    }
    if (prompt_on) gfx_text_centred(PROMPT_Y, PROMPT, COL_WHITE, &gothic_small);
}
