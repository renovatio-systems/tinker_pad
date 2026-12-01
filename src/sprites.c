#include "sprites.h"

#include <math.h>

#include "gfx.h"

// ---- Colours ---------------------------------------------------------------------------------------
// The letters used in the sprite rows below; '.' is transparent.
static uint16_t colour(char c) {
    switch (c) {
    case 'k': return RGB565(24, 20, 30);    // black
    case 'g': return RGB565(120, 180, 90);  // zombie green
    case 'G': return RGB565(64, 118, 56);   // dark green
    case 'r': return RGB565(214, 40, 48);   // red
    case 'R': return RGB565(132, 22, 32);   // dark red
    case 'w': return RGB565(244, 244, 252); // white
    case 'y': return RGB565(252, 212, 64);  // yellow
    case 'o': return RGB565(240, 140, 40);  // orange
    case 'b': return RGB565(150, 98, 60);   // brown
    case 'B': return RGB565(86, 54, 36);    // dark brown
    case 'p': return RGB565(244, 150, 172); // pink
    case 'e': return RGB565(168, 172, 184); // grey
    case 'E': return RGB565(88, 92, 108);   // dark grey
    case 's': return RGB565(255, 214, 176); // skin
    case 'c': return RGB565(120, 210, 255); // ice blue
    case 'm': return RGB565(180, 40, 120);  // magenta
    default: return 0;
    }
}

// Draws rows of characters, `scale` times bigger, `flip` mirrored left to right, `flipv` upside down. Only the rows in the current strip are
// worked out.
static void blit_rows(const char *const *rows, int w, int h, int x, int y, int scale, int flip, int flipv) {
    int y0 = gfx_y0(), y1 = y0 + gfx_rows();
    if (y + h * scale <= y0 || y >= y1) return;
    for (int r = 0; r < h; r++) {
        int ry = y + r * scale;
        if (ry + scale <= y0 || ry >= y1) continue;
        const char *row = rows[flipv ? h - 1 - r : r];
        for (int c = 0; c < w; c++) {
            char ch = row[flip ? w - 1 - c : c];
            if (ch == '.') continue;
            gfx_fill(x + c * scale, ry, scale, scale, colour(ch));
        }
    }
}

// ---- Elves -------------------------------------------------------------------------------------------
// Zombie elves facing left (they shamble toward Santa): a pointed striped hat, green skin, red eyes, arms stretched out in front, curly boots.
// Hat colours ('r' / 'G' for the walkers, 'o' / 'y' for the runners) are swapped in by letter below.
static const char *const ELF_A[ELF_H] = {
    ".....R......",
    "....RrR.....",
    "...RGrGR....",
    "..RrGrGrR...",
    ".RRRRRRRRR..",
    "..gggggggg..",
    "..gmgggmgg..",
    "..gggggggg..",
    "...gGGGGg...",
    "ggrrrrrrrr..",
    "gggrrGrrrr..",
    "..rrrrrrr...",
    "..kkkkkkk...",
    "..gg...gg...",
    "..gg...gg...",
    ".kkk...kkk..",
};
static const char *const ELF_B[ELF_H] = {
    ".....R......",
    "....RrR.....",
    "...RGrGR....",
    "..RrGrGrR...",
    ".RRRRRRRRR..",
    "..gggggggg..",
    "..gmgggmgg..",
    "..gggggggg..",
    "...gGGGGg...",
    "ggrrrrrrrr..",
    "gggrrGrrrr..",
    "..rrrrrrr...",
    "..kkkkkkk...",
    "...gg.gg....",
    "...gg.gg....",
    "..kkk.kkk...",
};
// A gift box worn as a helmet: green paper, gold ribbon and bow (it sits over the top of the elf's head).
#define HELM_W 10
#define HELM_H 6
static const char *const HELMET[HELM_H] = {
    "..yy..yy..",
    "...yyyy...",
    "wwwwyywwww",
    "wwwwyywwww",
    "yyyyyyyyyy",
    "wwwwyywwww",
};

// The hat colours are drawn by swapping letters, so the runners can have an orange and yellow hat without a second picture.
static const char *const *hat_swap(const char *const *src, char from1, char to1, char from2, char to2, const char **tmp) {
    static char buf[2][ELF_H][ELF_W + 1];
    static int which;
    which ^= 1;
    for (int r = 0; r < ELF_H; r++) {
        for (int c = 0; c < ELF_W; c++) {
            char ch = src[r][c];
            if (r < 5) { if (ch == from1) ch = to1; else if (ch == from2) ch = to2; }
            buf[which][r][c] = ch;
        }
        buf[which][r][ELF_W] = 0;
        tmp[r] = buf[which][r];
    }
    return tmp;
}

