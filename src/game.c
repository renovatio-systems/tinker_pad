// Turtle Smash: an armoured turtle walks the meadow and fires cannonballs at war-pigs
// flying overhead. Each game has 100 balls; every pig hit scores. The art and the
// game are the turtle-smash originals (src/turtle_art.c, src/meadow_image.c,
// src/intro_images.c), drawn with the Tinker Pad renderer and font.
//
// The art is 320 x 240. It is drawn on a 320 x 240 design grid and scaled to the panel
// with one whole factor, so the same pictures fill the 2.2" (1:1) and the 3.5" (4:3)
// with square pixels.
//
// Buttons: LEFT/RIGHT walk, UP/DOWN aim, hold MID to charge and let go to fire.
// SET skips the intro and pauses the game. RESET starts a new game.

#include "game.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "fireball.h"
#include "font5x7.h"
#include "intro_images.h"
#include "turtle_art.h"

extern const uint16_t meadow_image[320 * 240];

// ---- Layout -----------------------------------------------------------------------
#define DW          320 // the art's size, in design pixels
#define DH          240
#define K(v)        ((v) * GAME_H / DH)     // design length -> panel pixels
#define OX          ((GAME_W - K(DW)) / 2)  // centre the design on a wider panel
#define SX(x)       (OX + K(x))
#define SY(y)       K(y)
#define TEXT_S      (GAME_H >= 300 ? 3 : 2) // HUD text, panel pixels per font pixel
#define GROUND_Y    206                     // the grass line, design rows
#define HUD_H       30                      // scoreboard strip at the top, design rows

#define START_BALLS 100
#define MAX_OBJS    32
#define GRAVITY     36 // added to a ball's vy every tick, Q8 (0.14 px/tick^2)
#define FP          8  // Q8 fixed point: ONE = 1 design pixel
#define ONE         (1 << FP)
#define BALL_R      5

#define ANGLE_MIN    10 // degrees above horizontal
#define ANGLE_MAX    65
#define ANGLE_START  25
#define AIM_STEP     1
#define POWER_MIN    (3 * ONE) // Q8 pixels per tick
#define POWER_MAX    (8 * ONE)
#define CHARGE_TICKS 40        // holding MID this long gives full power
#define RECOIL_PX    5         // barrel kick on firing, recovers 1 px per tick
#define GUIDE_POINTS 8
#define GUIDE_STEP   3         // ticks of flight between guide dots

#define WALK_MAX     120 // turtle walks this far to the right of its start, design px
#define WALK_PERIOD  2   // ticks per pixel walked
#define WOBBLE_TICKS 6   // ticks per leg-wobble frame

#define METER_DX 10 // power meter, relative to the turtle's walk offset
#define METER_Y  62
#define METER_W  52
#define METER_H  8

#define PIG_W        32
#define PIG_H        22
#define PIG_Y_MIN    (HUD_H + 6)
#define PIG_Y_MAX    140
#define PIG_VX_MIN   ONE // design px per tick, Q8
#define PIG_VX_MAX   (2 * ONE)
#define PIG_RESPAWN_MIN 15 // ticks before a pig that flew off comes back
#define PIG_RESPAWN_MAX 45
#define PIG_HIT_RESPAWN 45 // ticks after a hit

#define TITLE_TICKS 90 // title picture: 3 s
#define PANEL_TICKS 60 // each story panel: 2 s
#define PANELS      4

enum { SC_TITLE, SC_STORY, SC_PLAY };
enum { OBJ_BALL, OBJ_FLASH, OBJ_DUST, OBJ_PORK };

typedef struct {
    bool active;
    int kind;
    int x, y, vx, vy; // Q8
    int g;            // gravity added to vy each tick
    int r, r0, life, life0;
} obj_t;

static struct {
    bool active;
    int fx;   // Q8 x
    int vx;   // Q8 px per tick, moving left
    int x, y; // top-left, design px
    int base_y;
    int age;
    uint32_t respawn_at;
} pig;

