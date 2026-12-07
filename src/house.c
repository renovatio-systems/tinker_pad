// The house menu: four cards in a row, one for each house, and under them the weapon of the house that is picked, shown live.
#include "house.h"

#include "dirty.h"
#include "fires.h"
#include "gfx.h"

const house_t houses[HOUSES] = {
    [HOUSE_SUMACH] = {"Sumach", "green", "Tornado streak", {"A green whoosh zooms down your lane", "and spins every elf it passes"}, RGB565(70, 200, 90), RGB565(24, 100, 44)},
    [HOUSE_WHITELEAF] = {"Whiteleaf", "yellow", "Flamethrower", {"Hold MID for a big, hot jet of fire", "Too hot? Let it cool down"}, RGB565(250, 210, 50), RGB565(140, 110, 16)},
    [HOUSE_KIMBLE] = {"Kimble", "red", "Fireball", {"A big fireball zooms down your lane.", "Fast, simple and super sure"}, RGB565(230, 50, 50), RGB565(120, 16, 24)},
    [HOUSE_CHEQUERS] = {"Chequers", "blue", "Spirit wisp", {"A blue sparkle floats down your lane", "and stops at the first elf it hits"}, RGB565(80, 150, 255), RGB565(24, 60, 140)},
};

#define CARD_W 108
#define CARD_H 118
#define CARD_GAP 12
#define CARD_X(i) (6 + (i) * (CARD_W + CARD_GAP))
#define CARD_Y 54
#define PREVIEW_Y 252

static int sel;

// Where the weapon of each house is shown under the cards, and how big: the head of the flying ones at the right, the flamethrower's nozzle
// further in so its jet fits.
static void preview_at(int house, int *x, int *y, float *scale) {
    *y = PREVIEW_Y;
    switch (house) {
    case HOUSE_WHITELEAF: *x = 322; *scale = 0.9f; break;
    case HOUSE_SUMACH: *x = 450; *scale = 0.9f; break;
    case HOUSE_CHEQUERS: *x = 450; *scale = 1.8f; break;
    default: *x = 440; *scale = 2.0f; break;
    }
}

static void pick(int i) {
    sel = i;
    weapon_select(sel);
    weapon_want(1);
    dirty_all();
}

void house_init(void) {
    fires_init(0);
    pick(HOUSE_KIMBLE);
}

int house_update(uint8_t held, uint8_t pressed) {
    (void)held;
    if ((pressed & JOY_LEFT) && sel > 0) pick(sel - 1);
    if ((pressed & JOY_RIGHT) && sel < HOUSES - 1) pick(sel + 1);
    weapon_tick();
    int x, y;
    float s;
    preview_at(sel, &x, &y, &s);
    dirty_mark(290, 186, GAME_W - 1, GAME_H - 1); // the live weapon
    if (pressed & (JOY_SET | JOY_MID)) {
        weapon_want(0);
        return sel;
    }
    return -1;
}

// A banner on a pole: the house colour with a notch at the bottom and a white diamond.
static void banner(int cx, int top, uint16_t col, uint16_t dark) {
    gfx_fill(cx - 2, top - 6, 4, 70, RGB565(150, 120, 80));          // the pole
    gfx_fill(cx - 3, top - 10, 6, 6, COL_GOLD);
    for (int r = 0; r < 56; r++) {
        int half = 28;
        if (r >= 40) {                                             // the notch: two points
            int cut = r - 40;
            gfx_fill(cx - half, top + r, half - 2 - cut, 1, col);
            gfx_fill(cx + 2 + cut, top + r, half - 2 - cut, 1, col);
        } else {
            gfx_fill(cx - half, top + r, half * 2, 1, col);
        }
    }
    gfx_fill(cx - 28, top, 56, 3, dark);
    gfx_fill(cx - 28, top, 3, 40, dark);
    gfx_fill(cx + 25, top, 3, 40, dark);
    for (int d = 0; d < 9; d++) { // the diamond
        int w = 9 - (d < 5 ? 8 - d * 2 : (d - 4) * 2);
        gfx_fill(cx - w + 1, top + 12 + d * 2, w * 2 - 1, 2, COL_WHITE);
    }
}

void house_draw(uint16_t *buf, int y0, int rows) {
    gfx_begin(buf, y0, rows);
    for (int r = 0; r < rows; r++) {
        int y = y0 + r;
        gfx_fill(0, y, GAME_W, 1, RGB565(8 + y / 24, 10 + y / 20, 28 + y / 9));
    }
    gfx_text_centred(4, "Choose your house", COL_WHITE, &gothic_medium);
    for (int i = 0; i < HOUSES; i++) {
        int x = CARD_X(i), y = CARD_Y - (i == sel ? 6 : 0);
        const house_t *h = &houses[i];
        gfx_fill(x - (i == sel ? 3 : 0), y - (i == sel ? 3 : 0), CARD_W + (i == sel ? 6 : 0), CARD_H + (i == sel ? 6 : 0), i == sel ? COL_GOLD : RGB565(60, 64, 90));
        gfx_fill(x, y, CARD_W, CARD_H, RGB565(20, 22, 44));
        banner(x + CARD_W / 2, y + 16, h->col, h->dark);
        gfx_text_centred_in(x, CARD_W, y + CARD_H - 30, h->name, i == sel ? COL_WHITE : RGB565(205, 210, 235), &gothic_small);
    }
    const house_t *h = &houses[sel];
    gfx_text(16, 190, h->weapon, h->col, &gothic_medium);
    gfx_text(16, 232, h->how[0], COL_WHITE, &gothic_small);
    gfx_text(16, 256, h->how[1], COL_WHITE, &gothic_small);
    gfx_text(16, 288, "Left Right choose, Set to pick", RGB565(150, 156, 190), &gothic_small);
    int x, y;
    float s;
    preview_at(sel, &x, &y, &s);
    weapon_draw(x, y, s);
}
