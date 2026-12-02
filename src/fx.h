// The fire effects of lib/pixelfx used in the game, drawn by the second core:
//
//   * Torches along the level, standing on the ground and scrolling with the camera.
//   * The weapons: a jet of flame, a burst, a fireball on an arrow, a fire tornado.
//
// One picture is drawn for each effect, over and over, into a buffer; every frame the buffer is put over the strip being drawn.
#ifndef FX_H
#define FX_H

#include <stdint.h>

typedef enum { FX_TORCH, FX_JET, FX_BREATH, FX_BOLT, FX_TORNADO, FX_COUNT } fx_kind_t;

void fx_init(void);
// One game tick (1/30 s). cam_x is the camera's world x; torch_x lists the torches of the level (world x of their bases), n of them.
void fx_update(int cam_x, const int16_t *torch_x, int n);
// Puts the torches on the strip (rows y0 .. y0 + rows - 1 of the screen, GAME_W wide), the picture's origin on the row `feet`, `scale` times its size.
void fx_draw_torches(uint16_t *strip, int y0, int rows, int cam_x, int feet, float scale);

// The weapon effects: switch one on while it is shown so its picture is kept drawn, then draw it with its origin at (x, y), facing right or left,
// `scale` times its size. The jet (Trishul) and the breath (Khanda) start at the origin and go forward; the bolt (a fireball, for arrows) has its
// head there and its tail behind; the tornado (Gada) stands on the origin.
void fx_want(fx_kind_t kind, int on);
void fx_draw(fx_kind_t kind, uint16_t *strip, int y0, int rows, int x, int y, int facing, float scale);

#endif
