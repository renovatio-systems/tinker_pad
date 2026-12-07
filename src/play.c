// The game: see play.h. Every number you might want to tune is a #define in the next block.

#include "play.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "candy_cane.h"
#include "candy_fortress.h"
#include "dirty.h"
#include "fires.h"
#include "game.h"
#include "gfx.h"
#include "hero.h"
#include "house.h"
#include "pico/stdlib.h"
#include "sprites.h"

// ---- Tuning ------------------------------------------------------------------------------------------
#define HEARTS_MAX       3
#define SCORE_PER_ELF    10
#define COMBO_FRAMES     45     // a hit this soon after the last one (1.5 s) adds to the combo
#define COMBO_MAX        5

#define SPEED_START      4.0f   // road scroll, in pixels a frame
#define SPEED_MIN        1.5f
#define SPEED_MAX        9.0f
#define SPEED_STEP       0.12f  // how fast LEFT / RIGHT change it, a frame

#define WIN_SCORE        500    // reach this score...
#define WIN_TIME_S       180    // ...within this many seconds and the Griffin is rescued
#define FORT_SCORE       400    // from this score the candy fortress slides in on the right of the road
#define RIDE_FRAMES      45     // then, once the goal is reached, Santa rides into its gate for 1.5 s before the rescue
#define CANE_GAP         96     // candy canes stand along the back of the road, this far apart
#define CANE_BASE        (ROAD_TOP + 2) // their feet on the snow bank at the top of the road
#define FORT_Y           (ROAD_TOP - 4) // the top of the fortress

#define SWING_FRAMES     8      // about 0.27 s from the start of one fireball to the next (Kimble), was 0.3 s
#define FB_REACH       100    // pixels in front of the bike (Kimble's fireball, was 78)
#define FB_REACH_BIG   128
#define COCOA_FRAMES     150    // the bigger fireballs last 5 s
#define FB_SCALE         2.0f   // how big the fireball is drawn, as a multiple of its picture
#define FB_SCALE_BIG     1.8f   // with the cocoa the fireballs are the same size, there are just three of them
// The other houses' weapons
#define FT_REACH         120    // Whiteleaf's flamethrower: how far in front of the bike it burns,
#define FT_SCALE         0.85f  // how big its picture is drawn,
#define FT_TICK          8      // and how often (in frames) it burns what it touches
#define HEAT_MAX         75     // it overheats after this many frames of holding Mid (2.5 s), and then has to cool all the way down
#define STREAK_RELOAD    36     // Sumach's tornado streak: frames before the next one (1.2 s)
#define STREAK_SPEED     16     // pixels a frame
#define STREAK_SCALE     0.9f
#define WISP_COOL        15     // Chequers' wisp: frames between wisps (0.5 s)
#define WISP_SPEED       9.5f
#define WISP_SCALE       1.3f
#define SHAKE_FRAMES     5      // the screen shake and the red flash when a heart is lost (the whole world is redrawn for these, so keep
#define FLASH_FRAMES     6      // them short or the frame rate dips)

#define SPAWN_START_S    1.7f   // seconds between elves at the start...
#define SPAWN_MIN_S      0.45f  // ...and, when the game is as hard as it gets
#define RAMP_S           120.0f // seconds for the difficulty to reach its top
#define WALKER_SPEED     0.7f   // an elf's own pace toward Santa, pixels a frame, at the start...
#define WALKER_SPEED_TOP 1.2f   // ...and at the top
#define RUNNER_SPEED     1.8f
#define RUNNER_SPEED_TOP 3.0f
#define RUNNER_CHANCE    0.10f  // share of elves that run, at the start and at the top
#define RUNNER_CHANCE_TOP 0.45f
#define HELMET_CHANCE    0.05f  // share that wear a gift-box helmet (two hits), at the start and at the top
#define HELMET_CHANCE_TOP 0.25f
#define PICKUP_EVERY_MIN_S 8.0f // a cookie or a cocoa turns up every so often
#define PICKUP_EVERY_MAX_S 14.0f

// ---- The road ----------------------------------------------------------------------------------------
#define LANES 3
#define FIRE_FEET 308 // the row the fires stand on, in the snow under the road
#define ROAD_TOP 112 // the road sits high on the screen so there is room for the fires in the snow in front of it
#define LANE_H 44
#define LANE_FEET(l) (ROAD_TOP + LANE_H * (l) + LANE_H - 6) // the row feet and wheels sit on, in lane l
#define ROAD_BOTTOM (ROAD_TOP + LANE_H * LANES)
#define SANTA_X 36
#define FB_START_X (heroes[hero].muzzle_x) // where the weapon leaves the hero, from the left edge (the front of the bike is 84)
#define FB_UP (heroes[hero].muzzle_up)     // ...and how far above the lane's feet its head flies
#define SANTA_FRONT (SANTA_X + SANTA_W * ART) // where the front wheel ends
#define HUD_H 34
#define TIMER_X 126 // the scoreboard: hearts, then the time left, then the meter
#define METER_X 190
#define METER_W 80
#define DASH 28 // a lane mark is this long, and this far apart

