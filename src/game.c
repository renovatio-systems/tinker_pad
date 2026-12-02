// Veera: Demon Realm. A side-scrolling action game in four levels: the Jungle Ruins, the
// Sun Temple, the Shadow Caves and the Asura Court. Run right and defeat every demon on
// the screen. Level 4 ends with the Mahasura boss.
//
// Controls
//   Title:    SET starts.
//   Playing:  LEFT / RIGHT run, UP jumps, DOWN rolls (dodges, with a short shield),
//             MID attacks with the weapon in hand, SET switches weapon.
//             RST asks to confirm, then restarts from the title (RST again resets, SET goes back).
//   Defeated: MID tries the level again (score is kept).
//   Victory:  MID plays again.
//
// Weapons: each level unlocks one more, and each one is a kind of fire from lib/pixelfx. Khanda
// sword (level 1, breathes a blast of fire), Dhanush bow (level 2, fireball arrows that run out,
// so the demons drop more), Gada mace (level 3, slow but strong, a fire tornado), Trishul spear
// (level 4, a long jet of flame).

#include "game.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "chintaron.h"
#include "fx.h"
#include "scene.h"
#include "veera_art.h"

// ---- Layout ----------------------------------------------------------------

#define HUD_H       40                  // dark band at the top with hearts, weapon, score
#define GROUND_Y    280                 // top of the ground; feet stand here
#define GROUND_BAND 40                  // the ground is drawn from GROUND_Y to the bottom
#define TORCH_FEET  (GROUND_Y - 12)     // the row of a torch picture's origin: its pole then ends a little inside the ground
#define TORCH_SCALE 1.5f
#define CAM_LEAD    240                 // the camera keeps the hero this far in from the left

#define HERO_W      36
#define HERO_H      54
#define HERO_RUN    4                   // pixels per tick
#define ROLL_SPEED  9
#define ROLL_TICKS  12
#define ROLL_COOL   30
#define GRAVITY     1
#define MAX_FALL    12
#define JUMP_V      (-15)
#define HEARTS_MAX  7
#define HURT_TICKS  60                  // safe for a moment after each hit
#define BANNER_TICKS 90
#define ARROWS_START 12
#define ARROWS_KILL  4                  // arrows a kill drops

#define BREATH_SCALE 0.7f               // the fire breath's picture, times its size
#define BREATH_LEN   104                // its reach in front of the mouth, about 148 * BREATH_SCALE
#define BREATH_H     40
#define BREATH_SPEED 7                  // pixels a tick
#define BREATH_TICKS 16                 // how long it flies

#define MAX_EN      16
#define MAX_SHOT    16
#define N_LEVELS    4
#define N_WEAPONS   4

// ---- Colours ---------------------------------------------------------------

#define COL_TEXT   RGB565(255, 255, 255)
#define COL_DIM    RGB565(200, 180, 160)
#define COL_GOLD   RGB565(255, 210, 60)
#define COL_RED    RGB565(230, 50, 40)
#define COL_HEART_OFF RGB565(70, 40, 40)
#define COL_HUD    RGB565(30, 16, 10)
#define COL_BLACK  RGB565(0, 0, 0)
#define COL_VEERA  RGB565(230, 130, 40)     // orange tunic
#define COL_SKIN   RGB565(240, 190, 140)
#define COL_IMP    RGB565(210, 40, 40)
#define COL_BRUTE  RGB565(130, 50, 160)
#define COL_BAT    RGB565(100, 50, 150)
#define COL_BOSS   RGB565(150, 30, 90)
#define COL_EYE    RGB565(255, 60, 40)
#define COL_ARROW  RGB565(230, 200, 120)
#define COL_FIREBALL RGB565(255, 140, 30)

// ---- Types -----------------------------------------------------------------

typedef enum { ST_TITLE, ST_PLAY, ST_BANNER, ST_DEAD, ST_WIN, ST_CONFIRM } state_t;
typedef enum { EN_IMP, EN_BRUTE, EN_BAT, EN_BOSS } ekind_t;
typedef enum { WP_KHANDA, WP_DHANUSH, WP_GADA, WP_TRISHUL } weapon_t;
typedef enum { SH_ARROW, SH_FIREBALL, SH_BREATH } shot_kind_t;

typedef struct {
    ekind_t kind;
    int x, y, w, h;   // world x, screen y, size
    int hp, maxhp;
    int vx, vy;
    int cool, timer, state, dir, phase;
    int active, alive;
    int hit_once;     // the boss's dash hits once per dash
} enemy_t;

typedef struct {
    int x, y, vx, vy; // pixels, world x
    shot_kind_t kind;
    int on;
    int life;         // ticks left (fire breath)
    uint32_t mask;    // demons this breath has already burnt
} shot_t;

// A place to stand: the ground or a ledge, in world coordinates.
typedef struct {
    int x0, x1, top;
} surface_t;

