#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Record the demo sounds: the firmware itself on this computer (tests/host.c), a factory kit each, knobs turned by MIDI CC.

    python3 tools/demos.py            -> docs/demos/*.mp3 (needs cc and ffmpeg)
"""
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT, TMP = ROOT / "docs" / "demos", ROOT / "build" / "demos"
CUTOFF, RESO, VCA_DEC = 74, 71, 90

# file, kit, tempo, seconds, [(from s, to s, CC, from, to)], [(at s, until s, transpose in semitones)]
DEMOS = [
    ("01-undertones", 1, 100, 20, [(4, 11, CUTOFF, 70, 100), (11, 17, CUTOFF, 100, 62)], [(10, 14.8, -4), (15, 19, -2)]),
    ("02-acid-under", 10, 126, 20, [(2, 10, CUTOFF, 30, 66), (10, 18, CUTOFF, 66, 34), (5, 12, RESO, 90, 112)], []),
    ("03-five-four", 18, 112, 20, [(5, 12, CUTOFF, 56, 90), (12, 18, CUTOFF, 90, 60)], []),
    ("04-gamelan", 22, 92, 20, [(6, 12, VCA_DEC, 78, 98)], [(10, 14, 5)]),
    ("05-dub-chord", 32, 118, 20, [(3, 11, CUTOFF, 40, 78), (11, 18, CUTOFF, 78, 44), (4, 10, VCA_DEC, 80, 102)], []),
    ("06-string-bed", 29, 90, 24, [(4, 14, CUTOFF, 52, 74), (15, 22, CUTOFF, 74, 54)], []),
    ("07-sub-choir", 34, 90, 24, [(3, 13, CUTOFF, 52, 88), (14, 22, CUTOFF, 88, 50)], [(12, 18, -5)]),
    ("08-harp", 41, 96, 20, [(4, 12, CUTOFF, 54, 76)], [(5, 9.8, -3), (10, 14.8, -7), (15, 17.5, -5)]),
    ("09-self-builder", 57, 108, 20, [(5, 13, CUTOFF, 56, 92), (13, 18, CUTOFF, 92, 60)], []),
    ("10-chaos-theory", 64, 120, 20, [(3, 12, CUTOFF, 46, 84), (10, 17, RESO, 70, 100)], []),
]
T0 = 1000                                       # ms: the kit is chosen, the clock starts


def script(kit, tempo, secs, ccs, notes):
    ev = [(10 + i, "enc 6 1") for i in range(kit - 1)] + [(100, "btn 7")]
    ev += [(110 + i, f"enc 4 {1 if tempo > 100 else -1}") for i in range(abs(tempo - 100))]
    ev += [(T0, "btn 12"), (T0 + secs * 1000 - 1500, "btn 12")]
    for a, b, cc, v0, v1 in ccs:
        n = abs(v1 - v0)
        ev += [(T0 + int((a + (b - a) * i / n) * 1000), f"midi 0xB0 {cc} {v0 + (i if v1 > v0 else -i)}") for i in range(n + 1)]
    for a, b, tr in notes:
        ev += [(T0 + int(a * 1000), f"midi 0x90 {60 + tr} 100"), (T0 + int(b * 1000), f"midi 0x80 {60 + tr} 0")]
    ev.sort(key=lambda e: e[0])
    return "\n".join(f"{t} {what}" for t, what in ev) + f"\n{T0 + secs * 1000} end\n"


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    TMP.mkdir(parents=True, exist_ok=True)
    host = TMP / "unterwerk"
    subprocess.run(["cc", "-O2", "-w", "-DDINGHY_HOST", "-Ifirmware/hal", "-Ifirmware/src", "-Ifirmware/gen", "-o", host,
                    "firmware/src/unterwerk.c"], cwd=ROOT, check=True)
    for name, kit, tempo, secs, ccs, notes in DEMOS:
        (TMP / f"{name}.txt").write_text(script(kit, tempo, secs, ccs, notes))
        subprocess.run([host, TMP / name, TMP / f"{name}.txt"], check=True, stdout=subprocess.DEVNULL)
        start = T0 / 1000 - 0.02
        cut = ["-ss", str(start), "-i", str(TMP / f"{name}.wav")]
        fade = f"afade=t=in:d=0.01,afade=t=out:st={secs - 1.5}:d=1.5"
        r = subprocess.run(["ffmpeg", "-hide_banner", *cut, "-af", "volumedetect", "-f", "null", "-"], capture_output=True, text=True, check=True)
        peak = float(r.stderr.split("max_volume: ")[1].split(" dB")[0])
        subprocess.run(["ffmpeg", "-y", "-loglevel", "error", *cut, "-af", f"pan=mono|c0=c0,volume={-1.5 - peak}dB,{fade}", "-b:a", "128k",
                        "-metadata", f"title=Unterwerk, {name[3:].replace('-', ' ')} (Kit {kit})", str(OUT / f"{name}.mp3")], check=True)
        print("->", OUT / f"{name}.mp3", f"peak {peak} dB")


main()
