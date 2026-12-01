// The fire effects of lib/pixelfx used in the game, drawn by the second core:
//
//   * Fires along the front of the road: a brazier or a campfire turns up now and then at the right edge, burns in the snow at the bottom of the
//     screen, and slides left with the scene until it is gone.
//   * The fireball Santa throws, in place of a swing (fireball_draw()).
//
// One picture is drawn for each kind of effect, over and over, into a small buffer; every frame the buffer is put over the screen wherever the
// effect is now (a second fire of the same kind is the same picture turned the other way round).
#ifndef FIRES_H
#define FIRES_H

// feet_y: the screen row the fires stand on.
void fires_init(int feet_y);
// One game tick (1/30 s). scroll is how far the scene moves this tick, in pixels.
void fires_update(float scroll);
// Tell the screen where the fires are (once a tick, after fires_update()).
void fires_mark(void);
// Put the fires on the strip being drawn (see gfx.h).
void fires_draw(void);

// The fireball: switch it on while it is on the screen so its picture is kept drawn; fireball_draw() puts it over the strip with its head at
// (hx, hy), `scale` times its size (the tail trails to the left). fireball_mark() tells the screen where it is.
void fireball_want(int on);
void fireball_draw(int hx, int hy, float scale);
void fireball_mark(int hx, int hy, float scale);

#endif
