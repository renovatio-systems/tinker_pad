// Big explosion: a huge ground blast in three beats: a white dome, a rolling fireball that climbs into a mushrooming
// smoke column, heavy rocks, and fires left burning.
// Ported from pixelfx/fx/explosions/big-explosion.js (Patch, MIT; the blast recipe is adapted from Sprite Fusion's
// open-source explosion, MIT, Copyright (c) 2026 Hugo Duprez).
#include <math.h>
#include <string.h>

#include "px_core.h"
#include "px_explosion.h"
#include "px_paint.h"
#include "px_shapes.h"
#include "px_sim.h"
#include "pixelfx.h"

#define DUR 7.2f
#define SEED 11
#define SIZE_W 360
#define SIZE_H 300
#define ORIGIN_X 180
#define ORIGIN_Y 262
#define RAD 30.0f
#define POWER 1.45f
#define EARTH 1.6f
#define X0 (-ORIGIN_X + 3)
#define X1 (SIZE_W - ORIGIN_X - 3)
#define Y0 (-ORIGIN_Y + 3)
#define Y1 (SIZE_H - ORIGIN_Y - 3)
#define RNG (&px_ps_shared.R)
#define MAX_FLASH 4
#define MAX_RING 8
#define TRAIL_SLOTS 64
#define TRAIL_PTS 64

static const px_col F[8] = {PX_HEX(0x4a1712), PX_HEX(0xc9281f), PX_HEX(0xf2561d), PX_HEX(0xff8a2a), PX_HEX(0xffc23d), PX_HEX(0xffe26b), PX_HEX(0xfff3a6), PX_WHITE};
static px_col WARM;
// the plume's smoke, lit on top to sooty underneath
static const px_col SM[5] = {PX_HEX(0x83777f), PX_HEX(0x6e6470), PX_HEX(0x575060), PX_HEX(0x3f3947), PX_HEX(0x29242f)};
static const px_col DARK_SMOKE = PX_HEX(0x221d26), FLAKE_F2 = PX_HEX(0xf2561d);
static px_col FR[9], HR[10];
static px_stone_t ST;

typedef struct { float x, y, r, life, max; } flash_t;
typedef struct { float x, y, r0, r1, life, max, thick; px_col c; } ring_t;
typedef struct { uint32_t id; int n; px_trail_pt pts[TRAIL_PTS]; } trail_t;

// three detonations, a beat apart, climbing as they go
typedef struct { float t, x, y, rad, power; int main; } beat_t;
static const beat_t BLASTS[3] = {
    {0, 0, -9, RAD, POWER, 1},
    {0.13f, -17, -30, 17, 0.9f, 0},
    {0.25f, 15, -46, 15, 0.8f, 0},
};

static px_plume_t PLUME;
static px_column_t COLUMN;
static px_bits ROCKS;
static px_blazes BL;
static px_lights LIGHTS;
static flash_t flashes[MAX_FLASH];
static int nflash;
static ring_t rings[MAX_RING];
static int nring;
static trail_t TRAILS[TRAIL_SLOTS];
static float t_;
static int next_beat;
static uint32_t next_id;

static void on_land(float x, float y) {
    float life = px_range(RNG, 3, 4.4f);
    float power = px_range(RNG, 0.7f, 1.25f);
    px_blazes_add(&BL, x, y - 0.25f, life, power);
}

