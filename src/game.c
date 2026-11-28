// Tinker Pad: Boids lake. A flock of swallows over a lake and a school of fish under it.
//
// Simulation: boids.c, a port of SpriteCook's Godot boids project (same rules and numbers),
// stepped at a fixed 60 Hz whatever the display frame rate.
//
// Controls
//   arrows      move the pointer (it appears when you move it)
//   MID (hold)  scare the fish around the pointer
//   SET         a swallow skims across the water and scatters the school
//   RST         restart
//
// The lake scene is 480 x 268 px; it sits LAKE_OY px down the 480 x 320 screen with more
// sky above and water below. The background is static, so the kit only resends the
// strips where something moved.

#include "game.h"

#include <math.h>
#include <string.h>

#include "boids.h"
#include "pico/stdlib.h"

#define LAKE_OY       26   // lake y 0 is screen row 26
#define WARMUP_STEPS  600  // settle for 10 s before the first frame (like play.gd)
#define MAX_STEPS     10   // most sim steps per update; slower displays slow the sim down
#define CURSOR_SPEED  140  // px/s
#define CURSOR_IDLE_S 4    // pointer hides after this long untouched

#define RGB(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))

static lake_t lake;
static uint64_t last_us, acc_us;

// pointer, in lake coordinates
static float cur_x = 300, cur_y = 205;
static float cur_idle = 99;
static int cur_active;

// skimming swallow (SET)
static int   skim_on;
static float skim_x;
#define SKIM_Y     170.0f   // drawn just above the surface
#define SKIM_THR_Y 176.0f   // threat point, as in test.gd
#define SKIM_SPEED 147.0f   // 220 px in 1.5 s, as in test.gd

// ---------------------------------------------------------------- background
static uint16_t sky_row[GAME_H], water_row[GAME_H], deep_row[GAME_H];
static int16_t  far_top[GAME_W], near_top[GAME_W];
static const int SURF = LAKE_SURFACE + LAKE_OY;  // screen row of the water surface

static const uint16_t C_FAR = RGB(196, 150, 146);
static const uint16_t C_NEAR = RGB(92, 84, 104);
static const uint16_t C_SURF = RGB(222, 234, 222);
static const uint16_t C_BIRD = RGB(44, 40, 72);
static const uint16_t C_THROAT = RGB(196, 72, 56);
static const uint16_t C_BELLY = RGB(232, 224, 214);
static const uint16_t C_FISH = RGB(176, 204, 178);
static const uint16_t C_FISH_D = RGB(110, 150, 140);
static const uint16_t C_EYE = RGB(20, 30, 40);

static uint16_t mix(int r0, int g0, int b0, int r1, int g1, int b1, int k, int n) {
    return RGB(r0 + (r1 - r0) * k / n, g0 + (g1 - g0) * k / n, b0 + (b1 - b0) * k / n);
}

static void build_background(void) {
    for (int y = 0; y < GAME_H; y++) {
        int ys = y < SURF ? y : SURF - 1;
        sky_row[y] = mix(126, 150, 196, 240, 204, 160, ys, SURF - 1);       // dusk gradient
        int d = y > SURF ? y - SURF : 0, dn = GAME_H - SURF;
        water_row[y] = mix(66, 136, 146, 30, 74, 96, d, dn);
        deep_row[y] = mix(40, 96, 112, 18, 48, 70, d, dn);
    }
    for (int x = 0; x < GAME_W; x++) {
        float fx = (float)x;
        // far hills: smooth swells
        far_top[x] = (int16_t)(SURF - 30 - 10 * sinf(fx * 0.011f + 1.0f) - 5 * sinf(fx * 0.031f));
        // near treeline: low bank with pines (sawtooth spikes) at the two ends
        int h = 6 + (int)(3 * sinf(fx * 0.05f));
        int left = x < 120, right = x > 410;
        if (left || right) {
            int p = x % 13, tip = 13 / 2;
            int ph = (left ? 34 - x / 5 : 16 + (x - 410) / 3);
            int dist = p > tip ? p - tip : tip - p;
            int pine = ph - dist * 3;
            if (pine > h) h = pine;
        }
        near_top[x] = (int16_t)(SURF - h);
    }
}

