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
static uint32_t stat_frames, stat_strips;
static uint actual_baud;
#endif

// A game can define game_strip_wanted() to skip strips that have barely changed this frame, so the
// time goes to the strips that matter. The default asks for every strip.
__attribute__((weak)) bool game_strip_wanted(int strip) {
    (void)strip;
    return true;
}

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

// FNV-1a over a strip's pixels: a cheap change detector, so unchanged strips aren't sent.
static uint32_t checksum(const uint16_t *p, int n) {
    const uint8_t *b = (const uint8_t *)p;
    uint32_t h = 2166136261u;
    for (int i = 0; i < n * 2; i++) h = (h ^ b[i]) * 16777619u;
    return h;
}

// Draws the whole frame strip by strip. A strip is sent only if its checksum changed
// since the last frame, or if it's the first frame.
static void draw_frame(bool first) {
    int cur = 0;
    for (int s = 0; s < STRIPS; s++) {
        if (!first && !game_strip_wanted(s)) continue;
        int y0 = s * GAME_STRIP_ROWS;
        game_draw(strip_rgb, y0, GAME_STRIP_ROWS);

        uint32_t sum = checksum(strip_rgb, STRIP_PIXELS);
        if (!first && sum == strip_sum[s]) continue;
        strip_sum[s] = sum;

        // Pack into the buffer the previous DMA transfer is not reading.
        for (int i = 0; i < STRIP_PIXELS; i++)
            ili9488_pack(strip_rgb[i], &packed[cur][i * ILI9488_BYTES_PER_PIXEL]);
        ili9488_blit_dma(0, y0, GAME_W, GAME_STRIP_ROWS, packed[cur]);
        cur ^= 1;
#if FPS_REPORT
        stat_strips++;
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

int main(void) {
    stdio_init_all(); // USB serial: needed for the 1200-baud reset into the bootloader
    input_init();
    ili9488_config_t cfg = display_config();
#if FPS_REPORT
    actual_baud = ili9488_init(&cfg);
#else
    ili9488_init(&cfg);
#endif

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
                printf("fps %lu strips/frame %lu.%lu period_us %lu cmd_spi %u\n", (unsigned long)stat_frames,
                       (unsigned long)(stat_strips / (stat_frames ? stat_frames : 1)),
                       (unsigned long)((stat_strips * 10 / (stat_frames ? stat_frames : 1)) % 10),
                       (unsigned long)((now - t0) / (stat_frames ? stat_frames : 1)), (unsigned)actual_baud);
                t0 = now; stat_frames = stat_strips = 0;
            }
#endif
        }
    }
}
