# Griffin Rescue

A silly Christmas action game for the Tinker Pad. The zombie elves have stolen Santa's Griffin, and you ride out along a snowy road that scrolls from right to left, blasting the elves that shamble in from the right while braziers and campfires roll past in the snow. Pick one of four school houses, each with its own weapon, and a hero to ride: Santa on his Harley Davidson, or one of three teachers. Score enough in time and the Griffin is rescued. The title scene shows the school picture with the sleigh and reindeer from [xmas93](https://github.com/RobertSundling/xmas93), a Christmas animation Robert Sundling made on Christmas Eve 1993 for MS-DOS, and all the text is in a flowing script face.

<p align="center">
  <img src="docs/game/title.png" alt="Title screen" width="48%">
  <img src="docs/game/gameplay.png" alt="Gameplay" width="48%">
</p>

## Hardware

Tinker Pad is an RP2040 or RP2350 USB stick with a 3.5" ILI9488 display (480 × 320, landscape), a 5-way joystick (UP, DOWN, LEFT, RIGHT and MID) and two buttons, SET and RST. There is no sound hardware and no operating system, and the code is C with the Raspberry Pi Pico SDK. The wiring, the pinout and photos of the board are in [docs/hardware.md](docs/hardware.md).

## The game

Press SET on the title, choose a house and a hero, watch three short story scenes, and ride. Move between the three lanes and fire your weapon to knock down the elves before they reach you. Each elf is worth 10 points, quick kills in a row build a combo multiplier, and you lose a heart every time an elf gets to you; with all three gone it is game over, and the best score since power-on is shown.

**To win, reach 500 points within 3 minutes.** The gold bar under the scoreboard fills as you go and the clock counts down next to the hearts. Make it and the last cutscene plays: the Griffin is free. Run out of time and it is "Time is up".

## Houses and weapons

Every hit does one point of damage, so the gift-box-helmet elves need two hits and everything else goes down in one. The houses differ in how the hits arrive.

| House | Weapon | How it works |
|---|---|---|
| Sumach (green) | Tornado streak | Press MID: a green whoosh zooms down the whole lane and spins every elf it passes once. About 1.2 s to reload, shown by the meter on the scoreboard. |
| Whiteleaf (yellow) | Flamethrower | Hold MID: a big, hot jet of fire burns everything in front of you. After 2.5 s it gets too hot and must cool all the way down; the meter shows the heat. |
| Kimble (red) | Fireball | Press MID: a big fireball zooms down your lane, about 0.3 s between throws. Fast, simple and super sure. |
| Chequers (blue) | Spirit wisp | Press MID: a blue sparkle floats straight down your lane and stops at the first elf it hits, about 0.5 s between sparkles. |

## Heroes

Santa rides his candy-cannon Harley Davidson. The five teachers are Mr McLeod in a tank, Ms Stokes on a horse, Miss T on a Royal Enfield, Mrs Marlow on skis and Mr Nethercott on an elephant. The hero is only a different picture, and where the weapon leaves from: the hit area, speed and damage are the same. On the hero menu LEFT and RIGHT move along a row and UP and DOWN change row.

## Levels

There are no levels: the game gets harder the longer you last, with more elves, faster ones, and more of the runners and the helmeted ones. It reaches its hardest after about two minutes.

## Characters

The elves are walkers (slow), runners (fast, orange hats) and gift-box-helmet elves that take two hits. Now and then a cookie (one heart back) or a mug of hot cocoa (the weapon fires in all three lanes for 5 seconds) rolls by in a lane.

## Controls

| Button | Action |
|---|---|
| SET (title) | Go to the house menu |
| LEFT / RIGHT (house menu), any direction (hero menu) | Choose |
| SET or MID (menus and story) | Pick, or go on to the next scene |
| UP / DOWN | Move between the three road lanes |
| LEFT / RIGHT (playing) | Slow down / speed up (the road scrolls slower or faster) |
| MID | Use the weapon (hold it for the flamethrower) |
| SET (playing) | Pause and resume |
| SET (game over or rescue screen) | Back to the title |
| RST (playing or paused) | Asks you to confirm a reset, showing your score: RST again resets to the title, SET goes back to the game |
| RST (anywhere else) | Back to the title |

Hold MID while you power the board on to run the display test.

## Tuning

The numbers that set the difficulty are `#define`s at the top of `src/play.c`: how often elves come (`SPAWN_START_S`, `SPAWN_MIN_S`), how fast they walk and run, how many are runners or helmeted, how long the difficulty takes to ramp up (`RAMP_S`), the win rule (`WIN_SCORE` and `WIN_TIME_S`), the cocoa, and each weapon (the fireball's reach and rate, the flamethrower's reach and heat, the streak's reload, the wisp's speed). How often the fires turn up is at the top of `src/fires.c`.

## How it is built

The story scenes are four 480 x 320 pictures with 32 colours each, kept in flash as palette images, and the heroes are 84 x 54 pictures cut from larger artwork. The game draws a strip of 8 rows at a time and only sends the 16-pixel tiles that changed, so it runs at 30 frames a second without a frame buffer. The second processor core draws the fire effects in the background. It builds for the RP2350 (Pico 2) and the RP2040; the fires are slower on the RP2040, which has no floating point hardware, but the game itself is not.

## Credits

- Title animation: the sleigh and reindeer from [xmas93](https://github.com/RobertSundling/xmas93) by Robert Sundling (MIT), art in `src/xmas_art.c`.
- Title background: the school picture `title.png`, converted to 256 colours by `tools/make_title_bg.py` into `src/title_bg.c`.
- Fireball, flamethrower, fire tornado, spirit flame, brazier and campfire: [pixelfx](https://github.com/patch-gg/pixelfx) by Patch (MIT), ported to C in `lib/pixelfx`.
- Lettering: Mountains of Christmas by Crystal Kluge (Font Diner, Inc. / Tart Workshop), Bold and Regular, used for all the game's text and turned into bitmaps in `src/gothic.c`, `src/title_name.h` and `src/overlay_text.h`. Licence: SIL Open Font License 1.1.
- Sprites: a 16-bit pixel-art pack, in `src/sprite_art.c`.
- Cutscene pictures and the teacher pictures: generated pixel art, in `src/cutscene_art.c` and `src/hero_art.c`.
