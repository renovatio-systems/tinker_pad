// Cartoon POW: a comic-book hit. A jagged two-tone burst star slams in with a shake and boiling edges, POW! drops in
// letter by letter, action lines fly, then it all snaps away.
// Ported from pixelfx/fx/explosions/cartoon-pow.js (Patch, MIT).
#include <math.h>
#include <string.h>

#include "px_core.h"
#include "px_paint.h"
#include "px_shapes.h"
#include "px_sim.h"
#include "pixelfx.h"

#define DUR 1.05f
#define SEED 5
#define SIZE_W 184
#define SIZE_H 144
#define ORIGIN_X 92
#define ORIGIN_Y 72
#define NSPK 14            // spikes per turn of the star
#define NSPIKE (NSPK * 2)  // long and short in turn
#define NLINE 16
#define IN 0.05f
#define GO 0.66f
#define END 0.8f
#define TEXT_SCALE 3
#define GLYPH_H 7
#define RNG (&px_ps_shared.R)

// the palette: 0 ink, 1 deep red, 2 red, 3 orange, 4 yellow, 5 pale yellow, 6 white
static const px_col C[7] = {PX_HEX(0x1a0e14), PX_HEX(0x6e1a12), PX_HEX(0xc8361a), PX_HEX(0xf47a24), PX_HEX(0xffc23c), PX_HEX(0xfff07a), PX_WHITE};
#define INK C[0]

typedef struct { float r; float j; } spike_t;
typedef struct { float a, r, L, t0; } line_t;

static spike_t SPIKE[NSPIKE];
static line_t LINE[NLINE];
static float rad_[NSPIKE];
static float t_;
static int burst_, popped_;