static uint16_t pig_px[2][PIG_H][PIG_W]; // two wing positions, 0 = transparent

static obj_t objs[MAX_OBJS];
static int scene, paused, panel;
static uint32_t tick;
static uint32_t scene_t;
static int balls_left, hits;
static bool guide_on;
static uint32_t rng = 2463534242u;

// The turtle.
static int walk, step_y, walk_ticks;
static int angle, recoil, charge;
static bool charging;
static int last_power = (POWER_MIN + POWER_MAX) / 2;

// The strip being drawn right now, in panel rows. Pixels outside it are dropped.
static uint16_t *strip;
static int strip_y0, strip_y1;

// ---- Maths ------------------------------------------------------------------------
// sin(0..90 degrees) in Q15; the other quadrants are mirrored from it.
static const uint16_t sin_q15[91] = {
    0, 572, 1144, 1715, 2286, 2856, 3425, 3993, 4560, 5126, 5690, 6252, 6813,
    7371, 7927, 8481, 9032, 9580, 10126, 10668, 11207, 11743, 12275, 12803, 13328, 13848,
    14365, 14876, 15384, 15886, 16384, 16877, 17364, 17847, 18324, 18795, 19261, 19720, 20174,
    20622, 21063, 21498, 21926, 22348, 22763, 23170, 23571, 23965, 24351, 24730, 25102, 25466,
    25822, 26170, 26510, 26842, 27166, 27482, 27789, 28088, 28378, 28660, 28932, 29197, 29452,
    29698, 29935, 30163, 30382, 30592, 30792, 30983, 31164, 31336, 31499, 31651, 31795, 31928,
    32052, 32166, 32270, 32365, 32449, 32524, 32588, 32643, 32688, 32723, 32748, 32763, 32768,
};
#define TRIG_SHIFT 15
#define HALF_TRIG  (1 << (TRIG_SHIFT - 1))

static int fx_sin(int deg) {
    deg %= 360;
    if (deg < 0) deg += 360;
    if (deg > 180) return -fx_sin(deg - 180);
    if (deg > 90) deg = 180 - deg;
    return sin_q15[deg];
}
static int fx_cos(int deg) { return fx_sin(deg + 90); }

static int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

static uint32_t rnd(void) { // xorshift32
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return rng;
}
static int rnd_range(int lo, int hi) { return lo + (int)(rnd() % (uint32_t)(hi - lo + 1)); }

// ---- Drawing primitives -----------------------------------------------------------
// Fills panel pixels [x0, x1) x [y0, y1), clipped to the strip and the panel.
static void pfill(int x0, int y0, int x1, int y1, uint16_t c) {
    if (x0 < 0) x0 = 0;
    if (x1 > GAME_W) x1 = GAME_W;
    if (y0 < strip_y0) y0 = strip_y0;
    if (y1 > strip_y1) y1 = strip_y1;
    for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++) strip[(y - strip_y0) * GAME_W + x] = c;
}

// A design pixel is drawn as the block of panel pixels it covers, so no gaps appear.
static void dot(int x, int y, uint16_t c) { pfill(SX(x), SY(y), SX(x + 1), SY(y + 1), c); }

static void drect(int x, int y, int w, int h, uint16_t c) { pfill(SX(x), SY(y), SX(x + w), SY(y + h), c); }

// True if design row y has any panel row in this strip.
static bool row_in_strip(int y) { return SY(y + 1) > strip_y0 && SY(y) < strip_y1; }

// Text in the 5x7 font at panel position (x, y), `scale` times bigger, on a black box.
static void text_bg(int x, int y, const char *s, uint16_t c, int scale) {
    int w = (int)strlen(s) * 6 * scale;
    pfill(x - 2, y - 2, x + w + 2, y + 7 * scale + 2, COLOR_BLACK);
    for (; *s; s++, x += 6 * scale) {
        const uint8_t *cols = font5x7_glyph(*s);
        for (int gx = 0; gx < 5; gx++)
            for (int gy = 0; gy < 7; gy++)
                if ((cols[gx] >> gy) & 1)
                    pfill(x + gx * scale, y + gy * scale, x + (gx + 1) * scale, y + (gy + 1) * scale, c);
    }
}

