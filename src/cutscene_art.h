// The four cutscene pictures. Each is 480 x 320, one byte a pixel that picks a colour from the picture's own palette (at most 32 colours; the
// palette is RGB565). Until the pictures are made every entry is 0 and cutscene.c draws a stand-in. To add one, put the picture in
// cutscene_art.c as
//     static const uint16_t pal1[] = {...};  static const uint8_t px1[480 * 320] = {...};  static const cs_art_t art1 = {pal1, px1};
// and point its entry in cs_art[] at it.
#ifndef CUTSCENE_ART_H
#define CUTSCENE_ART_H

#include <stdint.h>

typedef struct { const uint16_t *pal; const uint8_t *px; } cs_art_t;

// 0 the Griffin is taken, 1 Santa gets ready, 2 the elf fortress, 3 rescued.
extern const cs_art_t *const cs_art[4];

#endif
