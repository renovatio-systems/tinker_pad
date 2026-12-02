// Bitmaps of the Chintaron Regular font at four sizes.
#ifndef CHINTARON_H
#define CHINTARON_H

#include <stdint.h>

#define CHINTARON_SIZES 4          // text scale 1, 2, 3 and 5 map to sizes 0..3

typedef struct { uint8_t advance; int8_t xoff; uint8_t w; uint16_t row0; } chintaron_glyph_t;
typedef struct { uint8_t cap; const chintaron_glyph_t *glyphs; const uint64_t *rows; } chintaron_size_t;

extern const chintaron_size_t chintaron_sizes[CHINTARON_SIZES];

#endif
