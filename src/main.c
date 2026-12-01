// Tinker Pad: each tick, game.c updates from the buttons and draws the frame in
// strips. Only the strips that changed are packed and sent to the panel.
//
// Hold MID while powering on to show the display diagnostic instead of the game.
// Use it to check the wiring and the panel settings in config.h.

#include <stdbool.h>
#include <stdint.h>

#include "config.h"
#include "game.h"
#include "ili9488.h"
#include "input.h"
#include "led.h"
#include "pico/stdlib.h"
#include "hardware/clocks.h"
#include "hardware/vreg.h"
#include <stdio.h>

// cmake -DFPS_REPORT=1 prints the frame rate over USB serial once a second.
#ifndef FPS_REPORT
#define FPS_REPORT 0
#endif

#define STRIPS (GAME_H / GAME_STRIP_ROWS)
#define STRIP_PIXELS (GAME_W * GAME_STRIP_ROWS)

static uint16_t strip_rgb[STRIP_PIXELS];                 // the strip being drawn
static uint8_t packed[2][STRIP_PIXELS * ILI9488_BYTES_PER_PIXEL]; // two buffers for DMA
static uint32_t strip_sum[STRIPS];                       // checksum of each strip last sent
#if FPS_REPORT
static uint32_t stat_frames, stat_strips, stat_px;
#endif

static ili9488_config_t display_config(void) {
    return (ili9488_config_t){
        .spi = TFT_SPI,
        .pin_sck = PIN_SCK,
        .pin_mosi = PIN_MOSI,
        .pin_miso = PIN_MISO,
        .pin_cs = PIN_CS,
        .pin_dc = PIN_DC,
        .pin_rst = PIN_RST,
        .pin_bl = PIN_BL,
        .baud = SPI_BAUD,
    };
}

// A game can define game_strip_wanted() to skip strips that cannot have changed this frame, and
// game_strip_span() to say which columns of a strip can change, so the time goes to what moved. The defaults
// ask for every strip, whole.
__attribute__((weak)) bool game_strip_wanted(int strip) {
    (void)strip;
    return true;
}
__attribute__((weak)) void game_strip_span(int strip, int *x0, int *x1) {
    (void)strip;
    *x0 = 0;
    *x1 = GAME_W - 1;
}

// Draws the whole frame strip by strip. A strip is sent only if its checksum changed since the last frame, or
// if it's the first frame, and only the columns the game says can change.
static void draw_frame(bool first) {
    int cur = 0;
    for (int s = 0; s < STRIPS; s++) {
        int x0 = 0, x1 = GAME_W - 1;
        if (!first) {
            if (!game_strip_wanted(s)) continue;
            game_strip_span(s, &x0, &x1);
            x0 &= ~1; // whole pairs of pixels
            if (x0 < 0) x0 = 0;
            if (x1 > GAME_W - 1) x1 = GAME_W - 1;
        }
        int y0 = s * GAME_STRIP_ROWS;
        game_draw(strip_rgb, y0, GAME_STRIP_ROWS);

        int w = x1 - x0 + 1;
        uint32_t sum = 2166136261u;
        for (int r = 0; r < GAME_STRIP_ROWS; r++) { // FNV-1a over the columns that count
            const uint8_t *b = (const uint8_t *)&strip_rgb[r * GAME_W + x0];
            for (int i = 0; i < w * 2; i++) sum = (sum ^ b[i]) * 16777619u;
        }
        sum ^= (uint32_t)(x0 * 31 + w); // a change of span counts as a change
        if (!first && sum == strip_sum[s]) continue;
        strip_sum[s] = sum;

        // Pack into the buffer the previous DMA transfer is not reading.
        uint8_t *out = packed[cur];
        for (int r = 0; r < GAME_STRIP_ROWS; r++)
            for (int x = x0; x <= x1; x++, out += ILI9488_BYTES_PER_PIXEL) ili9488_pack(strip_rgb[r * GAME_W + x], out);
        ili9488_blit_dma(x0, y0, w, GAME_STRIP_ROWS, packed[cur]);
        cur ^= 1;
#if FPS_REPORT
        stat_strips++;
        stat_px += (uint32_t)w * GAME_STRIP_ROWS;
#endif
    }
}