typedef struct {
    int length;                 // world width of the level
    int boss;                   // 1 for the Mahasura level
    const surface_t *ledges;    // extra places to stand, after the ground
    int n_ledges;
    struct { ekind_t kind; int x; } spawn[16];
    int n_spawn;
    uint16_t sky_top, sky_bottom, band, band_line;
    uint16_t scenery, scenery2;
    const char *name;
} level_t;

// ---- Level data ------------------------------------------------------------

// One platform at a time: they are longer, and more than a screen apart, so there is never a second one in view.
static const surface_t ledges1[] = {{250, 470, 220}, {980, 1200, 200}};
static const surface_t ledges2[] = {{250, 470, 210}, {1000, 1220, 190}};
static const surface_t ledges3[] = {{120, 340, 220}, {860, 1080, 200}, {1600, 1780, 210}};
static const surface_t ledges4[] = {{260, 480, 210}, {1000, 1220, 196}};

static const level_t levels[N_LEVELS] = {
    {   // 1: the Jungle Ruins
        1400, 0, ledges1, 2,
        {{EN_IMP, 420}, {EN_IMP, 560}, {EN_BAT, 680}, {EN_IMP, 760}, {EN_BRUTE, 980}, {EN_BAT, 1120}, {EN_IMP, 1240}}, 7,
        RGB565(30, 80, 50), RGB565(60, 130, 80), RGB565(90, 60, 30), RGB565(60, 140, 60),
        RGB565(30, 110, 50), RGB565(120, 130, 100),
        "JUNGLE RUINS",
    },
    {   // 2: the Sun Temple at sunset
        1600, 0, ledges2, 2,
        {{EN_BRUTE, 420}, {EN_IMP, 520}, {EN_BAT, 640}, {EN_IMP, 700}, {EN_BRUTE, 880}, {EN_BAT, 1000}, {EN_IMP, 1100}, {EN_BRUTE, 1300}}, 8,
        RGB565(255, 120, 40), RGB565(255, 200, 100), RGB565(200, 150, 90), RGB565(230, 190, 120),
        RGB565(150, 80, 40), RGB565(255, 230, 120),
        "SUN TEMPLE",
    },
    {   // 3: the Shadow Caves
        1800, 0, ledges3, 3,
        {{EN_IMP, 360}, {EN_BAT, 460}, {EN_IMP, 560}, {EN_BRUTE, 700}, {EN_BAT, 820}, {EN_IMP, 900}, {EN_BRUTE, 1060}, {EN_BAT, 1200}, {EN_IMP, 1320}, {EN_BRUTE, 1500}}, 10,
        RGB565(30, 10, 50), RGB565(60, 20, 90), RGB565(50, 30, 60), RGB565(90, 50, 110),
        RGB565(160, 60, 200), RGB565(200, 140, 255),
        "SHADOW CAVES",
    },
    {   // 4: the Asura Court, with Mahasura
        1400, 1, ledges4, 2,
        {{EN_IMP, 500}, {EN_BAT, 700}, {EN_BOSS, 1000}}, 3,
        RGB565(80, 10, 10), RGB565(140, 30, 20), RGB565(110, 30, 20), RGB565(160, 60, 40),
        RGB565(120, 40, 30), RGB565(255, 140, 40),
        "ASURA COURT",
    },
};

// Where the torches stand along each level (world x of the base of each one).
static const int16_t torches1[] = {150, 520, 880, 1240};
static const int16_t torches2[] = {200, 600, 1000, 1400};
static const int16_t torches3[] = {120, 460, 820, 1180, 1560};
static const int16_t torches4[] = {160, 560, 900, 1260};
static const int16_t *const level_torches[N_LEVELS] = {torches1, torches2, torches3, torches4};
static const int level_n_torches[N_LEVELS] = {4, 4, 5, 4};

// ---- Game state ------------------------------------------------------------

static state_t state;
static int level;                  // 1 to 4
static int score;
static int hearts, hurt_inv;
static int hx, hy, vy, facing;     // Veera: world x, screen y (top), vertical speed, facing (+1 right)
static int roll_t, roll_cool;      // rolling: ticks left, ticks until the next roll
static weapon_t weapon;
static int melee_t, melee_cool;    // a swing's ticks left, ticks until the next swing
static uint32_t melee_mask;        // enemies already hit by this swing
static int bow_cool, arrows;
static int cam_x, level_len;
static int banner_timer, ticks;

static enemy_t enemies[MAX_EN];
static int n_enemies;
static shot_t shots[MAX_SHOT];

static uint32_t rng = 9001;

// The strip being drawn right now. Everything is clipped to it.
static uint16_t *strip;
static int strip_y0, strip_rows;

// ---- Helpers ---------------------------------------------------------------