typedef struct { float x; int lane; uint8_t kind, hp, alive, frame, dying; float own, vx, vy, dy; uint8_t hit_swing, burn; } elf_t;
typedef struct { float x, y, vy; int lane; uint8_t on; uint16_t hit; } shot_t; // a tornado streak or a wisp; hit: the elves it has already burnt (a bit each)
typedef struct { float x; int lane; uint8_t kind, on; } pickup_t;
typedef struct { float x, y, vx, vy; uint8_t life, age, kind; } mote_t; // snow and peppermint
typedef struct { float x, y, vy, drift; } flake_t;

#define MAX_ELVES 10
#define MAX_SHOTS 8
#define MAX_MOTES 56
#define N_FLAKES 12
static elf_t elves[MAX_ELVES];
static shot_t shots[MAX_SHOTS];
static int hero, house, heat, overheated, reload, flame_on, won;
static pickup_t pickup;
static mote_t motes[MAX_MOTES];
static flake_t flakes[N_FLAKES];

static int lane, lane_target;
static float santa_y;      // the bike's feet, easing toward the lane
static float speed, road_off;
static float cane_off;     // the candy canes scroll with the road, on their own wrap
static int fort_show;      // frames the fortress has been sliding in / standing there
static int win_t;          // frames of the ride into the gate, once the goal is reached
static int hearts, score, combo, combo_t;
static int swing_t, swing_id, big_t, cooldown;
static int shake_t, flash_t;
static int frames;         // since the game began
static float spawn_t, pickup_t_;
static int wheel;
static int best_score;
static uint32_t rng = 1;

static float frand(void) {
    rng = rng * 1664525u + 1013904223u;
    return (float)(rng >> 8) / 16777216.0f;
}
static float lerpf(float a, float b, float t) { return a + (b - a) * t; }

// How hard it is, 0 at the start to 1 after RAMP_S seconds.
static float difficulty(void) {
    float d = frames / (30.0f * RAMP_S);
    return d > 1 ? 1 : d;
}

void play_init(int h, int hr) {
    house = h;
    hero = hr;
    fires_init(FIRE_FEET);
    weapon_select(house);
    memset(elves, 0, sizeof elves);
    memset(shots, 0, sizeof shots);
    heat = overheated = reload = flame_on = won = 0;
    memset(&pickup, 0, sizeof pickup);
    memset(motes, 0, sizeof motes);
    lane = lane_target = 1;
    santa_y = (float)LANE_FEET(1);
    speed = SPEED_START;
    road_off = 0;
    cane_off = 0;
    fort_show = win_t = 0;
    hearts = HEARTS_MAX;
    score = 0;
    combo = 1;
    combo_t = 1000;
    swing_t = -1;
    swing_id = 0;
    big_t = 0;
    cooldown = 0;
    shake_t = flash_t = 0;
    frames = 0;
    spawn_t = 1.2f;
    pickup_t_ = lerpf(PICKUP_EVERY_MIN_S, PICKUP_EVERY_MAX_S, 0.5f);
    wheel = 0;
    rng ^= (uint32_t)time_us_64() | 1u;
    for (int i = 0; i < N_FLAKES; i++) {
        flakes[i].x = frand() * GAME_W;
        flakes[i].y = frand() * ROAD_TOP;
        flakes[i].vy = 1.0f + frand() * 1.4f;
        flakes[i].drift = (frand() - 0.5f) * 0.6f;
    }
    dirty_all();
}

int play_score(void) { return score; }
int play_best(void) { return best_score; }
int play_seconds(void) { return frames / 30; }
int play_seconds_left(void) { int t = WIN_TIME_S - frames / 30; return t < 0 ? 0 : t; }
int play_goal(void) { return WIN_SCORE; }
void play_mark_all(void) { dirty_all(); }

