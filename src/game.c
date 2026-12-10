// Turtle Smash: an armoured turtle walks the meadow and fires cannonballs at war-pigs
// flying overhead. Each game has 100 balls; every pig hit scores. Ported from the
// turtle-smash game, drawn with the Tinker Pad renderer and font.
//
// The game is laid out on a 320 x 240 grid and scaled to the panel with one whole
// factor, so the same code fills the 2.2" (1:1) and the 3.5" (4:3) with square pixels.
//
// Buttons: LEFT/RIGHT walk, UP/DOWN aim, hold MID to charge and let go to fire.
// SET starts the game and pauses it. RESET starts a new game.

#include "game.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "font5x7.h"

// ---- Layout -----------------------------------------------------------------------
#define DW          320 // design width and height
#define DH          240
#define K(v)        ((v) * GAME_H / DH)     // design length -> panel pixels
#define OX          ((GAME_W - K(DW)) / 2)  // centre the design on a wider panel
#define SX(x)       (OX + K(x))
#define SY(y)       K(y)
#define TEXT_S      (GAME_H >= 300 ? 3 : 2) // HUD and story text, panel pixels per font pixel
#define TITLE_S     (GAME_H >= 300 ? 5 : 3)
#define GROUND_Y    206                     // the grass line, design rows
#define HUD_H       30                      // scoreboard strip at the top, design rows

#define START_BALLS 100
#define MAX_OBJS    32
#define GRAVITY     36 // added to a ball's vy every tick, Q8 (0.14 px/tick^2)
#define FP          8  // Q8 fixed point: ONE = 1 design pixel
#define ONE         (1 << FP)

#define ANGLE_MIN    10 // degrees above horizontal
#define ANGLE_MAX    65
#define ANGLE_START  25
#define POWER_MIN    (3 * ONE) // Q8 pixels per tick
#define POWER_MAX    (8 * ONE)
#define CHARGE_TICKS 40        // holding MID this long gives full power
#define RECOIL_PX    5         // barrel kick on firing, recovers 1 px per tick
#define BARREL_LEN   22
#define GUIDE_POINTS 8
#define GUIDE_STEP   3         // ticks of flight between guide dots

#define WALK_MAX     120 // turtle walks this far to the right of its start, design px
#define WALK_PERIOD  2   // ticks per pixel walked
#define WOBBLE_TICKS 6   // ticks per leg-wobble frame
#define TURTLE_X     30  // starting x of the turtle's centre

#define PIG_W        28
#define PIG_H        18
#define PIG_Y_MIN    (HUD_H + 6)
#define PIG_Y_MAX    120
#define PIG_VX_MIN   ONE // design px per tick, Q8
#define PIG_VX_MAX   (2 * ONE)
#define PIG_RESPAWN_MIN 15 // ticks before a pig that flew off comes back
#define PIG_RESPAWN_MAX 45
#define PIG_HIT_RESPAWN 45 // ticks after a hit

enum { SC_TITLE, SC_STORY, SC_PLAY };
enum { BALL, FLASH, DUST, PORK };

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

static obj_t objs[MAX_OBJS];
static int scene, paused;
static uint32_t tick;
static uint32_t title_t;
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

// Filled circle. `top_only` keeps the upper half (the turtle's shell sits on the grass).
static void dcircle(int cx, int cy, int r, uint16_t c, bool top_only) {
    if (r <= 0) return;
    for (int y = cy - r; y <= cy + r; y++) {
        if (top_only && y > cy) break;
        if (SY(y + 1) <= strip_y0 || SY(y) >= strip_y1) continue; // row not in this strip
        for (int x = cx - r; x <= cx + r; x++) {
            int dx = x - cx, dy = y - cy;
            if (dx * dx + dy * dy <= r * r) dot(x, y, c);
        }
    }
}

// Filled triangle, design coordinates.
static void dtri(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t c) {
    int minx = x0 < x1 ? (x0 < x2 ? x0 : x2) : (x1 < x2 ? x1 : x2);
    int maxx = x0 > x1 ? (x0 > x2 ? x0 : x2) : (x1 > x2 ? x1 : x2);
    int miny = y0 < y1 ? (y0 < y2 ? y0 : y2) : (y1 < y2 ? y1 : y2);
    int maxy = y0 > y1 ? (y0 > y2 ? y0 : y2) : (y1 > y2 ? y1 : y2);
    for (int y = miny; y <= maxy; y++) {
        if (SY(y + 1) <= strip_y0 || SY(y) >= strip_y1) continue;
        for (int x = minx; x <= maxx; x++) {
            // Edge tests at the pixel centre, in doubled coordinates.
            int px = 2 * x + 1, py = 2 * y + 1;
            int e0 = (2 * x1 - 2 * x0) * (py - 2 * y0) - (2 * y1 - 2 * y0) * (px - 2 * x0);
            int e1 = (2 * x2 - 2 * x1) * (py - 2 * y1) - (2 * y2 - 2 * y1) * (px - 2 * x1);
            int e2 = (2 * x0 - 2 * x2) * (py - 2 * y2) - (2 * y0 - 2 * y2) * (px - 2 * x2);
            bool neg = e0 < 0 || e1 < 0 || e2 < 0, pos = e0 > 0 || e1 > 0 || e2 > 0;
            if (!(neg && pos)) dot(x, y, c);
        }
    }
}

