/*
 * boids.c - see boids.h. Line-by-line port of flock.gd, facing.gd, lake.gd
 * from SpriteCook's Godot boids project (no license file in the original).
 */
#include "boids.h"
#include <math.h>

#if defined(BOIDS_DOUBLE) && BOIDS_DOUBLE
#define S(x) sqrt(x)
#define SIN(x) sin(x)
#define COS(x) cos(x)
#define FLOOR(x) floor(x)
#define POW(x, y) pow(x, y)
#define ATAN2(y, x) atan2(y, x)
#define FMOD(x, y) fmod(x, y)
#define LROUND(x) lround(x)
#else
#define S(x) sqrtf(x)
#define SIN(x) sinf(x)
#define COS(x) cosf(x)
#define FLOOR(x) floorf(x)
#define POW(x, y) powf(x, y)
#define ATAN2(y, x) atan2f(y, x)
#define FMOD(x, y) fmodf(x, y)
#define LROUND(x) lroundf(x)
#endif

#define TAU ((breal)6.28318530717958647692)
#define EPS ((breal)1e-9)

static inline breal bmax(breal a, breal b) { return a > b ? a : b; }
static inline breal bmin(breal a, breal b) { return a < b ? a : b; }
static inline breal bclamp(breal x, breal lo, breal hi) { return x < lo ? lo : x > hi ? hi : x; }
static inline breal fposmod(breal x, breal y) {
    breal r = FMOD(x, y);
    return r < 0 ? r + y : r;
}

/* ---- lake.gd numbers ------------------------------------------------------ */
const boids_cfg_t BOIDS_BIRDS = {
    .count = 24, .seed = 7,
    .radius = 30, .sep_radius = 12,
    .w_sep = 1.5, .w_ali = 0.9, .w_coh = 0.4, .w_goal = 2.4, .w_avoid = 2.6, .w_flee = 0,
    .vmin = 25, .vmax = 200, .acc = 500,
    .slack = 22, .wander = 4, .lag = 1.34,
    .period = 6, .cx = 255, .a = 160, .cy = 106, .b = 28, .c = 20,
    .margin = 6, .left = -1e6, .right = 1e6, .top = -1e6, .bottom = 165,
    .flee_radius = 0, .flee_down = 0,
};
const boids_cfg_t BOIDS_FISH = {
    .count = 20, .seed = 11,
    .radius = 34, .sep_radius = 12,
    .w_sep = 1.8, .w_ali = 2.5, .w_coh = 0.7, .w_goal = 1.3, .w_avoid = 3.0, .w_flee = 3.5,
    .vmin = 25, .vmax = 56, .acc = 200,
    .slack = 16, .wander = 1.5, .lag = 1.5,
    .period = 12, .cx = 285, .a = 95, .cy = 206, .b = 9, .c = 0,
    .margin = 9, .left = 172, .right = 398, .top = 184, .bottom = 230,
    .flee_radius = 40, .flee_down = 0.6,
};

/* ---- flock.gd -------------------------------------------------------------- */
static breal next_rand(flock_t *f) {
    /* same LCG as the Godot/Python versions, so the flocks start identically */
    f->rand = (f->rand * 1103515245ull + 12345ull) % 2147483648ull;
    return (breal)((double)f->rand / 2147483648.0);
}

typedef struct { breal x, y, vx, vy; } goal_t;

static goal_t goal(const flock_t *f, int i, breal t) {
    const boids_cfg_t *c = f->cfg;
    if (f->lead_on) {   /* follow the game's leader point: a loose blob around it */
        breal wob = TAU * f->wob_k[i] * fposmod(t, 12) / 12;
        breal r = c->lead_r * f->space[i];
        goal_t g;
        g.x = f->lead_x + r * COS(f->wob_px[i]) + c->wander * SIN(wob + f->wob_px[i]);
        g.y = f->lead_y + (breal)0.5 * r * SIN(f->wob_py[i]) + c->wander * SIN(wob + f->wob_py[i]);
        g.vx = f->lead_vx;
        g.vy = f->lead_vy;
        return g;
    }
    breal w = TAU / c->period;
    breal u = w * fposmod(t - f->lag[i], c->period);
    breal cu = COS(u), su = SIN(u);
    breal wob = TAU * f->wob_k[i] * fposmod(t, 12) / 12;
    goal_t g;
    g.x = c->cx + c->a * cu + c->wander * SIN(wob + f->wob_px[i]);
    g.y = c->cy + c->b * su - c->c * cu * cu + c->wander * SIN(wob + f->wob_py[i]);
    g.vx = -c->a * su * w;
    g.vy = (c->b * cu + 2 * c->c * cu * su) * w;
    return g;
}

