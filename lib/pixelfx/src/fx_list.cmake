# The effect sources to build for the board: those that fit the canvas. Written by tools/make_table.py.
set(PIXELFX_FX_SOURCES
    ${CMAKE_CURRENT_LIST_DIR}/fx_brazier.c
    ${CMAKE_CURRENT_LIST_DIR}/fx_campfire.c
    ${CMAKE_CURRENT_LIST_DIR}/fx_candle.c
    ${CMAKE_CURRENT_LIST_DIR}/fx_fireball.c
    ${CMAKE_CURRENT_LIST_DIR}/fx_meteor.c
    ${CMAKE_CURRENT_LIST_DIR}/fx_fire_breath.c
    ${CMAKE_CURRENT_LIST_DIR}/fx_fire_ring.c
    ${CMAKE_CURRENT_LIST_DIR}/fx_fire_tornado.c
    ${CMAKE_CURRENT_LIST_DIR}/fx_flame_pillar.c
    ${CMAKE_CURRENT_LIST_DIR}/fx_flamethrower.c
    ${CMAKE_CURRENT_LIST_DIR}/fx_spirit_flame.c
    ${CMAKE_CURRENT_LIST_DIR}/fx_torch.c
    ${CMAKE_CURRENT_LIST_DIR}/fx_implosion.c
    ${CMAKE_CURRENT_LIST_DIR}/fx_plasma_explosion.c
)
