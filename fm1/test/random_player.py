#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""PIKOVIBE for the FM-1 in other people's hands: players who press, turn and play anything at all, on fm1-base's
simulated FM-1 (the real app and engine; only the hardware is pretended).

    python3 fm1/test/random_player.py SIMULATOR OUTDIR [FIRST [HOWMANY [SECONDS]]]

SIMULATOR is app/build/host/pikovibe_host (tools/build.py app --host), best with the sanitizers in it (fm1/build.sh
host makes one so). Each player is a number, the same every time: it has an FM-1 of its own and SECONDS seconds with
it: keys with velocity and pressure, every button tapped, held and two at a time, every knob, the gestures of the manual
(locks, the tape and its layers, KEEP, RESAMPLE, A/B, scenes, tap tempo), notes and a clock over MIDI, a kit from the
computer whole, in pieces and damaged, the headphone jack, MASTER, a screen reader, a flash that refuses, the power gone
at any moment. Then the hands are off, and what must hold is asked:

  - PLAY stops what plays, and REC held wipes the tape's loop.
  - STOP is silence, whatever is locked: 15 seconds later nothing is over -60 dB. (An ECHO with its REPEATS up may ring
    on: then HOME held must end it.)
  - PLAY is music again, and STOP is silence again.
  - Nothing was ever over full scale, and no canvas was cut.
  - What SAVE kept is what is there after the power was gone: every setting of the scene.
  - Nothing hangs, and the sanitizers find nothing.

