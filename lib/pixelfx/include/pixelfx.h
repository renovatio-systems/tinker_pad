// pixelfx for the Tinker Pad: pixel art effects, drawn by C code, that you can play on the 480 x 320 screen
// with a few lines of code. A port of pixelfx (Patch, MIT: https://github.com/patch-gg/pixelfx).
//
//   #include "pixelfx.h"
//
//   static px_player_t fx;
//   px_start(&fx, px_effects[0]);                  // pick an effect (it is centred and scaled to fit)
//   px_set_speed(&fx, 150);                        // optional: 150 means one and a half times as fast
//
//   // every game tick:
//   px_update(&fx, dt_us);                         // dt_us = microseconds since the last tick
//
//   // in game_draw(buf, y0, rows), for every strip:
//   px_draw(&fx, buf, y0, rows, PX_BG_OWN);        // the backdrop, then the effect on top
//
// Walk the whole list with px_effect_count and px_effects[i] (name, kind, size...).
//
// How it works: an effect is a function that draws one moment of itself (a flame tongue here, a puff of smoke
// there, a glow) into a small canvas, using only the time it is given. px_update() draws the canvas; px_draw()
// puts it over a backdrop, scaled up with sharp pixels, a strip at a time. The canvas is shared, so one effect
// plays at a time.
#ifndef PIXELFX_H
#define PIXELFX_H

#include <stdint.h>

#define PX_SCREEN_W 480
#define PX_SCREEN_H 320

// What an effect plays in front of. PX_BG_OWN means the one the effect was made for.
typedef enum {
    PX_BG_DARK,
    PX_BG_GROUND, // a stone floor under the effect's feet
    PX_BG_SKY,    // night sky with stars
    PX_BG_LIGHT,
    PX_BG_BLACK,
    PX_BG_COUNT,
    PX_BG_OWN = PX_BG_COUNT,
} px_backdrop_t;

typedef struct {
    const char *name;           // "campfire"
    const char *kind;           // "fire"
    uint16_t w, h;              // size of the canvas the effect draws into, in effect pixels
    int16_t ox, oy;             // where the effect's origin (its feet, its centre) is on the canvas
    float duration;             // seconds in one cycle
    uint8_t loop;               // 1: plays forever, 0: plays once
    uint8_t bg;                 // the backdrop it was made for (px_backdrop_t)
    void (*draw)(float t);      // draws the effect at time t
    void (*start)(void);        // for effects that simulate: set up from the beginning (else 0)
    void (*step)(double dt);    // for effects that simulate: advance dt seconds (else 0)
} px_effect_t;

extern const px_effect_t *const px_effects[];
extern const int px_effect_count;

typedef struct {
    const px_effect_t *fx;
    float t;             // seconds into the effect (already scaled by speed)
    uint16_t speed_pct;  // 100 = normal
    uint8_t scale;       // each effect pixel is scale x scale screen pixels
    int16_t left, top;   // where the canvas's top-left corner is on the screen
} px_player_t;

// Starts an effect from the beginning, as big as will fit (up to 4x) and centred on the screen, and draws
// its first frame.
void px_start(px_player_t *p, const px_effect_t *fx);

// Speed in percent: 100 is normal, 50 half speed, 200 double. Clamped to 10..400.
void px_set_speed(px_player_t *p, int percent);

// Moves the effect on by dt_us microseconds (at the current speed) and draws the new frame. A looping
// effect wraps round; a one-shot stops on its last frame. Returns 1 while it is playing, 0 once a one-shot
// has finished.
int px_update(px_player_t *p, uint32_t dt_us);

// Draws rows y0 .. y0 + rows - 1 of the screen into buf (rows * PX_SCREEN_W RGB565 pixels): the backdrop, then
// the effect. Call it from game_draw() for every strip.
void px_draw(const px_player_t *p, uint16_t *buf, int y0, int rows, px_backdrop_t backdrop);

// For a game that only wants to redraw and send what changed: the screen columns x0 .. x1 of the strip
// (rows y0 .. y0 + rows - 1) that this frame or the last one drew on. Returns 0 when nothing in the strip can
// have changed, else 1. (After anything else on the screen has changed, draw the strip whole.)
int px_strip_span(const px_player_t *p, int y0, int rows, int *x0, int *x1);

// Just the backdrop, for a screen with no effect on it. ground_y is the row where the floor starts.
void px_draw_backdrop(uint16_t *buf, int y0, int rows, px_backdrop_t backdrop, int ground_y);

const char *px_backdrop_name(px_backdrop_t backdrop); // "DARK", "FLOOR", "NIGHT SKY", "LIGHT", "BLACK", "OWN"

#endif
