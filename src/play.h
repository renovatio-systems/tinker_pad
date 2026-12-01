// The game: Santa rides a motorbike along a snowy road that scrolls from right to left, and swings a big candy cane at the zombie elves
// that shamble in from the right.
//
//   UP / DOWN     move between the three lanes
//   LEFT / RIGHT  slow down or speed up (the road scrolls slower or faster, and the elves arrive slower or faster)
//   MID           swing the candy cane
//
// play_update() runs one 1/30 s step of the game and play_draw() draws a strip. The update never draws, and the drawing never changes
// anything, so the two can be tuned apart.
#ifndef PLAY_H
#define PLAY_H

#include <stdint.h>

void play_init(void);
// Returns 1 when the game is over.
int play_update(uint8_t held, uint8_t pressed);
void play_draw(uint16_t *buf, int y0, int rows);

int play_score(void);
int play_best(void); // the best score since the board was switched on
void play_mark_all(void); // after a pause or a change of scene: redraw everything
void play_mark(void);     // once a tick after play_update(): tell the screen what moved
#endif
