# Ninja Invasion

A jungle action game for the Tinker Pad. The ninja Jimmy Bob fights through nine levels of skeletons and ghosts, then takes on the Mega Boss. Coins and bought armour are saved in the board's flash, so they survive power-off and RST, and only flashing new firmware erases them.

<p align="center">
  <img src="docs/game/title.png" alt="Title screen" width="48%">
  <img src="docs/game/gameplay.png" alt="Gameplay" width="48%">
</p>

## Hardware

Tinker Pad is an RP2040 or RP2350 USB stick with a 3.5" ILI9488 display (480 × 320, landscape), a 5-way joystick (UP, DOWN, LEFT, RIGHT and MID) and two buttons, SET and RST. There is no sound hardware and no operating system, and the code is C with the Raspberry Pi Pico SDK. The wiring, the pinout and photos of the board are in [docs/hardware.md](docs/hardware.md).

## The game

Walk, jump and attack with a crossbow or a samurai sword to clear every wave, and Jimmy Bob has five hearts to last the level. Kills, streaks and accurate shots earn coins, which you spend in the shop on armour for Jimmy Bob and his sidekicks.

## Levels

There are nine themed levels (Night Sky, Sunny Sky, Race Track, Graveyard, Mansion, Forest, Lava Bridge, Football Pitch and Desert). Level 10 is the Big Boss fight, and the shop opens after each level.

## Characters

Jimmy Bob is the hero, and from level 2 a random sidekick joins him: a golden eagle that fires lasers, a yellow living banana that throws peels, or a Tasmanian devil. The enemies are skeletons, which only the sword can kill, ghosts that take either weapon, and the Mega Boss, who shoots snake poison darts.

## Controls

| Button | Action |
|---|---|
| SET (title) | Start |
| MID (title) | Armour shop |
| LEFT / RIGHT | Walk |
| UP | Jump |
| MID | Attack with the weapon in hand |
| SET | Switch between crossbow and sword |
| RST | Ask "reset the game?". RST again resets, SET goes back to the game |
| SET (level clear) | Carry on to the shop and the next level |
| SET (out of hearts) | Try the level again, coins are kept |
| UP / DOWN / LEFT / RIGHT (shop) | Pick the character and the armour |
| MID (shop) | Buy or wear. UP from the top row selects the back arrow, and MID leaves |
