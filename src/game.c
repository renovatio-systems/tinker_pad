// Tinker Pad: Boids lake. A flock of swallows over a lake and a school of fish under it.
// You choose which one to play.
//
// Simulation: boids.c, a port of SpriteCook's Godot boids project (same rules and numbers),
// stepped at a fixed 60 Hz whatever the display frame rate. The flock you play follows a leader
// point that the joystick moves.
//
// Controls
//   Menu:    LEFT / RIGHT choose Boids or Fish, SET starts.
//   Playing: the joystick moves your flock. SET pauses and resumes. RST goes back to the menu.
//   Boids:   MID dives the whole flock at the water. A bird that overlaps a fish catches it
//            (10 points, +5 for each extra fish in the same dive). A bird that misses is lost.
//            No birds left: game over.
//   Fish:    AI swallows swoop at your school. Hold MID to dive deep, out of their reach; it
//            uses your air (AIR FULL / AIR EMPTY). A swoop that catches nothing costs the swallows 2 birds and
//            adds 6 fish to your school; a swoop that catches fish just loses you those fish (the
//            swallows never gain birds). A long pause between swoops also adds fish. You start
//            with 30 fish and win when the swallows run out or the school reaches 50. No fish
//            left: game over. Score: 50 for each swoop you dodge, 100 for winning.
//   Both modes show the same score area: your count, a status line, SCORE, the other side.
//
// The lake scene is 480 x 268 px; it sits LAKE_OY px down the 480 x 320 screen with more
// sky above and water below. The background is static, so the kit only resends the
// strips where something moved.

#include "game.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "boids.h"
#include "font5x7.h"
#include "pico/stdlib.h"

#define LAKE_OY       26   // lake y 0 is screen row 26
#define WARMUP_STEPS  600  // settle for 10 s before the first frame (like play.gd)
#define MAX_STEPS     10   // most sim steps per update; slower displays slow the sim down

#define RGB(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))

static lake_t lake;
static uint64_t last_us, acc_us;

// ---------------------------------------------------------------- background
static uint16_t sky_row[GAME_H], water_row[GAME_H], deep_row[GAME_H];
static int16_t  far_top[GAME_W], near_top[GAME_W];
static const int SURF = LAKE_SURFACE + LAKE_OY;  // screen row of the water surface

static const uint16_t C_FAR = RGB(196, 150, 146);
static const uint16_t C_NEAR = RGB(92, 84, 104);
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

// ------------------------------------------------------------------- drawing helpers
static void fillr(uint16_t *buf, int y0, int rows, int x, int y, int w, int h, uint16_t c) {
    for (int yy = y < y0 ? y0 : y; yy < y + h && yy < y0 + rows; yy++)
        for (int xx = x < 0 ? 0 : x; xx < x + w && xx < GAME_W; xx++) buf[(yy - y0) * GAME_W + xx] = c;
}

static void frame_r(uint16_t *buf, int y0, int rows, int x, int y, int w, int h, int t, uint16_t c) {
    fillr(buf, y0, rows, x, y, w, t, c);
    fillr(buf, y0, rows, x, y + h - t, w, t, c);
    fillr(buf, y0, rows, x, y, t, h, c);
    fillr(buf, y0, rows, x + w - t, y, t, h, c);
}

static int text_w(const char *s, int scale) { return (int)strlen(s) * 6 * scale - scale; }

static void text_at(uint16_t *buf, int y0, int rows, int x, int y, const char *s, uint16_t c, int scale) {
    if (y + 7 * scale < y0 || y > y0 + rows) return;
    for (; *s; s++, x += 6 * scale) {
        const uint8_t *cols = font5x7_glyph(*s);
        for (int gx = 0; gx < 5; gx++)
            for (int gy = 0; gy < 7; gy++)
                if ((cols[gx] >> gy) & 1) fillr(buf, y0, rows, x + gx * scale, y + gy * scale, scale, scale, c);
    }
}

// Text with a dark edge, readable on the sky and on the water.
static void text_o(uint16_t *buf, int y0, int rows, int x, int y, const char *s, uint16_t c, int scale) {
    text_at(buf, y0, rows, x + 1, y + 1, s, RGB(10, 20, 30), scale);
    text_at(buf, y0, rows, x, y, s, c, scale);
}

static void text_centre_o(uint16_t *buf, int y0, int rows, int y, const char *s, uint16_t c, int scale) {
    int x = (GAME_W - ((int)strlen(s) * 6 * scale - scale)) / 2;
    text_at(buf, y0, rows, x + 1, y + 1, s, RGB(10, 20, 30), scale);
    text_at(buf, y0, rows, x, y, s, c, scale);
}

