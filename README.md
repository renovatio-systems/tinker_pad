# tinker_pad

Turtle Smash, ported from the turtle-smash game onto the Tinker Pad. An armoured turtle walks the meadow and fires cannonballs at war-pigs flying overhead. Each game gives you 100 balls, and every pig you hit scores. The game is in `src/game.c`, and it runs on both the 3.5" and the 2.2" panel. Holding MID while you power the board on still shows the display test (colour bands, then solid colours) to check the wiring.

<p align="center">
  <img src="docs/game/title.png" alt="Title screen" width="48%">
  <img src="docs/game/gameplay.png" alt="Gameplay" width="48%">
</p>

## Hardware

Tinker Pad is an RP2040 or RP2350 USB stick with a 3.5" ILI9488 display (480 × 320, landscape) or a 2.2" ILI9341 display (320 × 240, landscape), chosen at build time with `DISPLAY_SIZE=3.5` (the default) or `DISPLAY_SIZE=2.2`. It also has a 5-way joystick (UP, DOWN, LEFT, RIGHT and MID) and two buttons, SET and RST. There is no sound hardware and no operating system, and the code is C with the Raspberry Pi Pico SDK. The wiring, the pinout and photos of the board are in [docs/hardware.md](docs/hardware.md).

## Controls

| Button | Action |
|---|---|
| LEFT / RIGHT | Walk the turtle |
| UP / DOWN | Aim the cannon (10° to 65°) |
| MID (hold, then release) | Charge the power, then fire |
| SET | Start from the title and the story; pause and resume |
| RST | New game |