static int imax(int a, int b) { return a > b ? a : b; }
static int imin(int a, int b) { return a < b ? a : b; }
static int iabs(int a) { return a < 0 ? -a : a; }
static int sgn(int a) { return a > 0 ? 1 : a < 0 ? -1 : 0; }

static int rnd(int n) {
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return (int)(rng % (uint32_t)n);
}

static int overlap(int ax, int ay, int aw, int ah, int bx, int by, int bw, int bh) {
    return ax < bx + bw && ax + aw > bx && ay < by + bh && ay + ah > by;
}

// Fills a rectangle, clipped to the strip and the screen.
static void fill(int x, int y, int w, int h, uint16_t c) {
    int x0 = imax(x, 0), x1 = imin(x + w, GAME_W);
    int y0 = imax(y, strip_y0), y1 = imin(y + h, strip_y0 + strip_rows);
    for (int yy = y0; yy < y1; yy++)
        for (int xx = x0; xx < x1; xx++) strip[(yy - strip_y0) * GAME_W + xx] = c;
}

// A border of thickness t around a rectangle.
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
    for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++) {
            int dx = x - cx, dy = y - cy;
            if (dx * dx + dy * dy <= r * r) strip[(y - strip_y0) * GAME_W + x] = c;
        }
}

// A picture of sw x sh pixels, drawn into a dw x dh box at (x, y), nearest-neighbour.
// Magenta is transparent. Mirrored left to right if flip is set.
static void spr(const uint16_t *img, int sw, int sh, int x, int y, int dw, int dh, int flip) {
    int ya = imax(y, strip_y0), yb = imin(y + dh, strip_y0 + strip_rows);
    for (int py = ya; py < yb; py++) {
        int sy = (py - y) * sh / dh;
        for (int ox = 0; ox < dw; ox++) {
            int px = x + ox;
            if (px < 0 || px >= GAME_W) continue;
            int sx = ox * sw / dw;
            if (flip) sx = sw - 1 - sx;
            uint16_t c = img[sy * sw + sx];
            if (c != VA_KEY) strip[(py - strip_y0) * GAME_W + px] = c;
        }
    }
}

// Text in Chintaron. `scale` is 1, 2, 3 or 5, which picks one of the four bitmap sizes.
static const chintaron_size_t *font_for(int scale) {
    return &chintaron_sizes[scale <= 1 ? 0 : scale == 2 ? 1 : scale <= 4 ? 2 : 3];
}

static void text(int x, int y, const char *s, uint16_t c, int scale) {
    const chintaron_size_t *f = font_for(scale);
    for (; *s; s++) {
        int ch = (unsigned char)*s;
        if (ch < 32 || ch > 126) ch = '?';
        const chintaron_glyph_t *g = &f->glyphs[ch - 32];
        for (int r = 0; g->w && r < f->cap; r++) {
            int py = y + r;
            if (py < strip_y0 || py >= strip_y0 + strip_rows) continue;
            uint64_t bits = f->rows[g->row0 + r];
            while (bits) {
                int lo = __builtin_ctzll(bits);
                uint64_t run = bits >> lo;
                int n = ~run ? __builtin_ctzll(~run) : 64;
                fill(x + g->xoff + lo, py, n, 1, c);
                bits = n >= 64 - lo ? 0 : bits & ~(((1ull << n) - 1) << lo);
            }
        }
        x += g->advance + 1 + (scale >= 3);
    }
}

static int text_width(const char *s, int scale) {
    const chintaron_size_t *f = font_for(scale);
    int w = 0;
    for (; *s; s++) {
        int ch = (unsigned char)*s;
        if (ch < 32 || ch > 126) ch = '?';
        w += f->glyphs[ch - 32].advance + 1 + (scale >= 3);
    }
    return w;
}

static void text_centred(int y, const char *s, uint16_t c, int scale) {
    text((GAME_W - text_width(s, scale)) / 2, y, s, c, scale);
}

static void text_right(int xr, int y, const char *s, uint16_t c, int scale) {
    text(xr - text_width(s, scale), y, s, c, scale);
}

// ---- Levels ----------------------------------------------------------------

static const level_t *cur_level(void) { return &levels[level - 1]; }

// The surfaces Veera can stand on in world coordinates: the ground, then the ledges.
static int surface_count(void) { return 1 + cur_level()->n_ledges; }

static surface_t surface_at(int i) {
    surface_t s = {0, level_len, GROUND_Y};
    if (i > 0) return cur_level()->ledges[i - 1];
    return s;
}