static void text_centre(uint16_t *buf, int y0, int rows, int y, const char *s, uint16_t c, int scale) {
    text_at(buf, y0, rows, (GAME_W - text_w(s, scale)) / 2, y, s, c, scale);
}

// A bird or fish picture blown up `k` times, centred on (cx, cy). For the menu cards.
static void big_bird(uint16_t *buf, int y0, int rows, int cx, int cy, int k) {
    for (int r = 0; r < BIRD_H; r++)
        for (int c = 0; c < BIRD_W; c++) {
            char ch = BIRD_F[1][r][c];
            if (ch == '.') continue;
            uint16_t col = ch == 'r' ? C_THROAT : ch == 'w' ? C_BELLY : C_BIRD;
            fillr(buf, y0, rows, cx + (c - 5) * k, cy + (r - 3) * k, k, k, col);
        }
}

static void big_fish(uint16_t *buf, int y0, int rows, int cx, int cy, int k) {
    for (int r = 0; r < FISH_H; r++)
        for (int c = 0; c < FISH_W; c++) {
            char ch = FISH_B[r][c];
            if (ch == '.') continue;
            uint16_t col = ch == 'd' ? C_FISH_D : ch == 'e' ? C_EYE : C_FISH;
            fillr(buf, y0, rows, cx + (c - 5) * k, cy + (r - 2) * k, k, k, col);
        }
    fillr(buf, y0, rows, cx - 5 * k, cy - 2 * k, k, 3 * k, C_FISH);   // the tail
}

// ----------------------------------------------------------------------- the game
typedef enum { G_SELECT, G_PLAY, G_OVER } gstate_t;
static gstate_t gstate;
static int sel;                  // menu: 0 Boids, 1 Fish
static int play_birds;           // 1: the player flies the swallows; 0: the player swims the fish
static boids_cfg_t cfg_birds, cfg_fish;   // copies, so the game can change the fish's limits
static float lead_x, lead_y;     // the player's leader point (lake coordinates)
static int score;
static int fish_won;             // fish mode: the swallows ran out of birds
static int paused;               // SET pauses the game: everything freezes until SET again
static float ai_x = 285;        // the AI swallows' leader (fish mode)
static float elapsed;            // seconds played
static float breath;             // fish: 1 = full breath
static int exhausted;            // fish: out of breath, must recover before diving again
static int deep;                 // fish: diving deep right now
static uint32_t grng = 12345;

static int grand(int n) {
    grng = grng * 1664525u + 1013904223u;
    return (int)((grng >> 16) % (uint32_t)n);
}

// Limits. Lake coordinates: the water surface is at LAKE_SURFACE (173), the fish live 184 to 232.
#define LEAD_SPEED_BIRDS 125.0f
#define LEAD_SPEED_FISH   72.0f
#define BIRD_Y_MIN        34.0f
#define BIRD_Y_MAX       146.0f
#define FISH_Y_MIN       190.0f
#define FISH_Y_MAX       226.0f
#define FISH_DEEP_Y      254.0f   // where the school heads when diving
#define DIVE_V           330.0f   // a dive, px/s
#define CLIMB_V          260.0f
#define STRIKE_Y         200.0f   // a diving bird plunges to here, then overlap is checked
#define STRIKE_DX         18.0f   // how close a bird must be to a fish to overlap it
#define STRIKE_DY         12.0f
#define CLIMB_TO         150.0f   // climbing birds rejoin the flock above this
#define BREATH_SECONDS     2.0f
#define BREATH_RECOVER_S   3.0f
#define FISH_RESPAWN_TICKS 240    // boids mode: a caught fish comes back after 4 s
#define DODGE_POINTS      50      // fish mode: score for a swoop that catches nothing
#define WIN_POINTS       100      // fish mode: score for winning
#define AI_WHIFF_LOSS      2      // fish mode: a swoop that catches nothing costs the swallows this many birds...
#define AI_WHIFF_FISH      6      // ...and brings this many fish to your school
#define FISH_START_BOIDS  20      // boids mode: the school the lake keeps
#define FISH_START        30      // fish mode: the school you start with
#define FISH_MAX          50      // fish mode: the school never grows past this (and filling it wins)
#define IDLE_START_S       5.0f   // fish mode: the swallows have not attacked for this long and the school starts to grow...
#define IDLE_EVERY_S       2.0f   // ...by one fish this often

// The dive. Used by the player's birds (boids mode) and by the AI's birds (fish mode).
static int dive_on, dive_catches, dive_cool;
static float taken_x[BOIDS_MAX], taken_y[BOIDS_MAX];   // fish caught in this dive: late birds can still overlap them
static uint8_t bstate[BOIDS_MAX];   // 0 flying, 1 diving, 2 climbing back
static int respawn_t[BOIDS_MAX];    // boids mode: ticks until a caught fish returns
static int fish_pop = FISH_START_BOIDS;   // boids mode: how many fish the school keeps (caught ones swim back in)
static float idle_t, idle_add_t;      // fish mode: seconds since the swallows last dived, and since the last fish was added
static boids_cfg_t fish_base;         // the fish settings, with room for FISH_MAX fish
static int threat_t;                // boids mode: fish scatter for this many ticks after a strike