static void start(void) {
    px_ps_init(&px_ps_shared, SEED, 0, (px_col[4]){F[6], F[5], F[3], F[2]});
    px_ps_shared.on_land = on_land;
    memset(&BL, 0, sizeof BL);
    BL.ps = &px_ps_shared;
    px_bits_init(&ROCKS, 0);
    memset(&LIGHTS, 0, sizeof LIGHTS);
    nflash = 0;
    nring = 0;
    t_ = 0;
    next_beat = 0;
    next_id = 1;
    memset(TRAILS, 0, sizeof TRAILS);
    px_fire_ramp(F, FR);
    px_heat_ramp(FR, HR);
    ST = px_stone(PX_HEX(0x4a3f69));
    WARM = px_mix(F[3], F[6], 0.45f);
    // the plume and the column are made before any blast, so their draws come first (as in the original)
    px_plume_defaults(&PLUME);
    PLUME.x = 0; PLUME.y = -34; PLUME.rise = 118; PLUME.tau = 1.25f; PLUME.drift = 4;
    PLUME.tube[0] = 9; PLUME.tube[1] = 21; PLUME.ring[0] = 2; PLUME.ring[1] = 19; PLUME.grow = 1.0f; PLUME.n = 42;
    PLUME.size[0] = 6; PLUME.size[1] = 11; PLUME.swell = 0.9f;
    PLUME.spin = 2.6f; PLUME.spinTau = 1.7f; PLUME.heat = 1.2f; PLUME.cool = 0.42f; PLUME.under = 0.5f; PLUME.tilt = 0.22f;
    PLUME.squash = 0.72f; PLUME.fade[0] = 4.4f; PLUME.fade[1] = 6.4f; PLUME.spread = 22;
    px_plume_init(&PLUME, RNG);
    px_column_init(&COLUMN, RNG, 28, 85, 7, 11, 5, 18, 0);
}

