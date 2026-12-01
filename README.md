# Christmas

A Christmas animation for the Tinker Pad. Santa's sleigh and eight reindeer fly across a night sky, "Merry Christmas" appears in red, and then the sleigh keeps flying by at a different height each time.

It is a port of [xmas93](https://github.com/RobertSundling/xmas93), a Christmas animation Robert Sundling made on Christmas Eve 1993 for MS-DOS (MIT licence, his art is in `src/xmas_art.c`). The flights, the banner and the timing follow his program. The 320 × 200 picture is stretched to fill the 480 × 320 screen, and Santa and the reindeer are drawn twice as big. His "To Mom From Bob" card and the scene where Santa drops a tree and walks over to it are left out.

## Hardware

Tinker Pad is an RP2040 or RP2350 USB stick with a 3.5" ILI9488 display (480 × 320, landscape), a 5-way joystick (UP, DOWN, LEFT, RIGHT and MID) and two buttons, SET and RST. There is no sound hardware and no operating system, and the code is C with the Raspberry Pi Pico SDK. The wiring, the pinout and photos of the board are in [docs/hardware.md](docs/hardware.md).

## Controls

| Button | Action |
|---|---|
| SET | Play the animation again from the start |
| RST | Play the animation again from the start |