typedef struct { float x, y; int t, val; } pop_t;   // a floating "+10" / "-1"
static pop_t pops[6];
static char msg1[32], msg2[40];     // a banner under the HUD, e.g. "SWOOP MISSED!"
static int msg_t, msg_good;          // ticks left, and 1 if it is good news for the player
static struct { float x; int t; } splashes[6];

static void add_pop(float x, float y, int val) {
    for (int i = 0; i < 6; i++)
        if (pops[i].t <= 0) { pops[i].x = x; pops[i].y = y; pops[i].t = 45; pops[i].val = val; return; }
}
static void set_msg(const char *a, const char *b, int good) {
    snprintf(msg1, sizeof msg1, "%s", a);
    snprintf(msg2, sizeof msg2, "%s", b);
    msg_t = 110;
    msg_good = good;
}
static void add_splash(float x) {
    for (int i = 0; i < 6; i++)
        if (splashes[i].t <= 0) { splashes[i].x = x; splashes[i].t = 24; return; }
}

static int count_alive(const flock_t *f) {
    int n = 0;
    for (int i = 0; i < f->n; i++) n += f->alive[i];
    return n;
}

static void dive_start(void) {
    flock_t *b = &lake.birds;
    for (int i = 0; i < b->n; i++) {
        if (!b->alive[i]) continue;
        bstate[i] = 1;
        b->dive[i] = 1;
        b->vx[i] *= 0.3f;
        b->vy[i] = DIVE_V;
    }
    dive_on = 1;
    dive_catches = 0;
    idle_t = idle_add_t = 0;
}

static int overlaps_taken(float x, float y) {
    for (int k = 0; k < dive_catches; k++) {
        float dx = taken_x[k] - x, dy = taken_y[k] - y;
        if (dx < 0) dx = -dx;
        if (dy < 0) dy = -dy;
        if (dx <= STRIKE_DX && dy <= STRIKE_DY) return 1;
    }
    return 0;
}

// Fish mode: how many fish are swimming or about to swim in.
static int fish_pending(void) {
    int n = 0;
    for (int j = 0; j < lake.fish.n; j++) n += !lake.fish.alive[j] && respawn_t[j] > 0;
    return n;
}

// Fish mode: `n` more fish join the school a moment from now, up to FISH_MAX in all.
static void fish_add(int n) {
    flock_t *fi = &lake.fish;
    int have = count_alive(fi) + fish_pending();
    for (int j = 0; j < fi->n && n > 0 && have < FISH_MAX; j++) {
        if (fi->alive[j] || respawn_t[j] > 0) continue;
        respawn_t[j] = 30 + 6 * (have % 8);   // stagger them so they do not all appear at once
        have++;
        n--;
    }
}

// Fish mode: the swallows lose `n` birds, chosen at random.
static void ai_lose_birds(int n) {
    flock_t *b = &lake.birds;
    while (n > 0 && count_alive(b) > 0) {
        int k = grand(b->n);
        for (int t = 0; t < b->n && !b->alive[k]; t++) k = (k + 1) % b->n;
        if (!b->alive[k]) break;
        b->alive[k] = 0;
        b->dive[k] = 0;
        n--;
    }
}

// A bird reaches the water: it catches a fish it overlaps, or misses.
static void strike(int i) {
    flock_t *b = &lake.birds, *fi = &lake.fish;
    int hit = -1;
    float best = 1e9f;
    for (int j = 0; j < fi->n; j++) {
        if (!fi->alive[j]) continue;
        float dx = fi->px[j] - b->px[i], dy = fi->py[j] - b->py[i];
        if (dx < 0) dx = -dx;
        if (dy < 0) dy = -dy;
        if (dx <= STRIKE_DX && dy <= STRIKE_DY && dx + dy < best) { best = dx + dy; hit = j; }
    }
    if (hit >= 0) {
        fi->alive[hit] = 0;
        respawn_t[hit] = play_birds ? FISH_RESPAWN_TICKS : 0;
        taken_x[dive_catches] = fi->px[hit];
        taken_y[dive_catches] = fi->py[hit];
        dive_catches++;
        if (play_birds) {
            int pts = 10 + (dive_catches > 1 ? 5 : 0);   // +5 for each extra fish in the same dive
            score += pts;
            add_pop(b->px[i], b->py[i], pts);
        } else {
        }
        bstate[i] = 2;
        b->vy[i] = -CLIMB_V;
    } else if (overlaps_taken(b->px[i], b->py[i])) {
        bstate[i] = 2;                  // a fish another bird just caught was here: no points, but no miss
        b->vy[i] = -CLIMB_V;
    } else if (play_birds) {            // a miss costs the player a bird
        b->alive[i] = 0;
        b->dive[i] = 0;
        add_splash(b->px[i]);
    } else {                            // the AI's birds just climb back (the swoop as a whole is judged when it ends)
        bstate[i] = 2;
        b->vy[i] = -CLIMB_V;
    }
    if (play_birds) {                   // the school scatters from the splash
        fi->threat_on = 1;
        fi->threat_x = b->px[i];
        fi->threat_y = LAKE_SURFACE;
        threat_t = 20;
    }
}

