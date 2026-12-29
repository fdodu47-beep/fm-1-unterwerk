#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Make firmware/gen/unterwerk_splash.h, the logo the screen shows at power-on, from assets/logo/unterwerk-start.png (240 x 240 on black).

    python3 tools/unterwerk_splash.py        (needs Pillow)

Run-length coded, one byte a run, row by row: the colour (high 4 bits: 0 black, 1..7 the accent, 8..15 white, both faded onto
black) and the length - 1 (low 4 bits). Only the box around the picture is kept.
"""
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
ACC = (70, 190, 255)                       # C_ACC in unterwerk.c

im = Image.open(ROOT / "assets" / "logo" / "unterwerk-start.png").convert("RGB")
assert im.size == (240, 240)
x0, y0, x1, y1 = im.getbbox()
pal = [(0, 0, 0)] + [tuple(c * a // 7 for c in ACC) for a in range(1, 8)] + [(255 * a // 8,) * 3 for a in range(1, 9)]
near = {}
runs = []
for y in range(y0, y1):
    for x in range(x0, x1):
        c = im.getpixel((x, y))
        if c not in near:
            near[c] = min(range(16), key=lambda i: sum((a - b) ** 2 for a, b in zip(pal[i], c)))
        if runs and runs[-1][0] == near[c] and runs[-1][1] < 16:
            runs[-1][1] += 1
        else:
            runs.append([near[c], 1])
data = [c << 4 | n - 1 for c, n in runs]
rgb = lambda c: f"RGB({c[0]}, {c[1]}, {c[2]})"
out = ROOT / "firmware" / "gen" / "unterwerk_splash.h"
out.write_text("/* made by tools/unterwerk_splash.py from assets/logo/unterwerk-start.png: do not edit by hand */\n#pragma once\n#include <stdint.h>\n\n"
               f"#define SPLASH_X {x0}\n#define SPLASH_Y {y0}\n#define SPLASH_W {x1 - x0}\n#define SPLASH_H {y1 - y0}\n"
               "static const uint16_t SPLASH_PAL[16] = {\n    " + ",\n    ".join(", ".join(map(rgb, pal[i:i + 4])) for i in range(0, 16, 4)) + "};\n"
               f"static const uint8_t SPLASH[{len(data)}] = {{\n"
               + "\n".join("    " + " ".join(f"{b}," for b in data[i:i + 28]) for i in range(0, len(data), 28)) + "\n};\n")
print(f"{out.relative_to(ROOT)}: {x1 - x0} x {y1 - y0} at {x0}, {y0}, {len(data)} B")
