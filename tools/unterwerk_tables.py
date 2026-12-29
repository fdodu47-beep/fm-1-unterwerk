#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Make firmware/src/unterwerk_tables.h: the constants the Unterwerk engine needs, computed here because the chip has no double.

    python3 tools/unterwerk_tables.py          (writes firmware/src/unterwerk_tables.h)

NOTE_INC[n]   phase step per frame of MIDI note n (0..143), f * 2^32 / 44100
CUT_G[n]      the ladder's one-pole gain at cutoff note n, g = t / (1 + t), t = tan(pi f / fs), Q16
DECAY1[k]     an exponential decay per frame for the DECAY knob k (0..127): 3 ms .. 6 s to -60 dB, Q32
DECAY8[k]     the same over 8 frames (the filter envelope runs every 8 frames)
ATTACK1[k]    a linear attack per frame, Q30 (1 << 30 = full): 3 ms .. 6 s
JI12[n]       just intonation of semitone n (0..11), 1/256 semitone off equal temperament
"""
import math
from pathlib import Path

FS = 44100.0
OUT = Path(__file__).resolve().parent.parent / "firmware" / "src" / "unterwerk_tables.h"


def freq(n):
    return 440.0 * 2 ** ((n - 69) / 12)


def decay_time(k):                     # seconds to -60 dB
    return 0.003 * 2000 ** (k / 127)


def rows(vals, per=8):
    out = []
    for i in range(0, len(vals), per):
        out.append("    " + ", ".join(vals[i:i + per]) + ",")
    return "\n".join(out)


def main():
    inc = [min(int(round(freq(n) * 2 ** 32 / FS)), 0xFFFFFFFF) for n in range(144)]
    g = []
    for n in range(144):
        f = min(freq(n), 20000.0)
        t = math.tan(math.pi * f / FS)
        g.append(int(round(t / (1 + t) * 65536)))
    d1, d8 = [], []
    for k in range(128):
        c = math.exp(math.log(0.001) / (decay_time(k) * FS))
        d1.append(min(int(c * 2 ** 32), 0xFFFFFFFF))
        d8.append(min(int(c ** 8 * 2 ** 32), 0xFFFFFFFF))
    atk = [max(1, int((1 << 30) / (decay_time(k) * FS))) for k in range(128)]
    ratios = [1, 16/15, 9/8, 6/5, 5/4, 4/3, 45/32, 3/2, 8/5, 5/3, 9/5, 15/8]
    ji = [int(round((1200 * math.log2(r) - 100 * n) * 2.56)) for n, r in enumerate(ratios)]
    text = f"""/* SPDX-License-Identifier: GPL-3.0-only */
/* Made by tools/unterwerk_tables.py: do not edit by hand. */
#pragma once
#include <stdint.h>

static const uint32_t NOTE_INC[144] = {{   /* f * 2^32 / 44100, MIDI note 0..143 */
{rows([f"{v}u" for v in inc], 6)}
}};

static const uint16_t CUT_G[144] = {{      /* tan(pi f/fs) / (1 + tan(pi f/fs)), Q16, f capped at 20 kHz */
{rows([str(v) for v in g], 12)}
}};

static const uint32_t DECAY1[128] = {{     /* per frame, Q32: 3 ms .. 6 s to -60 dB */
{rows([f"{v}u" for v in d1], 6)}
}};

static const uint32_t DECAY8[128] = {{     /* per 8 frames, Q32 */
{rows([f"{v}u" for v in d8], 6)}
}};

static const uint32_t ATTACK1[128] = {{    /* per frame, Q30: 3 ms .. 6 s from 0 to full */
{rows([f"{v}u" for v in atk], 6)}
}};

static const int16_t JI12[12] = {{ {", ".join(str(v) for v in ji)} }};   /* 1/256 semitone off 12-ET */
"""
    OUT.write_text(text)
    print("->", OUT)


if __name__ == "__main__":
    main()