// ---- Spawning ------------------------------------------------------------------------------------------
static void spawn_elf(void) {
    float d = difficulty();
    int slot = -1;
    for (int i = 0; i < MAX_ELVES; i++) if (!elves[i].alive) { slot = i; break; }
    if (slot < 0) return;
    int l = (int)(frand() * LANES);
    if (l >= LANES) l = LANES - 1;
    for (int i = 0; i < MAX_ELVES; i++) // not on top of another one
        if (elves[i].alive && elves[i].lane == l && elves[i].x > GAME_W - 120) return;
    elf_t *e = &elves[slot];
    memset(e, 0, sizeof *e);
    float r = frand();
    float runner = lerpf(RUNNER_CHANCE, RUNNER_CHANCE_TOP, d), helmet = lerpf(HELMET_CHANCE, HELMET_CHANCE_TOP, d);
    e->kind = r < helmet ? ELF_HELMET : r < helmet + runner ? ELF_RUNNER : ELF_WALKER;
    e->hp = e->kind == ELF_HELMET ? 2 : 1;
    e->own = e->kind == ELF_RUNNER ? lerpf(RUNNER_SPEED, RUNNER_SPEED_TOP, d) : lerpf(WALKER_SPEED, WALKER_SPEED_TOP, d);
    e->x = GAME_W + 10;
    e->lane = l;
    e->alive = 1;
}

static void spawn_pickup(void) {
    if (pickup.on) return;
    pickup.on = 1;
    pickup.lane = (int)(frand() * LANES) % LANES;
    pickup.x = GAME_W + 10;
    // a cookie is more likely when Santa is hurt
    float cookie_chance = hearts < HEARTS_MAX ? 0.7f : 0.3f;
    pickup.kind = frand() < cookie_chance ? 0 : 1;
}

static void burst(float x, float y) { // a puff of snowflakes and peppermint sparkles
    for (int i = 0; i < 10; i++) {
        int slot = -1;
        for (int j = 0; j < MAX_MOTES; j++) if (!motes[j].life) { slot = j; break; }
        if (slot < 0) return;
        mote_t *m = &motes[slot];
        float a = frand() * 6.2832f, sp = 1.0f + frand() * 3.0f;
        m->x = x;
        m->y = y;
        m->vx = cosf(a) * sp;
        m->vy = sinf(a) * sp - 1.5f;
        m->life = (uint8_t)(10 + frand() * 8);
        m->age = 0;
        m->kind = i < 6 ? 0 : 1; // snow puffs, then peppermint sparkles
    }
}

// ---- Update --------------------------------------------------------------------------------------------
static int elf_y(const elf_t *e) { return LANE_FEET(e->lane) - ELF_H * ART + (int)e->dy; }

static void kill_elf(elf_t *e) {
    e->dying = 1;
    e->vx = 5.0f;
    e->vy = -9.0f;
    e->frame = 0;
    if (combo_t < COMBO_FRAMES) combo = combo < COMBO_MAX ? combo + 1 : COMBO_MAX; else combo = 1;
    combo_t = 0;
    score += SCORE_PER_ELF * combo;
    if (score >= WIN_SCORE) won = 1;
    burst(e->x + ELF_W * ART / 2, (float)LANE_FEET(e->lane) - ELF_H * ART / 2);
}

// An elf takes one hit: a helmet takes the first knock, anything else goes down.
static void hurt_elf(elf_t *e) {
    if (e->hp > 1) {
        e->hp--;
        e->x += 16;
        burst(e->x + 10, (float)LANE_FEET(e->lane) - ELF_H * ART);
    } else {
        kill_elf(e);
    }
}

static void swing_hits(void) {
    int reach = big_t > 0 ? FB_REACH_BIG : FB_REACH;
    for (int i = 0; i < MAX_ELVES; i++) {
        elf_t *e = &elves[i];
        if (!e->alive || e->dying || e->hit_swing == (uint8_t)swing_id) continue;
        int in_lane = e->lane == lane || (big_t > 0 && abs(e->lane - lane) == 1);
        if (!in_lane) continue;
        if (e->x + ELF_W * ART < SANTA_FRONT - 10 || e->x > SANTA_FRONT + reach) continue;
        e->hit_swing = (uint8_t)swing_id;
        kill_elf(e); // Kimble's fireball goes through a gift-box helmet in one blow
    }
}

// ---- The weapons of the other houses --------------------------------------------------------------------
static int elf_cx(const elf_t *e) { return (int)e->x + ELF_W * ART / 2; }
static int elf_cy(const elf_t *e) { return elf_y(e) + ELF_H * ART / 2; }

static void first_last_lane(int *first, int *last) { // the lanes a shot goes into: Santa's, or all three with the cocoa
    *first = big_t > 0 ? 0 : lane;
    *last = big_t > 0 ? LANES - 1 : lane;
}

static void launch(int l, float vy) {
    for (int i = 0; i < MAX_SHOTS; i++)
        if (!shots[i].on) {
            shots[i] = (shot_t){(float)(SANTA_X + FB_START_X), (float)(LANE_FEET(l) - FB_UP), vy, l, 1, 0};
            return;
        }
}

// Where the flamethrower's nozzle is in lane l.
static void flame_at(int l, int *x, int *y) {
    *x = SANTA_X + FB_START_X - 4;
    *y = LANE_FEET(l) - FB_UP + 4;
}

