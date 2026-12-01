// Dirty tiles: the screen is cut into strips (GAME_STRIP_ROWS tall) and tiles (GAME_TILE_W wide), and a scene marks the
// rectangles that may have changed this tick. What was marked last tick is kept too, so a thing that moved is redrawn
// where it was as well as where it is. main.c then draws only the strips with marked tiles, and sends only the tiles whose
// picture really changed.
#ifndef DIRTY_H
#define DIRTY_H

#include <stdint.h>

void dirty_mark(int x0, int y0, int x1, int y1); // inclusive pixel rectangle
void dirty_all(void);                            // the whole screen
const uint32_t *dirty_tiles(void);               // this tick's marks joined with last tick's; call once a tick
#endif
