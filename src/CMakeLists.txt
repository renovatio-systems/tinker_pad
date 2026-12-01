add_executable(tinker_pad main.c game.c input.c led.c doom_fire.c)

# Doom fire grid: 480 x 320 screen / 4 pixels per cell
target_compile_definitions(tinker_pad PRIVATE FIRE_WIDTH=120 FIRE_HEIGHT=80)

# Flames cool slower than the original (which stops at about 45% of the screen), so they climb
# to about two thirds: cooling of 0 / 1 / 2 levels per row about 50% / 39% / 11% of the time.
target_compile_definitions(tinker_pad PRIVATE FIRE_DECAY_T0=128 FIRE_DECAY_T1=228)

# cmake -DFPS_REPORT=1 prints the frame rate over USB serial once a second.
option(FPS_REPORT "print fps over USB serial" OFF)
if(FPS_REPORT)
    target_compile_definitions(tinker_pad PRIVATE FPS_REPORT=1)
endif()

pico_generate_pio_header(tinker_pad ${CMAKE_CURRENT_LIST_DIR}/ws2812.pio)

target_include_directories(tinker_pad PRIVATE ${CMAKE_CURRENT_LIST_DIR})
target_link_libraries(tinker_pad PRIVATE ili9488 font5x7 pico_stdlib hardware_pio)
target_compile_options(tinker_pad PRIVATE -Wall)

pico_set_program_name(tinker_pad "tinker_pad")
pico_set_program_description(tinker_pad "Tinker Pad for a 3.5 inch ILI9488 and RP2040 USB stick")
pico_set_program_version(tinker_pad "${PROJECT_VERSION}")

# USB serial for stdio and the 1200-baud reboot into BOOTSEL
pico_enable_stdio_usb(tinker_pad 1)
# UART stdio is off: GP0 and GP1 are button inputs, and the 1200-baud reset uses USB serial
pico_enable_stdio_uart(tinker_pad 0)

# Produces tinker_pad.uf2 for drag-and-drop flashing
pico_add_extra_outputs(tinker_pad)
