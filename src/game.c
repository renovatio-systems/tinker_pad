// Candy Cannon. This file only decides which scene is running: the title (title.c), the game (play.c), a pause, or the game
// over screen, and passes the buttons and the drawing on to it.
//
//   title -> playing -> paused -> playing ... -> game over -> title   (and "reset the game?" from playing or paused)
//
//   SET   on the title: start.  In the game: pause.  Paused: resume.  Game over: back to the title.
//   RST   in a game (playing or paused): asks to confirm (it shows the score). RST again resets, SET goes back to the game.
//         On the title and the game over screen: back to the title.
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

enum { SC_TITLE, SC_PLAY, SC_PAUSE, SC_OVER, SC_CONFIRM };
static int scene;
static int before_confirm; // the scene RST interrupted: playing or paused
static uint64_t last_us, acc_us;
#define STEP_US (1000000 / 30) // the game moves in 1/30 s steps, whatever the frame rate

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
}

static void enter(int s) {
    scene = s;
    dirty_all();
}

void game_update(uint8_t held, uint8_t pressed) {
    if (pressed & JOY_RESET) {
        if (scene == SC_PLAY || scene == SC_PAUSE) { // a game is going: ask first, showing the score
            before_confirm = scene;
            enter(SC_CONFIRM);
        } else { // on the title, the game over screen, or RST again on the question: reset
            game_init();
        }
        return;
    }
    switch (scene) {
    case SC_TITLE:
        title_update();
        if (pressed & (JOY_SET | JOY_MID)) start_game();
        break;

    case SC_PLAY: {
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

    case SC_CONFIRM:
        if (pressed & JOY_SET) { // back to the game, as it was
            last_us = time_us_64();
            enter(before_confirm);
        }
        break;

    case SC_OVER:
        if (pressed & JOY_SET) game_init();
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
    } else if (scene == SC_CONFIRM) {
        char line[32];
        gfx_shade(0, 34, GAME_W, GAME_H - 34);
        gfx_text_centred(52, "Reset the game", COL_WHITE, &gothic_large);
        snprintf(line, sizeof line, "Score %d", play_score());
        gfx_text_centred(132, line, COL_GOLD, &gothic_large);
        gfx_text_centred(206, "RST again to reset", COL_RED, &gothic_medium);
        gfx_text_centred(250, "Set to go back to the game", COL_WHITE, &gothic_small);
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
