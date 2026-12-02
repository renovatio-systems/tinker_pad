#include "scene.h"

#include <math.h>
#include <string.h>

#include "game.h"

#define SKY_TOP     40                  // the sky starts under the status band...
#define BASE_Y      280                 // ...and the silhouettes stand on the ground line
#define CYCLE_TICKS 14400               // dawn to dawn: 8 minutes
#define FIXED_U     840                 // thousandths into the cycle to stay at (840 is deep night); -1 runs dawn to dawn
#define TILE        512                 // the silhouettes repeat every 512 pixels
#define STRIPS      (GAME_H / GAME_STRIP_ROWS)
#define LAYERS      4                   // far mountains, hills and trees, temples, near trees and pillars

// ---- The sky ------------------------------------------------------------------------------------------
// The colours of the sky at some moments of the cycle (u in thousandths): the top, the horizon, how bright the land is, how many stars.
typedef struct { int u; uint8_t top[3], hor[3]; int light, stars; } key_t;
static const key_t keys[] = {
    {   0, { 72,  50, 118}, {255, 140,  78}, 190,  40},   // dawn: saffron and rose
    { 100, {105, 140, 215}, {255, 200, 140}, 235,   0},   // morning
    { 280, { 60, 130, 225}, {150, 205, 245}, 256,   0},   // day
    { 520, { 72, 125, 208}, {245, 215, 150}, 245,   0},   // afternoon, gold
    { 620, {112,  52, 120}, {255, 112,  48}, 175,   0},   // dusk: red and orange
    { 700, { 38,  26,  88}, {170,  62,  92}, 120, 120},   // twilight
    { 780, { 10,  10,  44}, { 34,  32,  82},  85, 256},   // night
    { 900, { 14,  14,  50}, { 60,  44,  98},  85, 256},   // deep night
    { 960, { 40,  32,  92}, {150,  76, 110}, 120, 150},   // before dawn
    {1000, { 72,  50, 118}, {255, 140,  78}, 190,  40},   // dawn again
};
#define N_KEYS ((int)(sizeof keys / sizeof keys[0]))

typedef struct { int top[3], hor[3], light, stars; int lay[LAYERS][3]; } snap_t;
static snap_t snaps[STRIPS];    // each strip keeps the sky it was drawn with a while, so only a strip or so changes on a tick
static snap_t *cur;             // the strip drawn last

static int tick_count;
static int u_now;               // thousandths into the cycle
static int sun_x, sun_y, sun_on, moon_x, moon_y, moon_on;
static int level_no = 1;

static int imax_(int a, int b) { return a > b ? a : b; }
static int lerp(int a, int b, int t, int d) { return a + (b - a) * t / d; }

static void sky_at(int u, snap_t *s) {
    int k = 0;
    while (k < N_KEYS - 2 && u >= keys[k + 1].u) k++;
    const key_t *a = &keys[k], *b = &keys[k + 1];
    int t = u - a->u, d = b->u - a->u;
    for (int i = 0; i < 3; i++) {
        s->top[i] = lerp(a->top[i], b->top[i], t, d);
        s->hor[i] = lerp(a->hor[i], b->hor[i], t, d);
    }
    s->light = lerp(a->light, b->light, t, d);
    s->stars = lerp(a->stars, b->stars, t, d);
}

