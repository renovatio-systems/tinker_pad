# Veera: Demon Realm

A side-scrolling action game for the Tinker Pad. Veera runs right through four levels, the Jungle Ruins, the Sun Temple, the Shadow Caves and the Asura Court, and has to defeat every demon on the screen to move on; the last level ends with the three-headed demon king Mahasura. Each level gives Veera a new weapon, and every weapon is a different kind of fire. The scenery is drawn in software: a night sky with stars, a crescent moon and drifting clouds, and four layers of Indian temple silhouettes (shikhara and gopuram towers, domes, palms, toranas and lamp pillars) that slide by at different speeds.

<p align="center">
  <img src="docs/game/title.png" alt="Title screen" width="48%">
  <img src="docs/game/gameplay.png" alt="Gameplay" width="48%">
</p>

## Hardware

Tinker Pad is an RP2040 or RP2350 USB stick with a 3.5" ILI9488 display (480 × 320, landscape), a 5-way joystick (UP, DOWN, LEFT, RIGHT and MID) and two buttons, SET and RST. There is no sound hardware and no operating system, and the code is C with the Raspberry Pi Pico SDK. The wiring, the pinout and photos of the board are in [docs/hardware.md](docs/hardware.md).

## The game

Run, jump and roll through each level and burn down the demons before they get to you. You start with seven hearts and every hit costs one or two, so the demons are tough and you will want to keep your distance. Kills score points, and the bow's arrows run out, so the demons drop more when they die. Clearing a level shows a banner and moves on to the next; losing all your hearts lets you try the level again with your score kept.

## Weapons

Each level unlocks one more weapon, and the newest one is in your hand when a level starts. SET switches between the ones you have.

| Weapon | Unlocked | Attack |
|---|---|---|
| Khanda (sword) | Level 1 | Breathes fire: a blast flies out from the blade and burns every demon it passes over |
| Dhanush (bow) | Level 2 | Shoots a fireball arrow. Arrows are limited ("ARROWS n" on the screen); each kill drops 4 more, up to 30 |
| Gada (mace) | Level 3 | A slow, heavy swing that lands a fire tornado, 3 damage |
| Trishul (trident) | Level 4 | A long, thin jet of flame from the spear tip |

## Demons

- **Imps** are small and fast, and run at Veera and claw at close range.
- **Brutes** are huge and slow, and wind up a club before they slam.
- **Bat spirits** hover, then swoop down and fly back up.
- **Mahasura** walks at Veera, dashes, and throws fireballs.

## Levels

There is one platform in view at a time, and they are long enough to land on and fight from. Torches stand along each level and flicker in the dark.

1. Jungle Ruins: broken towers in the trees.
2. Sun Temple: great shikharas and domes.
3. Shadow Caves: rock-cut gopurams between the rocks.
4. Asura Court: a hall of pillars before a fortress of towers, and Mahasura.

## Controls

| Button | Action |
|---|---|
| SET (title) | Start |
| LEFT / RIGHT | Run |
| UP | Jump |
| DOWN | Roll (dodges, with a short shield) |
| MID | Attack with the weapon in hand |
| SET | Switch weapon |
| MID (defeated) | Try the level again |
| MID (victory) | Play again |
| RST (playing) | Asks you to confirm a reset, showing your score: RST again resets to the title, SET goes back to the game |
| RST (anywhere else) | Back to the title |

Hold MID while you power the board on to run the display test.

## Tuning

The numbers that set the difficulty are at the top of `src/game.c`: `HEARTS_MAX`, the demons' health in `add_enemy()`, the arrows (`ARROWS_START`, `ARROWS_KILL`), the fire breath (`BREATH_SPEED`, `BREATH_TICKS`, `BREATH_SCALE`) and the platforms and spawn lists in the level data. The sky is set at the top of `src/scene.c`: `FIXED_U` holds it at one time of day (840 is deep night), and `-1` runs the full dawn, day, dusk and night cycle, which takes `CYCLE_TICKS` ticks.

## How it is built

The game draws a strip of 8 rows at a time and only sends the strips that changed, so it runs at 30 frames a second without a frame buffer. The sky colours are refreshed one strip at a time so a change in the light does not make the whole screen re-send. The second processor core draws the fire effects in the background. The picture is sent at a 30 MHz pixel clock by default; `cmake -DILI9488_PIXEL_MHZ=37.5` runs it faster, which is an overclock of the panel. The fire effects need about 440 KB of RAM, so this game builds for the RP2350 (Pico 2) only.

## Credits

- Fire effects: the torch, flamethrower, fireball, fire breath and fire tornado from [pixelfx](https://github.com/patch-gg/pixelfx) by Patch (MIT), ported to C in `lib/pixelfx`.
- Lettering: the Chintaron Regular font, as bitmaps in `src/chintaron.c`.
- Artwork: the story picture, Veera, the demons and the platform, in `src/veera_art.c`.
