// Astrayuddha: Rama or Laxmana shoot arrows at the Rakshasa, then at Ravana.
//
// Controls
//   Title:    LEFT / RIGHT choose Rama or Laxmana, MID starts.
//   Playing:  joystick moves the aim cross, MID shoots an arrow toward it.
//             SET raises a shield around the hero. RST restarts from the title.
//   Shield:   lasts 2 seconds and blocks fireballs. It needs 8 seconds from
//             the moment it goes up before it can be raised again.
//   Out of arrows or hearts: MID tries the level again (points are kept).
//   Win:      MID goes back to the title.
//
// Goal: hit every Rakshasa in levels 1 to 3 (more and faster each time), then
// hit Ravana ten times, one head per hit.
// Points: each hit scores 100 plus a speed bonus (up to 60, for quick hits).
// Each cleared level adds an accuracy bonus of 5 points per percent of arrows
// that hit. An arrow that shoots down a fireball scores 25.
//
// Danger: the Rakshasa breathe fireballs at the hero. Each hit costs a heart
// (there are three). Shoot a fireball to stop it.
//
// Sky: levels 1 and 3 are at night (stars and a moon), level 2 and Ravana's
// level are in daytime (sun and clouds). All drawn in software.
//
// Art: src/art.c, made from the sprite sheet by tools/make_art.py.

#include "game.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "art.h"
#include "font5x7.h"
#include "projectiles.h"
#include "shield.h"

// ---- Layout ----------------------------------------------------------------

#define HUD_BAND    40                    // dark strip behind the HUD text
#define HUD_Y1      4
#define HUD_Y2      22
#define PLAY_TOP    44
#define PLAY_BOTTOM GAME_H

#define HERO_X 0
#define HERO_Y ((GAME_H - ART_H) / 2)     // heroes stand at the left, middle height
#define SHOT_X 110                        // where the arrow leaves the bow
#define SHOT_Y (HERO_Y + 96)              // the bow hand
#define HERO_CX 70                        // centre of the hero sprite
#define HERO_CY (HERO_Y + 70)
#define SHIELD_TICKS    60                // 2 seconds of shield
#define SHIELD_RECHARGE 240               // 8 seconds from raising to ready again
// The shield arc sits in front of the hero: its top-left corner, and the box it blocks in.
#define SHIELD_AT_X 56
#define SHIELD_AT_Y (HERO_CY - SHIELD_H / 2)
#define SHIELD_BLOCK_PAD 8
#define HERO_HIT_X0 20                    // the box a fireball must reach to hurt the hero
#define HERO_HIT_X1 120
#define HERO_HIT_Y0 (HERO_Y + 10)

#define RAK_MIN_X 140
#define RAK_MAX_X (GAME_W - 70)
#define RAK_MIN_Y PLAY_TOP
#define RAK_MAX_Y (GAME_H - 70)
#define RAK_SIZE  70                      // a 140 px sprite drawn at half size

#define RAVANA_X 316
#define RAVANA_MIN_Y PLAY_TOP
#define RAVANA_MAX_Y (GAME_H - ART_H)
#define RAVANA_HEADS 10

#define MAX_RAK   9
#define MAX_SHAFT 8
#define MAX_FIRE  12
#define SHAFT_SPEED 14                    // pixels per tick
#define ARROWS_BOSS 20
#define HEARTS_MAX  3
#define HURT_TICKS  30                    // invulnerable after a hit
#define BANNER_TICKS 90
#define N_STARS 48

// ---- Colours ---------------------------------------------------------------

#define COL_TEXT     RGB565(255, 255, 255)
#define COL_DIM      RGB565(150, 150, 170)
#define COL_GOLD     RGB565(255, 220, 40)
#define COL_RED      RGB565(230, 40, 40)
#define COL_HEAD_OFF RGB565(70, 30, 30)
#define COL_BLACK    RGB565(0, 0, 0)
#define COL_HUD_BAND RGB565(8, 10, 24)
#define COL_SHIELD   RGB565(120, 220, 255)
#define COL_SHIELD_RECHARGE RGB565(60, 80, 120)
#define COL_FIRE_OUT RGB565(255, 120, 20)
#define COL_FIRE_IN  RGB565(255, 230, 60)
#define COL_MOON     RGB565(240, 236, 210)
#define COL_CRATER   RGB565(200, 196, 170)
#define COL_STAR_ON  RGB565(255, 255, 235)
#define COL_STAR_OFF RGB565(90, 100, 140)
#define COL_SUN      RGB565(255, 214, 40)
#define COL_CLOUD    RGB565(255, 255, 255)
#define COL_CLOUD_SH RGB565(205, 222, 238)

// ---- Levels ----------------------------------------------------------------