// the letters of POW!, the "big" font from core/font.js: 5 wide except the !, which is 1 wide
typedef struct { int w; const char *rows[GLYPH_H]; } glyph_t;
static const glyph_t G_P = {5, {"####.", "#...#", "#...#", "####.", "#....", "#....", "#...."}};
static const glyph_t G_O = {5, {".###.", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."}};
static const glyph_t G_W = {5, {"#...#", "#...#", "#...#", "#.#.#", "#.#.#", "#.#.#", ".#.#."}};
static const glyph_t G_X = {1, {"#", "#", "#", "#", "#", ".", "#"}};
static const glyph_t *WORD[4] = {&G_P, &G_O, &G_W, &G_X};

static void start(void) {
    px_ps_init(&px_ps_shared, SEED, INFINITY, (px_col[4]){C[6], C[5], C[4], C[3]});
    t_ = 0;
    burst_ = 0;
    popped_ = 0;
    // the star's spikes: long and short in turn, each its own length; the j draw is kept for the random sequence
    for (int i = 0; i < NSPIKE; i++) {
        SPIKE[i].r = (i % 2) ? px_range(RNG, 0.5f, 0.6f) : px_range(RNG, 0.85f, 1.05f);
        SPIKE[i].j = px_next(RNG) * 100;
    }
    for (int i = 0; i < NLINE; i++) {
        LINE[i].a = ((i + px_range(RNG, 0.2f, 0.8f)) / NLINE) * PX_TAU;
        LINE[i].r = px_range(RNG, 0.92f, 1.08f);
        LINE[i].L = px_range(RNG, 10, 17);
        LINE[i].t0 = px_range(RNG, 0, 0.06f);
    }
}

static void update(double dt) {
    float fdt = (float)dt;
    t_ += fdt;
    if (!burst_ && t_ >= IN) {
        burst_ = 1;
        for (int i = 0; i < 22; i++) {
            float a = px_range(RNG, 0, PX_TAU), sp = px_range(RNG, 180, 360);
            float life = px_range(RNG, 0.12f, 0.3f);
            px_ps_spawn(&px_ps_shared, PK_SPARK, cosf(a) * 14, sinf(a) * 10, cosf(a) * sp, sinf(a) * sp, life, PX_WHITE, 1, 0, 0);
        }
    }
    // it snaps away into a scatter of little stars
    if (!popped_ && t_ >= GO) {
        popped_ = 1;
        for (int i = 0; i < 14; i++) {
            float a = px_range(RNG, 0, PX_TAU), sp = px_range(RNG, 60, 150);
            float life = px_range(RNG, 0.25f, 0.42f);
            int pick = (int)floorf(px_next(RNG) * 3);
            px_col col = pick == 0 ? C[6] : pick == 1 ? C[5] : C[4];
            float size = px_range(RNG, 1.2f, 2.4f);
            px_ps_spawn(&px_ps_shared, PK_STAR, cosf(a) * 26, sinf(a) * 18, cosf(a) * sp, sinf(a) * sp, life, col, size, 0, 0);
        }
    }
    px_ps_update(&px_ps_shared, fdt);
    px_ps_cull(&px_ps_shared, -ORIGIN_X + 3, -ORIGIN_Y + 3, SIZE_W - ORIGIN_X - 3, SIZE_H - ORIGIN_Y - 3);
}

// the burst star, in one pass: its edge at each angle runs straight from spike tip to notch. An inked edge, a yellow
// body with halftone dots on its shaded side, an inked orange heart and a yellow core
typedef struct { float sx, sy, outer, rot; } star_ctx;
static px_col star_shader(float x, float y, pp_out *out, void *ctx) {
    (void)out;
    const star_ctx *s = ctx;
    const int M = NSPIKE;
    float dx = x - s->sx, dy = (y - s->sy) / 0.82f, d = hypotf(dx, dy);
    float a = (atan2f(dy, dx) - s->rot) / PX_TAU;
    float u = fmodf(fmodf(a, 1.0f) + 1.0f, 1.0f) * M;
    int i = ((int)floorf(u)) % M;
    float f = u - floorf(u);
    float r = rad_[i] + (rad_[(i + 1) % M] - rad_[i]) * f;
    float e = d / r, outer = s->outer;
    if (e > outer + 2.5f) return 0;
    if (e > outer) return INK;
    if (e > outer * 0.66f + 2) {
        int fx = (int)floorf(x), fy = (int)floorf(y);
        return (dx * 0.6f + dy * 0.8f > outer * 0.25f && (fx + fy * 2) % 4 == 0 && fy % 2 == 0) ? C[4] : C[5];
    }
    if (e > outer * 0.66f) return INK;
    return e > outer * 0.44f ? C[3] : C[4];
}

static px_col line_colour(float v, void *ctx) {
    (void)ctx;
    return v < 0.5f ? PX_WHITE : C[5];
}

// one glyph, the way Painter.text draws it: an optional outline (a 1 px ring round each font pixel, drawn first), then
// the face, either one colour or the three-band face of the word (white top, pale yellow, yellow foot)
typedef struct { int face; px_col c; float a; int outline; px_col ol; } txt_t;
static void glyph_rect(int x, int y, int w, int h, px_col c, float a) {
    for (int yy = y; yy < y + h; yy++)
        for (int xx = x; xx < x + w; xx++) pp_dot((float)xx, (float)yy, c, a);
}
static void draw_glyph(const glyph_t *g, int left, int top, const txt_t *o) {
    const int K = TEXT_SCALE;
    if (o->outline)
        for (int gy = 0; gy < GLYPH_H; gy++)
            for (int gx = 0; gx < g->w; gx++)
                if (g->rows[gy][gx] == '#') glyph_rect(left + gx * K - 1, top + gy * K - 1, K + 2, K + 2, o->ol, o->a);
    for (int gy = 0; gy < GLYPH_H; gy++)
        for (int gx = 0; gx < g->w; gx++)
            if (g->rows[gy][gx] == '#') {
                px_col c = o->c;
                if (o->face) c = gy < 4 ? C[6] : gy < 6 ? C[5] : C[4];
                glyph_rect(left + gx * K, top + gy * K, K, K, c, o->a);
            }
}

static void draw(float unused) {
    (void)unused;
    const float t = t_;
    float k = px_clamp01(t / IN);
    // the slam: it punches in past full size, shudders and settles; then it squeezes and snaps away
    float s = t < IN ? 0.25f + 0.95f * px_ease_out_cubic(k)
            : t < GO ? 1 + 0.18f * expf(-(t - IN) * 18) * cosf((t - IN) * 40)
            : 1 - px_ease_in_back(px_clamp01((t - GO) / (END - GO)), 2);
    float shake = t < 0.3f ? (1 - t / 0.3f) * 2.2f : 0;
    float sx = px_round(sinf(t * 97) * shake), sy = px_round(cosf(t * 83) * shake);
    if (s > 0.02f) {
        float boil = floorf(t * 12), outer = 50 * s, rot = -0.1f + (t > GO ? (t - GO) * 3 : 0);
        for (int i = 0; i < NSPIKE; i++) rad_[i] = SPIKE[i].r * (1 + (px_rand3(i, (int)boil, 7) - 0.5f) * 0.08f);
        star_ctx sc = {sx, sy, outer, rot};
        pp_shade(sx - outer - 4, sy - outer - 4, sx + outer + 4, sy + outer + 4, star_shader, &sc);
        pp_glow(sx, sy, outer * 1.3f, C[5], 0.3f * fminf(1, s));
    }
    // action lines flying out, and a ring of impact
    for (int i = 0; i < NLINE; i++) {
        const line_t *q = &LINE[i];
        float u = (t - IN - q->t0) / 0.32f;
        if (u <= 0 || u >= 1) continue;
        float r0 = (46 + 22 * px_ease_out_cubic(u)) * q->r, L = q->L * 0.7f * (1 - u);
        float ca = cosf(q->a), sa = sinf(q->a) * 0.82f;
        pp_line_fn(ca * r0, sa * r0, ca * (r0 + L), sa * (r0 + L), line_colour, NULL);
    }
    float ru = (t - IN) / 0.24f;
    if (ru > 0 && ru < 1) pp_ring_c(0, 0, 30 + 34 * px_ease_out_cubic(ru), fmaxf(1, 2.5f * (1 - ru)), ru < 0.4f ? PX_WHITE : C[5], 1.1f - ru);
    // the word: letters dropping in one after another, inked, with a deep red extrusion, then a squash as it goes
    const int NW = 4;
    float widths[NW];
    float total = -TEXT_SCALE;
    for (int i = 0; i < NW; i++) {
        widths[i] = WORD[i]->w * TEXT_SCALE;
        total += widths[i] + TEXT_SCALE;
    }
    float x = -total / 2;
    for (int i = 0; i < NW; i++) {
        const glyph_t *g = WORD[i];
        float u = (t - IN - 0.04f - i * 0.05f) / 0.12f, away = px_clamp01((t - GO) / (END - GO - 0.04f));
        if (u > 0 && away < 1) {
            float drop = (1 - px_ease_out_back(px_clamp01(u), 2.4f)) * -14;
            float y = px_round(-11 + drop - i * 1.5f + sy + away * 6);
            float lx = px_round(x + sx), a = 1 - away;
            // a thick ink edge, a deep red extrusion, a white face going warm toward its foot
            for (int d = 4; d >= 1; d--) {
                txt_t o = {0, d >= 3 ? INK : C[1], a, d == 4, INK};
                draw_glyph(g, (int)lx + d, (int)y + d, &o);
            }
            static const int OFF[8][2] = {{-2, 0}, {2, 0}, {0, -2}, {0, 2}, {-1, -1}, {1, -1}, {-1, 1}, {1, 1}};
            for (int j = 0; j < 8; j++) {
                txt_t o = {0, INK, a, 0, 0};
                draw_glyph(g, (int)lx + OFF[j][0], (int)y + OFF[j][1], &o);
            }
            txt_t face = {1, 0, a, 0, 0};
            draw_glyph(g, (int)lx, (int)y, &face);
        }
        x += widths[i] + TEXT_SCALE;
    }
    px_ps_draw(&px_ps_shared, 0);
    if (t > IN && t < IN + 0.12f) pp_sparkle(sx + 34, sy - 22, 6 * (1 - (t - IN) / 0.12f), C[6], C[5], 0.6f);
}

const px_effect_t px_fx_cartoon_pow = {
    .name = "cartoon_pow", .kind = "explosion", .w = SIZE_W, .h = SIZE_H, .ox = ORIGIN_X, .oy = ORIGIN_Y, .duration = DUR,
    .loop = 0, .bg = PX_BG_DARK, .draw = draw, .start = start, .step = update,
};
