# pixelfx: pixel art effects drawn by C code (see include/pixelfx.h).
# Every effect is one fx_*.c file in src/. The board builds only the effects that fit its canvas: src/fx_list.cmake lists
# them, and tools/make_table.py writes that list and src/fx_table.c. Add an effect, then run tools/make_table.py.
file(GLOB PIXELFX_ALL CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/src/*.c)
list(FILTER PIXELFX_ALL EXCLUDE REGEX "/fx_[^/]*\\.c$")
include(${CMAKE_CURRENT_LIST_DIR}/src/fx_list.cmake)
add_library(pixelfx STATIC ${PIXELFX_ALL} ${PIXELFX_FX_SOURCES} ${CMAKE_CURRENT_LIST_DIR}/src/fx_table.c)
target_include_directories(pixelfx PUBLIC include)
target_link_libraries(pixelfx PUBLIC pico_stdlib)
target_compile_options(pixelfx PRIVATE -O2 -Wall)
