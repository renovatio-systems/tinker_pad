add_library(ili9488 STATIC
    src/ili9488.c
)

target_include_directories(ili9488 PUBLIC include)
pico_generate_pio_header(ili9488 ${CMAKE_CURRENT_LIST_DIR}/src/ili9488_tx.pio)
target_link_libraries(ili9488 PUBLIC font5x7 pico_stdlib hardware_spi hardware_dma hardware_pio hardware_clocks)

# Bit rate of the PIO pixel burst in Hz (0 = use the SPI_BAUD from src/config.h). The panel is only
# specified to about 20 MHz; 25 or 30 MHz usually work with short wires, but check the picture.
set(ILI9488_PIXEL_BAUD 0 CACHE STRING "pixel burst bit rate in Hz, 0 for SPI_BAUD")
target_compile_definitions(ili9488 PRIVATE ILI9488_PIXEL_BAUD=${ILI9488_PIXEL_BAUD})