void sp_elf(int x, int y, int kind, int frame, int hp, int spin) {
    const char *tmp[ELF_H];
    const char *const *art = frame ? ELF_B : ELF_A;
    if (kind == ELF_RUNNER) art = hat_swap(art, 'r', 'o', 'G', 'y', tmp); // orange and yellow, and leaning in: shifted left a little
    int flip = 0, flipv = 0;
    if (spin >= 0) { // the tumble: over, upside down, back
        static const uint8_t f[4][2] = {{0, 0}, {0, 1}, {1, 1}, {1, 0}};
        flip = f[spin & 3][0];
        flipv = f[spin & 3][1];
    }
    blit_rows(art, ELF_W, ELF_H, x - (kind == ELF_RUNNER ? ART : 0), y, ART, flip, flipv);
    if (kind == ELF_HELMET && hp > 0 && spin < 0) blit_rows(HELMET, HELM_W, HELM_H, x + ART, y - ART, ART, 0, 0);
}

// ---- Pickups ----------------------------------------------------------------------------------------
static const char *const COOKIE[ITEM_H] = {
    "...bbbb...",
    "..bbbbbb..",
    ".bbBbbbBb.",
    "bbbbbbbbbb",
    "bBbbbbBbbb",
    "bbbbBbbbbb",
    "bbbbbbbbBb",
    ".bbBbbbbb.",
    "..bbbbbb..",
    "...bbbb...",
};
static const char *const COCOA[ITEM_H] = {
    "..w...w...",
    "...w.w....",
    "..........",
    "BBBBBBBB..",
    "BbbbbbbBBB",
    "wwwwwwwwBB",
    "wwwwwwwwwB",
    "wwwwwwwwBB",
    "wwwwwwww..",
    ".wwwwww...",
};
static const char *const COCOA_B[ITEM_H] = {
    "...w...w..",
    "....w.w...",
    "..........",
    "BBBBBBBB..",
    "BbbbbbbBBB",
    "wwwwwwwwBB",
    "wwwwwwwwwB",
    "wwwwwwwwBB",
    "wwwwwwww..",
    ".wwwwww...",
};
void sp_cookie(int x, int y) { blit_rows(COOKIE, ITEM_W, ITEM_H, x, y, ART, 0, 0); }
void sp_cocoa(int x, int y, int steam) { blit_rows(steam ? COCOA_B : COCOA, ITEM_W, ITEM_H, x, y, ART, 0, 0); }

static const char *const HEART[8] = {
    ".rr...rr.",
    "rrrr.rrrr",
    "rrrrrrrrr",
    "rrrrrrrrr",
    ".rrrrrrr.",
    "..rrrrr..",
    "...rrr...",
    "....r....",
};
static const char *const HEART_EMPTY[8] = {
    ".EE...EE.",
    "E..E.E..E",
    "E.......E",
    "E.......E",
    ".E.....E.",
    "..E...E..",
    "...E.E...",
    "....E....",
};
void sp_heart(int x, int y, int scale, int full) { blit_rows(full ? HEART : HEART_EMPTY, 9, 8, x, y, scale, 0, 0); }

// ---- Santa and the bike -------------------------------------------------------------------------------
// Built from rectangles and discs, in art pixels from the top-left corner (x, y) of the 28 x 18 box.
static void box(int x, int y, int ax, int ay, int aw, int ah, uint16_t c) { gfx_fill(x + ax * ART, y + ay * ART, aw * ART, ah * ART, c); }

// A disc of radius r (in art pixels) around (ax, ay).
static void disc(int x, int y, int ax2, int ay2, int r2, uint16_t c) { // positions in half art pixels, so wheels can sit between pixels
    int r = r2; // half-pixel radius
    int y0 = gfx_y0(), y1 = y0 + gfx_rows();
    int cy = y + ay2 * ART / 2, cx = x + ax2 * ART / 2, R = r * ART / 2;
    if (cy + R < y0 || cy - R >= y1) return;
    for (int dy = -R; dy <= R; dy++) {
        int yy = cy + dy;
        if (yy < y0 || yy >= y1) continue;
        int dx = (int)(sqrtf((float)(R * R - dy * dy)) + 0.5f);
        gfx_fill(cx - dx, yy, 2 * dx + 1, 1, c);
    }
}