typedef struct {
    int count;  // Rakshasa to hit
    int speed;  // pixels per tick
    int quiver; // arrows
} level_t;

static const level_t levels[3] = {
    {5, 1, 14},
    {7, 2, 16},
    {9, 3, 18},
};

// Sky colours, top to bottom: 8-bit RGB at the top and at the bottom of the screen.
typedef struct {
    uint8_t r0, g0, b0, r1, g1, b1;
} sky_t;

static const sky_t NIGHT = {4, 6, 24, 28, 36, 72};
static const sky_t DAY = {70, 140, 225, 175, 220, 245};

// ---- Game state ------------------------------------------------------------

typedef enum { ST_TITLE, ST_PLAY, ST_BANNER, ST_OUT, ST_WIN } state_t;

typedef struct {
    int x, y, dx, dy;
    int alive;
    int cool;   // ticks until the next fireball
    int puff;   // ticks left on the breath flash
} rakshasa_t;

// Positions and velocities are in 1/16 pixel, so arrows and fire move smoothly.
typedef struct {
    int x, y, vx, vy;
    int ux, uy;  // direction of flight, as a unit vector times 256
    int age;
    int on;
} shaft_t;

typedef struct {
    int x, y, vx, vy;
    int big;     // 1 for Ravana's fireball, 0 for a Rakshasa's
    int on;
} fire_t;

typedef struct {
    int16_t x, y;
    uint8_t big, phase;
} star_t;

typedef struct {
    int x, y;
} cloud_t;

static state_t state;
static int hero;             // 0 Rama, 1 Laxmana
static int level;            // 1 to 3 Rakshasa levels, 4 Ravana
static int shield_left;     // ticks of shield left
static int shield_recharge;  // ticks until the shield can be raised again
static int score;
static int shots_total, hits_total;
static int lvl_shots, lvl_hits;
static int quiver;
static int hero_hp;
static int hero_inv;         // ticks of invulnerability left
static int aim_x, aim_y;
static uint8_t buttons;      // held buttons, for drawing
static int banner_timer;
static int banner_bonus;
static int win_accuracy;
static int ticks;            // game ticks since power-up, for animation

static rakshasa_t raks[MAX_RAK];
static int n_raks;
static shaft_t shafts[MAX_SHAFT];
static fire_t fires[MAX_FIRE];
static int ravana_y, ravana_dy, heads, boss_flash;
static int boss_cool, boss_puff;

static star_t stars[N_STARS];

static const cloud_t clouds[3] = {{30, 150}, {210, 118}, {330, 186}};

static uint32_t rng = 12345;

// The strip being drawn right now. Everything is clipped to it.
static uint16_t *strip;
static int strip_y0, strip_rows;

// ---- Helpers ---------------------------------------------------------------

static int imax(int a, int b) { return a > b ? a : b; }
static int imin(int a, int b) { return a < b ? a : b; }
static int iabs(int a) { return a < 0 ? -a : a; }

static int rnd(int n) {
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return (int)(rng % (uint32_t)n);
}

// Fills a rectangle, clipped to the strip and the screen.
static void fill(int x, int y, int w, int h, uint16_t c) {
    int x0 = imax(x, 0), x1 = imin(x + w, GAME_W);
    int y0 = imax(y, strip_y0), y1 = imin(y + h, strip_y0 + strip_rows);
    for (int yy = y0; yy < y1; yy++)
        for (int xx = x0; xx < x1; xx++) strip[(yy - strip_y0) * GAME_W + xx] = c;
}

// Draws a border of thickness t around a rectangle.
static void frame(int x, int y, int w, int h, int t, uint16_t c) {
    fill(x, y, w, t, c);
    fill(x, y + h - t, w, t, c);
    fill(x, y, t, h, c);
    fill(x + w - t, y, t, h, c);
}

// A filled circle, clipped to the strip.
static void disc(int cx, int cy, int r, uint16_t c) {
    int y0 = imax(cy - r, strip_y0), y1 = imin(cy + r + 1, strip_y0 + strip_rows);
    int x0 = imax(cx - r, 0), x1 = imin(cx + r + 1, GAME_W);
    int rr = r * r;
    for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++) {
            int dx = x - cx, dy = y - cy;
            if (dx * dx + dy * dy <= rr) strip[(y - strip_y0) * GAME_W + x] = c;
        }
}

