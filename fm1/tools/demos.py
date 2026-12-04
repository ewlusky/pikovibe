#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""PIKOVIBE for the FM-1: recordings of the engine by itself, for listening before anything is installed.

It reads the factory scenes from app/app.c, plays each through the real engine on the bench (test/pvhost.c, as the
tests do) and writes a WAV a scene, a tour of every pad over the plain break, and one file with all of it.

    demos.py OUTDIR [BARS]      BARS of each scene (default 8)"""
import os
import re
import sys
import wave

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
FM1 = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(FM1, "test"))
from bench import RATE, Run  # noqa: E402

PADS = ["ROLL", "DIVE", "STOP", "SCRATCH", "STRETCH", "FILTER", "CRUSH", "COMB", "ECHO", "VERB", "REVERSE"]


def scenes():
    """[(name, {setting: value})] from app.c's PK_FACTORY and the comments that name its scenes"""
    src = open(os.path.join(FM1, "app", "app.c")).read()
    body = re.search(r"PK_FACTORY\[\] = \{(.*?)\n\};", src, re.S).group(1)
    names = {int(n): t.strip() for n, t in re.findall(r"/\* (\d+) ([A-Z]+)", body)}
    out = [(names.get(i + 1, "SCENE %d" % (i + 1)), {}) for i in range(16)]
    for sc, pid, v in re.findall(r"\{(\d+), P_(\w+), (-?\d+)\}", body):
        out[int(sc)][1][pid] = int(v)
    return out


def save(path, x):
    with wave.open(path, "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(44100)
        w.writeframes((np.clip(x, -1.0, 1.0) * 32767.0).astype("<i2").tobytes())


def level(x):
    return "peak %.1f dB, level %.1f dB" % (20 * np.log10(max(np.abs(x).max(), 1e-9)),
                                           20 * np.log10(max(np.sqrt((x * x).mean()), 1e-9)))


def main():
    out = sys.argv[1]
    bars = int(sys.argv[2]) if len(sys.argv) > 2 else 8
    os.makedirs(out, exist_ok=True)
    gap = np.zeros((int(RATE * 0.6), 2))
    tour = []
    for i, (name, sets) in enumerate(scenes()):
        script = "".join("set %s %d\n" % kv for kv in sets.items()) + "seed %d\nstore\nreset\nplay\n" % (11 + i)
        script += "wait %db\nstop\nwait 3s\n" % (bars * 4)
        x = Run(script, block=128).x
        save(os.path.join(out, "scene-%02d-%s.wav" % (i + 1, name.lower())), x)
        print("scene %2d %-9s %5.1f s, %s" % (i + 1, name, len(x) / RATE, level(x)))
        tour += [x[:int(len(x) - RATE * 1.5)], gap]
    # every pad for a bar over the plain Amen, then leant on for a bar, a bar of the break between
    script = "set GHOST 0\nstore\nreset\nplay\nwait 8b\n"
    for p in PADS:
        script += "press %s 20\npad %s down\nwait 4b\npress %s 115\nwait 4b\npad %s up\nwait 4b\n" % (p, p, p, p)
    script += "stop\nwait 3s\n"
    x = Run(script, block=128).x
    save(os.path.join(out, "pads-tour.wav"), x)
    print("pads tour       %5.1f s, %s" % (len(x) / RATE, level(x)))
    # the ghost from nothing to all in over sixteen bars, then LOCK for four and RESET
    script = "set GHOST 0\nseed 21\nstore\nreset\nplay\n"
    for g in range(0, 101, 5)[1:]:
        script += "wait 3b\nset GHOST %d\n" % g
    script += "wait 8b\nlock\nwait 16b\nlock\nreset\nwait 8b\nstop\nwait 3s\n"
    x = Run(script, block=128).x
    save(os.path.join(out, "ghost-sweep-lock-reset.wav"), x)
    print("ghost sweep     %5.1f s, %s" % (len(x) / RATE, level(x)))
    save(os.path.join(out, "all-scenes.wav"), np.concatenate(tour))


if __name__ == "__main__":
    main()
