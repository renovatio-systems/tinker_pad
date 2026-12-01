// Fires along the front of the road: a brazier or a campfire turns up now and then at the right edge, burns in the snow at the bottom of the
// screen, and slides left with the scene until it is gone. They are the two fire effects of lib/pixelfx, drawn at their own size, standing in
// the strip of snow under the road.
//
// One picture is drawn for each kind of fire, a few times a second, into a small buffer; every frame the buffer is put over the screen where
// each fire is now (a second fire of the same kind is the same picture turned the other way round).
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

#endif
