# tinker_pad

A starter kit for a game or gadget on the Tinker Pad. Out of the box it runs a small demo: a title, a box you move with the joystick, and a button legend that lights up while you hold each button. Replace `src/game.c` with your own game. Holding MID while you power the board on shows a display test (colour bands, then solid colours) that helps you check the wiring.

<p align="center">
  <img src="docs/game/title.png" alt="Title screen" width="48%">
  <img src="docs/game/gameplay.png" alt="Gameplay" width="48%">
</p>

## Hardware

Tinker Pad is an RP2040 or RP2350 USB stick with a 3.5" ILI9488 display (480 × 320, landscape) or a 2.2" ILI9341 display (320 × 240, landscape), chosen at build time with `DISPLAY_SIZE=3.5` (the default) or `DISPLAY_SIZE=2.2`. It also has a 5-way joystick (UP, DOWN, LEFT, RIGHT and MID) and two buttons, SET and RST. There is no sound hardware and no operating system, and the code is C with the Raspberry Pi Pico SDK. The wiring, the pinout and photos of the board are in [docs/hardware.md](docs/hardware.md).

## Controls

| Button | Action |
|---|---|
| UP / DOWN / LEFT / RIGHT | Move the box |
| MID | Change the box's colour |
| SET | Pause and resume |
| RST | Reset the canvas |