// Gravity and landing. Veera lands on the highest surface his feet reach while falling.
static void land_hero(void) {
    int feet_before = hy + HERO_H;
    vy = imin(vy + GRAVITY, MAX_FALL);
    hy += vy;
    int feet = hy + HERO_H;
    if (vy < 0) return;
    int cx = hx + HERO_W / 2;
    int land = -1, land_top = 1 << 30;
    for (int i = 0; i < surface_count(); i++) {
        surface_t sf = surface_at(i);
        if (cx < sf.x0 || cx >= sf.x1) continue;
        if (feet_before <= sf.top && feet >= sf.top && sf.top < land_top) {
            land = i;
            land_top = sf.top;
        }
    }
    if (land >= 0) {
        hy = land_top - HERO_H;
        vy = 0;
    }
    if (hy < HUD_H) {          // the jump cannot go above the top of the play area
        hy = HUD_H;
        vy = 0;
    }
}

// ---- Enemies ---------------------------------------------------------------

static void add_enemy(ekind_t k, int x) {
    if (n_enemies >= MAX_EN) return;
    enemy_t *e = &enemies[n_enemies++];
    memset(e, 0, sizeof *e);
    e->kind = k;
    e->x = x;
    e->dir = -1;
    e->cool = 30 + rnd(40);
    e->phase = rnd(60);
    e->alive = 1;
    switch (k) {
    case EN_IMP:   e->w = 30; e->h = 33; e->hp = e->maxhp = 3; break;
    case EN_BRUTE: e->w = 60; e->h = 72; e->hp = e->maxhp = 10; break;
    case EN_BAT:   e->w = 42; e->h = 27; e->hp = e->maxhp = 5; e->y = 80; break;
    case EN_BOSS:  e->w = 120; e->h = 135; e->hp = e->maxhp = 60; break;
    }
    if (k != EN_BAT) e->y = GROUND_Y - e->h;
}

static int enemy_points(ekind_t k) {
    switch (k) {
    case EN_IMP: return 10;
    case EN_BRUTE: return 30;
    case EN_BAT: return 20;
    default: return 500;
    }
}

static void hit_hero(int dmg) {
    if (roll_t > 0 || hurt_inv > 0 || state != ST_PLAY) return;
    hearts -= dmg;
    hurt_inv = HURT_TICKS;
    if (hearts <= 0) {
        hearts = 0;
        state = ST_DEAD;
    }
}

// Hurts an enemy. A kill scores, and drops arrows.
static void hurt_enemy(int i, int dmg) {
    enemy_t *e = &enemies[i];
    if (!e->alive) return;
    e->hp -= dmg;
    if (e->hp > 0) return;
    e->alive = 0;
    score += enemy_points(e->kind);
    arrows = imin(30, arrows + ARROWS_KILL);
}

static void update_enemies(void) {
    int hcx = hx + HERO_W / 2, hcy = hy + HERO_H / 2;
    for (int i = 0; i < n_enemies; i++) {
        enemy_t *e = &enemies[i];
        if (!e->alive) continue;
        if (!e->active) {
            if (e->x < hx + 420) e->active = 1;
            else continue;
        }
        if (e->cool > 0) e->cool--;
        int ecx = e->x + e->w / 2, dx = hcx - ecx;

        if (e->kind == EN_IMP) {
            // Small and fast: runs at Veera, then slashes with its claws.
            if (iabs(dx) > 33) { e->x += sgn(dx) * 3; e->dir = sgn(dx); }
            else if (e->cool == 0) {
                if (overlap(hx, hy, HERO_W, HERO_H, e->x - 9, e->y, e->w + 18, e->h)) hit_hero(1);
                e->cool = 40;
            }
        } else if (e->kind == EN_BRUTE) {
            // Huge and slow: walks up, winds up the club, then slams.
            if (e->state == 0) {
                if (iabs(dx) > 90) { e->x += sgn(dx); e->dir = sgn(dx); }
                else if (e->cool == 0) { e->state = 1; e->timer = 24; }   // the wind-up
            } else {
                e->timer--;
                if (e->timer <= 0) {
                    if (iabs(dx) < 105) hit_hero(2);
                    e->state = 0;
                    e->cool = 70;
                }
            }
        } else if (e->kind == EN_BAT) {
            // Hovers, then swoops down at Veera and flies back up.
            if (e->state == 0) {
                int t = (ticks + e->phase) % 60;
                e->y = 70 + (t < 30 ? t : 60 - t);
                if (iabs(dx) > 200) e->x += sgn(dx);
                if (iabs(dx) < 160 && e->cool == 0) { e->state = 1; e->timer = 0; }
            } else if (e->state == 1) {
                e->y += 4;
                if (overlap(hx, hy, HERO_W, HERO_H, e->x, e->y, e->w, e->h)) hit_hero(1);
                if (e->y >= GROUND_Y - 90) e->state = 2;
            } else {
                e->y -= 2;
                if (e->y <= 70) { e->state = 0; e->cool = 80; }
            }
        } else {
            // Mahasura: walks at Veera, dashes, and throws fireballs.
            if (e->state == 0) {
                if (iabs(dx) > 180) { e->x += sgn(dx); e->dir = sgn(dx); }
                if (e->cool == 0) {
                    if (e->phase & 1) { e->state = 1; e->timer = 20; e->hit_once = 0; e->dir = sgn(dx); }
                    else {
                        int sx = e->x + 15, sy = e->y + 60;
                        for (int k = 0; k < MAX_SHOT; k++)
                            if (!shots[k].on) {
                                int tdx = hcx - sx, tdy = hcy - sy;
                                int len = imax(iabs(tdx), iabs(tdy)) + imin(iabs(tdx), iabs(tdy)) / 2;
                                if (len == 0) len = 1;
                                shots[k] = (shot_t){sx * 16, sy * 16, tdx * 4 * 16 / len, tdy * 4 * 16 / len, SH_FIREBALL, 1};
                                break;
                            }
                    }
                    e->phase++;
                    e->cool = 60;
                }
            } else {
                e->x += e->dir * 6;
                if (!e->hit_once && overlap(hx, hy, HERO_W, HERO_H, e->x, e->y, e->w, e->h)) {
                    hit_hero(2);
                    e->hit_once = 1;
                }
                e->timer--;
                if (e->timer <= 0) { e->state = 0; e->cool = 50; }
            }
            if (e->x < 0) e->x = 0;
            if (e->x > level_len - e->w) e->x = level_len - e->w;
        }
    }
}

