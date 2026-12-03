#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# PIKOVIBE FM-1 edition - Copyright (C) 2026 Evan (ewlusky)
"""Makes pk_data.h: everything the FM-1 edition keeps in flash as numbers.

  gen_data.py OUT.h [--rate HZ]

- The four breaks of PIKOVIBE (pikovibe/pv_breaks.c: sines and noise, no sample from anywhere), made here the same way
  at 33 kHz, then brought to RATE and kept as one byte a frame (mu-law, the G.711 curve: quiet tails stay clean, and
  the engine can still take the top eight bits for the Pikocore's own grit). Unlike the Vibe's, a break here is a
  true loop: what rings on past its end comes round to its start, as on a record that kept turning.
- Their pictures for the screen (224 columns each).
- The 46 low-pass filters of the Pikocore (two-pole, resonant), for the engine's own step rate.
- The corner frequencies of the two filter sweeps, as the state-variable filter wants them.

Needs Python 3 and numpy. The same input gives the same file, byte for byte.
"""
import math
import sys

import numpy as np

SR = 33000.0                 # the Vibe's own rate: the breaks are made at it
COLS = 224                   # 16 slices x 14 pixels


# ---- the random numbers of pv_breaks.c (xorshift32), so the hits fall as they do in the Vibe
class Rnd:
    def __init__(self, seed):
        self.s = seed & 0xFFFFFFFF

    def u32(self):
        s = self.s
        s ^= (s << 13) & 0xFFFFFFFF
        s ^= s >> 17
        s ^= (s << 5) & 0xFFFFFFFF
        self.s = s
        return s

    def f(self):             # -1 .. 1
        s = self.u32()
        return (s - 4294967296 if s >= 2147483648 else s) / 2147483648.0


def noise(seed, n):
    """n values of vd_noise (xorshift32 from seed), -1 .. 1"""
    out = np.empty(n)
    s = seed & 0xFFFFFFFF
    if not s:
        s = 0x9E3779B9
    for i in range(n):
        s ^= (s << 13) & 0xFFFFFFFF
        s ^= s >> 17
        s ^= (s << 5) & 0xFFFFFFFF
        out[i] = (s - 4294967296 if s >= 2147483648 else s) / 2147483648.0
    return out


def tanh_r(x):               # vd_tanh: the SDK's rational soft clip
    x = np.clip(x, -3.0, 3.0)
    x2 = x * x
    return x * (27.0 + x2) / (27.0 + 9.0 * x2)


def svf(x, fc, q, which):
    """vd_svf (TPT): which = 'bp' or 'hp'"""
    g = math.tan(math.pi * min(max(fc, 10.0), SR * 0.45) / SR)
    k = 1.0 / max(q, 0.3)
    a1 = 1.0 / (1.0 + g * (g + k))
    a2 = g * a1
    a3 = g * a2
    ic1 = ic2 = 0.0
    out = np.empty(len(x))
    bp = which == 'bp'
    for i, v in enumerate(x.tolist()):
        v3 = v - ic2
        v1 = a1 * ic1 + a2 * v3
        v2 = ic2 + a2 * ic1 + a3 * v3
        ic1 = 2.0 * v1 - ic1
        ic2 = 2.0 * v2 - ic2
        out[i] = v1 if bp else v - k * v1 - v2
    return out


KICK, SNARE, HAT, OPEN, RIM = range(5)
LEN_S = {KICK: 0.45, SNARE: 0.32, HAT: 0.09, OPEN: 0.42, RIM: 0.08}
PART = (205.3, 304.4, 369.6, 522.7, 540.0, 800.0)