static void blast(const beat_t *bt) {
    float x = bt->x, y = bt->y, rad = bt->rad, power = bt->power;
    int main = bt->main;
    // the later beats flash and ring in the air; the first is a dome on the floor (drawn from t)
    if (!main) {
        if (nflash < MAX_FLASH) flashes[nflash++] = (flash_t){x, y, rad * 1.05f, 0.06f, 0.06f};
        if (nring + 2 <= MAX_RING) {
            rings[nring++] = (ring_t){x, y, rad * 0.45f, rad * 2.7f, 0.36f, 0.36f, 3, F[5]};
            rings[nring++] = (ring_t){x, y, rad * 0.3f, rad * 1.6f, 0.24f, 0.24f, 1.8f, F[3]};
        }
    }
    // light: a big warm flare (raised for a ground blast, so it lights the air and the floor gets a pool)
    px_lights_add(&LIGHTS, x, main ? y - 24 : y, main ? 72 : rad * 3.4f, WARM, 0.6f * power, 0.8f);
    px_lights_add(&LIGHTS, x, main ? y - 12 : y, main ? 44 : rad * 1.6f, PX_WHITE, 0.6f, 0.1f);
    float down = main ? 0.25f : (float)M_PI; // a ground blast throws nothing into the floor
    for (int i = 0; i < 5; i++) {
        float xx = x + px_range(RNG, -2.5f, 2.5f);
        float yy = y + px_range(RNG, -2.5f, 2.5f);
        float vx = px_range(RNG, -20, 20), vy = px_range(RNG, -40, -10), life = px_range(RNG, 0.18f, 0.3f), size = px_range(RNG, rad * 0.4f, rad * 0.55f);
        px_ps_spawn(&px_ps_shared, PK_FIRE, xx, yy, vx, vy, life, 0, size, 0, 0);
    }
    int nfire = (int)px_round(26 * power);
    for (int i = 0; i < nfire; i++) {
        float a = main ? px_range(RNG, -(float)M_PI - down, down) : px_range(RNG, 0, PX_TAU);
        float d = px_range(RNG, 0, rad * 0.55f), sp = px_range(RNG, 40, 200) * power;
        float life = px_range(RNG, 0.55f, 1.15f), size = px_range(RNG, rad * 0.22f, rad * 0.46f);
        int flag = px_chance(RNG, 0.45f) ? PF_SMOKES | PF_BIG : 0;
        px_ps_spawn(&px_ps_shared, PK_FIRE, x + cosf(a) * d, y + sinf(a) * d, cosf(a) * sp, sinf(a) * sp * 0.8f - 40, life, 0, size, 0, flag);
    }
    for (int i = 0; i < 5; i++) {
        float a = px_range(RNG, -(float)M_PI, 0), d = px_range(RNG, rad * 0.1f, rad * 0.5f);
        float life = px_range(RNG, 0.9f, 1.5f), size = px_range(RNG, rad * 0.15f, rad * 0.26f), delay = px_range(RNG, 0.06f, 0.2f);
        px_ps_spawn(&px_ps_shared, PK_SMOKE, x + cosf(a) * d, y + sinf(a) * d, cosf(a) * 30, sinf(a) * 20 - 30, life, DARK_SMOKE, size, delay, PF_BIG);
    }
    int nsmoke = (int)px_round(8 * power);
    for (int i = 0; i < nsmoke; i++) {
        float a = px_range(RNG, -(float)M_PI, 0), d = px_range(RNG, 0, rad * 0.7f), sp = px_range(RNG, 15, 90);
        float life = px_range(RNG, 1.8f, 2.8f), size = px_range(RNG, rad * 0.26f, rad * 0.4f), delay = px_range(RNG, 0.12f, 0.45f);
        px_ps_spawn(&px_ps_shared, PK_SMOKE, x + cosf(a) * d, y + sinf(a) * d, cosf(a) * sp, sinf(a) * sp * 0.6f - 35, life, 0, size, delay, PF_BIG);
    }
    int nspark = (int)px_round(80 * power);
    for (int i = 0; i < nspark; i++) {
        float a = px_range(RNG, 0, PX_TAU), sp = px_range(RNG, 170, main ? 470 : 380);
        float life = px_range(RNG, 0.2f, 0.65f);
        px_ps_spawn(&px_ps_shared, PK_SPARK, x, y, cosf(a) * sp, sinf(a) * sp - 70, life, PX_WHITE, 1, 0, 0);
    }
    int nember = (int)px_round(30 * power);
    for (int i = 0; i < nember; i++) {
        float a = px_range(RNG, 0, PX_TAU), sp = px_range(RNG, 30, 150);
        float life = px_range(RNG, 1.4f, 3);
        px_ps_spawn(&px_ps_shared, PK_EMBER, x + cosf(a) * rad * 0.4f, y + sinf(a) * rad * 0.4f, cosf(a) * sp, sinf(a) * sp - 75, life, F[3], 1, 0, 0);
    }
    if (!main) return;
    // burning brands that land and keep the ground on fire
    for (int i = 0; i < 14; i++) {
        float a = -(float)M_PI / 2 + px_range(RNG, -1.3f, 1.3f), sp = px_range(RNG, 160, 340);
        float life = px_range(RNG, 0.8f, 1.5f);
        px_ps_spawn(&px_ps_shared, PK_BRAND, x, y, cosf(a) * sp, sinf(a) * sp, life, PX_WHITE, 1, 0, 0);
    }
    // the ground's part: dust rolling out along the floor, a dust column, grit and heavy rocks thrown up
    for (int i = 0; i < 18; i++) {
        float s = px_sign(RNG);
        float xx = s * px_range(RNG, 0, RAD * 0.6f), yy = -px_range(RNG, 1, 6);
        float vx = s * px_range(RNG, 3, 9) * RAD, vy = -px_range(RNG, 2, 15);
        float life = px_range(RNG, 1.3f, 2.2f), size = px_range(RNG, 8, 12), delay = px_range(RNG, 0, 0.06f);
        px_ps_spawn(&px_ps_shared, PK_SMOKE, xx, yy, vx, vy, life, ST.dust, size, delay, PF_BIG);
    }
    int ncol = (int)px_round(EARTH * 12);
    for (int i = 0; i < ncol; i++) {
        float xx = px_range(RNG, -0.3f, 0.3f) * RAD, yy = -px_range(RNG, 2, RAD * 0.6f);
        float vx = px_range(RNG, -15, 15), vy = -px_range(RNG, 60, 190) * EARTH * 0.6f;
        float life = px_range(RNG, 1.6f, 2.6f), size = px_range(RNG, 8, 12), delay = px_range(RNG, 0, 0.15f);
        px_ps_spawn(&px_ps_shared, PK_SMOKE, xx, yy, vx, vy, life, ST.dust, size, delay, PF_BIG);
    }
    int ngrit = (int)px_round(EARTH * RAD * 4);
    for (int i = 0; i < ngrit; i++) {
        float u = px_range(RNG, -1, 1), a = -(float)M_PI / 2 + u * 0.55f, sp = px_range(RNG, 5, 15) * RAD * (1 - 0.45f * fabsf(u));
        float life = px_range(RNG, 1.4f, 2.4f);
        int pick = (int)floorf(px_next(RNG) * 4);
        px_col pc = pick == 0 ? ST.light : pick == 3 ? ST.shade : ST.body;
        float sg = px_chance(RNG, 0.45f) ? 2 : 1;
        px_ps_spawn(&px_ps_shared, PK_GRIT, u * 0.25f * RAD, -1, cosf(a) * sp, sinf(a) * sp, life, pc, sg, 0, 0);
    }
    for (int i = 0; i < 26; i++) {
        int big = i < 10;
        int hot = px_chance(RNG, 0.45f);
        float sx = px_sign(RNG);
        float rx = px_range(RNG, -0.4f, 0.4f) * RAD;
        float vx = sx * px_range(RNG, 30, big ? 120 : 150);
        float vy = -px_range(RNG, big ? 280 : 320, big ? 480 : 560);
        float life = px_range(RNG, 3.6f, 5);
        float ang = px_range(RNG, 0, PX_TAU), va = px_range(RNG, -14, 14);
        float s = big ? px_range(RNG, 2.6f, 3.8f) : px_range(RNG, 1.2f, 2.4f);
        float heat = hot ? px_range(RNG, 0.6f, 1) : 0;
        px_bits_add(&ROCKS, rx, -4, vx, vy, 1, 0.3f, 0.3f, life, ang, va, s);
        px_bit *nb = &ROCKS.list[ROCKS.n - 1];
        nb->heat = heat;
        nb->id = next_id++;
        trail_t *tr = &TRAILS[nb->id % TRAIL_SLOTS];
        tr->id = nb->id;
        tr->n = 0;
    }
}