static int text_width(const char *s, int scale) {
    int n = (int)strlen(s);
    return n ? n * 6 * scale - scale : 0;
}

// Copies the part of a 320 x 240 picture that falls in this strip. Outside the picture, black.
static void draw_picture(const uint16_t *img) {
    for (int py = strip_y0; py < strip_y1; py++) {
        int dy = py * DH / GAME_H;
        uint16_t *row = strip + (py - strip_y0) * GAME_W;
        for (int px = 0; px < GAME_W; px++) {
            int dx = (px - OX) * DH / GAME_H;
            row[px] = (px >= OX && px < OX + K(DW)) ? img[dy * DW + dx] : COLOR_BLACK;
        }
    }
}

// Draws a sprite whose transparent pixels are SPRITE_KEY, with its top-left at design (x0, y0).
static void draw_sprite(const uint16_t *spr, int w, int h, int x0, int y0) {
    for (int j = 0; j < h; j++) {
        if (!row_in_strip(y0 + j)) continue;
        for (int i = 0; i < w; i++) {
            uint16_t c = spr[j * w + i];
            if (c != SPRITE_KEY) dot(x0 + i, y0 + j, c);
        }
    }
}

// ---- Objects ----------------------------------------------------------------------
static obj_t *spawn(int kind, int x, int y, int vx, int vy, int r, int life) {
    for (int i = 0; i < MAX_OBJS; i++) {
        obj_t *o = &objs[i];
        if (o->active) continue;
        *o = (obj_t){.active = true, .kind = kind, .x = x << FP, .y = y << FP, .vx = vx, .vy = vy,
                     .r = r, .r0 = r, .life = 0, .life0 = life};
        return o;
    }
    return NULL;
}

// Launches a ball from the muzzle with the given velocity (Q8).
static void launch(int x, int y, int vx, int vy) {
    if (balls_left <= 0) return;
    spawn(OBJ_FLASH, x, y, 0, 0, 9, 7);
    obj_t *ball = spawn(OBJ_BALL, x, y, vx, vy, BALL_R, 0);
    if (!ball) return;
    ball->g = GRAVITY;
    balls_left--;
}

static void update_obj(obj_t *o) {
    o->x += o->vx;
    o->y += o->vy;
    bool dead = false;
    if (o->kind == OBJ_BALL) {
        o->vy += o->g;
        if ((o->y >> FP) >= GROUND_Y) {
            spawn(OBJ_DUST, o->x >> FP, GROUND_Y - 2, 0, -ONE / 8, 7, 11);
            dead = true;
        }
        if ((o->x >> FP) > DW + o->r || (o->x >> FP) < -o->r || (o->y >> FP) < -o->r) dead = true;
    } else {
        o->r = o->r0 * (o->life0 - ++o->life) / o->life0;
        if (o->life >= o->life0) dead = true;
    }
    if (dead) o->active = false;
}

// Colour of object `o` at offset (dx, dy) from its centre, or false if not covered.
static bool obj_pixel(const obj_t *o, int dx, int dy, uint16_t *c) {
    int d2 = dx * dx + dy * dy, r2 = o->r * o->r;
    if (d2 > r2) return false;
    switch (o->kind) {
    case OBJ_FLASH:
        *c = d2 * 3 < r2 ? COLOR_WHITE : (d2 * 3 < 2 * r2 ? COLOR_YELLOW : COLOR_ORANGE);
        return true;
    case OBJ_PORK:
        *c = RGB565(255, 150, 180);
        return true;
    default:
        *c = RGB565(120, 100, 70);
        return true;
    }
}