// Fish mode: the AI's swoop is over. Caught nothing: the swallows lose birds and the school grows.
// Caught fish: those fish are gone (no swallows are added).
static void swoop_result(void) {
    char a[40];
    if (dive_catches == 0) {
        int before = count_alive(&lake.birds);
        ai_lose_birds(AI_WHIFF_LOSS);
        int lost = before - count_alive(&lake.birds);
        fish_add(AI_WHIFF_FISH);
        score += DODGE_POINTS;
        snprintf(a, sizeof a, "-%d SWALLOWS  +%d FISH  +%d", lost, AI_WHIFF_FISH, DODGE_POINTS);
        set_msg("SWOOP MISSED!", a, 1);
    } else {
        snprintf(a, sizeof a, "%d FISH LOST", dive_catches);
        set_msg("FISH CAUGHT!", a, 0);
    }
}

static void dive_tick(void) {
    flock_t *b = &lake.birds;
    int any = 0;
    for (int i = 0; i < b->n; i++) {
        if (!b->alive[i]) continue;
        if (bstate[i] == 1) {
            any = 1;
            b->vx[i] *= 0.92f;
            b->vy[i] = DIVE_V;
            if (b->py[i] >= STRIKE_Y) strike(i);
        } else if (bstate[i] == 2) {
            any = 1;
            b->vy[i] = -CLIMB_V;
            if (b->py[i] < CLIMB_TO) {   // back with the flock
                bstate[i] = 0;
                b->dive[i] = 0;
                b->vy[i] = -60;
            }
        }
    }
    if (!any && dive_on) {
        dive_on = 0;
        dive_cool = 40;
        if (!play_birds) swoop_result();
    }
}

// ---- the AI's swallows, when the player is the fish
enum { AI_HUNT, AI_WIND, AI_DIVE, AI_COOL };
static int ai_state;
static float ai_t, ai_hunt_len;

static float fish_centre_x(void) {
    const flock_t *f = &lake.fish;
    float sum = 0;
    int n = 0;
    for (int i = 0; i < f->n; i++)
        if (f->alive[i]) { sum += f->px[i]; n++; }
    return n ? sum / (float)n : 285;
}

static float ai_windup(void) {      // seconds of warning before a swoop: shorter as the game goes on
    float w = 1.15f - elapsed * 0.004f;
    return w < 0.8f ? 0.8f : w;
}

static void ai_tick(float dt) {
    flock_t *b = &lake.birds;
    float speed = 78.0f + elapsed * 0.3f;
    if (speed > 115.0f) speed = 115.0f;
    switch (ai_state) {
    case AI_HUNT: {
        float d = fish_centre_x() - ai_x, step = speed * dt;
        step = d > step ? step : d < -step ? -step : d;
        ai_x += step;
        b->lead_vx = step / dt;
        ai_t += dt;
        if (ai_t >= ai_hunt_len && !dive_on) { ai_state = AI_WIND; ai_t = 0; b->lead_vx = 0; }
        break;
    }
    case AI_WIND:
        b->lead_vx = 0;
        ai_t += dt;
        if (ai_t >= ai_windup()) { dive_start(); ai_state = AI_DIVE; ai_t = 0; }
        break;
    case AI_DIVE:
        if (!dive_on) { ai_state = AI_COOL; ai_t = 0; }
        break;
    default:
        ai_t += dt;
        if (ai_t >= 1.2f) {
            ai_state = AI_HUNT;
            ai_t = 0;
            ai_hunt_len = (3.6f - elapsed * 0.02f < 1.6f ? 1.6f : 3.6f - elapsed * 0.02f) + (float)grand(100) / 100.0f;
        }
    }
    b->lead_x = ai_x;
    b->lead_y = 96;
}