static inline uint16_t rgb(int r, int g, int b) {
    if (r > 255) r = 255;
    if (g > 255) g = 255;
    if (b > 255) b = 255;
    return (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}

// How each level colours its silhouettes (out of 256), and how dark the layers are: far, middle, near.
static const int tint[4][3] = {{210, 256, 200}, {256, 230, 190}, {200, 170, 256}, {256, 170, 170}};
static const int shade[LAYERS] = {236, 190, 130, 84};

static void refresh(int s) {
    snap_t *p = &snaps[s];
    sky_at(u_now, p);
    for (int l = 0; l < LAYERS; l++)
        for (int i = 0; i < 3; i++) {
            int m = (p->hor[i] * 3 + p->top[i]) / 4;            // the silhouettes take the colour of the sky behind them
            p->lay[l][i] = m * shade[l] / 256 * tint[level_no - 1][i] / 256;
        }
}

// ---- The silhouettes ---------------------------------------------------------------------------------
// Each layer is a tile of columns, each column a span of height above the ground line: from lo up to hi (hi 0: nothing). A gap under a
// span is how a palm's fronds and a gate's arch stay open.
static uint8_t col_lo[LAYERS][TILE], col_hi[LAYERS][TILE];
static uint8_t body[TILE];           // the temple layer's columns that are walls (arches and lit windows)
static uint8_t det[LAYERS][TILE];    // bit 0: a carved rib, bit 1: snow
static int layer_max[LAYERS];

static void put(int l, int x, int lo, int hi) {
    x &= TILE - 1;
    if (hi > 255) hi = 255;
    if (lo < 0) lo = 0;
    if (hi <= lo) return;
    if (!col_hi[l][x]) { col_lo[l][x] = (uint8_t)lo; col_hi[l][x] = (uint8_t)hi; }
    else if (lo <= col_hi[l][x] && hi >= col_lo[l][x]) {     // they touch: one span
        if (lo < col_lo[l][x]) col_lo[l][x] = (uint8_t)lo;
        if (hi > col_hi[l][x]) col_hi[l][x] = (uint8_t)hi;
    } else if (hi > col_hi[l][x]) { col_lo[l][x] = (uint8_t)lo; col_hi[l][x] = (uint8_t)hi; }
    if (hi > layer_max[l]) layer_max[l] = hi;
}

static uint32_t rs;
static int rnd(int n) { rs = rs * 1664525u + 1013904223u; return (int)((rs >> 12) % (uint32_t)n); }

static void hills(int l, int base, int a1, int a2, int k1, int k2) {
    for (int x = 0; x < TILE; x++) {
        float v = a1 * sinf(6.2831853f * k1 * x / TILE + 1.0f) + a2 * sinf(6.2831853f * k2 * x / TILE + 2.3f);
        put(l, x, 0, base + (int)v);
    }
}

// Rough rock, for the caves and the court.
static void rocks(int l, int base, int amp) {
    int h = base;
    for (int x = 0; x < TILE; x++) {
        if (x % 16 == 0) h = base + rnd(amp);
        int tri = x % 16 < 8 ? x % 16 : 16 - x % 16;
        put(l, x, 0, h + tri * 2);
    }
}

// A shikhara: the curved, stepped tower of a North Indian temple, with its kalash and a flag on top.
static void shikhara(int l, int cx, int half, int H, int mark) {
    int tiers = 9;
    if (half >= 34) { shikhara(l, cx - half * 3 / 4, half / 3, H * 55 / 100, 0); shikhara(l, cx + half * 3 / 4, half / 3, H * 55 / 100, 0); }  // the small towers on its sides
    for (int dx = -half; dx <= half; dx++) {
        float f = fabsf((float)dx) / half;
        float h = H * powf(1.0f - powf(f, 1.7f), 0.85f);
        int step = (int)(h * tiers / H);
        int top = step * H / tiers + ((dx & 3) == 0 ? -2 : 0);   // ribs
        put(l, cx + dx, 0, top < 14 ? 14 : top);
        if (((cx + dx) & 3) == 0) det[l][(cx + dx) & (TILE - 1)] |= 1;
        if (mark && f < 0.6f) body[(cx + dx) & (TILE - 1)] = 1;
    }
    for (int dx = -half - 8; dx <= half + 8; dx++) put(l, cx + dx, 0, 12);      // the plinth
    put(l, cx - 3, H - 2, H + 5); put(l, cx - 2, H - 2, H + 9); put(l, cx - 1, H - 2, H + 12); put(l, cx, H - 2, H + 14);
    put(l, cx + 1, H - 2, H + 12); put(l, cx + 2, H - 2, H + 9); put(l, cx + 3, H - 2, H + 5);
    for (int y = H + 14; y < H + 30; y++) put(l, cx, y, y + 1);                    // the flag pole
    for (int dx = 1; dx < 9; dx++) put(l, cx + dx, H + 30 - dx / 3 - 8, H + 30 - dx / 3);   // and its pennant
}

// A gopuram: the tiered gateway tower of a South Indian temple, a stack of shrinking storeys under a barrel roof.
static void gopuram(int l, int cx, int half, int H, int tiers, int mark) {
    for (int t = 0; t < tiers; t++) {
        int w = half * (tiers - t) / tiers + 4;
        int top = H * (t + 1) / tiers;
        for (int dx = -w; dx <= w; dx++) {
            put(l, cx + dx, 0, top - ((dx & 7) == 0 ? 2 : 0));
            if (mark && dx > -w + 3 && dx < w - 3) body[(cx + dx) & (TILE - 1)] = 1;
        }
    }
    int wr = half / tiers + 6;                                                   // the barrel roof
    for (int dx = -wr; dx <= wr; dx++) put(l, cx + dx, 0, H + (int)(10.0f * sqrtf(1.0f - (float)(dx * dx) / (wr * wr))));
    for (int k = -1; k <= 1; k++) for (int y = 0; y < 8; y++) put(l, cx + k * (wr * 2 / 3), H + 8 + y, H + 9 + y);   // kalash
}

// A dome on a drum, with a finial.
static void dome(int l, int cx, int r, int drum, int mark) {
    for (int dx = -r; dx <= r; dx++) {
        put(l, cx + dx, 0, drum + (int)sqrtf((float)(r * r - dx * dx)));
        if (mark) body[(cx + dx) & (TILE - 1)] = 1;
    }
    for (int dx = -r - 5; dx <= r + 5; dx++) put(l, cx + dx, 0, drum - 4);
    for (int y = 0; y < 14; y++) put(l, cx, drum + r + y - 2, drum + r + y - 1);
    put(l, cx - 1, drum + r + 8, drum + r + 11); put(l, cx + 1, drum + r + 8, drum + r + 11);
}

// A chhatri: a little domed kiosk on four slim posts.
static void chhatri(int l, int cx, int base, int w) {
    for (int dx = -w; dx <= w; dx++) {
        int a = dx < 0 ? -dx : dx;
        if (a >= w - 1) put(l, cx + dx, 0, base + 14);                       // the posts
        else put(l, cx + dx, base + 14, base + 17);                          // the floor of the dome
        if (a < w) put(l, cx + dx, base + 17, base + 17 + (int)sqrtf((float)(w * w - dx * dx)));
    }
    put(l, cx, base + 17 + w, base + 17 + w + 6);
}

// A round tree, a canopy on a trunk: the banyan and the mango of an Indian garden.
static void tree(int l, int x, int H, int r) {
    for (int dx = -1; dx <= 1; dx++) put(l, x + dx, 0, H - r / 2);
    for (int dx = -r; dx <= r; dx++) {
        int d = (int)sqrtf((float)(r * r - dx * dx)), bump = ((dx * 5 + x) & 7) < 2 ? 2 : 0;
        put(l, x + dx, H - r / 2 - d / 2 - 2, H - r / 2 + d + bump);
    }
}

static void treeline(int l, int base, int n, int rmin, int rmax) {
    for (int k = 0; k < n; k++) { int r = rmin + rnd(rmax - rmin + 1); tree(l, TILE * k / n + rnd(20), base + r + rnd(10), r); }
}

// Far mountains with their snow.
static void mountains(int l, int base, int n) {
    for (int k = 0; k < n; k++) {
        int cx = TILE * k / n + rnd(40), h = base + rnd(base / 2), w = h * 2 + rnd(40);
        for (int dx = -w; dx <= w; dx++) {
            int a = dx < 0 ? -dx : dx;
            int v = h - a * h / w + ((dx * 7 + k * 13) & 7) / 3;
            put(l, cx + dx, 0, v);
            if (v > h - 14) det[l][(cx + dx) & (TILE - 1)] |= 2;
        }
    }
}

// A coconut palm: a thin trunk and a drooping fan of fronds.
static void palm(int l, int x, int H) {
    for (int dx = 0; dx < 3; dx++) put(l, x + dx, 0, H);
    for (int dx = -26; dx <= 28; dx++) {
        int a = dx < 0 ? -dx : dx;
        int hi = H + 14 - a * 55 / 100;                      // the fronds arch up and droop
        int lo = hi - 7 - ((dx & 3) == 0 ? 3 : 0);
        if (a < 4) lo = H - 6;
        put(l, x + dx + 1, lo, hi);
    }
}

// A torana: a gate of two posts and a curved beam.
static void torana(int l, int cx, int half, int H) {
    for (int dx = -half - 4; dx <= half + 4; dx++) {
        int a = dx < 0 ? -dx : dx;
        if (a >= half - 3) put(l, cx + dx, 0, H);
        float c = 1.0f - (float)(a * a) / ((half + 4) * (half + 4));
        put(l, cx + dx, H - 8, H + 4 + (int)(10 * c));
    }
}

// A lamp pillar with its bowl, and a carved capital.
static void stambha(int l, int x, int H, int wide) {
    for (int dx = 0; dx < wide; dx++) put(l, x + dx, 0, H);
    for (int dx = -4; dx < wide + 4; dx++) put(l, x + dx, H - 4, H + 4);
    for (int dx = -2; dx < wide + 2; dx++) put(l, x + dx, 0, 6);
}

void scene_start(int level) {
    level_no = level < 1 ? 1 : level > 4 ? 4 : level;
    memset(col_lo, 0, sizeof col_lo);
    memset(col_hi, 0, sizeof col_hi);
    memset(body, 0, sizeof body);
    memset(det, 0, sizeof det);
    for (int l = 0; l < LAYERS; l++) layer_max[l] = 0;
    rs = 777u * (uint32_t)level_no;

    switch (level_no) {
    case 1:     // the Jungle Ruins: broken towers in the trees
        mountains(0, 90, 4);
        hills(1, 50, 16, 8, 2, 5); treeline(1, 40, 22, 9, 16);
        shikhara(2, 70, 36, 120, 1); shikhara(2, 300, 30, 80, 1); gopuram(2, 440, 40, 70, 4, 1);
        chhatri(2, 190, 40, 9);
        for (int x = 20; x < TILE; x += 86) palm(3, x + rnd(30), 95 + rnd(40));
        torana(3, 260, 40, 110);
        break;
    case 2:     // the Sun Temple: great shikharas and domes
        mountains(0, 80, 5);
        hills(1, 50, 14, 8, 2, 6); treeline(1, 38, 14, 8, 12);
        shikhara(2, 80, 44, 150, 1); dome(2, 210, 30, 40, 1); shikhara(2, 340, 36, 112, 1); dome(2, 450, 24, 34, 1);
        chhatri(2, 150, 30, 8); chhatri(2, 400, 30, 8);
        palm(3, 30, 105); palm(3, 190, 120); palm(3, 420, 100);
        torana(3, 300, 44, 118);
        break;
    case 3:     // the Shadow Caves: rock-cut gopurams between the rocks
        mountains(0, 100, 4);
        rocks(1, 60, 40);
        gopuram(2, 120, 46, 130, 6, 1); gopuram(2, 380, 38, 100, 5, 1); chhatri(2, 250, 20, 8);
        for (int x = 20; x < TILE; x += 128) stambha(3, x, 80 + (x / 128 % 2) * 20, 5);
        break;
    default:    // the Asura Court: a hall of pillars before a fortress of towers
        mountains(0, 100, 5);
        rocks(1, 70, 36);
        gopuram(2, 90, 52, 150, 7, 1); shikhara(2, 280, 40, 130, 1); gopuram(2, 440, 40, 110, 5, 1);
        for (int x = 10; x < TILE; x += 96) stambha(3, x, 110, 9);
        break;
    }
    for (int s = 0; s < STRIPS; s++) refresh(s);
}

void scene_reset(void) {
    tick_count = 0;
    u_now = 0;
    scene_update();
}

void scene_update(void) {
    tick_count++;
    u_now = FIXED_U >= 0 ? FIXED_U : (int)((tick_count % CYCLE_TICKS) * 1000 / CYCLE_TICKS);
    // the sun crosses the sky from dawn until just before dusk, the moon from dusk until just after dawn
    sun_on = u_now < 680;
    if (sun_on) {
        float s = u_now / 680.0f;
        sun_x = 30 + (int)(420 * s);
        sun_y = 262 - (int)(190 * sinf(3.14159265f * s));
    }
    int m = u_now >= 660 ? u_now - 660 : u_now + 340;
    moon_on = m < 400;
    if (moon_on) {
        float s = m / 400.0f;
        moon_x = 30 + (int)(420 * s);
        moon_y = 262 - (int)(190 * sinf(3.14159265f * s));
    }
    refresh(tick_count % STRIPS);
}

// ---- Drawing -----------------------------------------------------------------------------------------
static const int16_t star_xy[40][2] = {
    {18, 52}, {52, 90}, {96, 60}, {130, 120}, {168, 70}, {205, 104}, {240, 56}, {272, 136}, {310, 82}, {348, 50},
    {382, 112}, {418, 66}, {452, 98}, {470, 140}, {34, 150}, {78, 176}, {150, 160}, {222, 150}, {290, 176}, {334, 148},
    {404, 168}, {440, 188}, {60, 214}, {112, 202}, {186, 196}, {262, 210}, {316, 200}, {372, 214}, {428, 210}, {466, 58},
    {10, 104}, {146, 54}, {196, 74}, {254, 98}, {364, 84}, {398, 46}, {120, 142}, {330, 120}, {88, 128}, {456, 164},
};

uint16_t scene_shade(uint16_t c) {
    int light = cur ? cur->light : 256;
    int k = 110 + light * 146 / 256;           // 110 (night) .. 256 (day)
    int r = ((c >> 11) & 31) * k >> 8, g = ((c >> 5) & 63) * k >> 8, b = (c & 31) * k >> 8;
    return (uint16_t)(r << 11 | g << 5 | b);
}

static void set(uint16_t *strip, int y0, int rows, int x, int y, uint16_t c) {
    if (x >= 0 && x < GAME_W && y >= y0 && y < y0 + rows) strip[(y - y0) * GAME_W + x] = c;
}

static inline void unpack(uint16_t c, int *r, int *g, int *b) { *r = (c >> 8) & 0xF8; *g = (c >> 3) & 0xFC; *b = (c << 3) & 0xF8; }

// A soft glow of light around the sun or the moon: adds `power` (out of 64) at the middle, fading to nothing at `rad`.
static void glow(uint16_t *strip, int y0, int rows, int cx, int cy, int rad, int power, int wr, int wg, int wb) {
    int r2 = rad * rad;
    for (int y = imax_(y0, cy - rad); y < y0 + rows && y <= cy + rad; y++) {
        if (y < SKY_TOP) continue;
        uint16_t *row = strip + (y - y0) * GAME_W;
        for (int x = imax_(0, cx - rad); x < GAME_W && x <= cx + rad; x++) {
            int dx = x - cx, dy = y - cy, d2 = dx * dx + dy * dy;
            if (d2 >= r2) continue;
            int k = (r2 - d2) * power / r2;           // 0 .. power, quadratic fall-off
            k = k * (r2 - d2) / r2;
            int r, g, b;
            unpack(row[x], &r, &g, &b);
            row[x] = rgb(r + k * wr / 16, g + k * wg / 16, b + k * wb / 16);
        }
    }
}

// Clouds drift slowly: each is a few overlapping ellipses, lit on top and shaded underneath.
static const struct { int16_t x, y; uint8_t w, h; } clouds[] = {
    {40, 78, 40, 11}, {210, 60, 52, 13}, {390, 96, 44, 12}, {120, 132, 36, 9}, {300, 150, 48, 10}, {450, 54, 34, 9}, {20, 170, 30, 8},
};

static void draw_clouds(uint16_t *strip, int y0, int rows, const snap_t *p) {
    int bright = 70 + p->light * 186 / 256;   // dim at night
    int lit[3], dim[3];
    for (int i = 0; i < 3; i++) {
        lit[i] = (255 + p->hor[i]) / 2 * bright / 256;
        dim[i] = (p->top[i] + p->hor[i]) / 2 * bright / 256;
    }
    uint16_t cl = rgb(lit[0], lit[1], lit[2]), cm = rgb((lit[0] + dim[0]) / 2, (lit[1] + dim[1]) / 2, (lit[2] + dim[2]) / 2), cd = rgb(dim[0], dim[1], dim[2]);
    for (unsigned k = 0; k < sizeof clouds / sizeof clouds[0]; k++) {
        int w = clouds[k].w, h = clouds[k].h, cy = clouds[k].y;
        if (cy + h * 2 < y0 || cy - h * 2 >= y0 + rows) continue;
        int cx = (clouds[k].x + tick_count / 8 + 100) % (GAME_W + 200) - 100;
        for (int y = imax_(y0, cy - h * 2); y < y0 + rows && y < cy + h * 2; y++) {
            uint16_t *row = strip + (y - y0) * GAME_W;
            for (int x = imax_(0, cx - w * 2); x < GAME_W && x < cx + w * 2; x++) {
                int in = 0, top = 0;
                static const int8_t part[4][4] = {{0, 0, 10, 10}, {-6, 3, 7, 8}, {6, 4, 8, 7}, {2, -5, 6, 8}};   // x, y, width, height in tenths of w, h
                for (int e = 0; e < 4; e++) {
                    int ex = w * part[e][2] / 10, ey = h * part[e][3] / 10;
                    if (ex < 2 || ey < 2) continue;
                    int dx = x - cx - w * part[e][0] / 5, dy = y - cy - h * part[e][1] / 5;
                    if (dx * dx * ey * ey + dy * dy * ex * ex < ex * ex * ey * ey) { in = 1; if (dy < -ey / 3) top = 1; }
                }
                if (!in) continue;
                int below = y - cy;
                row[x] = top || below < -h / 4 ? cl : below < h / 3 ? cm : cd;
            }
        }
    }
}

void scene_draw(uint16_t *strip, int y0, int rows, int cam_x) {
    int s = y0 / GAME_STRIP_ROWS;
    snap_t *p = &snaps[s < STRIPS ? s : STRIPS - 1];
    cur = p;
    if (y0 + rows <= SKY_TOP) return;

    // the sky, a row at a time
    for (int r = 0; r < rows; r++) {
        int y = y0 + r;
        if (y < SKY_TOP) continue;
        int t = (y - SKY_TOP) * 256 / (BASE_Y - SKY_TOP);
        if (t > 256) t = 256;
        t = t * t / 256 * 120 / 256 + t * 136 / 256;       // the horizon colour hugs the horizon: the sky stays deeper for longer
        uint16_t c = rgb(p->top[0] + (p->hor[0] - p->top[0]) * t / 256, p->top[1] + (p->hor[1] - p->top[1]) * t / 256,
                         p->top[2] + (p->hor[2] - p->top[2]) * t / 256);
        uint16_t *row = strip + r * GAME_W;
        for (int x = 0; x < GAME_W; x++) row[x] = c;
    }

    // the glow around the sun, stronger when it is low, and a faint one round the moon
    if (sun_on) {
        int low = sun_y > 190 ? 64 : 24 + (sun_y > 120 ? (sun_y - 120) * 40 / 70 : 0);
        glow(strip, y0, rows, sun_x, sun_y, 110, low, 24, 15, 7);
    }
    if (moon_on) glow(strip, y0, rows, moon_x, moon_y, 46, 22, 7, 9, 14);

    // stars, twinkling
    if (p->stars > 20) {
        int v = 90 + p->stars * 165 / 256;
        for (int i = 0; i < 40; i++) {
            if (((tick_count >> 2) + i * 7) % 23 == 0) continue;
            set(strip, y0, rows, star_xy[i][0], star_xy[i][1], rgb(v, v, v - 20));
            if (i % 5 == 0) {
                set(strip, y0, rows, star_xy[i][0] + 1, star_xy[i][1], rgb(v / 2, v / 2, v / 2));
                set(strip, y0, rows, star_xy[i][0], star_xy[i][1] + 1, rgb(v / 2, v / 2, v / 2));
                set(strip, y0, rows, star_xy[i][0] - 1, star_xy[i][1], rgb(v / 2, v / 2, v / 2));
                set(strip, y0, rows, star_xy[i][0], star_xy[i][1] - 1, rgb(v / 2, v / 2, v / 2));
            }
        }
    }

    draw_clouds(strip, y0, rows, p);

    // the sun: a disc with eight rays, red near the horizon, gold high up
    if (sun_on && sun_y - 34 < y0 + rows && sun_y + 34 >= y0) {
        int low = sun_y > 200 ? (sun_y - 200) * 256 / 62 : 0;
        if (low > 256) low = 256;
        uint16_t core = rgb(255, 236 - low * 100 / 256, 150 - low * 100 / 256), ray = rgb(255, 205 - low * 80 / 256, 90 - low * 50 / 256);
        uint16_t edge = rgb(255, 200 - low * 80 / 256, 100 - low * 60 / 256);
        for (int y = imax_(y0, sun_y - 34); y < y0 + rows && y <= sun_y + 34; y++)
            for (int x = sun_x - 34; x <= sun_x + 34; x++) {
                int dx = x - sun_x, dy = y - sun_y, d2 = dx * dx + dy * dy;
                if (d2 <= 14 * 14) set(strip, y0, rows, x, y, core);
                else if (d2 <= 18 * 18) set(strip, y0, rows, x, y, edge);
                else if (d2 <= 34 * 34 && d2 > 22 * 22) {
                    int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy, dd = ax - ay < 0 ? ay - ax : ax - ay;
                    if (ax <= 1 || ay <= 1 || dd <= 1) set(strip, y0, rows, x, y, ray);
                }
            }
    }
    // the moon: a crescent
    if (moon_on && moon_y - 14 < y0 + rows && moon_y + 14 >= y0) {
        uint16_t mc = rgb(236, 236, 214);
        for (int y = imax_(y0, moon_y - 14); y < y0 + rows && y <= moon_y + 14; y++)
            for (int x = moon_x - 14; x <= moon_x + 14; x++) {
                int dx = x - moon_x, dy = y - moon_y, ex = dx - 6, ey = dy + 4;
                if (dx * dx + dy * dy <= 13 * 13 && ex * ex + ey * ey > 11 * 11) set(strip, y0, rows, x, y, mc);
            }
    }

    // the silhouettes, far to near. Each row of a layer has its own colour, which goes misty towards the ground; the top edge catches the light.
    static const int speed[LAYERS] = {1, 3, 5, 9};          // sixteenths of the camera's speed
    static const int mist[LAYERS] = {150, 110, 70, 40};     // how misty the bottom gets, out of 256
    int night = p->stars > 128;
    for (int l = 0; l < LAYERS; l++) {
        if (y0 + rows <= BASE_Y - layer_max[l]) continue;
        uint16_t body_c[GAME_STRIP_ROWS], dark_c[GAME_STRIP_ROWS];
        for (int r = 0; r < rows; r++) {
            int hh = BASE_Y - (y0 + r), m = hh < 90 ? (90 - hh) * mist[l] / 90 : 0;
            int c[3], d[3];
            for (int i = 0; i < 3; i++) {
                c[i] = p->lay[l][i] + (p->hor[i] * 3 / 4 - p->lay[l][i]) * m / 256;
                d[i] = c[i] * 66 / 100;
            }
            body_c[r] = rgb(c[0], c[1], c[2]);
            dark_c[r] = rgb(d[0], d[1], d[2]);
        }
        int rim[3];
        for (int i = 0; i < 3; i++) rim[i] = p->lay[l][i] * 3 / 2 + (p->hor[i] - p->lay[l][i]) / 5 + 6;
        uint16_t rim_c = rgb(rim[0], rim[1], rim[2]), snow_c = rgb((p->hor[0] / 2 + 120) * p->light / 256, (p->hor[1] / 2 + 120) * p->light / 256, (p->hor[2] / 2 + 130) * p->light / 256);
        int off = (cam_x * speed[l]) >> 4;
        for (int x = 0; x < GAME_W; x++) {
            int i = (x + off) & (TILE - 1);
            int hi = col_hi[l][i];
            if (!hi) continue;
            int ya = BASE_Y - hi, yb = BASE_Y - col_lo[l][i];
            int top = ya;
            if (ya < y0) ya = y0;
            if (yb > y0 + rows) yb = y0 + rows;
            int temple = l == 2 && body[i], ribbed = det[l][i] & 1, snowy = det[l][i] & 2;
            for (int y = ya; y < yb; y++) {
                int r = y - y0, hh = BASE_Y - y;
                uint16_t c = body_c[r];
                if (y - top < 2) c = rim_c;
                else if (snowy && y - top < 13 && hi > 30) c = snow_c;
                else if (ribbed && y - top > 3 && hh > 10) c = dark_c[r];
                else if (temple) {
                    if (hh % 15 == 0) c = dark_c[r];                             // the line between two storeys
                    else if (hh < 26 && hh > 4) {                                // an arcade of arches along the foot
                        int u = (i % 12) - 6, v = hh - 14;
                        if ((hh <= 14 && u >= -2 && u <= 2) || (u * u + v * v <= 6 && hh > 14)) c = night ? rgb(255, 176, 70) : dark_c[r];
                    } else if (night && hh > 30 && (i & 7) < 2 && hh % 18 > 11) c = rgb(255, 190, 80);   // a lit window
                }
                strip[r * GAME_W + x] = c;
            }
        }
    }
}