// Text in the 5x7 font at panel position (x, y), `scale` times bigger.
static void text(int x, int y, const char *s, uint16_t c, int scale) {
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

static void text_centred(int y, const char *s, uint16_t c, int scale) {
    text((GAME_W - text_width(s, scale)) / 2, y, s, c, scale);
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
    spawn(FLASH, x, y, 0, 0, 9, 7);
    obj_t *ball = spawn(BALL, x, y, vx, vy, 3, 0);
    if (!ball) return;
    ball->g = GRAVITY;
    balls_left--;
}

static void update_obj(obj_t *o) {
    o->x += o->vx;
    o->y += o->vy;
    bool dead = false;
    if (o->kind == BALL) {
        o->vy += o->g;
        if ((o->y >> FP) >= GROUND_Y) {
            spawn(DUST, o->x >> FP, GROUND_Y - 2, 0, -ONE / 8, 4, 11);
            dead = true;
        }
        if ((o->x >> FP) > DW + o->r || (o->x >> FP) < -o->r || (o->y >> FP) < -o->r) dead = true;
    } else {
        o->r = o->r0 * (o->life0 - ++o->life) / o->life0;
        if (o->life >= o->life0) dead = true;
    }
    if (dead) o->active = false;
}

// ---- Pig --------------------------------------------------------------------------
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
    pig.y = pig.base_y + ((fx_sin(pig.age * 15) * 2 + (1 << (TRIG_SHIFT - 1))) >> TRIG_SHIFT);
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
        if (!b->active || b->kind != BALL) continue;
        int bx = b->x >> FP, by = b->y >> FP, m = b->r;
        if (bx < pig.x - m || bx > pig.x + PIG_W + m || by < pig.y - m || by > pig.y + PIG_H + m) continue;
        int cx = pig.x + PIG_W / 2, cy = pig.y + PIG_H / 2;
        b->active = false;
        pig.active = false;
        pig.respawn_at = tick + PIG_HIT_RESPAWN;
        hits++;
        spawn(FLASH, cx, cy, 0, 0, 12, 8);
        for (int k = 0; k < 5; k++)
            spawn(PORK, cx, cy, rnd_range(-ONE * 4 / 3, ONE * 4 / 3), rnd_range(-ONE * 4 / 3, ONE * 4 / 3), 2, 13);
        return;
    }
}

static void draw_pig(void) {
    if (!pig.active) return;
    const int x = pig.x, y = pig.y;
    const uint16_t pink = RGB565(235, 80, 100), dark = RGB565(150, 35, 45), red = RGB565(255, 25, 10),
                   wing = RGB565(190, 190, 200), wing_shade = RGB565(120, 120, 135);
    // Wings: up on one beat, down on the next.
    if ((pig.age / 3) & 1) {
        dtri(x + 10, y + 5, x + 22, y + 5, x + 16, y - 4, wing);
    } else {
        dtri(x + 10, y + 7, x + 24, y + 7, x + 17, y + 10, wing_shade);
        dtri(x + 10, y + 4, x + 24, y + 4, x + 17, y + 9, wing);
    }
    dcircle(x + 14, y + 10, 8, pink, false); // body
    dcircle(x + 5, y + 9, 6, pink, false);   // head, facing left
    dtri(x + 4, y + 4, x + 7, y + 4, x + 5, y - 1, dark); // horn
    drect(x + 10, y + 16, 2, 3, dark);       // legs
    drect(x + 18, y + 16, 2, 3, dark);
    dot(x + 2, y + 8, red);                  // glowing eyes
    dot(x + 3, y + 8, red);
    dot(x + 1, y + 11, COLOR_WHITE);         // fangs
}

// ---- Turtle -----------------------------------------------------------------------
static int power_for(int c) { return POWER_MIN + (POWER_MAX - POWER_MIN) * c / CHARGE_TICKS; }

static int turtle_cx(void) { return TURTLE_X + walk; }

static void pivot(int *px, int *py) {
    *px = turtle_cx() + 2;
    *py = GROUND_Y - 18;
}

