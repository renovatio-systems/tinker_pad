// Santa's Candy Cane Rampage. This file only decides which scene is running: the title (title.c), the game (play.c), a pause, or the game
// over screen, and passes the buttons and the drawing on to it.
//
//   title -> playing -> paused -> playing ... -> game over -> title
//
//   SET   on the title: start.  In the game: pause.  Paused: resume.  Game over: back to the title.
//   RST   back to the title, from anywhere.
//
// The picture is drawn a strip at a time, and only the strips and tiles that changed are sent to the screen: see dirty.h.

#include "game.h"

#include <stdio.h>

#include "dirty.h"
#include "gfx.h"
#include "pico/stdlib.h"
#include "overlay_text.h"
#include "play.h"
#include "title.h"

enum { SC_TITLE, SC_PLAY, SC_PAUSE, SC_OVER };
static int scene;
static uint64_t last_us, acc_us;
#define STEP_US (1000000 / 30) // the game moves in 1/30 s steps, whatever the frame rate

// cmake -DGAME_AUTOPLAY=1 starts the game by itself and plays it (swinging the cane, riding lane to lane), for measuring the frame rate
// without anyone at the buttons. If Santa runs out of hearts it starts over.
#ifndef GAME_AUTOPLAY
#define GAME_AUTOPLAY 0
#endif

static void enter(int s);
static void start_game(void) {
    play_init();
    last_us = time_us_64();
    acc_us = 0;
    enter(SC_PLAY);
}

void game_init(void) {
    title_init();
    scene = SC_TITLE;
#if GAME_AUTOPLAY
    start_game();
#endif
}

static void enter(int s) {
    scene = s;
    dirty_all();
}

void game_update(uint8_t held, uint8_t pressed) {
    if (pressed & JOY_RESET) {
        game_init();
        return;
    }
    switch (scene) {
    case SC_TITLE:
        title_update();
        if (pressed & (JOY_SET | JOY_MID)) start_game();
        break;

    case SC_PLAY: {
#if GAME_AUTOPLAY
        {
            static unsigned n;
            n++;
            if (n % 10 == 0) pressed |= JOY_MID;
            if (n % 70 == 0) pressed |= (n / 70) & 1 ? JOY_UP : JOY_DOWN;
        }
#endif
        if (pressed & JOY_SET) {
            enter(SC_PAUSE);
            break;
        }
        uint64_t now = time_us_64();
        acc_us += now - last_us;
        last_us = now;
        if (acc_us > 3 * STEP_US) acc_us = 3 * STEP_US; // a slow frame doesn't make the game jump ahead
        int over = 0;
        while (acc_us >= STEP_US && !over) {
            acc_us -= STEP_US;
            over = play_update(held, pressed);
            pressed = 0; // a press counts once
        }
        play_mark();
        if (over) enter(SC_OVER);
        break;
    }

    case SC_PAUSE:
        if (pressed & JOY_SET) {
            last_us = time_us_64();
            enter(SC_PLAY);
        }
        break;

    case SC_OVER:
        if (pressed & JOY_SET) game_init();
#if GAME_AUTOPLAY
        else { static int t; if (++t > 60) { t = 0; game_init(); } }
#endif
        break;
    }
}

void game_draw(uint16_t *buf, int y0, int rows) {
    if (scene == SC_TITLE) {
        title_draw(buf, y0, rows);
        return;
    }
    play_draw(buf, y0, rows); // the game, frozen, is also what is behind the pause and the game over screens
    if (scene == SC_PAUSE) {
        gfx_shade(0, 34, GAME_W, GAME_H - 34);
        gfx_bitmap((GAME_W - TEXT_PAUSED_W) / 2, 90, text_paused, TEXT_PAUSED_W, TEXT_PAUSED_H, COL_WHITE);
        gfx_text_centred(200, "Set to resume", COL_GOLD, &gothic_medium);
    } else if (scene == SC_OVER) {
        char line[32];
        gfx_shade(0, 34, GAME_W, GAME_H - 34);
        gfx_bitmap((GAME_W - TEXT_GAMEOVER_W) / 2, 46, text_gameover, TEXT_GAMEOVER_W, TEXT_GAMEOVER_H, COL_RED);
        snprintf(line, sizeof line, "Score %d", play_score());
        gfx_text_centred(124, line, COL_WHITE, &gothic_large);
        snprintf(line, sizeof line, "Best %d", play_best());
        gfx_text_centred(184, line, COL_GOLD, &gothic_medium);
        gfx_text_centred(246, "Set for the title", COL_WHITE, &gothic_small);
    }
}

const uint32_t *game_dirty_tiles(void) { return dirty_tiles(); }
