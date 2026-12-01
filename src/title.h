// The title scene: Santa's sleigh and eight reindeer fly across a night sky, and the game's name appears in red. Press SET to start.
//
// A port of xmas93, a Christmas animation Robert Sundling made on Christmas Eve 1993 for MS-DOS
// (https://github.com/RobertSundling/xmas93, MIT licence: his art is in xmas_art.c).
#ifndef TITLE_H
#define TITLE_H

#include <stdint.h>

void title_init(void);
void title_update(void); // moves the animation on by the time that has passed, and marks what changed
void title_draw(uint16_t *buf, int y0, int rows);

#endif
