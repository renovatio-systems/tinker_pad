// The hero menu: Santa on his Harley Davidson, or one of five teachers (Mr McLeod in a tank, Ms Stokes on a horse, Miss T on a Royal Enfield, Mrs Marlow on skis, Mr Neathercott on an elephant). The
// choice only changes the picture and where the weapon leaves from.
#ifndef HERO_H
#define HERO_H

#include <stdint.h>

enum { HERO_SANTA, HERO_MCLEOD, HERO_STOKES, HERO_T, HERO_MARLOW, HERO_NEATHERCOTT, HEROES };

typedef struct {
    const char *name, *ride, *how;
    int muzzle_x, muzzle_up; // where the weapon leaves: from the left edge of the picture, and above the feet
} hero_t;
extern const hero_t heroes[HEROES];

typedef struct { const uint16_t *pal; const uint8_t *px; } hero_art_t; // the teachers' pictures, 84 x 54
extern const hero_art_t hero_art[HEROES - 1];

// Draws hero h with its top-left corner at (x, y) (the Santa wheels turn with `wheel`).
void sp_hero(int h, int x, int y, int wheel);

void hero_init(void);
// Returns the hero picked (SET or MID), or -1.
int hero_update(uint8_t held, uint8_t pressed);
void hero_draw(uint16_t *buf, int y0, int rows);

#endif