static void flame_burn(void) {
    int first, last;
    first_last_lane(&first, &last);
    for (int i = 0; i < MAX_ELVES; i++) {
        elf_t *e = &elves[i];
        if (!e->alive || e->dying || e->lane < first || e->lane > last) continue;
        if (e->x + ELF_W * ART < SANTA_FRONT - 10 || e->x > SANTA_FRONT + FT_REACH) { e->burn = 0; continue; }
        if (e->burn) e->burn--;
        else { e->burn = FT_TICK; hurt_elf(e); }
    }
}

static void update_shots(void) {
    for (int i = 0; i < MAX_SHOTS; i++) {
        shot_t *s = &shots[i];
        if (!s->on) continue;
        if (house == HOUSE_SUMACH) { // the streak runs the lane and burns each elf it passes once
            s->x += STREAK_SPEED;
            for (int k = 0; k < MAX_ELVES; k++) {
                elf_t *e = &elves[k];
                if (!e->alive || e->dying || e->lane != s->lane || (s->hit & (1u << k))) continue;
                if (e->x < s->x + 24 && e->x + ELF_W * ART > s->x - 70) {
                    s->hit |= (uint16_t)(1u << k);
                    hurt_elf(e);
                }
            }
            if (s->x > GAME_W + 30) s->on = 0;
        } else { // the wisp flies straight down its lane and stops at the first elf it meets
            s->x += WISP_SPEED;
            for (int k = 0; k < MAX_ELVES; k++) {
                elf_t *e = &elves[k];
                if (!e->alive || e->dying || e->lane != s->lane) continue;
                if (fabsf(s->x - elf_cx(e)) < ELF_W * ART / 2 + 8 && fabsf(s->y - elf_cy(e)) < ELF_H * ART / 2 + 6) {
                    s->on = 0;
                    burst(s->x, s->y);
                    hurt_elf(e);
                    break;
                }
            }
            if (s->x > GAME_W + 40) s->on = 0;
        }
    }
}

// The weapon of the house: Mid fires it, and each house's fires differently.
static void update_weapon(uint8_t held, uint8_t pressed) {
    if (cooldown > 0) cooldown--;
    if (reload > 0) reload--;
    int first, last;
    first_last_lane(&first, &last);
    int any = 0;
    switch (house) {
    case HOUSE_KIMBLE:
        if (swing_t >= 0) {
            if (swing_t >= 2 && swing_t <= 6) swing_hits();
            if (++swing_t >= SWING_FRAMES) swing_t = -1;
        }
        if ((pressed & JOY_MID) && cooldown == 0) {
            swing_t = 0;
            swing_id = (swing_id % 250) + 1;
            cooldown = SWING_FRAMES;
        }
        weapon_want(swing_t >= 0);
        break;
    case HOUSE_WHITELEAF:
        flame_on = (held & JOY_MID) && !overheated;
        if (flame_on) {
            if (++heat >= HEAT_MAX) { heat = HEAT_MAX; overheated = 1; }
            flame_burn();
        } else if (heat > 0) {
            heat -= overheated ? 1 : 2;
            if (heat < 0) heat = 0;
        }
        if (overheated && heat == 0) overheated = 0;
        weapon_want(flame_on);
        break;
    case HOUSE_SUMACH:
        if ((pressed & JOY_MID) && reload == 0) {
            for (int l = first; l <= last; l++) launch(l, 0);
            reload = STREAK_RELOAD;
        }
        break;
    default: // Chequers
        if ((pressed & JOY_MID) && cooldown == 0) {
            if (first == last) launch(lane, 0);
            else { launch(0, 0); launch(1, 0); launch(2, 0); }
            cooldown = WISP_COOL;
        }
        break;
    }
    if (house == HOUSE_SUMACH || house == HOUSE_CHEQUERS) {
        update_shots();
        for (int i = 0; i < MAX_SHOTS; i++) any |= shots[i].on;
        weapon_want(any);
    }
}

