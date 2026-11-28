// Tinker Pad: Doom fire. The PSX Doom fire effect (doom_fire.c) drawn full screen.
//
// Controls
//   UP / DOWN   fire hotter / cooler
//   MID         put the fire out (it dies down) or relight it
//   SET         pause and resume
//   RST         restart
//
// The fire grid is 120 x 80 cells; each cell is drawn as a FIRE_SCALE x FIRE_SCALE
// block. The simulation advances at FIRE_STEPS_HZ whatever the display frame rate,
// so the flames move at the same speed if the SPI clock or panel changes.
// On the RP2350 board the RGB LED flickers along with the flames.

#include "game.h"

#include <string.h>

#include "config.h"
#include "doom_fire.h"
#include "led.h"
#include "pico/stdlib.h"

#define FIRE_SCALE    4  // screen pixels per fire cell
#define FIRE_STEPS_HZ 20 // simulation speed; the original runs at 20
#define LED_DIM       3  // LED brightness = palette colour >> LED_DIM

#if FIRE_WIDTH * FIRE_SCALE != GAME_W || FIRE_HEIGHT * FIRE_SCALE != GAME_H
#error "Set FIRE_WIDTH/FIRE_HEIGHT in src/CMakeLists.txt to GAME_W/GAME_H divided by FIRE_SCALE"
#endif

static uint16_t palette[FIRE_PALETTE_SIZE]; // RGB565, copied to RAM for speed
static uint8_t  target;                     // source intensity we're heading to
static int      paused;
static uint64_t last_us, step_acc_us;

void game_init(void) {
    for (unsigned i = 0; i < FIRE_PALETTE_SIZE; i++) palette[i] = fire_color_rgb565((uint8_t)i);
    fire_init((uint16_t)(time_us_64() | 1));
    target = FIRE_MAX_INTENSITY;
    paused = 0;
    last_us = time_us_64();
    step_acc_us = 0;
}

// Moves the source row one step towards `target` so lighting and dousing are gradual.
static void approach_target(void) {
    uint8_t s = fire_get_source();
    if (s < target) fire_set_source((uint8_t)(s + 1));
    else if (s > target) fire_set_source((uint8_t)(s - 1));
}

static void update_led(void) {
    if (PIN_LED < 0) return;
    // A cell a quarter of the way up the flames, near the middle: flickers nicely.
    const uint8_t *g = fire_buffer();
    uint8_t heat = g[(FIRE_HEIGHT - 10) * FIRE_WIDTH + FIRE_WIDTH / 2 + (int)(time_us_64() & 7)];
    uint32_t c = fire_color_rgb888(heat);
    if (heat == 0) c = 0; // palette 0 is near-black grey, show true off
    led_set((uint8_t)((c >> 16) >> LED_DIM), (uint8_t)(((c >> 8) & 0xFF) >> LED_DIM),
            (uint8_t)((c & 0xFF) >> LED_DIM));
}

void game_update(uint8_t held, uint8_t pressed) {
    (void)held;
    uint64_t now = time_us_64();
    uint64_t dt = now - last_us;
    last_us = now;

    if (pressed & JOY_RESET) {
        game_init();
        return;
    }
    if (pressed & JOY_SET) paused = !paused;
    if (paused) return;

    if (pressed & JOY_MID) target = target ? 0 : FIRE_MAX_INTENSITY;
    int t = target;
    if (pressed & JOY_UP) t += 4;
    if (pressed & JOY_DOWN) t -= 4;
    target = (uint8_t)(t < 0 ? 0 : t > (int)FIRE_MAX_INTENSITY ? (int)FIRE_MAX_INTENSITY : t);

    // Fixed-rate simulation, decoupled from how long the display takes to update.
    const uint64_t step_us = 1000000 / FIRE_STEPS_HZ;
    step_acc_us += dt;
    if (step_acc_us > 4 * step_us) step_acc_us = 4 * step_us; // don't spiral after a stall
    while (step_acc_us >= step_us) {
        step_acc_us -= step_us;
        approach_target();
        fire_step();
    }
    update_led();
}

void game_draw(uint16_t *buf, int y0, int rows) {
    const uint8_t *g = fire_buffer();
    int prev_cell_row = -1;

    for (int r = 0; r < rows; r++) {
        int y = y0 + r;
        int cell_row = y / FIRE_SCALE;
        uint16_t *out = buf + r * GAME_W;

        if (cell_row == prev_cell_row) { // same fire row as the line above: copy it
            memcpy(out, out - GAME_W, GAME_W * sizeof *out);
            continue;
        }
        prev_cell_row = cell_row;

        const uint8_t *cells = g + cell_row * FIRE_WIDTH;
        for (int x = 0; x < FIRE_WIDTH; x++) {
            uint16_t c = palette[cells[x]];
            for (int k = 0; k < FIRE_SCALE; k++) *out++ = c;
        }
    }
}
