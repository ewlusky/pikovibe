#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""PIKOVIBE for the FM-1: recordings of the engine by itself, for listening before anything is installed.

It reads the factory scenes from app/app.c (each scene's settings and the effects on its eleven keys), plays each
through the real engine on the bench (test/pvhost.c, as the tests do) and writes a WAV a scene, a tour of every effect
of the library over the plain break (with a list of what is heard when), the ghost from nothing to all in, and one
file with all the scenes.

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


def library():
    """[(name, kind, [setting names])] in SELECT's order, from pv_map.h"""
    src = open(os.path.join(FM1, "app", "pv_map.h")).read()
    fx = {}
    for m in re.finditer(r'X\((FX_\w+),\s*"([^"]*)",\s*"[^"]*",\s*"([^"]*)",\s*FAM_', src):
        fx[m[1]] = (m[2], m[3], {})
    for m in re.finditer(r'X\((FX_\w+),\s*(\d),\s*"([^"]*)",\s*PK_', src):
        fx[m[1]][2][int(m[2])] = m[3]
    return fx


def scenes():
    """[(name, script)]: app.c's PK_LAYOUT and PK_FACTORY as the bench's commands"""
    src = open(os.path.join(FM1, "app", "app.c")).read()
    lib = library()
    rows = re.findall(r"/\*\s*(\d+) (\w+)\s*\*/ PK_K\(([^)]*)\)", src)
    body = re.search(r"PK_FACTORY\[\] = \{(.*?)\n\};", src, re.S).group(1)
    out = []
    for n, name, keys in rows:
        keys = ["FX_" + k.strip() for k in keys.split(",")]
        script = "".join("fx %d %s\n" % (i + 1, lib[k][0]) for i, k in enumerate(keys))
        for sc, pid, v in re.findall(r"\{(\d+), (P_\w+(?:\(\d+, \d+\))?), (-?\d+)\}", body):
            if int(sc) != int(n) - 1:
                continue
            m = re.match(r"P_KEYP\((\d+), (\d+)\)", pid)
            if m:
                script += "kset %d %s %s\n" % (int(m[1]) + 1, lib[keys[int(m[1])]][2][int(m[2])], v)
            else:
                script += "set %s %s\n" % (pid[2:], v)
        out.append((name, script))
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
        script = sets + "seed %d\nstore\nreset\nplay\n" % (11 + i)
        script += "wait %db\nstop\nwait 3s\n" % (bars * 4)
        x = Run(script, block=128).x
        save(os.path.join(out, "scene-%02d-%s.wav" % (i + 1, name.lower())), x)
        print("scene %2d %-9s %5.1f s, %s" % (i + 1, name, len(x) / RATE, level(x)))
        tour += [x[:int(len(x) - RATE * 1.5)], gap]
    # every effect of the library on the first key over the plain Amen: held lightly for a bar, leant on for a bar,
    # a bar of the break between (ECHO, VERB and COMB ring into it)
    script = "set GHOST 0\nstore\nreset\nplay\nwait 4b\n"
    cues, t, beat = [], 4, 60.0 / 165.0
    for name, kind, _ in library().values():
        script += "fx 1 %s\npress 1 20\npad 1 down\nwait 4b\npress 1 115\nwait 4b\npad 1 up\nwait 4b\n" % name
        cues.append("%5.1f s  %-8s %s" % (t * beat, name, kind))
        t += 12
    script += "stop\nwait 3s\n"
    x = Run(script, block=128).x
    save(os.path.join(out, "effects-tour.wav"), x)
    with open(os.path.join(out, "effects-tour.txt"), "w") as f:
        f.write("effects-tour.wav: each effect a bar held lightly, a bar leant on, a bar of the plain break\n\n")
        f.write("\n".join(cues) + "\n")
    print("effects tour    %5.1f s, %s" % (len(x) / RATE, level(x)))
    # the ghost from nothing to all in over sixteen bars, then KEEP for four and RESET
    script = "set GHOST 0\nseed 21\nstore\nreset\nplay\n"
    for g in range(0, 101, 5)[1:]:
        script += "wait 3b\nset GHOST %d\n" % g
    script += "wait 8b\nkeep\nwait 16b\nkeep\nreset\nwait 8b\nstop\nwait 3s\n"
    x = Run(script, block=128).x
    save(os.path.join(out, "ghost-sweep-keep-reset.wav"), x)
    print("ghost sweep     %5.1f s, %s" % (len(x) / RATE, level(x)))
    save(os.path.join(out, "all-scenes.wav"), np.concatenate(tour))


if __name__ == "__main__":
    main()
