#include "cutscene.h"

#include <stdio.h>
#include <string.h>

#include "cutscene_art.h"
#include "dirty.h"
#include "gfx.h"
#include "hero.h"
#include "house.h"
#include "pico/stdlib.h"
#include "sprites.h"

#define HOLD_TICKS 150 // the end cutscene stays up for 5 s at 30 ticks a second before a press counts
#define TEXT_Y 118     // the first line of words on the black screen, so the two lines are centred; the second goes 50 below

// Each scene has two steps: the words on a black screen (phase 0), then the picture alone (phase 1). A press moves from 0 to 1, and
// another press from 1 moves on to the next scene.
static int scene, house_no, hero_no, prompt_on, ticks, phase;
static char line1[48], line2[48];

// The pictures have no rider, so the hero is named in the words.
void cutscene_init(int n, int house, int hero) {
    scene = n;
    house_no = house;
    hero_no = hero;
    prompt_on = 0;
    ticks = 0;
    phase = 0;
    switch (n) {
    case 0: strcpy(line1, "On Christmas Eve the zombie elves"); strcpy(line2, "stole our Griffin."); break;
    case 1:
        snprintf(line1, sizeof line1, "%s sets out,", heroes[hero].name);
        snprintf(line2, sizeof line2, "for House %s, to bring her home.", houses[house].name);
        break;
    case 2:
        snprintf(line1, sizeof line1, "%s heads up to the", heroes[hero].name);
        strcpy(line2, "candy fortress.");
        break;
    default:
        snprintf(line1, sizeof line1, "%s brings the Griffin home!", heroes[hero].name);
        strcpy(line2, "Merry Christmas.");
        break;
    }
    dirty_all();
}

int cutscene_update(uint8_t pressed) {
    if (ticks < HOLD_TICKS) ticks++;
    if (scene == 3 && ticks < HOLD_TICKS) return 0; // the end scene ignores presses for its first 5 s
    int on = (time_us_64() / 500000) & 1;
    if (on != prompt_on) {
        prompt_on = on;
        dirty_mark(GAME_W - 200, 4, GAME_W - 1, 34);
    }
    if (!(pressed & (JOY_SET | JOY_MID))) return 0;
    if (phase == 0) { // the words are read: show the picture on its own
        phase = 1;
        dirty_all();
        return 0;
    }
    return 1; // the picture has been seen: time for the next scene
}

// ---- The stand-in pictures -------------------------------------------------------------------------------
static void sky(int top, int bottom, int r0, int g0, int b0, int r1, int g1, int b1) {
    for (int y = gfx_y0(); y < gfx_y0() + gfx_rows(); y++) {
        int t = y < top ? 0 : y > bottom ? 255 : (y - top) * 255 / (bottom - top);
        gfx_fill(0, y, GAME_W, 1, RGB565(r0 + (r1 - r0) * t / 255, g0 + (g1 - g0) * t / 255, b0 + (b1 - b0) * t / 255));
    }
}

static void disc(int cx, int cy, int r, uint16_t c) {
    for (int y = cy - r; y <= cy + r; y++) {
        if (y < gfx_y0() || y >= gfx_y0() + gfx_rows()) continue;
        int dy = y - cy, w = 0;
        while ((w + 1) * (w + 1) + dy * dy <= r * r) w++;
        gfx_fill(cx - w, y, 2 * w + 1, 1, c);
    }
}

static void griffin(int x, int y, int scale) { // gold body, head and wings: only a stand-in
    uint16_t gold = RGB565(210, 160, 50), dk = RGB565(150, 100, 30);
    gfx_fill(x, y, 60 * scale, 26 * scale, gold);
    gfx_fill(x + 50 * scale, y - 18 * scale, 22 * scale, 22 * scale, gold);
    gfx_fill(x + 70 * scale, y - 10 * scale, 10 * scale, 6 * scale, COL_GOLD);
    gfx_fill(x + 6 * scale, y - 24 * scale, 36 * scale, 22 * scale, dk);
    gfx_fill(x - 14 * scale, y + 10 * scale, 16 * scale, 8 * scale, gold);
    gfx_fill(x + 20 * scale, y + 6 * scale, 22 * scale, 5 * scale, COL_RED);
}

