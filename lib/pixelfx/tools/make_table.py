#!/usr/bin/env python3
"""Writes src/fx_table.c: every effect in src/fx_*.c, in play order, each left out when its canvas is bigger than the
board holds (PX_CANVAS_MAX in px_core.h). The sizes are read from the effect's own .w and .h (or the SIZE_W and SIZE_H
constants that the implosion uses).

Usage: python3 tools/make_table.py [--max N] [--table OUT.c] [--list OUT.cmake]
  --max N     the canvas limit to test against (default: PX_CANVAS_MAX in px_core.h, 51240)
  --table     where to write the table (default src/fx_table.c)
  --list      where to write the cmake list of effect sources to build (default src/fx_list.cmake)
An effect too big for the canvas is left out of the table and out of the build, so its state takes no RAM on the board.
The order is the one below; effects not listed are added at the end, in file-name order.
"""
import glob
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "..", "src")
ORDER = ["brazier", "campfire", "candle", "fireball", "meteor", "fire_breath", "fire_ring", "fire_tornado", "flame_pillar",
         "flamethrower", "spirit_flame", "torch", "implosion", "firework_burst"]


def canvas_max():
    s = open(os.path.join(SRC, "..", "include", "px_core.h")).read()
    return int(re.search(r"#define PX_CANVAS_MAX (\d+)", s).group(1))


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
    args = sys.argv[1:]
    opts = {"--max": None, "--table": os.path.join(SRC, "fx_table.c"), "--list": os.path.join(SRC, "fx_list.cmake")}
    for i in range(0, len(args), 2):
        opts[args[i]] = args[i + 1]
    limit = int(opts["--max"]) if opts["--max"] else canvas_max()
    found = {}
    for f in sorted(glob.glob(os.path.join(SRC, "fx_*.c"))):
        r = sizes(f)
        if r:
            found[os.path.basename(f)[3:-2]] = (r[0], r[1], r[2], os.path.basename(f))
    names = [n for n in ORDER if n in found] + sorted(n for n in found if n not in ORDER)
    fit = [n for n in names if found[n][1] * found[n][2] <= limit]
    left = [n for n in names if n not in fit]
    lines = ["// The effects in the library, in play order. Written by tools/make_table.py: only the effects that fit the canvas",
             "// (PX_CANVAS_MAX) are in it, so every entry here can be played.",
             '#include "pixelfx.h"', ""]
    for n in fit:
        lines.append(f"extern const px_effect_t {found[n][0]};")
    lines += ["", "const px_effect_t *const px_effects[] = {"]
    for n in fit:
        sym, w, h, fn = found[n]
        lines.append(f"    &{sym}, // {n} ({w} x {h})")
    lines += ["    (const px_effect_t *)0, // ends the list", "};", "",
              "const int px_effect_count = sizeof px_effects / sizeof px_effects[0] - 1;", ""]
    with open(opts["--table"], "w") as f:
        f.write("\n".join(lines))
    cm = ["# The effect sources to build for the board: those that fit the canvas. Written by tools/make_table.py."]
    cm.append("set(PIXELFX_FX_SOURCES")
    for n in fit:
        cm.append(f"    ${{CMAKE_CURRENT_LIST_DIR}}/{found[n][3]}")
    cm.append(")")
    with open(opts["--list"], "w") as f:
        f.write("\n".join(cm) + "\n")
    print(f"table: {len(fit)} effects in, {len(left)} left out for the canvas limit {limit}")
    if left:
        print("left out:", ", ".join(left))


if __name__ == "__main__":
    main()
