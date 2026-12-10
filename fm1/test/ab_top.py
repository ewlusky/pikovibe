"""PIKOVIBE for the FM-1 - an A/B of the rebuilt top: each kit's A and B grooves through the real engine on the bench,
once with the bank as it is (B: the top rebuilt over each section's cut) and once with the top's codes taken out of it
(A: as 4.1 plays). Writes OUTDIR/kitN-NAME-{A,B}.wav and prints the level of each band over the cut.
SPDX-License-Identifier: MIT - Copyright (c) 2026 Evan (ewlusky).

    ab_top.py OUTDIR"""
import os
import struct
import sys
import wave

import numpy as np

from bench import BANK, RATE, Run, load_bank


def no_top(blob):
    """the bank with every section's top taken out: flags bits 1-2 and top[8] zero"""
    z = bytearray(blob)
    nb = struct.unpack_from("<H", z, 4)[0]
    for i in range(nb):
        off = 16 + 256 * i
        z[off + 31] &= 1
        z[off + 248:off + 256] = bytes(8)
    return bytes(z)


def bands(x):
    m = x.mean(axis=1)
    sp = np.abs(np.fft.rfft(m)) ** 2
    f = np.fft.rfftfreq(len(m), 1.0 / RATE)
    tot = sp.sum()
    return [10 * np.log10(sp[(f >= a) & (f < b)].sum() / tot + 1e-20) for a, b in
            ((2000, 5000), (5000, 7500), (7500, 10000), (10000, 12500), (12500, 16000))]


def main():
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    blob = open(BANK, "rb").read()
    banks = {"A": no_top(blob), "B": blob}
    brs, kits = load_bank()
    print("kit       ab   2-5k  5-7.5k 7.5-10k 10-12.5k 12.5-16k (dB of the whole)")
    for k in kits:
        bpm = round(brs[k.sec[0]].bpm10 / 10)
        script = (f"set GHOST 0\nset DRIVE 0\nset AGE 0\nset KIT {k.index}\nset SECT 0\nset TEMPO {bpm}\nstore\nreset\n"
                  f"play\nwait 8b\nset SECT 1\nwait 8b\n")
        for ab, bank in banks.items():
            r = Run(script, bank=bank)
            x = r.x
            name = f"kit{k.index + 1}-{k.name.lower()}-{ab}.wav"
            with wave.open(os.path.join(out, name), "wb") as w:
                w.setnchannels(2)
                w.setsampwidth(2)
                w.setframerate(int(round(RATE)))
                w.writeframes(np.clip(np.round(x * 32767), -32768, 32767).astype("<i2").tobytes())
            print(f"{k.name:9s} {ab}  " + " ".join(f"{v:7.1f}" for v in bands(x)))


if __name__ == "__main__":
    main()