// --------------------------------------------------------------------- sprites
// Bird: swallow facing right, 11 x 7, centre (5, 3). '#' body, 'r' throat, 'w' belly.
// 4 frames: wings up, level, down, level.
static const char *const BIRD_F[4][7] = {
    {"....##.....", ".....##....", "#.....#....", ".#########.", "#....wwr...", "...........", "..........."},
    {"...........", "...........", "#..#####...", ".#########.", "#....wwr...", "...........", "..........."},
    {"...........", "...........", "#..........", ".#########.", "#...##wr...", ".....##....", "......#...."},
    {"...........", "...........", "#..#####...", ".#########.", "#....wwr...", "...........", "..........."},
};
#define BIRD_W 11
#define BIRD_H 7

// Fish facing right, 11 x 5, centre (5, 2). 'd' darker back, 'e' eye. Tail drawn separately.
static const char *const FISH_B[5] = {
    "....ddd....",
    "..dddddde..",
    "..########.",
    "..#######..",
    ".....#.....",
};
#define FISH_W 11
#define FISH_H 5

// Column shift for the three pitches: nose-side columns move down for +1 (nose down).
// tan(15 deg) = 0.268 per column from the centre, rounded to whole pixels.
static int pitch_shift(int col, int centre, int pitch) {
    if (!pitch) return 0;
    float s = (float)(col - centre) * 0.268f;
    int k = (int)(s < 0 ? s - 0.5f : s + 0.5f);
    return k * pitch;
}

static inline void put(uint16_t *buf, int y0, int rows, int x, int y, uint16_t c) {
    if ((unsigned)x < GAME_W && y >= y0 && y < y0 + rows) buf[(y - y0) * GAME_W + x] = c;
}

static void draw_bird(uint16_t *buf, int y0, int rows, float lx, float ly, int left, int pitch, int frame) {
    int cx = (int)floorf(lx + 0.5f), cy = (int)floorf(ly + 0.5f) + LAKE_OY;
    if (cy + BIRD_H < y0 || cy - BIRD_H > y0 + rows) return;
    for (int r = 0; r < BIRD_H; r++)
        for (int c = 0; c < BIRD_W; c++) {
            char ch = BIRD_F[frame][r][c];
            if (ch == '.') continue;
            uint16_t col = ch == 'r' ? C_THROAT : ch == 'w' ? C_BELLY : C_BIRD;
            int sx = left ? (BIRD_W - 1 - c) : c;
            put(buf, y0, rows, cx + sx - 5, cy + r - 3 + pitch_shift(c, 5, pitch), col);
        }
}

static void draw_fish(uint16_t *buf, int y0, int rows, float lx, float ly, int left, int pitch, int frame) {
    int cx = (int)floorf(lx + 0.5f), cy = (int)floorf(ly + 0.5f) + LAKE_OY;
    if (cy + FISH_H < y0 || cy - FISH_H > y0 + rows) return;
    for (int r = 0; r < FISH_H; r++)
        for (int c = 0; c < FISH_W; c++) {
            char ch = FISH_B[r][c];
            if (ch == '.') continue;
            uint16_t col = ch == 'd' ? C_FISH_D : ch == 'e' ? C_EYE : C_FISH;
            int sx = left ? (FISH_W - 1 - c) : c;
            put(buf, y0, rows, cx + sx - 5, cy + r - 2 + pitch_shift(c, 5, pitch), col);
        }
    // tail: a V that swishes up and down, frames 0..3 -> offset -1, 0, 1, 0
    static const int sw[4] = {-1, 0, 1, 0};
    int d = sw[frame];
    int tx1 = left ? cx + 5 : cx - 4, tx0 = left ? cx + 6 : cx - 5;
    int ps = pitch_shift(0, 5, pitch);
    for (int k = -1; k <= 1; k++) put(buf, y0, rows, tx1, cy + d + k + ps, C_FISH);
    put(buf, y0, rows, tx0, cy + d - 2 + ps, C_FISH);
    put(buf, y0, rows, tx0, cy + d + 2 + ps, C_FISH);
}

// ------------------------------------------------------------------------ API
void game_init(void) {
    build_background();
    lake_init(&lake, 0.0f, NULL);
    for (int k = 0; k < WARMUP_STEPS; k++) lake_step(&lake, BOIDS_DT);
    last_us = time_us_64();
    acc_us = 0;
    cur_idle = 99;
    cur_active = 0;
    skim_on = 0;
}

