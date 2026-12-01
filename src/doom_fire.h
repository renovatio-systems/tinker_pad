/*
 * doom_fire.h - PSX Doom fire effect for microcontrollers
 *
 * Portable C99. No malloc, no libc calls, no floating point, no division.
 * RAM use: FIRE_WIDTH * FIRE_HEIGHT + 4 bytes (plus FIRE_WIDTH*2 bytes of
 * stack while rendering a row). Palette lives in flash.
 *
 * Configure at compile time (e.g. -DFIRE_WIDTH=80 -DFIRE_HEIGHT=60):
 *   FIRE_WIDTH, FIRE_HEIGHT  grid size in fire cells (default 64 x 48)
 *   FIRE_RGB565_SWAP         1 = byte-swap RGB565 output (most SPI LCDs
 *                            such as ILI9341/ST7789 driven over DMA want this)
 *   FIRE_NO_WIND             1 = flames go straight up (no sideways drift)
 *   FIRE_DECAY_T0, FIRE_DECAY_T1  how fast flames cool as they rise. Each cell loses 0, 1 or 2
 *                            levels from the cell below, chosen from a random byte: below T0 -> 0,
 *                            below T1 -> 1, otherwise 2. The defaults (86, 171) give the original
 *                            even thirds. Raising them cools slower, so the flames climb higher.
 *
 * Typical main loop:
 *
 *   fire_init(seed);                       // seed from ADC noise, RNG, etc.
 *   for (;;) {
 *       fire_step();                       // advance one frame
 *       fire_render_rows_rgb565(lcd_push_row, NULL);  // stream to display
 *   }
 */
#ifndef DOOM_FIRE_H
#define DOOM_FIRE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef FIRE_WIDTH
#define FIRE_WIDTH 64
#endif
#ifndef FIRE_HEIGHT
#define FIRE_HEIGHT 48
#endif
#ifndef FIRE_RGB565_SWAP
#define FIRE_RGB565_SWAP 0
#endif
#ifndef FIRE_NO_WIND
#define FIRE_NO_WIND 0
#endif
#ifndef FIRE_DECAY_T0
#define FIRE_DECAY_T0 86
#endif
#ifndef FIRE_DECAY_T1
#define FIRE_DECAY_T1 171
#endif

#define FIRE_MAX_INTENSITY 36u
#define FIRE_PALETTE_SIZE  37u
#define FIRE_PIXELS        ((uint32_t)FIRE_WIDTH * (uint32_t)FIRE_HEIGHT)

/* Clear the grid, seed the PRNG (0 is replaced) and light the source row. */
void fire_init(uint16_t seed);

/* Set the bottom (source) row: 0 = extinguished, 36 = full blaze.
 * Call repeatedly with falling values to fade the fire out smoothly. */
void fire_set_source(uint8_t intensity);
uint8_t fire_get_source(void);

/* Advance the simulation by one frame. */
void fire_step(void);

/* Raw intensity grid (0..36), row-major, top row first, W*H bytes.
 * Use this to drive your own palette, LED matrix or monochrome display. */
const uint8_t *fire_buffer(void);

/* Palette lookups. */
uint16_t fire_color_rgb565(uint8_t intensity);
uint32_t fire_color_rgb888(uint8_t intensity); /* 0x00RRGGBB */

/* Render the whole frame into a W*H RGB565 framebuffer. */
void fire_render_rgb565(uint16_t *dst);

/* Render one row at a time to a callback - no framebuffer needed.
 * `pixels` points to FIRE_WIDTH RGB565 values valid only during the call. */
typedef void (*fire_row_cb)(uint16_t row, const uint16_t *pixels, void *ctx);
void fire_render_rows_rgb565(fire_row_cb cb, void *ctx);

#ifdef __cplusplus
}
#endif

#endif /* DOOM_FIRE_H */