// Solid-colour bands, a white border and the colour sequence, to check the wiring,
// orientation and colour order. Runs until reset.
static void diagnostic(void) {
    const uint16_t solids[5] = {
        RGB565(255, 0, 0), RGB565(0, 255, 0), RGB565(0, 0, 255), RGB565(255, 255, 255), 0,
    };
    for (unsigned i = 0;; i = (i + 1) % 5) {
        ili9488_fill_rect(0, 0, GAME_W, GAME_H / 3, RGB565(255, 0, 0));
        ili9488_fill_rect(0, GAME_H / 3, GAME_W, GAME_H / 3, RGB565(0, 255, 0));
        ili9488_fill_rect(0, 2 * GAME_H / 3, GAME_W, GAME_H - 2 * GAME_H / 3, RGB565(0, 0, 255));
        ili9488_fill_rect(0, 0, GAME_W, 2, RGB565(255, 255, 255));
        ili9488_fill_rect(0, GAME_H - 2, GAME_W, 2, RGB565(255, 255, 255));
        ili9488_fill_rect(0, 0, 2, GAME_H, RGB565(255, 255, 255));
        ili9488_fill_rect(GAME_W - 2, 0, 2, GAME_H, RGB565(255, 255, 255));
        sleep_ms(1500);

        ili9488_fill_rect(0, 0, GAME_W, GAME_H, solids[i]);
        sleep_ms(1500);
    }
}

// The processor clock in MHz. The chip is rated for 150; a higher setting (cmake -DSYS_CLOCK_MHZ=200) runs
// everything faster, at a higher core voltage, and is an overclock: go back to 150 if the board misbehaves.
#ifndef SYS_CLOCK_MHZ
#define SYS_CLOCK_MHZ 150
#endif

int main(void) {
#if SYS_CLOCK_MHZ > 150
    vreg_set_voltage(VREG_VOLTAGE_1_20);
    sleep_ms(2);
    set_sys_clock_khz(SYS_CLOCK_MHZ * 1000, true);
#endif
    stdio_init_all(); // USB serial: needed for the 1200-baud reset into the bootloader
    input_init();
    ili9488_config_t cfg = display_config();
    ili9488_init(&cfg);

    // Debounce needs the level to hold for a few ms, so sample MID twice.
    input_poll(0);
    sleep_ms(30);
    input_poll(30);
    if (input_held() & JOY_MID) diagnostic();

    // LED test: red, green, blue, white, then off. Only on boards with the LED.
    if (PIN_LED >= 0) {
        led_init(PIN_LED);
        const uint8_t led_test[4][3] = {{255, 0, 0}, {0, 255, 0}, {0, 0, 255}, {255, 255, 255}};
        for (int i = 0; i < 4; i++) {
            led_set(led_test[i][0], led_test[i][1], led_test[i][2]);
            sleep_ms(500);
        }
        led_set(0, 0, 0);
        printf("LED test done on GP%d\n", PIN_LED);
    }

    game_init();
    draw_frame(true);

    // Fixed timestep on an absolute grid. After a long stall the grid is re-anchored.
    const uint64_t tick_us = 1000000 / GAME_TICK_HZ;
    uint64_t next_tick = time_us_64();
    while (true) {
        uint64_t now = time_us_64();
        input_poll((uint32_t)(now / 1000));

        if (now >= next_tick) {
            game_update(input_held(), input_pressed());
            next_tick += tick_us;
            if (now >= next_tick) next_tick = now + tick_us;
            draw_frame(false);
#if FPS_REPORT
            stat_frames++;
            static uint64_t t0;
            if (now - t0 >= 1000000) {
                printf("fps %lu strips/frame %lu kpx/frame %lu period_us %lu\n", (unsigned long)stat_frames,
                       (unsigned long)(stat_strips / (stat_frames ? stat_frames : 1)), (unsigned long)(stat_px / 1000 / (stat_frames ? stat_frames : 1)),
                       (unsigned long)((now - t0) / (stat_frames ? stat_frames : 1)));
                t0 = now; stat_frames = stat_strips = stat_px = 0;
            }
#endif
        }
    }
}