// ---------------------------------------------------------------------------- API
static void start_game(void) {
    flock_t *b = &lake.birds, *fi = &lake.fish;
    play_birds = sel == 0;
    paused = 0;
    score = 0;
    elapsed = 0;
    breath = 1;
    exhausted = 0;
    deep = 0;
    dive_on = 0;
    dive_catches = 0;
    dive_cool = 0;
    fish_pop = FISH_START_BOIDS;
    fish_won = 0;
    msg_t = 0;
    idle_t = idle_add_t = 0;
    threat_t = 0;
    ai_state = AI_COOL;
    ai_t = 0;
    ai_hunt_len = 3.0f;
    for (int i = 0; i < BOIDS_MAX; i++) { bstate[i] = 0; respawn_t[i] = 0; }
    for (int i = 0; i < 6; i++) { pops[i].t = 0; splashes[i].t = 0; }

    cfg_birds = BOIDS_BIRDS;
    cfg_birds.lead_r = 34;
    cfg_fish = fish_base;
    cfg_fish.lead_r = 24;
    cfg_fish.left = 14;
    cfg_fish.right = 466;
    cfg_fish.top = 186;
    cfg_fish.bottom = 234;
    if (!play_birds) {          // the fish you steer are a little quicker
        cfg_fish.vmax = 82;
        cfg_fish.acc = 320;
    }
    b->cfg = &cfg_birds;
    fi->cfg = &cfg_fish;
    if (!play_birds)            // fish mode starts with a bigger school: wake the spare fish next to the others
        for (int j = FISH_START_BOIDS; j < FISH_START; j++) {
            fi->alive[j] = 1;
            fi->px[j] = fish_centre_x() + (float)grand(60) - 30.0f;
            fi->py[j] = 206.0f + (float)grand(16) - 8.0f;
            fi->vx[j] = fi->vy[j] = 0;
        }

    // Whoever is not the player is driven by the game: both flocks follow a leader point.
    b->lead_on = 1;
    b->lead_vx = b->lead_vy = 0;
    if (play_birds) {
        lead_x = 255;
        lead_y = 100;
        b->lead_x = lead_x;
        b->lead_y = lead_y;
        fi->lead_on = 0;            // the fish just swim their usual loop
    } else {
        ai_x = 285;
        b->lead_x = ai_x;
        b->lead_y = 96;
        lead_x = 285;
        lead_y = 206;
        fi->lead_on = 1;
        fi->lead_x = lead_x;
        fi->lead_y = lead_y;
        fi->lead_vx = fi->lead_vy = 0;
    }
    gstate = G_PLAY;
}

void game_init(void) {
    build_background();
    lake_init(&lake, 0.0f, NULL);
    fish_base = BOIDS_FISH;
    fish_base.count = FISH_MAX;                 // 50 slots: the first 20 swim, the rest are spares
    flock_init(&lake.fish, &fish_base, 0.0f);
    for (int i = FISH_START_BOIDS; i < FISH_MAX; i++) lake.fish.alive[i] = 0;
    for (int k = 0; k < WARMUP_STEPS; k++) lake_step(&lake, BOIDS_DT);
    last_us = time_us_64();
    acc_us = 0;
    gstate = G_SELECT;
    paused = 0;
    sel = 0;
    for (int i = 0; i < BOIDS_MAX; i++) { lake.birds.alive[i] = 1; lake.birds.dive[i] = 0; respawn_t[i] = 0; }
    lake.birds.lead_on = lake.fish.lead_on = 0;
    dive_on = 0;
    play_birds = 1;
}