static void muzzle(int *mx, int *my) {
    int px, py;
    pivot(&px, &py);
    *mx = px + ((BARREL_LEN * fx_cos(angle) + (1 << (TRIG_SHIFT - 1))) >> TRIG_SHIFT);
    *my = py - ((BARREL_LEN * fx_sin(angle) + (1 << (TRIG_SHIFT - 1))) >> TRIG_SHIFT);
}

static void velocity(int power, int *vx, int *vy) {
    *vx = (power * fx_cos(angle)) >> TRIG_SHIFT;
    *vy = -((power * fx_sin(angle)) >> TRIG_SHIFT);
}

static void draw_turtle(void) {
    const int cx = turtle_cx();
    const uint16_t shell = RGB565(30, 100, 50), shell_hi = RGB565(90, 160, 90), head = RGB565(120, 170, 80),
                   leg = RGB565(70, 120, 60), barrel = RGB565(60, 60, 70), barrel_hi = RGB565(120, 120, 135);
    // Legs, alternating while walking.
    drect(cx - 9, GROUND_Y - 4 + step_y, 5, 4, leg);
    drect(cx + 4, GROUND_Y - 4 - step_y, 5, 4, leg);
    // Shell with three lighter plates.
    dcircle(cx, GROUND_Y - 4, 14, shell, true);
    dcircle(cx - 5, GROUND_Y - 12, 3, shell_hi, false);
    dcircle(cx + 3, GROUND_Y - 14, 3, shell_hi, false);
    dcircle(cx - 1, GROUND_Y - 7, 2, shell_hi, false);
    // Head, facing the aim side.
    dcircle(cx + 15, GROUND_Y - 10, 5, head, false);
    dot(cx + 17, GROUND_Y - 11, COLOR_WHITE);
    dot(cx + 18, GROUND_Y - 11, COLOR_BLACK);
    // Barrel: pivots on the shell and kicks back by the recoil.
    int px, py;
    pivot(&px, &py);
    int c = fx_cos(angle), s = fx_sin(angle);
    int len = BARREL_LEN - recoil;
    for (int t = 4; t <= len; t++) {
        int bx = px + ((t * c + (1 << (TRIG_SHIFT - 1))) >> TRIG_SHIFT);
        int by = py - ((t * s + (1 << (TRIG_SHIFT - 1))) >> TRIG_SHIFT);
        dcircle(bx, by, 2, barrel, false);
    }
    int mx, my;
    muzzle(&mx, &my);
    dcircle(mx, my, 1, barrel_hi, false);
    // Power meter, while charging.
    if (charging) {
        int mxl = cx - 16, myt = GROUND_Y - 34;
        drect(mxl - 1, myt - 1, 34, 6, COLOR_BLACK);
        drect(mxl, myt, 32, 4, RGB565(60, 60, 60));
        drect(mxl, myt, 32 * charge / CHARGE_TICKS, 4, charge >= CHARGE_TICKS ? COLOR_RED : COLOR_YELLOW);
    }
}

// Dots of the arc a ball would fly with `power`, using the ball's own maths.
static void draw_guide(int power) {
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
            dot(x >> FP, y >> FP, COLOR_WHITE);
            n++;
        }
    }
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
}

void game_init(void) {
    tick = 0;
    title_t = 0;
    guide_on = true; // the aim guide only shows in the first game
    scene = SC_TITLE;
    start_game();
    scene = SC_TITLE;
}

