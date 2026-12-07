// The story, told in four cutscenes: Santa's Griffin is taken by the zombie elves (0), Santa gets ready and rides out for his house (1), the
// elves' fortress (2), and, if the score is reached in time, the Griffin is rescued (3). Each is a full-screen picture (cutscene_art.h; until
// they are made, a stand-in) with a line of gothic text on a dark band at the bottom. SET goes on.
#ifndef CUTSCENE_H
#define CUTSCENE_H

#include <stdint.h>

#define CUTSCENES 4

void cutscene_init(int n, int house, int hero);
// Returns 1 when SET (or MID) is pressed: time for the next scene.
int cutscene_update(uint8_t pressed);
void cutscene_draw(uint16_t *buf, int y0, int rows);

#endif
