// The game's pictures, made from the supplied pixel-art pack (sprites.txt) by a small script: do not edit by hand.
// A picture is w x h palette indices, one byte a pixel, 0 for transparent; sa_pal[] turns an index into an RGB565 colour.
#ifndef SPRITE_ART_H
#define SPRITE_ART_H

#include <stdint.h>

typedef struct { uint8_t w, h; const uint8_t *px; } sprite_t;

extern const uint16_t sa_pal[17];
extern const sprite_t sa_elf_walker_a; // 24x32
extern const sprite_t sa_elf_walker_b; // 24x32
extern const sprite_t sa_elf_runner_a; // 24x32
extern const sprite_t sa_elf_runner_b; // 24x32
extern const sprite_t sa_elf_helmet; // 24x32
extern const sprite_t sa_helmet_box; // 20x12
extern const sprite_t sa_helmet_box_dented; // 20x12
extern const sprite_t sa_elf_ko_1; // 24x32
extern const sprite_t sa_elf_ko_2; // 24x32
extern const sprite_t sa_elf_ko_3; // 24x32
extern const sprite_t sa_cookie; // 20x20
extern const sprite_t sa_cocoa_a; // 20x20
extern const sprite_t sa_cocoa_b; // 20x20
extern const sprite_t sa_heart_full; // 18x16
extern const sprite_t sa_heart_empty; // 18x16
extern const sprite_t sa_santa_bike; // 56x36
extern const sprite_t sa_wheel_1; // 20x20
extern const sprite_t sa_wheel_2; // 20x20
extern const sprite_t sa_wheel_3; // 20x20
extern const sprite_t sa_wheel_4; // 20x20
extern const sprite_t sa_cane_segment; // 48x16
extern const sprite_t sa_cane_hook; // 16x20
extern const sprite_t sa_puff_1; // 16x16
extern const sprite_t sa_sparkle_1; // 16x16
extern const sprite_t sa_puff_2; // 16x16
extern const sprite_t sa_sparkle_2; // 16x16
extern const sprite_t sa_puff_3; // 16x16
extern const sprite_t sa_sparkle_3; // 16x16
extern const sprite_t sa_hill_tile; // 96x48
extern const sprite_t sa_star; // 10x10

#endif
