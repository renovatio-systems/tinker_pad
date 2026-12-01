// Pixel effects: plays the effects in lib/pixelfx one after the other, as big as they fit.
//
// Controls
//   SET          next effect
//   RST          previous effect
//   UP / DOWN    faster / slower
//   LEFT / RIGHT previous / next backdrop
//
// This file is also the example for the library: look at game_update() and game_draw() for how little
// it takes to play an effect (px_start, px_update, px_draw).

#include "game.h"

#include <stdio.h>
#include <string.h>

#include "font5x7.h"
#include "pico/stdlib.h"
#include "pixelfx.h"

// cmake -DPX_PROFILE=1 prints how long each effect takes to draw, once a second, over USB serial.
#ifndef PX_PROFILE
#define PX_PROFILE 0
#endif
#if PX_PROFILE
#include <stdio.h>
static uint32_t prof_upd_us, prof_frames, prof_draw_us;
static uint64_t prof_t0;
#endif

// ---- Settings ----------------------------------------------------------------------------
static const uint16_t speeds[] = {25, 50, 75, 100, 150, 200, 300}; // percent
#define N_SPEEDS    ((int)(sizeof speeds / sizeof speeds[0]))
#define SPEED_START 3 // 100%

// The backdrops in the order LEFT / RIGHT steps through them. The first plays each effect in front of the
// one it was made for.
static const px_backdrop_t backdrops[] = {PX_BG_OWN, PX_BG_DARK, PX_BG_GROUND, PX_BG_SKY, PX_BG_LIGHT, PX_BG_BLACK};
#define N_BACKDROPS ((int)(sizeof backdrops / sizeof backdrops[0]))

#define HOLD_US 600000 // a one-shot effect stays on its last frame this long, then plays again

#define COL_TEXT RGB565(255, 255, 255)
#define COL_GOLD RGB565(255, 210, 40)

// ---- State -------------------------------------------------------------------------------
static int cur;            // which effect
static int speed_i = SPEED_START;
static int backdrop_i;
static px_player_t player;
static uint32_t hold_us;   // how long a finished one-shot has been waiting
static uint64_t last_us;
static int full_frames; // while above 0, every strip is drawn whole (after anything on the screen but the effect changed)

static void start_effect(void) {
    uint16_t pct = speeds[speed_i];
    px_start(&player, px_effects[cur]);
    px_set_speed(&player, pct);
    hold_us = 0;
    full_frames = 1;
}

void game_init(void) {
    cur = 0;
    speed_i = SPEED_START;
    backdrop_i = 0;
    memset(&player, 0, sizeof player);
    start_effect();
    last_us = time_us_64();
}

void game_update(uint8_t held, uint8_t pressed) {
    (void)held;
    uint64_t now = time_us_64();
    uint32_t dt = (uint32_t)(now - last_us);
    last_us = now;
    if (dt > 200000) dt = 200000; // after a stall, don't jump ahead
    if (full_frames) full_frames--;

    if (pressed & JOY_SET) { cur = (cur + 1) % px_effect_count; start_effect(); }
    if (pressed & JOY_RESET) { cur = (cur + px_effect_count - 1) % px_effect_count; start_effect(); }
    if ((pressed & JOY_UP) && speed_i < N_SPEEDS - 1) { px_set_speed(&player, speeds[++speed_i]); full_frames = 1; }
    if ((pressed & JOY_DOWN) && speed_i > 0) { px_set_speed(&player, speeds[--speed_i]); full_frames = 1; }
    if (pressed & JOY_RIGHT) { backdrop_i = (backdrop_i + 1) % N_BACKDROPS; full_frames = 1; }
    if (pressed & JOY_LEFT) { backdrop_i = (backdrop_i + N_BACKDROPS - 1) % N_BACKDROPS; full_frames = 1; }

#if PX_PROFILE
    uint64_t u0 = time_us_64();
#endif
    int playing = px_update(&player, dt);
#if PX_PROFILE
    prof_upd_us += (uint32_t)(time_us_64() - u0);
    prof_frames++;
    if (time_us_64() - prof_t0 >= 1000000) {
        printf("px %s: render %lu us/frame, strips %lu us/frame, %lu frames\n", px_effects[cur]->name,
               (unsigned long)(prof_upd_us / prof_frames), (unsigned long)(prof_draw_us / prof_frames), (unsigned long)prof_frames);
        prof_t0 = time_us_64(); prof_upd_us = prof_frames = prof_draw_us = 0;
        cur = (cur + 1) % px_effect_count; // step through every effect
        start_effect();
    }
#endif
    if (!playing) { // a one-shot finished: wait a moment, then again
        hold_us += dt;
        if (hold_us >= HOLD_US) start_effect();
    }
}

