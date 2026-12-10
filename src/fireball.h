// The fireball from lib/pixelfx, used as the cannonball. One picture is drawn over and over on the second
// core into a small buffer (drawing it takes about 30 ms); the first core puts whatever picture is there on
// the strip being drawn, wherever a ball is.
#ifndef FIREBALL_H
#define FIREBALL_H

#include <stdint.h>

// Starts the second core. Call once, before the first game_draw().
void fireball_init(void);

// Moves the effect on by one game tick (1/30 s). Call once per tick.
void fireball_tick(void);

// Keep the picture drawn while a ball is in the air. Off when none is, so the second core can rest.
void fireball_want(int on);

// Puts the fireball on the strip (rows y0 .. y0 + rows - 1, GAME_W pixels wide), with its head at panel
// position (hx, hy) and `scale` times its size. The tail trails to the left.
void fireball_draw(uint16_t *strip, int y0, int rows, int hx, int hy, float scale);

#endif
