# Veera art tools

`export.py` draws every sprite and background layer for Veera (the hero, enemies, boss, pickups and the
four level backdrops) and writes `veera_art.h` for the firmware. Each character is built from shaded limbs
at 4x resolution, snapped to the fixed palette in `pal.py`, outlined and cropped.

    pip install pillow numpy
    python3 export.py --rebuild      # writes veera_art.h (and veera_art.js, used by the web player)
    cp veera_art.h ../../src/

Edit `hero.py`, `enemies.py` or `bg.py` to change the art. Index 0 in the palette is transparent.