static trail_t *trail_of(const px_bit *b) {
    trail_t *tr = &TRAILS[b->id % TRAIL_SLOTS];
    return tr->id == b->id ? tr : NULL;
}

static void step(double dt) {
    float fdt = (float)dt;
    t_ += fdt;
    while (next_beat < 3 && t_ >= BLASTS[next_beat].t) blast(&BLASTS[next_beat++]);
    if (t_ > 0.08f) px_plume_update(&PLUME, fdt);
    float tx, ty, ttube, tring, tg;
    px_plume_shape(&PLUME, PLUME.t, &tx, &ty, &ttube, &tring, &tg);
    float k = 1 - px_smooth(2.2f, 3.1f, t_);
    float S_x = tx, S_y = ty, S_tube = ttube, S_ring = tring;
    // the column: smoke and fire boil up off the floor into the fireball, dust is drawn in along the ground
    if (t_ > 0.2f && t_ < 3.1f) {
        if (px_chance(RNG, 8 * k * fdt)) {
            float x = px_range(RNG, -10, 10), y = -px_range(RNG, 1, 6), vx = px_range(RNG, -8, 8), vy = -px_range(RNG, 40, 80);
            float life = px_range(RNG, 1.5f, 2.3f), size = px_range(RNG, 5, 8);
            px_ps_spawn(&px_ps_shared, PK_SMOKE, x, y, vx, vy, life, ST.dust, size, 0, PF_BIG);
        }
        if (t_ < 1.5f && px_chance(RNG, 16 * fdt)) {
            float x = px_range(RNG, -6, 6), y = -px_range(RNG, 4, 14), vx = px_range(RNG, -10, 10), vy = -px_range(RNG, 90, 150);
            float life = px_range(RNG, 0.5f, 0.8f), size = px_range(RNG, 4, 7.5f);
            int flag = px_chance(RNG, 0.5f) ? PF_SMOKES | PF_BIG : 0;
            px_ps_spawn(&px_ps_shared, PK_FIRE, x, y, vx, vy, life, 0, size, 0, flag);
        }
        if (t_ > 0.45f && px_chance(RNG, 12 * k * fdt)) {
            float s = px_sign(RNG);
            float x = s * px_range(RNG, 40, 120), y = -px_range(RNG, 1, 4), vx = -s * px_range(RNG, 10, 30), vy = -px_range(RNG, 0, 5);
            float life = px_range(RNG, 1.3f, 1.9f), size = px_range(RNG, 3.5f, 5.5f);
            px_ps_spawn(&px_ps_shared, PK_SMOKE, x, y, vx, vy, life, ST.dust, size, 0, PF_BIG);
        }
    }
    // the fireball sheds embers, then ash drifts down out of the cloud
    if (t_ > 0.3f && t_ < 3 && px_chance(RNG, 10 * px_plume_hot(&PLUME) * fdt)) {
        float a = px_range(RNG, 0, PX_TAU);
        float vx = cosf(a) * px_range(RNG, 40, 90), vy = -px_range(RNG, 10, 60), life = px_range(RNG, 1.2f, 2.4f);
        px_ps_spawn(&px_ps_shared, PK_EMBER, S_x + cosf(a) * (S_ring + S_tube), S_y + sinf(a) * S_tube * 0.5f, vx, vy, life, F[3], 1, 0, 0);
    }
    if (t_ > 1.4f && t_ < 4.6f && px_chance(RNG, 7 * fdt)) {
        float x = S_x + px_range(RNG, -1, 1) * (S_ring + S_tube), y = S_y + S_tube * 0.6f;
        float vx = px_range(RNG, -6, 6), vy = px_range(RNG, 0, 10), life = px_range(RNG, 2, 3);
        int pick = (int)floorf(px_next(RNG) * 3);
        px_col c = pick == 0 ? SM[1] : pick == 1 ? SM[2] : FLAKE_F2;
        float size = px_range(RNG, 0.6f, 1.2f);
        px_ps_spawn(&px_ps_shared, PK_FLAKE, x, y, vx, vy, life, c, size, 0, 0);
    }
    px_column_update(&COLUMN, fdt, S_y + S_tube * 0.45f, t_ > 0.22f && t_ < 2.5f ? 1 : 0);
    px_draft(&px_ps_shared, fdt, 0, S_y + S_tube * 0.4f, 9 + 7 * fminf(1, t_), 170, 4, 130, 12, 130, 1 - px_smooth(2.5f, 3.8f, t_));
    int j = 0;
    for (int i = 0; i < nflash; i++) { flashes[i].life -= fdt; if (flashes[i].life > 0) flashes[j++] = flashes[i]; }
    nflash = j;
    j = 0;
    for (int i = 0; i < nring; i++) { rings[i].life -= fdt; if (rings[i].life > 0) rings[j++] = rings[i]; }
    nring = j;
    // rocks: molten ones cool and trail smoke and flame; every hard landing kicks up dust
    for (int i = 0; i < ROCKS.n; i++) ROCKS.list[i].pvy = ROCKS.list[i].vy;
    px_bits_update(&ROCKS, fdt);
    for (int i = ROCKS.n - 1; i >= 0; i--) {
        px_bit *b = &ROCKS.list[i];
        if (b->x < X0 + 4 || b->x > X1 - 4) {
            memmove(b, b + 1, (size_t)(ROCKS.n - i - 1) * sizeof *b);
            ROCKS.n--;
            continue;
        }
        if (b->heat > 0) {
            b->heat = fmaxf(0, b->heat - fdt * 0.3f);
            if (!b->rest && b->heat > 0.25f) {
                trail_t *tr = trail_of(b);
                if (!tr) tr = &TRAILS[b->id % TRAIL_SLOTS], tr->id = b->id, tr->n = 0;
                if (tr->n < TRAIL_PTS) tr->pts[tr->n++] = (px_trail_pt){b->x, b->y, t_};
                else { memmove(&tr->pts[0], &tr->pts[1], (TRAIL_PTS - 1) * sizeof(px_trail_pt)); tr->pts[TRAIL_PTS - 1] = (px_trail_pt){b->x, b->y, t_}; }
                if (px_chance(RNG, 14 * fdt)) {
                    float vx = b->vx * 0.1f, vy = b->vy * 0.1f - 8, life = px_range(RNG, 0.16f, 0.3f), size = px_range(RNG, 1.2f, 2.2f);
                    px_ps_spawn(&px_ps_shared, PK_FIRE, b->x, b->y, vx, vy, life, 0, size, 0, 0);
                }
            } else if (b->rest && px_chance(RNG, 3 * b->heat * fdt)) {
                float vx = px_range(RNG, -3, 3), vy = -px_range(RNG, 5, 12), life = px_range(RNG, 0.8f, 1.4f), size = px_range(RNG, 1.6f, 2.6f);
                px_ps_spawn(&px_ps_shared, PK_SMOKE, b->x, b->y - 1, vx, vy, life, 0, size, 0, 0);
            }
        }
        int landed = (b->pvy > 0 && b->vy <= 0) || (b->rest && !b->dusted);
        if (landed && b->pvy > 60) {
            int nd = 2 + (int)px_round(b->s);
            for (int q = 0; q < nd; q++) {
                float x = b->x + px_range(RNG, -1.5f, 1.5f);
                float vx = px_sign(RNG) * px_range(RNG, 10, 50);
                float vy = -px_range(RNG, 2, 20), life = px_range(RNG, 0.3f, 0.7f), size = px_range(RNG, 1.3f, 1 + b->s);
                px_ps_spawn(&px_ps_shared, PK_DUST, x, -0.5f, vx, vy, life, ST.dust, size, 0, 0);
            }
            if (b->heat > 0.5f && !b->dusted) {
                float life = px_range(RNG, 1.2f, 2.2f);
                px_blazes_add(&BL, b->x, -0.25f, life, 0.45f);
            }
        }
        if (b->rest) b->dusted = 1;
        trail_t *tr = trail_of(b);
        if (tr) while (tr->n && t_ - tr->pts[0].t > 0.45f) { memmove(&tr->pts[0], &tr->pts[1], (size_t)(tr->n - 1) * sizeof(px_trail_pt)); tr->n--; }
    }
    px_blazes_update(&BL, fdt);
    px_ps_update(&px_ps_shared, fdt);
    px_ps_cull(&px_ps_shared, X0, Y0, X1, Y1);
    px_lights_update(&LIGHTS, fdt);
}