void game_update(uint8_t held, uint8_t pressed) {
    uint64_t now = time_us_64();
    uint64_t dt_us = now - last_us;
    last_us = now;
    float dt = (float)dt_us * 1e-6f;

    if (pressed & JOY_RESET) {
        game_init();
        return;
    }

    // pointer
    float mx = 0, my = 0;
    if (held & JOY_LEFT) mx -= 1;
    if (held & JOY_RIGHT) mx += 1;
    if (held & JOY_UP) my -= 1;
    if (held & JOY_DOWN) my += 1;
    if (mx != 0 || my != 0 || (held & JOY_MID)) cur_idle = 0;
    else cur_idle += dt;
    cur_x += mx * CURSOR_SPEED * dt;
    cur_y += my * CURSOR_SPEED * dt;
    if (cur_x < 0) cur_x = 0;
    if (cur_x > LAKE_W - 1) cur_x = LAKE_W - 1;
    if (cur_y < -LAKE_OY) cur_y = -LAKE_OY;
    if (cur_y > GAME_H - LAKE_OY - 1) cur_y = (float)(GAME_H - LAKE_OY - 1);
    cur_active = (held & JOY_MID) != 0;

    if ((pressed & JOY_SET) && !skim_on) {
        skim_on = 1;
        skim_x = LAKE_W + 10;
    }

    // fixed 60 Hz simulation
    const uint64_t step_us = 16667;
    acc_us += dt_us;
    if (acc_us > MAX_STEPS * step_us) acc_us = MAX_STEPS * step_us;
    while (acc_us >= step_us) {
        acc_us -= step_us;
        if (skim_on) {
            skim_x -= SKIM_SPEED * BOIDS_DT;
            if (skim_x < -20) skim_on = 0;
        }
        flock_t *f = &lake.fish;
        if (cur_active) {
            f->threat_on = 1; f->threat_x = cur_x; f->threat_y = cur_y;
        } else if (skim_on) {
            f->threat_on = 1; f->threat_x = skim_x; f->threat_y = SKIM_THR_Y;
        } else {
            f->threat_on = 0;
        }
        lake_step(&lake, BOIDS_DT);
    }
}

void game_draw(uint16_t *buf, int y0, int rows) {
    // background
    for (int r = 0; r < rows; r++) {
        int y = y0 + r;
        uint16_t *row = buf + r * GAME_W;
        if (y < SURF) {
            uint16_t s = sky_row[y];
            for (int x = 0; x < GAME_W; x++) row[x] = y >= far_top[x] ? C_FAR : s;
        } else if (y == SURF) {
            for (int x = 0; x < GAME_W; x++) row[x] = C_SURF;
        } else {
            uint16_t w = water_row[y], d = deep_row[y];
            int edge = 150 - (y - SURF) / 2;              // deep water on the left
            for (int x = 0; x < GAME_W; x++) row[x] = x < edge ? d : w;
        }
    }

    float t = (float)lake.t;
    // fish
    flock_t *f = &lake.fish;
    for (int i = 0; i < f->n; i++) {
        float rate = f->scared[i] ? 14.0f : 6.0f;
        int frame = (int)(t * rate + (float)i * 1.7f) & 3;
        draw_fish(buf, y0, rows, f->px[i], f->py[i], f->left[i], f->pitch[i], frame);
    }
    // birds: flap, but glide (level wings) when diving
    flock_t *b = &lake.birds;
    for (int i = 0; i < b->n; i++) {
        int frame = (int)(t * 10.0f + (float)i * 2.3f) & 3;
        if (b->vy[i] > 40.0f) frame = 1;
        draw_bird(buf, y0, rows, b->px[i], b->py[i], b->left[i], b->pitch[i], frame);
    }

    // near bank and pines in front: birds fly behind them
    for (int r = 0; r < rows; r++) {
        int y = y0 + r;
        if (y >= SURF || y < SURF - 40) continue;
        uint16_t *row = buf + r * GAME_W;
        for (int x = 0; x < GAME_W; x++)
            if (y >= near_top[x]) row[x] = C_NEAR;
    }

    // the skimming swallow is over the water, in front of the bank
    if (skim_on) draw_bird(buf, y0, rows, skim_x, SKIM_Y, 1, 0, (int)(t * 12.0f) & 3);

    // pointer
    if (cur_idle < CURSOR_IDLE_S) {
        int px = (int)cur_x, py = (int)cur_y + LAKE_OY;
        uint16_t c = cur_active ? RGB(230, 60, 50) : RGB(255, 255, 255);
        for (int k = 2; k <= 4; k++) {
            put(buf, y0, rows, px - k, py, c);
            put(buf, y0, rows, px + k, py, c);
            put(buf, y0, rows, px, py - k, c);
            put(buf, y0, rows, px, py + k, c);
        }
    }
}
