#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""PIKOVIBE for the FM-1: the engine's sound in the figures tools/emu_tap.js takes in the FM-1 emulator, so the bench,
the firmware in the emulator and another firmware can be laid side by side (DESIGN.md, "Beside CHOPPAH").

It plays the first scene's break through the engine on the bench (test/pvhost.c) with the ghost at 0, 25, 50 and 100,
sixteen bars each after two bars' run-in, and prints a line of figures each: the peak, the level and their difference
(dBFS), the side against the middle, the energy below 60 Hz, to 250, to 2 kHz, to 6 kHz and above, the middle of the
spectrum, the frequency 95 % of the energy lies under, drum hits a bar, and how alike the level's shape is to itself
one, two and four bars later (1: it repeats, 0: nothing comes back).

    compare.py [BPM] [SETTING VALUE ...]      170 by default; e.g. compare.py 170 DRIVE 0"""
import json
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), "test"))
from bench import RATE, Run  # noqa: E402


def db(v):
    return round(float(20 * np.log10(max(v, 1e-9))), 1)


def figures(x, sr, bpm):
    left, right = x[:, 0], x[:, 1]
    mid = 0.5 * (left + right)
    n = len(mid)
    peak = max(np.abs(left).max(), np.abs(right).max())
    level = np.sqrt((left * left + right * right).sum() / (2 * n))
    side = np.sqrt((0.25 * (left - right) ** 2).mean())
    # the spectrum of the middle, averaged
    size, hop = 4096, 2048
    win = 0.5 - 0.5 * np.cos(2 * np.pi * np.arange(size) / size)
    power = np.zeros(size // 2)
    for s in range(0, n - size + 1, hop):
        power += np.abs(np.fft.rfft(mid[s:s + size] * win)[:size // 2]) ** 2
    freq = np.arange(size // 2) * sr / size
    power[0] = 0
    total = power.sum()
    edges = [0, 60, 250, 2000, 6000, sr / 2]
    bands = [round(float(10 * np.log10(max(power[(freq >= edges[b]) & (freq < edges[b + 1])].sum() / total, 1e-12))), 1)
             for b in range(5)]
    # hits: where the spectrum rises
    size2, hop2 = 1024, 512
    win2 = 0.5 - 0.5 * np.cos(2 * np.pi * np.arange(size2) / size2)
    flux, prev = [], None
    for s in range(0, n - size2 + 1, hop2):
        mag = np.log(1 + 100 * np.abs(np.fft.rfft(mid[s:s + size2] * win2)[:size2 // 2]))
        flux.append(0.0 if prev is None else float(np.maximum(mag - prev, 0).sum()))
        prev = mag
    flux = np.array(flux)
    order = np.sort(flux)
    med, high = order[len(order) >> 1], order[int(len(order) * 0.98)]
    hits, last = 0, -99
    for i in range(3, len(flux) - 3):
        if flux[i] < flux[i - 3:i + 4].max():
            continue
        if flux[i] > 1.4 * flux[max(0, i - 10):i + 11].mean() and flux[i] > med + 0.12 * (high - med) and i - last >= 3:
            hits += 1
            last = i
    bar = 240 / bpm
    # the level's shape, 256 samples a point, against itself some bars later
    step = 256
    env = np.sqrt((mid[:n // step * step].reshape(-1, step) ** 2).mean(axis=1))
    env = env - env.mean()
    alike = []
    for bars in (1, 2, 4):
        lag0 = bars * bar * sr / step
        best = -1.0
        for lag in range(int(lag0 * 0.99), int(np.ceil(lag0 * 1.01)) + 1):
            a, b = env[:-lag], env[lag:]
            best = max(best, float((a * b).sum() / np.sqrt((a * a).sum() * (b * b).sum())))
        alike.append(round(best, 2))
    return {"peak_db": db(peak), "level_db": db(level), "crest_db": round(db(peak) - db(level), 1),
            "side_vs_mid_db": round(db(side) - db(np.sqrt((mid * mid).mean())), 1), "bands_db": bands,
            "centroid_hz": int(round(float((freq * power).sum() / total))),
            "rolloff95_hz": int(round(float(freq[np.searchsorted(np.cumsum(power), 0.95 * total)]))),
            "hits_per_bar": round(hits / (n / sr) * bar, 1), "alike_after_1_2_4_bars": alike}


def main():
    bpm = int(sys.argv[1]) if len(sys.argv) > 1 else 170
    more = "".join("set %s %s\n" % (sys.argv[i], sys.argv[i + 1]) for i in range(2, len(sys.argv) - 1, 2))
    bar = 240 / bpm
    for ghost in (0, 25, 50, 100):
        script = "set TEMPO %d\n%sset GHOST %d\nseed 11\nstore\nreset\nplay\nwait 80b\nstop\n" % (bpm, more, ghost)
        x = Run(script, block=128).x
        a = int(2 * bar * RATE)
        print("ghost %3d  %s" % (ghost, json.dumps(figures(x[a:a + int(16 * bar * RATE)], RATE, bpm))))


if __name__ == "__main__":
    main()
