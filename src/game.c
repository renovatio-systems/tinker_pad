// Santa's Candy Cane Rampage. This file only decides which scene is running and passes the buttons and the drawing on to it.
// For now there is only the title scene (title.c); the game itself comes next.
//
//   RST   back to the title, from anywhere.
//
// The picture is drawn a strip at a time, and only the strips and tiles that changed are sent to the screen: see dirty.h.

#include "game.h"

#include "dirty.h"
#include "title.h"

void game_init(void) { title_init(); }

void game_update(uint8_t held, uint8_t pressed) {
    (void)held;
    if (pressed & JOY_RESET) {
        game_init();
        return;
    }
    title_update();
}

void game_draw(uint16_t *buf, int y0, int rows) { title_draw(buf, y0, rows); }

const uint32_t *game_dirty_tiles(void) { return dirty_tiles(); }
