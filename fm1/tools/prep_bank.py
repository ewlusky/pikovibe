#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""prep_bank.py: WAV breaks -> fm1/bank/bank.bin, the breaks PIKOVIBE FM-1 carries in its flash.

    python3 fm1/tools/prep_bank.py fm1/bank/breaks.txt SAMPLE_DIR... [-o fm1/bank] [--analyse]

breaks.txt names one break a line:  NAME  FILE  [rate=22050|14700]  [from=BEAT]  [beats=8]
(FILE is looked up in the SAMPLE_DIRs; its tempo and length are in its name, name_bpmN_beatsN.wav, or bpm=N).

Every break becomes two bars (8 beats, 16 eighth-note slices), mono, IMA ADPCM, with:
  - the same loudness for all (RMS over its loud parts, peaks held by a look-ahead limiter),
  - a decoder mark every 1024 samples, so any slice is decoded straight from the flash,
  - each slice's start moved onto its drum hit (hit[]), its kind (rest, kick, snare, hat) and its weight,
  - a 120-column outline for the screen.
Needs numpy only. The layout is pv_bank.h's (pv_bank_hdr_t, pv_brk_t)."""
import json
import math
import os
import re
import struct
import sys
import wave

import numpy as np

SRC_RATE = 44100
CK = 1024                      # samples between decoder marks
NSL = 16                       # slices a break
ENV_N = 120
RMS_DB = -15.0                 # loudness of every break (over its loud parts)
PEAK_DB = -0.3

STEP = [7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97,
        107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796,
        876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428,
        4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350,
        22385, 24623, 27086, 29794, 32767]
INDEX = [-1, -1, -1, -1, 2, 4, 6, 8]


def read_wav(path):
    with wave.open(path, "rb") as w:
        ch, width, rate, n = w.getnchannels(), w.getsampwidth(), w.getframerate(), w.getnframes()
        raw = w.readframes(n)
    if width == 2:
        x = np.frombuffer(raw, dtype="<i2").astype(np.float64) / 32768.0
    elif width == 3:
        b = np.frombuffer(raw, dtype=np.uint8).reshape(-1, 3).astype(np.int32)
        v = b[:, 0] | (b[:, 1] << 8) | (b[:, 2] << 16)
        v = np.where(v >= 1 << 23, v - (1 << 24), v)
        x = v.astype(np.float64) / float(1 << 23)
    elif width == 1:
        x = (np.frombuffer(raw, dtype=np.uint8).astype(np.float64) - 128.0) / 128.0
    else:
        raise SystemExit(f"{path}: {8 * width}-bit WAV is not read here")
    if ch > 1:
        x = x.reshape(-1, ch).mean(axis=1)
    if rate != SRC_RATE:
        raise SystemExit(f"{path}: {rate} Hz (wants {SRC_RATE})")
    return x


def lowpass_fir(cut, taps=255):
    """windowed sinc (Kaiser, ~80 dB), cut as a fraction of the sample rate"""
    n = np.arange(taps) - (taps - 1) / 2.0
    h = 2.0 * cut * np.sinc(2.0 * cut * n) * np.kaiser(taps, 8.0)
    return h / h.sum()


def decimate_loop(x, d):
    """x is a loop: filtered round its seam, then every d-th sample"""
    h = lowpass_fir(0.46 / d)
    k = len(h) // 2
    y = np.convolve(np.concatenate([x[-k:], x, x[:k]]), h, mode="valid")
    return y[::d]