// ---- Drawing -----------------------------------------------------------------------------
// The strip being drawn right now.
static uint16_t *strip;
static int strip_y0, strip_rows;

static void fill(int x, int y, int w, int h, uint16_t c) {
    int x0 = x < 0 ? 0 : x, x1 = x + w > GAME_W ? GAME_W : x + w;
    int y0 = y < strip_y0 ? strip_y0 : y;
    int y1 = y + h > strip_y0 + strip_rows ? strip_y0 + strip_rows : y + h;
    for (int yy = y0; yy < y1; yy++) {
        uint16_t *p = strip + (yy - strip_y0) * GAME_W + x0;
        for (int n = x1 - x0; n > 0; n--) *p++ = c;
    }
}

// Darkens a box to a quarter brightness, so text on top of a busy picture can be read.
static void shade(int x, int y, int w, int h) {
    int x0 = x < 0 ? 0 : x, x1 = x + w > GAME_W ? GAME_W : x + w;
    int y0 = y < strip_y0 ? strip_y0 : y;
    int y1 = y + h > strip_y0 + strip_rows ? strip_y0 + strip_rows : y + h;
    for (int yy = y0; yy < y1; yy++) {
        uint16_t *p = strip + (yy - strip_y0) * GAME_W + x0;
        for (int n = x1 - x0; n > 0; n--, p++) *p = (uint16_t)((*p & 0xE79C) >> 2);
    }
}

static int text_width(const char *s, int scale) {
    int n = (int)strlen(s);
    return n ? n * 6 * scale - scale : 0;
}

static void text(int x, int y, const char *s, uint16_t c, int scale) {
    for (; *s; s++, x += 6 * scale) {
        const uint8_t *cols = font5x7_glyph(*s);
        for (int gx = 0; gx < 5; gx++)
            for (int gy = 0; gy < 7; gy++)
                if ((cols[gx] >> gy) & 1) fill(x + gx * scale, y + gy * scale, scale, scale, c);
    }
}

// Text on a shaded box, its top-left corner at (x, y). Returns the box's width.
static int label(int x, int y, const char *s, uint16_t c) {
    int w = text_width(s, 2) + 12;
    shade(x, y, w, 26);
    text(x + 6, y + 6, s, c, 2);
    return w;
}

static void upper(char *dst, const char *src, size_t n) {
    size_t i = 0;
    for (; src[i] && i + 1 < n; i++) dst[i] = (char)(src[i] >= 'a' && src[i] <= 'z' ? src[i] - 32 : src[i]);
    dst[i] = 0;
}

// Only the part of the screen the effect covers changes from frame to frame; the labels change when you press a
// button (full_frames then redraws everything once). So main.c can skip the other strips and the columns beside it.
bool game_strip_wanted(int strip) {
    if (full_frames) return true;
    int y0 = strip * GAME_STRIP_ROWS, y1 = y0 + GAME_STRIP_ROWS;
    return y1 > player.top && y0 < player.top + player.fx->h * player.scale;
}

void game_strip_span(int strip, int *x0, int *x1) {
    (void)strip;
    if (full_frames) { *x0 = 0; *x1 = GAME_W - 1; return; }
    *x0 = player.left;
    *x1 = player.left + player.fx->w * player.scale - 1;
}

void game_draw(uint16_t *buf, int y0, int rows) {
    strip = buf;
    strip_y0 = y0;
    strip_rows = rows;

#if PX_PROFILE
    uint64_t d0 = time_us_64();
#endif
    px_draw(&player, buf, y0, rows, backdrops[backdrop_i]);
#if PX_PROFILE
    prof_draw_us += (uint32_t)(time_us_64() - d0);
#endif

    const px_effect_t *fx = px_effects[cur];
    char kind[24], name[40], line[96];
    upper(kind, fx->kind, sizeof kind);
    upper(name, fx->name, sizeof name);
    snprintf(line, sizeof line, "%s: %s", kind, name);
    label(6, 6, line, COL_GOLD);
    snprintf(line, sizeof line, "%d/%d", cur + 1, px_effect_count);
    label(GAME_W - 6 - (text_width(line, 2) + 12), 6, line, COL_TEXT);

    snprintf(line, sizeof line, "SPEED %d%%", speeds[speed_i]);
    label(6, GAME_H - 32, line, COL_TEXT);
    snprintf(line, sizeof line, "BACKDROP: %s", px_backdrop_name(backdrops[backdrop_i]));
    label(GAME_W - 6 - (text_width(line, 2) + 12), GAME_H - 32, line, COL_TEXT);
}