// The turtle: walk, aim, charge, fire. Returns true when a ball leaves the barrel.
static bool turtle_step(uint8_t held, uint8_t pressed, uint8_t released) {
    if (held & JOY_UP) angle++;
    if (held & JOY_DOWN) angle--;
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

static void play_tick(uint8_t held, uint8_t pressed, uint8_t released) {
    turtle_step(held, pressed, released);
    for (int i = 0; i < MAX_OBJS; i++)
        if (objs[i].active) update_obj(&objs[i]);
    pig_move();
    check_hits();
}

void game_update(uint8_t held, uint8_t pressed) {
    static uint8_t last_held;
    uint8_t released = last_held & ~held;
    last_held = held;

    if (pressed & JOY_RESET) {
        if (scene == SC_PLAY) {
            guide_on = false; // only the first game has the aim guide
            start_game();
        }
        return;
    }
    switch (scene) {
    case SC_TITLE:
        title_t++;
        if (pressed & (JOY_SET | JOY_MID)) scene = SC_STORY;
        break;
    case SC_STORY:
        if (pressed & (JOY_SET | JOY_MID)) start_game();
        break;
    case SC_PLAY:
        tick++;
        if (pressed & JOY_SET) paused = !paused;
        if (paused) break;
        play_tick(held, pressed, released);
        break;
    }
}

// ---- Drawing the frame ------------------------------------------------------------
static const uint16_t SKY = RGB565(12, 16, 44);
static const uint16_t GRASS_A = RGB565(40, 120, 50), GRASS_B = RGB565(32, 100, 42);
static const uint16_t HUD_BG = RGB565(0, 0, 0);

// Fixed stars, design coordinates.
static const int16_t stars[][2] = {
    {12, 40}, {48, 70}, {90, 36}, {140, 60}, {190, 44}, {230, 80}, {270, 52}, {306, 34},
    {70, 96}, {160, 110}, {250, 120}, {300, 100}, {24, 140}, {200, 150},
};

// The night sky, stars and grass. The scoreboard strip is drawn only on the play screen.
static void draw_background(bool play) {
    pfill(0, strip_y0, GAME_W, strip_y1, SKY);
    for (unsigned i = 0; i < sizeof stars / sizeof stars[0]; i++) dot(stars[i][0], stars[i][1], RGB565(150, 150, 190));
    for (int y = GROUND_Y; y < DH; y++) // grass in bands of 4 rows
        pfill(0, SY(y), GAME_W, SY(y + 1), ((y - GROUND_Y) / 4) & 1 ? GRASS_A : GRASS_B);
    if (play) pfill(0, 0, GAME_W, SY(HUD_H), HUD_BG);
}

static void draw_hud(void) {
    char balls[24], hit[24];
    snprintf(balls, sizeof balls, "BALLS %3d", balls_left);
    snprintf(hit, sizeof hit, "HITS %3d", hits);
    int y = (SY(HUD_H) - 7 * TEXT_S) / 2;
    text(OX + 4, y, balls, balls_left ? COLOR_YELLOW : COLOR_RED, TEXT_S);
    text(GAME_W - text_width(hit, TEXT_S) - OX - 4, y, hit, COLOR_GREEN, TEXT_S);
    if (!balls_left) text_centred(SY(HUD_H) + 4, "OUT OF BALLS - PRESS RESET", COLOR_GREY, TEXT_S > 2 ? 2 : 1);
}

static void draw_obj(const obj_t *o) {
    int cx = o->x >> FP, cy = o->y >> FP;
    switch (o->kind) {
    case BALL:
        dcircle(cx, cy, o->r, RGB565(140, 140, 155), false);
        dot(cx - 1, cy - 1, COLOR_WHITE);
        break;
    case FLASH:
        dcircle(cx, cy, o->r, COLOR_ORANGE, false);
        dcircle(cx, cy, o->r * 2 / 3, COLOR_YELLOW, false);
        dcircle(cx, cy, o->r / 3, COLOR_WHITE, false);
        break;
    case PORK:
        drect(cx, cy, 2, 2, RGB565(255, 150, 180));
        break;
    default:
        dcircle(cx, cy, o->r, RGB565(120, 100, 70), false);
        break;
    }
}

static void draw_play(void) {
    draw_background(true);
    if (guide_on && balls_left > 0) draw_guide(charging ? power_for(charge) : last_power);
    draw_pig();
    for (int i = 0; i < MAX_OBJS; i++)
        if (objs[i].active) draw_obj(&objs[i]);
    draw_turtle();
    draw_hud();
    if (paused) text_centred(GAME_H / 2 - 8 * TITLE_S / 2, "PAUSED", COLOR_WHITE, TITLE_S - 1);
}

static void draw_title(void) {
    draw_background(false);
    text_centred(GAME_H / 5, "TURTLE", COLOR_GREEN, TITLE_S);
    text_centred(GAME_H / 5 + 9 * TITLE_S, "SMASH", COLOR_ORANGE, TITLE_S);
    if ((title_t / 15) & 1) text_centred(GAME_H * 3 / 4, "PRESS SET", COLOR_WHITE, TEXT_S);
}

static void draw_story(void) {
    static const char *const lines[] = {
        "THE WAR-PIGS ARE BACK.",
        "THEY FLY OVER THE MEADOW",
        "IN A MENACING LINE.",
        "ONE TURTLE, ONE CANNON.",
        "100 BALLS. SMASH THEM.",
        "",
        "PRESS SET TO START",
    };
    draw_background(false);
    int y = GAME_H / 8, step = 9 * TEXT_S;
    for (unsigned i = 0; i < sizeof lines / sizeof lines[0]; i++, y += step)
        text_centred(y, lines[i], i == 6 ? COLOR_WHITE : COLOR_YELLOW, TEXT_S);
}

void game_draw(uint16_t *buf, int y0, int rows) {
    strip = buf;
    strip_y0 = y0;
    strip_y1 = y0 + rows;
    switch (scene) {
    case SC_TITLE: draw_title(); break;
    case SC_STORY: draw_story(); break;
    default: draw_play(); break;
    }
}