def hit(kind, at, tune):
    n = int(LEN_S[kind] * SR)
    t = np.arange(n) / SR
    seed = ((at * 2654435761) & 0xFFFFFFFF) | 1
    if kind == KICK:
        fq = (48.0 + 125.0 * np.exp2(-t * 38.0)) * tune
        ph = np.cumsum(fq / SR)
        nz = np.zeros(n)
        m = min(n, 2400)                         # (the click is gone after 70 ms)
        nz[:m] = noise(seed, m)
        s = np.sin(2 * np.pi * ph) * np.exp2(-t * 11.0) * 1.5 + nz * np.exp2(-t * 500.0) * 0.3
        return tanh_r(s * 1.3)
    if kind == SNARE:
        ph = 2 * np.pi * np.arange(1, n + 1) / SR * tune
        body = (np.sin(ph * 182.0) * 0.6 + np.sin(ph * 331.0) * 0.35) * np.exp2(-t * 32.0)
        nz = noise(seed, 2 * n)                   # (two a frame: one for each filter)
        nn = svf(nz[0::2], 2400.0, 0.9, 'bp') * 2.2 + svf(nz[1::2], 7200.0, 0.7, 'hp') * 0.5
        return body + nn * np.exp2(-t * 22.0) * 0.8
    if kind in (HAT, OPEN):
        m = np.zeros(n)
        for p in PART:                            # six square partials: the metal cluster
            m += np.where(np.mod(t * p * 3.17 * tune, 1.0) < 0.5, 1.0, -1.0)
        x = m * 0.12 + noise(seed, n) * 0.6
        return svf(x, 7200.0, 0.7, 'hp') * np.exp2(-t * (80.0 if kind == HAT else 9.0)) * 0.45
    ph = 2 * np.pi * np.arange(1, n + 1) / SR * 1700.0
    return (np.sin(ph) * 0.5 + svf(noise(seed, n), 2400.0, 0.9, 'bp')) * np.exp2(-t * 90.0)


# name, bpm, swing, kick, snare, hat, open, rim, room, drive: 2 bars of sixteenths (X accent, x normal, g ghost)
BREAKS = (
    ("HOTWIRE", 165, 0.08,
     "X.X.......X.....X.X.......xX....",
     "....X..g.g..X..g....X..g.g..X.gx",
     "x.x.x.x.x.x.x.x.x.x.x.x.x.x.x...",
     "..............................X.",
     "................................", 0.14, 1.3),
    ("SLOWJAM", 92, 0.18,
     "X......X..X.....X......X.XX.....",
     "....X.......X..g....X.......X..g",
     "XxgxXxgxXxgxXxgxXxgxXxgxXxgxXxgx",
     "..........................X.....",
     "..g.......g.......g.......g.....", 0.18, 1.1),
    ("STEPPER", 172, 0.0,
     "X.........X.......X.....X.......",
     "....X.......X..g....X.......X...",
     "..x...x...x...x...x...x...x...xx",
     "......X...............X.........",
     "...g.......g.......g......g.....", 0.12, 1.5),
    ("SHUFFLE", 128, 0.30,
     "X.....X...X.....X.....X.X.X.....",
     "....X..g...gX.......X..g.g..X...",
     "x.xgx.xgx.xgx.xgx.xgx.xgx.xgx.xg",
     "...............X................",
     "................................", 0.16, 1.2),
)
VEL = {'X': 1.0, 'x': 0.7, 'g': 0.28, '.': 0.0}


def make_break(b, rnd):
    name, bpm, swing, *lanes, room, drive = b
    six = 60.0 / bpm / 4.0
    total = int(six * 32.0 * SR)
    tmp = np.zeros(total)
    for st in range(32):
        tt = st * six + (swing * six if st & 1 else 0.0)
        for k in range(5):
            v = VEL[lanes[k][st]]
            if v <= 0:
                continue
            if k == HAT and lanes[OPEN][st] != '.':
                continue                          # an open hat chokes the closed one
            hum = rnd.f() * 0.004                 # up to 4 ms late: played, not programmed
            at = int((tt + (hum if hum > 0 else 0.0)) * SR)
            vel = v * (0.9 + 0.1 * rnd.f())
            tune = 1.0 + rnd.f() * 0.015          # no two hits the same
            h = hit(k, at, tune) * vel
            idx = (at + np.arange(len(h))) % total   # past the end: round to the start (a loop, not a one-shot)
            np.add.at(tmp, idx, h)
    # a small room (three combs, an all-pass) and a tape-ish drive. Twice round, the second time kept: the room's
    # tail of the end lies under the start
    pre = np.max(np.abs(tmp))
    x = tmp * (1.0 / pre if pre > 0 else 1.0)
    c1 = [0.0] * 2003
    c2 = [0.0] * 2593
    c3 = [0.0] * 3121
    ap = [0.0] * 557
    i1 = i2 = i3 = ia = 0
    lpz = hpz = 0.0
    tn = float(tanh_r(np.array([drive]))[0])
    out = np.empty(total)
    xs = x.tolist()
    for rnd_pass in range(2):
        nz = [rnd.f() for _ in range(total)] if rnd_pass else None
        for i in range(total):
            xv = xs[i]
            y1 = c1[i1]
            y2 = c2[i2]
            y3 = c3[i3]
            c1[i1] = xv + y1 * 0.62
            c2[i2] = xv + y2 * 0.60
            c3[i3] = xv + y3 * 0.58
            i1 += 1
            if i1 >= 2003:
                i1 = 0
            i2 += 1
            if i2 >= 2593:
                i2 = 0
            i3 += 1
            if i3 >= 3121:
                i3 = 0
            rv = (y1 + y2 + y3) * 0.33
            a = ap[ia]
            ap[ia] = rv + a * 0.5
            rv = a - rv * 0.5
            ia += 1
            if ia >= 557:
                ia = 0
            wet = xv + rv * room
            lpz += (wet - lpz) * 0.55             # a gentle top roll-off
            hpz += (lpz - hpz) * 0.0025           # and no rumble
            if rnd_pass:
                d = (lpz - hpz) * drive
                d = 3.0 if d > 3.0 else -3.0 if d < -3.0 else d
                d2 = d * d
                out[i] = d * (27.0 + d2) / (27.0 + 9.0 * d2) / tn + nz[i] * 0.002   # a breath of noise floor
    peak = np.max(np.abs(out))
    return name, bpm, out * (0.70 / peak if peak > 0 else 0.0)   # -3 dB, as the Pikocore's loader normalises