// A sprite drawn at 1x or 2x (2x samples every second pixel). Magenta is transparent.
static void sprite(const uint16_t *img, int x, int y, int scale) {
    int ow = ART_W / scale, oh = ART_H / scale;
    int ya = imax(y, strip_y0), yb = imin(y + oh, strip_y0 + strip_rows);
    for (int py = ya; py < yb; py++) {
        int sy = (py - y) * scale;
        for (int ox = 0; ox < ow; ox++) {
            int px = x + ox;
            if (px < 0 || px >= GAME_W) continue;
            uint16_t c = img[sy * ART_W + ox * scale];
            if (c != ART_KEY) strip[(py - strip_y0) * GAME_W + px] = c;
        }
    }
}

// Draws text in the 5x7 font, `scale` times bigger. Each character is 6 * scale wide.
static void text(int x, int y, const char *s, uint16_t c, int scale) {
    for (; *s; s++, x += 6 * scale) {
        const uint8_t *cols = font5x7_glyph(*s);
        for (int gx = 0; gx < 5; gx++)
            for (int gy = 0; gy < 7; gy++)
                if ((cols[gx] >> gy) & 1) fill(x + gx * scale, y + gy * scale, scale, scale, c);
    }
}

static int text_width(const char *s, int scale) {
    int n = (int)strlen(s);
    return n ? n * 6 * scale - scale : 0;
}

static void text_centred(int y, const char *s, uint16_t c, int scale) {
    text((GAME_W - text_width(s, scale)) / 2, y, s, c, scale);
}

// Text centred on x (for labels under sprites).
static void text_at_centre(int cx, int y, const char *s, uint16_t c, int scale) {
    text(cx - text_width(s, scale) / 2, y, s, c, scale);
}

static const uint16_t *hero_art(void) { return hero ? art_laxmana : art_rama; }

// ---- Sky -------------------------------------------------------------------

static void make_stars(void) {
    uint32_t s = 2024; // its own seed, so the stars never move between games
    for (int i = 0; i < N_STARS; i++) {
        s = s * 1664525u + 1013904223u;
        stars[i].x = (int16_t)((s >> 8) % GAME_W);
        s = s * 1664525u + 1013904223u;
        stars[i].y = (int16_t)(HUD_BAND + (s >> 8) % (150 - HUD_BAND));
        stars[i].big = (uint8_t)((s >> 20) & 1);
        stars[i].phase = (uint8_t)((s >> 24) & 63);
    }
}

// Paints the sky gradient for the rows in this strip.
static void sky(const sky_t *g) {
    for (int y = strip_y0; y < strip_y0 + strip_rows; y++) {
        int t = y * 256 / GAME_H; // 0 at the top, 255 at the bottom
        uint16_t c = RGB565(g->r0 + (g->r1 - g->r0) * t / 256,
                            g->g0 + (g->g1 - g->g0) * t / 256,
                            g->b0 + (g->b1 - g->b0) * t / 256);
        for (int x = 0; x < GAME_W; x++) strip[(y - strip_y0) * GAME_W + x] = c;
    }
}

static void night_sky(void) {
    sky(&NIGHT);
    for (int i = 0; i < N_STARS; i++) {
        // Each star twinkles on its own phase.
        int lit = ((ticks + stars[i].phase) >> 3) % 5 != 0;
        uint16_t c = lit ? COL_STAR_ON : COL_STAR_OFF;
        int s = stars[i].big ? 2 : 1;
        fill(stars[i].x, stars[i].y, s, s, c);
    }
    // Moon with a soft glow and craters.
    disc(446, 96, 21, COL_MOON);
    disc(453, 88, 4, COL_CRATER);
    disc(438, 104, 5, COL_CRATER);
    disc(449, 108, 3, COL_CRATER);
}

static void cloud(int cx, int cy) {
    disc(cx + 18, cy + 12, 14, COL_CLOUD_SH);
    disc(cx, cy, 14, COL_CLOUD);
    disc(cx + 18, cy - 8, 18, COL_CLOUD);
    disc(cx + 38, cy, 14, COL_CLOUD);
    disc(cx + 18, cy + 6, 12, COL_CLOUD);
}

static void day_sky(void) {
    sky(&DAY);
    // Sun: a halo, the disc and little rays round it.
    disc(96, 96, 24, COL_SUN);
    static const int ray[8][2] = {
        {34, 0}, {-34, 0}, {0, 34}, {0, -34}, {24, 24}, {-24, 24}, {24, -24}, {-24, -24},
    };
    for (int i = 0; i < 8; i++) disc(96 + ray[i][0], 96 + ray[i][1], 3, COL_SUN);
    // Clouds drift slowly to the right and wrap round.
    for (int i = 0; i < 3; i++) {
        int cx = (clouds[i].x + ticks / 3) % (GAME_W + 120) - 60;
        cloud(cx, clouds[i].y);
    }
}

// The night sky on levels 1 and 3 and on the title, the day sky on level 2 and Ravana's level.
static void background(void) {
    int day = state == ST_WIN || (state != ST_TITLE && (level == 2 || level == 4));
    if (day) day_sky();
    else night_sky();
}

