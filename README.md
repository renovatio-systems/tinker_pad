# Doom Fire

The PSX Doom fire effect, drawn full screen. The flames burn up from the bottom edge to about two thirds of the screen, and on the RP2350 board the RGB LED flickers along with them. The simulation runs at 20 steps a second whatever the frame rate, and it is ported from filipedeschamps/doom-fire-algorithm (MIT).

<p align="center">
  <img src="docs/game/title.png" alt="Title screen" width="48%">
  <img src="docs/game/gameplay.png" alt="Gameplay" width="48%">
</p>

## Hardware

Tinker Pad is an RP2040 or RP2350 USB stick with a 3.5" ILI9488 display (480 × 320, landscape), a 5-way joystick (UP, DOWN, LEFT, RIGHT and MID) and two buttons, SET and RST. There is no sound hardware and no operating system, and the code is C with the Raspberry Pi Pico SDK. The wiring, the pinout and photos of the board are in [docs/hardware.md](docs/hardware.md).

## Controls

| Button | Action |
|---|---|
| UP | Hotter |
| DOWN | Cooler |
| MID | Put the fire out, or relight it |
| SET | Pause and resume |
| RST | Restart |