static void draw_objs(void) {
    for (int i = 0; i < MAX_OBJS; i++) {
        const obj_t *o = &objs[i];
        if (!o->active) continue;
        if (o->kind == OBJ_BALL) { // the cannonball is the fireball, its head at the ball
            fireball_draw(strip, strip_y0, strip_y1 - strip_y0, SX(o->x >> FP), SY(o->y >> FP), (float)GAME_H / DH);
            continue;
        }
        int cx = o->x >> FP, cy = o->y >> FP, r = o->r;
        for (int y = cy - r; y <= cy + r; y++) {
            if (!row_in_strip(y)) continue;
            for (int x = cx - r; x <= cx + r; x++) {
                uint16_t c;
                if (obj_pixel(o, x - cx, y - cy, &c)) dot(x, y, c);
            }
        }
    }
}

// ---- Pig --------------------------------------------------------------------------
// The war-pig: a glowing-eyed pig with armoured wings, built once from code (the original art).
static void build_pig(void) {
    const uint16_t pink = RGB565(235, 80, 100), dark = RGB565(150, 35, 45),
                   mouth = RGB565(20, 5, 6), wing = RGB565(165, 165, 175),
                   wing_shade = RGB565(100, 100, 115), outline = RGB565(15, 4, 6),
                   eye = RGB565(255, 25, 10), glow = RGB565(255, 170, 60);
    for (int f = 0; f < 2; f++) {
        uint16_t (*px)[PIG_W] = pig_px[f];
        for (int y = 0; y < PIG_H; y++) {
            for (int x = 0; x < PIG_W; x++) {
                uint16_t c = 0;
                int bx = x - 19, by = y - 13, hx = x - 8, hy = y - 13, sx = x - 2, sy = y - 14;
                if (bx * bx * 49 + by * by * 121 <= 121 * 49) c = pink;           // body
                if (hx * hx + hy * hy <= 49) c = pink;                            // head
                if (sx * sx * 9 + sy * sy * 9 <= 81) c = mouth;                   // open, snarling mouth
                if (y >= 3 && y <= 7 && x >= 5 + (y - 3) / 2 && x <= 9 - (y - 3) / 2) c = dark; // horn-like ear
                if (y >= 19 && ((x >= 12 && x <= 14) || (x >= 24 && x <= 26))) c = dark;        // legs
                if (((x == 30 || x == 31) && y >= 9 && y <= 12) || (x == 29 && y == 9) ||
                    (x == 30 && y == 8) || (x == 31 && y == 8))
                    c = dark; // curly tail
                if (f == 0) { // wing up: tall triangle, shaded lower half
                    int hw = y * 7 / 10;
                    if (y <= 10 && x >= 19 - hw && x <= 19 + hw) c = y < 5 ? wing : wing_shade;
                } else if (y >= 6 && y <= 10 && x >= 13 && x <= 27) { // wing down: flat
                    c = y < 8 ? wing : wing_shade;
                }
                px[y][x] = c;
            }
        }
        px[12][1] = COLOR_WHITE; px[12][3] = COLOR_WHITE; // bared fangs
        px[11][6] = eye; px[11][7] = eye; px[12][6] = eye; px[12][7] = eye; // glowing eyes
        px[11][6] = glow;
        // Outline pass: transparent pixels next to the sprite become dark.
        static uint16_t out[PIG_H][PIG_W];
        for (int y = 0; y < PIG_H; y++) {
            for (int x = 0; x < PIG_W; x++) {
                out[y][x] = px[y][x];
                if (px[y][x]) continue;
                if ((x > 0 && px[y][x - 1]) || (x < PIG_W - 1 && px[y][x + 1]) ||
                    (y > 0 && px[y - 1][x]) || (y < PIG_H - 1 && px[y + 1][x]))
                    out[y][x] = outline;
            }
        }
        for (int y = 0; y < PIG_H; y++)
            for (int x = 0; x < PIG_W; x++) px[y][x] = out[y][x];
    }
}

static void pig_launch(void) {
    pig.active = true;
    pig.fx = DW << FP;
    pig.vx = rnd_range(PIG_VX_MIN, PIG_VX_MAX);
    pig.base_y = rnd_range(PIG_Y_MIN + 2, PIG_Y_MAX);
    pig.age = 0;
    pig.x = pig.fx >> FP;
    pig.y = pig.base_y;
}

