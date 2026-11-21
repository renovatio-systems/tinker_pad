You are building a small game for tinker_pad, a handheld board with a 480 × 320 colour screen
(16-bit RGB565), a five-direction joystick (UP, DOWN, LEFT, RIGHT, plus MID in the centre), and the
SET and RST buttons. RST resets the game. There is no sound and no operating system.
The firmware is written in C with the Raspberry Pi Pico SDK 2.x. The starter kit is the `release`
branch of the tinker_pad repo.

Only three functions in src/game.c need writing:
- game_init(): called once at power-up and again when RST is pressed.
- game_update(held, pressed): called 30 times a second. `held` lists the buttons down now;
  `pressed` lists the buttons that went down since the last tick.
- game_draw(buf, y0, rows): called once per strip of 8 rows. Draw into `buf` (RGB565 pixels).

Game name: astrayuddha

## Characters
Use these exact names in the code and text. Any other spelling of a name in the ideas below means one of these.
- Hero: Rama — A brave and noble prince. A great archer.
- Hero: Laxmana — Rama's brother. Great archer as well.
- Villain: Rakshasa — Hindu demons
- Villain: Ravana — Ravana is the ten-headed, twenty-armed Rakshasa king of Lanka and the primary antagonist in the Hindu epic, the Ramayana

## Ideas from the kids
Keep all content kind and suitable for children.

### Idea 1
- What would your game be about? Who is the hero? its a 3 level game where the heroes are Rama  or Laxmana  fight Rakshasa and Ravana
- What new enemy would you add? What does it look like, and how does it attack? Rakshasa from hindu scripture Ramayana - Rakshasa . Final boss - Ravana  with his ten heads.
- What should a level be? What is the goal, and what makes it harder than the last one? It should be about accuracy of shooting arrows are target. Goal is to get all the Rakshasa in every level. Points are based on accuracy and speed. Each level has more and fast moving Rakshasa. Last one is ten header Ravana,
- What power would the hero get, and what does it cost? New powers for Rama sharanga - bow and arrow
New powers for Laxmana dhanush - bow and arrow
- What should the ending look like? Ravana  defeated by Rama and total points. He loses one head at a time.

## Character pictures
Finished PNGs are in the art/ folder, at the sizes shown.
- Rama (Hero): 140 × 140 px. not made yet: use a coloured rectangle.
- Laxmana (Hero): 140 × 140 px. not made yet: use a coloured rectangle.
- Rakshasa (Villain): 140 × 140 px. not made yet: use a coloured rectangle.
- Ravana (Villain): 140 × 140 px. not made yet: use a coloured rectangle.

## What to do
1. Propose a short plan: the controls, the goal, and how the ideas map to levels or features.
   Pick one simple first version, and say what you left out.
2. Implement it in src/game.c (and helper files if needed), using coloured rectangles where art is missing.
3. Keep to the screen size and a 30-tick update rate. Keep text large and simple.
4. Art: convert each PNG to a C array with the project's converter. Treat the background colour as
   transparent. For sprites use magenta #FF00FF, and document any other transparency colour you use.
5. Build with CMake 3.13 or newer, the Arm GCC toolchain and Pico SDK 2.x. The default board is
   pico2 (RP2350). For the RP2040 stick use -DPICO_BOARD=rp2040_usb_stick. The output is tinker_pad.uf2.
6. Explain what you built, how to build it, and what to test on the device.