int play_update(uint8_t held, uint8_t pressed) {
    frames++;
    wheel = (wheel + 1) & 3;

    // lanes
    if ((pressed & JOY_UP) && lane_target > 0) lane_target--;
    if ((pressed & JOY_DOWN) && lane_target < LANES - 1) lane_target++;
    lane = lane_target;
    santa_y += ((float)LANE_FEET(lane_target) - santa_y) * 0.4f;
    if (fabsf(santa_y - LANE_FEET(lane_target)) < 0.6f) santa_y = (float)LANE_FEET(lane_target);

    // speed
    if (held & JOY_LEFT) speed -= SPEED_STEP;
    if (held & JOY_RIGHT) speed += SPEED_STEP;
    if (speed < SPEED_MIN) speed = SPEED_MIN;
    if (speed > SPEED_MAX) speed = SPEED_MAX;
    road_off += speed;
    if (road_off >= 2 * DASH) road_off -= 2 * DASH;
    cane_off += speed;
    if (cane_off >= CANE_GAP) cane_off -= CANE_GAP;
    if (score >= FORT_SCORE && fort_show < 1000) fort_show++;

    // the weapon
    update_weapon(held, pressed);
    if (big_t > 0) big_t--;
    if (combo_t < 1000) combo_t++;
    if (combo_t >= COMBO_FRAMES) combo = 1;

    // elves
    spawn_t -= 1.0f / 30;
    if (spawn_t <= 0) {
        spawn_elf();
        float d = difficulty();
        spawn_t = lerpf(SPAWN_START_S, SPAWN_MIN_S, d) * (0.7f + 0.6f * frand());
    }
    for (int i = 0; i < MAX_ELVES; i++) {
        elf_t *e = &elves[i];
        if (!e->alive) continue;
        if (e->dying) { // spinning away
            e->x += e->vx;
            e->dy += e->vy;
            e->vy += 1.1f;
            e->frame++;
            if (e->frame > 16 || e->dy < -200 || e->x > GAME_W) e->alive = 0;
            continue;
        }
        e->x -= speed + e->own;
        e->frame++;
        // An elf only gets Santa while it is on top of the bike: from reaching the front until it has gone past the back. One that has already
        // shambled past (in another lane) is behind him and can not hurt him if he moves into its lane afterwards. Santa must also have got
        // to the lane on the screen, not just been told to go there.
        int on_bike = e->x <= SANTA_FRONT - 24 && e->x + ELF_W * ART > SANTA_X + 16;
        if (on_bike && e->lane == lane && fabsf(santa_y - (float)LANE_FEET(e->lane)) < 14) { // it got to Santa
            e->alive = 0;
            hearts--;
            shake_t = SHAKE_FRAMES;
            flash_t = FLASH_FRAMES;
            combo = 1;
            combo_t = 1000;
            burst(SANTA_FRONT - 10, (float)LANE_FEET(lane) - 30);
            if (hearts <= 0) {
                if (score > best_score) best_score = score;
                return PLAY_LOST;
            }
        } else if (e->x < -ELF_W * ART - 20) {
            e->alive = 0; // it shambled past in another lane
        }
    }

    // pickups
    pickup_t_ -= 1.0f / 30;
    if (pickup_t_ <= 0) {
        spawn_pickup();
        pickup_t_ = PICKUP_EVERY_MIN_S + frand() * (PICKUP_EVERY_MAX_S - PICKUP_EVERY_MIN_S);
    }
    if (pickup.on) {
        pickup.x -= speed;
        if (pickup.x < -ITEM_W * ART) pickup.on = 0;
        else if (pickup.lane == lane && pickup.x < SANTA_FRONT && pickup.x + ITEM_W * ART > SANTA_X) {
            pickup.on = 0;
            if (pickup.kind == 0) { if (hearts < HEARTS_MAX) hearts++; }
            else big_t = COCOA_FRAMES;
            burst(SANTA_FRONT - 20, (float)LANE_FEET(lane) - 20);
        }
    }

    // particles and snow
    for (int i = 0; i < MAX_MOTES; i++) {
        mote_t *m = &motes[i];
        if (!m->life) continue;
        m->x += m->vx;
        m->y += m->vy;
        m->vy += 0.18f;
        m->life--;
        m->age++;
    }
    for (int i = 0; i < N_FLAKES; i++) {
        flake_t *f = &flakes[i];
        f->y += f->vy;
        f->x += f->drift - speed * 0.25f;
        if (f->y > ROAD_TOP + 4) { f->y = -4; f->x = frand() * GAME_W; }
        if (f->x < -4) f->x += GAME_W + 8;
    }

    fires_update(speed);
    if (shake_t > 0) shake_t--;
    if (flash_t > 0) flash_t--;
    if (won) {
        if (win_t < RIDE_FRAMES) { // Santa rides into the fortress first
            win_t++;
            return PLAY_GOING;
        }
        if (score > best_score) best_score = score;
        return PLAY_WON;
    }
    if (frames >= WIN_TIME_S * 30) {
        if (score > best_score) best_score = score;
        return PLAY_TIME;
    }
    return PLAY_GOING;
}