// ---- Shots ------------------------------------------------------------------

static void update_shots(void) {
    for (int i = 0; i < MAX_SHOT; i++) {
        shot_t *s = &shots[i];
        if (!s->on) continue;
        s->x += s->vx;
        s->y += s->vy;
        int px = s->x >> 4, py = s->y >> 4;   // px in world coordinates
        int sx = px - cam_x;
        if (px < -40 || px > level_len + 40 || py < -40 || py > GAME_H + 40) { s->on = 0; continue; }
        if (s->kind == SH_FIREBALL) {
            if (overlap(hx, hy, HERO_W, HERO_H, px - 8, py - 8, 16, 16)) {
                s->on = 0;
                hit_hero(2);
            }
            continue;
        }
        if (s->kind == SH_BREATH) {         // a blast of fire: burns every demon it passes over, once each
            if (--s->life <= 0) { s->on = 0; continue; }
            int bx = s->vx > 0 ? px : px - BREATH_LEN;
            for (int k = 0; k < n_enemies; k++) {
                enemy_t *e = &enemies[k];
                if (!e->alive || !e->active || (s->mask & (1u << k))) continue;
                if (overlap(bx, py - BREATH_H / 2, BREATH_LEN, BREATH_H, e->x, e->y, e->w, e->h)) {
                    s->mask |= 1u << k;
                    hurt_enemy(k, 1);
                }
            }
            continue;
        }
        // An arrow hits the first demon it reaches.
        for (int k = 0; k < n_enemies; k++) {
            enemy_t *e = &enemies[k];
            if (!e->alive || !e->active) continue;
            if (px >= e->x && px < e->x + e->w && py >= e->y && py < e->y + e->h) {
                s->on = 0;
                hurt_enemy(k, 2);
                break;
            }
        }
        (void)sx;
    }
}

// ---- Weapons ----------------------------------------------------------------

// The swing box in front of Veera, for the weapon in hand.
static void weapon_box(int *x, int *y, int *w, int *h, int *dmg) {
    switch (weapon) {
    case WP_GADA:    *w = 69; *h = 60; *y = hy;      *dmg = 3; break;
    case WP_TRISHUL: *w = 105; *h = 15; *y = hy + 21; *dmg = 1; break;
    default:         *w = 0;  *h = 0;  *y = 0;       *dmg = 0; break;
    }
    *x = facing > 0 ? hx + HERO_W : hx - *w;
}

static void swing_hits(void) {
    int x, y, w, h, dmg;
    weapon_box(&x, &y, &w, &h, &dmg);
    for (int i = 0; i < n_enemies; i++) {
        enemy_t *e = &enemies[i];
        if (!e->alive || !e->active || (melee_mask & (1u << i))) continue;
        if (overlap(x, y, w, h, e->x, e->y, e->w, e->h)) {
            melee_mask |= 1u << i;
            hurt_enemy(i, dmg);
        }
    }
}

// The Khanda breathes fire: a blast that flies out from the blade.
static void breathe_fire(void) {
    for (int k = 0; k < MAX_SHOT; k++)
        if (!shots[k].on) {
            int mouth = facing > 0 ? hx + HERO_W - 6 : hx + 6;
            shots[k] = (shot_t){mouth * 16, (hy + 22) * 16, facing * BREATH_SPEED * 16, 0, SH_BREATH, 1, BREATH_TICKS, 0};
            return;
        }
}

