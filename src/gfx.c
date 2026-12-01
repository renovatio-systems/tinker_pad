#include "gfx.h"

#include <string.h>

#include "font5x7.h"

static uint16_t *strip;
static int strip_y0, strip_rows;

void gfx_begin(uint16_t *buf, int y0, int rows) {
    strip = buf;
    strip_y0 = y0;
    strip_rows = rows;
}
int gfx_y0(void) { return strip_y0; }
int gfx_rows(void) { return strip_rows; }
uint16_t *gfx_row(int y) { return (y >= strip_y0 && y < strip_y0 + strip_rows) ? strip + (y - strip_y0) * GAME_W : 0; }

void gfx_fill(int x, int y, int w, int h, uint16_t c) {
    int x0 = x < 0 ? 0 : x, x1 = x + w > GAME_W ? GAME_W : x + w;
    int y0 = y < strip_y0 ? strip_y0 : y;
    int y1 = y + h > strip_y0 + strip_rows ? strip_y0 + strip_rows : y + h;
    if (x0 >= x1) return;
    for (int yy = y0; yy < y1; yy++) {
        uint16_t *p = strip + (yy - strip_y0) * GAME_W + x0;
        for (int n = x1 - x0; n > 0; n--) *p++ = c;
    }
}

void gfx_bitmap(int x, int y, const uint8_t *bits, int w, int h, uint16_t c) {
    int stride = (w + 7) / 8;
    for (int r = 0; r < h; r++) {
        int yy = y + r;
        if (yy < strip_y0 || yy >= strip_y0 + strip_rows) continue;
        uint16_t *out = strip + (yy - strip_y0) * GAME_W;
        const uint8_t *row = bits + r * stride;
        for (int cx = 0; cx < w; cx++) {
            int xx = x + cx;
            if (xx >= 0 && xx < GAME_W && (row[cx >> 3] & (0x80 >> (cx & 7)))) out[xx] = c;
        }
    }
}

void gfx_shade(int x, int y, int w, int h) {
    int x0 = x < 0 ? 0 : x, x1 = x + w > GAME_W ? GAME_W : x + w;
    int y0 = y < strip_y0 ? strip_y0 : y;
    int y1 = y + h > strip_y0 + strip_rows ? strip_y0 + strip_rows : y + h;
    for (int yy = y0; yy < y1; yy++) {
        uint16_t *p = strip + (yy - strip_y0) * GAME_W + x0;
        for (int n = x1 - x0; n > 0; n--, p++) *p = (uint16_t)((*p & 0xE79C) >> 2);
    }
}

// Half the picture's brightness, plus a wash of red: the flash when Santa loses a heart.
void gfx_tint_red(int x, int y, int w, int h, int amount) {
    int x0 = x < 0 ? 0 : x, x1 = x + w > GAME_W ? GAME_W : x + w;
    int y0 = y < strip_y0 ? strip_y0 : y;
    int y1 = y + h > strip_y0 + strip_rows ? strip_y0 + strip_rows : y + h;
    if (amount > 8) amount = 8;
    for (int yy = y0; yy < y1; yy++) {
        uint16_t *p = strip + (yy - strip_y0) * GAME_W + x0;
        for (int n = x1 - x0; n > 0; n--, p++) {
            int c = *p, r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
            r = r + ((31 - r) * amount >> 4); // towards full red
            g = g - (g * amount >> 4);
            b = b - (b * amount >> 4);
            *p = (uint16_t)(r << 11 | g << 5 | b);
        }
    }
}

int gfx_text_width(const char *s, int scale) {
    int n = (int)strlen(s);
    return n ? n * 6 * scale - scale : 0;
}

void gfx_text(int x, int y, const char *s, uint16_t c, int scale) {
    if (y + 7 * scale <= strip_y0 || y >= strip_y0 + strip_rows) return; // not in this strip
    for (; *s; s++, x += 6 * scale) {
        const uint8_t *cols = font5x7_glyph(*s);
        for (int gx = 0; gx < 5; gx++)
            for (int gy = 0; gy < 7; gy++)
                if ((cols[gx] >> gy) & 1) gfx_fill(x + gx * scale, y + gy * scale, scale, scale, c);
    }
}

void gfx_text_centred(int y, const char *s, uint16_t c, int scale) { gfx_text((GAME_W - gfx_text_width(s, scale)) / 2, y, s, c, scale); }
void gfx_text_right(int right, int y, const char *s, uint16_t c, int scale) { gfx_text(right - gfx_text_width(s, scale), y, s, c, scale); }