static void cap(breal x, breal y, breal m, breal *ox, breal *oy) {
    breal l = S(x * x + y * y);
    breal k = l > m ? m / l : 1;
    *ox = x * k;
    *oy = y * k;
}

/* Reynolds steering: desired velocity (that way at `speed`) minus current, capped. */
static void steer(const flock_t *f, int i, breal dx, breal dy, breal speed, breal acc,
                  breal *ox, breal *oy) {
    breal l = bmax(S(dx * dx + dy * dy), EPS);
    cap(dx / l * speed - f->vx[i], dy / l * speed - f->vy[i], acc, ox, oy);
}

void flock_init(flock_t *f, const boids_cfg_t *cfg, breal t0) {
    f->cfg = cfg;
    f->n = cfg->count > BOIDS_MAX ? BOIDS_MAX : cfg->count;
    f->rand = cfg->seed;
    f->threat_on = 0;
    f->threat_x = f->threat_y = 0;
    for (int i = 0; i < f->n; i++) {
        f->top[i] = cfg->vmax * ((breal)0.8 + (breal)0.4 * next_rand(f));
        f->space[i] = (breal)0.7 + (breal)0.6 * next_rand(f);
        f->lag[i] = bmin(POW(next_rand(f), (breal)1.6), (breal)0.8) * cfg->lag;
        f->wob_k[i] = 2 + FLOOR(3 * next_rand(f));
        f->wob_px[i] = TAU * next_rand(f);
        f->wob_py[i] = TAU * next_rand(f);
        goal_t g = goal(f, i, t0);
        f->px[i] = g.x + 12 * next_rand(f) - 6;
        f->py[i] = g.y + 12 * next_rand(f) - 6;
        f->vx[i] = g.vx;
        f->vy[i] = g.vy;
        f->ax[i] = f->ay[i] = 0;
        f->scared[i] = 0;
        f->left[i] = 0;
        f->since[i] = 12;
        f->pitch[i] = 0;
        f->alive[i] = 1;
        f->dive[i] = 0;
    }
    f->lead_on = 0;
    f->lead_x = f->lead_y = f->lead_vx = f->lead_vy = 0;
}

