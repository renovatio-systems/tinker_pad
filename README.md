# Reckalambo

An arcade game where a jaguar smashes up a sports car with a hammer, sells the wreck, and does a little dance. Everything is paid in WRECK$, which you earn by wrecking, and you spend it in the shop on cars, hammers, a bear and backdrops.

<p align="center">
  <img src="docs/game/title.png" alt="Title screen" width="48%">
  <img src="docs/game/gameplay.png" alt="Gameplay" width="48%">
</p>

## Hardware

Tinker Pad is an RP2040 or RP2350 USB stick with a 3.5" ILI9488 display (480 × 320, landscape), a 5-way joystick (UP, DOWN, LEFT, RIGHT and MID) and two buttons, SET and RST. There is no sound hardware and no operating system, and the code is C with the Raspberry Pi Pico SDK. The wiring, the pinout and photos of the board are in [docs/hardware.md](docs/hardware.md).

## The game

Swing the hammer at the car as it slides left and right while gorillas are thrown at the jaguar, and raise the shield to bounce them back at the car. The jaguar has three hearts (the bear has four), each gorilla hit takes one, and when they are gone it is game over and the game starts again from the title, and the WRECK$ you earn comes from hits, bounced gorillas, a time bonus and the sale of the wreck.

## Levels

Level 1 is wrecking the Urus on the race track, and after it you visit the shop. Each trip through the shop starts the next level, which gets harder with more and faster gorillas, and plays on the backdrop, car, hero and hammer you picked.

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
| UP / DOWN (shop) | Pick a tab: CAR, HAMMER, HERO, WORLD or GO! |
| LEFT / RIGHT (shop) | Look through the items in the tab |
| SET (shop) | Buy and select the item on show, or start the next level on the GO! tab |
| RST | Back to the title |
