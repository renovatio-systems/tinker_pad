// Griffin Rescue. This file only decides which scene is running: the title (title.c), the house menu (house.c), the story (cutscene.c), the game
// (play.c), a pause, or the game over screen, and passes the buttons and the drawing on to it.
//
//   title -> house menu -> hero menu -> story (3 cutscenes) -> playing -> paused -> playing ... -> game over -> title   (and "reset the game?" from playing or paused)
//   playing -> (the score reached in time) cutscene 4, the Griffin is rescued -> the rescue screen -> title
//
//   SET   on the title: start.  House menu: pick the house (LEFT / RIGHT choose).  Story: go on.  In the game: pause.  Paused: resume.
//         Game over and the rescue screen: back to the title.
//   RST   in a game (playing or paused): asks to confirm (it shows the score). RST again resets, SET goes back to the game.
//         On the title and the game over screen: back to the title.
//
// The picture is drawn a strip at a time, and only the strips and tiles that changed are sent to the screen: see dirty.h.

#include "game.h"

#include <stdio.h>

#include "cutscene.h"
#include "dirty.h"
#include "gfx.h"
#include "hero.h"
#include "house.h"
#include "pico/stdlib.h"
#include "overlay_text.h"
#include "play.h"
#include "title.h"

enum { SC_TITLE, SC_HOUSE, SC_HERO, SC_STORY, SC_PLAY, SC_PAUSE, SC_OVER, SC_CONFIRM, SC_WIN };
static int scene;
static int chosen_hero;   // who rides: Santa or one of the teachers
static int chosen_house;  // the house Santa rides for
static int story_n;       // which cutscene is on
static int out_of_time;   // the game was lost by the clock, not by the hearts
static int before_confirm; // the scene RST interrupted: playing or paused
static uint64_t last_us, acc_us;
#define STEP_US (1000000 / 30) // the game moves in 1/30 s steps, whatever the frame rate

static void enter(int s);
static void start_game(void) {
    play_init(chosen_house, chosen_hero);
    out_of_time = 0;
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
        if (pressed & (JOY_SET | JOY_MID)) {
            house_init();
            enter(SC_HOUSE);
        }
        break;

    case SC_HOUSE: {
        int h = house_update(held, pressed);
        if (h >= 0) {
            chosen_house = h;
            hero_init();
            enter(SC_HERO);
        }
        break;
    }

    case SC_HERO: {
        int h = hero_update(held, pressed);
        if (h >= 0) {
            chosen_hero = h;
            story_n = 0;
            cutscene_init(0, chosen_house, chosen_hero);
            enter(SC_STORY);
        }
        break;
    }

    case SC_STORY:
        if (cutscene_update(pressed)) {
            if (story_n == 2) {
                start_game();
            } else if (story_n == 3) {
                enter(SC_WIN);
            } else {
                cutscene_init(++story_n, chosen_house, chosen_hero);
                dirty_all();
            }
        }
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
        int result = PLAY_GOING;
        while (acc_us >= STEP_US && result == PLAY_GOING) {
            acc_us -= STEP_US;
            result = play_update(held, pressed);
            pressed = 0; // a press counts once
        }
        play_mark();
        if (result == PLAY_WON) {
            story_n = 3; // the Griffin is rescued
            cutscene_init(3, chosen_house, chosen_hero);
            enter(SC_STORY);
        } else if (result != PLAY_GOING) {
            out_of_time = result == PLAY_TIME;
            enter(SC_OVER);
        }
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
    case SC_WIN:
        if (pressed & JOY_SET) game_init();
        break;
    }
}

void game_draw(uint16_t *buf, int y0, int rows) {
    if (scene == SC_TITLE) {
        title_draw(buf, y0, rows);
        return;
    }
    if (scene == SC_HOUSE) {
        house_draw(buf, y0, rows);
        return;
    }
    if (scene == SC_HERO) {
        hero_draw(buf, y0, rows);
        return;
    }
    if (scene == SC_STORY) {
        cutscene_draw(buf, y0, rows);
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
    } else if (scene == SC_WIN) {
        char line[32];
        gfx_shade(0, 34, GAME_W, GAME_H - 34);
        gfx_text_centred(44, "Griffin rescued", COL_GOLD, &gothic_large);
        snprintf(line, sizeof line, "Score %d", play_score());
        gfx_text_centred(124, line, COL_WHITE, &gothic_large);
        snprintf(line, sizeof line, "Time %d:%02d", play_seconds() / 60, play_seconds() % 60);
        gfx_text_centred(184, line, COL_GOLD, &gothic_medium);
        gfx_text_centred(246, "Set for the title", COL_WHITE, &gothic_small);
    } else if (scene == SC_OVER) {
        char line[32];
        gfx_shade(0, 34, GAME_W, GAME_H - 34);
        if (out_of_time) gfx_text_centred(52, "Time is up", COL_RED, &gothic_large);
        else gfx_bitmap((GAME_W - TEXT_GAMEOVER_W) / 2, 46, text_gameover, TEXT_GAMEOVER_W, TEXT_GAMEOVER_H, COL_RED);
        snprintf(line, sizeof line, "Score %d", play_score());
        gfx_text_centred(124, line, COL_WHITE, &gothic_large);
        snprintf(line, sizeof line, "Best %d", play_best());
        gfx_text_centred(184, line, COL_GOLD, &gothic_medium);
        gfx_text_centred(246, "Set for the title", COL_WHITE, &gothic_small);
    }
}

const uint32_t *game_dirty_tiles(void) { return dirty_tiles(); }