// One 60 Hz step of the game itself (the player's input, the dive, scoring), before the boids move.
static void play_step(uint8_t held, uint8_t pressed) {
    const float dt = (float)BOIDS_DT;
    flock_t *b = &lake.birds, *fi = &lake.fish;
    float mx = 0, my = 0;
    if (held & JOY_LEFT) mx -= 1;
    if (held & JOY_RIGHT) mx += 1;
    if (held & JOY_UP) my -= 1;
    if (held & JOY_DOWN) my += 1;
    elapsed += dt;
    if (dive_cool > 0) dive_cool--;
    if (msg_t > 0) msg_t--;
    for (int i = 0; i < 6; i++) {
        if (pops[i].t > 0) pops[i].t--;
        if (splashes[i].t > 0) splashes[i].t--;
    }

    if (play_birds) {
        b->lead_vx = mx * LEAD_SPEED_BIRDS;
        b->lead_vy = my * LEAD_SPEED_BIRDS;
        lead_x += b->lead_vx * dt;
        lead_y += b->lead_vy * dt;
        if (lead_x < 10) lead_x = 10;
        if (lead_x > LAKE_W - 10) lead_x = LAKE_W - 10;
        if (lead_y < BIRD_Y_MIN) lead_y = BIRD_Y_MIN;
        if (lead_y > BIRD_Y_MAX) lead_y = BIRD_Y_MAX;
        b->lead_x = lead_x;
        b->lead_y = lead_y;
        if ((pressed & JOY_MID) && !dive_on && dive_cool == 0) dive_start();
        // keep the school at fish_pop: caught fish and new ones swim in a moment later
        int have = 0;
        for (int j = 0; j < fi->n; j++) have += fi->alive[j] || respawn_t[j] > 0;
        for (int j = 0; j < fi->n && have < fish_pop; j++)
            if (!fi->alive[j] && respawn_t[j] == 0) { respawn_t[j] = 90; have++; }
        // caught and new fish arrive after a short delay
        for (int j = 0; j < fi->n; j++) {
            if (fi->alive[j] || respawn_t[j] <= 0) continue;
            if (--respawn_t[j] == 0) {
                fi->alive[j] = 1;
                fi->px[j] = 200 + (float)grand(170);
                fi->py[j] = 205 + (float)grand(14);
                fi->vx[j] = fi->vy[j] = 0;
            }
        }
        if (threat_t > 0 && --threat_t == 0) fi->threat_on = 0;
    } else {
        // fish: the joystick steers the school; MID dives deep while there is breath
        float vx = mx * LEAD_SPEED_FISH, vy = my * LEAD_SPEED_FISH;
        deep = (held & JOY_MID) && !exhausted && breath > 0;
        if (deep) {
            breath -= dt / BREATH_SECONDS;
            if (breath <= 0) { breath = 0; exhausted = 1; deep = 0; }
        } else {
            breath += dt / BREATH_RECOVER_S;
            if (breath >= 1) breath = 1;
            if (exhausted && breath >= 0.4f) exhausted = 0;
        }
        lead_x += vx * dt;
        lead_y += vy * dt;
        if (lead_x < 24) lead_x = 24;
        if (lead_x > LAKE_W - 24) lead_x = LAKE_W - 24;
        if (lead_y < FISH_Y_MIN) lead_y = FISH_Y_MIN;
        if (lead_y > FISH_Y_MAX) lead_y = FISH_Y_MAX;
        fi->lead_x = lead_x;
        fi->lead_y = deep ? FISH_DEEP_Y : lead_y;
        fi->lead_vx = vx;
        fi->lead_vy = deep ? 90.0f : vy;
        cfg_fish.bottom = deep ? 270.0f : 234.0f;
        if (deep)    // a firm push down, so the school is out of reach in a fraction of a second
            for (int j = 0; j < fi->n; j++)
                if (fi->alive[j]) fi->vy[j] += 420.0f * dt;
        ai_tick(dt);
        // the swallows have not attacked for a while: the school grows
        if (!dive_on) {
            idle_t += dt;
            if (idle_t >= IDLE_START_S) {
                idle_add_t += dt;
                if (idle_add_t >= IDLE_EVERY_S) { idle_add_t = 0; fish_add(1); }
            }
        }
        // new fish swim in next to the school
        for (int j = 0; j < fi->n; j++) {
            if (fi->alive[j] || respawn_t[j] <= 0) continue;
            if (--respawn_t[j] == 0) {
                fi->alive[j] = 1;
                fi->px[j] = fish_centre_x() + (float)grand(80) - 40.0f;
                fi->py[j] = lead_y + (float)grand(16) - 8.0f;
                fi->vx[j] = fi->vy[j] = 0;
            }
        }
    }
    dive_tick();

    // game over
    if (play_birds && count_alive(b) == 0) gstate = G_OVER;
    if (!play_birds && count_alive(fi) == 0 && fish_pending() == 0) gstate = G_OVER;
    if (!play_birds && gstate == G_PLAY && (count_alive(b) == 0 || count_alive(fi) >= FISH_MAX)) {
        gstate = G_OVER;
        fish_won = 1;
        score += WIN_POINTS;
    }
    if (gstate == G_OVER)
        for (int i = 0; i < b->n; i++) b->dive[i] = 0;
}

void game_update(uint8_t held, uint8_t pressed) {
    uint64_t now = time_us_64();
    uint64_t dt_us = now - last_us;
    last_us = now;

    if (pressed & JOY_RESET) {      // RST: back to the menu
        game_init();
        return;
    }
    if (gstate == G_PLAY && (pressed & JOY_SET)) paused = !paused;   // SET: pause / resume
    if (gstate == G_SELECT) {
        if (pressed & JOY_LEFT) sel = 0;
        if (pressed & JOY_RIGHT) sel = 1;
        if (pressed & JOY_SET) start_game();
    } else if (gstate == G_OVER) {
        if (pressed & JOY_SET) {    // SET only matters on the menu and the game-over screen
            game_init();
            return;
        }
    }

    // fixed 60 Hz simulation
    const uint64_t step_us = 16667;
    if (gstate == G_PLAY && paused) {   // frozen: no time passes, nothing moves
        acc_us = 0;
        return;
    }
    acc_us += dt_us;
    if (acc_us > MAX_STEPS * step_us) acc_us = MAX_STEPS * step_us;
    while (acc_us >= step_us) {
        acc_us -= step_us;
        if (gstate == G_PLAY) {
            play_step(held, pressed);
            pressed = 0;            // a press counts once, however many steps this update runs
        }
        lake_step(&lake, BOIDS_DT);
    }
}

