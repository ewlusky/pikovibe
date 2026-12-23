#!/usr/bin/env python3
"""PIKOVIBE for the FM-1 - the engine's tests. They play scripts through the real engine on the bench (pvhost.c) and
measure what came out.  python3 fm1/test/test_engine.py [name ...]
SPDX-License-Identifier: MIT - Copyright (c) 2026 Evan (ewlusky)."""
import re
import sys

import numpy as np

import json

from bench import BANK as BANKFILE, FM1, RATE, Run, corr, dicetest, load_bank, notop, resample, spktest

BANK, KITS = load_bank()
NOTOP = notop()                                              # the bank without its rebuilt tops, for the playhead
GROOVES = [i for i, b in enumerate(BANK) if b.sect >= 0]
DRY = "set GHOST 0\nset DRIVE 0\nset AGE 0\nset WIDTH 0\n"
# what the eleven black keys hold in a fresh scene (pv_map.h PV_KEYS); a script names a key by its number or its effect
PADS = ["ROLL", "BEND", "STOP", "SCRATCH", "STRETCH", "SWEEP", "CRUSH", "COMB", "ECHO", "VERB", "REVERSE"]
PV_DICE_REST = 2                                             # pv_engine.h: a rule let the sound run on in this step
RESULTS = []


def say(name, ok, detail):
    RESULTS.append((name, ok, detail))
    print(("PASS  " if ok else "FAIL  ") + name + ": " + detail, flush=True)


def sel(brk):
    """the settings that make section brk of the bank (a groove) the one that plays"""
    b = BANK[brk]
    return f"set KIT {b.kit}\nset SECT {b.sect}\nset TEMPO {round(b.bpm10 / 10)}\n"


def start(brk=0, extra=""):
    return DRY + sel(brk) + extra + "store\nreset\nplay\n"


# ---------------------------------------------------------------- the playhead
def ceiling(x):
    """The engine's last stage, for a stretch of the bank's own sound: the limiter (0.7, fast down, 90 ms back) and its
    soft ceiling. A loud kick's crest comes out flattened, and a 3 ms window that sits on the crest has to be compared
    with the flattened one."""
    rel = 1.0 - 2.0 ** (-1.442695 / (0.09 * RATE))
    env = 0.0
    y = np.empty(len(x))
    for i, v in enumerate(x):
        e = abs(float(v))
        env += (e - env) * (0.25 if e > env else rel)
        y[i] = np.tanh(v * (0.7 / env if env > 0.7 else 1.0) * 1.25) * 0.97
    return y


OFF = []                                                     # the last follow()'s windows off, for the log