// ---- Telling the screen what changed ---------------------------------------------------------------------
// Called once a tick after play_update(). Everything that moves marks where it is now; the marks from the last tick are kept by the dirty
// tiles, so where it was is redrawn too.
// Where the head of the fireball in lane l is now (it flies from the bike to the end of its reach while the swing counts up), and how big it
// is: one fireball in Santa's lane, and with the cocoa one in each lane. Returns 0 when there is none.
static int fireball_at(int l, int *hx, int *hy, float *scale) {
    if (house != HOUSE_KIMBLE || swing_t < 0) return 0;
    if (!(l == lane || (big_t > 0 && abs(l - lane) == 1))) return 0;
    float p = (float)swing_t / (SWING_FRAMES - 1);
    p = 1 - (1 - p) * (1 - p); // quick off the bike, slowing down
    int reach = big_t > 0 ? FB_REACH_BIG : FB_REACH;
    *hx = (int)(SANTA_X + FB_START_X + (SANTA_FRONT - SANTA_X - FB_START_X + reach) * p);
    *hy = LANE_FEET(l) - FB_UP;
    *scale = big_t > 0 ? FB_SCALE_BIG : FB_SCALE;
    return 1;
}

// The fortress's left edge: it slides in from the right over a second, then stays on the right of the road.
static int fort_left(void) {
    int slide = (CANDY_FORTRESS_WIDTH + 4) * fort_show / 30;
    if (slide > CANDY_FORTRESS_WIDTH + 4) slide = CANDY_FORTRESS_WIDTH + 4;
    return GAME_W - slide;
}

// Santa's x: his place on the road, or, once the goal is reached, the way along to the fortress's gate.
static int santa_x_now(void) {
    if (!won) return SANTA_X;
    int gate = fort_left() + 24;
    return SANTA_X + (gate - SANTA_X) * win_t / RIDE_FRAMES;
}

static int last_hearts = -1, last_score = -1, last_combo = -1, last_big = -1, last_secs = -1;

static void mark_changes(void) {
    // the lane marks scroll: only their rows change
    dirty_mark(0, ROAD_TOP + LANE_H - 3, GAME_W - 1, ROAD_TOP + LANE_H + 3);
    dirty_mark(0, ROAD_TOP + 2 * LANE_H - 3, GAME_W - 1, ROAD_TOP + 2 * LANE_H + 3);
    // Santa and the fireballs
    int sy = (int)santa_y - SANTA_H * ART;
    int sx0 = santa_x_now();
    dirty_mark(sx0 - 4, sy - 6, sx0 + (SANTA_FRONT - SANTA_X) + 6, (int)santa_y + 4);
    dirty_mark(0, CANE_BASE - CANDY_CANE_HEIGHT, GAME_W - 1, CANE_BASE); // the candy canes scroll every tick
    if (fort_show > 0) dirty_mark(fort_left(), FORT_Y, GAME_W - 1, FORT_Y + CANDY_FORTRESS_HEIGHT);
    for (int l = 0; l < LANES; l++) {
        int hx, hy;
        float fs;
        if (fireball_at(l, &hx, &hy, &fs)) weapon_mark(hx, hy, fs);
    }
    if (flame_on) {
        int first, last;
        first_last_lane(&first, &last);
        for (int l = first; l <= last; l++) {
            int fx, fy;
            flame_at(l, &fx, &fy);
            weapon_mark(fx, fy, FT_SCALE);
        }
    }
    for (int i = 0; i < MAX_SHOTS; i++)
        if (shots[i].on) weapon_mark((int)shots[i].x, (int)shots[i].y, house == HOUSE_SUMACH ? STREAK_SCALE : WISP_SCALE);
    for (int i = 0; i < MAX_ELVES; i++) {
        const elf_t *e = &elves[i];
        if (!e->alive) continue;
        int y = elf_y(e);
        dirty_mark((int)e->x - 8, y - ART * 2, (int)e->x + ELF_W * ART + 8, y + ELF_H * ART + 2);
    }
    if (pickup.on) {
        int y = LANE_FEET(pickup.lane) - ITEM_H * ART;
        dirty_mark((int)pickup.x - 4, y - 4, (int)pickup.x + ITEM_W * ART + 4, y + ITEM_H * ART + 2);
    }
    for (int i = 0; i < MAX_MOTES; i++)
        if (motes[i].life) dirty_mark((int)motes[i].x - 14, (int)motes[i].y - 14, (int)motes[i].x + 14, (int)motes[i].y + 14);
    for (int i = 0; i < N_FLAKES; i++) dirty_mark((int)flakes[i].x - 3, (int)flakes[i].y - 3, (int)flakes[i].x + 4, (int)flakes[i].y + 4);

    fires_mark();

    // a shake or a flash redraws the whole world below the scoreboard
    if (shake_t > 0 || flash_t > 0) dirty_mark(0, HUD_H, GAME_W - 1, GAME_H - 1);

    // the scoreboard, only when it changes
    if (hearts != last_hearts) dirty_mark(0, 0, 130, HUD_H);
    if (score != last_score || combo != last_combo) dirty_mark(GAME_W - 220, 0, GAME_W - 1, HUD_H);
    if (score != last_score) dirty_mark(0, HUD_H - 3, GAME_W - 1, HUD_H); // the goal bar along the bottom of the scoreboard
    if (play_seconds_left() != last_secs) dirty_mark(TIMER_X, 0, TIMER_X + 90, HUD_H);
    if (house == HOUSE_WHITELEAF || house == HOUSE_SUMACH) dirty_mark(METER_X - 2, 0, METER_X + METER_W + 2, HUD_H); // the heat or reload meter
    if ((big_t > 0) != last_big) dirty_mark(130, 0, GAME_W - 221, HUD_H);
    last_hearts = hearts;
    last_secs = play_seconds_left();
    last_score = score;
    last_combo = combo;
    last_big = big_t > 0;
}

