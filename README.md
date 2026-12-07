# Astrayuddha

An archery game for the Tinker Pad, based on the Ramayana. Rama, or his brother Laxmana, shoots arrows at the Rakshasa and then at Ravana.

<p align="center">
  <img src="docs/game/title.png" alt="Title screen" width="48%">
  <img src="docs/game/gameplay.png" alt="Gameplay" width="48%">
</p>

## Hardware

Tinker Pad is an RP2040 or RP2350 USB stick with a 3.5" ILI9488 display (480 × 320, landscape), a 5-way joystick (UP, DOWN, LEFT, RIGHT and MID) and two buttons, SET and RST. There is no sound hardware and no operating system, and the code is C with the Raspberry Pi Pico SDK. The wiring, the pinout and photos of the board are in [docs/hardware.md](docs/hardware.md).

## The game

Pick Rama or Laxmana on the title screen and aim with the joystick. MID shoots an arrow toward the aim cross, and each hit scores 100 plus a speed bonus for quick shots. Three hearts protect the hero from the Rakshasa's fireballs. Shoot a fireball out of the air to stop it, and it scores 25.

Clear the three Rakshasa levels, and then hit Ravana ten times, one head per hit. Each cleared level adds an accuracy bonus of 5 points for every percent of arrows that hit. When you run out of arrows or hearts, MID tries the level again and your points are kept.

## Levels

There are four levels. Levels 1 and 3 are at night, with stars and a moon. Level 2 and Ravana's level are in daytime, with a sun and clouds. Each Rakshasa level has more Rakshasa than the last, and they move faster.

## Characters

Rama and Laxmana are the heroes, and you choose one on the title screen. The enemies are the Rakshasa, who breathe fireballs at the hero, and Ravana, who has ten heads.

## Controls

| Button | Action |
|---|---|
| LEFT / RIGHT (title) | Choose Rama or Laxmana |
| MID (title) | Start |
| Joystick | Move the aim cross |
| MID | Shoot an arrow toward the aim cross |
| SET | Raise the shield around the hero |
| MID (out of arrows or hearts) | Try the level again, points kept |
| MID (win) | Back to the title |
| RST | Restart from the title |

The shield lasts 2 seconds and blocks fireballs. It takes 8 seconds from the moment it goes up before it can be raised again.

Hold MID while you power the board on to run the display test.

## Tuning

The numbers that set the difficulty are at the top of `src/game.c`, in the layout and timing `#define`s. The shield timing is `SHIELD_RECHARGE`. The sky is drawn in `src/game.c` as well.

## How it is built

The game draws a strip of 8 rows at a time, so it runs without a frame buffer. The sprites and projectile pictures are converted into C arrays in `src/art.c`, with magenta #FF00FF as the transparent colour. The build defaults to the RP2350 (Pico 2), and the pixel clock is a cmake option, `-DILI9488_PIXEL_MHZ=20|25|30|37.5`.

## Credits

- Art: the character, projectile and shield pictures, converted into `src/art.c` by `tools/make_art.py`, `tools/make_projectiles.py` and `tools/make_shield.py`.
- Font: `lib/font5x7`.