A player who found something leaves OUTDIR/player_N.txt: a script the simulator plays again (SIMULATOR SCRIPT OUTDIR).
Exit code 0: nobody found anything.
"""
import os
import pathlib
import pty
import queue
import random
import re
import subprocess
import sys
import threading
import time
from concurrent.futures import ThreadPoolExecutor

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "tools"))
import pvu                                                              # noqa: E402  (the kit page's messages)

BTN = "FX SEL ENV LFO EDIT GLO HOME SAVE ARP SEQ PLAY REC OCT- OCT+".split()
ENC = "SELECT ALGO PRESET K1 K2 K3 K4".split()
MAP = (HERE.parent / "app" / "pv_map.h").read_text()
SETTINGS = re.findall(r"X\(P_(\w+),", MAP)
ECHO = re.findall(r'X\((FX_\w+), +"', MAP).index("FX_ECHO")              # the library's numbers are its order
SCENE = SETTINGS + ["locks", "odds"] + [f"key{k}{m}" for k in range(1, 12) for m in ("", ".1", ".2", ".3")]
QUIET = -60.0                                                           # dB: silence
HANG = 90                                                               # seconds without an answer


class Hang(Exception):
    pass


class Gone(Exception):
    pass


class Fm1:
    """one simulated FM-1: its script goes in as it is written, its answers come back at once"""

    def __init__(self, exe, out):
        rd, wr = os.pipe()
        term, side = pty.openpty()                                      # (a terminal: each line comes as it is printed)
        self.p = subprocess.Popen([exe, f"/dev/fd/{rd}", out], stdin=subprocess.DEVNULL, stdout=side, stderr=side,
                                  pass_fds=(rd,))
        os.close(rd)
        os.close(side)
        self.to = os.fdopen(wr, "w")
        self.term, self.lines, self.said, self.script, self.n = term, queue.Queue(), [], [], 0
        threading.Thread(target=self._read, daemon=True).start()

    def _read(self):
        rest = b""
        while True:
            try:
                got = os.read(self.term, 65536)
            except OSError:                                             # (the other end closed)
                got = b""
            if not got:
                break
            *whole, rest = (rest + got).split(b"\n")
            for line in whole:
                self.lines.put(line.decode(errors="replace").rstrip("\r"))
        if rest:
            self.lines.put(rest.decode(errors="replace"))
        self.lines.put(None)

    def say(self, line, keep=True):
        if keep:
            self.script.append(line)
        try:
            self.to.write(line + "\n")
        except (BrokenPipeError, ValueError):
            raise Gone from None

    def ask(self, *what):
        """-> what the app says of itself, by name (a script's "expect" with a value nothing has)"""
        self.n += 1
        for w in what:
            self.say(f"expect {w} {'9999' if w == 'peak_db_min' else '987654321'}", keep=False)
        self.say(f"echo @@{self.n}", keep=False)
        try:
            self.to.flush()
        except (BrokenPipeError, ValueError):
            raise Gone from None
        got, end = [], time.monotonic() + HANG
        while True:
            try:
                line = self.lines.get(timeout=max(0.1, end - time.monotonic()))
            except queue.Empty:
                raise Hang from None
            if line is None:
                raise Gone
            if line == f"@@{self.n}":
                break
            m = re.match(r"FAIL expect (\S+) == 987654321, got (-?\d+)$", line) or \
                re.match(r"FAIL (peak) (-?[\d.]+) dBFS", line)
            if m:
                got.append(float(m[2]) if m[1] == "peak" else int(m[2]))
            else:
                self.said.append(line)
        if len(got) != len(what):
            raise Gone
        return got if len(what) > 1 else got[0]

    def close(self):
        try:
            self.to.close()
        except BrokenPipeError:
            pass
        try:
            self.p.wait(HANG)
        except subprocess.TimeoutExpired:
            self.kill()
            raise Hang from None
        while True:
            line = self.lines.get()
            if line is None:
                break
            self.said.append(line)
        os.close(self.term)

    def kill(self):
        self.p.kill()
        self.p.wait()


class Player:
    """somebody at the panel"""

    def __init__(self, seed, fm1, seconds, kits):
        self.r, self.f, self.left, self.kits = random.Random(seed), fm1, seconds * 1000.0, kits
        self.keys, self.btns, self.notes = set(), set(), set()
        self.sent = False
        r = self.r
        # everybody has habits: what this one does a lot, now and then, or never
        self.does = [(d, r.choice((0, 1, 1, 2, 4)) * w) for d, w in (
            (self.tap, 5), (self.hold, 3), (self.two, 2), (self.slices, 5), (self.effects, 5), (self.lock, 3),
            (self.page, 4), (self.knob, 4), (self.tape, 3), (self.keep, 1), (self.scene, 1), (self.kit, 1),
            (self.tempo, 1), (self.strum, 1), (self.rest, 4), (self.notes_in, 3), (self.clock, 1), (self.noise, 1),
            (self.computer, 1), (self.whole_kit, 0.2), (self.jack, 0.5), (self.master, 0.5), (self.power, 0.3),
            (self.flash, 0.3), (self.cable, 0.3), (self.reader, 0.3), (self.away, 0.1), (self.factory, 0.1),
            (self.older, 0.1))]
        if not any(w for _, w in self.does):
            self.does = [(d, 1) for d, _ in self.does]

    # the panel, one thing at a time
    def do(self, line, ms=2):
        self.f.say(line)
        self.left -= ms

    def wait(self, ms=None):
        ms = int(self.r.choice((2, 5, 20, 60, 150, 400, 1000, 2500)) * self.r.uniform(0.5, 1.5)) if ms is None else int(ms)
        if ms > 0:
            self.do(f"wait {ms}", ms)

    def press(self, b):
        self.btns.add(b)
        self.do(f"press {b}")

    def release(self, b):
        self.btns.discard(b)
        self.do(f"release {b}")

    def down(self, k, vel=None, lean=None):
        r = self.r
        self.keys.add(k)
        self.do(f"key {k} down {vel or r.choice((1, 20, 64, 100, 127, r.randint(1, 127)))} "
                f"{r.choice((0, 0, 30, 80, 127, r.randint(0, 127))) if lean is None else lean}")

    def up(self, k):
        self.keys.discard(k)
        self.do(f"key {k} up")

    def turn(self, e, n, gap=None):
        gap = self.r.choice((1, 5, 20, 80)) if gap is None else gap
        if n:
            self.do(f"turn {e} {n} {gap}", abs(n) * gap)

    def some(self):
        return self.r.choice((-1, 1)) * self.r.choice((1, 1, 1, 2, 3, 5, 12, 40, 120))

    # what people do
    def tap(self):
        self.do(f"tap {self.r.choice(BTN)}", 80)

    def hold(self):
        b = self.r.choice(BTN)
        self.press(b)
        self.wait(self.r.choice((100, 450, 700, 700, 1500, 3000)))
        if self.r.random() < 0.9:                                       # (or it stays down, for a while or for good)
            self.release(b)

    def two(self):
        a, b = self.r.sample(BTN, 2)
        self.press(a)
        self.wait(self.r.choice((5, 100, 700)))
        self.press(b)
        self.wait(self.r.choice((5, 100, 700, 1500)))
        for x in self.r.sample((a, b), 2):
            self.release(x)

    def slices(self):
        r, mine = self.r, []
        for _ in range(r.choice((1, 1, 2, 3, 6))):
            mine.append(f"w{r.randrange(16)}")
            self.down(mine[-1])
            self.wait(r.choice((0, 10, 60, 250)))
        self.lean(mine)
        for k in r.sample(mine, len(mine)):
            if r.random() < 0.93:
                self.up(k)

    def lean(self, mine):
        for _ in range(self.r.choice((0, 1, 4))):
            self.down(self.r.choice(mine))                              # (the same key again: another pressure)
            self.wait(self.r.choice((5, 30, 150)))
        self.wait()

    def effects(self):
        r, mine = self.r, []
        for _ in range(r.choice((1, 1, 1, 2, 4))):
            mine.append(f"b{r.randrange(11)}")
            self.down(mine[-1])
            self.wait(r.choice((0, 10, 200)))
        for _ in range(r.choice((0, 1, 3))):
            self.turn(r.choice(("K1", "K2", "K3", "K4", "SELECT")), self.some())
        self.lean(mine)
        for k in r.sample(mine, len(mine)):
            if r.random() < 0.93:
                self.up(k)

    def lock(self):
        k = f"b{self.r.randrange(11)}"
        self.down(k)
        self.wait(40)
        if self.r.random() < 0.5:                                       # another effect for the key, any of them
            self.turn("SELECT", self.r.randint(-21, 21), 5)
        for e in self.r.sample(("K1", "K2", "K3"), self.r.randrange(4)):
            self.turn(e, self.some(), 5)
        self.turn("K4", self.r.choice((1, 2, 3, 4, 4, 4, -4)), 20)
        self.up(k)

    def page(self):
        self.do(f"tap {self.r.choice(('HOME', 'LFO', 'ENV', 'EDIT', 'GLO', 'LFO'))}", 80)
        for _ in range(self.r.randrange(5)):
            self.turn(self.r.choice(("K1", "K2", "K3", "K4")), self.some())
            self.wait(self.r.choice((0, 50, 400)))

    def knob(self):
        self.turn(self.r.choice(ENC), self.some())

    def tape(self):
        self.do("tap REC", 80)
        self.wait(self.r.choice((50, 500, 1500, 3000)))
        for _ in range(self.r.choice((0, 1, 1, 3))):
            self.do("tap REC", 80)
            self.wait(self.r.choice((50, 500, 1500, 3000)))
        if self.r.random() < 0.3:                                       # RESAMPLE: the loop kept for good
            self.press("GLO")
            self.wait(700)
            self.release("GLO")

    def keep(self):
        self.press("SEQ")
        self.wait(self.r.choice((40, 700)))
        self.release("SEQ")

    def scene(self):
        self.turn("PRESET", self.r.choice((-1, 1, 1, 2, 5, 15)), 60)

    def kit(self):
        self.turn("ALGO", self.r.choice((-1, 1, 1, 2, 9)), 60)

    def tempo(self):
        gap = self.r.choice((200, 333, 400, 500, 700, 1000))
        for _ in range(self.r.randrange(2, 7)):
            self.do("tap SEL", 80)
            self.wait(gap - 80)

    def strum(self):
        self.do(f"strum {self.r.randrange(16)} {self.r.randrange(16)} {self.r.choice((3, 15, 60))}", 200)

    def rest(self):
        self.wait()

    # a computer, and the jacks
    def midi(self, a, b, c):
        port = self.r.choice(("", "", "TRS "))
        self.do(f"midi {port}{a:02X} {b:02X} {c:02X}")

    def notes_in(self):
        r = self.r
        for _ in range(r.choice((1, 2, 6, 20))):
            n = r.choice((r.randrange(36, 52), r.randrange(60, 71), r.randrange(128)))
            if n in self.notes or r.random() < 0.3:
                self.notes.discard(n)
                self.midi(r.choice((0x80, 0x90)) | r.randrange(16), n, 0)
            else:
                self.notes.add(n)
                self.midi(0x90 | r.randrange(16), n, r.randint(1, 127))
            self.wait(r.choice((0, 0, 20, 120, 500)))
        if r.random() < 0.3:
            self.midi(0xB0, r.choice((120, 123)), 0)
            self.notes.clear()

    def clock(self):
        r = self.r
        if r.random() < 0.7:
            self.midi(r.choice((0xFA, 0xFA, 0xFB)), 0, 0)
        gap = r.choice((3, 10, 15, 20, 21, 40, 200))
        for _ in range(r.choice((1, 4, 8))):
            n = r.randrange(1, 60)
            self.do(f"clock {n} {max(1, gap + r.choice((-1, 0, 0, 0, 1)))}", n * gap)
        if r.random() < 0.6:
            self.midi(0xFC, 0, 0)

    def noise(self):
        for _ in range(self.r.choice((1, 5, 30))):
            self.midi(self.r.randrange(0x80, 0x100), self.r.randrange(256), self.r.randrange(256))

    def frame(self):
        r, img = self.r, self.r.choice(self.kits)
        f = r.choice((pvu.hello(), pvu.begin(img), pvu.begin(img), pvu.data(img, 512 * r.randrange(len(img) // 512)),
                      pvu.data(img, r.randrange(len(img))), pvu.end(), pvu.erase(), bytes.fromhex("F07D4C47F7"),
                      bytes.fromhex("F07E7F0601F7"), bytes.fromhex("F07D4C48F7"), bytes.fromhex("F07D4C53F7"),
                      b"\xF0" + bytes(r.randrange(128) for _ in range(r.randrange(40))) + b"\xF7"))
        if r.random() < 0.3 and len(f) > 6:                             # damaged on its way
            f = bytearray(f)
            for _ in range(r.choice((1, 1, 4))):
                f[r.randrange(4, len(f) - 1)] = r.randrange(128)
            if r.random() < 0.3:
                del f[r.randrange(5, len(f)):-1]
        return bytes(f)

    def computer(self):
        for _ in range(self.r.choice((1, 3, 12))):
            self.do(f"sysex {self.frame().hex().upper()}", 1)
            self.wait(self.r.choice((0, 0, 1, 30)))
        self.do("sysex_out", 0)

    def whole_kit(self):
        """the kit page sends a kit, as it does; now and then something goes wrong half way"""
        if self.sent or self.r.random() < 0.3:
            return
        self.sent = True
        frames = pvu.send_frames(self.r.choice(self.kits))
        stop, slip = self.r.choice((None, None, self.r.randrange(len(frames)))), self.r.choice((None, None, self.r.randrange(len(frames))))
        for i, (f, _) in enumerate(frames):
            if i == stop:
                break
            if i == slip:
                self.r.choice((self.tap, self.slices, self.power, self.knob, self.cable))()
            if i == 0:
                self.do(f"sysex {f.hex().upper()}", 1)
                self.wait(10)
            self.do(f"sysex {f.hex().upper()}", 1)
        self.do("sysex_out", 0)
        self.wait(20)
        if self.r.random() < 0.7:
            self.turn("ALGO", 20, 5)

    def jack(self):
        self.do(f"jack {self.r.choice(('in', 'out'))}")

    def master(self):
        self.do(f"master {self.r.choice((0, 1, 300, 2000, 4095, 4096, 4096))}", 40)

    def cable(self):
        self.do(f"usb {self.r.choice(('unplug', 'plug', 'plug', 'stall', 'read', 'read'))}", 1)

    def reader(self):
        self.do("listen", 40)

    def flash(self):
        self.do(f"flash_fail {self.r.choice((0, 1, 1))}", 0)

    def power(self):
        self.do(self.r.choice(("power", "power", "reboot", "crash", "crash_in_save")), 0)
        self.wait(700)

    def away(self):
        """nobody there for a minute: the idle ghost"""
        self.wait(65000)

    def factory(self):
        self.press("FX")
        self.wait(100)
        self.press("SAVE")
        self.wait(self.r.choice((300, 900)))
        self.release("SAVE")
        self.release("FX")

    def older(self):
        """the scenes as an older version kept them, and this one started on them"""
        self.do(self.r.choice(("as31", "as33")), 0)
        self.do("power", 0)
        self.wait(700)

    def play(self):
        self.f.say("wait 700")
        if self.r.random() < 0.9:                                       # most people start with PLAY
            self.do("tap PLAY", 80)
        does, weights = zip(*self.does)
        while self.left > 0:
            self.r.choices(does, weights)[0]()

    def hands_off(self):
        for k in sorted(self.keys):
            self.up(k)
        for b in sorted(self.btns):
            self.release(b)


def hold(f, b, ms=700):
    f.say(f"press {b}")
    f.say(f"wait {ms}")
    f.say(f"release {b}")


def loudest(f, ms):
    f.say("peakreset")
    f.say(f"wait {ms}")
    return f.ask("peak_db_min")


def judge(f, found, name, want):
    got = f.ask(name)
    f.script.append(f"expect {name} {want}")
    if got != want:
        found.append(f"{name} is {got}, not {want}")
    return got == want


def stop(f, found):
    if f.ask("run"):
        f.say("tap PLAY")
        f.say("wait 200")
    return judge(f, found, "run", 0)


def silent(f, found, when):
    db = loudest(f, 1000)
    f.script.append(f"expect peak_db_max {QUIET:.0f}")
    if db > QUIET:
        found.append(f"{db:.1f} dB {when}")


def the_end(f, found, notes):
    """the hands are off: what must hold"""
    top = f.ask("peak_db_min")
    if top > 0.1:
        found.append(f"{top:.1f} dB: over full scale")
    for line in ("flash_fail 0", "usb plug", "usb read", "midi B0 7B 00", "master 4096", "wait 1200"):
        f.say(line)
    judge(f, found, "cuts", 0)
    if not stop(f, found):
        return
    for _ in range(6):                                                  # (REC waits while a RESAMPLE takes the loop)
        if not f.ask("tape"):
            break
        hold(f, "REC")
        f.say("wait 2000")
    judge(f, found, "tape", 0)
    f.say("wait 15000")
    db = loudest(f, 1000)
    echo = [f"v.key{k}" for k in range(1, 12) if f.ask(f"v.key{k}") == ECHO]
    if db > QUIET and any(f.ask(k + ".2") > 60 for k in echo):          # (REPEATS)
        notes.append(f"an ECHO rings on: {db:.0f} dB 15 s after STOP")
    else:
        f.script.append(f"expect peak_db_max {QUIET:.0f}")
        if db > QUIET:
            found.append(f"{db:.1f} dB 15 s after STOP")
    # the scene as this player left it, kept: HOME held has it back and ends every tail, and it is there after a power cut
    hold(f, "SAVE", 900)
    f.say("wait 2500")
    judge(f, found, "dirty", 0)
    names = ["scene"] + [f"v.{n}" for n in SCENE]
    before = f.ask(*names)
    hold(f, "HOME")
    f.say("wait 1000")
    silent(f, found, "15 s after STOP and with HOME held")
    for how, line in (("HOME held", ""), ("the power was gone", "power")):
        if line:
            f.say(line)
            f.say("wait 700")
        for n, a, b in zip(names, before, f.ask(*names)):
            f.script.append(f"expect {n} {a}")
            if a != b:
                found.append(f"SAVE kept {n} {a}, and after {how} it is {b}")
    silent(f, found, "after the power came back, before PLAY")
    # PLAY is music, whatever was done before; STOP is silence, whatever is locked
    f.say("tap PLAY")
    f.say("wait 5000")
    judge(f, found, "run", 1)
    f.say("tap FX")
    f.say("wait 200")
    db = loudest(f, 6000)
    f.script.append("expect peak_db_min -40")
    if db < -40.0:
        found.append(f"PLAY is {db:.1f} dB")
    stop(f, found)
    hold(f, "HOME")
    f.say("wait 1000")
    silent(f, found, "after PLAY, STOP and HOME held")


def play(exe, out, seed, seconds, kits):
    """-> what this player found, and what is worth a note"""
    found, notes = [], []
    f = Fm1(exe, str(out))
    try:
        p = Player(seed, f, seconds, kits)
        p.play()
        p.hands_off()
        the_end(f, found, notes)
        f.close()
    except Hang:
        found.append(f"no answer for {HANG} seconds: it hangs")
        f.kill()
    except Gone:
        f.to = open(os.devnull, "w")
        try:
            f.close()
        except Hang:
            pass
        found.append(f"the simulator ended by itself (exit code {f.p.returncode})")
    for line in f.said:
        if "runtime error" in line or "AddressSanitizer" in line or "LeakSanitizer" in line:
            found.append(line)
    if found:
        (out / f"player_{seed}.txt").write_text("\n".join(f.script) + "\n")
        (out / f"player_{seed}.log").write_text("\n".join(f.said) + "\n")
    return seed, found, notes


def main():
    if len(sys.argv) < 3:
        raise SystemExit(__doc__)
    exe, out = os.path.abspath(sys.argv[1]), pathlib.Path(sys.argv[2])
    first, howmany, seconds = (int(sys.argv[i]) if len(sys.argv) > i else d for i, d in ((3, 0), (4, 40), (5, 30)))
    bank = (HERE.parent / "bank" / "bank.bin").read_bytes()
    kits = [pvu.pack(bank, kit=1), pvu.pack(bank, kit=0, sections="A"), pvu.pack(bank, kit=3, sections="A")]
    out.mkdir(parents=True, exist_ok=True)
    bad = 0
    with ThreadPoolExecutor(os.cpu_count() or 2) as ex:
        dirs = [out / f"p{n}" for n in range(first, first + howmany)]
        for d in dirs:
            d.mkdir(exist_ok=True)
        for seed, found, notes in ex.map(lambda n: play(exe, dirs[n - first], n, seconds, kits), range(first, first + howmany)):
            for note in notes:
                print(f"player {seed}: {note}")
            for what in found:
                print(f"FAIL player {seed}: {what[:300]}")
            bad += bool(found)
    print(f"random players {first} to {first + howmany - 1}, {seconds} s each: {bad} of {howmany} found something")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
