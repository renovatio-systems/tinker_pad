// Art from xmas93, a Christmas animation made on Christmas Eve 1993 by Robert Sundling
// (https://github.com/RobertSundling/xmas93), used under its MIT licence:
//
//   MIT License. Copyright (c) 1993 Robert John Sundling
//   Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated
//   documentation files (the "Software"), to deal in the Software without restriction, including without
//   limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the
//   Software, and to permit persons to whom the Software is furnished to do so, subject to the following
//   conditions: the above copyright notice and this permission notice shall be included in all copies or
//   substantial portions of the Software. THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND.
//
// Each picture is one byte a pixel, an index into xa_pal (the 256 colours of the original, as RGB565). Colour 0
// is transparent in the sprites. Generated from the original .clb files and xmas.pal: don't edit.
#ifndef XMAS_ART_H
#define XMAS_ART_H

#include <stdint.h>

typedef struct {
    const uint8_t *px; // w * h palette indices, 0 = transparent
    int x, y, w, h;    // where the picture sits in the original 320 x 200 scene
} xa_picture_t;

extern const uint16_t *const xa_pal; // 256 RGB565 colours

extern const xa_picture_t xa_back; // 320 x 200
extern const xa_picture_t xa_deer1; // 16 x 13
extern const xa_picture_t xa_deer2; // 16 x 14
extern const xa_picture_t xa_reins; // 200 x 12
extern const xa_picture_t xa_xmasf; // 320 x 40
extern const xa_picture_t xa_xmash; // 320 x 40

#endif
