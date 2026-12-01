// The game's pictures. Everything is drawn in code, a strip at a time, through the gfx_ helpers: the elves and the little pickups are pixel-art
// sprites stored as rows of characters (see sprites.c), and Santa, his motorbike and the candy cane are built from rectangles, discs and lines.
#ifndef SPRITES_H
#define SPRITES_H

#include <stdint.h>

#define ART 3 // one art pixel is this many screen pixels

// Where things sit, in art pixels.
#define SANTA_W 28
#define SANTA_H 18
#define ELF_W 12
#define ELF_H 16
#define ITEM_W 10
#define ITEM_H 10

enum { ELF_WALKER, ELF_RUNNER, ELF_HELMET };

// (x, y) is the top-left corner on the screen.
void sp_santa(int x, int y, int wheel);                       // Santa on his motorbike; `wheel` spins the spokes
void sp_cane(int x, int y, int angle_deg, int length, int thick); // from (x, y), the way it is swung, angle 0 straight ahead, positive up
void sp_elf(int x, int y, int kind, int frame, int hp, int spin); // spin 0..3 is the tumble after a hit, -1 for none
void sp_cookie(int x, int y);
void sp_cocoa(int x, int y, int steam);
void sp_heart(int x, int y, int scale, int full);

#endif
