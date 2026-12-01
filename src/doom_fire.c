/*
 * doom_fire.c - PSX Doom fire effect for microcontrollers
 * Port of https://github.com/filipedeschamps/doom-fire-algorithm
 *
 * Optimisations versus the reference JavaScript:
 *  - row-major, pointer-walking inner loop (sequential memory access)
 *  - 2 guard bytes before the grid absorb the "wind" write at index -1/-2,
 *    so the hot loop has no bounds check
 *  - xorshift16 PRNG, one call yields two random decays
 *  - decay in 0..2 computed as (byte * 3) >> 8: one multiply, no modulo/div
 *  - loop unrolled x2, branch-free clamp on most compilers (USAT/CSEL/cmov)
 *  - palette precomputed as RGB565 constants in flash (PROGMEM on AVR)
 */
#include "doom_fire.h"

#if FIRE_WIDTH < 1 || FIRE_HEIGHT < 2
#error "FIRE_WIDTH must be >= 1 and FIRE_HEIGHT >= 2"
#endif

/* ---- Flash placement (AVR needs explicit progmem reads) ---------------- */
#if defined(__AVR__)
#include <avr/pgmspace.h>
#define FIRE_FLASH        PROGMEM
#define FIRE_RD16(p)      pgm_read_word(p)
#define FIRE_RD8(p)       pgm_read_byte(p)
#else
#define FIRE_FLASH
#define FIRE_RD16(p)      (*(p))
#define FIRE_RD8(p)       (*(p))
#endif

#if defined(__GNUC__)
#define FIRE_INLINE static inline __attribute__((always_inline))
#define FIRE_HOT    __attribute__((hot))
#else
#define FIRE_INLINE static inline
#define FIRE_HOT
#endif

/* ---- Palette (original Doom PSX values) -------------------------------- */
#define RGB565_(r, g, b) \
    ((uint16_t)((((r) & 0xF8u) << 8) | (((g) & 0xFCu) << 3) | ((b) >> 3)))
#if FIRE_RGB565_SWAP
#define RGB565(r, g, b) \
    ((uint16_t)(((RGB565_(r, g, b) & 0xFFu) << 8) | (RGB565_(r, g, b) >> 8)))
#else
#define RGB565(r, g, b) RGB565_(r, g, b)
#endif

#define FIRE_PALETTE(X) \
    X(  7,  7,  7) X( 31,  7,  7) X( 47, 15,  7) X( 71, 15,  7) \
    X( 87, 23,  7) X(103, 31,  7) X(119, 31,  7) X(143, 39,  7) \
    X(159, 47,  7) X(175, 63,  7) X(191, 71,  7) X(199, 71,  7) \
    X(223, 79,  7) X(223, 87,  7) X(223, 87,  7) X(215, 95,  7) \
    X(215, 95,  7) X(215,103, 15) X(207,111, 15) X(207,119, 15) \
    X(207,127, 15) X(207,135, 23) X(199,135, 23) X(199,143, 23) \
    X(199,151, 31) X(191,159, 31) X(191,159, 31) X(191,167, 39) \
    X(191,167, 39) X(191,175, 47) X(183,175, 47) X(183,183, 47) \
    X(183,183, 55) X(207,207,111) X(223,223,159) X(239,239,199) \
    X(255,255,255)

#define AS_565(r, g, b) RGB565(r, g, b),
#define AS_RGB(r, g, b) (r), (g), (b),

static const uint16_t fire_pal565[FIRE_PALETTE_SIZE] FIRE_FLASH = {
    FIRE_PALETTE(AS_565)
};
static const uint8_t fire_pal888[FIRE_PALETTE_SIZE * 3] FIRE_FLASH = {
    FIRE_PALETTE(AS_RGB)
};

/* ---- State ------------------------------------------------------------- */
#define FIRE_GUARD 2u   /* max decay = max sideways write offset */

static uint8_t  s_mem[FIRE_GUARD + FIRE_PIXELS];
#define s_grid  (s_mem + FIRE_GUARD)
static uint16_t s_rng = 0xACE1u;
static uint8_t  s_source;

