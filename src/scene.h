// The scenery behind the game, drawn by software: a sky that goes from dawn through the day and dusk to night and back to dawn, a sun and a moon
// that cross it, stars, and three layers of Indian silhouettes (shikhara and gopuram temple towers, domes, palms, toranas, lamp pillars) that slide
// by at different speeds.
#ifndef SCENE_H
#define SCENE_H

#include <stdint.h>

void scene_reset(void);                 // back to dawn (a new game)
void scene_start(int level);            // the silhouettes of a level (1 to 4)
void scene_update(void);                // one game tick (1/30 s): the clock moves on
// Draws the sky and the silhouettes into rows y0 .. y0 + rows - 1 of the frame (rows * GAME_W RGB565 pixels in strip), for a camera at cam_x. The ground
// and everything else is drawn over it. Call it first for every strip.
void scene_draw(uint16_t *strip, int y0, int rows, int cam_x);
// A colour of the ground as it looks now (darker at night), for the strip drawn last.
uint16_t scene_shade(uint16_t c);

#endif
