#include "game.h"

#include <string.h>

#include "font5x7.h"
#define RGB(r, g, b) RGB565(r, g, b)

// The strip being drawn right now. put() and fill() ignore pixels outside it.
static uint16_t *strip;
static int strip_y0, strip_rows;

static void fill(int x, int y, int w, int h, uint16_t c) {
    int x1 = x + w, y1 = y + h;
    if (x < 0) x = 0;
    if (x1 > GAME_W) x1 = GAME_W;
    if (y < strip_y0) y = strip_y0;
    if (y1 > strip_y0 + strip_rows) y1 = strip_y0 + strip_rows;
    for (int yy = y; yy < y1; yy++)
        for (int xx = x; xx < x1; xx++) strip[(yy - strip_y0) * GAME_W + xx] = c;
}

// Filled circle, drawn as one horizontal span per row.
static void disc(int cx, int cy, int r, uint16_t c) {
    for (int dy = -r; dy <= r; dy++) {
        int y = cy + dy;
        if (y < strip_y0 || y >= strip_y0 + strip_rows) continue;
        int dx = 0;
        while ((dx + 1) * (dx + 1) + dy * dy <= r * r) dx++;
        fill(cx - dx, y, 2 * dx + 1, 1, c);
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

static void number(int x, int y, int n, uint16_t c, int scale) {
    char b[12];
    int i = 11;
    b[i] = 0;
    do { b[--i] = (char)('0' + n % 10); n /= 10; } while (n);
    text(x, y, b + i, c, scale);
}

static uint32_t rng_state = 2463534242u;
__attribute__((unused)) static int rnd(int n) { // 0 .. n-1
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return (int)(rng_state % (uint32_t)n);
}

static void begin_strip(uint16_t *buf, int y0, int rows, uint16_t bg) {
    strip = buf;
    strip_y0 = y0;
    strip_rows = rows;
    for (int i = 0; i < rows * GAME_W; i++) buf[i] = bg;
}
#include "veera_art.h"

// Veera: Demon Realm. A side-scrolling action game in four levels, ending in a boss.
// LEFT/RIGHT run, UP jumps, DOWN rolls (you can't be hurt mid-roll), MID attacks,
// SET switches weapon (a new weapon unlocks each level), RST goes back to the title.

#define GROUND 250
#define MAX_EN 8
#define MAX_PR 10
#define MAX_PA 28
#define MAX_PK 4
#define MAX_SP 16

enum { S_TITLE, S_INTRO, S_PLAY, S_CLEAR, S_DEAD, S_WON };
enum { E_IMP, E_BRUTE, E_BAT, E_BOSS };
enum { W_KHANDA, W_BOW, W_GADA, W_TRISHUL, N_WEAPONS };

typedef struct { const char *name; int dmg, reach, cd, anim, hit, kb; } weapon_t;
static const weapon_t WEAPON[N_WEAPONS] = {
    {"KHANDA", 2, 46, 14, 10, 4, 6},
    {"DHANUSH", 2, 0, 16, 12, 6, 3},
    {"GADA", 5, 44, 26, 18, 10, 14},
    {"TRISHUL", 3, 74, 18, 12, 5, 8},
};

typedef struct { int hp, w, h, speed, reach, windup, cd, dmg, score; } etype_t;
static const etype_t ETYPE[4] = {
    {3, 16, 22, 3, 20, 6, 24, 1, 10},   // imp
    {10, 28, 36, 1, 36, 16, 36, 2, 30}, // brute
    {2, 18, 12, 2, 14, 0, 40, 1, 15},   // bat
    {40, 50, 56, 1, 50, 20, 40, 3, 500}, // boss
};

typedef struct { int on, type, x, y, hp, face, state, t, cd, flash, stun, kx, shown; } enemy_t;
typedef struct { int on, x, y, vx, dmg, enemy; } proj_t;
typedef struct { int on, x, y, vx, vy, life; uint16_t col; } part_t;
typedef struct { int on, x, kind; } pick_t;
typedef struct { int trig, type, side; } spawn_t;

static const spawn_t SP0[] = {{120, E_IMP, 0}, {260, E_IMP, 0}, {380, E_IMP, 1}, {520, E_IMP, 0}, {600, E_IMP, 0},
                              {760, E_BRUTE, 0}, {900, E_IMP, 0}, {900, E_IMP, 1}, {1040, E_BRUTE, 0}};
static const spawn_t SP1[] = {{100, E_IMP, 0}, {240, E_BAT, 0}, {300, E_BAT, 1}, {460, E_IMP, 0}, {560, E_BRUTE, 0},
                              {700, E_BAT, 0}, {760, E_IMP, 1}, {900, E_BRUTE, 0}, {1040, E_BAT, 0}, {1100, E_IMP, 0}, {1200, E_BRUTE, 1}};
static const spawn_t SP2[] = {{100, E_BRUTE, 0}, {220, E_BAT, 0}, {300, E_BAT, 1}, {420, E_IMP, 0}, {420, E_IMP, 1},
                              {560, E_BRUTE, 0}, {680, E_BAT, 0}, {760, E_BRUTE, 1}, {900, E_IMP, 0}, {960, E_BAT, 1},
                              {1100, E_BRUTE, 0}, {1160, E_BRUTE, 1}};
static const spawn_t SP3[] = {{100, E_IMP, 0}, {160, E_IMP, 1}, {320, E_BRUTE, 0}, {480, E_BAT, 0}, {700, E_BOSS, 0}};

typedef struct { const char *name; int len, n; const spawn_t *sp; uint8_t s0[3], s1[3], far[3], mid[3], gr[3], grt[3]; int style; } level_t;
static const level_t LEVELS[4] = {
    {"JUNGLE RUINS", 1400, 9, SP0, {90, 170, 230}, {250, 220, 150}, {70, 130, 110}, {30, 90, 50}, {70, 50, 30}, {60, 150, 60}, 0},
    {"SUN TEMPLE", 1500, 11, SP1, {250, 130, 70}, {255, 220, 120}, {170, 90, 70}, {130, 60, 50}, {120, 80, 50}, {200, 150, 80}, 1},
    {"SHADOW CAVES", 1500, 12, SP2, {20, 10, 40}, {70, 20, 60}, {50, 30, 70}, {35, 25, 55}, {40, 30, 45}, {120, 50, 130}, 2},
    {"ASURA COURT", 1000, 5, SP3, {40, 0, 10}, {140, 20, 20}, {90, 20, 30}, {60, 15, 25}, {50, 25, 30}, {200, 60, 40}, 3},
};

static const int SIN24[24] = {0, 17, 32, 45, 55, 62, 64, 62, 55, 45, 32, 17, 0, -17, -32, -45, -55, -62, -64, -62, -55, -45, -32, -17};
static int sn(int deg) { return SIN24[(((deg % 360) + 360) % 360) / 15]; }
static int iabs(int v) { return v < 0 ? -v : v; }

static enemy_t en[MAX_EN];
static proj_t pr[MAX_PR];
static part_t pa[MAX_PA];
static pick_t pk[MAX_PK];
static uint8_t spawned[MAX_SP];

static int state, level, ticks, timer, cam, shake, shx, shy, flash_ammo, weapon_show;
static int p_x, p_y, p_vy, p_face, p_hp, p_atk, p_cd, p_roll, p_inv, p_stun, p_kx, p_walk, p_moving, p_weapon, p_ammo, unlocked;
static int score, best, kills, boss_dead;

static void sparks(int x, int y, int n, uint16_t col) {
    for (int i = 0; i < MAX_PA && n > 0; i++) {
        if (pa[i].on) continue;
        pa[i] = (part_t){1, x, y, rnd(9) - 4, -rnd(6) - 1, 10 + rnd(8), col};
        n--;
    }
}

static void begin_level(int l) {
    level = l;
    memset(en, 0, sizeof en); memset(pr, 0, sizeof pr); memset(pa, 0, sizeof pa);
    memset(pk, 0, sizeof pk); memset(spawned, 0, sizeof spawned);
    p_x = 50; p_y = GROUND; p_vy = 0; p_face = 1; p_atk = p_cd = p_roll = p_inv = p_stun = p_kx = 0;
    cam = 0; shake = 0; boss_dead = 0;
    unlocked = (1 << (l + 1)) - 1;
    if (!(unlocked & (1 << p_weapon))) p_weapon = 0;
    p_ammo += 10;
    if (p_ammo > 40) p_ammo = 40;
    state = S_INTRO;
    timer = 90;
}

static void new_game(void) {
    p_hp = 10; score = 0; kills = 0; p_weapon = 0; p_ammo = 10;
    begin_level(0);
}

void game_init(void) {
    state = S_TITLE;
    p_weapon = 0;
    for (int i = 0; i < MAX_PA; i++) pa[i].on = 0;
}

static void hurt_player(int dmg, int dir) {
    if (p_inv > 0 || p_roll > 0 || state != S_PLAY) return;
    p_hp -= dmg;
    p_inv = 40; p_stun = 8; p_kx = dir * 6; p_atk = 0;
    shake = 6;
    sparks(p_x, p_y - 24, 8, RGB(255, 60, 60));
    if (p_hp <= 0) {
        p_hp = 0; state = S_DEAD; timer = 0;
        if (score > best) best = score;
    }
}

static void kill_enemy(enemy_t *e) {
    const etype_t *t = &ETYPE[e->type];
    e->on = 0;
    score += t->score; kills++;
    sparks(e->x, e->y - t->h / 2, e->type == E_BOSS ? 28 : 12, e->type == E_IMP ? RGB(255, 80, 60) : RGB(200, 120, 255));
    shake = e->type == E_BOSS ? 20 : 4;
    if (e->type == E_BOSS) { boss_dead = 1; timer = 0; return; }
    int r = rnd(10);
    if (r < 2 || r < 4) {
        for (int i = 0; i < MAX_PK; i++)
            if (!pk[i].on) { pk[i] = (pick_t){1, e->x, r < 2 ? 0 : 1}; break; }
    }
}

static void hit_enemy(enemy_t *e, int dmg, int kb, int dir) {
    e->hp -= dmg; e->flash = 4; e->shown = 60;
    if (e->type != E_BOSS) { e->stun = kb > 10 ? 12 : 6; e->kx = dir * kb; if (e->state == 1) e->state = 0; }
    sparks(e->x, e->y - ETYPE[e->type].h / 2, 5, RGB(255, 230, 120));
    if (e->hp <= 0) kill_enemy(e);
}

static void spawn_enemy(int type, int side) {
    for (int i = 0; i < MAX_EN; i++) {
        if (en[i].on) continue;
        const etype_t *t = &ETYPE[type];
        int x = (side == 1 && cam > 0) ? cam - 30 : cam + GAME_W + 30;
        en[i] = (enemy_t){1, type, x, type == E_BAT ? 150 + rnd(60) : GROUND, t->hp, -1, 0, 0, 30, 0, 0, 0, 0};
        return;
    }
}

static int alive(void) {
    int n = 0;
    for (int i = 0; i < MAX_EN; i++) n += en[i].on;
    return n;
}

static void melee(void) {
    const weapon_t *w = &WEAPON[p_weapon];
    int x0 = p_face > 0 ? p_x : p_x - w->reach, x1 = x0 + w->reach;
    int top = p_weapon == W_TRISHUL ? p_y - 32 : p_y - 42, bot = p_weapon == W_TRISHUL ? p_y - 12 : p_y;
    for (int i = 0; i < MAX_EN; i++) {
        enemy_t *e = &en[i];
        if (!e->on) continue;
        const etype_t *t = &ETYPE[e->type];
        if (e->x + t->w / 2 > x0 && e->x - t->w / 2 < x1 && e->y > top && e->y - t->h < bot)
            hit_enemy(e, w->dmg, w->kb, p_face);
    }
    if (p_weapon == W_GADA) shake = 5;
}

static void shoot(void) {
    for (int i = 0; i < MAX_PR; i++)
        if (!pr[i].on) { pr[i] = (proj_t){1, p_x + p_face * 14, p_y - 26, p_face * 14, WEAPON[W_BOW].dmg, 0}; return; }
}

static void update_player(uint8_t held, uint8_t pressed) {
    const weapon_t *w = &WEAPON[p_weapon];
    int ground = p_y >= GROUND;
    p_moving = 0;
    if (p_inv > 0) p_inv--;
    if (p_cd > 0) p_cd--;

    if (p_stun > 0) {
        p_stun--; p_x += p_kx; p_kx = p_kx * 2 / 3;
    } else if (p_roll > 0) {
        p_roll--; p_x += p_face * 8; p_moving = 1;
    } else {
        int speed = p_atk ? (p_weapon == W_GADA ? 0 : 1) : 4;
        if (held & JOY_LEFT) { p_x -= speed; if (!p_atk) p_face = -1; p_moving = speed > 1; }
        if (held & JOY_RIGHT) { p_x += speed; if (!p_atk) p_face = 1; p_moving = speed > 1; }
        if (!p_atk) {
            if ((pressed & JOY_UP) && ground) p_vy = -16;
            if ((pressed & JOY_DOWN) && ground) { p_roll = 12; if (p_inv < 14) p_inv = 14; }
            if (pressed & JOY_SET) {
                do p_weapon = (p_weapon + 1) % N_WEAPONS; while (!(unlocked & (1 << p_weapon)));
                weapon_show = 45;
            }
            if ((pressed & JOY_MID) && p_cd == 0) {
                if (p_weapon == W_BOW && p_ammo <= 0) flash_ammo = 30;
                else p_atk = 1;
            }
        }
    }
    if (p_atk) {
        if (p_atk == w->hit) {
            if (p_weapon == W_BOW) { p_ammo--; shoot(); } else melee();
        }
        if (++p_atk > w->anim) { p_atk = 0; p_cd = w->cd - w->anim > 0 ? w->cd - w->anim : 0; }
    }
    if (p_y < GROUND || p_vy < 0) {
        p_y += p_vy; p_vy += 2;
        if (p_y >= GROUND) { p_y = GROUND; p_vy = 0; }
    }
    if (p_moving) p_walk++;
    int len = LEVELS[level].len;
    if (p_x < 12) p_x = 12;
    if (p_x > len - 12) p_x = len - 12;
    int target = p_x - GAME_W / 2;
    if (target < 0) target = 0;
    if (target > len - GAME_W) target = len - GAME_W;
    cam += (target - cam) / 4;
    if (weapon_show > 0) weapon_show--;
    if (flash_ammo > 0) flash_ammo--;
}

static void update_enemy(enemy_t *e) {
    const etype_t *t = &ETYPE[e->type];
    int dx = p_x - e->x, dist = iabs(dx);
    if (e->flash > 0) e->flash--;
    if (e->shown > 0) e->shown--;
    e->t++;
    if (e->stun > 0) { e->stun--; e->x += e->kx; e->kx = e->kx * 2 / 3; return; }
    if (e->cd > 0) e->cd--;
    int towards = dx > 0 ? 1 : -1;
    int vert_ok = p_y > e->y - 42 && p_y - 40 < e->y;

    if (e->type == E_BAT) {
        e->face = towards;
        e->x += towards * t->speed;
        int phase = (e->t * 3) % 120;
        int tri = phase < 60 ? phase : 120 - phase;
        e->y = 130 + tri * 2;
        if (e->cd == 0 && dist < 18 && iabs((e->y - 6) - (p_y - 20)) < 24) { hurt_player(t->dmg, towards); e->cd = t->cd; }
        return;
    }
    if (e->type == E_BOSS) {
        int fast = e->hp < 20;
        if (e->state == 0) {
            e->face = towards;
            e->x += towards * (fast ? 2 : 1);
            if (e->t >= (fast ? 40 : 60)) { e->t = 0; e->state = dist > 170 ? 3 : 1; }
        } else if (e->state == 1) { // wind-up
            if (e->t >= t->windup) { e->t = 0; e->state = 2; e->kx = e->face * 9; }
        } else if (e->state == 2) { // dash
            e->x += e->kx;
            if (e->cd == 0 && dist < 44 && vert_ok) { hurt_player(t->dmg, e->face); e->cd = 20; }
            if (e->t > 16) { e->t = 0; e->state = 0; }
        } else { // cast fireballs
            if (e->t == 18 || e->t == 28)
                for (int i = 0; i < MAX_PR; i++)
                    if (!pr[i].on) { pr[i] = (proj_t){1, e->x + e->face * 30, e->y - 30, e->face * 7, 2, 1}; break; }
            if (e->t > 36) { e->t = 0; e->state = 0; }
        }
        if (e->x < 40) e->x = 40;
        if (e->x > LEVELS[level].len - 40) e->x = LEVELS[level].len - 40;
        return;
    }
    // imp and brute
    if (e->state == 0) {
        e->face = towards;
        if (dist > t->reach - 4) { e->x += towards * t->speed; }
        else if (e->cd == 0 && vert_ok) { e->state = 1; e->t = 0; }
    } else if (e->t >= t->windup) {
        if (dist < t->reach + 8 && vert_ok) hurt_player(t->dmg, e->face);
        e->state = 0; e->cd = t->cd; e->t = 0;
    }
}

void game_update(uint8_t held, uint8_t pressed) {
    ticks++;
    if (pressed & JOY_RESET) { game_init(); return; }
    if (shake > 0) { shake--; shx = rnd(5) - 2; shy = rnd(5) - 2; } else shx = shy = 0;
    for (int i = 0; i < MAX_PA; i++) {
        if (!pa[i].on) continue;
        pa[i].x += pa[i].vx; pa[i].y += pa[i].vy; pa[i].vy += 1;
        if (--pa[i].life <= 0) pa[i].on = 0;
    }

    if (state == S_TITLE) { if (pressed & JOY_MID) { rng_state ^= (uint32_t)ticks * 2654435761u; new_game(); } return; }
    if (state == S_INTRO) { if (--timer <= 0 || (pressed & JOY_MID)) state = S_PLAY; return; }
    if (state == S_CLEAR) {
        if (pressed & JOY_MID) { if (level == 3) { state = S_WON; } else { p_hp = p_hp + 4 > 10 ? 10 : p_hp + 4; begin_level(level + 1); } }
        return;
    }
    if (state == S_DEAD || state == S_WON) {
        if (pressed & JOY_MID) { if (state == S_WON) game_init(); else { p_hp = 10; p_ammo = 10; begin_level(level); } }
        return;
    }

    update_player(held, pressed);

    const level_t *lv = &LEVELS[level];
    for (int i = 0; i < lv->n; i++)
        if (!spawned[i] && p_x >= lv->sp[i].trig) { spawned[i] = 1; spawn_enemy(lv->sp[i].type, lv->sp[i].side); }
    for (int i = 0; i < MAX_EN; i++) if (en[i].on) update_enemy(&en[i]);

    for (int i = 0; i < MAX_PR; i++) {
        proj_t *p = &pr[i];
        if (!p->on) continue;
        p->x += p->vx;
        if (p->x < cam - 40 || p->x > cam + GAME_W + 40) { p->on = 0; continue; }
        if (p->enemy) {
            if (iabs(p->x - p_x) < 10 && p->y > p_y - 42 && p->y < p_y) { hurt_player(p->dmg, p->vx > 0 ? 1 : -1); p->on = 0; }
        } else {
            for (int j = 0; j < MAX_EN; j++) {
                enemy_t *e = &en[j];
                if (!e->on) continue;
                const etype_t *t = &ETYPE[e->type];
                if (iabs(p->x - e->x) < t->w / 2 + 4 && p->y > e->y - t->h && p->y < e->y + 4) { hit_enemy(e, p->dmg, WEAPON[W_BOW].kb, p->vx > 0 ? 1 : -1); p->on = 0; break; }
            }
        }
    }
    for (int i = 0; i < MAX_PK; i++) {
        if (!pk[i].on || iabs(pk[i].x - p_x) > 16 || p_y < GROUND - 30) continue;
        pk[i].on = 0;
        if (pk[i].kind == 0) { p_hp = p_hp + 3 > 10 ? 10 : p_hp + 3; sparks(p_x, p_y - 20, 8, RGB(255, 120, 160)); }
        else { p_ammo += 10; if (p_ammo > 40) p_ammo = 40; sparks(p_x, p_y - 20, 8, RGB(255, 240, 150)); }
    }

    int all_spawned = 1;
    for (int i = 0; i < lv->n; i++) all_spawned &= spawned[i];
    if (state == S_PLAY && all_spawned && alive() == 0 && (level < 3 || boss_dead) && (p_x > lv->len - 120 || level == 3)) {
        if (level < 3 || ++timer > 60) { state = S_CLEAR; if (level == 3) state = S_WON; if (score > best) best = score; }
    }
}

// ---------------------------------------------------------------- drawing (sprites from art/export.py)

static int ox, oy;

// Draws sprite `id` with its anchor at (ax, ay), mirrored if `flip`, or as a white silhouette if `white`.
static void blit(int id, int ax, int ay, int flip, int white) {
    const spr_t *s = &SPR[id];
    int x0 = ax - (flip ? s->w - 1 - s->ox : s->ox), y0 = ay - s->oy;
    int ys = y0 > strip_y0 ? y0 : strip_y0;
    int ye = y0 + s->h < strip_y0 + strip_rows ? y0 + s->h : strip_y0 + strip_rows;
    for (int y = ys; y < ye; y++) {
        const uint8_t *row = s->px + (y - y0) * s->w;
        uint16_t *dst = strip + (y - strip_y0) * GAME_W;
        for (int i = 0; i < s->w; i++) {
            uint8_t v = row[flip ? s->w - 1 - i : i];
            int x = x0 + i;
            if (v && x >= 0 && x < GAME_W) dst[x] = white ? 0xFFFF : ART_PAL[v];
        }
    }
}

// A full-width scrolling layer that wraps every 480 pixels (its top edge at y).
static void layer(int id, int scroll, int y) {
    const spr_t *s = &SPR[id];
    int ys = y > strip_y0 ? y : strip_y0;
    int ye = y + s->h < strip_y0 + strip_rows ? y + s->h : strip_y0 + strip_rows;
    for (int yy = ys; yy < ye; yy++) {
        const uint8_t *row = s->px + (yy - y) * s->w;
        uint16_t *dst = strip + (yy - strip_y0) * GAME_W;
        int sx = scroll % s->w;
        for (int x = 0; x < GAME_W; x++) {
            uint8_t v = row[sx];
            if (v) dst[x] = ART_PAL[v];
            if (++sx == s->w) sx = 0;
        }
    }
}

static void shadow(int cx, int w) {
    for (int y = GROUND + 2 + oy; y < GROUND + 5 + oy; y++) {
        if (y < strip_y0 || y >= strip_y0 + strip_rows) continue;
        for (int x = cx - w / 2; x < cx + w / 2; x++)
            if (x >= 0 && x < GAME_W) strip[(y - strip_y0) * GAME_W + x] = (strip[(y - strip_y0) * GAME_W + x] >> 1) & 0x7BEF;
    }
}

// The art header lists each level's sky, far, mid and ground sprites together, so look them up by level.
static const int SKY_ID[4] = {SPR_SKY_0, SPR_SKY_1, SPR_SKY_2, SPR_SKY_3};
static const int FAR_ID[4] = {SPR_FAR_0, SPR_FAR_1, SPR_FAR_2, SPR_FAR_3};
static const int MID_ID[4] = {SPR_MID_0, SPR_MID_1, SPR_MID_2, SPR_MID_3};
static const int GROUND_ID[4] = {SPR_GROUND_0, SPR_GROUND_1, SPR_GROUND_2, SPR_GROUND_3};

static void draw_background(void) {
    const spr_t *sky = &SPR[SKY_ID[level]], *gr = &SPR[GROUND_ID[level]];
    for (int y = strip_y0; y < strip_y0 + strip_rows && y < GROUND; y++) {
        const uint8_t *row = sky->px + y * 4;
        uint16_t *dst = strip + (y - strip_y0) * GAME_W;
        for (int x = 0; x < GAME_W; x++) dst[x] = ART_PAL[row[x & 3]];
    }
    layer(FAR_ID[level], cam >> 2, GROUND - 150 + oy);
    layer(MID_ID[level], cam >> 1, GROUND - SPR[MID_ID[level]].h + oy);
    for (int y = strip_y0; y < strip_y0 + strip_rows; y++) {
        if (y < GROUND + oy) continue;
        int gy = y - GROUND - oy;
        if (gy >= gr->h) { strip[(y - strip_y0) * GAME_W] = 0; continue; }
        const uint8_t *row = gr->px + gy * gr->w;
        uint16_t *dst = strip + (y - strip_y0) * GAME_W;
        int sx = cam % gr->w;
        for (int x = 0; x < GAME_W; x++) { dst[x] = ART_PAL[row[sx]]; if (++sx == gr->w) sx = 0; }
    }
}

static const int ATK_BASE[N_WEAPONS] = {SPR_ATK_KHANDA_0, SPR_ATK_BOW_0, SPR_ATK_GADA_0, SPR_ATK_TRISHUL_0};
static const int ATK_N[N_WEAPONS] = {6, 4, 6, 4};

static void draw_hero(void) {
    int sx = p_x - cam + ox, fy = p_y + oy;
    shadow(sx, 20);
    if (p_inv > 0 && p_roll == 0 && ((p_inv / 3) & 1) && state == S_PLAY) return; // blink while hurt
    int id;
    if (state == S_DEAD) id = SPR_HERO_DEAD;
    else if (p_stun > 0) id = SPR_HERO_HURT;
    else if (p_roll > 0) { int f = (12 - p_roll) / 3; id = SPR_HERO_ROLL_0 + (f > 3 ? 3 : f); }
    else if (p_atk) {
        int n = ATK_N[p_weapon], f = (p_atk - 1) * n / WEAPON[p_weapon].anim;
        id = ATK_BASE[p_weapon] + (f >= n ? n - 1 : f);
    }
    else if (p_y < GROUND) id = SPR_HERO_JUMP_0 + (p_vy < 0 ? 0 : 1);
    else if (p_moving) id = SPR_HERO_RUN_0 + (p_walk / 2) % 6;
    else id = SPR_HERO_IDLE_0 + ((ticks / 15) & 1);
    blit(id, sx, fy, p_face < 0, 0);
}

static void draw_enemy(const enemy_t *e) {
    const etype_t *t = &ETYPE[e->type];
    int sx = e->x - cam + ox, fy = e->y + oy, ay = fy, id;
    if (sx < -80 || sx > GAME_W + 80) return;
    if (e->type == E_IMP)
        id = e->state == 1 ? SPR_IMP_WIND : e->cd > t->cd - 6 ? SPR_IMP_ATK_0 + (e->cd > t->cd - 3 ? 0 : 1) : SPR_IMP_WALK_0 + ((e->t / 4) & 3);
    else if (e->type == E_BRUTE)
        id = e->state == 1 ? SPR_BRUTE_WIND_0 + (e->t * 2 >= t->windup ? 1 : 0)
           : e->cd > t->cd - 8 ? SPR_BRUTE_SLAM_0 + (e->cd > t->cd - 4 ? 0 : 1) : SPR_BRUTE_WALK_0 + ((e->t / 5) & 3);
    else if (e->type == E_BAT) { id = SPR_BAT_0 + ((e->t / 3) & 3); ay = fy - 6; }
    else
        id = e->state == 1 ? SPR_BOSS_WIND_0 : e->state == 2 ? SPR_BOSS_DASH : e->state == 3 ? SPR_BOSS_CAST_0 + (e->t > 18 ? 1 : 0) : SPR_BOSS_WALK_0 + ((e->t / 6) & 3);
    if (e->type != E_BAT) shadow(sx, t->w + 8);
    blit(id, sx, ay, e->face < 0, e->flash > 0);
    if (e->shown > 0 && e->type != E_BOSS) {
        int w = t->w + 6;
        fill(sx - w / 2, fy - t->h - 14, w, 4, RGB(40, 0, 0));
        fill(sx - w / 2, fy - t->h - 14, w * e->hp / t->hp, 4, RGB(255, 60, 60));
    }
}

static void draw_hud(void) {
    fill(0, 0, GAME_W, 28, RGB(14, 10, 20));
    fill(0, 28, GAME_W, 2, RGB(90, 60, 40));
    for (int i = 0; i < 10; i++) fill(8 + i * 13, 8, 10, 12, i < p_hp ? RGB(255, 70, 90) : RGB(60, 30, 40));
    text(150, 7, WEAPON[p_weapon].name, RGB(255, 220, 120), 2);
    for (int i = 0; i < N_WEAPONS; i++) fill(290 + i * 10, 11, 7, 7, !(unlocked & (1 << i)) ? RGB(40, 40, 50) : i == p_weapon ? RGB(255, 220, 120) : RGB(110, 110, 130));
    if (p_weapon == W_BOW) {
        text(336, 7, "X", RGB(200, 200, 200), 2); number(350, 7, p_ammo, flash_ammo ? RGB(255, 70, 70) : RGB(255, 255, 255), 2);
    }
    text(400, 7, "L", RGB(140, 140, 160), 2); number(412, 7, level + 1, RGB(255, 255, 255), 2);
    number(GAME_W - 6 - text_width("0000", 2) - (score > 9999) * 12 - (score > 99999) * 12, 7, score, RGB(255, 220, 120), 2);
    if (level == 3) for (int i = 0; i < MAX_EN; i++)
        if (en[i].on && en[i].type == E_BOSS) {
            fill(100, 36, 280, 8, RGB(40, 0, 0)); fill(100, 36, 280 * en[i].hp / 40, 8, RGB(220, 40, 60));
            text_centred(47, "MAHASURA", RGB(255, 200, 120), 1);
        }
}

static void banner(const char *a, const char *b, uint16_t col) {
    fill(60, 84, 360, 130, RGB(14, 10, 20)); fill(60, 84, 360, 3, col); fill(60, 211, 360, 3, col);
    text_centred(100, a, col, 4);
    text_centred(150, b, RGB(255, 255, 255), 2);
    if ((ticks / 15) & 1) text_centred(184, "PRESS MID", RGB(180, 180, 200), 2);
}

void game_draw(uint16_t *buf, int y0, int rows) {
    begin_strip(buf, y0, rows, RGB(0, 0, 0));
    if (state == S_TITLE) {
        int keep = level, keep_cam = cam;
        level = 1; cam = ticks; ox = oy = 0;
        draw_background();
        level = keep; cam = keep_cam;
        shadow(150, 20); blit(SPR_HERO_IDLE_0 + ((ticks / 15) & 1), 150, GROUND, 0, 0);
        shadow(330, 30); blit(SPR_BRUTE_WALK_0 + ((ticks / 8) & 3), 330, GROUND, 1, 0);
        shadow(250, 20); blit(SPR_IMP_WALK_0 + ((ticks / 5) & 3), 250, GROUND, 1, 0);
        text_centred(34, "VEERA", RGB(20, 10, 30), 9); text_centred(30, "VEERA", RGB(255, 190, 60), 9);
        text_centred(104, "DEMON REALM", RGB(20, 10, 30), 3); text_centred(102, "DEMON REALM", RGB(255, 255, 255), 3);
        if ((ticks / 15) & 1) text_centred(284, "PRESS MID TO START", RGB(255, 255, 255), 2);
        return;
    }
    ox = shx; oy = shy;
    draw_background();
    for (int i = 0; i < MAX_PK; i++)
        if (pk[i].on) blit(pk[i].kind == 0 ? SPR_LADDU : SPR_ARROWS, pk[i].x - cam + ox, GROUND - 2 - ((ticks / 5 + i) & 1) * 2 + oy, 0, 0);
    for (int i = 0; i < MAX_EN; i++) if (en[i].on) draw_enemy(&en[i]);
    draw_hero();
    for (int i = 0; i < MAX_PR; i++) {
        if (!pr[i].on) continue;
        int x = pr[i].x - cam + ox, y = pr[i].y + oy;
        if (pr[i].enemy) blit(SPR_FIREBALL_0 + (ticks / 3) % 3, x, y, pr[i].vx < 0, 0);
        else blit(SPR_ARROW, x, y, pr[i].vx < 0, 0);
    }
    for (int i = 0; i < MAX_PA; i++)
        if (pa[i].on) fill(pa[i].x - cam + ox, pa[i].y + oy, 3, 3, pa[i].col);
    if (weapon_show > 0 && state == S_PLAY) text(p_x - cam - text_width(WEAPON[p_weapon].name, 1) / 2, p_y - 62, WEAPON[p_weapon].name, RGB(255, 255, 255), 1);
    draw_hud();
    if (state == S_PLAY && alive() == 0 && (ticks / 10) % 3 != 0) {
        const level_t *lv = &LEVELS[level];
        int all = 1;
        for (int i = 0; i < lv->n; i++) all &= spawned[i];
        if (!(all && level == 3)) text(GAME_W - 70, 120, ">>>", RGB(255, 220, 80), 4);
    }
    if (state == S_INTRO) {
        static const char *unlock[4] = {"KHANDA SWORD", "NEW: DHANUSH BOW", "NEW: GADA MACE", "NEW: TRISHUL"};
        banner(LEVELS[level].name, unlock[level], RGB(255, 190, 60));
    }
    if (state == S_CLEAR) banner("LEVEL CLEAR", "THE DEMONS FALL BACK", RGB(120, 230, 120));
    if (state == S_DEAD) banner("DEFEATED", "MID TO TRY THIS LEVEL AGAIN", RGB(255, 80, 80));
    if (state == S_WON) banner("VICTORY", "THE DEMON REALM IS FREE", RGB(255, 220, 80));
}