/* xorshift16 (7,9,8): full period 65535, ~6 cheap ops on any core. */
FIRE_INLINE uint16_t fire_rand16(void)
{
    uint16_t x = s_rng;
    x ^= (uint16_t)(x << 7);
    x ^= (uint16_t)(x >> 9);
    x ^= (uint16_t)(x << 8);
    s_rng = x;
    return x;
}

/* Map a random byte to 0, 1 or 2 levels of cooling: below T0 -> 0, below T1 -> 1, else 2.
 * With the default thresholds this is the original near-uniform choice. */
#define DECAY(byte) ((uint8_t)((uint8_t)(byte) < FIRE_DECAY_T0 ? 0u : (uint8_t)(byte) < FIRE_DECAY_T1 ? 1u : 2u))

#if FIRE_NO_WIND
#define WIND(d) 0
#else
#define WIND(d) (d)
#endif

/* One cell: take the cell below, cool it by d, write it up (and left by d). */
#define FIRE_CELL(rbyte)                                   \
    do {                                                   \
        uint8_t d_ = DECAY(rbyte);                         \
        int_fast16_t v_ = (int_fast16_t)*src++ - d_;       \
        dst[-(int_fast16_t)WIND(d_)] =                     \
            (uint8_t)(v_ < 0 ? 0 : v_);                    \
        dst++;                                             \
    } while (0)

/* ---- API --------------------------------------------------------------- */
void fire_init(uint16_t seed)
{
    uint32_t i;
    for (i = 0; i < FIRE_GUARD + FIRE_PIXELS; i++) s_mem[i] = 0;
    s_rng = seed ? seed : 0xACE1u;
    fire_set_source((uint8_t)FIRE_MAX_INTENSITY);
}

void fire_set_source(uint8_t intensity)
{
    uint8_t *p = s_grid + FIRE_PIXELS - FIRE_WIDTH;
    uint16_t i;
    if (intensity > FIRE_MAX_INTENSITY) intensity = (uint8_t)FIRE_MAX_INTENSITY;
    s_source = intensity;
    for (i = 0; i < FIRE_WIDTH; i++) p[i] = intensity;
}

uint8_t fire_get_source(void) { return s_source; }

FIRE_HOT void fire_step(void)
{
    uint8_t       *dst = s_grid;                /* row 0 ...           */
    const uint8_t *src = s_grid + FIRE_WIDTH;   /* ... reads from row 1 */
    uint32_t       n   = FIRE_PIXELS - FIRE_WIDTH;

    while (n >= 2u) {
        uint16_t r = fire_rand16();
        FIRE_CELL(r);
        FIRE_CELL(r >> 8);
        n -= 2u;
    }
    if (n) {
        uint16_t r = fire_rand16();
        FIRE_CELL(r);
    }
}

const uint8_t *fire_buffer(void) { return s_grid; }

uint16_t fire_color_rgb565(uint8_t i)
{
    if (i > FIRE_MAX_INTENSITY) i = (uint8_t)FIRE_MAX_INTENSITY;
    return FIRE_RD16(&fire_pal565[i]);
}

uint32_t fire_color_rgb888(uint8_t i)
{
    const uint8_t *p;
    if (i > FIRE_MAX_INTENSITY) i = (uint8_t)FIRE_MAX_INTENSITY;
    p = &fire_pal888[i * 3u];
    return ((uint32_t)FIRE_RD8(p) << 16) | ((uint32_t)FIRE_RD8(p + 1) << 8) |
           (uint32_t)FIRE_RD8(p + 2);
}

void fire_render_rgb565(uint16_t *dst)
{
    const uint8_t *src = s_grid;
    uint32_t n = FIRE_PIXELS;
    while (n--) *dst++ = FIRE_RD16(&fire_pal565[*src++]);
}

void fire_render_rows_rgb565(fire_row_cb cb, void *ctx)
{
    uint16_t line[FIRE_WIDTH];
    const uint8_t *src = s_grid;
    uint16_t row, x;
    for (row = 0; row < FIRE_HEIGHT; row++) {
        for (x = 0; x < FIRE_WIDTH; x++) line[x] = FIRE_RD16(&fire_pal565[*src++]);
        cb(row, line, ctx);
    }
}