typedef struct { float u; } ring_alpha_ctx;
static float big_ring_alpha(float v, float ang, void *ctx) {
    (void)v;
    const ring_alpha_ctx *q = ctx;
    return sinf(ang) > 0 ? 0 : fminf(1, (1 - q->u) * 1.6f);
}

static void draw(float unused) {
    (void)unused;
    const float t = t_;
    // back: the scorch, the far half of the dome's band, the smoke and fire behind, the column, the plume's far lobes
    px_scorch(HR, 10, t, 52, 3.4f, 1 - px_smooth(DUR - 1.6f, DUR - 0.3f, t), 3);
    float k = t / 0.6f;
    px_col band_ramp[4] = {ST.body, ST.light, F[3], F[6]};
    if (k < 1) px_band(0, 0.5f, 132 * px_ease_out_cubic(k), 0.16f, fmaxf(1, 6 * (1 - k)), 1.15f - k, band_ramp, 1, 0);
    px_sim_draw(&px_ps_shared, FR, 0);
    float top = 0;
    { float tx, ty, ttube, tring, tg; px_plume_shape(&PLUME, PLUME.t, &tx, &ty, &ttube, &tring, &tg); top = ty + ttube * 0.45f; }
    px_column_draw(&COLUMN, top, FR, SM, 5, 1 - t / 1.4f, px_plume_hot(&PLUME));
    px_plume_draw(&PLUME, FR, SM, 5, NULL, NULL);
    px_blazes_draw_back(&BL);

    // front: the near half of the band, the first beat's dome and flare, the rocks, the front smoke and fire, the rings
    if (k < 1) px_band(0, 0.5f, 132 * px_ease_out_cubic(k), 0.16f, fmaxf(1, 6 * (1 - k)), 1.15f - k, band_ramp, 2, 0);
    // the first beat: a white hero frame, a dome of white-hot air that cools into the fire, a flare, a shell of light
    if (t < 0.04f) {
        px_dome(F, 0, 44, 1);
        pp_glow(0, -30, 68, PX_WHITE, 0.6f);
    } else if (t < 0.11f) px_dome(F, 0, 38 - (t - 0.04f) * 120, 1 - (t - 0.04f) / 0.07f);
    for (int i = 0; i < ROCKS.n; i++) {
        px_bit *b = &ROCKS.list[i];
        trail_t *tr = trail_of(b);
        if (tr && tr->n) px_trail(tr->pts, tr->n, t, FR, SM, 5, 0.45f, 0.6f + b->s * 0.3f, b->heat);
        px_rock(b, &ST, FR);
    }
    px_sim_draw(&px_ps_shared, FR, 1);
    if (t < 0.24f) px_flare(0, -14, 70 * powf(1 - t / 0.24f, 1.4f), 1 - t / 0.24f, F, 8);
    if (t < 0.5f) {
        float u = t / 0.5f, r = 34 + 80 * px_ease_out_cubic(u);
        px_col rc = u < 0.3f ? F[6] : u < 0.6f ? F[5] : F[3];
        ring_alpha_ctx ac = {u};
        px_ring_fa(0, 0, r, fmaxf(1, 3 * (1 - u) + 0.5f), rc, big_ring_alpha, &ac);
        px_glow_dome(0, 0, r, 6, F[4], 0.35f * (1 - u), -1000, -1000, 1000, 1000);
    }
    for (int i = 0; i < nflash; i++) {
        float k2 = flashes[i].life / flashes[i].max, r = flashes[i].r * (0.8f + 0.2f * k2);
        pp_circle_c(flashes[i].x, flashes[i].y, r + 1.2f, F[2]);
        pp_circle_c(flashes[i].x, flashes[i].y, r, k2 > 0.45f ? F[6] : F[5]);
        pp_circle_c(flashes[i].x, flashes[i].y, r * 0.6f, k2 > 0.45f ? PX_WHITE : F[6]);
    }
    for (int i = 0; i < nring; i++) {
        const ring_t *q = &rings[i];
        float k2 = q->life / q->max, e = 1 - powf(k2, 3);
        pp_ring_c(q->x, q->y, q->r0 + (q->r1 - q->r0) * e, fmaxf(1, q->thick * k2 + 0.4f), q->c, fminf(1, k2 * 1.6f));
    }
    // the fireball lights the floor under it while it burns
    float hot = px_plume_hot(&PLUME), flash = fmaxf(0, 1 - t / 0.9f);
    px_pool(0, 1, 150, 22, F[3], 0.24f * hot + 0.5f * flash * flash);
    px_lights_draw(&LIGHTS);
}

const px_effect_t px_fx_big_explosion = {
    .name = "big explosion", .kind = "explosion", .w = SIZE_W, .h = SIZE_H, .ox = ORIGIN_X, .oy = ORIGIN_Y, .duration = DUR,
    .loop = 0, .bg = PX_BG_GROUND, .draw = draw, .start = start, .step = step,
};