static void shoot_arrow(void) {
    for (int k = 0; k < MAX_SHOT; k++)
        if (!shots[k].on) {
            shots[k] = (shot_t){(hx + HERO_W) * 16, (hy + 21) * 16, facing * 10 * 16, 0, SH_ARROW, 1};
            arrows--;
            bow_cool = 10;
            return;
        }
}

// ---- Levels and flow ---------------------------------------------------------

static void start_level(int n) {
    level = n;
    scene_start(n);
    const level_t *L = cur_level();
    level_len = L->length;
    n_enemies = 0;
    for (int i = 0; i < MAX_SHOT; i++) shots[i].on = 0;
    for (int i = 0; i < L->n_spawn; i++) add_enemy(L->spawn[i].kind, L->spawn[i].x);
    hearts = HEARTS_MAX;
    hurt_inv = 0;
    hx = 40;
    hy = GROUND_Y - HERO_H;
    vy = 0;
    facing = 1;
    roll_t = roll_cool = 0;
    melee_t = melee_cool = 0;
    melee_mask = 0;
    bow_cool = 0;
    arrows = ARROWS_START;
    weapon = (weapon_t)(n - 1);     // the newest weapon is in hand
    cam_x = 0;
    state = ST_PLAY;
}

static int weapons_unlocked(void) { return level; }

// Ends the level once every demon is down: the boss on level 4, the rest on the others.
static void check_level_clear(void) {
    for (int i = 0; i < n_enemies; i++) if (enemies[i].alive) return;
    if (level == N_LEVELS) state = ST_WIN;
    else {
        state = ST_BANNER;
        banner_timer = BANNER_TICKS;
    }
}

static void update_camera(void) {
    cam_x = imax(0, imin(level_len - GAME_W, hx + HERO_W / 2 - CAM_LEAD));
}

static void update_play(uint8_t held, uint8_t pressed) {
    // Run, or roll when rolling.
    if (roll_t > 0) {
        roll_t--;
        hx += facing * ROLL_SPEED;
    } else {
        if (held & JOY_LEFT) { hx -= HERO_RUN; facing = -1; }
        if (held & JOY_RIGHT) { hx += HERO_RUN; facing = 1; }
    }
    hx = imax(0, imin(level_len - HERO_W, hx));

    // Jump, roll.
    if ((pressed & JOY_UP) && vy == 0 && roll_t == 0) vy = JUMP_V;
    if (roll_cool > 0) roll_cool--;
    if ((pressed & JOY_DOWN) && vy == 0 && roll_t == 0 && roll_cool == 0) {
        roll_t = ROLL_TICKS;
        roll_cool = ROLL_COOL;
    }

    // SET switches weapon, among the ones unlocked so far.
    if (pressed & JOY_SET) weapon = (weapon_t)((weapon + 1) % weapons_unlocked());

    // MID attacks with the weapon in hand.
    if (melee_cool > 0) melee_cool--;
    if (bow_cool > 0) bow_cool--;
    if (melee_t > 0) {
        melee_t--;
        swing_hits();
    }
    if (pressed & JOY_MID) {
        if (weapon == WP_DHANUSH) {
            if (arrows > 0 && bow_cool == 0) shoot_arrow();
        } else if (weapon == WP_KHANDA) {
            if (melee_cool == 0) { breathe_fire(); melee_cool = 20; }
        } else if (melee_cool == 0) {
            melee_t = weapon == WP_GADA ? 12 : weapon == WP_TRISHUL ? 10 : 8;
            melee_cool = weapon == WP_GADA ? 30 : weapon == WP_TRISHUL ? 18 : 14;
            melee_mask = 0;
            swing_hits();
        }
    }

    if (hurt_inv > 0) hurt_inv--;
    land_hero();
    update_enemies();
    update_shots();
    update_camera();
    if (state == ST_PLAY) check_level_clear();
}

void game_update(uint8_t held, uint8_t pressed) {
    ticks++;
    if (pressed & JOY_RESET) {
        if (state == ST_PLAY) { state = ST_CONFIRM; return; }   // ask first: RST again resets, SET goes back
        game_init();
        return;
    }
    scene_update();
    int lit = state != ST_TITLE && state != ST_WIN;
    fx_update(cam_x, lit ? level_torches[level - 1] : 0, lit ? level_n_torches[level - 1] : 0);
    int shooting = 0;
    for (int i = 0; i < MAX_SHOT; i++) shooting |= shots[i].on;
    int breathing = 0;
    for (int i = 0; i < MAX_SHOT; i++) breathing |= shots[i].on && shots[i].kind == SH_BREATH;
    fx_want(FX_BREATH, breathing || (state == ST_PLAY && weapon == WP_KHANDA));
    fx_want(FX_TORNADO, state == ST_PLAY && weapon == WP_GADA);
    fx_want(FX_JET, state == ST_PLAY && weapon == WP_TRISHUL);
    fx_want(FX_BOLT, shooting);
    switch (state) {
    case ST_TITLE:
        if (pressed & JOY_SET) {
            score = 0;
            start_level(1);
        }
        break;
    case ST_PLAY:
        update_play(held, pressed);
        break;
    case ST_CONFIRM:
        if (pressed & JOY_SET) state = ST_PLAY;
        break;
    case ST_BANNER:
        if (--banner_timer <= 0) start_level(level + 1);
        break;
    case ST_DEAD:
        if (pressed & JOY_MID) start_level(level);   // try again, score kept
        break;
    case ST_WIN:
        if (pressed & JOY_MID) game_init();
        break;
    }
}

