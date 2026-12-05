#!/usr/bin/env python3
"""PIKOVIBE for the FM-1 - the engine's tests. They play scripts through the real engine on the bench (pvhost.c) and
measure what came out.  python3 fm1/test/test_engine.py [name ...]
SPDX-License-Identifier: MIT - Copyright (c) 2026 Evan (ewlusky)."""
import re
import sys

import numpy as np

from bench import BANK as BANKFILE, FM1, RATE, Run, corr, dicetest, load_bank, resample

BANK, KITS = load_bank()
GROOVES = [i for i, b in enumerate(BANK) if b.sect >= 0]
DRY = "set GHOST 0\nset DRIVE 0\nset AGE 0\nset WIDTH 0\n"
# what the eleven black keys hold in a fresh scene (pv_map.h PV_KEYS); a script names a key by its number or its effect
PADS = ["ROLL", "BEND", "STOP", "SCRATCH", "STRETCH", "SWEEP", "CRUSH", "COMB", "ECHO", "VERB", "REVERSE"]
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


def follow(r, skip_pads=0, nb=4):
    """How many 3 ms windows of the sound are the section at the place the playhead said. Windows in which the head
    jumped, or just after it went to another section, are counted apart: there two readers cross over for 2 ms."""
    n = r.block
    t = r.t
    ok = bad = jump = quiet = 0
    worst = 1.0
    head = t["head_fine"] / 256.0
    pcm, blen = {}, {}
    xf = -(-96 // n) + 1                                     # the crossfade (96 samples), in blocks, and one for its tail
    for k in range(nb, len(head)):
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
        if (np.abs(sp) > 1.6).any():
            jump += 1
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
        worst = min(worst, c)
    return ok, bad, jump, quiet, worst


def test_playhead_plain():
    """Every groove of every kit, just playing: the sound is the groove at the playhead, in every window."""
    tot = 0
    for i in GROOVES:
        b = BANK[i]
        ok, bad, jump, _, worst = follow(Run(start(i) + "wait 16b\n", block=32))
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
    r = Run(start(0) + PLAYED, block=32)
    ok, bad, jump, quiet, worst = follow(r)
    share = ok / max(1, ok + bad)
    say("playhead, played", share >= 0.985 and ok > 5000,
        f"{100 * share:.2f} % of {ok + bad} windows match; {jump} more hold a jump (two readers crossing for 2 ms)")


def test_playhead_ghost():
    """The ghost all in, every tape trick allowed, colours off: the playhead still shows where the sound is."""
    r = Run(start(0, "set GHOST 100\nset COLORS 0\nseed 7\n") + "wait 64b\n", block=32)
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
kset 2 DEPTH 100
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
    say("keep", held and varied and loose >= 6,
        f"kept: {sum(len(v) == 1 for v in by.values())} of 16 steps the same every time round over {len(rows[16:]) // 16} rounds; "
        f"free again: {loose} of 16 steps change")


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
    head = "set GHOST 40\nset AGE 20\nset BARS 0\nseed 8\n"
    go = "store\nreset\nplay\n" + TOUR
    base = Run(head + go).x
    sounds, dead, twins = {}, [], []
    for p in ps:
        hi = {"KIT": len(KITS) - 1, "SECT": KITS[0].nsec - 1}.get(p["id"], p["hi"])
        cur = {"GHOST": 40, "AGE": 20, "BARS": 0}.get(p["id"], p["d"])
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


def test_library():
    """Every effect of the library, on a key: it changes the sound and stays in bounds; pressure and each of its
    settings change it, no two settings the same way; let go, the break is back."""
    lib = library()
    b = BANK[0]
    spb = RATE * 60 / round(b.bpm10 / 10)
    a0, a1, a2 = int(4 * spb), int(12 * spb), int(22 * spb)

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
        for st in e["sets"]:
            alt = st["hi"] if abs(st["hi"] - st["d"]) >= abs(st["lo"] - st["d"]) else st["lo"]
            y = go(e, f"kset 1 {st['name']} {alt}\n")[a0:a1]
            nsets += 1
            if np.array_equal(y, hold):
                bad.append(f"{e['name']} {st['name']} changes nothing")
            for other, z in alts.items():
                if np.array_equal(y, z):
                    bad.append(f"{e['name']} {st['name']} and {other} do the same")
            alts[st["name"]] = y
    say("library", not bad and len(lib) == 32 and lo[0] > -24 and hi[0] < -8,
        f"{len(lib)} effects and their {nsets} settings each change the sound, held levels from {lo[0]:.1f} dB ({lo[1]}) to {hi[0]:.1f} dB ({hi[1]}), "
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
    scene = "".join(f"fx {i + 1} {k}\n" for i, k in enumerate(keys)) + "set GHOST 100\nseed 6\n"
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
    """The dice core (app/pv_dice.h) keeps its promises: dicetest.c counts them."""
    ok, lines = dicetest()
    bad = [ln for ln in lines if ln.startswith("FAIL")]
    say("dice", ok and not bad, lines[-1] + (": " + "; ".join(bad) if bad else
        " (the same roll for the same question, fair chances, ranks that are a shuffle, thinning that only adds and comes back, variations held, a wanderer with no jumps, the finds)"))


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
    adds beats, each pattern plays twice, the same seed plays it again, KEEP holds it, RESET starts it again, and what
    the screen is told (pv_lock_beats) is what happens."""
    out, ok = [], True
    beats = 64
    def go(lv, seed=9, extra=""):
        return Run(start(0, f"fx 1 KILL\nkset 1 FADE 0\nseed {seed}\nlock 1 {lv}\n") + extra + f"wait {beats}b\n", block=128)
    runs = {lv: go(lv) for lv in (1, 2, 3)}
    tab = {lv: beat_table(runs[lv], 0, 0, beats) for lv in runs}
    counts = all(sum(tab[lv][p * 8:p * 8 + 8]) == 2 * lv and -1 not in tab[lv] for lv in tab for p in range(beats // 8))
    nested = all(a <= b <= c for a, b, c in zip(tab[1], tab[2], tab[3]))
    twice = all(tab[lv][p * 8:p * 8 + 8] == tab[lv][p * 8 + 8:p * 8 + 16] for lv in tab for p in range(0, beats // 8, 2))
    kinds = len({tuple(tab[2][p * 8:p * 8 + 8]) for p in range(0, beats // 8, 2)})
    ok &= counts and nested and twice and kinds >= 3
    out.append(f"on for 2, 4 and 6 of every eight beats: {counts}; more lock only adds beats: {nested}; each pattern plays twice: {twice}, "
               f"{kinds} different ones in {beats // 16}")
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
    r = Run(start(0, "fx 1 KILL\nkset 1 FADE 0\nseed 9\nlock 1 2\n") + "wait 16b\nlock 1 3\nwait 16b\nlock 1 2\nwait 32b\n", block=128)
    t = beat_table(r, 0, 0, beats)
    back = t[:16] == tab[2][:16] and t[17:32] == tab[3][17:32] and t[33:] == tab[2][33:]
    ok &= back
    out.append(f"turned up and back, the same beats are there: {back}")
    # KEEP holds the two bars it took; free again, the dice are where they would have been
    r = Run(start(0, "fx 1 KILL\nkset 1 FADE 0\nseed 9\nlock 1 2\n") + "wait 35e\nkeep\nwait 61e\nkeep\nwait 32b\n", block=128)
    plain = beat_table(go(2, extra="wait 16b\n"), 0, 0, 80)
    t = beat_table(r, 0, 0, 80)
    held = all(t[b] == plain[17 - ((17 - b) % 8)] for b in range(19, 47)) and len({tuple(plain[b:b + 8]) for b in range(16, 48, 8)}) > 1
    free = t[49:] == plain[49:]
    ok &= held and free
    out.append(f"KEEP holds the pattern of its two bars while the dice would have moved on: {held}; free again, they are where they would have been: {free}")
    # RESET: the scene's part lock from the top, to the sample
    scene = "fx 1 KILL\nkset 1 FADE 0\nseed 9\nlock 1 2\n"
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
    # scenes a version with fewer numbers kept (3.1: 68 a scene) grow in place
    grown = True
    try:
        Run("grow 68\ngrow 1\ngrow 23\n")
    except RuntimeError:
        grown = False
    ok &= grown
    out.append(f"3.1's scenes grow into this version's in place: {grown}")
    say("odds", bool(ok), "; ".join(out))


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


def step_brk(t, lo, hi):
    """which section each of the steps lo..hi-1 played: the one its reader was in, three blocks into the step"""
    ks = new_steps(t)
    return {int(t["steps"][k]): int(t["brk"][k + 3]) for k in ks if lo <= t["steps"][k] < hi}


def test_sections():
    """A kit's grooves. SECTION and KIT change on the next eighth note and in place (no step lost, the bar's own step),
    the sound is the new groove at the playhead, a kit with fewer grooves takes its last, a one-bar groove plays twice
    in the two bars, and the ghost's cuts to another groove stay inside the kit."""
    punk = next(k for k in KITS if k.nsec == 4)
    small = next(k for k in KITS if k.nsec == 2)
    r = Run(start(punk.sec[0]) + f"wait 2.3b\nset SECT 1\nwait 3.9b\nset SECT 2\nwait 5.1b\nset SECT 3\nwait 9b\nset KIT {small.index}\nwait 4.2b\n", block=32)
    t = r.t
    ch = np.flatnonzero((np.diff(t["sect"]) != 0) | (np.diff(t["kit"]) != 0)) + 1
    landed = [(int(t["steps"][k]), int(t["kit"][k]), int(t["sect"][k])) for k in ch]
    # asked for in steps 4, 12, 22 and 40: each is there on the step after, and the kit of two grooves takes its last
    want = [(5, punk.index, 1), (13, punk.index, 2), (23, punk.index, 3), (41, small.index, 1)]
    in_place = all(t["steps"][k] == t["steps"][k - 1] + 1 and t["base_slice"][k] == t["steps"][k] % 16 for k in ch)
    plays = step_brk(t, 0, 10 ** 9)
    right = all(b == KITS[int(t["kit"][k])].sec[int(t["sect"][k])] for k in new_steps(t)[:-1] for b in [plays[int(t["steps"][k])]])
    ok, bad, jump, _, worst = follow(r)
    # the one-bar groove: the playhead crosses the screen once in two bars, and the second bar is the first again
    d = Run(start(punk.sec[3]) + "wait 16b\n", block=32)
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
        f"asked for in the middle of a step, SECTION B, C, D and another KIT each landed on the next step, in place: {landed == want and in_place}; "
        f"every step played the groove shown: {right}; {ok} windows at the playhead, {bad} off (worst match {worst:.2f}); "
        f"a one-bar groove's playhead is within {100 * grid:.1f} % of its place across two bars and the second bar is the first again (match {twice:.3f}); "
        f"the ghost all in read {len(seen)} of the kit's {len(amen.sec) + len(amen.fill)} sections and none of another kit's: {inside}")


