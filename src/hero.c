#include "hero.h"

#include "dirty.h"
#include "gfx.h"
#include "input.h"
#include "sprites.h"

const hero_t heroes[HEROES] = {
    [HERO_SANTA] = {"Santa", "Harley Davidson", "The candy-cannon chopper", 88, 26},
    [HERO_MCLEOD] = {"Mr McLeod", "Tank", "Games teacher, full steam ahead", 80, 34},
    [HERO_STOKES] = {"Ms Stokes", "Horse", "Gallops in with her scarf flying", 58, 30},
    [HERO_T] = {"Miss T", "Royal Enfield", "Books in the satchel, foot down", 64, 30},
    [HERO_MARLOW] = {"Mrs Marlow", "Skis", "Straight down the slope, poles first", 62, 34},
    [HERO_NEATHERCOTT] = {"Mr Neathercott", "Elephant", "Howzat! The cricket master and his elephant", 66, 30},
};

void sp_hero(int h, int x, int y, int wheel) {
    if (h == HERO_SANTA) { sp_santa(x, y, wheel); return; }
    const hero_art_t *a = &hero_art[h - 1];
    int y0 = gfx_y0(), y1 = y0 + gfx_rows();
    for (int r = 0; r < 54; r++) {
        int yy = y + r;
        if (yy < y0 || yy >= y1) continue;
        uint16_t *out = gfx_row(yy);
        const uint8_t *row = a->px + r * 84;
        for (int c = 0; c < 84; c++) {
            int xx = x + c;
            if (row[c] && xx >= 0 && xx < GAME_W) out[xx] = a->pal[row[c]];
        }
    }
}

// Six cards, three across and two down.
#define CARD_W 150
#define CARD_H 92
#define CARD_GAP 10
#define CARD_X(i) (5 + ((i) % 3) * (CARD_W + CARD_GAP))
#define CARD_Y(i) (36 + ((i) / 3) * (CARD_H + 8))

static int sel, tick;

void hero_init(void) {
    sel = HERO_SANTA;
    tick = 0;
    dirty_all();
}

int hero_update(uint8_t held, uint8_t pressed) {
    (void)held;
    int was = sel;
    if ((pressed & JOY_LEFT) && sel > 0) sel--;
    if ((pressed & JOY_RIGHT) && sel < HEROES - 1) sel++;
    if ((pressed & JOY_UP) && sel >= 3) sel -= 3;
    if ((pressed & JOY_DOWN) && sel < 3) sel += 3;
    if (sel != was) dirty_all();
    if (++tick % 3 == 0) dirty_mark(CARD_X(sel) - 4, CARD_Y(sel) - 4, CARD_X(sel) + CARD_W + 4, CARD_Y(sel) + CARD_H + 4); // Santa's wheels turn
    return (pressed & (JOY_SET | JOY_MID)) ? sel : -1;
}

void hero_draw(uint16_t *buf, int y0, int rows) {
    gfx_begin(buf, y0, rows);
    for (int r = 0; r < rows; r++) {
        int y = y0 + r;
        gfx_fill(0, y, GAME_W, 1, RGB565(8 + y / 24, 10 + y / 20, 28 + y / 9));
    }
    gfx_text_centred(2, "Choose your hero", COL_WHITE, &gothic_small);
    for (int i = 0; i < HEROES; i++) {
        int x = CARD_X(i), y = CARD_Y(i), on = i == sel;
        gfx_fill(x - (on ? 3 : 0), y - (on ? 3 : 0), CARD_W + (on ? 6 : 0), CARD_H + (on ? 6 : 0), on ? COL_GOLD : RGB565(60, 64, 90));
        gfx_fill(x, y, CARD_W, CARD_H, RGB565(214, 224, 244));
        gfx_fill(x, y + 66, CARD_W, CARD_H - 66, RGB565(20, 22, 44));
        sp_hero(i, x + (CARD_W - 84) / 2, y + 8, on ? tick / 3 : 0);
        gfx_text_centred_in(x, CARD_W, y + 68, heroes[i].name, on ? COL_WHITE : RGB565(170, 176, 200), &gothic_small);
    }
    const hero_t *h = &heroes[sel];
    gfx_text(8, 252, h->ride, COL_GOLD, &gothic_small);
    gfx_text(8, 280, h->how, COL_WHITE, &gothic_small);
}