def resample(x, n_out):
    """the loop x at SR, as a loop of n_out frames: a windowed sinc (Kaiser, 32 zero crossings), read round the ring"""
    n_in = len(x)
    ratio = n_in / n_out                          # input frames an output frame
    cut = min(1.0, 1.0 / ratio) * 0.94            # the corner, of the lower of the two Nyquists
    half = int(math.ceil(16 / min(1.0, 1.0 / ratio)))
    pos = np.arange(n_out) * ratio
    base = np.floor(pos).astype(np.int64)
    frac = pos - base
    out = np.zeros(n_out)
    wsum = np.zeros(n_out)
    for k in range(-half + 1, half + 1):
        d = k - frac                              # distance of input frame base + k from the point, in input frames
        w = cut * np.sinc(cut * d) * np.i0(9.0 * np.sqrt(np.clip(1.0 - (d / half) ** 2, 0.0, 1.0))) / np.i0(9.0)
        out += x[(base + k) % n_in] * w
        wsum += w
    return out / wsum


def mulaw_enc(x16):
    """16-bit -> a byte: sign, 3 bits of segment, 4 of mantissa (G.711's curve, not its bit order)"""
    a = np.abs(x16).astype(np.int64) >> 2
    a = np.minimum(a, 8158) + 33
    seg = np.floor(np.log2(a)).astype(np.int64) - 5
    mant = (a >> (seg + 1)) & 15
    return (np.where(x16 < 0, 128, 0) | (seg << 4) | mant).astype(np.uint8)


def mulaw_dec(c):
    c = c.astype(np.int64)
    seg = (c >> 4) & 7
    mant = c & 15
    m = (((2 * mant + 33) << seg) - 33) << 2
    return np.where(c & 128, -m, m)


def c_array(name, ctype, vals, per=24):
    lines = [f"static const {ctype} {name}[{len(vals)}] = {{"]
    for i in range(0, len(vals), per):
        lines.append("    " + ",".join(str(int(v)) for v in vals[i:i + per]) + ",")
    lines.append("};")
    return "\n".join(lines)


