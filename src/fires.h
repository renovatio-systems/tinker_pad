// The fire effects of lib/pixelfx used in the game, drawn by the second core:
//
//   * Fires along the front of the road: a brazier or a campfire turns up now and then at the right edge, burns in the snow at the bottom of the
//     screen, and slides left with the scene until it is gone.
//   * The weapon Santa uses, whichever house he rides for (weapon_draw()).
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

// The weapon of the chosen house (house.h), drawn the same way: weapon_select() picks it (on the house menu and when a game starts), weapon_want() keeps
// its picture drawn while it is on the screen, weapon_tick() moves its time on when fires_update() is not being called (the menu), and weapon_draw()
// puts it over the strip with its origin at (hx, hy), `scale` times its size. The origin is the head for the fireball, the middle for the tornado streak and the
// wisp, which fly right with the tail trailing to the left, and the nozzle for the flamethrower, whose jet goes to the right. weapon_mark() tells the
// screen where it is.
void weapon_select(int house);
void weapon_want(int on);
void weapon_tick(void);
void weapon_draw(int hx, int hy, float scale);
void weapon_mark(int hx, int hy, float scale);

#endif