def loudness(x, rate):
    """gain to RMS_DB over the loud parts, then a look-ahead limiter (2 ms ahead, 40 ms release) at PEAK_DB"""
    fr = int(rate * 0.05)
    nfr = max(1, len(x) // fr)
    r = np.sqrt(np.mean(x[: nfr * fr].reshape(nfr, fr) ** 2, axis=1) + 1e-12)
    loud = r[r > r.max() * 10 ** (-20 / 20.0)]
    gain = 10 ** (RMS_DB / 20.0) / np.sqrt(np.mean(loud ** 2))
    y = x * gain
    thr = 10 ** (PEAK_DB / 20.0)
    la = max(1, int(rate * 0.002))
    a = np.abs(np.concatenate([y[-la:], y, y[:la]]))
    win = np.lib.stride_tricks.sliding_window_view(a, 2 * la + 1)
    pk = win.max(axis=1)                                   # the peak within la either side
    want = np.minimum(1.0, thr / np.maximum(pk, 1e-9))
    rel = math.exp(-1.0 / (rate * 0.040))
    g = np.empty_like(want)
    cur = 1.0
    for _ in range(2):                                     # twice round the loop: the seam's release is right
        for i in range(len(want)):
            cur = want[i] if want[i] < cur else 1.0 - (1.0 - cur) * rel
            g[i] = cur
    sm = np.convolve(np.concatenate([g[-la:], g, g[:la]]), np.ones(2 * la + 1) / (2 * la + 1), mode="valid")
    out = y * np.minimum(sm, want)
    held = 20 * math.log10(1.0 / max(1e-9, float(np.min(np.minimum(sm, want)))))
    return out, 20 * math.log10(gain), held


def onsets(x, rate):
    """spectral flux -> (positions in samples, strengths 0..1)"""
    n, hop = 512, 64
    w = np.hanning(n)
    xp = np.concatenate([x[-n:], x, x[:n]])
    nf = len(x) // hop
    idx = np.arange(n)[None, :] + (np.arange(nf) * hop)[:, None] + n // 2
    mag = np.abs(np.fft.rfft(xp[idx] * w, axis=1))
    lg = np.log1p(40.0 * mag)
    flux = np.maximum(0.0, lg[1:] - lg[:-1]).sum(axis=1)
    flux = np.concatenate([[0.0], flux])
    flux /= flux.max() + 1e-12
    pos, strength = [], []
    mind = int(0.03 * rate / hop)
    for i in range(1, nf - 1):
        lo, hi = max(0, i - mind), min(nf, i + mind + 1)
        if flux[i] >= 0.08 and flux[i] == flux[lo:hi].max():
            # frame i's window is centred on sample i * hop; the rise began a little before
            pos.append(i * hop)
            strength.append(float(flux[i]))
    return np.array(pos, dtype=np.int64), np.array(strength)


def attack_start(x, p, rate):
    """a flux peak says roughly where a hit is (its window sees the hit about half a window early): the start is
    where the level leaves the floor before it, a fifth of the way up to the hit's peak, less 1 ms"""
    n = len(x)
    lo, hi = p - int(0.012 * rate), p + int(0.026 * rate)
    idx = np.arange(lo, hi)
    seg = np.abs(np.take(x, idx, mode="wrap"))
    k = max(2, int(0.0015 * rate))
    env = np.convolve(seg, np.ones(k) / k, mode="same")
    split = int(0.018 * rate)                              # the floor: before the hit
    i_min = int(np.argmin(env[:split]))
    floor, peak = float(env[i_min]), float(env[i_min:].max())
    if peak <= 1e-5 or peak < 1.5 * floor:
        return max(0, min(n - 1, p))
    over = np.nonzero(env[i_min:] >= floor + 0.2 * (peak - floor))[0]
    at = lo + i_min + int(over[0]) - int(0.001 * rate)
    return max(0, min(n - 1, at))


def slice_hits(x, rate):
    n = len(x)
    sl = n / NSL
    pos, st = onsets(x, rate)
    hits = []
    for i in range(NSL):
        g = i * sl
        w = 0.22 * sl
        best, bs = None, 0.0
        for p, s in zip(pos, st):
            d = abs(p - g)
            if d <= w and s >= 0.12:
                score = s * (1.0 - 0.8 * d / w)
                if score > bs:
                    best, bs = int(p), score
        if best is None:
            hits.append(int(round(g)))
        else:
            hits.append(max(0, min(n - 1, attack_start(x, best, rate))))
    for i in range(1, NSL):                                # in order, and not on top of each other
        hits[i] = max(hits[i], hits[i - 1] + int(0.02 * rate))
    if hits[0] < int(0.04 * rate):
        hits[0] = 0
    return hits


def classify(x, rate, hits):
    """each slice: kind 0 rest, 1 kick, 2 snare, 3 hat, and its weight 0..255"""
    n = len(x)
    wlen = int(0.06 * rate)
    feats = []
    for h in hits:
        seg = np.take(x, np.arange(h, h + wlen), mode="wrap") * np.hanning(wlen)
        sp = np.abs(np.fft.rfft(seg)) ** 2
        f = np.fft.rfftfreq(wlen, 1.0 / rate)
        tot = sp.sum() + 1e-12
        feats.append((tot, sp[f < 180].sum() / tot, sp[(f >= 180) & (f < 2500)].sum() / tot, sp[f >= 4000].sum() / tot))
    mx = max(t for t, _, _, _ in feats)
    cls, acc = [], []
    for tot, lo, mid, hi in feats:
        rel = math.sqrt(tot / mx)
        acc.append(int(round(255 * min(1.0, rel))))
        if rel < 0.16:
            cls.append(0)
        elif lo > 0.25 and lo > hi:
            cls.append(1)
        elif mid >= 0.45:
            cls.append(2)
        elif hi > 0.30:
            cls.append(3)
        else:
            cls.append(2)
    return cls, acc


def adpcm_encode(pcm):
    """pcm: int16 loop -> (bytes, marks [(pred, index) before sample k*CK], decoded int16).
    One nibble a sample, the low nibble first. The state is warmed over the loop's end, so the seam joins."""
    n = len(pcm)
    pcm = [int(v) for v in pcm]

    def run(pred, index, lo, hi, out, dec, marks):
        for i in range(lo, hi):
            if marks is not None and i % CK == 0:
                marks.append((pred, index))
            x = pcm[i]
            best = None
            # the nearest code and its neighbours, judged on this sample and the next
            step = STEP[index]
            diff = x - pred
            sign = 8 if diff < 0 else 0
            mag = min(7, abs(diff) * 4 // step)
            for m in {mag, min(7, mag + 1), max(0, mag - 1)}:
                code = sign | m
                d = step >> 3
                if m & 4:
                    d += step
                if m & 2:
                    d += step >> 1
                if m & 1:
                    d += step >> 2
                p2 = pred - d if sign else pred + d
                p2 = -32768 if p2 < -32768 else 32767 if p2 > 32767 else p2
                i2 = index + INDEX[m]
                i2 = 0 if i2 < 0 else 88 if i2 > 88 else i2
                err = (x - p2) ** 2
                if i + 1 < n:                              # the next sample, coded greedily from there
                    s2 = STEP[i2]
                    df = pcm[i + 1] - p2
                    m2 = min(7, abs(df) * 4 // s2)
                    d2 = s2 >> 3
                    if m2 & 4:
                        d2 += s2
                    if m2 & 2:
                        d2 += s2 >> 1
                    if m2 & 1:
                        d2 += s2 >> 2
                    p3 = p2 - d2 if df < 0 else p2 + d2
                    p3 = -32768 if p3 < -32768 else 32767 if p3 > 32767 else p3
                    err += (pcm[i + 1] - p3) ** 2 >> 1
                if best is None or err < best[0]:
                    best = (err, code, p2, i2)
            _, code, pred, index = best
            if out is not None:
                out.append(code)
                dec.append(pred)
        return pred, index

    warm = min(n, 2048)
    pred, index = run(pcm[n - warm], 20, n - warm, n, None, None, None)
    pred = pcm[n - 1]
    codes, dec, marks = [], [], []
    run(pred, index, 0, n, codes, dec, marks)
    if len(codes) & 1:
        codes.append(0)
    data = bytes(codes[i] | (codes[i + 1] << 4) for i in range(0, len(codes), 2))
    return data, marks, np.array(dec, dtype=np.int16)


def find(name, dirs):
    for d in dirs:
        for root, _, files in os.walk(d):
            if name in files:
                return os.path.join(root, name)
    raise SystemExit(f"{name}: not in {dirs}")


def parse_list(path):
    out = []
    for ln in open(path):
        ln = ln.split("#")[0].split()
        if not ln:
            continue
        e = {"name": ln[0].upper()[:11], "file": ln[1], "rate": 22050, "from": 0, "beats": 8, "bpm": None}
        m = re.search(r"_bpm(\d+)_beats(\d+)", ln[1])
        if m:
            e["bpm"], e["file_beats"] = float(m.group(1)), int(m.group(2))
        for kv in ln[2:]:
            k, v = kv.split("=")
            e[k] = float(v) if k == "bpm" else int(v)
        if not e["bpm"]:
            raise SystemExit(f"{ln[1]}: no tempo (bpm=N)")
        out.append(e)
    return out


def prepare(e, dirs):
    x = read_wav(find(e["file"], dirs))
    beat = SRC_RATE * 60.0 / e["bpm"]
    a = int(round(e["from"] * beat))
    n44 = int(round(e["beats"] * beat))
    if "file_beats" not in e:
        e["file_beats"] = int(round(len(x) / beat))
    loop = x[: int(round(e["file_beats"] * beat))]
    if a + n44 > len(loop):                                # a short loop: round again
        loop = np.tile(loop, int(math.ceil((a + n44) / len(loop))))
    x = loop[a: a + n44].copy()
    fade = int(0.003 * SRC_RATE)                           # the cut's end leans into its start
    if a + n44 != len(loop) or e["from"]:
        x[-fade:] *= np.linspace(1.0, 0.0, fade)
    d = {22050: 2, 14700: 3}[e["rate"]]
    y = decimate_loop(x, d)
    rate = SRC_RATE // d
    y, gain_db, held_db = loudness(y, rate)
    pcm = np.clip(np.round(y * 32767.0), -32768, 32767).astype(np.int16)
    data, marks, dec = adpcm_encode(pcm)
    df = dec.astype(np.float64) / 32768.0
    hits = slice_hits(df, rate)
    cls, acc = classify(df, rate, hits)
    cols = np.array_split(np.abs(df), ENV_N)
    env = [int(min(255, round(255 * math.sqrt(float(c.max()))))) for c in cols]
    err = df - pcm.astype(np.float64) / 32768.0
    snr = 10 * math.log10(float(np.mean(df ** 2)) / max(1e-12, float(np.mean(err ** 2))))
    return {"e": e, "rate": rate, "len": len(pcm), "data": data, "marks": marks, "hits": hits, "cls": cls,
            "acc": acc, "env": env, "gain_db": gain_db, "held_db": held_db, "snr_db": snr, "pcm": dec}


def analyse(e, dirs):
    x = read_wav(find(e["file"], dirs))
    sp = np.abs(np.fft.rfft(x * np.hanning(len(x)))) ** 2
    f = np.fft.rfftfreq(len(x), 1.0 / SRC_RATE)
    c = np.cumsum(sp) / sp.sum()
    r95 = f[np.searchsorted(c, 0.95)]
    r99 = f[np.searchsorted(c, 0.99)]
    above7 = 10 * math.log10(sp[f > 7000].sum() / sp.sum() + 1e-12)
    y = decimate_loop(x, 2)
    pos, st = onsets(y, 22050)
    beats = len(x) / (SRC_RATE * 60.0 / e["bpm"])
    print(f"{e['file']:44s} {e['bpm']:5.0f} bpm {beats:5.1f} beats  95% < {r95:6.0f} Hz  99% < {r99:6.0f} Hz  "
          f">7k {above7:6.1f} dB  hits/beat {len(pos) / beats:4.1f}  crest {20 * math.log10(np.abs(x).max() / np.sqrt(np.mean(x ** 2))):4.1f} dB")


def main():
    args = sys.argv[1:]
    out = "fm1/bank"
    if "-o" in args:
        i = args.index("-o")
        out = args[i + 1]
        del args[i: i + 2]
    do_analyse = "--analyse" in args
    args = [a for a in args if a != "--analyse"]
    entries = parse_list(args[0])
    dirs = args[1:]
    if do_analyse:
        for e in entries:
            analyse(e, dirs)
        return
    brs = [prepare(e, dirs) for e in entries]
    nb = len(brs)
    hdr_n, brk_n = 16, 256
    off = hdr_n + nb * brk_n
    blob = bytearray()
    table = bytearray()
    summary = []
    for b in brs:
        ck_off = off + len(blob)
        for pred, index in b["marks"]:
            blob += struct.pack("<hBB", pred, index, 0)
        ad_off = off + len(blob)
        blob += b["data"]
        while len(blob) & 3:
            blob.append(0)
        e = b["e"]
        rec = struct.pack("<12sIIIHHHBB", e["name"].encode()[:11], ad_off, b["len"], ck_off, b["rate"],
                          int(round(e["bpm"] * 10)), len(b["marks"]), e["beats"], 0)
        rec += struct.pack("<16I", *b["hits"]) + bytes(b["cls"]) + bytes(b["acc"]) + bytes(b["env"]) + bytes(8)
        assert len(rec) == brk_n, len(rec)
        table += rec
        summary.append({"name": e["name"], "file": e["file"], "bpm": e["bpm"], "rate": b["rate"], "samples": b["len"],
                        "seconds": round(b["len"] / b["rate"], 3), "bytes": len(b["data"]) + 4 * len(b["marks"]),
                        "gain_db": round(b["gain_db"], 1), "peaks_held_db": round(b["held_db"], 1),
                        "adpcm_snr_db": round(b["snr_db"], 1), "hits": b["hits"], "kinds": b["cls"],
                        "weights": b["acc"]})
        kinds = "".join(".KSH"[c] for c in b["cls"])
        print(f"{e['name']:11s} {e['bpm']:5.1f} bpm {b['rate']:5d} Hz {b['len']:6d} samples "
              f"{(len(b['data']) + 4 * len(b['marks'])) / 1024:6.1f} KB  gain {b['gain_db']:+5.1f} dB "
              f"peaks -{b['held_db']:4.1f} dB  ADPCM SNR {b['snr_db']:4.1f} dB  {kinds}")
    size = off + len(blob)
    hdr = struct.pack("<4sHHII", b"PVB1", nb, 10, size, 0)
    os.makedirs(out, exist_ok=True)
    with open(os.path.join(out, "bank.bin"), "wb") as f:
        f.write(hdr + table + blob)
    with open(os.path.join(out, "bank.json"), "w") as f:
        json.dump({"breaks": summary, "bytes": size}, f, indent=1)
        f.write("\n")
    print(f"bank: {nb} breaks, {size} bytes ({size / 1024:.1f} KB), {sum(s['seconds'] for s in summary):.1f} s")
    if "PV_BANK_WAVS" in os.environ:                       # the breaks as the firmware decodes them, to listen to
        d = os.environ["PV_BANK_WAVS"]
        os.makedirs(d, exist_ok=True)
        for b in brs:
            with wave.open(os.path.join(d, b["e"]["name"].lower() + ".wav"), "wb") as w:
                w.setnchannels(1)
                w.setsampwidth(2)
                w.setframerate(b["rate"])
                w.writeframes(b["pcm"].astype("<i2").tobytes())


if __name__ == "__main__":
    main()