// ---- Setup -----------------------------------------------------------------

static int breath_base(void) { return level == 1 ? 110 : level == 2 ? 80 : level == 3 ? 60 : 70; }
static int breath_range(void) { return level == 1 ? 60 : level == 2 ? 50 : level == 3 ? 40 : 40; }
static int fire_speed(void) { return level == 1 ? 4 : level == 2 ? 5 : level == 3 ? 6 : 5; }

static void spawn_rakshasa(void) {
    int speed = levels[level - 1].speed;
    n_raks = levels[level - 1].count;
    for (int i = 0; i < n_raks; i++) {
        rakshasa_t *r = &raks[i];
        r->x = RAK_MIN_X + rnd(RAK_MAX_X - RAK_MIN_X + 1);
        r->y = RAK_MIN_Y + rnd(RAK_MAX_Y - RAK_MIN_Y + 1);
        r->dx = (rnd(2) ? 1 : -1) * speed;
        r->dy = (rnd(2) ? 1 : -1) * ((speed + 1) / 2 + rnd(speed));
        r->alive = 1;
        r->cool = breath_base() + rnd(breath_range());
        r->puff = 0;
    }
}

static void start_level(int n) {
    level = n;
    lvl_shots = 0;
    lvl_hits = 0;
    hero_hp = HEARTS_MAX;
    hero_inv = 0;
    shield_left = 0;
    shield_recharge = 0;
    for (int i = 0; i < MAX_SHAFT; i++) shafts[i].on = 0;
    for (int i = 0; i < MAX_FIRE; i++) fires[i].on = 0;
    if (level < 4) {
        quiver = levels[level - 1].quiver;
        spawn_rakshasa();
    } else {
        quiver = ARROWS_BOSS;
        heads = RAVANA_HEADS;
        ravana_y = RAVANA_MIN_Y;
        ravana_dy = 1;
        boss_flash = 0;
        boss_cool = 70;
        boss_puff = 0;
    }
    state = ST_PLAY;
}

void game_init(void) {
    state = ST_TITLE;
    hero = 0;
    level = 1;
    shield_left = 0;
    shield_recharge = 0;
    score = 0;
    shots_total = 0;
    hits_total = 0;
    lvl_shots = 0;
    lvl_hits = 0;
    quiver = 0;
    hero_hp = HEARTS_MAX;
    hero_inv = 0;
    aim_x = 300;
    aim_y = 150;
    banner_timer = 0;
    banner_bonus = 0;
    for (int i = 0; i < MAX_SHAFT; i++) shafts[i].on = 0;
    for (int i = 0; i < MAX_FIRE; i++) fires[i].on = 0;
    for (int i = 0; i < MAX_RAK; i++) raks[i].alive = 0;
    n_raks = 0;
    heads = RAVANA_HEADS;
    boss_flash = 0;
    boss_cool = 70;
    boss_puff = 0;
    make_stars();
}

// ---- Update ----------------------------------------------------------------

static int accuracy_pct(int hits, int shots) { return shots ? hits * 100 / shots : 0; }

// Sets up a shot from (sx, sy) toward (tx, ty) at `speed` pixels per tick.
static void launch(shaft_t *s, int sx, int sy, int tx, int ty, int speed) {
    int dx = tx - sx, dy = ty - sy;
    // Approximate length, good enough to set the speed.
    int len = imax(iabs(dx), iabs(dy)) + imin(iabs(dx), iabs(dy)) / 2;
    if (len == 0) len = 1;
    s->on = 1;
    s->x = sx * 16;
    s->y = sy * 16;
    s->vx = dx * speed * 16 / len;
    s->vy = dy * speed * 16 / len;
    s->age = 0;
    float l = sqrtf((float)(s->vx * s->vx + s->vy * s->vy));
    s->ux = l > 0 ? (int)(s->vx * 256.0f / l) : 256;
    s->uy = l > 0 ? (int)(s->vy * 256.0f / l) : 0;
}

static void fire_arrow(void) {
    for (int i = 0; i < MAX_SHAFT; i++) {
        if (shafts[i].on) continue;
        launch(&shafts[i], HERO_X + SHOT_X, SHOT_Y, aim_x, aim_y, SHAFT_SPEED);
        quiver--;
        lvl_shots++;
        shots_total++;
        return;
    }
}

