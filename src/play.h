// The game: Santa rides a motorbike along a snowy road that scrolls from right to left, and throws fireballs at the zombie elves
// that shamble in from the right.
//
//   UP / DOWN     move between the three lanes
//   LEFT / RIGHT  slow down or speed up (the road scrolls slower or faster, and the elves arrive slower or faster)
//   MID           throw a fireball
//
// play_update() runs one 1/30 s step of the game and play_draw() draws a strip. The update never draws, and the drawing never changes
// anything, so the two can be tuned apart.
#ifndef PLAY_H
#define PLAY_H

#include <stdint.h>

// house is the one the hero rides for (house.h): it decides the weapon; hero is who it is (hero.h).
void play_init(int house, int hero);
// What a step of the game ended in.
enum { PLAY_GOING, PLAY_LOST, PLAY_TIME, PLAY_WON }; // lost all the hearts, ran out of time, or reached the score in time: the Griffin is rescued
int play_update(uint8_t held, uint8_t pressed);
void play_draw(uint16_t *buf, int y0, int rows);

int play_score(void);
int play_seconds(void);      // played so far
int play_seconds_left(void); // until the time is up
int play_goal(void);         // the score that rescues the Griffin
int play_best(void); // the best score since the board was switched on
void play_mark_all(void); // after a pause or a change of scene: redraw everything
void play_mark(void);     // once a tick after play_update(): tell the screen what moved
#endif
