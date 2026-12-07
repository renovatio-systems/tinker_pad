// The effects in the library, in play order. Written by tools/make_table.py: only the effects that fit the canvas
// (PX_CANVAS_MAX) are in it, so every entry here can be played.
#include "pixelfx.h"

extern const px_effect_t px_fx_brazier;
extern const px_effect_t px_fx_campfire;
extern const px_effect_t px_fx_candle;
extern const px_effect_t px_fx_fireball;
extern const px_effect_t px_fx_meteor;
extern const px_effect_t px_fx_fire_breath;
extern const px_effect_t px_fx_fire_ring;
extern const px_effect_t px_fx_fire_tornado;
extern const px_effect_t px_fx_flame_pillar;
extern const px_effect_t px_fx_flamethrower;
extern const px_effect_t px_fx_spirit_flame;
extern const px_effect_t px_fx_torch;
extern const px_effect_t px_fx_implosion;
extern const px_effect_t px_fx_cartoon_pow;
extern const px_effect_t px_fx_plasma_explosion;
extern const px_effect_t px_fx_smoke_bomb;

const px_effect_t *const px_effects[] = {
    &px_fx_brazier, // brazier (112 x 148)
    &px_fx_campfire, // campfire (128 x 128)
    &px_fx_candle, // candle (56 x 76)
    &px_fx_fireball, // fireball (136 x 56)
    &px_fx_meteor, // meteor (244 x 210)
    &px_fx_fire_breath, // fire_breath (160 x 116)
    &px_fx_fire_ring, // fire_ring (224 x 128)
    &px_fx_fire_tornado, // fire_tornado (120 x 152)
    &px_fx_flame_pillar, // flame_pillar (184 x 256)
    &px_fx_flamethrower, // flamethrower (184 x 104)
    &px_fx_spirit_flame, // spirit_flame (80 x 124)
    &px_fx_torch, // torch (72 x 120)
    &px_fx_implosion, // implosion (208 x 184)
    &px_fx_cartoon_pow, // cartoon_pow (184 x 144)
    &px_fx_plasma_explosion, // plasma_explosion (224 x 200)
    &px_fx_smoke_bomb, // smoke_bomb (260 x 176)
    (const px_effect_t *)0, // ends the list
};

const int px_effect_count = sizeof px_effects / sizeof px_effects[0] - 1;
