# The fire effects of pixelfx (Patch, MIT, https://github.com/patch-gg/pixelfx) used in the game: the torch, the flamethrower, the fireball, the fire breath and the fire tornado. See include/pixelfx.h.
add_library(pixelfx STATIC src/px_core.c src/px_fire.c src/fx_torch.c src/fx_flamethrower.c src/fx_fireball.c src/fx_fire_breath.c src/fx_fire_tornado.c)
target_include_directories(pixelfx PUBLIC include)
target_link_libraries(pixelfx PUBLIC pico_stdlib)
target_compile_options(pixelfx PRIVATE -O2 -Wall)
