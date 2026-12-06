#include "cutscene.h"

#include <stdio.h>
#include <string.h>

#include "cutscene_art.h"
#include "dirty.h"
#include "gfx.h"
#include "house.h"
#include "pico/stdlib.h"
#include "sprites.h"

#define BAND_Y 246 // the dark band the words sit on

static int scene, house_no, prompt_on;
static char line1[48], line2[48];

void cutscene_init(int n, int house) {
    scene = n;
    house_no = house;
    prompt_on = 0;
    switch (n) {
    case 0: strcpy(line1, "On Christmas Eve the zombie elves"); strcpy(line2, "stole Santa's Griffin."); break;
    case 1:
        snprintf(line1, sizeof line1, "House %s rides out", houses[house].name);
        strcpy(line2, "to bring her home.");
        break;
    case 2: strcpy(line1, "They hold her in their"); strcpy(line2, "candy fortress."); break;
    default: strcpy(line1, "The Griffin is free!"); strcpy(line2, "Merry Christmas."); break;
    }
    dirty_all();
}

int cutscene_update(uint8_t pressed) {
    int on = (time_us_64() / 500000) & 1;
    if (on != prompt_on) {
        prompt_on = on;
        dirty_mark(GAME_W - 200, 4, GAME_W - 1, 34);
    }
    return (pressed & (JOY_SET | JOY_MID)) != 0;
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
    gfx_fill(0, BAND_Y, GAME_W, GAME_H - BAND_Y, RGB565(8, 8, 20));
    gfx_fill(0, BAND_Y, GAME_W, 2, houses[house_no].col);
    gfx_text_centred(BAND_Y + 12, line1, COL_WHITE, &gothic_small);
    gfx_text_centred(BAND_Y + 40, line2, COL_WHITE, &gothic_small);
    if (prompt_on) gfx_text_right(GAME_W - 8, 4, "Set to go on", COL_GOLD, &gothic_small);
}
