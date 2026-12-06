// The four houses Santa can ride for, and the weapon each one gives him. The choice is made on the house menu (house.c) and used by the game (play.c).
#ifndef HOUSE_H
#define HOUSE_H

#include <stdint.h>

#include "game.h"

// In the order they are shown on the menu.
enum { HOUSE_SUMACH, HOUSE_WHITELEAF, HOUSE_KIMBLE, HOUSE_CHEQUERS, HOUSES };

typedef struct {
    const char *name;       // "Sumach"
    const char *colour;     // "green"
    const char *weapon;     // "Tornado streak"
    const char *how[2];     // two short lines on how it plays
    uint16_t col;           // the house colour
    uint16_t dark;          // a darker shade of it, for the banner
} house_t;

extern const house_t houses[HOUSES];

// The house menu: LEFT / RIGHT choose, SET picks. house_update() returns the house picked, or -1 while still choosing.
void house_init(void);
int house_update(uint8_t held, uint8_t pressed);
void house_draw(uint16_t *buf, int y0, int rows);

#endif