static void pig_move(void) {
    if (!pig.active) {
        if ((int32_t)(tick - pig.respawn_at) >= 0) pig_launch();
        return;
    }
    pig.fx -= pig.vx;
    pig.age++;
    pig.x = pig.fx >> FP;
    pig.y = pig.base_y + ((fx_sin(pig.age * 15) * 2 + HALF_TRIG) >> TRIG_SHIFT);
    if (pig.x < -PIG_W) {
        pig.active = false;
        pig.respawn_at = tick + (uint32_t)rnd_range(PIG_RESPAWN_MIN, PIG_RESPAWN_MAX);
    }
}

// A ball touching the pig scores a hit: the pig bursts into pork and comes back later.
static void check_hits(void) {
    if (!pig.active) return;
    for (int i = 0; i < MAX_OBJS; i++) {
        obj_t *b = &objs[i];
        if (!b->active || b->kind != OBJ_BALL) continue;
        int bx = b->x >> FP, by = b->y >> FP, m = b->r - 1;
        if (bx < pig.x - m || bx > pig.x + PIG_W + m || by < pig.y - m || by > pig.y + PIG_H + m) continue;
        int cx = pig.x + PIG_W / 2, cy = pig.y + PIG_H / 2;
        b->active = false;
        pig.active = false;
        pig.respawn_at = tick + PIG_HIT_RESPAWN;
        hits++;
        spawn(OBJ_FLASH, cx, cy, 0, 0, 12, 8);
        for (int k = 0; k < 5; k++)
            spawn(OBJ_PORK, cx, cy, rnd_range(-ONE * 4 / 3, ONE * 4 / 3), rnd_range(-ONE * 4 / 3, ONE * 4 / 3), 4, 13);
        return;
    }
}

static void draw_pig(void) {
    if (!pig.active) return;
    const uint16_t(*spr)[PIG_W] = pig_px[(pig.age / 3) & 1];
    for (int j = 0; j < PIG_H; j++) {
        if (!row_in_strip(pig.y + j)) continue;
        for (int i = 0; i < PIG_W; i++)
            if (spr[j][i]) dot(pig.x + i, pig.y + j, spr[j][i]);
    }
}

// ---- Turtle -----------------------------------------------------------------------
static int power_for(int c) { return POWER_MIN + (POWER_MAX - POWER_MIN) * c / CHARGE_TICKS; }

static void pivot(int *px, int *py) {
    *px = PIVOT_X + walk;
    *py = PIVOT_Y + step_y;
}

static void muzzle(int *mx, int *my) {
    int px, py;
    pivot(&px, &py);
    *mx = px + ((BARREL_LEN * fx_cos(angle) + HALF_TRIG) >> TRIG_SHIFT);
    *my = py - ((BARREL_LEN * fx_sin(angle) + HALF_TRIG) >> TRIG_SHIFT);
}

static void velocity(int power, int *vx, int *vy) {
    *vx = (power * fx_cos(angle)) >> TRIG_SHIFT;
    *vy = -((power * fx_sin(angle)) >> TRIG_SHIFT);
}

// The barrel sprite is drawn horizontally; for each design pixel, find the sprite pixel that
// lands on it after the turn and the recoil.
static void draw_barrel(void) {
    int px, py;
    pivot(&px, &py);
    int c = fx_cos(angle), s = fx_sin(angle);
    const int reach = BARREL_U0 + BARREL_W + BARREL_VH + 2 + BARREL_LEN; // generous bound
    for (int y = py - reach; y <= py + reach; y++) {
        if (!row_in_strip(y)) continue;
        int dy = y - py;
        for (int x = px - reach; x <= px + reach; x++) {
            int dx = x - px;
            int u = (dx * c - dy * s + HALF_TRIG) >> TRIG_SHIFT;
            int v = (dx * s + dy * c + HALF_TRIG) >> TRIG_SHIFT;
            int i = u + recoil - BARREL_U0, j = v + BARREL_VH;
            if (i < 0 || i >= BARREL_W || j < 0 || j >= BARREL_H) continue;
            uint16_t col = turtle_barrel[j][i];
            if (col != SPRITE_KEY) dot(x, y, col);
        }
    }
}

