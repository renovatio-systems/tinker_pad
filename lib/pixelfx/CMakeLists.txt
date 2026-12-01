# pixelfx: pixel art effects drawn by C code (see include/pixelfx.h).
# Every effect is one fx_*.c file in src/. To add or remove one, add or delete its file and its line in
# src/fx_table.c.
file(GLOB PIXELFX_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/src/*.c)
add_library(pixelfx STATIC ${PIXELFX_SOURCES})
target_include_directories(pixelfx PUBLIC include)
target_link_libraries(pixelfx PUBLIC pico_stdlib)
target_compile_options(pixelfx PRIVATE -O2 -Wall)
