# Candy Cannon

A silly Christmas action game for the Tinker Pad. Santa rides a motorbike along a snowy road that scrolls from right to left and throws fireballs at the zombie elves that shamble in from the right, while braziers and campfires roll past in the snow. The title scene is a port of [xmas93](https://github.com/RobertSundling/xmas93), a Christmas animation Robert Sundling made on Christmas Eve 1993 for MS-DOS, and all the text is in a gothic blackletter face.

<p align="center">
  <img src="docs/game/title.png" alt="Title screen" width="48%">
  <img src="docs/game/gameplay.png" alt="Gameplay" width="48%">
</p>

## Hardware

Tinker Pad is an RP2040 or RP2350 USB stick with a 3.5" ILI9488 display (480 × 320, landscape), a 5-way joystick (UP, DOWN, LEFT, RIGHT and MID) and two buttons, SET and RST. There is no sound hardware and no operating system, and the code is C with the Raspberry Pi Pico SDK. The wiring, the pinout and photos of the board are in [docs/hardware.md](docs/hardware.md).

## The game

Move between the three lanes and throw fireballs to knock down the elves before they reach you. Each elf is worth 10 points, quick hits in a row build a combo multiplier, and you lose a heart every time an elf gets to Santa; with all three gone it is game over, and the best score since power-on is shown.

## Levels

There are no levels: the game gets harder the longer you last, with more elves, faster ones, and more of the runners and the helmeted ones. It reaches its hardest after about two minutes.

## Characters

Santa rides the bike with dark glasses, and the elves are walkers (slow), runners (fast, orange hats) and gift-box-helmet elves that take two hits. Now and then a cookie (one heart back) or a mug of hot cocoa (bigger fireballs, one in every lane, for 5 seconds) rolls by in a lane.

## Controls

| Button | Action |
|---|---|
| SET (title) | Start |
| UP / DOWN | Move between the three road lanes |
| LEFT / RIGHT | Slow down / speed up (the road scrolls slower or faster) |
| MID | Throw a fireball (about 0.3 s between throws) |
| SET (playing) | Pause and resume |
| SET (game over) | Back to the title |
| RST (playing or paused) | Asks you to confirm a reset, showing your score: RST again resets to the title, SET goes back to the game |
| RST (title or game over) | Back to the title |

Hold MID while you power the board on to run the display test.

## Tuning

The numbers that set the difficulty are `#define`s at the top of `src/play.c`: how often elves come (`SPAWN_START_S`, `SPAWN_MIN_S`), how fast they walk and run, how many are runners or helmeted, how long the difficulty takes to ramp up (`RAMP_S`), the fireball's reach and size, and how long the cocoa lasts. How often the fires turn up is at the top of `src/fires.c`.

## How it is built

The game draws a strip of 8 rows at a time and only sends the 16-pixel tiles that changed, so it runs at 30 frames a second without a frame buffer. The second processor core draws the fire effects in the background. It builds for the RP2350 (Pico 2) and the RP2040; the fires are slower on the RP2040, which has no floating point hardware, but the game itself is not.

## Credits

- Title animation: [xmas93](https://github.com/RobertSundling/xmas93) by Robert Sundling (MIT), art in `src/xmas_art.c`.
- Fireball, brazier and campfire: [pixelfx](https://github.com/patch-gg/pixelfx) by Patch (MIT), ported to C in `lib/pixelfx`.
- Lettering: UnifrakturCook Bold by j. 'mach' wust (SIL Open Font License 1.1), as bitmaps in `src/gothic.c`, `src/title_name.h` and `src/overlay_text.h`.
- Sprites: a 16-bit pixel-art pack, in `src/sprite_art.c`.
