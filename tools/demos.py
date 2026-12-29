#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Record the demo sounds: the firmware itself on this computer (tests/host.c), a factory kit each, knobs turned by MIDI CC.
Stereo, with the firmware's own effects; only the level is set.

    python3 tools/demos.py            -> docs/demos/*.mp3 (needs cc and ffmpeg)
"""
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT, TMP = ROOT / "docs" / "demos", ROOT / "build" / "demos"
CUTOFF, RESO, VCA_DEC = 74, 71, 90
FB, DMIX, CMIX, RMIX, DRIVE = 76, 94, 93, 91, 92
T16, T8T, T16D, T8, T8D, T4 = 2, 3, 4, 5, 6, 7     # the delay's TIME
LOUD = -15                                      # LUFS, or as near as a peak of -1 dBFS allows


def drive(db):
    return [(DRIVE, db * 4)]


def chorus(mix, rate=40, depth=64):
    return [(79, rate), (95, depth), (CMIX, mix)]


def delay(time, mix, fb=56, tone=70, ping=1):
    return [(75, time * 16 + 8), (FB, fb), (77, tone), (78, ping * 127), (DMIX, mix)]


def reverb(mix, size=70, damp=51):
    return [(12, size), (13, damp), (RMIX, mix)]


# file, kit, tempo, seconds, effects, [(from s, to s, CC, from, to)], [(at s, until s, transpose in semitones)]
DEMOS = [
    ("01-undertones", 1, 100, 22, delay(T8D, 0, 60) + reverb(0, 88),
     [(4, 11, CUTOFF, 70, 100), (11, 17, CUTOFF, 100, 62), (5, 7, DMIX, 0, 56), (9, 11, RMIX, 0, 70)], [(10, 14.8, -4), (15, 19, -2)]),
    ("02-acid-under", 10, 126, 22, drive(10) + delay(T16D, 50, 62, 74) + reverb(40, 70),
     [(2, 10, CUTOFF, 30, 66), (10, 18, CUTOFF, 66, 34), (5, 12, RESO, 90, 112)], []),
    ("03-five-four", 18, 112, 22, chorus(70) + delay(T8, 48, 56) + reverb(52, 76), [(5, 12, CUTOFF, 56, 90), (12, 18, CUTOFF, 90, 60)], []),
    ("04-gamelan", 22, 92, 22, delay(T8T, 44, 56, 80) + reverb(56, 96, 35), [(6, 12, VCA_DEC, 78, 98)], [(10, 14, 5)]),
    ("05-dub-chord", 32, 118, 24, chorus(60) + delay(T8D, 66, 76, 52) + reverb(60, 90, 60),
     [(3, 11, CUTOFF, 40, 78), (11, 18, CUTOFF, 78, 44), (4, 10, VCA_DEC, 80, 102), (12, 16, FB, 76, 92)], []),
    ("06-string-bed", 29, 90, 26, chorus(110, 45, 72) + reverb(70, 104, 40), [(4, 14, CUTOFF, 52, 74), (15, 22, CUTOFF, 74, 54)], []),
    ("07-sub-choir", 34, 90, 26, chorus(90, 30, 84) + reverb(84, 110, 45), [(3, 13, CUTOFF, 52, 88), (14, 22, CUTOFF, 88, 50)], [(12, 18, -5)]),
    ("08-harp", 41, 96, 22, delay(T16D, 60, 62, 76) + reverb(64, 88, 40), [(4, 12, CUTOFF, 54, 76)], [(5, 9.8, -3), (10, 14.8, -7), (15, 17.5, -5)]),
    ("09-self-builder", 57, 108, 22, delay(T16D, 54, 60) + reverb(60, 80), [(5, 13, CUTOFF, 56, 92), (13, 18, CUTOFF, 92, 60)], []),
    ("10-chaos-theory", 64, 120, 22, drive(12) + delay(T8D, 54, 66) + reverb(64, 100),
     [(3, 12, CUTOFF, 46, 84), (10, 17, RESO, 70, 100)], []),
    # one kit, one effect after the other, then all four
    ("11-effects-tour", 28, 120, 30, delay(T8, 0, 66) + reverb(0, 96, 40) + chorus(0, 45, 80),
     [(4, 4.1, DRIVE, 0, 64), (8, 8.1, DRIVE, 64, 0), (8, 8.1, CMIX, 0, 110), (12, 12.1, CMIX, 110, 0), (12, 12.1, DMIX, 0, 64),
      (16, 16.1, DMIX, 64, 0), (16, 16.1, RMIX, 0, 80), (20, 20.1, DRIVE, 0, 36), (20, 20.1, CMIX, 0, 80), (20, 20.1, DMIX, 0, 54), (20, 20.1, RMIX, 80, 62)], []),
]
T0 = 1000                                       # ms: the kit is chosen, the clock starts


def script(kit, tempo, secs, fx, ccs, notes):
    ev = [(10 + i, "enc 6 1") for i in range(kit - 1)] + [(100, "btn 7")]
    ev += [(110 + i, f"enc 4 {1 if tempo > 100 else -1}") for i in range(abs(tempo - 100))]
    ev += [(T0, "btn 12"), (T0 + secs * 1000 - 3500, "btn 12")]
    ev += [(T0 - 300, f"midi 0xB0 {cc} {v}") for cc, v in fx]
    for a, b, cc, v0, v1 in ccs:
        n = abs(v1 - v0)
        ev += [(T0 + int((a + (b - a) * i / n) * 1000), f"midi 0xB0 {cc} {v0 + (i if v1 > v0 else -i)}") for i in range(n + 1)]
    for a, b, tr in notes:
        ev += [(T0 + int(a * 1000), f"midi 0x90 {60 + tr} 100"), (T0 + int(b * 1000), f"midi 0x80 {60 + tr} 0")]
    ev.sort(key=lambda e: e[0])
    return "\n".join(f"{t} {what}" for t, what in ev) + f"\n{T0 + secs * 1000} end\n"


def levels(cut):
    """the loudness (LUFS) and the peak (dBFS) of an ffmpeg input"""
    r = subprocess.run(["ffmpeg", "-hide_banner", *cut, "-af", "volumedetect,ebur128", "-f", "null", "-"], capture_output=True, text=True, check=True)
    return float(r.stderr.rsplit("I:", 1)[1].split("LUFS")[0]), float(r.stderr.split("max_volume: ")[1].split(" dB")[0])


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    TMP.mkdir(parents=True, exist_ok=True)
    host = TMP / "unterwerk"
    subprocess.run(["cc", "-O2", "-w", "-DDINGHY_HOST", "-Ifirmware/hal", "-Ifirmware/src", "-Ifirmware/gen", "-o", host,
                    "firmware/src/unterwerk.c"], cwd=ROOT, check=True)
    for name, kit, tempo, secs, fx, ccs, notes in DEMOS:
        (TMP / f"{name}.txt").write_text(script(kit, tempo, secs, fx, ccs, notes))
        subprocess.run([host, TMP / name, TMP / f"{name}.txt"], check=True, stdout=subprocess.DEVNULL)
        start = T0 / 1000 - 0.02
        cut = ["-ss", str(start), "-i", str(TMP / f"{name}.wav")]
        lufs, peak = levels(cut)
        gain = min(-1 - peak, LOUD - lufs)
        subprocess.run(["ffmpeg", "-y", "-loglevel", "error", *cut, "-af", f"volume={gain}dB,afade=t=in:d=0.01,afade=t=out:st={secs - 2.5}:d=2.5",
                        "-b:a", "192k", "-metadata", f"title=Unterwerk, {name[3:].replace('-', ' ')} (Kit {kit})", str(OUT / f"{name}.mp3")], check=True)
        print("->", OUT / f"{name}.mp3", f"{lufs} LUFS, peak {peak} dB, {gain:+.1f} dB")


main()
