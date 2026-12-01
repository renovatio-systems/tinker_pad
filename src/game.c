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

// The panel takes about 4.6 ms per 8-row strip, so sending the whole picture is the limit on the
// frame rate. Each frame only the FIRE_STRIP_BUDGET strips that changed most since they were last
// sent go out (a strip's priority is its change times how many frames it has waited), and the rest
// catch up on later frames. Host tests of how far the panel lags the fire put the best value around
// 16-24; 40 (the number of strips) sends everything that changed, like the original.
#ifndef FIRE_STRIP_BUDGET
#define FIRE_STRIP_BUDGET 24
#endif
#define STRIPS      (GAME_H / GAME_STRIP_ROWS)
#define CELL_ROWS   (GAME_STRIP_ROWS / FIRE_SCALE) // fire rows in one strip

static uint8_t  shown[FIRE_WIDTH * FIRE_HEIGHT]; // the fire as last sent to the panel
static uint8_t  waited[STRIPS];                  // frames since a strip was last sent
static uint64_t wanted;                          // bit s set: send strip s this frame

static uint16_t palette[FIRE_PALETTE_SIZE]; // RGB565, copied to RAM for speed
static uint8_t  target;                     // source intensity we're heading to
static int      paused;
static uint64_t last_us, step_acc_us;

void game_init(void) {
    for (unsigned i = 0; i < FIRE_PALETTE_SIZE; i++) palette[i] = fire_color_rgb565((uint8_t)i);
    fire_init((uint16_t)(time_us_64() | 1));
    target = FIRE_MAX_INTENSITY;
    paused = 0;
    memcpy(shown, fire_buffer(), sizeof shown); // every strip is sent right after this
    memset(waited, 0, sizeof waited);
    wanted = ~0ull;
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

// Picks the strips to send this frame and notes them as sent. Called once per frame, after the
// fire has stepped and before the strips are drawn from the same grid.
static void plan_strips(void) {
    const uint8_t *g = fire_buffer();
    uint32_t prio[STRIPS];
    for (int st = 0; st < STRIPS; st++) {
        const uint8_t *a = g + st * CELL_ROWS * FIRE_WIDTH;
        const uint8_t *b = shown + st * CELL_ROWS * FIRE_WIDTH;
        uint32_t diff = 0;
        for (int i = 0; i < CELL_ROWS * FIRE_WIDTH; i++) diff += a[i] > b[i] ? a[i] - b[i] : b[i] - a[i];
        prio[st] = diff * (uint32_t)(waited[st] + 1);
    }
    wanted = 0;
    for (int n = 0; n < FIRE_STRIP_BUDGET; n++) {
        int best = -1;
        for (int st = 0; st < STRIPS; st++)
            if (!(wanted >> st & 1) && prio[st] && (best < 0 || prio[st] > prio[best])) best = st;
        if (best < 0) break;
        wanted |= 1ull << best;
    }
    for (int st = 0; st < STRIPS; st++) {
        if (wanted >> st & 1) {
            memcpy(shown + st * CELL_ROWS * FIRE_WIDTH, g + st * CELL_ROWS * FIRE_WIDTH,
                   CELL_ROWS * FIRE_WIDTH);
            waited[st] = 0;
        } else if (waited[st] < 255) {
            waited[st]++;
        }
    }
}

bool game_strip_wanted(int strip) { return (wanted >> strip & 1) != 0; }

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
    if (paused) {
        plan_strips(); // the strips that were left behind still catch up
        return;
    }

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
    plan_strips();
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