void flock_step(flock_t *f, breal t, breal dt) {
    const boids_cfg_t *c = f->cfg;
    const int n = f->n;
    const breal r2 = c->radius * c->radius;
    const breal acc = c->acc;
    breal ox, oy;

    for (int i = 0; i < n; i++) {
        if (!f->alive[i]) continue;
        if (f->dive[i]) { f->ax[i] = f->ay[i] = 0; f->scared[i] = 0; continue; }   /* flown by the game */
        int cnt = 0, close = 0;
        breal avx = 0, avy = 0, cx = 0, cy = 0, sx = 0, sy = 0;
        const breal rs = c->sep_radius * f->space[i];
        const breal rs2 = rs * rs;
        const breal pxi = f->px[i], pyi = f->py[i];

        for (int j = 0; j < n; j++) {        /* 24*23 = 552 checks per tick */
            if (j == i || !f->alive[j]) continue;
            breal dx = pxi - f->px[j], dy = pyi - f->py[j];
            breal d2 = dx * dx + dy * dy;
            if (d2 < r2) {
                cnt++;
                avx += f->vx[j]; avy += f->vy[j];
                cx += f->px[j];  cy += f->py[j];
            }
            if (d2 < rs2) {
                close = 1;
                sx += dx / d2; sy += dy / d2;
            }
        }
        breal fx = 0, fy = 0;
        if (close) {                                   /* separation */
            steer(f, i, sx, sy, c->vmax, acc, &ox, &oy);
            fx += c->w_sep * ox; fy += c->w_sep * oy;
        }
        if (cnt > 0) {
            steer(f, i, avx, avy, c->vmax, acc, &ox, &oy);   /* alignment */
            fx += c->w_ali * ox; fy += c->w_ali * oy;
            steer(f, i, cx / cnt - pxi, cy / cnt - pyi, c->vmax, acc, &ox, &oy); /* cohesion */
            fx += c->w_coh * ox; fy += c->w_coh * oy;
        }
        /* goal: its own speed plus a pull back beyond `slack` px */
        goal_t g = goal(f, i, t);
        breal gx = g.x - pxi, gy = g.y - pyi;
        breal gd = S(gx * gx + gy * gy);
        breal pull = bmax(gd - c->slack, 0) * (breal)1.5 / bmax(gd, EPS);
        breal wx = g.vx + gx * pull, wy = g.vy + gy * pull;
        breal wl = S(wx * wx + wy * wy);
        if (wl > c->vmax) { wx *= c->vmax / wl; wy *= c->vmax / wl; }
        cap(wx - f->vx[i], wy - f->vy[i], acc, &ox, &oy);
        fx += c->w_goal * ox; fy += c->w_goal * oy;

        /* soft walls: push grows over `margin` px, up to 3x */
        breal m = c->margin, wall = c->w_avoid * acc;
        fx += wall * bclamp((c->left + m - pxi) / m, 0, 3);
        fx -= wall * bclamp((pxi - (c->right - m)) / m, 0, 3);
        fy += wall * bclamp((c->top + m - pyi) / m, 0, 3);
        fy -= wall * bclamp((pyi - (c->bottom - m)) / m, 0, 3);

        f->scared[i] = 0;
        if (f->threat_on) {
            breal tx = pxi - f->threat_x, ty = pyi - f->threat_y;
            if (S(tx * tx + ty * ty * (breal)0.5625) < c->flee_radius) {   /* flat oval */
                f->scared[i] = 1;
                breal tl = bmax(S(tx * tx + ty * ty), EPS);
                steer(f, i, tx / tl, ty / tl + c->flee_down, c->vmax * (breal)1.5, acc, &ox, &oy);
                fx += c->w_flee * ox; fy += c->w_flee * oy;
            }
        }
        breal fl = S(fx * fx + fy * fy);
        if (fl > 2 * acc) { fx *= 2 * acc / fl; fy *= 2 * acc / fl; }
        f->ax[i] = fx;
        f->ay[i] = fy;
    }
    for (int i = 0; i < n; i++) {           /* move everyone after all forces are known */
        if (!f->alive[i]) continue;
        if (f->dive[i]) {                   /* the game set its velocity: just move it */
            f->px[i] += f->vx[i] * dt;
            f->py[i] += f->vy[i] * dt;
            continue;
        }
        f->vx[i] += f->ax[i] * dt;
        f->vy[i] += f->ay[i] * dt;
        breal sp = S(f->vx[i] * f->vx[i] + f->vy[i] * f->vy[i]);
        breal hi = f->top[i] * (f->scared[i] ? (breal)1.4 : 1);
        breal want = bclamp(sp, c->vmin, hi);
        breal k = want / bmax(sp, EPS);
        f->vx[i] *= k;
        f->vy[i] *= k;
        f->px[i] += f->vx[i] * dt;
        f->py[i] += f->vy[i] * dt;
    }
}

/* ---- facing.gd ------------------------------------------------------------- */
#define FLIP_AT 6
#define HOLD    12
#define PSTEP   15
#define STICK   4

void facing_update(flock_t *f) {
    for (int i = 0; i < f->n; i++) {
        uint8_t want = f->left[i];
        if (f->vx[i] < -FLIP_AT) want = 1;
        else if (f->vx[i] > FLIP_AT) want = 0;
        if (want != f->left[i] && f->since[i] >= HOLD) {
            f->left[i] = want;
            f->since[i] = 0;
        } else if (f->since[i] < 30000) {
            f->since[i]++;
        }
        breal fwd = f->left[i] ? -f->vx[i] : f->vx[i];
        breal ang = ATAN2(f->vy[i], fwd) * (breal)57.29577951308232;
        breal off = ang - f->pitch[i] * PSTEP;
        if ((off < 0 ? -off : off) > PSTEP * (breal)0.5 + STICK) {
            long p = LROUND(ang / PSTEP);
            f->pitch[i] = (int8_t)(p < -1 ? -1 : p > 1 ? 1 : p);
        }
    }
}

/* ---- lake.gd --------------------------------------------------------------- */
void lake_init(lake_t *l, breal t0, const boids_cfg_t *bird_cfg) {
    l->t = t0;
    flock_init(&l->birds, bird_cfg ? bird_cfg : &BOIDS_BIRDS, t0);
    flock_init(&l->fish, &BOIDS_FISH, t0);
}

void lake_step(lake_t *l, breal dt) {
    flock_step(&l->birds, l->t, dt);
    flock_step(&l->fish, l->t, dt);
    facing_update(&l->birds);
    facing_update(&l->fish);
    l->t += dt;
#if !(defined(BOIDS_DOUBLE) && BOIDS_DOUBLE)
    /* Both swings (6 s, 12 s) and the wobble repeat every 12 s: keep t small so
     * float time stays precise however long the device runs. */
    if (l->t >= 12) l->t -= 12;
#endif
}