// Breathes a fireball from (mx, my) toward the hero. Returns 0 if there is no room.
static int breathe(int mx, int my, int big) {
    for (int i = 0; i < MAX_FIRE; i++) {
        if (fires[i].on) continue;
        // A little aim wobble, so the hero must move to be sure of a hit.
        int tx = HERO_CX + rnd(31) - 15, ty = HERO_CY + rnd(41) - 20;
        shaft_t s;
        launch(&s, mx, my, tx, ty, fire_speed());
        fires[i].on = 1;
        fires[i].x = s.x;
        fires[i].y = s.y;
        fires[i].vx = s.vx;
        fires[i].vy = s.vy;
        fires[i].big = big;
        return 1;
    }
    return 0;
}

static int speed_bonus(int age) { return imax(0, 60 - age); }

// Ends the level once every target is down, and adds the accuracy bonus.
static void level_cleared(void) {
    banner_bonus = accuracy_pct(lvl_hits, lvl_shots) * 5;
    score += banner_bonus;
    for (int i = 0; i < MAX_FIRE; i++) fires[i].on = 0;
    if (level < 4) {
        state = ST_BANNER;
        banner_timer = BANNER_TICKS;
    } else {
        win_accuracy = accuracy_pct(hits_total, shots_total);
        state = ST_WIN;
    }
}

static void update_play(uint8_t held, uint8_t pressed) {
    // Move the aim cross, clamped to the playfield and to the right of the bow.
    if (held & JOY_LEFT) aim_x -= 4;
    if (held & JOY_RIGHT) aim_x += 4;
    if (held & JOY_UP) aim_y -= 4;
    if (held & JOY_DOWN) aim_y += 4;
    aim_x = imax(aim_x, 130);
    aim_x = imin(aim_x, GAME_W - 1);
    aim_y = imax(aim_y, PLAY_TOP);
    aim_y = imin(aim_y, PLAY_BOTTOM - 1);

    if ((pressed & JOY_MID) && quiver > 0) {
        int flying = 0;
        for (int i = 0; i < MAX_SHAFT; i++) flying += shafts[i].on;
        if (flying < MAX_SHAFT) fire_arrow();
    }

    if (hero_inv > 0) hero_inv--;

    // The shield: SET raises it when it is ready. It counts down while up, then recharges.
    if (shield_left > 0) shield_left--;
    if (shield_recharge > 0) shield_recharge--;
    if ((pressed & JOY_SET) && shield_left == 0 && shield_recharge == 0) {
        shield_left = SHIELD_TICKS;
        shield_recharge = SHIELD_RECHARGE;
    }

    // Move the targets.
    if (level < 4) {
        for (int i = 0; i < n_raks; i++) {
            rakshasa_t *r = &raks[i];
            if (!r->alive) continue;
            r->x += r->dx;
            r->y += r->dy;
            if (r->x < RAK_MIN_X) { r->x = RAK_MIN_X; r->dx = -r->dx; }
            if (r->x > RAK_MAX_X) { r->x = RAK_MAX_X; r->dx = -r->dx; }
            if (r->y < RAK_MIN_Y) { r->y = RAK_MIN_Y; r->dy = -r->dy; }
            if (r->y > RAK_MAX_Y) { r->y = RAK_MAX_Y; r->dy = -r->dy; }
        }
    } else {
        ravana_y += ravana_dy;
        if (ravana_y < RAVANA_MIN_Y || ravana_y > RAVANA_MAX_Y) ravana_dy = -ravana_dy;
        ravana_y = imax(RAVANA_MIN_Y, imin(RAVANA_MAX_Y, ravana_y));
        if (boss_flash > 0) boss_flash--;
    }

    // Breath: each live Rakshasa (or Ravana) breathes fire at the hero now and then.
    if (level < 4) {
        for (int i = 0; i < n_raks; i++) {
            rakshasa_t *r = &raks[i];
            if (r->puff > 0) r->puff--;
            if (!r->alive) continue;
            if (r->cool > 0) {
                r->cool--;
            } else if (breathe(r->x + 20, r->y + 36, 0)) {
                r->cool = breath_base() + rnd(breath_range());
                r->puff = 6;
            }
        }
    } else {
        if (boss_puff > 0) boss_puff--;
        if (heads > 0) {
            if (boss_cool > 0) {
                boss_cool--;
            } else if (breathe(RAVANA_X + 20, ravana_y + 90, 1)) {
                boss_cool = breath_base() + rnd(breath_range());
                boss_puff = 6;
            }
        }
    }

    // Move the arrows and check for hits on targets.
    for (int i = 0; i < MAX_SHAFT; i++) {
        shaft_t *s = &shafts[i];
        if (!s->on) continue;
        s->x += s->vx;
        s->y += s->vy;
        s->age++;
        int tx = s->x >> 4, ty = s->y >> 4;
        if (tx < 0 || tx >= GAME_W || ty < 0 || ty >= GAME_H || s->age > 200) {
            s->on = 0;
            continue;
        }
        if (level < 4) {
            for (int k = 0; k < n_raks; k++) {
                rakshasa_t *r = &raks[k];
                if (!r->alive) continue;
                if (tx >= r->x + 8 && tx < r->x + RAK_SIZE - 8 &&
                    ty >= r->y + 8 && ty < r->y + RAK_SIZE - 8) {
                    r->alive = 0;
                    s->on = 0;
                    lvl_hits++;
                    hits_total++;
                    score += 100 + speed_bonus(s->age);
                    break;
                }
            }
        } else {
            // Ravana's body, inside the sprite.
            if (heads > 0 && tx >= RAVANA_X + 24 && tx < RAVANA_X + 116 &&
                ty >= ravana_y + 16 && ty < ravana_y + 124) {
                heads--;
                boss_flash = 12;
                s->on = 0;
                lvl_hits++;
                hits_total++;
                score += 200 + speed_bonus(s->age);
            }
        }
    }

    // Fireballs: an arrow can shoot one down; one that reaches the hero hurts him.
    for (int i = 0; i < MAX_FIRE; i++) {
        fire_t *f = &fires[i];
        if (!f->on) continue;
        f->x += f->vx;
        f->y += f->vy;
        int fx = f->x >> 4, fy = f->y >> 4;
        if (fx < 0 || fx >= GAME_W || fy < 0 || fy >= GAME_H) {
            f->on = 0;
            continue;
        }
        int shot = 0;
        for (int k = 0; k < MAX_SHAFT && !shot; k++) {
            shaft_t *s = &shafts[k];
            if (!s->on) continue;
            if (iabs((s->x >> 4) - fx) <= 8 && iabs((s->y >> 4) - fy) <= 8) {
                s->on = 0;
                shot = 1;
                score += 25;
            }
        }
        if (shot) {
            f->on = 0;
            continue;
        }
        // A fireball that meets the shield arc is stopped without hurting the hero.
        if (shield_left > 0 && fx >= SHIELD_AT_X - SHIELD_BLOCK_PAD && fx < SHIELD_AT_X + SHIELD_W + SHIELD_BLOCK_PAD &&
            fy >= SHIELD_AT_Y - SHIELD_BLOCK_PAD && fy < SHIELD_AT_Y + SHIELD_H + SHIELD_BLOCK_PAD) {
            f->on = 0;
            continue;
        }
        if (fx >= HERO_HIT_X0 && fx < HERO_HIT_X1 && fy >= HERO_HIT_Y0) {
            f->on = 0;
            if (hero_inv == 0) {
                hero_hp--;
                hero_inv = HURT_TICKS;
                if (hero_hp <= 0) {
                    hero_hp = 0;
                    state = ST_OUT;
                    return;
                }
            }
        }
    }

    // Did the level end?
    if (level < 4) {
        int alive = 0;
        for (int k = 0; k < n_raks; k++) alive += raks[k].alive;
        if (alive == 0) {
            level_cleared();
            return;
        }
    } else if (heads == 0) {
        level_cleared();
        return;
    }

    // Out of arrows with targets left.
    if (quiver == 0) {
        int flying = 0;
        for (int i = 0; i < MAX_SHAFT; i++) flying += shafts[i].on;
        if (flying == 0) state = ST_OUT;
    }
}

