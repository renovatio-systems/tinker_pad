add_library(ili9488 STATIC
    src/ili9488.c
)

target_include_directories(ili9488 PUBLIC include)
pico_generate_pio_header(ili9488 ${CMAKE_CURRENT_LIST_DIR}/src/ili9488_tx.pio)
target_link_libraries(ili9488 PUBLIC font5x7 pico_stdlib hardware_spi hardware_dma hardware_pio hardware_clocks)

# Which panel is fitted, chosen at configure time with
#   cmake -DTINKER_DISPLAY=3.5 ...   3.5" ILI9488, 480 x 320 (the default)
#   cmake -DTINKER_DISPLAY=2.2 ...   2.2" ILI9341, 240 x 320 panel shown as 320 x 240 landscape
# It sets the size, the controller's init and the pixel format in ili9488.h and ili9488.c.
set(TINKER_DISPLAY "3.5" CACHE STRING "Panel: 3.5 (ILI9488, 480 x 320) or 2.2 (ILI9341, 320 x 240)")
set_property(CACHE TINKER_DISPLAY PROPERTY STRINGS 3.5 2.2)
if(TINKER_DISPLAY STREQUAL "3.5")
    target_compile_definitions(ili9488 PUBLIC TINKER_DISPLAY_3_5)
elseif(TINKER_DISPLAY STREQUAL "2.2")
    target_compile_definitions(ili9488 PUBLIC TINKER_DISPLAY_2_2)
else()
    message(FATAL_ERROR "TINKER_DISPLAY must be 3.5 or 2.2 (got '${TINKER_DISPLAY}')")
endif()

# Pixel clock: the bit rate of the PIO burst that sends the picture. Leave ILI9488_PIXEL_MHZ empty to
# use the default for the panel (30 for the 3.5", 15 for the 2.2"), or set it to one of:
#   cmake -DILI9488_PIXEL_MHZ=10|15|20|25|30|37.5 ...
# Both panels are only specified to about 15 MHz (ILI9341) or 20 MHz (ILI9488) for writes, so anything
# above that is an overclock. If the picture shows speckle, wrong colours or horizontal lines, pick a
# lower one. Commands still use the SPI block at SPI_BAUD from src/config.h.
set(ILI9488_PIXEL_MHZ "" CACHE STRING "Pixel clock in MHz: 10, 15, 20, 25, 30 or 37.5 (empty = panel default)")
set_property(CACHE ILI9488_PIXEL_MHZ PROPERTY STRINGS "" 10 15 20 25 30 37.5)
if(ILI9488_PIXEL_MHZ STREQUAL "")
    if(TINKER_DISPLAY STREQUAL "2.2")
        set(ILI9488_PIXEL_MHZ "15")
    else()
        set(ILI9488_PIXEL_MHZ "30")
    endif()
endif()
if(ILI9488_PIXEL_MHZ STREQUAL "10")
    set(ILI9488_PIXEL_HZ 10000000)
elseif(ILI9488_PIXEL_MHZ STREQUAL "15")
    set(ILI9488_PIXEL_HZ 15000000)
elseif(ILI9488_PIXEL_MHZ STREQUAL "20")
    set(ILI9488_PIXEL_HZ 20000000)
elseif(ILI9488_PIXEL_MHZ STREQUAL "25")
    set(ILI9488_PIXEL_HZ 25000000)
elseif(ILI9488_PIXEL_MHZ STREQUAL "30")
    set(ILI9488_PIXEL_HZ 30000000)
elseif(ILI9488_PIXEL_MHZ STREQUAL "37.5")
    set(ILI9488_PIXEL_HZ 37500000)
else()
    message(FATAL_ERROR "ILI9488_PIXEL_MHZ must be 10, 15, 20, 25, 30 or 37.5 (got '${ILI9488_PIXEL_MHZ}')")
endif()
target_compile_definitions(ili9488 PRIVATE ILI9488_PIXEL_BAUD=${ILI9488_PIXEL_HZ})