void sp_santa(int x, int y, int wheel) {
    const uint16_t K = RGB565(24, 20, 30), RED = RGB565(214, 40, 48), DRED = RGB565(132, 22, 32), W = RGB565(244, 244, 252);
    const uint16_t G = RGB565(168, 172, 184), DG = RGB565(88, 92, 108), Y = RGB565(252, 212, 64), SKIN = RGB565(255, 214, 176);
    // wheels: tyre, rim, hub, and a spoke that turns
    for (int w = 0; w < 2; w++) {
        int cx = w ? 46 : 10, cy = 27; // in half art pixels: wheel centres at (5, 13.5) and (23, 13.5)
        disc(x, y, cx, cy, 8, K);
        disc(x, y, cx, cy, 5, G);
        disc(x, y, cx, cy, 2, DG);
        int sx = cx * ART / 2 + x, sy = cy * ART / 2 + y;
        int off = (wheel & 3) * 2; // the spoke jumps round
        static const int8_t sp[4][2] = {{0, -6}, {5, -3}, {6, 3}, {-3, 5}};
        gfx_fill(sx + sp[(wheel + w) & 3][0] * ART / 3 - 1, sy + sp[(wheel + w) & 3][1] * ART / 3 - 1, 3, 3, W);
        (void)off;
    }
    // the bike: swing arm, engine, red tank with a white stripe, seat, fork, handlebar, mudguard, lamp, exhaust
    box(x, y, 6, 12, 8, 2, DG);
    box(x, y, 9, 10, 7, 4, G);
    box(x, y, 10, 11, 5, 1, DG);
    box(x, y, 10, 8, 9, 3, RED);
    box(x, y, 10, 9, 9, 1, W);
    box(x, y, 6, 8, 5, 2, K);
    box(x, y, 20, 8, 2, 7, G);
    box(x, y, 18, 7, 5, 1, K);
    box(x, y, 19, 6, 2, 1, K);
    box(x, y, 21, 9, 5, 1, DG);
    box(x, y, 24, 8, 3, 3, Y);
    box(x, y, 25, 9, 2, 1, W);
    box(x, y, 0, 13, 6, 1, DG);
    // Santa: hat blowing back, face with dark glasses, beard, red coat with a belt, arm to the handlebar, boot on the peg
    box(x, y, 7, 0, 2, 2, W);               // pompom
    box(x, y, 8, 1, 6, 3, RED);             // hat
    box(x, y, 5, 3, 3, 2, RED);             // the tail of the hat
    box(x, y, 4, 4, 2, 2, W);
    box(x, y, 8, 4, 7, 1, W);               // brim
    box(x, y, 10, 5, 5, 3, SKIN);           // face
    box(x, y, 12, 5, 3, 1, K);              // glasses
    box(x, y, 10, 8, 5, 3, W);              // beard
    box(x, y, 7, 7, 5, 5, RED);             // coat
    box(x, y, 7, 11, 6, 1, K);              // belt
    box(x, y, 9, 11, 2, 1, Y);              // buckle
    box(x, y, 12, 8, 7, 2, RED);            // arm
    box(x, y, 19, 8, 2, 2, K);              // glove
    box(x, y, 9, 11, 6, 3, DRED);           // leg
    box(x, y, 13, 13, 3, 2, K);             // boot
}

// ---- The candy cane --------------------------------------------------------------------------------------
// A stripe of red and white squares along a line from (x, y), and a hook at the end. `angle_deg` 0 is straight ahead, positive is up.
void sp_cane(int x, int y, int angle_deg, int length, int thick) {
    float a = angle_deg * 0.0174533f, ca = cosf(a), sa = sinf(a);
    const uint16_t R = RGB565(214, 40, 48), W = RGB565(244, 244, 252);
    int y0 = gfx_y0(), y1 = y0 + gfx_rows();
    int step = thick;
    float tx = x, ty = y;
    for (int d = 0; d <= length; d += step) {
        tx = x + ca * d;
        ty = y - sa * d;
        int py = (int)ty - thick / 2;
        if (py + thick <= y0 || py >= y1) continue;
        gfx_fill((int)tx - thick / 2, py, thick, thick, ((d / (2 * step)) & 1) ? W : R);
    }
    // the hook: two squares curling up and back from the tip
    int hx = (int)tx, hy = (int)ty;
    gfx_fill(hx - thick / 2, hy - thick - thick / 2, thick, thick, R);
    gfx_fill(hx - thick - thick / 2, hy - 2 * thick - thick / 2 + 1, thick, thick, W);
}
