#!/usr/bin/env python3
"""Writes src/fx_table.c: every effect in src/fx_*.c, in play order, each left out when its canvas is bigger than the
board holds (PX_CANVAS_MAX in px_core.h). The sizes are read from the effect's own .w and .h (or the SIZE_W and SIZE_H
constants that the implosion uses).

Usage: python3 tools/make_table.py
The order is the one below; effects not listed are added at the end, in file-name order.
"""
import glob
import os
import re

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "..", "src")
ORDER = ["brazier", "campfire", "candle", "fireball", "meteor", "fire_breath", "fire_ring", "fire_tornado", "flame_pillar",
         "flamethrower", "spirit_flame", "torch", "implosion", "firework_burst"]


def sizes(path):
    s = open(path).read()
    m = re.search(r"const px_effect_t (px_fx_\w+) = \{(.*?)\};", s, re.S)
    if not m:
        return None
    body = m.group(2)
    w = re.search(r"\.w = (\w+)", body).group(1)
    h = re.search(r"\.h = (\w+)", body).group(1)
    # named sizes, from the file's #define lines
    defs = dict(re.findall(r"#define (\w+) (\d+)", s))
    w = int(defs.get(w, w))
    h = int(defs.get(h, h))
    return m.group(1), w, h


def main():
    found = {}
    for f in sorted(glob.glob(os.path.join(SRC, "fx_*.c"))):
        r = sizes(f)
        if r:
            found[os.path.basename(f)[3:-2]] = (r[0], r[1], r[2], os.path.basename(f))
    names = [n for n in ORDER if n in found] + sorted(n for n in found if n not in ORDER)
    lines = ["// The effects in the library, in play order. Written by tools/make_table.py: an effect whose canvas is bigger",
             "// than the board holds (PX_CANVAS_MAX) is left out, so every entry here can be played.",
             '#include "pixelfx.h"', "#include \"px_core.h\"", ""]
    for n in names:
        sym, w, h, fn = found[n]
        lines.append(f"extern const px_effect_t {sym};")
    lines += ["", "const px_effect_t *const px_effects[] = {"]
    for n in names:
        sym, w, h, fn = found[n]
        lines.append(f"#if {w} * {h} <= PX_CANVAS_MAX")
        lines.append(f"    &{sym}, // {n} ({w} x {h})")
        lines.append("#endif")
    lines += ["    (const px_effect_t *)0, // ends the list when every effect is left out", "};", "",
              "const int px_effect_count = sizeof px_effects / sizeof px_effects[0] - 1;", ""]
    out = os.path.join(SRC, "fx_table.c")
    with open(out, "w") as f:
        f.write("\n".join(lines))
    print("wrote", out, "with", len(names), "effects")


if __name__ == "__main__":
    main()