void play_mark(void) { mark_changes(); }

// ---- Drawing --------------------------------------------------------------------------------------------
static uint16_t sky_col(int y) { // from deep blue-black at the top to a lighter blue at the hills
    int t = y * 255 / ROAD_TOP;
    return RGB565(6 + t * 18 / 255, 8 + t * 22 / 255, 24 + t * 50 / 255);
}

// One colour across a whole row, two pixels at a time.
static void fill_row(uint16_t *out, uint16_t c) {
    uint32_t c2 = (uint32_t)c | ((uint32_t)c << 16);
    uint32_t *w = (uint32_t *)out;
    for (int i = 0; i < GAME_W / 2; i += 4) { w[i] = c2; w[i + 1] = c2; w[i + 2] = c2; w[i + 3] = c2; }
}

#define HILL_TOP (ROAD_TOP - 2 - HILL_H) // the hills picture sits on the snow bank at the top of the road

static void draw_world(int sx, int sy) {
    int y0 = gfx_y0(), rows = gfx_rows();
    for (int r = 0; r < rows; r++) {
        int y = y0 + r, wy = y - sy;
        uint16_t *out = gfx_row(y);
        if (wy < 0) wy = 0;
        if (wy < HILL_TOP) {
            fill_row(out, sky_col(wy));
        } else if (wy < ROAD_TOP - 2) { // sky behind the hills, and the hills
            fill_row(out, sky_col(wy));
            sp_hill_row(out, wy - HILL_TOP);
        } else if (wy < ROAD_TOP + 2) { // the snow bank along the top of the road
            fill_row(out, COL_SNOW);
        } else if (wy < ROAD_BOTTOM) { // the road
            fill_row(out, RGB565(44, 48, 64));
        } else if (wy < ROAD_BOTTOM + 3) {
            fill_row(out, COL_SNOW);
        } else { // snow in front
            fill_row(out, RGB565(214, 224, 244));
        }
    }
    // stars
    static const uint16_t stars[][2] = {{20, 40}, {96, 46}, {170, 42}, {252, 52}, {330, 40}, {404, 50}, {452, 44}, {300, 56}};
    for (unsigned i = 0; i < sizeof stars / sizeof stars[0]; i++) sp_star(stars[i][0] + sx, stars[i][1] + sy);
    // lane marks: dashes that scroll
    for (int m = 1; m < LANES; m++) {
        int y = ROAD_TOP + LANE_H * m - 1 + sy;
        if (y + 3 < y0 || y >= y0 + rows) continue;
        for (int x = -2 * DASH + ((int)-road_off % (2 * DASH)); x < GAME_W; x += 2 * DASH) gfx_fill(x + sx, y, DASH, 3, RGB565(210, 214, 226));
    }
    // road edges
    gfx_fill(0 + sx, ROAD_TOP + 2 + sy, GAME_W, 2, RGB565(232, 190, 60));
    gfx_fill(0 + sx, ROAD_BOTTOM - 4 + sy, GAME_W, 2, RGB565(232, 190, 60));
}

static void draw_lane(int l, int sx, int sy) {
    if (pickup.on && pickup.lane == l) {
        int y = LANE_FEET(l) - ITEM_H * ART + sy;
        if (pickup.kind == 0) sp_cookie((int)pickup.x + sx, y);
        else sp_cocoa((int)pickup.x + sx, y, (frames >> 3) & 1);
    }
    for (int i = 0; i < MAX_ELVES; i++) {
        const elf_t *e = &elves[i];
        if (!e->alive || e->lane != l) continue;
        int spin = e->dying ? e->frame >> 1 : -1;
        sp_elf((int)e->x + sx, elf_y(e) + sy, e->kind, e->frame, e->hp, spin);
    }
}

