// Drawing the game's pictures (sprite_art.c) into the strip being drawn. The pictures are drawn at 3/2 of their size, nearest neighbour (no
// smoothing): every second source pixel is one screen pixel wide, the others two, so a 24 x 32 elf is 36 x 48 on the screen. Santa, the
// elves and the pickups are always drawn this way (the hills are drawn at their own size); only the candy cane is turned.
#ifndef SPRITES_H
#define SPRITES_H

#include <stdint.h>

#define ART 1 // kept so sizes below can be multiplied by it, everything here is already in screen pixels

// Sizes on the screen, in pixels.
#define SANTA_W 84 // bike picture 56 x 36
#define SANTA_H 54
#define ELF_W 36   // elf pictures 24 x 32
#define ELF_H 48
#define ITEM_W 30  // cookie and cocoa 20 x 20
#define ITEM_H 30
#define HILL_H 48  // the hills picture is 96 x 48, repeated across the screen at its own size

enum { ELF_WALKER, ELF_RUNNER, ELF_HELMET };

// (x, y) is the top-left corner on the screen.
void sp_santa(int x, int y, int wheel);                    // Santa and his bike; `wheel` (any number) picks the spinning wheel picture
void sp_cane(int px, int py, int angle_deg, int big);      // swung from the grip (px, py); angle 0 straight ahead, positive up; big = cocoa
void sp_elf(int x, int y, int kind, int frame, int hp, int spin); // frame: step count; hp 2 shows the box helmet, 1 the dented one; spin 0.. is the knocked-out tumble, -1 none
void sp_cookie(int x, int y);
void sp_cocoa(int x, int y, int steam);
void sp_heart(int x, int y, int scale, int full);          // the solid heart, 27 x 24 (`scale` is not used)
void sp_mote(int cx, int cy, int kind, int age);           // a puff of snow (kind 0) or a peppermint sparkle (1) growing as it ages, centred on (cx, cy)
void sp_star(int x, int y);

// One row of the hills (0 .. HILL_H - 1 from the top of the hills) into `out`: the hills picture repeated across the screen; where it is
// see-through `sky` is left alone.
void sp_hill_row(uint16_t *out, int row);

#endif
