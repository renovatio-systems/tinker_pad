// Drawing helpers shared by the scenes. A scene draws a strip at a time: gfx_begin() says which rows of the screen the buffer holds,
// and everything drawn after it is clipped to them, so every scene can use the same code for every strip.
#ifndef GFX_H
#define GFX_H

#include <stdint.h>

#include "gothic.h"

#include "game.h"

#define COL_RED     RGB565(220, 32, 40)
#define COL_DKRED   RGB565(120, 16, 24)
#define COL_WHITE   RGB565(255, 255, 255)
#define COL_BLACK   RGB565(0, 0, 0)
#define COL_GOLD    RGB565(255, 210, 40)
#define COL_SNOW    RGB565(232, 238, 250)

void gfx_begin(uint16_t *buf, int y0, int rows);
void gfx_fill(int x, int y, int w, int h, uint16_t c);
void gfx_shade(int x, int y, int w, int h);                 // darken a box to a quarter brightness
void gfx_tint_red(int x, int y, int w, int h, int amount);  // wash a box with red: amount 0..8
void gfx_text(int x, int y, const char *s, uint16_t c, const gothic_font_t *f);
// A 1-bit picture (rows padded to whole bytes, leftmost pixel in the top bit): set bits are drawn in colour c.
void gfx_bitmap(int x, int y, const uint8_t *bits, int w, int h, uint16_t c);
int gfx_text_width(const char *s, const gothic_font_t *f);
void gfx_text_centred(int y, const char *s, uint16_t c, const gothic_font_t *f);
void gfx_text_centred_in(int x, int w, int y, const char *s, uint16_t c, const gothic_font_t *f); // centred in the box from x, w wide
void gfx_text_right(int right, int y, const char *s, uint16_t c, const gothic_font_t *f);
uint16_t *gfx_row(int y); // the pixels of screen row y in the current strip, or 0 if it isn't in it
int gfx_y0(void);
int gfx_rows(void);

#endif