void game_init(void) {
    fx_init();
    scene_reset();
    state = ST_TITLE;
    level = 1;
    score = 0;
    hearts = HEARTS_MAX;
    hurt_inv = 0;
    hx = 40;
    hy = GROUND_Y - HERO_H;
    vy = 0;
    facing = 1;
    weapon = WP_KHANDA;
    arrows = ARROWS_START;
    n_enemies = 0;
    for (int i = 0; i < MAX_SHOT; i++) shots[i].on = 0;
    banner_timer = 0;
    cam_x = 0;
    level_len = levels[0].length;
}

// ---- Draw ------------------------------------------------------------------

static void draw_world_background(void) {
    const level_t *L = cur_level();
    scene_draw(strip, strip_y0, strip_rows, cam_x);
    fill(0, GROUND_Y, GAME_W, GROUND_BAND, scene_shade(L->band));
    fill(0, GROUND_Y, GAME_W, 3, scene_shade(L->band_line));
}


static void draw_ledges(void) {
    for (int i = 1; i < surface_count(); i++) {
        surface_t s = surface_at(i);
        for (int x = s.x0; x < s.x1; x += 44)
            spr(va_platform, VA_PLATFORM_W, VA_PLATFORM_H, x - cam_x, s.top, imin(44, s.x1 - x), 13, 0);
    }
}

static void draw_veera(void) {
    if (hurt_inv && ((hurt_inv >> 2) & 1)) return;      // blink after a hit
    if (roll_t > 0) {                                    // rolled up into a ball
        disc(hx - cam_x + 18, hy + 33, 21, COL_VEERA);
        return;
    }
    // The picture is 72 px, with its feet on the bottom of the hitbox. It shows all four weapons.
    spr(va_veera, VA_VEERA_W, VA_VEERA_H, hx - 18 - cam_x, hy + HERO_H - 72, 72, 72, facing < 0);
    if (melee_t > 0) {                                   // the swing
        int fx_x = (facing > 0 ? hx + HERO_W - 6 : hx + 6) - cam_x;   // the front of the hero
        switch (weapon) {
        case WP_GADA:    fx_draw(FX_TORNADO, strip, strip_y0, strip_rows, fx_x + facing * 30, hy + HERO_H, facing, 0.55f); break; // a fire tornado where it lands
        case WP_TRISHUL: fx_draw(FX_JET, strip, strip_y0, strip_rows, fx_x, hy + 28, facing, 0.7f); break;         // a jet from the spear tip
        default: break;
        }
    }
}

static void draw_enemy(const enemy_t *e) {
    int sx = e->x - cam_x;
    switch (e->kind) {
    case EN_IMP:   spr(va_imp, VA_IMP_W, VA_IMP_H, sx - 12, e->y - 21, 54, 54, e->dir < 0); break;
    case EN_BRUTE: spr(va_brute, VA_BRUTE_W, VA_BRUTE_H, sx - 15, e->y - 18, 90, 90, e->dir < 0); break;
    case EN_BAT:   spr(va_bat_spirit, VA_BAT_SPIRIT_W, VA_BAT_SPIRIT_H, sx - 9, e->y - 33, 60, 60, 0); break;
    case EN_BOSS:  spr(va_mahasura, VA_MAHASURA_W, VA_MAHASURA_H, sx - 30, e->y - 45, 180, 180, e->dir < 0); break;
    }
}

static void draw_enemies(void) {
    for (int i = 0; i < n_enemies; i++)
        if (enemies[i].alive && enemies[i].active) draw_enemy(&enemies[i]);
}

static void draw_shots(void) {
    for (int i = 0; i < MAX_SHOT; i++) {
        shot_t *s = &shots[i];
        if (!s->on) continue;
        int px = (s->x >> 4) - cam_x, py = s->y >> 4;
        if (s->kind == SH_BREATH) fx_draw(FX_BREATH, strip, strip_y0, strip_rows, px, py, s->vx, BREATH_SCALE);
        else fx_draw(FX_BOLT, strip, strip_y0, strip_rows, px, py, s->vx, 0.4f);   // a fireball for an arrow, and for the demons' shots
    }
}