static void placeholder(int n) {
    switch (n) {
    case 0: // a snowy yard at night, the elves dragging the Griffin off
        sky(0, 200, 6, 8, 40, 20, 30, 80);
        disc(400, 60, 26, RGB565(240, 240, 210));
        gfx_fill(0, 200, GAME_W, 60, RGB565(214, 224, 244));
        griffin(150, 150, 2);
        for (int i = 0; i < 3; i++) sp_elf(60 + i * 40, 168, ELF_WALKER, i * 3, 1, -1);
        for (int i = 0; i < 2; i++) sp_elf(300 + i * 44, 168, ELF_RUNNER, i * 2, 1, -1);
        break;
    case 1: // Santa and his bike, the four banners behind
        sky(0, 200, 30, 20, 70, 150, 70, 90);
        gfx_fill(0, 200, GAME_W, 60, RGB565(214, 224, 244));
        for (int i = 0; i < HOUSES; i++) {
            gfx_fill(250 + i * 56, 60, 4, 140, RGB565(150, 120, 80));
            gfx_fill(254 + i * 56, 66, 40, 50, houses[i].col);
            if (i == house_no) gfx_fill(250 + i * 56, 56, 48, 4, COL_GOLD);
        }
        sp_santa(60, 150, 0);
        break;
    case 2: // the fortress on the horizon, Santa riding up
        sky(0, 200, 20, 6, 40, 70, 30, 80);
        gfx_fill(0, 200, GAME_W, 60, RGB565(90, 70, 100));
        gfx_fill(220, 90, 200, 110, RGB565(70, 44, 36));
        gfx_fill(200, 60, 40, 140, RGB565(90, 56, 44));
        gfx_fill(400, 70, 40, 130, RGB565(90, 56, 44));
        gfx_fill(300, 40, 40, 160, RGB565(100, 60, 46));
        for (int i = 0; i < 6; i++) gfx_fill(236 + i * 30, 120 + (i & 1) * 30, 10, 14, RGB565(110, 230, 120));
        griffin(306, 54, 1);
        sp_santa(30, 170, 0);
        break;
    default: // sunrise, Santa and the Griffin side by side, the elves in the snow
        sky(0, 220, 240, 120, 150, 255, 210, 120);
        disc(380, 150, 38, RGB565(255, 235, 150));
        gfx_fill(0, 200, GAME_W, 60, RGB565(240, 232, 244));
        griffin(230, 120, 2);
        sp_santa(70, 150, 0);
        for (int i = 0; i < 3; i++) sp_elf(60 + i * 44, 200, ELF_WALKER, 0, 1, i);
        break;
    }
}

void cutscene_draw(uint16_t *buf, int y0, int rows) {
    gfx_begin(buf, y0, rows);
    if (phase == 0) { // the words on black, with the house colour along the top and bottom edges
        gfx_fill(0, 0, GAME_W, GAME_H, RGB565(0, 0, 0));
        gfx_fill(0, 0, GAME_W, 3, houses[house_no].col);
        gfx_fill(0, GAME_H - 3, GAME_W, 3, houses[house_no].col);
        if (scene == 1 || scene == 2) sp_hero(hero_no, (GAME_W - 84) / 2, 40, 0); // the rider, above the words, background left transparent
        gfx_text_centred(TEXT_Y, line1, COL_WHITE, &gothic_medium);
        gfx_text_centred(TEXT_Y + 50, line2, COL_WHITE, &gothic_medium);
    } else { // the picture alone
        const cs_art_t *art = cs_art[scene];
        if (art) {
            for (int r = 0; r < rows; r++) {
                uint16_t *out = buf + r * GAME_W;
                const uint8_t *px = art->px + (y0 + r) * GAME_W;
                for (int x = 0; x < GAME_W; x++) out[x] = art->pal[px[x]];
            }
        } else {
            placeholder(scene);
        }
    }
    if (prompt_on) gfx_text_right(GAME_W - 8, 4, "Set to go on", COL_GOLD, &gothic_small);
}