void game_update(uint8_t held, uint8_t pressed) {
    buttons = held;
    ticks++;

    if (pressed & JOY_RESET) {
        game_init();
        return;
    }

    switch (state) {
    case ST_TITLE:
        if (pressed & (JOY_LEFT | JOY_RIGHT)) hero = !hero;
        if (pressed & JOY_MID) {
            score = 0;
            shots_total = 0;
            hits_total = 0;
            start_level(1);
        }
        break;

    case ST_PLAY:
        update_play(held, pressed);
        break;

    case ST_BANNER:
        if (--banner_timer <= 0) start_level(level + 1);
        break;

    case ST_OUT:
        if (pressed & JOY_MID) start_level(level); // try the level again, points kept
        break;

    case ST_WIN:
        if (pressed & JOY_MID) game_init();
        break;
    }
}

// ---- Draw ------------------------------------------------------------------

static void draw_title(void) {
    text_centred(12, "ASTRAYUDDHA", COL_GOLD, 4);
    text_centred(48, "RAMA AND LAXMANA VS THE RAKSHASA", COL_DIM, 2);

    // Both heroes, with a frame round the one that is chosen.
    sprite(art_rama, 60, 76, 1);
    sprite(art_laxmana, 280, 76, 1);
    int sx = hero ? 280 : 60;
    frame(sx - 6, 70, 152, 152, 3, COL_GOLD);
    text_at_centre(130, 228, "RAMA", hero ? COL_DIM : COL_TEXT, 2);
    text_at_centre(350, 228, "LAXMANA", hero ? COL_TEXT : COL_DIM, 2);

    text_centred(252, "LEFT RIGHT: CHOOSE HERO", COL_TEXT, 2);
    text_centred(270, "STICK: AIM   MID: SHOOT", COL_TEXT, 2);
    text_centred(288, "SET: SHIELD   RST: RESTART", COL_TEXT, 2);
    if ((ticks / 15) & 1) text_centred(302, "MID TO START", COL_GOLD, 2);
}

