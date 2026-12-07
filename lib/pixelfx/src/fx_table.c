// The effects in the library, in play order. Written by tools/make_table.py: an effect whose canvas is bigger
// than the board holds (PX_CANVAS_MAX) is left out, so every entry here can be played.
#include "pixelfx.h"
#include "px_core.h"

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
extern const px_effect_t px_fx_firework_burst;
extern const px_effect_t px_fx_plasma_explosion;

const px_effect_t *const px_effects[] = {
#if 112 * 148 <= PX_CANVAS_MAX
    &px_fx_brazier, // brazier (112 x 148)
#endif
#if 128 * 128 <= PX_CANVAS_MAX
    &px_fx_campfire, // campfire (128 x 128)
#endif
#if 56 * 76 <= PX_CANVAS_MAX
    &px_fx_candle, // candle (56 x 76)
#endif
#if 136 * 56 <= PX_CANVAS_MAX
    &px_fx_fireball, // fireball (136 x 56)
#endif
#if 244 * 210 <= PX_CANVAS_MAX
    &px_fx_meteor, // meteor (244 x 210)
#endif
#if 160 * 116 <= PX_CANVAS_MAX
    &px_fx_fire_breath, // fire_breath (160 x 116)
#endif
#if 224 * 128 <= PX_CANVAS_MAX
    &px_fx_fire_ring, // fire_ring (224 x 128)
#endif
#if 120 * 152 <= PX_CANVAS_MAX
    &px_fx_fire_tornado, // fire_tornado (120 x 152)
#endif
#if 184 * 256 <= PX_CANVAS_MAX
    &px_fx_flame_pillar, // flame_pillar (184 x 256)
#endif
#if 184 * 104 <= PX_CANVAS_MAX
    &px_fx_flamethrower, // flamethrower (184 x 104)
#endif
#if 80 * 124 <= PX_CANVAS_MAX
    &px_fx_spirit_flame, // spirit_flame (80 x 124)
#endif
#if 72 * 120 <= PX_CANVAS_MAX
    &px_fx_torch, // torch (72 x 120)
#endif
#if 208 * 184 <= PX_CANVAS_MAX
    &px_fx_implosion, // implosion (208 x 184)
#endif
#if 240 * 248 <= PX_CANVAS_MAX
    &px_fx_firework_burst, // firework_burst (240 x 248)
#endif
#if 224 * 200 <= PX_CANVAS_MAX
    &px_fx_plasma_explosion, // plasma_explosion (224 x 200)
#endif
    (const px_effect_t *)0, // ends the list when every effect is left out
};

const int px_effect_count = sizeof px_effects / sizeof px_effects[0] - 1;
