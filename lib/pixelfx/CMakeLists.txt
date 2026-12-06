# The fire effects of pixelfx (Patch, MIT, https://github.com/patch-gg/pixelfx) used in the game: the brazier and campfire on the road, and the weapons of the four houses (fireball, flamethrower, fire tornado, spirit flame). See include/pixelfx.h.
add_library(pixelfx STATIC src/px_core.c src/px_fire.c src/fx_brazier.c src/fx_campfire.c src/fx_fireball.c src/fx_flamethrower.c src/fx_fire_tornado.c src/fx_spirit_flame.c)
target_include_directories(pixelfx PUBLIC include)
target_link_libraries(pixelfx PUBLIC pico_stdlib)
target_compile_options(pixelfx PRIVATE -O2 -Wall)
