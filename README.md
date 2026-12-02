# Agent Jatayu

A small arcade game for the Tinker Pad, based on the Ramayana. You play Jatayu, the king of the vultures, who tries to stop Ravana from carrying off Sita.

<p align="center">
  <img src="docs/game/title.png" alt="Title screen" width="48%">
  <img src="docs/game/gameplay.png" alt="Gameplay" width="48%">
</p>

## Hardware

Tinker Pad is an RP2040 or RP2350 USB stick with a 3.5" ILI9488 display (480 × 320, landscape), a 5-way joystick (UP, DOWN, LEFT, RIGHT and MID) and two buttons, SET and RST. There is no sound hardware and no operating system, and the code is C with the Raspberry Pi Pico SDK. The wiring, the pinout and photos of the board are in [docs/hardware.md](docs/hardware.md).

## The game

Fly, fight and climb as Jatayu with his golden claws, chakra and trident, spending divine energy on the stronger attacks. Jatayu has 200 health, and at 0 the game is over and SET tries again.

## Levels

There are four levels: an air fight against waves of Rakshasas, three Rakshasas one after another on the ground, a climb up three platform stages after Ravana's chariot, and a story with five scenes and no gameplay. You pick the level on the title screen by pressing SET that many times and waiting about a second.

## Characters

Jatayu is the hero. The enemies are the Rakshasas (the Blood Warrior, the Shadow Spearman and the Demon Commander) and Ravana, who carries Sita away in his flying chariot.

## Controls

| Button | Level 1 (air) | Level 2 (ground) | Level 3 (platforms) |
|---|---|---|---|
| Joystick | Fly in 8 directions | Walk left / right | Walk left / right |
| UP | Fly up | Jump | Jump |
| DOWN (hold) | Fly down | Shield | |
| MID | Claw swing (a third quick swing is a double slash) | Chakra from his beak | Light the nearest diya (checkpoint) |
| SET | Divine claw burst (40 energy) | Trident (costs energy) | Start, and continue on the final screen |
| Double-tap a direction | Dash | | |
| RST | Back to the title | Back to the title | Back to the title |
| SET (title) | Press 1 to 4 times to choose the level | | |
