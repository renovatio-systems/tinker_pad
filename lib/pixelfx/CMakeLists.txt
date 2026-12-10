# The two fire effects of pixelfx (Patch, MIT, https://github.com/patch-gg/pixelfx) used on the road: the brazier and the campfire. See include/pixelfx.h.
add_library(pixelfx STATIC src/px_core.c src/px_fire.c src/fx_brazier.c src/fx_campfire.c src/fx_fireball.c)
target_include_directories(pixelfx PUBLIC include)
target_link_libraries(pixelfx PUBLIC pico_stdlib)
target_compile_options(pixelfx PRIVATE -O2 -Wall)
