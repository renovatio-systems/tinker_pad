add_library(ili9488 STATIC
    src/ili9488.c
)

target_include_directories(ili9488 PUBLIC include)
pico_generate_pio_header(ili9488 ${CMAKE_CURRENT_LIST_DIR}/src/ili9488_tx.pio)
target_link_libraries(ili9488 PUBLIC font5x7 pico_stdlib hardware_spi hardware_dma hardware_pio hardware_clocks)

# Pixel clock: the bit rate of the PIO burst that sends the picture, chosen at configure time with
#   cmake -DILI9488_PIXEL_MHZ=20|25|30|37.5 ...
# The panel is only specified to about 20 MHz, so the higher settings are overclocks. If the picture
# shows speckle, wrong colours or horizontal lines, pick a lower one. Commands still use the SPI
# block at SPI_BAUD from src/config.h.
set(ILI9488_PIXEL_MHZ "37.5" CACHE STRING "Pixel clock in MHz: 20, 25, 30 or 37.5")
set_property(CACHE ILI9488_PIXEL_MHZ PROPERTY STRINGS 20 25 30 37.5)
if(ILI9488_PIXEL_MHZ STREQUAL "20")
    set(ILI9488_PIXEL_HZ 20000000)
elseif(ILI9488_PIXEL_MHZ STREQUAL "25")
    set(ILI9488_PIXEL_HZ 25000000)
elseif(ILI9488_PIXEL_MHZ STREQUAL "30")
    set(ILI9488_PIXEL_HZ 30000000)
elseif(ILI9488_PIXEL_MHZ STREQUAL "37.5")
    set(ILI9488_PIXEL_HZ 37500000)
else()
    message(FATAL_ERROR "ILI9488_PIXEL_MHZ must be 20, 25, 30 or 37.5 (got '${ILI9488_PIXEL_MHZ}')")
endif()
target_compile_definitions(ili9488 PRIVATE ILI9488_PIXEL_BAUD=${ILI9488_PIXEL_HZ})