// ---------------------------------------------------------------------------- drawing
// Half of each of two RGB565 colours, added: a 50% blend.
static inline uint16_t blend(uint16_t a, uint16_t b) {
    return (uint16_t)(((a & 0xF7DE) >> 1) + ((b & 0xF7DE) >> 1));
}

static void draw_scene(uint16_t *buf, int y0, int rows) {
    for (int r = 0; r < rows; r++) {
        int y = y0 + r;
        uint16_t *row = buf + r * GAME_W;
        if (y < SURF) {
            uint16_t s = sky_row[y];
            for (int x = 0; x < GAME_W; x++) row[x] = y >= far_top[x] ? C_FAR : s;
        } else if (y == SURF) {
            // The waterline: no bright stripe, just the row above blended with the water below.
            uint16_t w = water_row[y], d = deep_row[y];
            int edge = 150;
            for (int x = 0; x < GAME_W; x++) {
                uint16_t above = SURF - 1 >= near_top[x] ? C_NEAR : SURF - 1 >= far_top[x] ? C_FAR : sky_row[SURF - 1];
                row[x] = blend(above, x < edge ? d : w);
            }
        } else {
            uint16_t w = water_row[y], d = deep_row[y];
            int edge = 150 - (y - SURF) / 2;              // deep water on the left
            for (int x = 0; x < GAME_W; x++) row[x] = x < edge ? d : w;
        }
    }

    float t = (float)lake.t;
    flock_t *f = &lake.fish;
    for (int i = 0; i < f->n; i++) {
        if (!f->alive[i]) continue;
        float rate = f->scared[i] ? 14.0f : 6.0f;
        int frame = (int)(t * rate + (float)i * 1.7f) & 3;
        draw_fish(buf, y0, rows, f->px[i], f->py[i], f->left[i], f->pitch[i], frame);
    }
    // birds: flap, but glide (level wings) when diving
    flock_t *b = &lake.birds;
    for (int i = 0; i < b->n; i++) {
        if (!b->alive[i]) continue;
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
}

static void draw_play_extras(uint16_t *buf, int y0, int rows) {
    // the leader of your flock: a small cross
    {
        int px = (int)lead_x, py = (int)lead_y + LAKE_OY;
        uint16_t c = play_birds ? RGB(255, 255, 255) : RGB(120, 240, 255);
        if (!play_birds && deep) c = RGB(255, 200, 60);
        for (int k = 2; k <= 4; k++) {
            fillr(buf, y0, rows, px - k, py, 1, 1, c);
            fillr(buf, y0, rows, px + k, py, 1, 1, c);
            fillr(buf, y0, rows, px, py - k, 1, 1, c);
            fillr(buf, y0, rows, px, py + k, 1, 1, c);
        }
    }
    for (int i = 0; i < 6; i++) {   // splashes where a bird missed
        if (splashes[i].t <= 0) continue;
        int w = 3 + (24 - splashes[i].t) / 2, x = (int)splashes[i].x;
        fillr(buf, y0, rows, x - w, SURF, 2 * w, 2, RGB(240, 250, 255));
        fillr(buf, y0, rows, x - w / 2, SURF - 4, 2, 3, RGB(240, 250, 255));
        fillr(buf, y0, rows, x + w / 2, SURF - 5, 2, 3, RGB(240, 250, 255));
    }
    for (int i = 0; i < 6; i++) {   // floating scores
        if (pops[i].t <= 0) continue;
        char buf2[8];
        snprintf(buf2, sizeof buf2, pops[i].val > 0 ? "+%d" : "%d", pops[i].val);
        text_o(buf, y0, rows, (int)pops[i].x - 10, (int)pops[i].y + LAKE_OY - (45 - pops[i].t) / 2 - 12, buf2,
               pops[i].val > 0 ? RGB(255, 230, 80) : RGB(255, 110, 100), 2);
    }

    // heads-up display
    char line[32];
    if (msg_t > 0 && !play_birds && gstate == G_PLAY) {
        uint16_t c = msg_good ? RGB(120, 240, 255) : RGB(255, 120, 100);
        text_centre_o(buf, y0, rows, 46, msg1, c, 3);
        text_centre_o(buf, y0, rows, 74, msg2, RGB(255, 255, 255), 2);
    }
    // The score area is the same in both modes: your own count, a status line, the score, the other side.
    snprintf(line, sizeof line, "%s %d", play_birds ? "BIRDS" : "FISH", count_alive(play_birds ? &lake.birds : &lake.fish));
    text_o(buf, y0, rows, 6, 4, line, RGB(255, 255, 255), 2);
    snprintf(line, sizeof line, "SCORE %d", score);
    text_o(buf, y0, rows, GAME_W - 6 - text_w(line, 2), 4, line, RGB(255, 230, 80), 2);
    if (play_birds) {
        if (!dive_on && dive_cool == 0) text_o(buf, y0, rows, 6, 22, "MID: DIVE", RGB(255, 230, 80), 2);
    } else {
        text_o(buf, y0, rows, 6, 22, exhausted ? "AIR EMPTY" : "AIR FULL", exhausted ? RGB(255, 110, 100) : RGB(120, 240, 255), 2);
    }
    snprintf(line, sizeof line, "%s %d", play_birds ? "FISH" : "SWALLOWS", count_alive(play_birds ? &lake.fish : &lake.birds));
    text_o(buf, y0, rows, GAME_W - 6 - text_w(line, 1), 22, line, RGB(255, 255, 255), 1);
}

static void draw_select(uint16_t *buf, int y0, int rows) {
    fillr(buf, y0, rows, 40, 40, 400, 232, RGB(8, 20, 30));
    frame_r(buf, y0, rows, 40, 40, 400, 232, 3, RGB(255, 214, 40));
    text_centre(buf, y0, rows, 54, "PLAY AS", RGB(255, 255, 255), 4);
    for (int c = 0; c < 2; c++) {
        int x = c == 0 ? 62 : 258, on = c == sel;
        fillr(buf, y0, rows, x, 104, 160, 112, on ? RGB(30, 66, 92) : RGB(16, 36, 52));
        frame_r(buf, y0, rows, x, 104, 160, 112, on ? 4 : 2, on ? RGB(255, 214, 40) : RGB(80, 100, 112));
        if (c == 0) big_bird(buf, y0, rows, x + 80, 148, 6);
        else big_fish(buf, y0, rows, x + 80, 148, 6);
        const char *name = c == 0 ? "BOIDS" : "FISH";
        text_at(buf, y0, rows, x + (160 - text_w(name, 3)) / 2, 182, name, on ? RGB(255, 214, 40) : RGB(170, 190, 200), 3);
    }
    text_centre(buf, y0, rows, 226, "LEFT RIGHT: CHOOSE", RGB(170, 200, 210), 2);
    if (((int)(lake.t * 2.0f)) & 1) text_centre(buf, y0, rows, 246, "SET: START", RGB(255, 214, 40), 3);
}

static void draw_paused(uint16_t *buf, int y0, int rows) {
    fillr(buf, y0, rows, 100, 100, 280, 110, RGB(8, 20, 30));
    frame_r(buf, y0, rows, 100, 100, 280, 110, 3, RGB(255, 214, 40));
    text_centre(buf, y0, rows, 112, "PAUSED", RGB(255, 255, 255), 4);
    text_centre(buf, y0, rows, 156, "SET: RESUME", RGB(255, 214, 40), 2);
    text_centre(buf, y0, rows, 178, "RST: MENU", RGB(170, 200, 210), 2);
}

static void draw_over(uint16_t *buf, int y0, int rows) {
    char line[40];
    fillr(buf, y0, rows, 70, 84, 340, 140, RGB(8, 20, 30));
    frame_r(buf, y0, rows, 70, 84, 340, 140, 3, RGB(255, 214, 40));
    text_centre(buf, y0, rows, 96, fish_won ? "FISH WIN!" : "GAME OVER", fish_won ? RGB(120, 240, 255) : RGB(255, 255, 255), 4);
    if (fish_won) {
        snprintf(line, sizeof line, count_alive(&lake.birds) == 0 ? "THE SWALLOWS GAVE UP" : "THE LAKE IS FULL OF FISH");
        text_centre(buf, y0, rows, 132, line, RGB(255, 214, 40), 2);
    }
    snprintf(line, sizeof line, "SCORE %d", score);
    text_centre(buf, y0, rows, fish_won ? 154 : 140, line, RGB(255, 255, 255), 2);
    text_centre(buf, y0, rows, 182, "RST: MENU", RGB(170, 200, 210), 2);
    text_centre(buf, y0, rows, 200, "SET: PLAY AGAIN", RGB(170, 200, 210), 2);
}

void game_draw(uint16_t *buf, int y0, int rows) {
    draw_scene(buf, y0, rows);
    if (gstate == G_SELECT) draw_select(buf, y0, rows);
    else draw_play_extras(buf, y0, rows);
    if (gstate == G_PLAY && paused) draw_paused(buf, y0, rows);
    if (gstate == G_OVER) draw_over(buf, y0, rows);
}
