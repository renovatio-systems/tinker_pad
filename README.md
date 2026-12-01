# Santa's Candy Cane Rampage

A silly Christmas action game for the Tinker Pad. Santa rides a motorbike along a snowy road that scrolls from right to left, and swings a big candy cane at the zombie elves that shamble in from the right. The title scene is a port of [xmas93](https://github.com/RobertSundling/xmas93), a Christmas animation Robert Sundling made on Christmas Eve 1993 for MS-DOS (MIT licence, his art is in `src/xmas_art.c`).

## Hardware

Tinker Pad is an RP2040 or RP2350 USB stick with a 3.5" ILI9488 display (480 × 320, landscape), a 5-way joystick (UP, DOWN, LEFT, RIGHT and MID) and two buttons, SET and RST. There is no sound hardware and no operating system, and the code is C with the Raspberry Pi Pico SDK. The wiring, the pinout and photos of the board are in [docs/hardware.md](docs/hardware.md).

## The game

Move between the three lanes and swing the candy cane to knock down the elves before they reach you. Each elf is worth 10 points, quick hits in a row build a combo multiplier, and you lose a heart every time an elf gets to Santa; with all three gone it is game over, and the best score since power-on is shown.

## Levels

There are no levels: the game gets harder the longer you last, with more elves, faster ones, and more of the runners and the helmeted ones. It reaches its hardest after about two minutes.

## Characters

Santa rides the bike with dark glasses and a big candy cane. The elves are walkers (slow), runners (fast, orange hats) and gift-box-helmet elves that take two hits, and now and then a cookie (one heart back) or a mug of hot cocoa (a bigger candy cane swing for 5 seconds) rolls by in a lane.

## Controls

| Button | Action |
|---|---|
| SET (title) | Start |
| UP / DOWN | Move between the three road lanes |
| LEFT / RIGHT | Slow down / speed up (the road scrolls slower or faster) |
| MID | Swing the candy cane (about 0.3 s between swings) |
| SET (playing) | Pause and resume |
| SET (game over) | Back to the title |
| RST | Back to the title |

Hold MID while you power the board on to run the display test.