def test_fill():
    """FILL. Tapped: the kit's fill from the next eighth note to the bar line, the groove back in place. Held: bar after
    bar, a kit's two fills in turn, to the bar line after the hand lets go. A SECTION asked for meanwhile comes in at
    that bar line. The sound is the fill at the playhead. A kit with no fill: the ghost goes all in while it is held."""
    kit = KITS[0]
    a, b, fl = kit.sec[0], kit.sec[1], kit.fill[0]
    # tapped in step 18 (the bar's third), for less than a step
    r = Run(start(a) + "wait 9.3b\nfill on\nwait 0.1b\nfill off\nwait 6.6b\n", block=32)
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
def test_blocks():
    a = Run(start(0, "set WIDTH 60\n") + "wait 16b\n", block=256).x
    b = Run(start(0, "set WIDTH 60\n") + "wait 16b\n", block=128).x
    c = Run(start(0, "set WIDTH 60\n") + "wait 16b\n", block=64).x
    n = min(len(a), len(b), len(c))
    d1, d2 = np.abs(a[:n] - b[:n]).max(), np.abs(a[:n] - c[:n]).max()
    say("blocks", d1 < 0.02 and d2 < 0.02, f"blocks of 256, 128 and 64 frames play the same music (largest difference {max(d1, d2):.4f})")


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


TESTS = [test_playhead_plain, test_playhead_played, test_playhead_ghost, test_slip, test_reset, test_ghost, test_keep,
         test_controls, test_library, test_keys, test_dice, test_odds, test_levels, test_tape, test_scene, test_sections, test_fill, test_blocks, test_idle,
         test_hands]

if __name__ == "__main__":
    want = sys.argv[1:]
    for t in TESTS:
        if not want or any(w in t.__name__ for w in want):
            t()
    bad = [n for n, ok, _ in RESULTS if not ok]
    print(f"\n{len(RESULTS) - len(bad)} of {len(RESULTS)} passed" + (": FAILED " + ", ".join(bad) if bad else ""))
    sys.exit(1 if bad else 0)