def main():
    if len(sys.argv) < 2:
        raise SystemExit(__doc__)
    out_path = sys.argv[1]
    rate = 24000
    if "--rate" in sys.argv:
        rate = int(sys.argv[sys.argv.index("--rate") + 1])
    rnd = Rnd(0xC0FFEE)
    parts = ["/* SPDX-License-Identifier: GPL-3.0-only */",
             "/* PIKOVIBE FM-1 edition: made by fm1/tools/gen_data.py. Do not edit; change the generator. */",
             "#pragma once", "#include <stdint.h>", f"#define PK_RATE {rate}u", "#define PK_NBRK 4u", f"#define PK_COLS {COLS}u"]
    lens, bpms, names, total_bytes = [], [], [], 0
    ov_all = []
    for i, b in enumerate(BREAKS):
        name, bpm, x = make_break(b, rnd)
        n_out = int(round(len(x) * rate / SR / 16.0)) * 16     # sixteen slices of whole frames
        y = resample(x, n_out) if n_out != len(x) else x
        pk = np.max(np.abs(y))
        if pk > 0.985:                                        # (the sinc may overshoot a hair)
            y = y * (0.985 / pk)
        code = mulaw_enc(np.round(y * 32767.0).astype(np.int64))
        dec = mulaw_dec(code)
        err = dec - y * 32767.0
        snr = 10 * math.log10(np.mean((y * 32767.0) ** 2) / max(np.mean(err ** 2), 1e-9))
        parts.append(c_array(f"PK_B{i}", "uint8_t", code.tolist(), 32))
        lens.append(n_out)
        bpms.append(bpm)
        names.append(name)
        total_bytes += n_out
        ov = []
        for c in range(COLS):                                 # the picture: each column's lowest and highest, 0..27
            seg = dec[c * n_out // COLS:(c + 1) * n_out // COLS]
            ov.append(min(27, int(max(0, -int(seg.min())) * 27 // 23000)))
            ov.append(min(27, int(max(0, int(seg.max())) * 27 // 23000)))
        ov_all += ov
        print(f"  {name:8s} {bpm:3d} BPM  {n_out:6d} frames ({n_out / rate:.3f} s)  peak {np.max(np.abs(dec)):5d}  "
              f"mu-law SNR {snr:.1f} dB", file=sys.stderr)
    parts.append("static const uint8_t *const PK_BRK[PK_NBRK] = {PK_B0, PK_B1, PK_B2, PK_B3};")
    parts.append(c_array("PK_BRK_LEN", "uint32_t", lens))
    parts.append(c_array("PK_BRK_BPM", "uint8_t", bpms))
    parts.append("static const char *const PK_BRK_NAME[PK_NBRK] = {" + ", ".join(f'"{n}"' for n in names) + "};")
    parts.append(c_array("PK_OV", "uint8_t", ov_all, 28))     # [break][column][lo, hi]

    # the Pikocore's 46 filters (doth/filter.h: corner 510 Hz .. 6.9 kHz, Q 1.77, made for 24 kHz and run at the
    # 33 kHz step of the engine). Here the engine steps PK_RATE times a second at a break's own tempo, so they are
    # made for PK_RATE * 24 / 33: the same corners in the sound. Q16: b0, b1, -a1, -a2 (b2 = b0)
    fs = rate * 24000.0 / 33000.0
    lpf = []
    for k in range(46):
        fc = 510.0 * 2.0 ** (k * 0.08471)
        w = 2 * math.pi * min(fc, fs * 0.49) / fs
        cw, sw = math.cos(w), math.sin(w)
        al = sw / (2.0 * 1.77)
        a0 = 1.0 + al
        lpf += [round((1 - cw) * 0.5 / a0 * 65536), round((1 - cw) / a0 * 65536), round(2 * cw / a0 * 65536),
                round(-(1 - al) / a0 * 65536)]
    parts.append(c_array("PK_LPF", "int32_t", lpf, 8))
    parts.append(c_array("PK_LPF_HZ", "uint16_t", [round(510.0 * 2.0 ** (k * 0.08471)) for k in range(46)], 16))   # for the screen

    # the two sweeps (pv_fx.c): 14 kHz down to 177 Hz, 30 Hz up to 5 kHz, in 64 steps; g = tan(pi f / 44100), Q16
    lp = [round(math.tan(math.pi * 14000.0 * 2.0 ** (-6.3 * i / 64.0) / 44100.0) * 65536) for i in range(65)]
    hp = [round(math.tan(math.pi * 30.0 * 2.0 ** (7.4 * i / 64.0) / 44100.0) * 65536) for i in range(65)]
    parts.append(c_array("PK_SWEEP_LP", "uint32_t", lp, 13))
    parts.append(c_array("PK_SWEEP_HP", "uint32_t", hp, 13))
    with open(out_path, "w") as f:
        f.write("\n".join(parts) + "\n")
    print(f"  {total_bytes} bytes of breaks at {rate} Hz -> {out_path}", file=sys.stderr)


if __name__ == "__main__":
    main()
