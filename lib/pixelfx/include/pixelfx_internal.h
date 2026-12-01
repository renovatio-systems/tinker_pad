// Shared by the pixelfx sources. Not part of the library's interface.
#ifndef PIXELFX_INTERNAL_H
#define PIXELFX_INTERNAL_H

#include "pixelfx.h"

void px_fill16(uint16_t *p, uint16_t c, int n);
void px_backdrop_row(px_backdrop_t bd, int y, int ground_y, uint16_t *row);

#endif
