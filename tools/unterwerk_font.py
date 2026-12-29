#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Make firmware/gen/unterwerk_font.h: Terminus Bold at 24 and 32 px (assets/fonts/ter-u24b.bdf, ter-u32b.bdf, SIL OFL 1.1)
as gfx.c's fonts, so the FM-1's 1.54-inch screen can be read from playing distance.

    python3 tools/unterwerk_font.py

FONT_M  12 x 24, ASCII 32..126 (20 characters a line)
FONT_B  16 x 32, ASCII 32..95  (15 characters a line; small letters show as capitals)
"""
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def glyphs(path):
    out, code, rows = {}, None, None
    for line in path.read_text().splitlines():
        if line.startswith("ENCODING"):
            code = int(line.split()[1])
        elif line == "BITMAP":
            rows = []
        elif line == "ENDCHAR":
            out[code], rows = rows, None
        elif rows is not None:
            rows.append(line)
    return out


def font(name, bdf, w, h, first, last):
    g = glyphs(ROOT / "assets" / "fonts" / bdf)
    data = []
    for ch in range(first, last + 1):
        rows = g[ch]
        assert len(rows) == h, (name, ch)
        for r in rows:
            v = int(r, 16) >> (len(r) * 4 - w)
            bits = [15 if v >> (w - 1 - x) & 1 else 0 for x in range(w)]
            data += [bits[x] << 4 | bits[x + 1] for x in range(0, w, 2)]
    n, per = last - first + 1, w // 2 * h
    lines = "\n".join("    " + ",".join(str(b) for b in data[i:i + w // 2 * 8]) + "," for i in range(0, len(data), w // 2 * 8))
    off = ", ".join(str(i * per) for i in range(n))
    return f"""static const uint8_t {name}_DATA[{len(data)}] = {{
{lines}
}};
static const uint16_t {name}_OFF[{n}] = {{{off}}};
static const uint8_t {name}_W[{n}] = {{{", ".join([str(w)] * n)}}};
static const felucca_font_t {name} = {{{h}, 0, {first}, {last}, {name}_W, {name}_W, {name}_OFF, {name}_DATA}};
"""


out = ROOT / "firmware" / "gen" / "unterwerk_font.h"
out.write_text("/* made by tools/unterwerk_font.py from Terminus Bold (assets/fonts, SIL OFL 1.1): do not edit by hand */\n#pragma once\n#include <stdint.h>\n\n"
               + font("FONT_M", "ter-u24b.bdf", 12, 24, 32, 126) + "\n" + font("FONT_B", "ter-u32b.bdf", 16, 32, 32, 95))
print("->", out)