// The power meter, shown while MID is held. Green, then yellow, then red as it fills.
static void draw_meter(void) {
    if (!charging) return;
    int x = METER_DX + walk, fill = (METER_W - 4) * charge / CHARGE_TICKS;
    uint16_t col = charge * 100 < 50 * CHARGE_TICKS   ? RGB565(60, 220, 60)
                   : charge * 100 < 85 * CHARGE_TICKS ? RGB565(255, 220, 0)
                                                      : RGB565(255, 60, 40);
    drect(x, METER_Y, METER_W, METER_H, RGB565(230, 230, 230));
    drect(x + 1, METER_Y + 1, METER_W - 2, METER_H - 2, RGB565(20, 20, 30));
    drect(x + 2, METER_Y + 2, fill, METER_H - 4, col);
}

// Dots of the arc a ball would fly with `power`, using the ball's own maths.
static int guide_x[GUIDE_POINTS], guide_y[GUIDE_POINTS];
static void predict(int power) {
    int x, y, vx, vy;
    muzzle(&x, &y);
    velocity(power, &vx, &vy);
    x <<= FP;
    y <<= FP;
    int n = 0;
    for (int t = 1; n < GUIDE_POINTS; t++) {
        x += vx;
        y += vy;
        vy += GRAVITY;
        if (t % GUIDE_STEP == 0) {
            guide_x[n] = x >> FP;
            guide_y[n] = y >> FP;
            n++;
        }
    }
}

static void draw_guide(void) {
    for (int i = 0; i < GUIDE_POINTS; i++) drect(guide_x[i], guide_y[i], 2, 2, RGB565(220, 230, 255));
}

// The turtle: walk, aim, charge, fire. Returns true when a ball leaves the barrel.
static bool turtle_step(uint8_t held, uint8_t pressed, uint8_t released) {
    if (held & JOY_UP) angle += AIM_STEP;
    if (held & JOY_DOWN) angle -= AIM_STEP;
    angle = clampi(angle, ANGLE_MIN, ANGLE_MAX);

    int dir = ((held & JOY_RIGHT) ? 1 : 0) - ((held & JOY_LEFT) ? 1 : 0);
    if (dir) {
        if (++walk_ticks % WALK_PERIOD == 0) walk = clampi(walk + dir, 0, WALK_MAX);
        step_y = (walk_ticks / WOBBLE_TICKS) & 1;
    } else {
        walk_ticks = 0;
        step_y = 0;
    }

    bool fired = false;
    bool can_fire = balls_left > 0;
    if (can_fire && (pressed & JOY_MID)) {
        charging = true;
        charge = 0;
    }
    if (charging && (held & JOY_MID) && charge < CHARGE_TICKS) charge++;
    if (charging && ((released & JOY_MID) || !(held & JOY_MID))) {
        charging = false;
        int power = last_power = power_for(charge);
        int mx, my, vx, vy;
        muzzle(&mx, &my);
        velocity(power, &vx, &vy);
        launch(mx, my, vx, vy);
        recoil = RECOIL_PX;
        fired = true;
        charge = 0;
    } else if (recoil > 0) {
        recoil--;
    }
    if (!can_fire) charging = false;
    return fired;
}

// ---- Game flow --------------------------------------------------------------------
// Puts the turtle, the balls and the pig back to the start of a game.
static void start_game(void) {
    for (int i = 0; i < MAX_OBJS; i++) objs[i].active = false;
    balls_left = START_BALLS;
    hits = 0;
    pig.active = false;
    pig.respawn_at = tick;
    walk = walk_ticks = step_y = 0;
    angle = ANGLE_START;
    recoil = 0;
    charging = false;
    charge = 0;
    paused = 0;
    scene = SC_PLAY;
    scene_t = 0;
    if (guide_on) predict(last_power);
}