void play_draw(uint16_t *buf, int y0, int rows) {
    gfx_begin(buf, y0, rows);
    int sx = 0, sy = 0;
    if (shake_t > 0) { // the shake jitters everything but the scoreboard
        static const int8_t j[8][2] = {{3, -2}, {-3, 2}, {2, 3}, {-2, -3}, {3, 1}, {-3, -1}, {1, -2}, {-1, 2}};
        sx = j[shake_t & 7][0];
        sy = j[shake_t & 7][1];
    }
    draw_world(sx, sy);
    for (int x = -(int)cane_off - CANE_GAP; x < GAME_W; x += CANE_GAP) sp_candy_cane(x + sx, CANE_BASE - CANDY_CANE_HEIGHT + sy);
    fires_draw(); // behind Santa and the elves

    // objects, back lane first so the front ones overlap them; Santa is in the lane he is heading for
    int santa_lane = lane;
    for (int l = 0; l < LANES; l++) {
        draw_lane(l, sx, sy);
        int hx, hy;
        float fs;
        if (fireball_at(l, &hx, &hy, &fs)) weapon_draw(hx + sx, hy + sy, fs); // in front of the elves, behind Santa
        if (l == santa_lane) {
            int top = (int)santa_y - SANTA_H * ART + sy;
            sp_hero(hero, santa_x_now() + sx, top, wheel);
        }
    }
    if (fort_show > 0) sp_candy_fortress(fort_left() + sx, FORT_Y + sy); // after Santa, so he rides into its gate

    // the weapons of the other houses fly in front of the elves
    if (flame_on) {
        int first, last;
        first_last_lane(&first, &last);
        for (int l = first; l <= last; l++) {
            int fx, fy;
            flame_at(l, &fx, &fy);
            weapon_draw(fx + sx, fy + sy, FT_SCALE);
        }
    }
    for (int i = 0; i < MAX_SHOTS; i++)
        if (shots[i].on) weapon_draw((int)shots[i].x + sx, (int)shots[i].y + sy, house == HOUSE_SUMACH ? STREAK_SCALE : WISP_SCALE);

    // the puffs and the snow
    for (int i = 0; i < MAX_MOTES; i++) {
        const mote_t *m = &motes[i];
        if (!m->life) continue;
        sp_mote((int)m->x + sx, (int)m->y + sy, m->kind, m->age);
    }
    for (int i = 0; i < N_FLAKES; i++) gfx_fill((int)flakes[i].x + sx, (int)flakes[i].y + sy, 3, 3, COL_WHITE);

    if (flash_t > 0) gfx_tint_red(0, HUD_H, GAME_W, GAME_H - HUD_H, flash_t);

    // the scoreboard: hearts on the left, score on the right
    gfx_fill(0, 0, GAME_W, HUD_H, RGB565(10, 12, 28));
    gfx_fill(0, HUD_H - 2, GAME_W, 2, RGB565(120, 16, 24));
    gfx_fill(0, HUD_H - 3, (GAME_W * (score > WIN_SCORE ? WIN_SCORE : score)) / WIN_SCORE, 3, COL_GOLD); // how far to rescuing the Griffin
    for (int i = 0; i < HEARTS_MAX; i++) sp_heart(8 + i * 36, 5, 3, i < hearts);
    char buf2[24];
    snprintf(buf2, sizeof buf2, "%d", score);
    gfx_text_right(GAME_W - 10, 0, buf2, COL_WHITE, &gothic_medium);
    if (combo > 1) {
        snprintf(buf2, sizeof buf2, "x%d", combo);
        gfx_text_right(GAME_W - 10 - gfx_text_width("0000000", &gothic_medium) - 10, 6, buf2, COL_GOLD, &gothic_small);
    }
    int secs = play_seconds_left();
    snprintf(buf2, sizeof buf2, "%d:%02d", secs / 60, secs % 60);
    gfx_text(TIMER_X, 6, buf2, secs < 30 ? COL_RED : COL_WHITE, &gothic_small);
    if (house == HOUSE_WHITELEAF || house == HOUSE_SUMACH) { // heat or reload
        int full = house == HOUSE_WHITELEAF ? heat * METER_W / HEAT_MAX : (STREAK_RELOAD - reload) * METER_W / STREAK_RELOAD;
        uint16_t col = house == HOUSE_WHITELEAF ? (overheated ? COL_RED : RGB565(255, 170, 40)) : (reload ? RGB565(60, 150, 70) : RGB565(90, 230, 110));
        gfx_fill(METER_X - 2, 9, METER_W + 4, 14, RGB565(60, 64, 90));
        gfx_fill(METER_X, 11, METER_W, 10, RGB565(20, 22, 40));
        gfx_fill(METER_X, 11, full, 10, col);
    }
    if (big_t > 0) gfx_text(METER_X + METER_W + 12, 6, "Big fire", RGB565(120, 210, 255), &gothic_small);
}