static void draw_win(void) {
    char buf[40];
    text_centred(8, hero ? "LAXMANA WINS" : "RAMA WINS", COL_GOLD, 4);
    text_centred(44, "RAVANA IS DEFEATED", COL_TEXT, 2);
    sprite(hero_art(), 170, 64, 1);
    snprintf(buf, sizeof buf, "TOTAL POINTS %d", score);
    text_centred(214, buf, COL_TEXT, 3);
    snprintf(buf, sizeof buf, "ACCURACY %d", win_accuracy);
    text_centred(254, buf, COL_TEXT, 2);
    text_centred(296, "MID: PLAY AGAIN", COL_GOLD, 2);
}

static void draw_hud(void) {
    char buf[64];
    fill(0, 0, GAME_W, HUD_BAND, COL_HUD_BAND);
    if (level < 4)
        snprintf(buf, sizeof buf, "L%d SCORE %d ARROWS %d", level, score, quiver);
    else
        snprintf(buf, sizeof buf, "BOSS SCORE %d ARROWS %d", score, quiver);
    text(8, HUD_Y1, buf, COL_TEXT, 2);

    if (level < 4) {
        snprintf(buf, sizeof buf, "HIT %d OF %d  ACC %d", lvl_hits, levels[level - 1].count,
                 accuracy_pct(lvl_hits, lvl_shots));
        text(8, HUD_Y2, buf, COL_DIM, 2);
    } else {
        text(8, HUD_Y2, "RAVANA HEADS", COL_DIM, 2);
        for (int i = 0; i < RAVANA_HEADS; i++)
            fill(176 + i * 16, HUD_Y2 + 2, 12, 10, i < heads ? COL_RED : COL_HEAD_OFF);
    }

    // Shield: a bar that drains while the shield is up and fills while it recharges.
    int p, c;
    if (shield_left > 0) {
        p = shield_left * 80 / SHIELD_TICKS;
        c = COL_SHIELD;
    } else if (shield_recharge > 0) {
        p = (SHIELD_RECHARGE - shield_recharge) * 80 / SHIELD_RECHARGE;
        c = COL_SHIELD_RECHARGE;
    } else {
        p = 80;
        c = COL_GOLD;
    }
    text(320, HUD_Y1, "SHIELD", COL_TEXT, 2);
    fill(396, 8, 80, 10, COL_HEAD_OFF);
    fill(396, 8, p, 10, c);

    // Hearts for the hero.
    text(364, HUD_Y2, "HP", COL_TEXT, 2);
    for (int i = 0; i < HEARTS_MAX; i++)
        fill(396 + i * 16, HUD_Y2 + 2, 12, 10, i < hero_hp ? COL_RED : COL_HEAD_OFF);
}

// Draws a sprite with its top-left corner at (x, y), mirrored left to right if flip is set.
static void blit_proj(const uint16_t *img, int w, int h, int x, int y, int flip) {
    int ya = imax(y, strip_y0), yb = imin(y + h, strip_y0 + strip_rows);
    for (int py = ya; py < yb; py++) {
        int sy = py - y;
        for (int ox = 0; ox < w; ox++) {
            int px = x + ox;
            if (px < 0 || px >= GAME_W) continue;
            uint16_t c = img[sy * w + (flip ? w - 1 - ox : ox)];
            if (c != PROJ_KEY) strip[(py - strip_y0) * GAME_W + px] = c;
        }
    }
}

