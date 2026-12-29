#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The USB audio ring under load: usb.c's own ring code (render start, tap, packet) on a simulated clock. Renders take a
share of the 5.8 ms, in platform.c's RENDER_FRAMES pieces, and start up to 0.3 ms late; the host takes a packet every ms.
No underrun and no overrun at up to 85 % load, 44.1 and 48 kHz. With pieces of a whole half buffer (what platform.c did
before) the same check must fail: that is the crackle this guards against."""
import re
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "build" / "host"
usb = (ROOT / "firmware/src/usb.c").read_text()
plat = (ROOT / "firmware/src/platform.c").read_text()


def between(a, b):
    i = usb.index(a)
    return usb[i:usb.index(b, i)]


half = int(re.search(r"#define HALF_FRAMES (\d+)u", plat).group(1))
piece = int(re.search(r"#define RENDER_FRAMES (\d+)u", plat).group(1))
assert re.search(r"app_audio\(o, RENDER_FRAMES\);.*?uac_tap\(o, RENDER_FRAMES\)", plat, re.S), "each piece goes to the ring at once"
state = between("#define UA_N 512u", "} uac;") + "} uac;\n#include \"uac_fir.h\"\n" + \
    between("#define RS_H 16u", "} rs;") + "} rs;\n"
code = between("static __attribute__((noinline)) void uac_render_start", "/* TIMER5, 2 kHz, also nested")
C = f"""
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#define FELUCCA_UAC 1
#define FELUCCA_UAC_48K 1
#define HALF_FRAMES {half}u
#define RING_PUBLISH() __asm__ volatile("" ::: "memory")
static struct {{ uint8_t config; }} usb = {{1}};
{state}
{code}
int main(int argc, char **argv)
{{
    uint32_t piece = (uint32_t)atoi(argv[1]), load, r48, bad = 0;
    static int32_t snd[2u * HALF_FRAMES];
    (void)argc;
    for (r48 = 0; r48 < 2u; r48++)
        for (load = 10; load <= 85u; load += 15u) {{
            double half = HALF_FRAMES / 44117.6 * 1e6, t0 = 0, late = 0, next = 0;   /* us */
            uint32_t us, done = 0, on = 0, u0 = 0, o0 = 0;
            uac.alt = 1; uac.flowing = 1; uac.go = 0; uac.r48 = (uint8_t)r48; uac.ring48 = (uint8_t)!r48;
            for (us = 0; us < 30000000u; us += 50u) {{
                while (us >= next) {{
                    if (!on) {{ uac_render_start(); on = 1; }}
                    else {{ uac_tap(snd, piece); done += piece; }}
                    if (done == HALF_FRAMES) {{ done = 0; on = 0; t0 += half; late = rand() % 300; next = t0 + late; }}
                    else next = t0 + late + half * load / 100 * (done + piece) / HALF_FRAMES;
                }}
                if (us == 1000000u) {{ u0 = uac.underruns; o0 = uac.overruns; }}
                if (us % 1000u == 0u) {{ uint32_t d[UA_MAXF]; uac_packet(d); }}
            }}
            printf("  %s kHz, load %2u %%: %u underruns, %u overruns in 29 s\\n", r48 ? "48  " : "44.1", load, uac.underruns - u0, uac.overruns - o0);
            bad += uac.underruns - u0 + uac.overruns - o0;
        }}
    return bad != 0;
}}
"""
OUT.mkdir(parents=True, exist_ok=True)
(OUT / "uac_ring_test.c").write_text(C)
subprocess.run(["cc", "-O2", "-w", f"-I{ROOT}/firmware/src", "-o", OUT / "uac_ring_test", OUT / "uac_ring_test.c"], check=True)
print(f"pieces of {piece} frames:")
r = subprocess.run([OUT / "uac_ring_test", str(piece)], capture_output=True, text=True)
print(r.stdout, end="")
whole = subprocess.run([OUT / "uac_ring_test", str(half)], capture_output=True, text=True)
print(f"pieces of {half} (as before, must fail):")
print(whole.stdout, end="")
if r.returncode:
    raise SystemExit("FAIL: the ring ran dry or over")
if not whole.returncode:
    raise SystemExit("FAIL: the check does not see the old fault")
print("ok")
