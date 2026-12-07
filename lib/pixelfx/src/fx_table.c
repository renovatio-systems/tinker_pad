// The effects in the library, in play order.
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

const px_effect_t *const px_effects[] = {
    &px_fx_brazier,
    &px_fx_campfire,
    &px_fx_candle,
    &px_fx_fireball,
    &px_fx_meteor,
    &px_fx_fire_breath,
    &px_fx_fire_ring,
    &px_fx_fire_tornado,
    &px_fx_flame_pillar,
    &px_fx_flamethrower,
    &px_fx_spirit_flame,
    &px_fx_torch,
    &px_fx_implosion,
};
const int px_effect_count = sizeof px_effects / sizeof px_effects[0];