// Each arrow is the Rama or Laxmana arrow sprite, turned to the way it is flying.
// The sprite points right; its tip is about 22 pixels from its centre.
static void draw_shafts(void) {
    const uint16_t *img = hero ? proj_laxmana_arrow : proj_rama_arrow;
    const int w = PROJ_RAMA_ARROW_W, h = PROJ_RAMA_ARROW_H;
    const int reach = 26; // half the diagonal of the sprite, so turned arrows are not clipped
    for (int i = 0; i < MAX_SHAFT; i++) {
        shaft_t *s = &shafts[i];
        if (!s->on) continue;
        int tipx = s->x >> 4, tipy = s->y >> 4;
        int cx = tipx - ((s->ux * 22) >> 8), cy = tipy - ((s->uy * 22) >> 8);
        int y0 = imax(cy - reach, strip_y0), y1 = imin(cy + reach + 1, strip_y0 + strip_rows);
        int x0 = imax(cx - reach, 0), x1 = imin(cx + reach + 1, GAME_W);
        for (int y = y0; y < y1; y++)
            for (int x = x0; x < x1; x++) {
                int dx = x - cx, dy = y - cy;
                // Map the screen pixel back into the sprite (rotate by -angle).
                int sx = ((dx * s->ux + dy * s->uy) >> 8) + w / 2;
                int sy = ((-dx * s->uy + dy * s->ux) >> 8) + h / 2;
                if (sx < 0 || sx >= w || sy < 0 || sy >= h) continue;
                uint16_t c = img[sy * w + sx];
                if (c != PROJ_KEY) strip[(y - strip_y0) * GAME_W + x] = c;
            }
    }
}

// Fireballs: the Rakshasa's or Ravana's sprite, mirrored when it flies to the left.
static void draw_fires(void) {
    for (int i = 0; i < MAX_FIRE; i++) {
        fire_t *f = &fires[i];
        if (!f->on) continue;
        int fx = f->x >> 4, fy = f->y >> 4;
        int flip = f->vx < 0;
        if (f->big)
            blit_proj(proj_ravana_fireball, PROJ_RAVANA_FIREBALL_W, PROJ_RAVANA_FIREBALL_H,
                      fx - PROJ_RAVANA_FIREBALL_W / 2, fy - PROJ_RAVANA_FIREBALL_H / 2, flip);
        else
            blit_proj(proj_rakshasa_fireball, PROJ_RAKSHASA_FIREBALL_W, PROJ_RAKSHASA_FIREBALL_H,
                      fx - PROJ_RAKSHASA_FIREBALL_W / 2, fy - PROJ_RAKSHASA_FIREBALL_H / 2, flip);
    }
}

// The flash at the mouth for a few ticks after a breath.
static void draw_breath_flash(int mx, int my, int puff) {
    if (puff > 0) {
        disc(mx, my, 2 + puff / 2, COL_FIRE_OUT);
        disc(mx, my, 1 + puff / 4, COL_FIRE_IN);
    }
}

void game_draw(uint16_t *buf, int y0, int rows) {
    strip = buf;
    strip_y0 = y0;
    strip_rows = rows;
    background();

    if (state == ST_TITLE) {
        draw_title();
        return;
    }
    if (state == ST_WIN) {
        draw_win();
        return;
    }

    // The world.
    if (!(hero_inv && ((hero_inv >> 2) & 1))) sprite(hero_art(), HERO_X, HERO_Y, 1);
    if (shield_left > 0 && !(shield_left < 20 && ((shield_left >> 2) & 1)))
        blit_proj(shield_arc, SHIELD_W, SHIELD_H, SHIELD_AT_X, SHIELD_AT_Y, 0);
    if (level < 4) {
        for (int i = 0; i < n_raks; i++) {
            rakshasa_t *r = &raks[i];
            if (!r->alive) continue;
            sprite(art_rakshasa, r->x, r->y, 2);
            draw_breath_flash(r->x + 20, r->y + 36, r->puff);
        }
    } else if (heads > 0) {
        if (!(boss_flash && (boss_flash & 2))) sprite(art_ravana, RAVANA_X, ravana_y, 1);
        draw_breath_flash(RAVANA_X + 20, ravana_y + 90, boss_puff);
    }
    draw_fires();
    draw_shafts();

    if (state == ST_PLAY || state == ST_OUT) {
        // Aim cross.
        fill(aim_x - 7, aim_y - 1, 15, 3, COL_TEXT);
        fill(aim_x - 1, aim_y - 7, 3, 15, COL_TEXT);
    }

    draw_hud();

    if (state == ST_OUT) {
        fill(40, 130, 400, 70, COL_BLACK);
        frame(40, 130, 400, 70, 2, COL_RED);
        text_centred(140, hero_hp == 0 ? "OUT OF HEARTS" : "OUT OF ARROWS", COL_TEXT, 3);
        text_centred(172, "MID: TRY AGAIN", COL_GOLD, 2);
    }

    if (state == ST_BANNER) {
        char buf[32];
        fill(60, 120, 360, 92, COL_BLACK);
        frame(60, 120, 360, 92, 2, COL_GOLD);
        snprintf(buf, sizeof buf, "LEVEL %d CLEAR", level);
        text_centred(132, buf, COL_TEXT, 3);
        snprintf(buf, sizeof buf, "ACCURACY BONUS %d", banner_bonus);
        text_centred(172, buf, COL_GOLD, 2);
    }
}