// A solid heart in one colour, 18 x 16 pixels: a 9 x 8 picture drawn double size.
static void heart(int x, int y, uint16_t c) {
    static const uint16_t rows[8] = {0x0C6, 0x1EF, 0x1FF, 0x1FF, 0x0FE, 0x07C, 0x038, 0x010};   // bit 8 is the left column
    for (int r = 0; r < 8; r++)
        for (int k = 0; k < 9; k++)
            if (rows[r] >> (8 - k) & 1) fill(x + k * 2, y + r * 2, 2, 2, c);
}

static void draw_hud(void) {
    char buf[40];
    fill(0, 0, GAME_W, HUD_H, COL_HUD);
    // Hearts, solid red: lost ones are dark.
    for (int i = 0; i < HEARTS_MAX; i++)
        heart(8 + i * 24, 4, i < hearts ? COL_RED : COL_HEART_OFF);
    // The weapon and the arrows, on the right.
    static const char *wname[N_WEAPONS] = {"KHANDA", "DHANUSH", "GADA", "TRISHUL"};
    text_right(472, 7, wname[weapon], COL_TEXT, 2);
    if (weapon == WP_DHANUSH) {
        snprintf(buf, sizeof buf, "ARROWS %d", arrows);
        text_right(472, 23, buf, COL_DIM, 1);
    }
    // The score and the level, on the second row.
    snprintf(buf, sizeof buf, "SCORE %d", score);
    text(8, 24, buf, COL_GOLD, 1);
    snprintf(buf, sizeof buf, "L%d %s", level, cur_level()->name);
    text_centred(24, buf, COL_DIM, 1);
}

static void draw_title(void) {
    spr(va_story_picture, VA_STORY_PICTURE_W, VA_STORY_PICTURE_H, 0, 0, 480, 320, 0);
    fill(0, 236, GAME_W, 84, COL_BLACK);               // everything sits below the hero's face
    text_centred(240, "VEERA", COL_GOLD, 3);
    text_centred(265, "DEMON REALM", COL_GOLD, 3);
    if ((ticks / 15) & 1) text_centred(296, "SET TO START", COL_TEXT, 2);
}

static void draw_victory(void) {
    char buf[32];
    spr(va_story_picture, VA_STORY_PICTURE_W, VA_STORY_PICTURE_H, 0, 0, 480, 320, 0);
    fill(90, 236, 300, 72, COL_BLACK);
    text_centred(244, "THE DEMON REALM IS FREE", COL_TEXT, 2);
    snprintf(buf, sizeof buf, "SCORE %d", score);
    text_centred(270, buf, COL_GOLD, 3);
}

void game_draw(uint16_t *buf, int y0, int rows) {
    strip = buf;
    strip_y0 = y0;
    strip_rows = rows;

    if (state == ST_TITLE) {
        draw_title();
        return;
    }
    if (state == ST_WIN) {
        draw_victory();
        return;
    }

    fill(0, strip_y0, GAME_W, strip_rows, COL_HUD);
    draw_world_background();
    draw_ledges();
    fx_draw_torches(strip, strip_y0, strip_rows, cam_x, TORCH_FEET, TORCH_SCALE);
    draw_enemies();
    draw_shots();
    draw_veera();
    draw_hud();

    if (state == ST_DEAD) {
        fill(60, 120, 360, 80, COL_BLACK);
        frame(60, 120, 360, 80, 2, COL_RED);
        text_centred(136, "DEFEATED", COL_RED, 3);
        text_centred(172, "MID TRY AGAIN", COL_GOLD, 2);
    }
    if (state == ST_CONFIRM) {
        char tmp[32];
        fill(60, 100, 360, 120, COL_BLACK);
        frame(60, 100, 360, 120, 2, COL_RED);
        text_centred(112, "RESET THE GAME", COL_RED, 3);
        snprintf(tmp, sizeof tmp, "SCORE %d", score);
        text_centred(144, tmp, COL_GOLD, 3);
        text_centred(180, "RST AGAIN TO RESET", COL_TEXT, 1);
        text_centred(196, "SET TO GO BACK", COL_TEXT, 1);
    }
    if (state == ST_BANNER) {
        char tmp[32];
        fill(60, 120, 360, 80, COL_BLACK);
        frame(60, 120, 360, 80, 2, COL_GOLD);
        snprintf(tmp, sizeof tmp, "LEVEL %d CLEAR", level);
        text_centred(134, tmp, COL_TEXT, 3);
        snprintf(tmp, sizeof tmp, "NEXT: %s", levels[level].name);
        text_centred(170, tmp, COL_GOLD, 2);
    }
}

// ---- Art notes --------------------------------------------------------------
// When the art is ready, the picture for each sprite goes through the project's converter,
// and the drawing functions above switch from rectangles to spr(). The sizes are in the
// brief: Veera, Mahasura, Imp, Brute and Bat Spirit at 140 x 140, the platform at 44 x 13,
// the background at 480 x 96 and the story picture at 480 x 320.