void game_init(void) {
    static bool built;
    if (!built) {
        build_pig();
        fireball_init();
        built = true;
    }
    tick = 0;
    scene = SC_TITLE;
    scene_t = 0;
    panel = 0;
    guide_on = true; // the aim guide only shows in the first game
    start_game();
    scene = SC_TITLE;
}

static void play_tick(uint8_t held, uint8_t pressed, uint8_t released) {
    turtle_step(held, pressed, released); // launches the ball itself
    fireball_tick();
    if (guide_on) predict(charging ? power_for(charge) : last_power);
    for (int i = 0; i < MAX_OBJS; i++)
        if (objs[i].active) update_obj(&objs[i]);
    pig_move();
    check_hits();
    bool ball_up = false;
    for (int i = 0; i < MAX_OBJS; i++) ball_up |= objs[i].active && objs[i].kind == OBJ_BALL;
    fireball_want(ball_up);
}

void game_update(uint8_t held, uint8_t pressed) {
    static uint8_t last_held;
    uint8_t released = last_held & ~held;
    last_held = held;
    tick++;

    if (pressed & JOY_RESET) {
        if (scene == SC_PLAY) {
            guide_on = false; // only the first game has the aim guide
            start_game();
        }
        return;
    }

    bool skip = (pressed & (JOY_SET | JOY_MID)) != 0;
    switch (scene) {
    case SC_TITLE:
        scene_t++;
        if (skip || scene_t >= TITLE_TICKS) {
            scene = SC_STORY;
            panel = 0;
            scene_t = 0;
        }
        break;
    case SC_STORY:
        scene_t++;
        if (skip || scene_t >= PANEL_TICKS) {
            scene_t = 0;
            if (++panel >= PANELS) start_game();
        }
        break;
    case SC_PLAY:
        if (pressed & JOY_SET) paused = !paused;
        if (paused) break;
        play_tick(held, pressed, released);
        break;
    }
}

// ---- Drawing the frame ------------------------------------------------------------
static void draw_hud(void) {
    char balls[24], hit[24];
    snprintf(balls, sizeof balls, "BALLS %3d", balls_left);
    snprintf(hit, sizeof hit, "HITS %3d", hits);
    int y = (SY(HUD_H) - 7 * TEXT_S) / 2;
    text_bg(OX + K(4), y, balls, balls_left ? COLOR_YELLOW : COLOR_RED, TEXT_S);
    text_bg(OX + K(DW - 4) - text_width(hit, TEXT_S), y, hit, COLOR_GREEN, TEXT_S);
    if (!balls_left) {
        const char *msg = "  OUT OF BALLS - PRESS RESET  ";
        text_bg((GAME_W - text_width(msg, 1)) / 2, SY(20), msg, COLOR_GREY, 1);
    }
}

static void draw_play(void) {
    // Same order as the original: turtle, pig, balls, then the meter, the guide and the HUD on top.
    draw_picture(meadow_image);
    draw_sprite(&turtle_body[0][0], TURTLE_W, TURTLE_H, TURTLE_X0 + walk, TURTLE_Y0 + step_y);
    draw_barrel();
    draw_pig();
    draw_objs();
    draw_meter();
    if (guide_on && balls_left > 0) draw_guide();
    draw_hud();
    if (paused) text_bg((GAME_W - text_width("PAUSED", 3)) / 2, GAME_H / 2 - 10, "PAUSED", COLOR_WHITE, 3);
}

static const uint16_t *const panels[PANELS] = {
    story_top_left, story_top_right, story_bottom_left, story_bottom_right,
};

void game_draw(uint16_t *buf, int y0, int rows) {
    strip = buf;
    strip_y0 = y0;
    strip_y1 = y0 + rows;
    switch (scene) {
    case SC_TITLE: draw_picture(title_image); break;
    case SC_STORY: draw_picture(panels[panel]); break;
    default: draw_play(); break;
    }
}
