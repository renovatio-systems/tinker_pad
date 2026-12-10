# Hardware notes

## Parts

| Part | Details |
|---|---|
| Display | 3.5" SPI TFT, **ILI9488**, **480 × 320** landscape, 18-bit colour over SPI, 3.3 V logic. Or a 2.2" SPI TFT, **ILI9341**, 240 × 320 panel run landscape as **320 × 240**, 16-bit colour over SPI. The build picks one (see below). |
| MCU board | Generic **"RP2040 USB" stick**: RP2040-B2, 12 MHz crystal, W25Q32JV 4 MB QSPI flash, USB-A plug, BOOT and RST buttons |

![RP2040 USB stick](images/rp2040_board.jpg)

### RP2040 USB stick pinout

![Pinout](images/rp2040_pinout.jpg)

| Location | Pins |
|---|---|
| Edge, power side | 5V, GND, 3V3, GP29, GP28, GP27, GP26, GP15, GP14 |
| Edge, GPIO side | GP0 – GP8 |
| Inner pads | GP9 – GP13, GP20 – GP25 |
| Not broken out | GP16 – GP19 |

GP16–GP19 (the Pico's usual SPI0 pins) are missing, so the display uses SPI0's
alternate pins GP2 (SCK), GP3 (TX/MOSI) and GP4 (RX/MISO), all on the GP0–GP8 edge.

## Display module

The 3.5" module (MSP3520) has the signal pins below. Check the labels on your module against this table.

| Module pin | Signal | RP2040 USB stick |
|---|---|---|
| VCC | Supply | 3V3 |
| GND | Ground | GND |
| CS | Chip select, active low | GP5 |
| RST | Reset, active low | GP7 |
| DC (or RS) | Data (high) / command (low) | GP6 |
| SDI (MOSI) | SPI data into the panel | GP3 |
| SCK | SPI clock | GP2 |
| SDO (MISO) | SPI data out (status reads only) | GP4 |
| LED / BL | Backlight | 3V3 for always on, or GP8 with `PIN_BL 8` |

The module's touch pins and SD card header aren't used.

BL: on this module the backlight is on when BL is tied to 3V3. If your module lights
only when BL is grounded, wire it to GND instead and keep `PIN_BL -1`.

## Joystick

Seven buttons, each switching its GPIO to GND (see [`src/config.h`](../src/config.h)):

| Button | RP2040 USB stick |
|---|---|
| UP | GP26 |
| DOWN | GP27 |
| LEFT | GP28 |
| RIGHT | GP15 |
| MID (centre) | GP14 |
| SET | GP0 |
| RESET | GP8 |

## Choosing the panel

The panel is a build-time choice. The default is the 3.5" ILI9488:

```
./tinker_pad.sh build                                      # 3.5", 480 x 320
DISPLAY_SIZE=2.2 BUILD_DIR=b2350_2p2 ./tinker_pad.sh build # 2.2", ILI9341, 320 x 240
```

Under the hood this is `cmake -DTINKER_DISPLAY=3.5` or `-DTINKER_DISPLAY=2.2`. It sets the screen size,
the controller's init table and the pixel format. The game lays itself out from the screen size, so the
same code runs on both. Use a separate build folder for each panel, so their settings don't mix.

The 2.2" build assumes the same wiring as the 3.5" (the pins in `src/config.h`). Check that against your
module before flashing.

## Settings to check on the panel

The firmware uses these defaults from the driver. Run the diagnostic first
(hold MID while powering on) to confirm them:

- **Orientation and colour order** (`ILI9488_MADCTL` in `lib/ili9488/include/ili9488.h`,
  currently 0x28, landscape BGR, for both panels). Mirrored or upside-down output: try 0xE8. Swapped red
  and blue: clear the BGR bit (0x08).
- **SPI clock.** Commands use `SPI_BAUD` in `src/config.h`: 20 MHz on the 3.5", 15 MHz on the 2.2" (the
  ILI9341's write cycle limit). The picture itself goes out through a PIO state machine at the pixel clock,
  chosen when you configure the build: `cmake -DILI9488_PIXEL_MHZ=20` (or 10, 15, 20, 25, 30, 37.5). The
  default is 30 on the 3.5" and 15 on the 2.2". Anything above the panel's rating is an overclock. If the
  picture is noisy or has lines, pick a lower one.
- **Frame rate.** A full frame is 460 KB, so the firmware sends only the strips that
  changed. Fast-moving pictures will still update at a few frames a second.

## Power

The stick runs from USB. The display takes its supply from the 3V3 pin. Check the
module's current draw, including the backlight, before adding anything else to the 3V3 rail.

## RP2350 USB board

The RP2350 version of the stick has the same shape and the same edge pins as the RP2040 one,
so the display and joystick wiring above doesn't change. The differences are below.

| Part | Details |
|---|---|
| MCU | **RP2350A** (QFN-60), dual core, 520 KB SRAM, 12 MHz crystal |
| Flash | The product sheet says 4 MB. The schematic shows a **W25Q128JV** (16 MB). Check the chip on your board. |
| RGB LED | **WS2812B-0807** (`LE1`) on **GP22**. The RP2040 stick has no LED. |
| Size | 17.5 × 38.0 mm, 4.8 g, USB-A plug |

![RP2350 USB board pinout](images/rp2350_pinout.jpg)

![RP2350 USB board description](images/rp2350_desc.jpg)

![RP2350 USB board schematic](images/rp2350_schematics.png)

The firmware picks the LED pin with `PICO_RP2350` (see [`src/config.h`](../src/config.h)):
GP22 on RP2350, none on RP2040. `tinker_pad.sh` builds for `pico2` by default.