def follow(r, skip_pads=0, nb=4):
    """How many 3 ms windows of the sound are the section at the place the playhead said. Windows in which the head
    jumped, or just after it jumped or went to another section, are counted apart: there two readers cross over for
    2 ms. The first windows after PLAY are left out too: the sound fades in over the same 2 ms there."""
    n = r.block
    t = r.t
    ok = bad = jump = quiet = 0
    worst = 1.0
    OFF.clear()
    head = t["head_fine"] / 256.0
    pcm, blen = {}, {}
    xf = -(-96 // n) + 1                                     # the crossfade (96 samples), in blocks, and one for its tail
    on = np.flatnonzero(t["slice"] >= 0)
    first = int(on[0]) if len(on) else 0
    crossing = -1                                            # the last window still in a jump's crossfade
    for k in range(max(nb, first + nb + xf), len(head)):
        bi = int(t["brk"][k])
        if t["slice"][k] < 0 or (t["brk"][k - nb:k + 1] != bi).any() or (t["pads_on"][k - nb:k + 1] & skip_pads).any():
            continue
        if (t["brk"][max(0, k - nb - xf):k] != bi).any():
            jump += 1
            continue
        if bi not in pcm:
            pcm[bi], blen[bi] = BANK[bi].pcm(), BANK[bi].len
        out = r.mono[(k + 1 - nb) * n:(k + 1) * n]
        if np.abs(out).max() < 0.004:
            quiet += 1
            continue
        d = np.diff(head[k - nb:k + 1])
        d[d > blen[bi] / 2] -= blen[bi]
        d[d < -blen[bi] / 2] += blen[bi]
        sp = d / n
        mid = float(np.median(sp))                           # a short jump too (a slice's start moved onto its hit, a
        if (np.abs(sp) > 1.6).any() or (np.abs(sp - mid) > 0.4 * max(abs(mid), 0.25)).any():   # few samples on)
            jump += 1
            crossing = k + xf
            continue
        if k < crossing:                                     # (the reader the head jumped from is fading out)
            continue
        pos = np.concatenate([head[k - nb + j] + sp[j] * np.arange(n) for j in range(nb)])
        c = max(corr(out, resample(pcm[bi], pos + off)) for off in np.arange(-2.0, 2.01, 0.25))
        if c <= 0.85 and np.abs(resample(pcm[bi], pos)).max() > 0.6:          # the limiter is at work here
            pre = np.concatenate([pos[0] + sp[0] * np.arange(-3 * nb * n, 0), pos])
            c = max(c, max(corr(out, ceiling(resample(pcm[bi], pre + off))[-nb * n:]) for off in np.arange(-2.0, 2.01, 0.25)))
        if c > 0.85:
            ok += 1
        else:
            bad += 1
            moved = np.flatnonzero(t["brk"][:k + 1] != bi)
            OFF.append(f"step {int(t['steps'][k])} section {bi} slice {int(t['slice'][k])} at {head[k]:.0f} of {blen[bi]}, "
                       f"speed {mid:.3f}, {k - int(moved[-1]) if len(moved) else k} blocks after the section came, match {c:.2f}")
        worst = min(worst, c)
    return ok, bad, jump, quiet, worst


def test_playhead_plain():
    """Every groove of every kit, just playing: the sound is the groove at the playhead, in every window."""
    tot = 0
    for i in GROOVES:
        b = BANK[i]
        ok, bad, jump, _, worst = follow(Run(start(i) + "wait 16b\n", block=32, bank=NOTOP))
        tot += ok
        if bad or jump > (4 if b.beats == 4 else 0) or ok < 1000:
            return say("playhead, plain", False, f"{b.name}: {bad} windows off, {jump} jumps, worst match {worst:.2f}")
    say("playhead, plain", True, f"{tot} windows over {len(GROOVES)} grooves of {len(KITS)} kits, all at the place the playhead shows")


PLAYED = """wait 8b
key 5 down
wait 1b
key 5 up
wait 3b
key 9 down
key 13 down
wait 2b
key 9 up
key 13 up
wait 2b
pad REVERSE down
wait 2b
pad REVERSE up
wait 2b
pad ROLL down 0
wait 2b
pad ROLL up
wait 2b
set SECT 1
wait 4b
pad BEND down 127
wait 2b
pad BEND up
wait 2b
pad STOP down 0
wait 2b
pad STOP up
wait 4b
"""


def test_playhead_played():
    """Keys, REVERSE, ROLL, a change of section, BEND and STOP: the playhead goes where the sound goes."""
    r = Run(start(0) + PLAYED, block=32, bank=NOTOP)
    ok, bad, jump, quiet, worst = follow(r)
    share = ok / max(1, ok + bad)
    say("playhead, played", share >= 0.985 and ok > 5000,
        f"{100 * share:.2f} % of {ok + bad} windows match; {jump} more hold a jump (two readers crossing for 2 ms)")


def test_playhead_ghost():
    """The ghost all in, every tape trick allowed, colours off: the playhead still shows where the sound is."""
    r = Run(start(0, "set GHOST 100\nset COLORS 0\nseed 7\n") + "wait 64b\n", block=32, bank=NOTOP)
    grain = (1 << PADS.index("STRETCH")) | (1 << PADS.index("SCRATCH"))
    ok, bad, jump, quiet, worst = follow(r, skip_pads=grain)
    share = ok / max(1, ok + bad)
    moves = int((np.diff(r.t["ghost_slice"]) != 0).sum())
    say("playhead, ghost", share >= 0.97 and ok > 10000 and moves > 20,
        f"{100 * share:.2f} % of {ok + bad} windows match through {moves} ghost cuts (STRETCH and SCRATCH read in grains and are left out)")


def test_slip():
    """Whatever is played, the break underneath keeps its place: let go and it is where it would have been."""
    r = Run(start(0, "set GHOST 100\nseed 3\n") + PLAYED, block=64)
    t = r.t
    run = t["run"] == 1
    want = t["steps"][run] % 16
    got = t["base_slice"][run]
    say("slip", bool((want == got).all()) and run.sum() > 1000, f"the groove underneath was on its step in {int((want == got).sum())} of {int(run.sum())} blocks")


# ---------------------------------------------------------------- reset
MESS = """set GHOST 100
seed 99
wait 9b
lock CRUSH
lock ECHO
lock VERB
pad STRETCH down 90
wait 3b
keep
fx 2 WAH
kset 2 SHAPE 3
lock 2
fx 11 HALF
set TEMPO 133
set FILTER -30
set DRIVE 80
set SWING 60
set SECT 2
set KIT 2
key 3 down
wait 7b
pad STRETCH up
fill on
wait 5b
key 3 up
pad COMB down 100
wait 2b
pad COMB up
"""


def test_reset():
    """RESET, in the middle of anything, gives exactly the sound of a fresh start: every sample the same."""
    scene = "set GHOST 70\nset AGE 30\nset WIDTH 60\nset DRIVE 35\nset TEMPO 172\nset KIT 2\nset SECT 1\nseed 5\nstore\n"
    a = Run(scene + "reset\nplay\nwait 32b\n")
    b = Run(scene + "reset\nplay\n" + MESS + "fill off\nseed 5\nmark here\nreset\nwait 32b\n")
    c = Run(scene + "reset\nplay\n" + MESS + "fill off\nstop\nwait 2b\nseed 5\nmark here\nreset\nplay\nwait 32b\n")
    out = []
    for name, r in (("playing", b), ("stopped", c)):
        x = r.x[r.marks["here"]:]
        n = min(len(x), len(a.x))
        diff = np.abs(x[:n] - a.x[:n]).max()
        out.append((name, diff, n))
    ok = all(d == 0.0 and n > 300000 for _, d, n in out)
    say("reset", ok, "; ".join(f"from {nm}: {n} samples, largest difference {d:g}" for nm, d, n in out))


# ---------------------------------------------------------------- the ghost
def test_ghost():
    """GHOST at 0 is silent; the same seed gives the same performance; the knob really is 'how much'."""
    def go(g, seed, beats=32):
        return Run(start(0, f"set COLORS 50\nset GHOST {g}\nseed {seed}\n") + f"wait {beats}b\n")
    plain = Run(start(0) + "wait 32b\n")
    off, a, b, c = go(0, 11), go(60, 11), go(60, 11), go(60, 12)
    still = bool((off.t["pads_ghost"] == 0).all() and (off.t["ghost_slice"] == -1).all() and np.array_equal(off.x, plain.x))
    same = np.array_equal(a.x, b.x)
    differs = not np.array_equal(a.x, c.x)
    busy = []
    for g in (10, 25, 50, 75, 100):
        r = go(g, 21, 256)
        steps = np.flatnonzero(np.diff(r.t["steps"]) != 0) + 1
        act = ((r.t["pads_ghost"][steps] != 0) | (r.t["ghost_slice"][steps] >= 0)).mean()
        busy.append((g, act))
    rising = all(busy[i][1] < busy[i + 1][1] for i in range(len(busy) - 1))
    say("ghost", still and same and differs and rising and busy[0][1] < 0.15 and busy[-1][1] > 0.5,
        f"GHOST 0 changes nothing: {still}; same seed, same sound: {same}; another seed differs: {differs}; steps the ghost touches: "
        + ", ".join(f"{g} -> {100 * a_:.0f} %" for g, a_ in busy))


def step_table(r, f0, nsteps):
    """What each of the next nsteps steps after frame f0 was: the slice it started with, and the pads that sounded."""
    t = r.t
    k0 = int(np.searchsorted(t["frame"], f0))
    ks = k0 + np.flatnonzero(np.diff(t["steps"][k0:]) != 0) + 1
    rows = []
    for a, b in zip(ks[:nsteps], ks[1:nsteps + 1]):
        pads = 0
        for v in t["pads_on"][a:b]:
            pads |= int(v)
        rows.append((int(t["steps"][a]) % 16, int(t["slice"][a + 1]), int(t["brk"][a + 1]), pads))
    return rows


def test_keep():
    """KEEP loops the last two bars of cuts and keys; let go, the ghost throws new ones."""
    r = Run(start(0, "set GHOST 85\nseed 4\n") + "wait 17b\nkeep\nmark locked\nwait 48b\nkeep\nmark free\nwait 32b\n", block=64)
    rows = step_table(r, r.marks["locked"], 80)
    by = {}
    for ph, sl, bk, pads in rows[16:]:
        by.setdefault(ph, set()).add((sl, bk, pads))
    held = all(len(v) == 1 for v in by.values())
    varied = len({(sl, pads) for _, sl, _, pads in rows[16:32]}) > 4
    free = step_table(r, r.marks["free"], 60)
    fb = {}
    for ph, sl, bk, pads in free[8:]:
        fb.setdefault(ph, set()).add((sl, bk, pads))
    loose = sum(len(v) > 1 for v in fb.values())
    # played over a kept pattern: an effect is heard and not kept, a slice joins it
    pad = PADS[0]
    o = Run(start(0, "set GHOST 60\nseed 4\n") + f"wait 17b\nkeep\nmark locked\nwait 16b\nmark press\npad {pad} down 100\nwait 3b\npad {pad} up\n"
            "wait 5.25b\nkey 12 down\nwait 1k\nkey 12 up\nwait 7.75b\nmark after\nwait 16b\n", block=64)
    was = {ph: (sl, bk, pads) for ph, sl, bk, pads in step_table(o, o.marks["locked"], 32)[16:]}
    during = step_table(o, o.marks["press"], 6)
    now = {ph: (sl, bk, pads) for ph, sl, bk, pads in step_table(o, o.marks["after"], 24)[4:20]}
    heard = sum(pads != was[ph][2] for ph, sl, bk, pads in during)
    joined = [ph for ph in now if now[ph] != was[ph]]
    over = heard >= 4 and len(joined) == 1 and now[joined[0]][0] == 11 and now[joined[0]][2] == was[joined[0]][2]
    say("keep", held and varied and loose >= 6 and over,
        f"kept: {sum(len(v) == 1 for v in by.values())} of 16 steps the same every time round over {len(rows[16:]) // 16} rounds; "
        f"free again: {loose} of 16 steps change; an effect held over the pattern sounded in {heard} of 6 steps and is not in it after, "
        f"a slice played over it is: {over}")


# ---------------------------------------------------------------- one job a control
def params():
    src = open(FM1 + "/app/pv_map.h").read()
    out = []
    for m in re.finditer(r'X\((P_\w+),\s*(PG_\w+),\s*(\d+),\s*"([^"]*)",\s*(PK_\w+),\s*(-?\d+),\s*(-?\d+),\s*(-?\d+),', src):
        out.append(dict(id=m[1][2:], page=m[2], slot=int(m[3]), name=m[4], kind=m[5], lo=int(m[6]), hi=int(m[7]), d=int(m[8])))
    return out


# a tour that gives every setting something to do: the ghost, each pad in turn with a key under it, the tape
TOUR = "wait 4b\n" + "".join(f"pad {p} down 80\nwait 2b\npad {p} up\nwait 2b\n" for p in PADS) + \
    "key 7 down\nwait 1b\nkey 7 up\nwait 1b\ntape\nwait 4b\ntape\nwait 8b\ntape\nwait 4b\n"


def test_controls():
    """Every setting changes the sound, and no two settings change it the same way."""
    ps = [p for p in params() if p["id"] != "TOUCH"]         # TOUCH is the keys' feel: the firmware's, not the engine's
    head = "set GHOST 40\nset AGE 20\nset BARS 0\nset FEVERY 1\nseed 8\n"   # (a fill that comes: its settings have a job)
    go = "store\nreset\nplay\n" + TOUR
    base = Run(head + go).x
    sounds, dead, twins = {}, [], []
    for p in ps:
        hi = {"KIT": len(KITS) - 1, "SECT": KITS[0].nsec - 1}.get(p["id"], p["hi"])
        cur = {"GHOST": 40, "AGE": 20, "BARS": 0, "FEVERY": 1}.get(p["id"], p["d"])
        alt = hi if abs(hi - cur) >= abs(p["lo"] - cur) else p["lo"]
        x = Run(head + f"set {p['id']} {alt}\n" + go).x
        if len(x) == len(base) and np.array_equal(x, base):
            dead.append(p["id"])
        sounds[p["id"]] = x
    ids = list(sounds)
    for i in range(len(ids)):
        for j in range(i + 1, len(ids)):
            a, b = sounds[ids[i]], sounds[ids[j]]
            if len(a) == len(b) and np.array_equal(a, b):
                twins.append((ids[i], ids[j]))
    say("controls", not dead and not twins,
        f"{len(ps)} settings each change the sound" + (f"; DEAD: {dead}" if dead else "") +
        (f"; TWINS: {twins}" if twins else f"; {len(ids) * (len(ids) - 1) // 2} pairs compared, no two alike"))


# ---------------------------------------------------------------- the library
def library():
    """The effects and their settings, as pv_map.h lists them."""
    src = open(FM1 + "/app/pv_map.h").read()
    fx = {}
    for m in re.finditer(r'X\((FX_\w+),\s*"([^"]*)",\s*"[^"]*",\s*"([^"]*)",\s*(FAM_\w+),\s*(\d+),\s*\d+,\s*\d+,\s*GH_\w+,\s*(\d+),\s*(\d+),', src):
        fx[m[1]] = dict(name=m[2], group=m[3], fam=m[4], weight=int(m[5]), x0=int(m[6]), floor=int(m[7]), sets=[])
    for m in re.finditer(r'X\((FX_\w+),\s*(\d),\s*"([^"]*)",\s*PK_\w+,\s*(-?\d+),\s*(-?\d+),\s*(-?\d+),', src):
        fx[m[1]]["sets"].append(dict(name=m[3], lo=int(m[4]), hi=int(m[5]), d=int(m[6])))
    return list(fx.values())


def rms_db(x):
    return 20 * np.log10(max(float(np.sqrt((x ** 2).mean())), 1e-9))


BAND_EDGES = [20, 60, 120, 250, 500, 1000, 2000, 4000, 8000, 16000]


def bands_db(x):
    """the level in nine bands, 20 Hz to 16 kHz, in dB"""
    m = x.mean(axis=1) if x.ndim > 1 else x
    S = np.abs(np.fft.rfft(m * np.hanning(len(m)))) ** 2
    f = np.fft.rfftfreq(len(m), 1 / RATE)
    return np.array([10 * np.log10(S[(f >= lo) & (f < hi)].sum() + 1e-20) for lo, hi in zip(BAND_EDGES[:-1], BAND_EDGES[1:])])


def env_db(x, frame=512):
    """the level's contour: dB in frames of 512 samples (11.6 ms), each channel, -60 at the least"""
    n = len(x) // frame
    e = (x[:n * frame].reshape(n, frame, -1) ** 2).mean(axis=1)
    return 10 * np.log10(np.maximum(e, 1e-6))


# A setting earns its knob when turning it from its default to the far end is heard: the difference is no more than
# AUD_DIFF dB under the sound itself, or the bands move AUD_BANDS dB on average, or the level's contour (a rhythm of
# the level, a side) moves AUD_ENV dB on average where either is louder than -40 dB. Measured while the key is held
# and for four beats after, so that a setting of a tail counts.
AUD_DIFF, AUD_BANDS, AUD_ENV = -9.0, 1.5, 2.5


def test_library():
    """Every effect of the library, on a key: it changes the sound and stays in bounds; pressure and each of its
    settings change it, each one so that it is heard, no two settings the same way; let go, the break is back."""
    lib = library()
    b = BANK[0]
    spb = RATE * 60 / round(b.bpm10 / 10)
    a0, a1, a2 = int(4 * spb), int(12 * spb), int(22 * spb)
    w1 = int(16 * spb)                                       # (held, and the tail's first four beats)
    heard = []

    def go(e, sets="", press=""):
        return Run(start(0, f"fx 1 {e['name']}\n{sets}") + f"wait 4b\npad 1 down{press}\nwait 8b\npad 1 up\nwait 14b\n").x

    dry = Run(start(0) + "wait 26b\n").x
    bad, nsets, lo, hi = [], 0, (0.0, ""), (-99.0, "")
    for e in lib:
        x = go(e)
        hold = x[a0:a1]
        lvl = rms_db(hold)
        if np.array_equal(hold, dry[a0:a1]):
            bad.append(f"{e['name']} does nothing")
        if not np.isfinite(x).all() or np.abs(x).max() > 0.98:
            bad.append(f"{e['name']} leaves the bounds")
        if e["name"] not in ("KILL", "STOP"):                # those two are silence by design
            lo, hi = min(lo, (lvl, e["name"])), max(hi, (lvl, e["name"]))
        tail = corr(x[a2:].mean(axis=1), dry[a2:a2 + len(x) - a2].mean(axis=1))
        if tail < 0.97:
            bad.append(f"{e['name']} does not give the break back (match {tail:.2f})")
        if e["floor"] or e["x0"] == 0:                       # it answers pressure
            if np.array_equal(go(e, press=" 20")[a0:a1], go(e, press=" 127")[a0:a1]):
                bad.append(f"{e['name']} ignores pressure")
        alts = {}
        whole = x[a0:w1]
        for st in e["sets"]:
            alt = st["hi"] if abs(st["hi"] - st["d"]) >= abs(st["lo"] - st["d"]) else st["lo"]
            yw = go(e, f"kset 1 {st['name']} {alt}\n")
            y = yw[a0:a1]
            nsets += 1
            if np.array_equal(y, hold) and st["lo"] != st["d"] != st["hi"]:     # (a limit that these two bars never reached:
                alt = st["lo"] + st["hi"] - alt                                 # the other end, then)
                yw = go(e, f"kset 1 {st['name']} {alt}\n")
                y = yw[a0:a1]
            if np.array_equal(y, hold):
                bad.append(f"{e['name']} {st['name']} changes nothing")
            for other, z in alts.items():
                if np.array_equal(y, z):
                    bad.append(f"{e['name']} {st['name']} and {other} do the same")
            alts[st["name"]] = y
            d = rms_db(yw[a0:w1] - whole) - rms_db(whole)
            bd = float(np.abs(bands_db(yw[a0:w1]) - bands_db(whole)).mean())
            ea, eb = env_db(yw[a0:w1]), env_db(whole)
            loud = np.maximum(ea, eb) > -40
            ed = float(np.abs(ea - eb)[loud].mean()) if loud.any() else 0.0
            heard.append((d, bd, ed, f"{e['name']} {st['name']}"))
            if d < AUD_DIFF and bd < AUD_BANDS and ed < AUD_ENV:
                bad.append(f"{e['name']} {st['name']} is barely heard ({d:.1f} dB, bands {bd:.2f} dB, contour {ed:.2f} dB)")
    heard.sort(key=lambda h: (min(h[0] - AUD_DIFF, (h[1] - AUD_BANDS) * 6, (h[2] - AUD_ENV) * 4)))
    print("      the least heard settings: " + ", ".join(f"{n} {d:.1f} dB / {bd:.2f} / {ed:.2f}" for d, bd, ed, n in heard[:10]),
          flush=True)
    say("library", not bad and len(lib) == 42 and lo[0] > -24 and hi[0] < -8,
        f"{len(lib)} effects and their {nsets} settings each change the sound so that it is heard (at least {AUD_DIFF:.0f} dB "
        f"of difference, {AUD_BANDS} dB in the bands or {AUD_ENV} dB in the level's contour), held levels from {lo[0]:.1f} dB ({lo[1]}) to {hi[0]:.1f} dB ({hi[1]}), "
        f"the groove comes back after every one" + ("; " + "; ".join(bad) if bad else ""))


def test_keys():
    """A key is a place for an effect: its lock sounds as its hold does, two keys can hold one effect two ways, a key
    takes another effect while it is held, FX's unlock lets every lock go, and the ghost plays whatever the keys hold."""
    out, ok = [], True
    # the lock is the hold (a key that reads no pressure)
    held = Run(start(0, "fx 1 WAH\nfx 2 TRIPLET\n") + "wait 4b\npad 1 down\npad 2 down\nwait 8b\npad 1 up\npad 2 up\nwait 4b\n")
    lockd = Run(start(0, "fx 1 WAH\nfx 2 TRIPLET\n") + "wait 4b\nlock 1\nlock 2\nwait 8b\nunlock\nwait 4b\n")
    same = np.array_equal(held.x, lockd.x) and bool((lockd.t["pads_on"][len(lockd.t["pads_on"]) // 2] & 3) == 3) and lockd.t["pads_on"][-1] == 0
    ok &= same
    out.append(f"locked sounds as held: {same}")
    # one effect on two keys, each with its own settings
    two = "fx 1 ROLL\nkset 1 RATE 4\nfx 2 ROLL\nkset 2 RATE 8\nkset 2 BEND 30\n"
    one = "fx 1 SWEEP\nfx 2 ROLL\nkset 2 RATE 8\nkset 2 BEND 30\n"
    play2 = "wait 4b\npad 2 down 0\nwait 4b\npad 2 up\nwait 4b\n"
    a = Run(start(0, two) + play2).x
    b = Run(start(0, one) + play2).x
    c = Run(start(0, two) + play2.replace("pad 2", "pad 1")).x
    own = np.array_equal(a, b) and not np.array_equal(a, c)
    ok &= own
    out.append(f"two keys, one effect, two settings: {own}")
    # SELECT while the key is held: the key has the new effect from then on, and RESET brings the scene's back
    sw = Run(start(0, "fx 1 WAH\n") + "wait 4b\npad 1 down\nwait 4b\nmark swap\nfx 1 PUMP\nwait 4b\npad 1 up\nwait 2b\nmark reset\nreset\nwait 4b\npad 1 down\nwait 4b\n")
    wah = Run(start(0, "fx 1 WAH\n") + "wait 4b\npad 1 down\nwait 8b\n")
    crush = Run(start(0, "fx 1 PUMP\n") + "wait 4b\npad 1 down\nwait 8b\n")
    m, r0 = sw.marks["swap"], sw.marks["reset"]
    n = len(wah.x)
    spb = RATE * 60 / round(BANK[0].bpm10 / 10)
    q = int(spb)
    swapped = (np.array_equal(sw.x[:m], wah.x[:m]) and not np.array_equal(sw.x[m:n], wah.x[m:n])
               and corr(sw.mono[m + q:n], crush.mono[m + q:n]) > 0.99
               and len(sw.x) - r0 > 6 * q and np.array_equal(sw.x[r0:], wah.x[:len(sw.x) - r0]))
    ok &= swapped
    out.append(f"a held key takes another effect, RESET brings the saved one back: {swapped}")
    # the ghost plays what the keys hold, by the GHOST page's three knobs
    keys = ["TRIPLET", "HALF", "BOUNCE", "BUILD", "WAH", "PUMP", "FLANGE", "CHOP", "PHASE", "KILL", "SHUFFLE"]
    scene = "".join(f"fx {i + 1} {k}\n" for i, k in enumerate(keys)) + "set GHOST 100\nset DRIFT 100\nseed 6\n"
    def used(extra):
        r = Run(start(0, scene + extra) + "wait 256b\n", block=128)
        bits = 0
        for v in np.unique(r.t["pads_ghost"]):
            bits |= int(v)
        return bits, r
    allb, r = used("")
    cuts = sum(1 << i for i, k in enumerate(keys) if k in ("TRIPLET", "HALF", "BOUNCE", "SHUFFLE"))
    build = 1 << keys.index("BUILD")
    norolls, _ = used("set ROLLS 0\n")
    nocol, _ = used("set COLORS 0\n")
    ghost = (allb | build) == (1 << 11) - 1 and not allb & build and not norolls & cuts and nocol & ~(cuts | build) == 0 and bool(np.isfinite(r.x).all())
    ok &= ghost
    out.append(f"the ghost reaches for all ten keys it may, never for BUILD, and for none of a family whose knob is at 0: {ghost}")
    say("keys", bool(ok), "; ".join(out))


# ---------------------------------------------------------------- the dice, and the part locks
def test_dice():
    """The dice core (app/db_dice.h, dicebox) keeps its promises: dicetest.c counts them."""
    ok, lines = dicetest()
    bad = [ln for ln in lines if ln.startswith("FAIL")]
    say("dice", ok and not bad, lines[-1] + (": " + "; ".join(bad) if bad else
        " (the same roll for the same question, fair chances, ranks that are a shuffle, thinning that only adds and comes back, variations held, a wanderer with no jumps, the finds)"))


def test_speaker():
    """The voice for the FM-1's built-in speaker (app/spk_voice.h, the jack empty) keeps its promises: spk_test.c
    counts them. The bank gives each groove and fill its trim on that speaker (pv_brk_t.spk_db10, -6 to +6 dB)."""
    ok, lines = spktest()
    bad = [ln for ln in lines if ln.startswith("FAIL")]
    trims = [b.spk_db10 for b in BANK]
    ok = ok and not bad and all(-60 <= t <= 60 for t in trims) and any(trims)
    say("speaker", ok, lines[-1] + (": " + "; ".join(bad) if bad else
        " (the curve as designed, the trim, no sample over the ceiling, the ceiling the caller sets, the limiter "
        "letting go, 64 samples late, no denormals in silence); the parts' trims on the speaker "
        f"{min(trims) / 10:+.1f} to {max(trims) / 10:+.1f} dB, " +
        ", ".join(f"{k.name} " + " ".join(f"{BANK[i].spk_db10 / 10:+.1f}" for i in k.sec) for k in KITS)))


def test_top():
    """The top the engine rebuilds over a section's cut (pv_brk_t.top, 4.2): on every groove the noise it adds is as
    loud as tools/prep_bank.py set it to be from the slices' codes (bank.json top_model_db, of the section as it plays,
    which made each slice's noise as loud as the recording's own top over the cut was there), and the sound under the
    cut is the sound without it. Over the cut alone, the engine's top against the recording's (top_db) is printed:
    where a part's cut sits near the noise's ceiling (AMEN B: 7.2 kHz, the ceiling 6.5) less of the noise lands over
    the cut. (That the same slice has the same top every time round is what reset, pattern, keys, odds and library
    hold: they play the bank with its tops.)"""
    info = json.load(open(FM1 + "/bank/bank.json"))["breaks"]
    bad, rows, worst, under = [], [], 0.0, 0.0
    for i in GROOVES:
        b = BANK[i]
        want, file_db = info[i]["top_model_db"], info[i]["top_db"]
        if not b.top_mode or want is None or not any(b.top):
            bad.append(f"{b.name} has no top")
            continue
        x = Run(start(i) + "wait 18b\n").mono
        y = Run(start(i) + "wait 18b\n", bank=NOTOP).mono
        n = min(len(x), len(y))
        a0 = int(2 * RATE * 60 / round(b.bpm10 / 10))       # (after the first two beats: PLAY's fade in)
        X = np.abs(np.fft.rfft(x[a0:n])) ** 2
        Y = np.abs(np.fft.rfft(y[a0:n])) ** 2
        D = np.abs(np.fft.rfft(x[a0:n] - y[a0:n])) ** 2       # the top alone: the two runs differ by it and nothing else
        f = np.fft.rfftfreq(n - a0, 1 / RATE)
        cut = 0.46 * b.rate
        got = 10 * np.log10(max(D.sum() / Y.sum(), 1e-12))
        over = 10 * np.log10(max(D[f >= cut].sum() / Y.sum(), 1e-12))
        low = abs(10 * np.log10(X[f < cut / 2].sum() / Y[f < cut / 2].sum()))
        worst, under = max(worst, abs(got - want)), max(under, low)
        rows.append(f"{b.name} {got:.1f}/{want:.1f} ({over - file_db:+.1f})")
        if abs(got - want) > 1.5:
            bad.append(f"{b.name}: its top {got:.1f} dB of the section, the bank says {want:.1f}")
        if low > 0.2:
            bad.append(f"{b.name}: under half the cut {low:.2f} dB from the sound without the top")
    say("top", not bad,
        f"{len(rows)} grooves: the rebuilt top within {worst:.2f} dB of what the bank's codes make it, the sound under "
        f"half the cut within {under:.2f} dB of the sound without it; dB of the section, engine/bank (over the cut "
        f"against the recording's own top there): " + ", ".join(rows) + ("; " + "; ".join(bad) if bad else ""))


def beat_table(r, key, lo, hi):
    """for the beats lo..hi-1 since PLAY (two steps each): was black key `key`'s effect on (1, 0; -1: it changed in the
    middle of the beat, or the beat is not there). Read from the third block of the beat on: a lock answers a beat one
    block after its step, as the ghost's keys do."""
    beats = r.t["steps"] // 2
    on = (r.t["pads_on"] >> key) & 1
    out = []
    for b in range(lo, hi):
        idx = np.nonzero((beats == b) & (r.t["run"] == 1))[0]
        v = on[idx[2:]] if len(idx) > 6 else np.array([0, 1])
        out.append(int(v[0]) if (v == v[0]).all() else -1)
    return out


def test_odds():
    """A part lock (K4 between its ends): the effect is on for two, four or six of every eight beats, more lock only
    adds beats, each pattern plays twice at least and DRIFT says how long it stays, the same seed plays it again, KEEP
    holds it, RESET starts it again, and what the screen is told (pv_lock_beats) is what happens."""
    out, ok = [], True
    beats = 64
    def sc(lv, seed=9, drift=60):
        return f"fx 1 KILL\nkset 1 FADE 0\nset DRIFT {drift}\nseed {seed}\nlock 1 {lv}\n"
    def go(lv, seed=9, extra="", drift=60):
        return Run(start(0, sc(lv, seed, drift)) + extra + f"wait {beats}b\n", block=128)
    runs = {lv: go(lv) for lv in (1, 2, 3)}
    tab = {lv: beat_table(runs[lv], 0, 0, beats) for lv in runs}
    counts = all(sum(tab[lv][p * 8:p * 8 + 8]) == 2 * lv and -1 not in tab[lv] for lv in tab for p in range(beats // 8))
    nested = all(a <= b <= c for a, b, c in zip(tab[1], tab[2], tab[3]))
    twice = all(tab[lv][p * 8:p * 8 + 8] == tab[lv][p * 8 + 8:p * 8 + 16] for lv in tab for p in range(0, beats // 8, 2))
    kinds = len({tuple(tab[2][p * 8:p * 8 + 8]) for p in range(0, beats // 8, 2)})
    # DRIFT: at 0 the pattern stays for good, at 100 none comes back
    t0, t100 = (beat_table(go(2, drift=d), 0, 0, beats) for d in (0, 100))
    stays = all(t0[p * 8:p * 8 + 8] == t0[:8] for p in range(beats // 8)) and sum(t0[:8]) == 4
    moves = sum(t100[p * 8:p * 8 + 8] != t100[p * 8 + 8:p * 8 + 16] for p in range(beats // 8 - 1))
    ok &= counts and nested and twice and kinds >= 2 and stays and moves >= beats // 8 - 2
    out.append(f"on for 2, 4 and 6 of every eight beats: {counts}; more lock only adds beats: {nested}; each pattern plays twice: {twice}, "
               f"{kinds} different ones in {beats // 16} at DRIFT 60; at DRIFT 0 it is the same {beats // 8} times: {stays}; at 100 it changed "
               f"{moves} times in {beats // 8 - 1}")
    # the ends: locked on is every beat, free is none
    ends = Run(start(0, "fx 1 KILL\nkset 1 FADE 0\nlock 1\n") + "wait 8b\nunlock\nwait 8b\nlock 1 0\nwait 8b\n", block=128)
    e = beat_table(ends, 0, 0, 24)
    full = e[:8] == [1] * 8 and e[9:] == [0] * 15
    ok &= full
    out.append(f"locked on is every beat and free is none: {full}")
    # the same seed plays it again, sample for sample; another seed has other beats
    again = go(2)
    other = beat_table(go(2, seed=10), 0, 0, beats)
    replay = np.array_equal(again.x, runs[2].x) and other != tab[2]
    ok &= replay
    out.append(f"the same seed is the same sound to the sample, another seed has other beats: {replay}")
    # the sound: silent (KILL) on the beats that are on, the kit's own on the others
    dry = Run(start(0) + f"wait {beats}b\n", block=128)
    spb = RATE * 60 / round(BANK[0].bpm10 / 10)
    heard = 0
    for b in range(1, beats):
        a, z = int(b * spb + 0.25 * spb), int((b + 1) * spb - 0.05 * spb)
        wet, ref = np.sqrt((runs[2].mono[a:z] ** 2).mean()), np.sqrt((dry.mono[a:z] ** 2).mean())
        heard += (wet < ref * 0.01) if tab[2][b] else (abs(db(wet) - db(ref)) < 0.5)
    ok &= heard == beats - 1
    out.append(f"the effect sounds on the beats that are on and not on the others: {heard} of {beats - 1}")
    # more lock and back again: the same beats as before
    r = Run(start(0, sc(2)) + "wait 16b\nlock 1 3\nwait 16b\nlock 1 2\nwait 32b\n", block=128)
    t = beat_table(r, 0, 0, beats)
    back = t[:16] == tab[2][:16] and t[17:32] == tab[3][17:32] and t[33:] == tab[2][33:]
    ok &= back
    out.append(f"turned up and back, the same beats are there: {back}")
    # KEEP holds the two bars it took, and they are taken across an edge at which the dice moved: the beats before the
    # edge stay as they were heard. Nothing moves under KEEP; free again, the dice go on from there
    plain = beat_table(go(2, extra="wait 16b\n"), 0, 0, 80)
    cyc = [tuple(plain[c * 8:c * 8 + 8]) for c in range(10)]
    e = next((c for c in range(2, 6) if cyc[c] != cyc[c - 1]), 2)
    last = 8 * e + 1                                         # the last beat of the two bars KEEP takes, pressed in step 16e + 3
    r = Run(start(0, sc(2)) + f"wait {16 * e + 3}e\nkeep\nwait 61e\nkeep\nwait 32b\n", block=128)
    t = beat_table(r, 0, 0, 8 * e + 64)
    held = all(t[b] == plain[last - ((last - b) % 8)] for b in range(last + 2, last + 30)) and cyc[e] != cyc[e - 1]
    after = [t[c * 8:c * 8 + 8] for c in range(e + 5, e + 8)]
    free = all(sum(c) == 4 and -1 not in c for c in after) and after[(e + 1) % 2] == after[(e + 1) % 2 + 1]
    ok &= held and free
    out.append(f"KEEP holds the pattern of its two bars, taken across an edge where the dice moved: {held}; free again, the dice go on, "
               f"four beats of eight and each pattern twice: {free}")
    # RESET: the scene's part lock from the top, to the sample
    scene = sc(2)
    a = Run(start(0, scene) + "wait 32b\n", block=128)
    b = Run(start(0, scene) + "wait 13b\nlock 1 3\nwait 3b\nmark here\nreset\nwait 32b\n", block=128)
    x = b.x[b.marks["here"]:]
    n = min(len(x), len(a.x))
    reset = n > 300000 and np.array_equal(x[:n], a.x[:n])
    ok &= reset
    out.append(f"RESET brings the scene's part lock back and starts its pattern again: {reset}")
    # what the screen is told is what happens
    r = Run(start(0, scene) + "wait 1e\n" + "".join(f"beats 1 p{i}\nwait 16b\n" for i in range(4)) + "unlock\nbeats 1 none\nwait 1b\n", block=128)
    t = beat_table(r, 0, 0, 64)
    told = 0
    for k in r.marks:
        name, mask, beat = k.split()
        if name == "none":
            told += int(mask) == 0
        else:
            i = int(name[1:])
            told += [int(mask) >> q & 1 for q in range(8)] == t[i * 16:i * 16 + 8] and int(beat) == 0
    ok &= told == 5
    out.append(f"pv_lock_beats says which beats, and which one it is at: {told} of 5")
    # stopped: the beats are counted on the clock that never stops
    r = Run(start(0, scene) + "wait 4b\nstop\nkey 5 down\nwait 32b\n", block=128)
    on = ((r.t["pads_on"] & 1)[r.t["run"] == 0]).astype(float)
    share = float(on.mean()) if len(on) else 0.0
    ok &= 0.4 < share < 0.6
    out.append(f"stopped, it still comes and goes: on {share * 100:.0f} % of the time at 50 %")
    # scenes a version with fewer numbers kept (3.1: 68 a scene; 3.2 and 3.3: 70) grow in place
    grown = True
    try:
        Run("grow 68\ngrow 70\n")
    except RuntimeError:
        grown = False
    ok &= grown
    out.append(f"the scenes of 3.1 and of 3.3 grow into this version's in place: {grown}")
    say("odds", bool(ok), "; ".join(out))


def test_lock_rest():
    """Stopped is silent: a lock on an effect that sounds by itself (the rolls, NOISE) rests while the break stands and no
    slice is held. Under a slice played by hand it is there, and PLAY brings it back."""
    def loud(r, a, b=None):
        x = r.mono[r.marks[a]:r.marks[b] if b else None]
        return float(np.abs(x).max()) if len(x) else 0.0
    out, ok = [], True
    for fx in ("ROLL", "BOUNCE", "BUILD", "NOISE"):
        r = Run(start(0, f"set GHOST 0\nfx 1 {fx}\nlock 1\n") + "wait 4b\nstop\nwait 4b\nmark rest\nwait 8b\nkey 5 down\nmark held\n"
                "wait 4b\nkey 5 up\nwait 4b\nmark let\nwait 4b\nplay\nwait 1b\nmark again\nwait 4b\n", block=64)
        rest, held, let, again = loud(r, "rest", "held"), loud(r, "held", "let"), loud(r, "let", "again") , loud(r, "again")
        let = float(np.abs(r.mono[r.marks["let"]:r.marks["let"] + int(3 * RATE * 60 / 165)]).max())
        on = (r.t["pads_on"] & 1) != 0
        fr = r.t["frame"]
        back = bool(on[fr >= r.marks["again"]].all())
        good = rest < 0.002 and let < 0.002 and held > 0.05 and again > 0.05 and back
        ok &= good
        out.append(f"{fx} {rest:.3f}, a slice held {held:.2f}, let go {let:.3f}, PLAY {again:.2f}")
    say("lock_rest", ok, "stopped with it locked on, the loudest sample: " + "; ".join(out))


# ---------------------------------------------------------------- levels
def db(v):
    return 20 * np.log10(max(v, 1e-9))


def test_levels():
    """Nothing clips, no groove's hits are far louder or quieter than another's, and DRIVE keeps the loudness. A groove's
    loudness is measured as the bank's tool sets it: over its loud parts (50 ms frames within 20 dB of its loudest), so
    a groove with long rests is not called quiet for its rests."""
    rows, ok = [], True
    fr = int(RATE * 0.05)
    for i in GROOVES:
        b = BANK[i]
        r = Run(sel(i) + "set GHOST 0\nstore\nreset\nplay\nwait 16b\n")
        f = np.sqrt(np.mean(r.mono[:len(r.mono) // fr * fr].reshape(-1, fr) ** 2, axis=1) + 1e-12)
        pk, rms = np.abs(r.x).max(), np.sqrt(np.mean(f[f > f.max() * 0.1] ** 2))
        rows.append((b.name, db(pk), db(rms)))
        ok &= pk <= 0.98 and -17 < db(rms) < -10 and abs(r.x.mean()) < 0.01
    spread = max(r[2] for r in rows) - min(r[2] for r in rows)
    dr = []
    for d in (0, 20, 50, 100):
        r = Run(f"set GHOST 0\nset DRIVE {d}\nstore\nreset\nplay\nwait 16b\n")
        dr.append((d, db(np.sqrt((r.x ** 2).mean())), np.abs(r.x).max()))
    drive_ok = max(v for _, v, _ in dr) - min(v for _, v, _ in dr) < 4.0 and all(p <= 0.98 for _, _, p in dr)
    # everything at once: the whole library, eleven effects at a time, locked on, with the ghost all in
    names = [e["name"] for e in library() if e["name"] not in ("STOP", "KILL")]
    wild_pk, wild_ok = 0.0, True
    for i in range(0, len(names), 10):
        part = names[i:i + 10]
        wild = Run("set GHOST 100\nset DRIVE 100\nset AGE 100\nseed 2\n" + "".join(f"fx {k + 1} {p}\n" for k, p in enumerate(part)) + "store\nreset\nplay\n"
                   + "".join(f"lock {k + 1}\n" for k in range(len(part))) + "wait 32b\n")
        wild_ok &= bool(np.isfinite(wild.x).all()) and np.abs(wild.x).max() <= 0.98
        wild_pk = max(wild_pk, float(np.abs(wild.x).max()))
    say("levels", bool(ok and spread < 4 and drive_ok and wild_ok),
        f"{len(rows)} grooves {min(r[2] for r in rows):.1f} to {max(r[2] for r in rows):.1f} dB RMS over their loud parts, peaks to {max(r[1] for r in rows):.1f} dB; "
        f"DRIVE 0/20/50/100: " + "/".join(f"{v:.1f}" for _, v, _ in dr) + f" dB; the whole library locked on, ten effects at a time, peaks at {db(wild_pk):.1f} dB")


# ---------------------------------------------------------------- the tape loop
def test_tape():
    """REC grabs the bars just played; the loop is what was heard; it never drifts from the beat, whatever the tempo
    does; a second REC adds a layer; a wipe empties it."""
    b = BANK[0]
    r = Run(start(0, "set BARS 0\nset TLEVEL 82\n") + "wait 8b\nmark rec\ntape\nwait 1b\nstop\nwait 1b\nmark loop\nwait 8b\nmark wiped\nwipe\nwait 4b\n", block=64)
    spb = RATE * 60 / round(b.bpm10 / 10)
    bar = int(round(4 * spb))
    f_rec = r.marks["rec"]
    played = r.mono[f_rec - bar:f_rec]
    f_loop = r.marks["loop"]
    k = (f_loop - f_rec) // bar + 1                          # the loop began again at the grab; a bar on, it says the same
    seg = r.mono[f_rec + k * bar:f_rec + (k + 1) * bar]
    lag = max(range(-40, 41), key=lambda d: corr(seg[2000:-2000], played[2000 + d:len(played) - 2000 + d]))
    c = corr(seg[2000:-2000], played[2000 + lag:len(played) - 2000 + lag])
    after = r.x[r.marks["wiped"] + 4000:]
    # drift: a loop grabbed at an awkward tempo, then two tempo jumps and back; two bars are allowed for settling
    d = Run("set GHOST 0\nset TEMPO 171\nset BARS 0\nset SWING 40\nstore\nreset\nplay\nwait 6.3b\ntape\nwait 120b\nmark j1\nset TEMPO 97\nwait 40b\n"
            "mark j2\nset TEMPO 233\nwait 80b\nmark j3\nset TEMPO 171\nwait 60b\n", block=32)
    t = d.t
    on = np.flatnonzero((np.diff(t["steps"]) != 0) & (t["steps"][1:] % 8 == 0) & (t["tape"][1:] == 2)) + 1
    pos = t["tape_pos"][on].astype(float) / 65535.0
    off = (pos - pos[2] + 0.5) % 1.0 - 0.5                   # where the loop is on each bar's one, against the first
    ms = off * 4 * 60 / 171 * 1000
    jumps = [np.searchsorted(t["frame"][on], d.marks[m]) for m in ("j1", "j2", "j3")]
    settled = np.ones(len(on), bool)
    settled[:2] = False
    for j in jumps:
        settled[j:j + 3] = False
    worst = np.abs(ms[settled]).max()
    # a layer: silence the break, play one slice into an ADD pass, and it is in the loop afterwards
    ly = Run(start(0, "set BARS 0\n") + "wait 8b\ntape\nwait 4b\nstop\nwait 4b\nmark quiet\nwait 4b\ntape\nkey 3 down\nwait 1b\nkey 3 up\nwait 4b\nmark layered\nwait 4b\n", block=64)
    q, la = ly.marks["quiet"], ly.marks["layered"]
    before, later = ly.mono[q:q + bar], ly.mono[la:la + bar]
    grew = np.sqrt((later ** 2).mean()) / np.sqrt((before ** 2).mean())
    say("tape", c > 0.8 and (r.t["tape"] == 2).any() and np.abs(after).max() < 1e-4 and worst < 1.5 and len(on) > 60 and grew > 1.03,
        f"the loop matches the bar it grabbed (match {c:.2f}); over {len(on)} bars, with swing and three tempo jumps, it stays within {worst:.2f} ms of the beat; "
        f"a layer makes it {20 * np.log10(grew):.1f} dB fuller; wiped: silence")


# ---------------------------------------------------------------- scenes land on the bar
def test_scene():
    r = Run(start(0) + "wait 5b\nset KIT 3\nset TEMPO 140\nstore\nset KIT 0\nset TEMPO 165\nscene\nwait 12b\n", block=64)
    t = r.t
    k = np.flatnonzero(np.diff(t["scene_gen"]) != 0)
    k = k[-1] + 1
    on_bar = t["steps"][k] % 8 == 0 and t["steps"][k - 1] != t["steps"][k]
    say("scene", bool(on_bar and t["kit"][k + 2] == 3), f"asked for at beat 5, landed on step {int(t['steps'][k])} (a bar's first step), kit {int(t['kit'][k + 2]) + 1}")


# ---------------------------------------------------------------- a kit's sections and its fill
def new_steps(t):
    """the trace's rows in which a new step began"""
    return np.flatnonzero(np.diff(t["steps"]) != 0) + 1


def all_steps(t):
    """the same, and the row PLAY began in: there the first step starts, and the count of steps says 0 as before it"""
    go = np.flatnonzero(np.diff(np.concatenate([[0], t["run"]])) > 0)
    return np.concatenate([go[:1], new_steps(t)]) if len(go) and t["steps"][go[0]] == 0 else new_steps(t)


def step_brk(t, lo, hi):
    """which section each of the steps lo..hi-1 played: the one its reader was in, three blocks into the step"""
    ks = new_steps(t)
    return {int(t["steps"][k]): int(t["brk"][k + 3]) for k in ks if lo <= t["steps"][k] < hi}


def test_sections():
    """A kit's grooves. SECTION and KIT change on the next eighth note and in place (no step lost, the bar's own step),
    the sound is the new groove at the playhead, a kit with fewer grooves takes its last, a one-bar groove plays twice
    in the two bars, and the ghost's cuts to another groove stay inside the kit."""
    big = max(KITS, key=lambda k: k.nsec)                  # the kit with the most grooves (three, or four)
    small = next(k for k in KITS if k.nsec == 2)
    r = Run(start(big.sec[0]) + "wait 2.3b\nset SECT 1\nwait 3.9b\nset SECT 2\nwait 5.1b\n" + ("set SECT 3\n" if big.nsec > 3 else "")
            + f"wait 9b\nset KIT {small.index}\nwait 4.1b\n", block=32, bank=NOTOP)
    t = r.t
    ch = np.flatnonzero((np.diff(t["sect"]) != 0) | (np.diff(t["kit"]) != 0)) + 1
    landed = [(int(t["steps"][k]), int(t["kit"][k]), int(t["sect"][k])) for k in ch]
    # asked for in steps 4, 12, (22) and 40: each is there on the step after, and the kit of two grooves takes its last
    want = [(5, big.index, 1), (13, big.index, 2)] + ([(23, big.index, 3)] if big.nsec > 3 else []) + [(41, small.index, 1)]
    in_place = all(t["steps"][k] == t["steps"][k - 1] + 1 and t["base_slice"][k] == t["steps"][k] % 16 for k in ch)
    plays = step_brk(t, 0, 10 ** 9)
    right = all(b == KITS[int(t["kit"][k])].sec[int(t["sect"][k])] for k in new_steps(t)[:-1] for b in [plays[int(t["steps"][k])]])
    ok, bad, jump, _, worst = follow(r)
    off_at = list(OFF)
    # the one-bar groove: the playhead crosses the screen once in two bars, and the second bar is the first again
    ones = [i for k in KITS for i in k.sec if BANK[i].beats == 4]
    if ones:
        one = ones[0]
        d = Run(start(one) + "wait 16b\n", block=32)
    else:                                 # no one-bar groove in the bank just now: the AMEN's fill is its groove A in a copy
        one = KITS[0].fill[0]
        blob = bytearray(open(BANKFILE, "rb").read())
        blob[16 + 256 * len(BANK) + 14] = one
        d = Run(DRY + f"set KIT 0\nset SECT 0\nset TEMPO {round(BANK[one].bpm10 / 10)}\nstore\nreset\nplay\nwait 16b\n",
                block=32, bank=bytes(blob))
    ks = new_steps(d.t)
    ks = ks[d.t["steps"][ks] < 32]
    grid = max(abs(float(d.t["head"][k]) / 65535.0 - (d.t["steps"][k] % 16) / 16.0) for k in ks)
    f8, f16 = (int(d.t["frame"][ks[d.t["steps"][ks] == s][0]]) for s in (8, 16))
    bar = f16 - f8
    twice = max(corr(d.mono[f8:f16], d.mono[f16 + lag:f16 + lag + bar]) for lag in range(-40, 41))
    # the ghost all in: every section it reads is one of the kit's own, and it does go to another
    amen = KITS[0]
    g = Run(start(amen.sec[0], "set GHOST 100\nset COLORS 0\nseed 5\n") + "wait 128b\n")
    seen = set(int(b) for b in g.t["brk"][g.t["slice"] >= 0])
    inside = seen <= set(amen.sec + amen.fill) and len(seen) > 1
    say("sections", landed == want and in_place and right and bad == 0 and ok > 3000 and grid < 0.03 and twice > 0.98 and inside,
        f"asked for in the middle of a step, SECTION {', '.join('BCD'[:big.nsec - 1])} and another KIT each landed on the next step, in place: {landed == want and in_place}; "
        f"every step played the groove shown: {right}; {ok} windows at the playhead, {bad} off (worst match {worst:.2f}); "
        f"a one-bar groove's playhead is within {100 * grid:.1f} % of its place across two bars and the second bar is the first again (match {twice:.3f}); "
        f"the ghost all in read {len(seen)} of the kit's {len(amen.sec) + len(amen.fill)} sections and none of another kit's: {inside}"
        + (f"; off: {'; '.join(off_at[:4])}" if off_at else ""))


def test_fill():
    """FILL. Tapped: the kit's fill from the next eighth note to the bar line, the groove back in place. Held: bar after
    bar, a kit's two fills in turn, to the bar line after the hand lets go. A SECTION asked for meanwhile comes in at
    that bar line. The sound is the fill at the playhead. A kit with no fill: the ghost goes all in while it is held."""
    kit = KITS[0]
    a, b, fl = kit.sec[0], kit.sec[1], kit.fill[0]
    # tapped in step 18 (the bar's third), for less than a step
    r = Run(start(a) + "wait 9.3b\nfill on\nwait 0.1b\nfill off\nwait 6.6b\n", block=32, bank=NOTOP)
    p = step_brk(r.t, 0, 32)
    tapped = all(p[s] == (fl if 19 <= s < 24 else a) for s in p) and set(range(1, 31)) <= set(p)
    ks = new_steps(r.t)
    place = all(r.t["base_slice"][k] == r.t["steps"][k] % 16 for k in ks)
    ok, bad, jump, _, worst = follow(r)
    in_fill = int(((r.t["brk"] == fl) & (r.t["slice"] >= 0)).sum())
    # held from step 18 to step 30: to the bar line at 32
    h = Run(start(a) + "wait 9.3b\nfill on\nwait 6b\nfill off\nwait 4.7b\n", block=32)
    p = step_brk(h.t, 0, 40)
    held = all(p[s] == (fl if 19 <= s < 32 else a) for s in p) and set(range(1, 39)) <= set(p)
    # a kit with two fills (the bank has none just now: a second one is written into a copy of it)
    other = next(k.fill[0] for k in KITS[1:] if k.nfill)
    blob = bytearray(open(BANKFILE, "rb").read())
    rec = 16 + 256 * len(BANK) + 24 * kit.index
    blob[rec + 13], blob[rec + 19] = 2, other
    w = Run(start(a) + "wait 7.3b\nfill on\nwait 12b\nfill off\nwait 4.7b\n", block=32, bank=bytes(blob))
    p = step_brk(w.t, 0, 48)
    turn = all(p[s] == (a if s < 15 or s >= 40 else fl if s < 16 or 24 <= s < 32 else other) for s in p) and set(range(1, 47)) <= set(p)
    # SECTION B asked for inside a tapped fill: it waits for the bar line
    q = Run(start(a) + "wait 9.3b\nfill on\nwait 0.1b\nfill off\nwait 0.6b\nset SECT 1\nwait 6b\n", block=32)
    p = step_brk(q.t, 0, 32)
    waits = all(p[s] == (a if s < 19 else fl if s < 24 else b) for s in p) and set(range(1, 31)) <= set(p)
    k24 = new_steps(q.t)[24 - 1]
    waits &= bool(q.t["steps"][k24] == 24 and q.t["sect"][k24 - 1] == 0 and q.t["sect"][k24] == 1 and q.t["base_slice"][k24] == 8)
    # a kit with no fill
    none = next(k for k in KITS if not k.nfill)
    n = Run(start(none.sec[0]) + "wait 8b\nmark on\nfill on\nwait 16b\nmark off\nfill off\nwait 1b\nmark after\nwait 7b\n")
    ks = new_steps(n.t)
    busy = (n.t["pads_ghost"][ks] != 0) | (n.t["ghost_slice"][ks] >= 0)
    fr = n.t["frame"][ks]
    during = busy[(fr > n.marks["on"]) & (fr <= n.marks["off"])].mean()
    outside = busy[(fr <= n.marks["on"]) | (fr > n.marks["after"])].mean()
    stays = set(int(v) for v in n.t["brk"]) <= set(none.sec)
    say("fill", tapped and place and bad == 0 and in_fill > 500 and held and turn and waits and during > 0.5 and outside == 0 and stays,
        f"tapped in a bar's third step, the fill played steps 4 to 8 and the groove came back in place: {tapped and place}; "
        f"the sound is at the playhead through it ({ok} windows, {bad} off, {in_fill} blocks in the fill); held, it played to the bar line after the hand let go: {held}; "
        f"two fills take turns, bar by bar: {turn}; SECTION B asked for inside a fill came in at the bar line: {waits}; "
        f"a kit with no fill: the ghost touched {100 * during:.0f} % of the steps while FILL was held and none before or after: {outside == 0 and stays}")


# ---------------------------------------------------------------- any block size
# ---------------------------------------------------------------- the rules
M32 = 0xFFFFFFFF


def dice_mix(x):
    """db_dice.h, written again here: the rules' models roll the engine's dice"""
    x ^= x >> 16
    x = (x * 0x85EBCA6B) & M32
    x ^= x >> 13
    x = (x * 0xC2B2AE35) & M32
    return x ^ (x >> 16)


def dice_lane(seed, lane):
    return dice_mix(seed ^ ((lane * 0x9E3779B9 + 0x7F4A7C15) & M32))


def dice_roll(lane, a, b):
    return dice_mix(dice_mix(lane ^ ((a * 0x9E3779B1 + 0x3C6EF372) & M32)) ^ ((b * 0x85EBCA77 + 0x165667B1) & M32))


def dice_u16(lane, a, b):
    return dice_roll(lane, a, b) >> 16


def dice_pick(lane, a, b, n):
    return (dice_u16(lane, a, b) * n) >> 16


def dice_rank(lane, a, i, n):
    mine = dice_roll(lane, a, i)
    return sum(o > mine or (o == mine and j < i) for j in range(n) for o in [dice_roll(lane, a, j)])


def rule_p(pct):
    """a chance in per cent as the engine hands it to the dice: of 65536, in single precision"""
    p = np.float32(pct) * np.float32(0.01)
    return 0 if p <= 0 else 65536 if p >= 1 else int(p * np.float32(65536.0))


def step_rows(r):
    """what each step was, three blocks into it: step -> (the slice sounding, its section, the rule's mark, the times it plays)"""
    t = r.t
    return {int(t["steps"][k]): (int(t["slice"][k + 3]), int(t["brk"][k + 3]), int(t["dice"][k + 3]), int(t["rat"][k + 3]))
            for k in all_steps(t) if k + 3 < len(t["steps"])}


def kept_rows(row):
    """step_rows as KEEP keeps them: a rest starts nothing and lets the slice before it run on, so in a rest only the
    rest itself is the pattern's (the two bars' first step may run on from a step outside them)"""
    return {g: (-1, -1) + v[2:] if v[2] == PV_DICE_REST else v for g, v in row.items()}


def rule_run(fx, sets="", brk=0, bars=8, seed=7, extra="", head=""):
    """the rule locked on the first key from the first step on: (the run, a row a step: step, slice, section, dice, rat)"""
    ks = "".join(f"kset 1 {k} {v}\n" for k, v in (sets.items() if isinstance(sets, dict) else []))
    r = Run(DRY + "set DRIFT 0\n" + sel(brk) + f"seed {seed}\nfx 1 {fx}\n{ks}lock 1\n{extra}store\nreset\n{head}play\nwait {bars * 4}b\n",
            block=32, bank=NOTOP)
    row = step_rows(r)
    rows = [(g,) + row[g] for g in range(bars * 8)]
    return r, rows


def test_rules():
    """JAM, WALK, MARKOV, EUCLID, LIFE and CHAOS: each plays what its rule says (three of them against the rule written
    again here), the same dice give the same pattern and other dice another, the pattern comes round, the sound is at
    the playhead and as loud as the groove, KEEP keeps it and the ghost may reach for it."""
    bad = []
    amen = KITS[0]
    b0 = BANK[amen.sec[0]]
    drum = [i for i in range(16) if b0.kind[i] in (1, 2)]

    # JAM: the same place in another groove, by the dice, a window at a time
    for size, reach, chance in ((1, 1, 40), (0, 0, 100), (2, 2, 70), (3, 1, 0)):
        _, rows = rule_run("JAM", dict(CHANCE=chance, REACH=["NEXT", "ANY", "FILLS"].index(["NEXT", "ANY", "FILLS"][reach]), SIZE=size))
        n = amen.nsec + (amen.nfill if reach == 2 else 0)
        for g, sl, bk, dice, _ in rows:
            w = (g & 31) // (1 << size)
            lane = dice_lane(7, 0x4A414D20)
            want = amen.sec[0]
            if dice_u16(lane, 1 << size, w) < rule_p(chance):
                pick = 1 % amen.nsec if reach == 0 else dice_pick(lane, (1 << size) + 16, w, n - 1)
                if reach and pick >= 0:
                    pick += 1
                want = amen.sec[pick] if pick < amen.nsec else amen.fill[pick - amen.nsec]
            if (sl, bk) != (g % 16, want) or (dice == 1) != (bk != amen.sec[0]):
                bad.append(f"JAM size {size} reach {reach} chance {chance}: step {g} played slice {sl} of section {bk}, the rule says {g % 16} of {want}")
                break
    # EUCLID: HITS over STEPS, each the groove's next kick or snare; the steps between start nothing
    for hits, steps, turn in ((5, 8, 0), (3, 8, 0), (7, 16, 3), (4, 7, 1), (16, 16, 0), (1, 5, 0)):
        _, rows = rule_run("EUCLID", dict(HITS=hits, STEPS=steps, TURN=turn))
        k = 0
        last = None
        for g, sl, bk, dice, _ in rows:
            if g % 32 == 0:
                k = 0
            p = (g + steps - turn % steps) % steps
            hit = (p * min(hits, steps)) % steps < min(hits, steps)
            if hit:
                last = drum[k % len(drum)]
                k += 1
            ok = sl == last if last is not None else True
            if not ok or (not hit and dice != 2):
                bad.append(f"EUCLID {hits} over {steps} turned {turn}: step {g} sounds slice {sl} (mark {dice}), the rule says {last}{'' if hit else ', nothing new'}")
                break
    # LIFE: the colony, a generation every RATE, a live cell's step twice
    for rule_i, start_pct, rate_i in ((3, 25, 1), (0, 50, 0), (2, 0, 1), (5, 40, 2), (4, 100, 3)):
        _, rows = rule_run("LIFE", dict(RULE=rule_i, START=start_pct, RATE=rate_i), bars=16)
        rule = [30, 54, 90, 110, 150, 184][rule_i]
        n = 1 + int(start_pct * 0.01 * 15.0 + 0.5)
        lane = dice_lane(7, 0x4C494645)

        def first():
            return sum(1 << i for i in range(16) if dice_rank(lane, 0, i, 16) < n)

        cells = first()
        for g, sl, bk, _, rat in rows:
            if g and g % (16 >> rate_i) == 0:             # (the colony it starts with is heard first)
                nx = 0
                for i in range(16):
                    nb = ((cells >> ((i + 15) % 16)) & 1) << 2 | ((cells >> i) & 1) << 1 | ((cells >> ((i + 1) % 16)) & 1)
                    nx |= ((rule >> nb) & 1) << i
                cells = first() if nx in (0, 0xFFFF, cells) else nx
            want = 2 if (cells >> (g % 16)) & 1 and b0.kind[g % 16] != 0 else 0
            if rat != want or sl != g % 16:
                bad.append(f"LIFE rule {rule} start {start_pct} rate {rate_i}: step {g} is played {rat or 1} times, the colony says {want or 1}")
                break
    # WALK: whole STEPs from its place, never past RANGE, home at every fourth bar
    for step_i, range_i in ((1, 1), (0, 0), (2, 2), (0, 2)):
        _, rows = rule_run("WALK", dict(STEP=step_i, RANGE=range_i, PULL=30), extra="press 1 127\n")
        st, rg = (1, 2, 4)[step_i], max((2, 4, 8)[range_i], (1, 2, 4)[step_i])
        offs = [((sl - g + 8) % 16) - 8 for g, sl, _, _, _ in rows]
        if any(o % st for o in offs) or max(abs(o) for o in offs) > rg or any(offs[i] for i in range(0, len(offs), 32)) or \
                not any(offs) or any(bk != amen.sec[0] for _, _, bk, _, _ in rows):
            bad.append(f"WALK step {st} range {rg}: it strays by {sorted(set(offs))}")
    # MARKOV: at WILD 0 the groove; wilder, another line of the same drums, never a hole where a hit was
    _, tame = rule_run("MARKOV", dict(WILD=0))
    _, wild = rule_run("MARKOV", dict(WILD=100, LOOP=1))
    if any(sl != g % 16 for g, sl, _, _, _ in tame):
        bad.append("MARKOV at WILD 0 is not the groove")
    moved = sum(sl != g % 16 for g, sl, _, _, _ in wild)
    holes = sum(b0.kind[sl] == 0 and b0.kind[g % 16] != 0 for g, sl, _, _, _ in wild)
    if moved < len(wild) // 5 or holes:
        bad.append(f"MARKOV at WILD 100 moves {moved} of {len(wild)} steps and leaves {holes} holes")
    # CHAOS: one place, then two, then no pattern; always inside its span
    per = {}
    for c in (0, 30, 100):
        _, rows = rule_run("CHAOS", dict(CHAOS=c, SPAN=2, SIZE=0), bars=16)
        offs = [sl - (g % 16 & ~7) for g, sl, _, _, _ in rows]
        if any(not 0 <= o <= 8 for o in offs):                # (a rest's stand-in may be the slice after the span's last)
            bad.append(f"CHAOS {c} leaves its span: {sorted(set(offs))}")
        tail = offs[64:]
        per[c] = next((p for p in (1, 2, 4, 8, 16) if all(tail[i] == tail[i + p] for i in range(len(tail) - p))), 0)
    if per[0] != 1 or per[30] != 2 or per[100] != 0:
        bad.append(f"CHAOS at 0, 30 and 100 repeats every {per[0]}, {per[30]} and {per[100]} steps (1, 2 and never are meant)")

    # every rule: a pattern of four bars (EUCLID: of its STEPS), the same dice the same, other dice another
    table = {}
    for fx in ("JAM", "WALK", "MARKOV", "EUCLID", "LIFE", "CHAOS"):
        r, rows = rule_run(fx, bars=16)
        _, again = rule_run(fx, bars=16)
        _, other = rule_run(fx, bars=16, seed=8)
        table[fx] = (r, rows)
        acts = sum(d != 0 or rat != 0 for _, _, _, d, rat in rows)
        if rows != again:
            bad.append(f"{fx}: the same dice, another pattern")
        if fx not in ("EUCLID", "CHAOS") and [x[1:] for x in rows] == [x[1:] for x in other]:
            bad.append(f"{fx}: other dice, the same pattern")
        if fx in ("JAM", "WALK", "MARKOV") and [x[1:] for x in rows[32:64]] != [x[1:] for x in rows[64:96]]:
            bad.append(f"{fx}: bars 5 to 8 are not bars 9 to 12")
        if not acts:
            bad.append(f"{fx}: it changes nothing")
    # the sound: at the playhead, as loud as the groove, never a gap
    plain = Run(start(amen.sec[0]) + "wait 64b\n", block=32, bank=NOTOP)
    ref = rms_db(plain.mono)
    lv, share = {}, {}
    for fx, (r, rows) in table.items():
        ok, off, jump, _, worst = follow(r)
        lv[fx] = rms_db(r.mono) - ref
        n = len(r.mono) // 441
        env = np.abs(r.mono[:n * 441]).reshape(n, 441).max(axis=1)
        gaps = int((env[50:] < 0.002).sum())
        share[fx] = ok / max(1, ok + off)                     # (the windows off: a new start's first 3 ms, two readers crossing)
        if share[fx] < 0.995 or ok < 2000 or abs(lv[fx]) > 4.0 or gaps or np.abs(r.x).max() > 0.98:
            bad.append(f"{fx}: {off} windows off the playhead of {ok + off} (worst {worst:.2f}), {lv[fx]:+.1f} dB on the groove, {gaps} gaps of 10 ms")
    # KEEP keeps what a rule played while a finger had it (its places, EUCLID's rests, LIFE's ratchets): the two bars
    # before KEEP come round again, step for step, with the finger gone and no new roll
    for fx, sets in (("CHAOS", "kset 1 CHAOS 100\n"), ("EUCLID", ""), ("LIFE", "kset 1 START 40\n"), ("JAM", "kset 1 CHANCE 60\n"), ("MARKOV", "")):
        r = Run(start(amen.sec[0], f"seed 7\nfx 1 {fx}\n{sets}") + "wait 4b\npad 1 down 127\nwait 8.2b\nkeep\npad 1 up\nwait 32b\n", block=32)
        row = kept_rows(step_rows(r))
        played = {g % 16: row[g] for g in range(9, 25)}                 # KEEP came in step 24: steps 9 to 24 are the pattern
        acts = sum(v[2] != 0 or v[3] != 0 for v in played.values())
        wrong = [g for g in range(26, 86) if row[g] != played[g % 16]]
        if wrong or acts < 3:
            bad.append(f"KEEP and {fx}: of the two bars kept the rule acted in {acts} steps; later steps {wrong[:6]} are not what was kept")
    # a rule that is locked stays on over a kept pattern and its two bars go round too; FX lets it go, and the groove is back
    sec0 = amen.sec[0]
    for fx, sets in (("JAM", "kset 1 CHANCE 60\n"), ("WALK", ""), ("MARKOV", ""), ("EUCLID", ""), ("LIFE", "kset 1 START 40\n"), ("CHAOS", "kset 1 CHAOS 100\n")):
        r = Run(start(sec0, f"seed 7\nfx 1 {fx}\n{sets}lock 1\n") + "wait 12.2b\nkeep\nwait 24b\nunlock\nwait 8b\n", block=32)
        row = kept_rows(step_rows(r))
        played = {g % 16: row[g] for g in range(9, 25)}
        acts = sum(v[2] != 0 or v[3] != 0 for v in played.values())
        wrong = [g for g in range(25, 70) if row[g] != played[g % 16]]
        free = [g for g in range(76, 86) if row[g] != (g % 16, sec0, 0, 0)]
        if wrong or free or acts < 3:
            bad.append(f"KEEP and {fx} locked: the rule acted in {acts} of the steps kept; steps {wrong[:6]} are not what was kept; unlocked, steps {free[:6]} are not the groove")
    # ... and it still answers its knobs there
    r = Run(start(sec0, "seed 7\nfx 1 JAM\nkset 1 CHANCE 100\nlock 1\n") + "wait 12.2b\nkeep\nwait 8b\nkset 1 CHANCE 0\nwait 8b\n", block=32)
    row = step_rows(r)
    if any(row[g][1] == sec0 for g in range(26, 40)) or any(row[g][1] != sec0 for g in range(44, 56)):
        bad.append("a locked rule's knob turned under KEEP changes nothing")
    # a part lock's rule plays on the lock's beats, from each beat's first step, and not between them
    ref = Run(start(sec0, "fx 1 KILL\nkset 1 FADE 0\nseed 9\nlock 1 2\n") + "wait 32b\n", block=128)
    tab = beat_table(ref, 0, 0, 32)
    r = Run(start(sec0, "fx 1 JAM\nkset 1 CHANCE 100\nkset 1 SIZE 0\nseed 9\nlock 1 2\n") + "wait 32b\n", block=32)
    row = step_rows(r)
    wrong = [g for g in range(62) if (row[g][1] != sec0) != (tab[g // 2] == 1)]
    if wrong or sum(tab) != 16:
        bad.append(f"a part lock's rule: steps {wrong[:8]} are not on the lock's beats ({sum(tab)} of 32 beats on)")
    g = Run(start(amen.sec[0], "set GHOST 100\nset ROLLS 100\nset CUTS 0\nset WARPS 0\nset COLORS 0\nseed 9\nfx 1 JAM\nfx 2 EUCLID\nfx 3 LIFE\n") + "wait 128b\n")
    thrown = int(np.bitwise_or.reduce(g.t["pads_ghost"])) & 7
    if thrown != 7:
        bad.append(f"the ghost reached for keys {thrown:03b} of JAM, EUCLID and LIFE")
    say("rules", not bad,
        "JAM, EUCLID and LIFE play step for step what the rule written again in the test says; WALK keeps to its steps and its range and is home "
        "every fourth bar; MARKOV at WILD 0 is the groove and at 100 moves " + f"{moved} of {len(wild)} steps with no hole; CHAOS repeats every step at 0, "
        "every second at 30 and never at 100; the same dice give the same pattern; the sound is at the playhead ("
        + f"{100 * min(share.values()):.2f} % of the windows at least) and within {max(abs(v) for v in lv.values()):.1f} dB of the groove, with no gap; "
        "KEEP keeps what a finger's rule played, loops a locked rule's two bars and lets it go when the lock does; a part lock's rule "
        "plays on the lock's beats only; the ghost reaches for a rule"
        + ("; " + "; ".join(bad) if bad else ""))


# ---------------------------------------------------------------- the pattern: PHRASE, DRIFT, PATTERN, HUMAN
def ghost_rows(r, nsteps):
    """what the ghost did at each of the first nsteps steps: the slice it cut to (-1 none), the section that sounded, the
    keys it held (a key answers one block after its step)"""
    t = r.t
    ks = all_steps(t)
    rows = {}
    for a, b in zip(ks[:-1], ks[1:]):
        pg = 0
        for v in t["pads_ghost"][a + 1:b + 1]:
            pg |= int(v)
        rows[int(t["steps"][a])] = (int(t["ghost_slice"][a:b].max()), int(t["brk"][min(a + 3, b - 1)]), pg)
    return [rows.get(g) for g in range(nsteps)]


def parts(rows):
    """the rows in parts of two bars"""
    return [tuple(rows[i * 16:(i + 1) * 16]) for i in range(len(rows) // 16)]


def test_pattern():
    """What plays by chance is a pattern that comes round. PHRASE is how long it is. DRIFT is how fast it moves on: at
    0 never, between a part at a time and each change heard twice, at 100 nothing comes back. PATTERN names the dice,
    whatever PLAY rolled. HUMAN softens played hits and changes none. RESET and PLAY start a pattern from the top. The
    rules go by the same phrase and the same drift."""
    out, ok = [], True
    bars = 48
    def go(extra="", seed=11, bars=bars, play="seed"):
        r = Run(start(0, f"set GHOST 80\nset COLORS 50\n{extra}{play} {seed}\n") + f"wait {bars * 4 + 1}b\n", block=64)
        return r, parts(ghost_rows(r, bars * 8))
    # PHRASE, with DRIFT at 0: the ghost's two, four, eight or sixteen bars come round, and nothing shorter does
    rounds = []
    for ph in range(4):
        _, pt = go(f"set DRIFT 0\nset PHRASE {ph}\n")
        n = 1 << ph
        busy = np.mean([row[0] >= 0 or row[2] != 0 for part in pt for row in part])
        rounds.append(bool(all(pt[i] == pt[i % n] for i in range(len(pt))) and len(set(pt[:n])) == n and busy > 0.3))
    ok &= all(rounds)
    out.append(f"DRIFT 0: the ghost's 2, 4, 8 and 16 bars come round for {bars} bars, each of their parts its own: {rounds}")
    # DRIFT between: a phrase is heard twice before it may change, it does change, and a part at a time
    _, pt = go("set DRIFT 50\n")
    phr = [tuple(pt[i:i + 2]) for i in range(0, len(pt), 2)]
    pairs = all(phr[i] == phr[i + 1] for i in range(0, len(phr) - 1, 2))
    moved = sum(phr[i] != phr[i + 2] for i in range(0, len(phr) - 2, 2))
    one = sum((phr[i][0] != phr[i + 2][0]) != (phr[i][1] != phr[i + 2][1]) for i in range(0, len(phr) - 2, 2))
    # ... and at 100 no two bars come back
    _, p100 = go("set DRIFT 100\n")
    fresh = len(set(p100))
    drift = pairs and 1 <= moved and one >= 1 and fresh >= len(p100) - 1
    ok &= drift
    out.append(f"DRIFT 50: every phrase twice before the next: {pairs}; it moved on {moved} times in {len(phr) // 2 - 1}, {one} of them "
               f"in one of its two parts alone; DRIFT 100: {fresh} different two-bar parts in {len(p100)}")
    # PATTERN: the dice by their number, whatever PLAY rolled; PLAY's own roll of that number is the same performance
    a, _ = go("set PATTERN 37\n", seed=1, bars=16)
    b, _ = go("set PATTERN 37\n", seed=2, bars=16)
    c, _ = go("", seed=37, bars=16, play="pseed")
    d, _ = go("set PATTERN 38\n", seed=1, bars=16)
    named = np.array_equal(a.x, b.x) and np.array_equal(a.x, c.x) and not np.array_equal(a.x, d.x)
    ok &= named
    out.append(f"PATTERN 37 is the same sound whatever PLAY rolled, the sound of PLAY rolling 37, and not PATTERN 38's: {named}")
    # RESET, and STOP and PLAY: the pattern from the top (DRIFT 100 has moved every part on by then)
    top, tp = go("set DRIFT 100\nset PATTERN 5\n", bars=8)
    r = Run(start(0, "set GHOST 80\nset COLORS 50\nset DRIFT 100\nset PATTERN 5\n") + "wait 37b\nmark here\nreset\nwait 33b\nstop\nwait 3b\nmark again\nplay\nwait 33b\n", block=64)
    x = r.x[r.marks["here"]:]
    n = min(len(x), len(top.x))
    k0 = int(np.searchsorted(r.t["frame"], r.marks["again"]))
    sub = {c: v[k0:] for c, v in r.t.items()}
    class Tail:
        t = sub
    again = parts(ghost_rows(Tail, 64))
    restart = n > 300000 and np.array_equal(x[:n], top.x[:n]) and again[:3] == tp[:3]
    ok &= restart
    out.append(f"RESET in bar 10 is the pattern from its first bar, to the sample, and so is the next PLAY, step for step: {restart}")
    # HUMAN: the same cuts at the same steps, softer at some and louder at none; the groove itself is not touched
    h0, r0 = go("set DRIFT 0\nset GHOST 100\nset COLORS 0\nset WARPS 0\nset ROLLS 0\nset HUMAN 0\n", bars=16)
    h1, r1 = go("set DRIFT 0\nset GHOST 100\nset COLORS 0\nset WARPS 0\nset ROLLS 0\nset HUMAN 100\n", bars=16)
    ks = all_steps(h0.t)
    fr = [int(h0.t["frame"][k]) for k in ks][:129]
    gap = [db(np.sqrt((h1.mono[a:b] ** 2).mean()) + 1e-9) - db(np.sqrt((h0.mono[a:b] ** 2).mean()) + 1e-9) for a, b in zip(fr[:-1], fr[1:])]
    cut = [row[0] >= 0 for part in r0 for row in part]
    soft = sum(g < -3.0 for g, c in zip(gap, cut) if c)
    p0 = Run(start(0, "set HUMAN 0\n") + "wait 16b\n")
    p1 = Run(start(0, "set HUMAN 100\n") + "wait 16b\n")
    human = r0 == r1 and soft >= 8 and max(gap) < 1.0 and sum(cut) > 40 and np.array_equal(p0.x, p1.x) and not np.array_equal(h0.x, h1.x)
    ok &= human
    out.append(f"HUMAN 100: the ghost's {sum(cut)} cuts in 16 bars are the same ones, {soft} of them over 3 dB softer, no step louder "
               f"(most {max(gap):+.1f} dB), the groove alone untouched: {human}")
    # the rules: JAM's pattern is PHRASE long, stays at DRIFT 0 and is gone at 100
    def jam(extra, bars=32):
        r = Run(DRY + sel(0) + f"seed 7\nfx 1 JAM\nkset 1 CHANCE 50\nkset 1 SIZE 0\nlock 1\n{extra}store\nreset\nplay\nwait {bars * 4 + 1}b\n", block=32)
        row = step_rows(r)
        return parts([row[g][:2] for g in range(bars * 8)])
    rule = []
    for ph in (0, 1, 2):
        pt = jam(f"set DRIFT 0\nset PHRASE {ph}\n")
        n = 1 << ph
        rule.append(all(pt[i] == pt[i % n] for i in range(len(pt))) and len(set(pt[:n])) == n)
    pt = jam("set DRIFT 100\n")
    rule.append(len(set(pt)) >= len(pt) - 1)
    pt = jam("set DRIFT 50\n")
    phr = [tuple(pt[i:i + 2]) for i in range(0, len(pt), 2)]
    rule.append(all(phr[i] == phr[i + 1] for i in range(0, len(phr) - 1, 2)) and len(set(phr)) > 1)
    ok &= all(rule)
    out.append(f"a rule (JAM) comes round with a phrase of 2, 4 and 8 bars at DRIFT 0, never at 100, and in pairs at 50: {rule}")
    say("pattern", bool(ok), "; ".join(out))


def test_vary():
    """VARY, NEW and A/B's dice (4.3). VARY rolls again the two bars in play from the next bar and leaves the rest of the
    phrase alone; what it made comes round as the old did. NEW is another pattern from the next bar, as that pattern
    plays from its own PLAY. The dice kept (A) come back as they were, and the ghost plays what it played then."""
    out, ok = [], True
    def go(extra, then, bars, steps):
        r = Run(start(0, "set GHOST 80\nset COLORS 50\nset DRIFT 0\n" + extra) + then + f"wait {bars * 4 + 1}b\n", block=64)
        return parts(ghost_rows(r, steps))
    # PHRASE 4 BARS (two parts, P and Q): VARY in bar 9 (a P) lands on bar 10; from bar 13 the P is another, the Q stays
    pt = go("set PHRASE 1\npseed 11\n", "", 20, 160)
    pv = go("set PHRASE 1\npseed 11\n", "wait 34b\nvary\n", 12, 160)
    same0 = pt[:4] == pv[:4] and pt[4][:8] == pv[4][:8]
    qkept = pv[5] == pt[5] and pv[7] == pt[7] and pv[9] == pt[9]
    pnew = pv[6] != pt[6] and pv[6] == pv[8]
    vary = same0 and qkept and pnew and pt[0] == pt[2] == pt[4] == pt[6]
    ok &= vary
    out.append(f"VARY: the bars before it as they were ({same0}), the other part as it was ({qkept}), its own part another "
               f"that comes round ({pnew}): {vary}")
    # NEW just before bar 9: from there it is pattern 37 as PLAY rolling 37 plays it, step for step; before, pattern 5's
    pn = go("set PHRASE 1\npseed 5\n", "wait 31.5b\ndice 37\n", 8, 128)
    p5 = go("set PHRASE 1\npseed 5\n", "", 16, 128)
    p37 = go("set PHRASE 1\npseed 37\n", "", 16, 128)
    new = pn[:4] == p5[:4] and pn[4:8] == p37[4:8] and p5[4] != p37[4]
    ok &= new
    out.append(f"NEW: pattern 5's eight bars, then pattern 37's from the bar it landed on, as its own PLAY plays it: {new}")
    # A/B's dice: two VARYs, kept, a third, back: the ghost plays the kept part again
    pa = go("set PHRASE 0\npseed 11\n", "wait 15.5b\nvary\nwait 16b\nvary\nwait 8.5b\ndkeep\nwait 7.5b\nvary\nwait 16b\n"
            "dback\n", 5, 160)
    four = [pa[0], pa[2], pa[4], pa[6]]
    pairs = pa[0] == pa[1] and pa[2] == pa[3] and pa[4] == pa[5] and pa[6] == pa[7]
    back = pairs and len(set(four)) == 4 and pa[8] == pa[9] == pa[4]
    ok &= back
    out.append(f"the dice kept after two VARYs come back after a third, and the ghost plays that part again: {back}")
    say("vary", bool(ok), "; ".join(out))


def test_autofill():
    """The fill that comes by itself (the FILL page): at the end of every EVERY bars, SIZE long, CHANCE often, and
    THEN the kit's next groove or another. A kit with no fill: the ghost goes all in for it. The hand's FILL is as it
    was. The sound is at the playhead through it."""
    out, ok = [], True
    kit = KITS[0]
    a, fl = kit.sec[0], kit.fill[0]
    # EVERY 4 BARS, each SIZE: the last quarter, half and whole of every fourth bar, and nowhere else
    sizes = []
    for size, n in ((0, 2), (1, 4), (2, 8)):
        r = Run(start(a, f"set FEVERY 2\nset FSIZE {size}\n") + "wait 49b\n", block=32, bank=NOTOP)
        p = step_brk(r.t, 0, 96)
        sizes.append(all(p[s] == (fl if s % 32 >= 32 - n else a) for s in p) and set(range(1, 95)) <= set(p))
        if size == 1:
            fok, fbad, _, _, _ = follow(r)
    every = []
    for ev, n in ((1, 16), (2, 32), (3, 64), (4, 128)):
        r = Run(start(a, f"set FEVERY {ev}\n") + "wait 129b\n", block=64)
        p = step_brk(r.t, 0, 256)
        every.append(sorted(s for s in p if p[s] == fl) == [s for s in range(256) if s % n >= n - 4])
    off = Run(start(a) + "wait 33b\n", block=64)
    never = set(step_brk(off.t, 0, 64).values()) == {a}
    ok &= all(sizes) and all(every) and never and fbad == 0 and fok > 5000
    out.append(f"EVERY 4 BARS: the fill takes the last quarter, half and whole of every fourth bar and nothing else: {sizes}; EVERY 2, 4, 8 "
               f"and 16 BARS each on its bar: {every}; OFF: none: {never}; the sound is at the playhead through it ({fok} windows, {fbad} off)")
    # CHANCE: 0 never, 50 some of them and the same ones with the same dice, others with other dice
    def which(chance, seed):
        r = Run(start(a, f"set FEVERY 1\nset FCHANCE {chance}\nseed {seed}\n") + "wait 129b\n", block=64)
        p = step_brk(r.t, 0, 256)
        return sorted({s // 16 for s in p if p[s] == fl})
    c0, c50, c50b, c50c = which(0, 3), which(50, 3), which(50, 3), which(50, 4)
    chance = c0 == [] and 4 <= len(c50) <= 12 and c50 == c50b and c50 != c50c
    ok &= chance
    out.append(f"CHANCE 0: none; CHANCE 50: {len(c50)} of 16, the same ones with the same dice and others with other dice: {chance}")
    # THEN: the same groove, the kit's next one round and round, or another one each time
    def after(then, extra=""):
        r = Run(start(a, f"set FEVERY 1\nset FTHEN {then}\nseed 3\n{extra}") + "wait 129b\n", block=64)
        ks = new_steps(r.t)
        return [int(r.t["sect"][k]) for k in ks if r.t["steps"][k] % 16 == 0 and r.t["steps"][k] <= 240]
    stay, nxt, anyo = after(0), after(1), after(2)
    then = (set(stay) == {0} and nxt == [(i + 1) % kit.nsec for i in range(len(nxt))] and len(nxt) == 15
            and all(x != y for x, y in zip([0] + anyo, anyo)) and len(set(anyo)) == kit.nsec)
    # ... and a fill by hand leaves the groove where it is
    h = Run(start(a, "set FTHEN 1\n") + "wait 9.3b\nfill on\nwait 0.1b\nfill off\nwait 14.6b\n", block=32)
    hand = set(int(v) for v in h.t["sect"]) == {0} and fl in set(step_brk(h.t, 0, 40).values())
    ok &= then and hand
    out.append(f"THEN: STAY keeps the groove, NEXT goes A B C A through {len(nxt)} fills, ANY is another one every time: {then}; a fill by "
               f"hand leaves the groove where it is: {hand}")
    # a kit with no fill: the ghost goes all in for those steps, and for no others
    none = next(k for k in KITS if not k.nfill)
    n = Run(start(none.sec[0], "set FEVERY 1\nset FSIZE 2\n") + "wait 65b\n")
    ks = new_steps(n.t)
    st = n.t["steps"][ks]
    busy = (n.t["pads_ghost"][ks] != 0) | (n.t["ghost_slice"][ks] >= 0)
    inside = busy[(st % 16 >= 9) & (st < 128)].mean()
    outside = busy[(st % 16 >= 1) & (st % 16 < 8) & (st < 128)].mean()
    allin = inside > 0.5 and outside == 0 and set(int(v) for v in n.t["brk"]) <= set(none.sec)
    ok &= allin
    out.append(f"a kit with no fill: the ghost touched {100 * inside:.0f} % of the steps of every second bar and none of the others: {allin}")
    say("autofill", bool(ok), "; ".join(out))


def test_blocks():
    a = Run(start(0, "set WIDTH 60\n") + "wait 16b\n", block=256).x
    b = Run(start(0, "set WIDTH 60\n") + "wait 16b\n", block=128).x
    c = Run(start(0, "set WIDTH 60\n") + "wait 16b\n", block=64).x
    n = min(len(a), len(b), len(c))
    d1, d2 = np.abs(a[:n] - b[:n]).max(), np.abs(a[:n] - c[:n]).max()
    say("blocks", d1 < 0.02 and d2 < 0.02, f"blocks of 256, 128 and 64 frames play the same music (largest difference {max(d1, d2):.4f})")


# ---------------------------------------------------------------- the heads' pieces
def test_pieces():
    """Each head keeps eight pieces of 1,024 samples decoded. Every groove played plain across its loop's end, where a
    head reads its last piece and its first together, decodes a few pieces in a block at most. (4.2 gave each piece one
    place among the eight by its number, and a section of 8n + 1 pieces put its last and its first in the same one: up
    to 33 decodes in one block at HERO's bar end, 4.8 ms of the FM-1's 2.9.)"""
    worst, at = 0, ""
    for brk in GROOVES:
        b = BANK[brk]
        r = Run(start(brk) + f"wait {b.beats + 2}b\n", block=128)
        d = np.diff(r.t["decodes"])
        m = int(d.max()) if len(d) else 0
        if m >= worst:
            worst, at = m, f"{b.name}, {(b.len - 1) // 1024 + 1} pieces"
    odd = [BANK[i].name for i in GROOVES if (BANK[i].len - 1) // 1024 % 8 == 0]
    say("pieces", worst <= 8, f"{len(GROOVES)} grooves played across their loop's end in blocks of 128: at most {worst} "
        f"piece{'' if worst == 1 else 's'} decoded in one block ({at}); grooves whose last piece and first shared a place before 4.2.1: "
        f"{', '.join(odd) if odd else 'none'}")


# ---------------------------------------------------------------- silence when nothing plays
def test_idle():
    r = Run("set AGE 60\nstore\nreset\nplay\nwait 8b\npad ECHO down\npad VERB down\nwait 2b\npad ECHO up\npad VERB up\nstop\nwait 30s\nmark end\nwait 1s\n")
    tail = r.x[r.marks["end"]:]
    say("idle", float(np.abs(tail).max()) == 0.0, f"stopped, the tails die away to exact silence (peak {np.abs(tail).max():g} after 30 s)")


# ---------------------------------------------------------------- the hands' queue
def test_hands():
    """The firmware's keys come by a queue of their own (the timer interrupt writes it). They must do exactly what
    the main loop's events do, and the two queues together must lose nothing."""
    play = ("wait 2b\nkey 5 down 110\nwait 1b\nkey 9 down 60\nwait 2e\nkey 5 up\nkey 9 up\nwait 1b\n"
            "pad ROLL down 40\nwait 1b\npress ROLL 120\nwait 1b\npad ROLL up\nlock COMB\nwait 2b\nkey 2 down\n"
            "pad BEND down 90\nwait 3e\nkey 2 up\npad BEND up\nunlock COMB\nwait 2b\n")
    a = Run(start(0, "set GHOST 35\nseed 5\n") + play, block=128).x
    b = Run(start(0, "set GHOST 35\nseed 5\n") + "hands on\n" + play, block=128).x
    same = len(a) == len(b) and bool((a == b).all())
    # a burst: 40 keys from the hands and a KEEP, a fill and a tape grab from the main loop inside one block
    burst = "".join("key %d down\nkey %d up\n" % (1 + k % 16, 1 + k % 16) for k in range(20))
    r = Run(start(0) + "wait 4b\nhands on\n" + burst + "key 7 down\nkeep\nfill on\ntape\nwait 1k\nmark after\nwait 2b\n", block=128)
    k = int(np.searchsorted(r.t["frame"], r.marks["after"]))
    took = r.t["key_slice"][k] == 6 and r.t["keep"][k] == 1 and r.t["fill"][k] == 1 and r.t["tape"][k] != 0
    say("hands", same and bool(took), f"white and black keys sent by the hands' queue make the same samples as the main loop's "
        f"({len(a)} frames, {'identical' if same else 'DIFFERENT'}); 41 key events and three of the main loop's in one block all land")


# ---------------------------------------------------------------- QA: what an effect does as its key is let go
def lag_of(a, ref, w0, n=220, most=1400):
    """the delay (in samples, 0..most) at which ref best matches a's window [w0, w0 + n)"""
    x = a[w0:w0 + n]
    best, lag = -2.0, 0
    for d in range(0, most, 2):
        c = corr(x, ref[w0 - d:w0 - d + n])
        if c > best:
            best, lag = c, d
    return lag


def test_qa_release():
    """WOW and FM fade out with the key: the wobble's depth follows the key down to nothing. (Until 3.4 the depth went
    back to full for the last 25 ms of the fade, a jump of the delay by a thousand samples: a click and a lurch after
    every release.)"""
    worst = {}
    for fx in ("WOW", "FM"):
        s = start(0, f"fx 1 {fx}\n") + "wait 8b\n"
        ref = Run(s + "wait 4b\nmark up\nwait 2b\n", block=128).mono
        r = Run(s + "pad 1 down\nwait 4b\npad 1 up\nmark up\nwait 2b\n", block=128)
        up = r.marks["up"]
        worst[fx] = max(lag_of(r.mono, ref, w) for w in range(up + int(0.06 * RATE), up + int(0.16 * RATE), 110))
    say("qa release", max(worst.values()) <= 20, "let go at full depth, the wobble fades out where it was: the delay after "
        "the release is never more than " + ", ".join(f"{fx} {v}" for fx, v in worst.items()) + " samples (a jump back to full "
        "depth would be a thousand)")


def test_qa_glide():
    """A BEND let go glides back to the tape's own speed and gets there. (Until 3.4 a slow GLIDE stalled in floating
    point up to 3 cents short of it, so the groove never again matched itself: 0.08 % slow, a few samples late a step.)"""
    s = start(0, "kset 2 GLIDE 100\n") + "wait 4b\n"
    ref = Run(s + "wait 4b\nwait 8s\nmark late\nwait 2s\n", block=128)
    r = Run(s + "pad 2 down\nwait 4b\npad 2 up\nwait 8s\nmark late\nwait 2s\n", block=128)
    k = r.marks["late"]
    a, b = r.mono[k:k + int(2 * RATE)], ref.mono[k:k + int(2 * RATE)]
    res = float(np.sqrt(((a - b) ** 2).sum() / (b ** 2).sum()))
    say("qa glide", res < 0.05, f"BEND at GLIDE 100 let go: eight seconds on, the groove is the very groove it was (difference {res:.3f} of its level)")



def test_qa_nofill_tap():
    """FILL tapped on a kit with no fill, let go before the next eighth note: the ghost goes all in on the next eighth
    note, as a kit with a fill plays its fill for a tap. (Until 3.5 FILL was read at the step alone on a kit with no
    fill, so a tap between two steps was lost: nothing at all happened.)"""
    none = next(k for k in KITS if not k.nfill)
    n = Run(start(none.sec[0]) + "wait 9.3b\n" + "fill on\nwait 0.1b\nfill off\nwait 3.9b\n" * 6, block=32)
    ks = new_steps(n.t)
    st = n.t["steps"][ks]
    busy = (n.t["pads_ghost"][ks] != 0) | (n.t["ghost_slice"][ks] >= 0)
    taps = [19 + 8 * i for i in range(6)]                 # the step after each tap; what the ghost does there may
    near = np.isin(st, [t + j for t in taps for j in range(3)])   # ring on for two steps more (as when FILL is held)
    hit = sum(bool(busy[(st >= t) & (st < t + 3)].any()) for t in taps)
    outside = int(busy[~near].sum())
    say("qa no-fill tap", hit >= 3 and outside == 0,
        f"a kit with no fill, FILL tapped six times for a fifth of a step between two steps: the ghost went all in after "
        f"{hit} of the six taps, and on none of the {int((~near).sum())} steps away from them: {outside == 0}")

def test_roulette():
    """ROULETTE locked on: the bars take turns, this groove's, then another kit's at the same place; the other stays for
    EVERY bars and the wheel turns after; NEAR takes grooves within a fifth of the tempo; SPLIT BEAT trades beats; let go,
    the groove is its own again."""
    out, ok = [], True
    b = BANK[0]
    bars = 16

    def other_by_bar(extra, split=8):
        r = Run(start(0, "fx 1 ROULETTE\n" + extra + "lock 1\n") + f"wait {bars * 4 + 1}b\n")
        sb = step_brk(r.t, 0, bars * 8)
        turns = {}
        for st, bi in sb.items():
            turns.setdefault(st // split, set()).add(bi)
        return turns

    t = other_by_bar("kset 1 EVERY 1\n")                    # EVERY 4 BARS (two of its turns), SPLIT BAR
    own = all(t[i] == {0} for i in range(0, bars, 2) if i in t)
    oth = [t[i] for i in range(1, bars, 2) if i in t]
    one = all(len(o) == 1 and 0 not in o and BANK[next(iter(o))].kit != b.kit for o in oth)
    picks = [next(iter(o)) for o in oth if len(o) == 1]
    held = all(picks[i] == picks[i + 1] for i in range(0, len(picks) - 1, 2))   # bars 1 and 3, 5 and 7, ... one other
    near = all(0.8 < round(b.bpm10 / 10) * 10 / BANK[p].bpm10 < 1.25 for p in picks)
    good = own and one and held and near and len(set(picks)) >= 2 and len(picks) == bars // 2
    ok &= good
    out.append(f"bars of its own {own}, the other's bars another kit's groove {one}, held for EVERY {held}, NEAR "
               f"{near} ({', '.join(BANK[p].name for p in dict.fromkeys(picks))})")
    t = other_by_bar("kset 1 SPLIT 2\n", split=2)          # SPLIT BEAT: beats take turns
    beats = all(t[i] == {0} for i in range(0, bars * 4, 2) if i in t) and \
        all(0 not in t[i] for i in range(1, bars * 4, 2) if i in t)
    ok &= beats
    out.append(f"SPLIT BEAT: beats take turns {beats}")
    r = Run(start(0, "fx 1 ROULETTE\n") + "wait 4b\npad 1 down\nwait 8b\npad 1 up\nwait 8b\n")
    sb = step_brk(r.t, 32, 40)
    back = set(sb.values()) == {0}
    ok &= back
    out.append(f"let go, its own groove again {back}")
    say("roulette", bool(ok), "; ".join(out))


def test_swap():
    """SWAP locked on: the groove plays on and its kicks come from another kit's groove (KIT counts on from this one,
    GROOVE SAME the one with this groove's letter), each from the nearest place it plays a kick, and the steps between
    are its own; SNARE swaps the snares and leaves the kicks; ALL swaps every hit for one of its own kind; leaning
    lighter swaps fewer; let go, the groove is its own again."""
    out, ok = [], True
    b = BANK[0]
    KICK, SNARE = 1, 2                                       # pv_bank.h PV_KIND_*

    def plays(extra, lo=2, hi=34, hold=""):
        lock = "" if hold else "lock 1\n"
        return step_brk(Run(start(0, "fx 1 SWAP\n" + extra + lock) + (hold or "wait 17b\n")).t, lo, hi)

    def as_wanted(sb, other, swap):
        miss = [f"{st}:{'RKSH'[b.kind[st % 16]]}>{bi}" for st, bi in sb.items()
                if bi != (other if swap(b.kind[st % 16]) else 0)]
        if miss:
            out.append("(step:kind>section " + " ".join(miss[:12]) + ")")
        return bool(sb) and not miss

    def has(bi, kind):
        return kind in BANK[bi].kind

    k1 = KITS[(b.kit + 1) % len(KITS)].sec[0]
    good = as_wanted(plays(""), k1, lambda k: k == KICK)
    ok &= good
    out.append(f"kicks from {BANK[k1].name}, the rest its own: {good}")
    good = as_wanted(plays("kset 1 PART 1\n"), k1, lambda k: k == SNARE)
    ok &= good
    out.append(f"SNARE: the snares, the kicks its own: {good}")
    good = as_wanted(plays("kset 1 PART 2\n"), k1, lambda k: has(k1, k))
    ok &= good
    out.append(f"ALL: every hit that groove has a kind of: {good}")
    k2 = KITS[(b.kit + 2) % len(KITS)].sec[0]
    good = as_wanted(plays("kset 1 KIT 2\n"), k2, lambda k: k == KICK)
    ok &= good
    out.append(f"KIT 2: from {BANK[k2].name}: {good}")
    kb = KITS[(b.kit + 1) % len(KITS)]
    gb = kb.sec[min(1, kb.nsec - 1)]
    good = as_wanted(plays("kset 1 GROOVE 2\n"), gb, lambda k: k == KICK)
    ok &= good
    out.append(f"GROOVE B: from its groove B: {good}")
    sb = plays("", 6, 34, "wait 2b\npad 1 down 20\nwait 16b\npad 1 up\nwait 1b\n")   # (held from step 4 to 36)
    kicks = [st for st in sb if b.kind[st % 16] == KICK]
    swapped = sum(sb[st] == k1 for st in kicks)
    light = 0 < swapped < len(kicks) and all(sb[st] == 0 for st in sb if b.kind[st % 16] != KICK)
    ok &= light
    out.append(f"leant on lightly: {swapped} of {len(kicks)} kicks swapped: {light}")
    r = Run(start(0, "fx 1 SWAP\n") + "wait 4b\npad 1 down\nwait 8b\npad 1 up\nwait 8b\n")
    back = set(step_brk(r.t, 32, 40).values()) == {0}
    ok &= back
    out.append(f"let go, its own groove again {back}")
    say("swap", bool(ok), "; ".join(out))


def test_accent():
    """ACCENT locked on, LOUD: on the KICKS with HITS 8, the kick steps louder and the rest a little softer; on the
    DICE with HITS 4, four steps of the two bars louder, the same four each time round; DARK and ECHO change the sound."""
    out, ok = [], True
    b = BANK[0]
    spb = RATE * 60 / round(b.bpm10 / 10)
    step = spb / 2
    dry = Run(start(0) + "wait 17b\n").x

    def gains(extra):
        x = Run(start(0, "fx 1 ACCENT\n" + extra + "lock 1\n") + "wait 17b\n").x
        return [rms_db(x[int(k * step) + 150:int((k + 1) * step) - 150]) - rms_db(dry[int(k * step) + 150:int((k + 1) * step) - 150])
                for k in range(2, 34)]

    g = gains("kset 1 WHICH 1\nkset 1 HITS 8\n")
    up = [d for k, d in zip(range(2, 34), g) if b.kind[k % 16] == 1]
    rest_ = [d for k, d in zip(range(2, 34), g) if b.kind[k % 16] != 1]
    lift = float(np.mean(up) - np.mean(rest_))
    good = lift > 5.0 and -5.0 < float(np.mean(rest_)) < -1.0
    ok &= good
    out.append(f"KICKS: the {len(up)} kick steps {lift:+.1f} dB over the other {len(rest_)} ({np.mean(rest_):+.1f} dB against the dry)")
    g = gains("")
    lit = [d > 1.5 for d in g]
    n1, n2 = sum(lit[0:16]), sum(lit[16:32])
    same = lit[2:16] == lit[18:32]
    good = 3 <= n1 <= 5 and same
    ok &= good
    out.append(f"DICE, HITS 4: {n1} and {n2} steps louder in two rounds, the same ones {same}")
    say("accent", bool(ok), "; ".join(out))


def test_sub():
    """SUB: a sine under the kicks. Locked on over the Amen, the lows rise where the break's kicks start and fall away
    between them; it sounds at NOTE; a kick played backwards starts none; let go, it rings out and the break is as it was."""
    out, ok = [], True
    b = BANK[0]
    spb = RATE * 60 / round(b.bpm10 / 10)
    step, w = spb / 2, int(0.03 * RATE)

    def lows(m, fc=150.0):                                   # zero-phase, a fourth-order slope over fc
        S = np.fft.rfft(m)
        f = np.fft.rfftfreq(len(m), 1 / RATE)
        return np.fft.irfft(S / (1.0 + (f / fc) ** 4), len(m))

    def peak(m):
        S = np.abs(np.fft.rfft(m * np.hanning(len(m))))
        f = np.fft.rfftfreq(len(m), 1 / RATE)
        band = (f > 30) & (f < 120)
        return float(f[band][np.argmax(S[band])])

    dry = Run(start(0) + "wait 20b\n").x
    sub = Run(start(0, "fx 1 SUB\nlock 1\n") + "wait 20b\n").x
    d = (sub - dry).mean(axis=1)
    dl = lows(d)
    kick, other = [], []
    for k in range(2, 38):
        at = int(round(k * step))
        e1 = 10 * np.log10((dl[at:at + w] ** 2).mean() + 1e-12)
        e0 = 10 * np.log10((dl[at - w:at] ** 2).mean() + 1e-12)
        (kick if b.kind[k % 16] == 1 else other).append(e1 - e0)
    rise, fall = float(np.mean(kick)), float(np.mean(other))
    lvl = rms_db(d) - rms_db(dry.mean(axis=1))
    good = rise > 6 and fall < 0 and -12 < lvl < 0 and np.isfinite(sub).all() and np.abs(sub).max() < 0.98
    ok &= good
    out.append(f"locked on: {rise:+.1f} dB at the {len(kick)} kicks' starts, {fall:+.1f} dB at the other {len(other)} "
               f"slices', {lvl:.1f} dB against the break")
    f0 = peak(d)
    f1 = peak((Run(start(0, "fx 1 SUB\nkset 1 NOTE 11\nlock 1\n") + "wait 20b\n").x - dry).mean(axis=1))
    good = 46 < f0 < 52 and 74 < f1 < 82
    ok &= good
    out.append(f"NOTE G at {f0:.1f} Hz (49.0), D sharp at {f1:.1f} Hz (77.8)")
    rv = Run(start(0, "lock 11\n") + "wait 20b\n").x
    rs = Run(start(0, "fx 1 SUB\nlock 1\nlock 11\n") + "wait 20b\n").x
    rd = rms_db((rs - rv).mean(axis=1)) - rms_db(rv.mean(axis=1))
    ok &= rd < -80
    out.append(f"with REVERSE locked on too, {rd:.0f} dB of difference")
    x = Run(start(0, "fx 1 SUB\n") + "wait 4b\npad 1 down\nwait 4b\npad 1 up\nwait 16b\n").x
    dry = Run(start(0) + "wait 24b\n").x
    n = min(len(x), len(dry))                                # (three waits round to blocks three times)
    x, dry = x[:n], dry[:n]
    tail = corr(x[int(14 * spb):].mean(axis=1), dry[int(14 * spb):].mean(axis=1))
    held = rms_db((x - dry)[int(4 * spb):int(8 * spb)].mean(axis=1))
    ok &= tail > 0.99 and held > -40
    out.append(f"held for a bar it is there ({held:.0f} dB); six beats after letting go the break matches {tail:.3f}")
    say("sub", bool(ok), "; ".join(out))


def test_yours():
    """YOURS: a kit of one's own (app/pv_user.h), here the bank's AMEN made into a computer's image (tools/pvu.py).
    As the tenth kit it plays what AMEN plays, to the sample, groove by groove and its fill, with its pieces anywhere
    round the ring; taken away while it plays, the kits are the bank's again and the sound goes on; an image that does
    not check (a mark, a piece out of place, a section the kit has not, a sum) is refused by the engine's check and by
    pvu.py's alike."""
    import os
    import struct
    import tempfile
    import zlib
    sys.path.insert(0, os.path.join(FM1, "tools"))
    import pvu
    out, ok = [], True
    img = pvu.pack(open(BANKFILE, "rb").read(), 0)
    nk = len(KITS)
    d = tempfile.mkdtemp()
    path = os.path.join(d, "amen.pvu")
    open(path, "wb").write(img)

    def play(kit, sect, extra="", user=""):
        return Run(user + DRY + f"set KIT {kit}\nset SECT {sect}\nset TEMPO 165\nstore\nreset\nplay\n" + extra)

    same = []
    for sect, extra in ((0, "wait 9b\n"), (2, "wait 9b\n"), (0, "wait 3b\nfill on\nwait 6b\nfill off\nwait 2b\n")):
        a = play(0, sect, extra)
        for at in (0, 140):
            b = play(nk, sect, extra, f"user {path} {at}\n")
            same.append(a.x.shape == b.x.shape and float(np.abs(a.x - b.x).max()) == 0.0 and bool((b.t["kit"] == nk).all()))
    ok &= all(same)
    out.append(f"AMEN as kit {nk + 1}: A, C and its fill the very samples AMEN plays, its pieces from the ring's start "
               f"and from 140 round its end: {same.count(True)} of {len(same)}")
    r = play(nk, 0, "wait 4b\nuser none\nwait 4b\n", f"user {path}\n")
    k = r.t["kit"]
    tail = r.x[len(r.x) // 2 + 4096:]
    gone = bool(k[0] == nk and k[-1] == nk - 1 and np.isfinite(r.x).all() and rms_db(tail) > -40)
    ok &= gone
    out.append(f"taken away while it plays: kit {k[0] + 1} then {k[-1] + 1}, the sound going on ({rms_db(tail):.0f} dB): {gone}")

    def fix(b):                                              # the sums again, so that only the change is wrong
        body = bytes(b[32:32 + struct.unpack_from("<I", b, 8)[0]])
        struct.pack_into("<I", b, 12, zlib.crc32(body) & 0xFFFFFFFF)
        struct.pack_into("<I", b, 28, zlib.crc32(bytes(b[:28])) & 0xFFFFFFFF)
        return b

    nb = struct.unpack_from("<H", img, 32 + 4)[0]
    brk0 = 32 + 16
    ck0 = struct.unpack_from("<I", img, brk0 + 20)[0] + 32
    kit0 = 32 + 16 + 256 * nb
    bad = {}
    b = bytearray(img); b[ck0 + 2] = 89; bad["a mark's step"] = fix(b)
    b = bytearray(img); struct.pack_into("<I", b, brk0 + 12, 146 * 512); bad["a piece out of place"] = fix(b)
    b = bytearray(img); b[kit0 + 14] = nb; bad["a section the kit has not"] = fix(b)
    b = bytearray(img); b[200] ^= 1; bad["a sum"] = b
    b = bytearray(img); struct.pack_into("<I", b, brk0 + 32 + 4 * 15, 10 ** 7); bad["a slice past the end"] = fix(b)
    refused = []
    for name, b in bad.items():
        p = os.path.join(d, "bad.pvu")
        open(p, "wb").write(bytes(b))
        try:
            Run(f"user {p}\nwait 1b\n")
            eng = False
        except RuntimeError:
            eng = True
        refused.append((name, eng, bool(pvu.check(bytes(b))[0])))
    good = not pvu.check(img)[0]
    every = all(e and t for _, e, t in refused) and good
    ok &= every
    out.append("refused by both: " + ", ".join(f"{n} {e and t}" for n, e, t in refused) + f"; AMEN's image passes {good}")
    say("yours", bool(ok), "; ".join(out))


def test_learn():
    """The ghost learns from how you play (4.4), while PATTERN is at NEW: after twelve bars of white keys pressed on
    every beat, each four slices on from the groove's own, its cuts go four on more often and fall on the beats more
    often than a ghost that heard nothing. With a numbered PATTERN the same twelve bars change nothing it does after."""
    out, ok = [], True
    train = "".join(f"key {(2 * b + 4) % 16 + 1} down\nwait 0.25b\nkey {(2 * b + 4) % 16 + 1} up\nwait 0.75b\n"
                    for b in range(48))

    def watch(extra, trained):
        r = Run(start(0, "set GHOST 90\nset CUTS 100\nset ROLLS 0\nset WARPS 0\nset COLORS 0\nset DRIFT 0\n" + extra) +
                (train if trained else "wait 48b\n") + "wait 65b\n", block=64)
        rows = ghost_rows(r, 96 + 128)
        cuts, prev = [], -1
        for st in range(96, 96 + 128):
            g = rows[st][0] if rows[st] else -1
            if g >= 0 and g != prev:
                cuts.append(((g - st) & 15, st & 1))
            prev = g
        return rows[96:], cuts

    def shares(cuts):
        n = max(len(cuts), 1)
        return sum(d == 4 for d, _ in cuts) / n, sum(odd == 0 for _, odd in cuts) / n, len(cuts)

    _, ca = watch("seed 11\n", True)
    _, cb = watch("seed 11\n", False)
    (a4, ae, an), (b4, be, bn) = shares(ca), shares(cb)
    learnt = a4 >= b4 + 0.2 and ae >= be + 0.15 and an >= 20 and bn >= 20
    ok &= learnt
    out.append(f"four on: {a4:.2f} of its {an} cuts after your twelve bars, {b4:.2f} of {bn} without; on the beat: "
               f"{ae:.2f} and {be:.2f}: {learnt}")
    rc, _ = watch("set PATTERN 7\n", True)
    rd, _ = watch("set PATTERN 7\n", False)
    same = rc == rd
    ok &= same
    out.append(f"PATTERN 7: what the ghost plays after the same twelve bars is what it plays without them: {same}")
    say("learn", bool(ok), "; ".join(out))


def test_fixes_44():
    """The fixes to 4.4 (its review's H1, M2, M4, M5, L8 and L9): a line a fix, with the numbers that tell the engine
    as fixed from the one before, and a pass mark each that 4.4 as it was merged does not reach (the marks were set
    from the fixed engine's first numbers, given beside each). A measurement that could not be had fails its line."""
    import os
    import struct
    import subprocess
    import tempfile
    import time
    import zlib
    b = BANK[0]
    step = RATE * 60 / round(b.bpm10 / 10) / 2
    KICK = 1                                                 # pv_bank.h PV_KIND_KICK
    till = time.monotonic() + 300                            # five minutes for all of this, and no run over two

    def run(script, **kw):                                   # (a run that hangs is ended, and says so)
        real, left = subprocess.run, till - time.monotonic()
        if left < 5:
            raise RuntimeError("out of time")
        subprocess.run = lambda *a, **k: real(*a, timeout=min(120.0, left), **k)
        try:
            return Run(script, **kw)
        finally:
            subprocess.run = real

    def tried(fn):                                           # (passed, what was measured), or why it could not be
        try:
            return fn()
        except (Exception, SystemExit) as e:
            return False, "could not measure: " + type(e).__name__ + " " + (" ".join(str(e).split())[:160] or "(no words: the bench host crashed)")

    def image(short):                                        # AMEN as a computer's image (tools/pvu.py), as test_yours makes it
        sys.path.insert(0, os.path.join(FM1, "tools"))
        import pvu
        img = bytearray(pvu.pack(open(BANKFILE, "rb").read(), 0, "A" if short else None))
        if short:                                            # its one groove cut to 1,200 samples: two pieces, no top, the sums again
            o = 32 + 16
            struct.pack_into("<I", img, o + 16, 1200)
            struct.pack_into("<H", img, o + 28, 2)
            img[o + 31] = 0
            img[o + 250:o + 256] = bytes(6)
            struct.pack_into("<16I", img, o + 32, *[75 * s for s in range(16)])
            body = bytes(img[32:32 + struct.unpack_from("<I", img, 8)[0]])
            struct.pack_into("<I", img, 12, zlib.crc32(body) & 0xFFFFFFFF)
            struct.pack_into("<I", img, 28, zlib.crc32(bytes(img[:28])) & 0xFFFFFFFF)
        path = os.path.join(tempfile.mkdtemp(), "short.pvu" if short else "amen.pvu")
        with open(path, "wb") as f:
            f.write(bytes(img))
        return path, pvu.check(bytes(img))[0]

    def yours(path, extra):                                  # kit 10 from that image, as test_yours plays it
        return f"user {path}\n" + DRY + f"set KIT {len(KITS)}\nset SECT 0\nset TEMPO 165\n" + extra + "store\nreset\nplay\n"

    # H1: YOURS taken away between the hits of a TRIPLET that is locked on (before: the next hit read no section at all)
    def h1():
        path, _ = image(False)
        r = run(yours(path, "fx 1 TRIPLET\nlock 1\n") + "wait 4.25b\nmark gone\nuser none\nwait 8b\n")
        at = r.marks["gone"]
        i = int(np.searchsorted(r.t["frame"], at, side="right")) + 1
        k, secs, sl = r.t["kit"], sorted({int(v) for v in r.t["brk"][i:]}), r.t["slice"][i:]
        peak, fin, after = float(np.abs(r.x).max()), bool(np.isfinite(r.x).all()), rms_db(r.x[at + 4096:])
        # (first numbers: kit 10 then 9, section 34, peak 0.811, -16.4 dB. Before: the next hit read no section at all)
        ok = (int(k[0]) == len(KITS) and int(k[-1]) == len(KITS) - 1 and all(0 <= v < len(BANK) for v in secs)
              and int(sl.max()) <= 15 and fin and peak <= 0.98 and after > -40.0)
        return ok, (f"YOURS taken away between a locked TRIPLET's hits: the run ended, kit {int(k[0]) + 1} then {int(k[-1]) + 1}; "
                    f"after it sections {secs} (the bank's are under {len(BANK)}), slices {int(sl.min())} to {int(sl.max())}; "
                    f"peak {peak:.3f}, finite {fin}, the sound after {after:.1f} dB")

    # M2: a section shorter than STRETCH's widest SPRAY (1,800 samples), STRETCH locked on (before: read from before it)
    def m2():
        path, bad = image(True)

        def one(spray):                                      # (first numbers: peaks 0.564 and 0.558, -12.1 and -15.4 dB)
            r = run(yours(path, f"kset STRETCH SPRAY {spray}\nlock STRETCH\n") + "wait 16b\n")
            peak, fin, lvl = float(np.abs(r.x).max()), bool(np.isfinite(r.x).all()), rms_db(r.x)
            return fin and peak <= 0.98 and lvl > -40.0, f"the run ended, peak {peak:.3f}, {lvl:.1f} dB, finite {fin}"

        got = [tried(lambda s=s: one(s)) for s in (0, 100)]
        return (not bad and all(g[0] for g in got),
                f"a groove of 1,200 samples (pvu.py: {'; '.join(bad) if bad else 'it checks'}), STRETCH locked on: "
                + "; ".join(f"SPRAY {s}: {g[1]}" for s, g in zip((0, 100), got)))

    # M4: KEEP after a finger's ROULETTE or SWAP: the kept bars play the other kit's sections as the first round did
    def m4(fx):
        r = run(start(0, f"seed 7\nfx 1 {fx}\n") + "wait 4b\npad 1 down 127\nwait 8.2b\nkeep\npad 1 up\nwait 32b\n", block=32)
        row = step_rows(r)

        def other(v):
            return 0 <= v[1] < len(BANK) and BANK[v[1]].kit != b.kit

        played = {g % 16: row[g][:2] for g in range(9, 25)}  # KEEP came in step 24: steps 9 to 24 are the pattern
        later = [row[g][:2] for g in range(26, 86)]
        same = sum(v == played[g % 16] for g, v in zip(range(26, 86), later))
        kept, far = sum(other(v) for v in played.values()), sum(other(v) for v in later)
        # (first numbers: ROULETTE 8 of 16, 60 the same, 30 another kit's; SWAP 6, 60, 22. Before: none another kit's)
        return same == 60 and kept > 0 and far > 0, (
            f"{fx}: {kept} of the 16 steps kept played another kit's section; of the 60 steps after, {same} are the kept "
            f"step's slice and section and {far} another kit's")

    # M5: SUB and ACCENT under a part lock answer a beat from its first step (before: a step late, and a step too long)
    def lows(m, fc=150.0):                                   # (test_sub's: zero-phase, a fourth-order slope over fc)
        S = np.fft.rfft(m)
        f = np.fft.rfftfreq(len(m), 1 / RATE)
        return np.fft.irfft(S / (1.0 + (f / fc) ** 4), len(m))

    def places(r):
        """the kick steps of the second and third round by their place in the part lock's beats: a beat's first step
        when the beat before was off, a later step of its beats, the first step of a beat it has just left"""
        tab = beat_table(r, 0, 0, 24)
        out = {"first": [], "later": [], "after": []}
        for k in range(16, 48):
            on, was = tab[k // 2], tab[k // 2 - 1]
            if b.kind[k % 16] != KICK:
                continue
            if on == 1:
                out["first" if k % 2 == 0 and was == 0 else "later"].append(k)
            elif on == 0 and was == 1 and k % 2 == 0:
                out["after"].append(k)
        return "beats " + "".join("01?"[v] for v in tab[8:16]), out

    def by_place(kinds, fn):                                 # -> ({place: its mean in dB, or None}, the same in words)
        m = {name: float(np.mean([fn(k) for k in ks])) if ks else None for name, ks in kinds.items()}
        return m, ", ".join(f"{name} {m[name]:+.1f} dB ({len(ks)})" if ks else f"{name} none" for name, ks in kinds.items())

    def m5():
        w = int(0.03 * RATE)
        sc = "set DRIFT 0\nseed 12\n"
        dry = run(start(0, sc) + "wait 26b\n").x

        def sub():
            r = run(start(0, sc + "fx 1 SUB\nlock 1 2\n") + "wait 26b\n")
            beats, kinds = places(r)
            dl = lows((r.x - dry).mean(axis=1))

            def rise(k):
                at = int(round(k * step))
                return 10 * np.log10((dl[at:at + w] ** 2).mean() + 1e-12) - 10 * np.log10((dl[at - w:at] ** 2).mean() + 1e-12)

            m, words = by_place(kinds, rise)                 # (first numbers: +27.1, +13.6, -2.6 dB. Before: a step late)
            ok = None not in m.values() and m["first"] > 6.0 and m["later"] > 6.0 and m["after"] < 6.0
            return ok, f"SUB ({beats}), the lows' rise at the kick's start: " + words

        def accent():
            r = run(start(0, sc + "fx 1 ACCENT\nkset 1 WHICH 1\nkset 1 HITS 8\nlock 1 2\n") + "wait 26b\n")
            beats, kinds = places(r)

            def gain(k):
                a, z = int(k * step) + 150, int((k + 1) * step) - 150
                return rms_db(r.x[a:z]) - rms_db(dry[a:z])

            m, words = by_place(kinds, gain)                 # (first numbers: +4.5, +3.8, -0.6 dB)
            ok = None not in m.values() and m["first"] - m["later"] > -2.0 and m["first"] > 1.5 and m["after"] < 1.5
            return ok, f"ACCENT on the KICKS, HITS 8 ({beats}), the step against the dry: " + words

        a, c = tried(sub), tried(accent)
        return a[0] and c[0], "a part lock's kick steps by their place in its beats: " + a[1] + "; " + c[1]

    # L8: RESET ends SUB's sine (before: it rang on over the fresh start). Against the same run with no lock
    def l8():
        pre = start(0, "fx 1 SUB\nkset 1 LENGTH 100\n") + "wait 4b\n"
        end = "wait 4b\nwait 3k\nmark here\nreset\nwait 8b\n"
        ref, r = run(pre + end), run(pre + "lock 1\n" + end)
        at = r.marks["here"]
        n = min(len(ref.x), len(r.x))
        d = (r.x[:n] - ref.x[:n]).mean(axis=1)
        a, z = at + int(0.25 * RATE), at + int(1.25 * RATE)
        before, tail = rms_db(d[at - 512:at]), rms_db(d[a:z])   # (first numbers: -12.0 dB, then -180.0. Before: it rang on)
        return before > -40.0 and tail < -60.0, (
            f"SUB locked on at LENGTH 100, RESET 20 ms after a kick: the sub (the run less the same run with no lock) "
            f"{before:.1f} dB in the 12 ms before RESET, {rms_db(d[at:at + int(0.1 * RATE)]):.1f} dB in the "
            f"100 ms after, {tail:.1f} dB from 0.25 to 1.25 s after (largest sample there {float(np.abs(d[a:z]).max()):.6f})")

    # L9: ACCENT on the KICKS at LENGTH 8 counts HITS over the kicks that play (before: over the whole groove's)
    def l9():
        seed, kicks = 9, [k for k in range(16) if b.kind[k % 8] == KICK]
        sc = f"set LENGTH 8\nseed {seed}\n"
        dry = run(start(0, sc) + "wait 25b\n").x
        x = run(start(0, sc + "fx 1 ACCENT\nkset 1 WHICH 1\nkset 1 HITS 2\nlock 1\n") + "wait 25b\n").x

        def gain(k):
            a, z = int(k * step) + 150, int((k + 1) * step) - 150
            return rms_db(x[a:z]) - rms_db(dry[a:z])

        g = [{k: gain(16 * q + k) for k in kicks} for q in (1, 2)]
        lit = [[k for k in kicks if q[k] > 0.0] for q in g]
        lane = dice_lane(seed, 0x41434E54)
        u = [dice_u16(lane, 0, k) for k in range(16)]
        want = sorted(sorted(kicks, key=lambda k: u[k])[:2])
        was = [s for s in kicks if sum(u[k] < u[s] for k in range(16) if k != s and b.kind[(k - (s & 8)) & 15] == KICK) < 2]
        # (first numbers: [5, 9] twice, as the dice over the kicks that play say; 4.4 before lifted [5, 9, 13])
        return lit[0] == want and lit[1] == want and want != was, (
            f"ACCENT on the KICKS, HITS 2, at LENGTH 8, seed {seed}: of the kick steps that play, {kicks}, lifted in two "
            f"rounds: {lit[0]} and {lit[1]} (dB against the dry: " + ", ".join(f"{k}: {g[0][k]:+.1f}" for k in kicks)
            + f"); the dice over the kicks that play say {want}, over the whole groove's kicks (4.4 before) {was}")

    say("fix44_h1", *tried(h1))
    say("fix44_m2", *tried(m2))
    got = [tried(lambda fx=fx: m4(fx)) for fx in ("ROULETTE", "SWAP")]
    say("fix44_m4", all(g[0] for g in got), "a rule under a finger, KEEP, the finger gone: " + "; ".join(g[1] for g in got))
    say("fix44_m5", *tried(m5))
    say("fix44_l8", *tried(l8))
    say("fix44_l9", *tried(l9))


def test_fixes_45():
    """4.5's small fixes, what 4.4's review left open: a line a fix, with the numbers that tell the engine as fixed from
    4.4's. A scene's keys are its own from the step it lands on (a locked SUB or ACCENT missed its first step there, and
    the scene before's gave a false one); NEW asked while a VARY waits lands as it was sent; ACCENT is at its depth on
    the first step after PLAY and RESET; RESET and a scene landing play the scene's PATTERN from their first step. Each
    line was measured on 4.4's engine first (commit f33ba6b's run) and on the fixed one after; what 4.4 gave is in each
    line's words. The last two lines are the tape under a MIDI clock (an FM-1 showed that fault, 23 December 2026): they
    are shown only until a build has measured them, and what the engine gave before is from a model of it, not from a
    run."""
    import subprocess
    import time
    b = BANK[0]
    step = RATE * 60 / round(b.bpm10 / 10) / 2
    till = time.monotonic() + 300                            # five minutes for all of this, and no run over two

    def run(script, **kw):                                   # (a run that hangs is ended, and says so)
        real, left = subprocess.run, till - time.monotonic()
        if left < 5:
            raise RuntimeError("out of time")
        subprocess.run = lambda *a, **k: real(*a, timeout=min(120.0, left), **k)
        try:
            return Run(script, **kw)
        finally:
            subprocess.run = real

    def tried(fn):                                           # (passed, what was measured), or why it could not be
        try:
            return fn()
        except (Exception, SystemExit) as e:
            return False, "could not measure: " + type(e).__name__ + " " + (" ".join(str(e).split())[:160] or "(no words: the bench host crashed)")

    def told(name, got, marked=True):                        # (not marked: the numbers are shown and nothing fails yet)
        ok, words = got
        say(name, bool(ok) or not marked, words + ("" if marked else f" (shown only, its mark is not set yet: it would say {bool(ok)})"))

    def lows(m, fc=150.0):                                   # (test_sub's: zero-phase, a fourth-order slope over fc)
        S = np.fft.rfft(m)
        f = np.fft.rfftfreq(len(m), 1 / RATE)
        return np.fft.irfft(S / (1.0 + (f / fc) ** 4), len(m))

    def level(d, k, secs):                                   # the level of d over the first secs of step k
        at = int(round(k * step))
        return rms_db(d[at:at + int(secs * RATE)])

    def less(x, ref):                                        # the two runs' difference, mono, as long as both are
        n = min(len(x), len(ref))
        return (x[:n] - ref[:n]).mean(axis=1)

    def ghost(extra, then, bars):                            # test_vary's: the ghost's parts of two bars, 128 steps
        r = run(start(0, "set GHOST 80\nset COLORS 50\nset DRIFT 0\nset PHRASE 1\n" + extra) + then + f"wait {bars * 4 + 1}b\n", block=64)
        return parts(ghost_rows(r, 128))

    cache = {}

    def pattern(extra):                                      # a pattern from its own PLAY, sixteen bars
        if extra not in cache:
            cache[extra] = ghost(extra, "", 16)
        return cache[extra]

    # A scene asked for at beat 5 lands on step 16, the Amen's first kick. Its keys are its own from that step on
    def keys():
        dry = run(start(0) + "wait 21b\n").x
        land = "wait 5b\n{}store\n{}scene\nwait 16b\n"

        def sub():                                           # the scene has SUB locked on where ROLL was
            d = lows(less(run(start(0) + land.format("fx 1 SUB\nlock 1\n", "unlock 1\nfx 1 ROLL\n")).x, dry))
            at, later = level(d, 16, 0.15), level(d, 32, 0.15)
            return later > -40.0 and at > later - 3.0, (
                f"SUB locked on in the scene: the sub (the lows of the run less the dry one) in the 150 ms after the kick it "
                f"lands on {at:.1f} dB, after the same kick two bars on {later:.1f} dB (4.4: none, -180.0, and -15.7)")

        def boom():                                          # SUB was locked on, the scene has BEND (at DEPTH 0) there
            t = run(start(0, "fx 1 SUB\nkset 1 LENGTH 0\nlock 1\n") + land.format("fx 1 BEND\nkset 1 DEPTH 0\n", "fx 1 SUB\nkset 1 LENGTH 0\n")).x
            u = run(start(0) + land.format("fx 1 BEND\nkset 1 DEPTH 0\nlock 1\n", "unlock 1\nfx 1 ROLL\n")).x
            d = lows(less(t, u))
            was, at = level(d, 8, 0.06), level(d, 16, 0.06)
            return was > -40.0 and at < was - 20.0, (
                f"SUB locked on before a scene with another effect on its key (against the same scene landing with no SUB "
                f"before it): the sub in the 60 ms after a kick before the scene {was:.1f} dB, after the kick the scene lands "
                f"on {at:.1f} dB (4.4: -19.7 there too)")

        def accent():                                        # the scene has ACCENT on the KICKS locked on
            x = run(start(0) + land.format("fx 1 ACCENT\nkset 1 WHICH 1\nkset 1 HITS 8\nlock 1\n", "unlock 1\nfx 1 ROLL\n")).x

            def gain(k):
                a, z = int(k * step) + 150, int((k + 1) * step) - 150
                return rms_db(x[a:z]) - rms_db(dry[a:z])

            at, later = gain(16), gain(32)
            return later > 1.5 and abs(at - later) < 2.0, (
                f"ACCENT on the KICKS locked on in the scene: the kick it lands on {at:+.1f} dB against the dry, the same kick "
                f"two bars on {later:+.1f} dB (4.4: -1.9 and +4.8)")

        got = [tried(sub), tried(boom), tried(accent)]
        return all(g[0] for g in got), "a scene lands on a kick: " + "; ".join(g[1] for g in got)

    # NEW asked half a beat before the bar, a VARY already waiting for that bar: pattern 37 as its own PLAY plays it
    def new():
        pw = ghost("pseed 5\n", "wait 30.5b\nvary\nwait 1b\ndice 37\n", 8)
        p5, p37 = pattern("pseed 5\n"), pattern("pseed 37\n")
        before, after = pw[:4] == p5[:4], [pw[i] == p37[i] for i in range(4, 8)]
        return before and all(after) and p5[4] != p37[4], (
            f"VARY asked in bar 8 and NEW (pattern 37) after it, both for bar 9: pattern 5's eight bars before ({before}), "
            f"then the four parts of two bars as pattern 37's own PLAY plays them: {after} (4.4: the first and the third not)")

    # ACCENT locked on from PLAY (RESET is the same start, to the sample: test_reset): the first kick's first 5 ms. The
    # limiter takes most of a louder kick's body back, so 20 ms tell little; its first milliseconds are under it
    def accent():
        acc = "fx 1 ACCENT\nkset 1 WHICH 1\nkset 1 HITS 8\nlock 1\n"
        dry = run(start(0) + "wait 17b\n").x
        x = run(start(0, acc) + "wait 17b\n").x

        def gain(k, secs):
            at = int(round(k * step))
            n = int(secs * RATE)
            return rms_db(x[at:at + n]) - rms_db(dry[at:at + n])

        first, later = gain(0, 0.005), gain(16, 0.005)
        return later > 3.0 and first > later - 3.0, (
            f"ACCENT on the KICKS locked on: the first 5 ms of the first kick after PLAY {first:+.1f} dB against the dry, of "
            f"the same kick two bars on {later:+.1f} dB (4.4: +0.0 and +6.8; their first 20 ms: {gain(0, 0.02):+.1f} and "
            f"{gain(16, 0.02):+.1f} dB)")

    # the scene names pattern 12; another was set by hand, or the dice PLAY rolled were playing
    def seed():
        def reset():
            scene = "set GHOST 70\nset TEMPO 172\nset KIT 2\nset SECT 1\nset PATTERN 12\nstore\n"
            a = run(scene + "reset\nplay\nwait 33b\n")
            r = run(scene + "reset\nplay\nwait 4b\nset PATTERN 40\nwait 4b\nmark here\nreset\nwait 33b\n")
            x = r.x[r.marks["here"]:]
            n = min(len(x), len(a.x))
            diff = np.abs(x[:n] - a.x[:n]).max(axis=1)
            off = np.flatnonzero(diff)
            return len(off) == 0 and n > 300000, (
                f"RESET with PATTERN turned to 40, the scene saved at 12, against that scene's fresh start: {n} samples, "
                f"largest difference {float(diff.max()):g}" + (f", {len(off)} samples differ, the last {off[-1] / RATE:.2f} s in"
                                                             f" (two bars are {16 * 30 / 172:.2f} s)" if len(off) else "")
                + " (4.4: 421,694 samples differed)")

        def scene():
            pn = ghost("pseed 5\n", "wait 31.5b\nset PATTERN 12\nstore\nset PATTERN 0\nscene\n", 8)
            p5, p12 = pattern("pseed 5\n"), pattern("set PATTERN 12\n")
            before, after = pn[:4] == p5[:4], [pn[i] == p12[i] for i in range(4, 8)]
            return before and all(after) and p5[4] != p12[4], (
                f"a scene that names pattern 12 lands on bar 9, pattern 5 playing: its eight bars before ({before}), then the "
                f"four parts of two bars as pattern 12's own PLAY plays them: {after} (4.4: the first not)")

        got = [tried(reset), tried(scene)]
        return all(g[0] for g in got), "; ".join(g[1] for g in got)

    # The tape under a MIDI clock (pvhost's "clock BPM"). The firmware hands the engine the clock's tempo at every beat,
    # a hair from the last one, as no clock's ticks are quite even: REC must find its bars all the same and the loop
    # must stay on the beat. A clock that really changes tempo, and another BARS, must start the tape's bars again
    def clock():
        hair = [0, 3, -2, 1, -3, 2, 0, -1, 3, -3, 1, 2]      # ten-thousandths: a new tempo each beat, 0.06 % end to end
        bpm = round(b.bpm10 / 10)

        def beats(n, at=1.0):                                # (wait 1b is a beat at TEMPO, which pvhost leaves at bpm)
            return "".join(f"clock {bpm * at * (1 + hair[i % 12] * 1e-4):.4f}\nwait 1b\n" for i in range(n))

        r = run(start(0, "set BARS 1\n") + beats(12) + "tape\nwait 2k\nmark on\n" + beats(32) + "mark held\nwipe\n"
                + beats(12) + beats(1, 1.05) + "tape\nwait 2k\nmark armed\n" + beats(5, 1.05) + "mark notyet\n"
                + beats(4, 1.05) + "mark there\nwipe\n"
                + beats(10, 1.05) + "set BARS 0\n" + beats(1, 1.05) + "tape\nwait 2k\nmark bars\n", block=32)
        t = r.t
        row = {m: min(int(np.searchsorted(t["frame"], r.marks[m])), len(t["frame"]) - 1)
               for m in ("on", "held", "armed", "notyet", "there", "bars")}
        at = [int(t["tape"][k]) for k in row.values()]       # 0 empty, 1 armed, 2 the loop is on
        one = np.flatnonzero((np.diff(t["steps"]) != 0) & (t["steps"][1:] % 8 == 0) & (t["tape"][1:] == 2)) + 1
        one = one[(one > row["on"]) & (one < row["held"])]
        worst = float("nan")
        if len(one) > 3:                                     # (a loop of two bars: its place on each bar's one)
            pos = t["tape_pos"][one].astype(float) / 65535.0
            worst = float(np.abs(((pos - pos[2]) * 2 + 0.5) % 1.0 - 0.5)[2:].max() * 4 * 60 / bpm * 1000)
        return at == [2, 2, 1, 1, 2, 1] and len(one) >= 6 and worst < 1.5, (
            f"a clock at {bpm} whose tempo moves by a hair at every beat: REC twelve beats in gives the loop ({at[0]}: "
            f"2 is on), still on eight bars later ({at[1]}) and within {worst:.2f} ms of the beat on {len(one)} bars' "
            f"ones; wiped, the clock 5 % faster and REC a beat later: armed ({at[2]}: 1 is armed), armed six beats on "
            f"({at[3]}), the loop at ten ({at[4]}); another BARS under the clock starts the bars again ({at[5]}) "
            "(before the fix, by a model of the engine: armed and never on, 1 at all six)")

    # The same where the tape's rate only just holds the bars: BARS 4 at 117.65, a third of the output's rate above it
    # and a quarter below. The hair takes the clock to and fro across that, and the rate that fits changes with it: the
    # tape must stay at the slower one and hear its bars there (a rule for the length alone begins them again each time)
    def rate():
        hair = [0, 3, -2, 1, -3, 2, 0, -1, 3, -3, 1, 2]      # (clock()'s)
        r = run(start(0, "set TEMPO 118\nset BARS 2\n")
                + "".join(f"clock {117.65 * (1 + hair[i % 12] * 1e-4):.4f}\nwait 1b\n" for i in range(22))
                + "tape\nwait 2k\nmark rec\n", block=64)
        at = int(r.t["tape"][min(int(np.searchsorted(r.t["frame"], r.marks["rec"])), len(r.t["frame"]) - 1)])
        return at == 2, (
            "a clock a hair either side of 117.65 with BARS 4, where the tape's rate only just holds the bars and the "
            f"rate that fits changes with the hair: REC 22 beats in gives the loop ({at}: 2 is on; by a model of the "
            "engine it is 1, armed, before the fix and with a rule for the length alone)")

    told("fix45_keys", tried(keys))
    told("fix45_new", tried(new))
    told("fix45_accent", tried(accent))
    told("fix45_seed", tried(seed))
    told("fix45_clock_tape", tried(clock), marked=False)
    told("fix45_clock_rate", tried(rate), marked=False)


def test_roll_as_is():
    """ROLL with its third setting at rest (EVEN), in numbers: each take's sum is printed, and nothing is compared
    here (the next change to the roll is held against this run's sums). When that setting became the list of
    characters (4.5), the four takes locked on mid-run came out the sample they went in: e9685262, 8d53b0d5,
    19b6742e and 03adfd1d before and after. The two from PLAY changed, as meant: they are on the bar's grid now."""
    import zlib

    def crc(script):
        try:
            x = Run(script).x
            return "%08x over %d samples at %.1f dB" % (zlib.crc32(np.round(x * 32768.0).astype(np.int32).tobytes()) & 0xFFFFFFFF, len(x), rms_db(x.mean(axis=1)))
        except (Exception, SystemExit) as e:
            return "could not measure: " + type(e).__name__
    takes = [("locked on after a bar, as a fresh key has it", start(0) + "wait 4b\nlock 1\nwait 13b\n"),
             ("eighth triplets, bent down", start(0, "kset 1 RATE 5\nkset 1 BEND -10\n") + "wait 4b\nlock 1\nwait 13b\n"),
             ("3/16, bent up, in the second groove", start(1, "kset 1 RATE 3\nkset 1 BEND 6\n") + "wait 6b\nlock 1\nwait 11b\n"),
             ("the ghost's own rolls, pattern 5", start(0, "set GHOST 80\npseed 5\n") + "wait 33b\n"),
             ("locked on from PLAY", start(0, "lock 1\n") + "wait 17b\n"),
             ("quarters, locked on from PLAY", start(0, "kset 1 RATE 2\nlock 1\n") + "wait 17b\n")]
    say("roll_as_is", True, "; ".join(f"{name}: {crc(script)}" for name, script in takes))


def test_roll_chars():
    """ROLL's characters, K3 with the key held (CHAR): what the repeats do as they go. A line a character, measured
    where the head is moved (a repeat: while a repeater runs nothing else moves it) and in the sound. ROLL is locked
    on a bar in, on the Amen's kick at step 8, in sixteenths unless a line says otherwise."""
    b = BANK[0]
    step = RATE * 60 / round(b.bpm10 / 10) / 2               # samples a step (an eighth note)
    t0 = int(round(8 * step))                                # where the roll begins
    MARKED = True                                            # (False: the numbers are shown and nothing fails)

    def told(name, got):
        ok, words = got
        say(name, bool(ok) or not MARKED, words + ("" if MARKED else f" (shown only, its mark is not set yet: it would say {bool(ok)})"))

    def tried(fn):
        try:
            return fn()
        except (Exception, SystemExit) as e:
            return False, "could not measure: " + type(e).__name__ + " " + (" ".join(str(e).split())[:160] or "(no words: the bench host crashed)")

    def take(sets, bars=3, block=16):
        return Run(start(0, sets) + "wait 4b\nlock 1\n" + f"wait {bars * 4}b\n", block=block)

    def moves(r, a=0.0, z=1e9, base=None):
        """the places (in steps from the roll's begin, or from base) at which the head was moved, from a to z"""
        h, f = r.t["head_fine"].astype(np.float64) / 256.0, r.t["frame"].astype(np.float64)
        d = np.diff(h)
        k = np.flatnonzero((d < 0) | (d > 4 * r.block)) + 1
        at = (f[k] - r.block - (t0 if base is None else base)) / step
        return at[(at >= a) & (at < z)]

    def level(r, k, iv=0.5):                                 # the k-th repeat's level
        a, z = t0 + int((k * iv) * step) + 64, t0 + int(((k + 1) * iv) * step) - 64
        return rms_db(r.mono[a:z])

    even = {}

    def plain():
        if "r" not in even:
            even["r"] = take("")
        return even["r"]

    def grid():                                              # EVEN: sixteen to the bar, and the bar after it
        m = moves(plain(), 0.25, 16.25)
        gaps = np.diff(m)
        return len(m) == 32 and float(np.abs(gaps - 0.5).max()) < 0.02, (
            f"EVEN: {len(m)} repeats in two bars, the gaps between them {float(gaps.min()):.3f} to {float(gaps.max()):.3f} of a step")

    def fade():
        f, sw, e = take("kset 1 CHAR -1\n"), take("kset 1 CHAR 8\n"), plain()
        f0, f12, s0, s15, e0, e12 = level(f, 0), level(f, 12), level(sw, 0), level(sw, 15), level(e, 0), level(e, 12)
        return f12 < f0 - 12.0 and s0 < s15 - 12.0 and abs(e12 - e0) < 3.0, (
            f"FADE: the first repeat {f0:.1f} dB, the thirteenth {f12:.1f}; SWELL: the first {s0:.1f}, the sixteenth {s15:.1f}; "
            f"EVEN: {e0:.1f} and {e12:.1f}")

    def old():                                               # what RAMP had saved: left is FADE, far right SWELL
        a = np.array_equal(take("kraw 1 3 -20\n", block=256).x, take("kset 1 CHAR -1\n", block=256).x)
        z = np.array_equal(take("kraw 1 3 20\n", block=256).x, take("kset 1 CHAR 8\n", block=256).x)
        d = not np.array_equal(take("kset 1 CHAR -1\n", block=256).x, take("kset 1 CHAR 8\n", block=256).x)
        return a and z and d, f"a number RAMP saved: -20 plays as FADE ({a}), +20 as SWELL ({z}), and the two are not one ({d})"

    def slows():
        m = moves(take("kset 1 CHAR 1\n", bars=5), 0.02, 32.0) + 0.01   # (a repeat on a beat's line is seen a block early)
        per = [int(((m >= 2 * k) & (m < 2 * k + 2)).sum()) for k in range(8)]
        gaps = np.diff(m)
        again = m[(m >= 16.0) & (m < 18.0)]
        return per[0] >= 3 and per[0] > per[2] > per[5] and float(gaps.min()) > 0.15 and len(again) >= 3, (
            f"SLOWS: repeats a beat, eight beats: {per}, the shortest gap {float(gaps.min()):.3f} of a step, and after two "
            f"bars from the top: {len(again)} in the beat")

    def swing():
        g = np.diff(moves(take("kset 1 CHAR 2\n"), 0.25, 8.25))
        lo, hi = g[1::2], g[0::2]
        if float(lo.mean()) > float(hi.mean()):
            lo, hi = hi, lo
        return len(g) >= 14 and abs(float(hi.mean()) / float(lo.mean()) - 2.0) < 0.25 and float(np.ptp(hi)) < 0.03 and float(np.ptp(lo)) < 0.03, (
            f"SWING: the gaps take turns, {float(hi.mean()):.3f} and {float(lo.mean()):.3f} of a step ({len(g)} of them in a bar)")

    def figures():
        g, t, e = take("kset 1 CHAR 3\n"), take("kset 1 CHAR 4\n"), plain()
        ng, nt, ne = len(moves(g, 7.75, 15.75)), len(moves(t, 7.75, 15.75)), len(moves(e, 7.75, 15.75))
        tg = sorted(set(int(round(v * 2)) % 8 for v in moves(t, 7.75, 15.75)))
        gg = sorted(set(int(round(v * 2)) % 8 for v in moves(g, 7.75, 15.75)))
        return ne == 16 and ng == 12 and nt == 6 and tg == [0, 3, 6] and gg == [0, 2, 3, 4, 6, 7], (
            f"in the roll's second bar EVEN has {ne} repeats, GALLOP {ng} at the places {gg} of every eight, 3-3-2 {nt} at {tg}")

    def pair():
        r = take("kset 1 CHAR 5\n")
        f = r.t["frame"]
        sl = r.t["slice"][(f > t0 + 0.6 * step) & (f < t0 + 8 * step)]
        runs = [int(sl[0])] + [int(v) for u, v in zip(sl[:-1], sl[1:]) if v != u]
        ok, bad, jump, quiet, worst = follow(Run(start(0, "kset 1 CHAR 5\n") + "wait 4b\nlock 1\nwait 12b\n", block=32, bank=NOTOP))
        share = ok / max(1, ok + bad)
        return set(runs) == {8, 10} and len(runs) >= 14 and share >= 0.97 and ok > 300, (
            f"PAIR: the slices that sound in the roll's first bar: {runs[:8]}... ({len(runs)} turns); the playhead goes where "
            f"the sound goes in {100 * share:.2f} % of {ok + bad} windows (worst match {worst:.2f}, {jump} more hold a jump)")

    def dice():
        def bar2(seed):
            r = take(f"pseed {seed}\nkset 1 CHAR 6\n", bars=5)
            return r, [sorted(set(int(round(v * 2)) % 8 for v in moves(r, 8.0 * k - 0.25, 8.0 * k + 7.75))) for k in range(1, 4)]

        def rule(seed):                                      # the rule written again: a bar's figure is eight bits of
            s = dice_lane(0x50415454, seed)                  # the pattern's seed, five further on each bar, four bars
            return [[i for i in range(8) if ((s >> (((k + 1) & 3) * 5)) | 0x11) >> i & 1] for k in range(1, 4)]
        (a, fa), (a2, _), (c, fc), (d, fd) = bar2(5), bar2(5), bar2(37), bar2(12)
        same = np.array_equal(a.x, a2.x)
        spelt = fa == rule(5) and fc == rule(37) and fd == rule(12)
        full = sum(len(bar) == 8 for bar in fa + fc + fd)
        return same and spelt and full <= 1 and len({str(fa), str(fc), str(fd)}) == 3, (
            f"DICE: the places of every eight that sound, bar by bar: pattern 5 {fa}, pattern 37 {fc}, pattern 12 {fd}: "
            f"what the pattern's seed spells, the first and the fifth in every one ({spelt}); all eight, as EVEN has "
            f"them, in {full} of the nine bars; the same pattern twice is the same sound ({same})")

    def any_():
        e = take("pseed 5\n", block=256).x
        runs = {n: take(f"pseed {n}\nkset 1 CHAR 7\n", block=256).x for n in (5, 37, 12, 3, 40)}
        again = take("pseed 5\nkset 1 CHAR 7\n", block=256).x
        never = all(not np.array_equal(x, e) for x in runs.values())
        kinds = len({x[t0:t0 + int(16 * step)].tobytes() for x in runs.values()})
        r = Run(start(0, "pseed 5\nkset 1 CHAR 7\n") + "wait 4b\nlock 1\nwait 8b\nmark here\nreset\nwait 4b\nlock 1\nwait 8b\n")
        back = np.array_equal(r.x[r.marks["here"]:][:int(11.5 * 2 * step)], r.x[:int(11.5 * 2 * step)])
        return never and kinds >= 2 and np.array_equal(again, runs[5]) and back, (
            f"ANY: five patterns give {kinds} different rolls, none of them EVEN's ({never}); the same pattern twice is the "
            f"same roll ({np.array_equal(again, runs[5])}), and after RESET again ({back})")

    def keep():                                              # KEEP's two bars: DICE's two figures of them, round and round
        def bars(script):
            r = Run(start(0, "pseed 5\nkset 1 CHAR 6\n") + "wait 4b\nlock 1\n" + script, block=16)
            return [sorted(set(int(round(v * 2)) % 8 for v in moves(r, 8.0 * k - 0.25, 8.0 * k + 7.75))) for k in range(4, 11)]
        kept, free = bars("wait 12b\nkeep\nwait 36b\n"), bars("wait 48b\n")
        held = all(kept[i] == kept[i + 2] for i in range(len(kept) - 2))
        moved = any(free[i] != free[i + 2] for i in range(len(free) - 2))
        four = all(free[i] == free[i + 4] for i in range(len(free) - 4))
        return held and moved and four, (
            f"DICE under KEEP: the figures bar by bar {kept[:4]} (every second one the same: {held}); left free "
            f"{free[:4]}... (four bars of them, then again: {four}; two alike would tell nothing: {not moved})")

    def play():                                              # locked on from PLAY, in quarters: on the beats
        r = Run(start(0, "kset 1 RATE 2\nlock 1\n") + "wait 9b\n", block=16)
        m = moves(r, 0.5, 16.0, base=0)
        off = np.abs(m / 2.0 - np.round(m / 2.0)) * 2.0
        return len(m) >= 6 and float(off.max()) < 0.05, (
            f"quarters, locked on from PLAY: the repeats fall at the steps {[round(float(v), 2) for v in m[:6]]} "
            f"(until 4.5 a step late: 1, 3, 5)")

    told("roll_grid", tried(grid))
    told("roll_fade", tried(fade))
    told("roll_old", tried(old))
    told("roll_slows", tried(slows))
    told("roll_swing", tried(swing))
    told("roll_figures", tried(figures))
    told("roll_pair", tried(pair))
    told("roll_dice", tried(dice))
    told("roll_any", tried(any_))
    told("roll_keep", tried(keep))
    told("roll_play", tried(play))


TESTS = [test_playhead_plain, test_playhead_played, test_playhead_ghost, test_slip, test_reset, test_ghost, test_keep,
         test_controls, test_library, test_roulette, test_swap, test_accent, test_sub, test_keys, test_dice, test_speaker, test_top, test_odds, test_lock_rest, test_levels, test_tape, test_scene, test_sections, test_fill, test_rules,
         test_pattern, test_vary, test_autofill, test_blocks, test_pieces, test_idle,
         test_hands, test_qa_release, test_qa_glide, test_qa_nofill_tap, test_yours, test_learn, test_fixes_44, test_fixes_45,
         test_roll_as_is, test_roll_chars]

if __name__ == "__main__":
    want = sys.argv[1:]
    for t in TESTS:
        if not want or any(w in t.__name__ for w in want):
            t()
    bad = [n for n, ok, _ in RESULTS if not ok]
    print(f"\n{len(RESULTS) - len(bad)} of {len(RESULTS)} passed" + (": FAILED " + ", ".join(bad) if bad else ""))
    sys.exit(1 if bad else 0)
