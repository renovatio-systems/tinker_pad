# Pixel Effects

Twelve pixel-art fire effects for the Tinker Pad, drawn in real time by C code with no image files: a brazier, a campfire, a candle, a fireball, a meteor, a breath of fire, a ring of fire, a fire tornado, a flame pillar, a flamethrower, a spirit flame and a torch. Each one plays in a loop on the 480 × 320 screen, as big as it fits, and you can change its speed and the backdrop behind it. The effects are in `lib/pixelfx`, a library that other games can use to play an effect in a few lines.

<p align="center">
  <img src="docs/game/title.png" alt="Title screen" width="48%">
  <img src="docs/game/gameplay.png" alt="Gameplay" width="48%">
</p>

## Hardware

Tinker Pad is an RP2040 or RP2350 USB stick with a 3.5" ILI9488 display (480 × 320, landscape), a 5-way joystick (UP, DOWN, LEFT, RIGHT and MID) and two buttons, SET and RST. There is no sound hardware and no operating system, and the code is C with the Raspberry Pi Pico SDK. The wiring, the pinout and photos of the board are in [docs/hardware.md](docs/hardware.md).

## The effects

Every effect is a small function that draws one moment of itself, from the time it is given, into a canvas of its own: flame tongues, puffs that cool into smoke, embers and sparks, and a layer of light that is added on top. The canvas is then scaled up with sharp pixels over the backdrop, a strip of the screen at a time. The effects are ports of [pixelfx](https://github.com/patch-gg/pixelfx) by Patch, and they all loop without a visible seam.

## Controls

| Button | Action |
|---|---|
| SET | Next effect |
| RST | Previous effect |
| UP / DOWN | Faster / slower (25% to 300%) |
| LEFT / RIGHT | Previous / next backdrop (the one the effect was made for, dark, stone floor, night sky, light, black) |

Hold MID while you power the board on to run the display test.

## Use it in your own game

Playing an effect takes three calls: `px_start()` to pick one, `px_update()` every tick to move it on, and `px_draw()` for every strip in `game_draw()`. `src/game.c` is the example. `cmake -DPX_PROFILE=1` prints how long each effect takes to draw over USB serial, and `cmake -DSYS_CLOCK_MHZ=...` sets the processor clock (150 by default).

## Credits

- Effects: [pixelfx](https://github.com/patch-gg/pixelfx) by Patch (MIT), ported to C in `lib/pixelfx`. The fire recipes are adapted from Sprite Fusion's open-source fire (MIT, Copyright (c) 2026 Hugo Duprez).
