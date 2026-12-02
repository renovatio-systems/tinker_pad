# Flocking Boids

A flock of swallows flies over a lake while a school of fish swims under it, all steered by the boids flocking rules and stepped at a fixed 60 Hz. You pick which side to play on the menu. The simulation is ported from SpriteCook's Godot boids project (spritecook.ai/blog/boids-flocking-birds-fish-2d-game), which has no licence file, so check with SpriteCook before distributing.

<p align="center">
  <img src="docs/game/title.png" alt="Title screen" width="48%">
  <img src="docs/game/gameplay.png" alt="Gameplay" width="48%">
</p>

## Hardware

Tinker Pad is an RP2040 or RP2350 USB stick with a 3.5" ILI9488 display (480 × 320, landscape), a 5-way joystick (UP, DOWN, LEFT, RIGHT and MID) and two buttons, SET and RST. There is no sound hardware and no operating system, and the code is C with the Raspberry Pi Pico SDK. The wiring, the pinout and photos of the board are in [docs/hardware.md](docs/hardware.md).

## The game

Play the swallows and dive the flock at the water to catch fish, or play the fish and dive deep to dodge the swooping swallows. Every catch or dodge scores points, and a score area at the bottom shows your count, the air status, your score and the other side's count.

## Levels

There are no levels, only two modes picked on the menu: Boids and Fish. A round ends when your flock is gone or, as the fish, when the swallows run out or the school reaches 50.

## Characters

The swallows are a flock that follows a leader point you steer, and a bird that misses its dive is lost. The fish are a school that follows its own leader point, and they hide deep under the water for as long as their air lasts.

## Controls

| Button | Action |
|---|---|
| LEFT / RIGHT (menu) | Choose Boids or Fish |
| SET (menu) | Start |
| UP / DOWN / LEFT / RIGHT | Steer your flock or school |
| MID | Boids: dive at the water. Fish: dive deep (uses air) |
| SET (playing) | Pause and resume |
| RST | Back to the menu |
