# Reckalambo

An arcade game where a jaguar smashes up a sports car with a hammer, sells the wreck, and does a little dance. Everything is paid in WRECK$, which you earn by wrecking, and you spend it in the shop on cars, hammers, jewels, a bear and backdrops.

## Hardware

Tinker Pad is an RP2040 or RP2350 USB stick with a 3.5" ILI9488 display (480 × 320, landscape), a 5-way joystick (UP, DOWN, LEFT, RIGHT and MID) and two buttons, SET and RST. There is no sound hardware and no operating system, and the code is C with the Raspberry Pi Pico SDK. The wiring, the pinout and photos of the board are in [docs/hardware.md](docs/hardware.md).

## The game

Swing the hammer at the car as it slides left and right while gorillas are thrown at the jaguar, and raise the shield to bounce them back at the car. Three gorilla hits restart the level, and the WRECK$ you earn comes from hits, bounced gorillas, a time bonus and the sale of the wreck.

## Levels

Level 1 is finished: wreck the car, sell it, then visit the shop. Level 2 is planned and will use the cars, hammers and backdrops you bought.

## Characters

The jaguar is the hero and carries the hammer. The enemies are the gorillas, and the car is the target, with a pickup, a Porsche and a Ferrari to buy as replacements.

## Controls

| Button | Action |
|---|---|
| SET (title) | Start |
| UP / DOWN / LEFT / RIGHT | Move the jaguar |
| MID | Swing the hammer |
| SET | Shield (recharges for 3 seconds) |
| SET (end screen) | Go to the shop, or retry |
| UP / DOWN (shop) | Move the cursor |
| SET (shop) | Buy or select |
| RST | Back to the title |
