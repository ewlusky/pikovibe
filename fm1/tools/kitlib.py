#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""kitlib.py: the kit library for YOURS, PIKOVIBE FM-1's kit 10: ready-made kits as .pvu files, and their index.

    python3 fm1/tools/kitlib.py plan  LIBRARY.txt SAMPLE_DIR...
    python3 fm1/tools/kitlib.py build LIBRARY.txt SAMPLE_DIR... -o fm1/kits [--match-to fm1/bank/bank.json]
                                      [--private DIR] [--only NAME] [--wavs DIR]
    python3 fm1/tools/kitlib.py check fm1/kits
    python3 fm1/tools/kitlib.py hostscript fm1/kits fm1/bank/bank.bin > library.txt

A library kit is made as the firmware's own kits are (tools/prep_bank.py: a rate for each part, the highs rebuilt,
the coding's noise shaped, the speaker's trims, the slices' hits and kinds) and then packed as the image the FM-1 takes
(tools/pvu.py pack). The kit page (tools/yours.html) lists the kits of kits/index.json, plays one in the browser and
writes it as it writes a dropped .pvu.

LIBRARY.txt is prep_bank's list with a few words more on a KIT line:
    NOT   WORD[,WORD...]                                    words no kit's public text may hold (below)
    KIT   NAME id=ID genre=WORDS about="ONE LINE" [public=yes|no] [loss=DB] [not=WORD,WORD] [credit="LINE"]
    A     FILE [bpm=N] [from=BEAT] [beats=4] [rate=HZ]      as prep_bank's; no rate=: the fit below chooses it
    FILL  FILE ...
The files a kit is made from are not in this repository, and neither is the list: it names them.

plan: the fit alone. Kit 10 holds 147 pieces of 1,024 samples, so a kit's parts cannot all be kept at the rate they
would like. Each part's loss at every rate is measured (prep_bank's lost_db: the share of its A-weighted energy over
the new rate's top). The fit is the tightest loss at which all parts, each at the lowest rate that keeps that loss,
take 147 pieces or fewer; then the part that loses most goes a rate up for as long as the pieces last. A kit that
does not fit at the bank's own rule (-8.75 dB; its KIT line's loss=) is refused, with what it would take.

build: the fit, then prep_bank on each kit alone (--match-to: as loud as the firmware's bank and trimmed for the
speaker against its parts), pvu.py's pack and its check (the FM-1's own), and the index. A kit with public=yes goes to
-o with index.json; every kit goes to --private with an index of its own, and with what the public index leaves
out (where it came from, what was measured). A name, an id, a genre or a line about a kit that holds one of its not=
words, or one of the NOT line's, stops the build: the public words say how a kit sounds, never what it was made from.
--wavs: each part as the FM-1 decodes it (prep_bank's PV_BANK_WAVS), to listen to.

hostscript: a script for fm1-base's host simulator (fm1/build.sh host makes it and runs it): each kit of the folder
goes to the simulated FM-1 as the kit page sends it, every answer checked; it is then the kit in hand at its own
tempo, and it plays: each groove and the fill, recorded.

check: a folder's index against its files (needs no sources: fm1/build.sh check runs it): every file is there, of the
size and the CRC the index says, passes pvu.py's check, and holds the kit the index describes.

index.json: {"format": 1, "pvu": "PVU1", "min_firmware": "4.4", "kits": [{"id", "file", "bytes", "crc32", "name",
"bpm", "genre", "about", "grooves", "fills", "pieces", "sections": [{"name", "beats", "rate", "kinds", "top"}],
"credit"}]} (kinds: the slices as the firmware has them, K kick, S snare, H hat, "." none; top: how loud the highs
the engine rebuilds over the section's cut are, in dB of the section as it plays, prep_bank's top_model_db: the kit
page's Hear is held to it by tools/yours_check.mjs, as the engine is by its bench).
"""
import json
import math
import os
import re
import shlex
import subprocess
import sys
import tempfile
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import pvu  # noqa: E402

KIT_WORDS = ("id", "genre", "about", "public", "loss", "not", "credit")
STEP_DB = 0.25
FORMAT = 1


def parse(path):
    """-> (the kits [{name, id, genre, about, public, loss, not, credit, lines: [(role, file, [k=v...])]}], NOT's words)"""
    kits, never = [], []
    for raw in open(path, encoding="utf-8"):
        ln = shlex.split(raw, comments=True)
        if not ln:
            continue
        head = ln[0].upper()
        if head == "NOT":
            never += [w.strip().lower() for w in " ".join(ln[1:]).split(",") if w.strip()]
            continue
        if head == "KIT":
            if len(ln) < 2:
                raise SystemExit(f"{path}: KIT NAME id=ID genre=WORDS about=\"ONE LINE\"")
            k = {"name": ln[1].upper(), "public": "no", "loss": None, "not": "", "credit": "", "lines": []}
            for kv in ln[2:]:
                key, _, v = kv.partition("=")
                if key not in KIT_WORDS:
                    raise SystemExit(f"{path}: KIT {k['name']}: {kv}: one of {', '.join(w + '=' for w in KIT_WORDS)}")
                k[key] = v
            for need in ("id", "genre", "about"):
                if not k.get(need):
                    raise SystemExit(f"{path}: KIT {k['name']}: no {need}=")
            if not re.fullmatch(r"[A-Z0-9]{1,8}", k["name"]) or not re.fullmatch(r"[a-z0-9]{1,16}", k["id"]):
                raise SystemExit(f"{path}: KIT {k['name']} id={k['id']}: a name is 1 to 8 of A-Z 0-9, an id 1 to 16 of a-z 0-9")
            if k["public"] not in ("yes", "no"):
                raise SystemExit(f"{path}: KIT {k['name']}: public=yes or public=no")
            k["loss"] = float(k["loss"]) if k["loss"] else None
            k["not"] = [w.strip().lower() for w in k["not"].split(",") if w.strip()]
            kits.append(k)
            continue
        if not kits:
            raise SystemExit(f"{path}: {raw.strip()}: a KIT line comes first")
        if len(ln) < 2:
            raise SystemExit(f"{path}: {raw.strip()}: ROLE FILE")
        kits[-1]["lines"].append((head, ln[1], ln[2:]))
    ids = [k["id"] for k in kits]
    names = [k["name"] for k in kits]
    if len(set(ids)) != len(ids) or len(set(names)) != len(names):
        raise SystemExit(f"{path}: two kits of one id or one name")
    return kits, never


def words(kit, never):
    """the kit's public text against the words it may not hold: [problem...]"""
    text = " ".join((kit["name"], kit["id"], kit["genre"], kit["about"], kit["credit"])).lower()
    flat = re.sub(r"[^a-z0-9]+", " ", text)
    bad = []
    for w in kit["not"] + never:
        if re.sub(r"[^a-z0-9]+", " ", w).strip() and re.search(r"(^| )" + re.escape(re.sub(r"[^a-z0-9]+", " ", w).strip())
                                                              + r"( |$)", flat):
            bad.append(w)
    if len(kit["about"]) > 96:
        bad.append("(the line about it is over 96 characters)")
    return bad


def one_list(kit, rates, path):
    """the kit alone as a list prep_bank reads, its parts at these rates"""
    with open(path, "w", encoding="utf-8") as f:
        f.write(f"KIT {kit['name']}\n")
        for (role, file, kv), r in zip(kit["lines"], rates):
            kv = [x for x in kv if not x.startswith("rate=")]
            f.write(f"{role} {file} {' '.join(kv)} rate={r}\n")


def measure(kit, dirs):
    """-> the kit's parts as prep_bank's entries, each with n (its samples at its file's rate), src (that rate),
    loss {rate: dB} and pin (its line's rate=, or None)"""
    import prep_bank as pb
    with tempfile.TemporaryDirectory() as tmp:
        p = os.path.join(tmp, "one.txt")
        with open(p, "w", encoding="utf-8") as f:
            f.write(f"KIT {kit['name']}\n")
            for role, file, kv in kit["lines"]:
                f.write(f"{role} {file} {' '.join(kv)}\n")
        k = pb.parse_list(p)[0]
    out = []
    for (role, file, kv), e in zip(kit["lines"], k["sections"] + k["fills"]):
        y, src = pb.cut(e, dirs, None)
        e["n"], e["src"] = len(y), src
        e["loss_at"] = {r: pb.lost_db(y, src, r) for r in pb.RATES if r <= src}
        e["pin"] = next((int(x[5:]) for x in kv if x.startswith("rate=")), None)
        out.append(e)
    if len(out) != len(kit["lines"]):
        raise SystemExit(f"{kit['name']}: its lines are grooves A to D and then fills")
    return out


def pieces(e, rate):
    n = -(-e["n"] * rate // e["src"])                     # as prep_bank's cut makes it: every down-th of n * up
    return max(1, -(-max(n, pvu.CK) // pvu.CK))


def fit(parts, loss_rule):
    """-> (rates, the fit's loss, the pieces) or (None, what the lowest rates take, their pieces)"""
    def lowest(e, loss):
        if e["pin"]:
            return e["pin"]
        for r in sorted(e["loss_at"]):
            if r == e["src"] or e["loss_at"][r] <= loss:
                return r
        return e["src"]

    def total(rates):
        return sum(pieces(e, r) for e, r in zip(parts, rates))

    loss, rates = -60.0, None
    while loss <= loss_rule + 1e-9:
        cand = [lowest(e, loss) for e in parts]
        if total(cand) <= pvu.PIECES:
            rates = cand
            break
        loss += STEP_DB
    if rates is None:
        cand = [e["pin"] or min(e["loss_at"]) for e in parts]
        return None, max(e["loss_at"][r] for e, r in zip(parts, cand)), total(cand)
    while True:                                            # the pieces left over: the part that loses most, a rate up
        order = sorted(range(len(parts)), key=lambda i: -parts[i]["loss_at"][rates[i]])
        for i in order:
            up = [r for r in sorted(parts[i]["loss_at"]) if r > rates[i]]
            if parts[i]["pin"] or not up:
                continue
            trial = rates[:i] + [up[0]] + rates[i + 1:]
            if total(trial) <= pvu.PIECES:
                rates = trial
                break
        else:
            break
    return rates, max(e["loss_at"][r] for e, r in zip(parts, rates)), total(rates)


def plan_kit(kit, dirs):
    import prep_bank as pb
    parts = measure(kit, dirs)
    rule = kit["loss"] if kit["loss"] is not None else pb.LOSS_DB
    rates, loss, n = fit(parts, rule)
    shape = " ".join(e["role"] if e["role"] != "FILL" else "+fill" for e in parts)
    if rates is None:
        print(f"{kit['name']:9s} {parts[0]['bpm']:5.1f}  {shape:14s} does not fit: at the lowest rates {n} pieces and a loss "
              f"of {loss:.1f} dB (the rule is {rule}). Fewer parts, beats=4, or a loss= on its KIT line")
        return None, parts
    print(f"{kit['name']:9s} {parts[0]['bpm']:5.1f}  {shape:14s} {' / '.join(str(r) for r in rates):36s} {n:3d} pieces, "
          f"loss {loss:6.1f} dB")
    return rates, parts


def kinds_of(brk):
    return "".join(".KSH"[c] for c in brk["kinds"][: 2 * brk["beats"]])


def entry(kit, img, bank):
    """the index's entry of a built kit (bank: prep_bank's bank.json of it)"""
    bad, info = pvu.check(img)
    if bad:
        raise SystemExit(f"{kit['name']}: the image does not check: {'; '.join(bad)}")
    return {"id": kit["id"], "file": kit["id"] + ".pvu", "bytes": len(img), "crc32": "%08x" % (zlib.crc32(img) & 0xFFFFFFFF),
            "name": kit["name"], "bpm": info["bpm"], "genre": kit["genre"], "about": kit["about"],
            "grooves": info["nsec"], "fills": info["nfill"], "pieces": info["used"],
            "sections": [{"name": b["role"], "beats": b["beats"], "rate": b["rate"], "kinds": kinds_of(b),
                          "top": b["top_model_db"]} for b in bank["breaks"]],
            "credit": kit["credit"]}


def write_index(folder, entries):
    with open(os.path.join(folder, "index.json"), "w", encoding="utf-8") as f:
        json.dump({"format": FORMAT, "pvu": "PVU1", "min_firmware": "4.4", "kits": entries}, f, indent=1)
        f.write("\n")


def build(args):
    out = priv = match = wavs = only = None
    for flag in ("-o", "--private", "--match-to", "--wavs", "--only"):
        if flag in args:
            i = args.index(flag)
            v = args[i + 1]
            del args[i: i + 2]
            if flag == "-o":
                out = v
            elif flag == "--private":
                priv = v
            elif flag == "--match-to":
                match = v
            elif flag == "--wavs":
                wavs = v
            else:
                only = v.upper()
    if not out or len(args) < 2:
        raise SystemExit(__doc__)
    kits, never = parse(args[0])
    dirs = args[1:]
    for kit in kits:
        bad = words(kit, never)
        if bad:
            raise SystemExit(f"{kit['name']}: its public words hold {', '.join(bad)}: say how it sounds, not what it is made from")
    pub, every, notes = [], [], []
    for kit in kits:
        if only and kit["name"] != only:
            continue
        rates, parts = plan_kit(kit, dirs)
        if rates is None:
            raise SystemExit(1)
        with tempfile.TemporaryDirectory() as tmp:
            one_list(kit, rates, os.path.join(tmp, "one.txt"))
            cmd = [sys.executable, os.path.join(HERE, "prep_bank.py"), os.path.join(tmp, "one.txt"), *dirs, "-o", tmp]
            if match:
                cmd += ["--match-to", match]
            env = dict(os.environ, PYTHONDONTWRITEBYTECODE="1")
            if wavs:
                env["PV_BANK_WAVS"] = os.path.join(wavs, kit["id"])
            r = subprocess.run(cmd, env=env, capture_output=True, text=True)
            if r.returncode:
                raise SystemExit(f"{kit['name']}: prep_bank: {r.stdout[-2000:]}{r.stderr[-2000:]}")
            blob = open(os.path.join(tmp, "bank.bin"), "rb").read()
            bank = json.load(open(os.path.join(tmp, "bank.json")))
        img = pvu.pack(blob, 0, None, kit["name"])
        e = entry(kit, img, bank)
        if e["pieces"] > pvu.PIECES:
            raise SystemExit(f"{kit['name']}: {e['pieces']} pieces")
        for folder in ([out] if kit["public"] == "yes" else []) + ([priv] if priv else []):
            os.makedirs(folder, exist_ok=True)
            with open(os.path.join(folder, e["file"]), "wb") as f:
                f.write(img)
        if kit["public"] == "yes":
            pub.append(e)
        every.append(e)
        k0 = bank["kits"][0]
        notes.append({"name": kit["name"], "id": kit["id"], "public": kit["public"],
                      "from": [f"{role} {file} {' '.join(kv)}".strip() for role, file, kv in kit["lines"]],
                      "lufs": k0["lufs"], "lufs_speaker": k0["lufs_speaker"], "match_db": k0["match_db"],
                      "lufs_fm1": k0["lufs_fm1"], "near_copies": k0["near_copies"],
                      "parts": [{"role": b["role"], "rate": b["rate"], "loss_db": b["loss_db"], "seconds": b["seconds"],
                                 "adpcm_snr_db": b["adpcm_snr_db"], "peaks_held_db": b["peaks_held_db"],
                                 "speaker_db": b["speaker_db"], "top": b["top"], "top_db": b["top_db"],
                                 "top_model_db": b["top_model_db"]} for b in bank["breaks"]]})
        b = bank["breaks"]
        print(f"          {e['file']}: {e['bytes']} bytes, {e['pieces']} pieces, moved {k0['match_db']:+.2f} dB, ADPCM SNR "
              f"{min(x['adpcm_snr_db'] for x in b):.1f} to {max(x['adpcm_snr_db'] for x in b):.1f} dB, speaker "
              f"{min(x['speaker_db'] for x in b):+.1f} to {max(x['speaker_db'] for x in b):+.1f} dB"
              + (f", near copies {k0['near_copies']}" if k0["near_copies"] else ""))
    if only:
        print("(--only: the indexes are not written)")
        return
    os.makedirs(out, exist_ok=True)
    write_index(out, pub)
    if priv:
        write_index(priv, every)
        with open(os.path.join(priv, "made-from.json"), "w", encoding="utf-8") as f:
            json.dump({"kits": notes}, f, indent=1)
            f.write("\n")
    print(f"library: {len(pub)} kits in {out}" + (f", {len(every)} in {priv}" if priv else ""))


def check(folder):
    """-> the problems of a folder's index and files"""
    bad = []
    try:
        idx = json.load(open(os.path.join(folder, "index.json"), encoding="utf-8"))
    except (OSError, ValueError) as x:
        return [f"index.json: {x}"]
    if idx.get("format") != FORMAT or idx.get("pvu") != "PVU1" or not isinstance(idx.get("kits"), list):
        return ["index.json: not a kit library's index of this format"]
    seen = set()
    for e in idx["kits"]:
        who = str(e.get("id"))
        try:
            if not re.fullmatch(r"[a-z0-9]{1,16}", who) or e["file"] != who + ".pvu" or who in seen:
                bad.append(f"{who}: its id and file")
                continue
            seen.add(who)
            img = open(os.path.join(folder, e["file"]), "rb").read()
            if len(img) != e["bytes"] or "%08x" % (zlib.crc32(img) & 0xFFFFFFFF) != e["crc32"]:
                bad.append(f"{who}: the file is not the one the index names (size, CRC)")
                continue
            p, info = pvu.check(img)
            if p:
                bad.append(f"{who}: {'; '.join(p)}")
                continue
            secs = info["sections"]
            if (info["kit"], info["bpm"], info["nsec"], info["nfill"], info["used"]) != \
                    (e["name"], e["bpm"], e["grooves"], e["fills"], e["pieces"]) or info["first"] or \
                    [(s["beats"], s["rate"]) for s in secs] != [(s["beats"], s["rate"]) for s in e["sections"]] or \
                    [s["name"] for s in e["sections"]] != ["ABCD"[i] for i in range(info["nsec"])] + ["FILL"] * info["nfill"]:
                bad.append(f"{who}: the index does not describe the kit in the file")
            if len(img) != pvu.USE + pvu.PIECE * info["used"]:
                bad.append(f"{who}: the file is not its directory and the pieces it uses")
            if not re.fullmatch(r"[A-Z0-9]{1,8}", e["name"]) or not e["about"] or len(e["about"]) > 96 or not e["genre"]:
                bad.append(f"{who}: its name, genre or line")
        except (KeyError, TypeError, OSError) as x:
            bad.append(f"{who}: {type(x).__name__} {x}")
    for f in sorted(os.listdir(folder)):
        if f.endswith(".pvu") and f[:-4] not in seen:
            bad.append(f"{f}: not in the index")
    return bad


def hostscript(folder, bank):
    """-> a script for fm1-base's host simulator: each kit of the folder sent as the kit page sends it (bank: the
    firmware's bank.bin, for the number its sections end at)"""
    idx = json.load(open(os.path.join(folder, "index.json"), encoding="utf-8"))
    nb0 = len(pvu.read_bank(open(bank, "rb").read())[0])  # (kit 10's sections come after the bank's)
    L = []
    w = L.append
    w("# PIKOVIBE FM-1 in the host simulator: the kit library (fm1/kits), each kit sent as the kit page sends it, every")
    w("# answer checked; it is then the kit in hand at its own tempo, and it plays: every groove, then the fill. Made")
    w("# by tools/kitlib.py hostscript (fm1/build.sh host): not edited by hand.")
    w("wait 700")
    w("master 4096")
    w("listen")
    w("wav library.wav")
    w("expect kits 9")
    w("expect yours 0")
    for e in idx["kits"]:
        img = open(os.path.join(folder, e["file"]), "rb").read()
        nb, tempo = len(e["sections"]), int(e["bpm"] * 10 + 5) // 10
        w(f"# {e['name']}, {e['bpm']:g} BPM: {len(img)} bytes, {e['pieces']} pieces, {nb} sections")
        w("turn ALGO -20 90")                            # (another kit in hand, the tempo off this kit's)
        w("turn SELECT 7 20")
        w("expect v.KIT 0")
        w("sysex_out")
        for i, (f, a) in enumerate(pvu.send_frames(img)):
            if i == 0:                                   # (BEGIN: once more after a moment, as the page does on 7)
                w("sysex " + pvu.hexs(f))
                w("wait 10")
            w("sysex " + pvu.hexs(f))
            w("expect_sysex " + pvu.hexs(a))
        w("wait 40")                                     # (the engine takes the kit at its next block, and the
        w("expect kits 10")                              # app's next frame makes it the kit in hand)
        w(f"expect yours {nb}")
        w("expect yours_from 0")
        w(f"said YOURS {e['name']}")
        w("expect v.KIT 9")
        w(f"expect v.TEMPO {tempo}")
        w("sysex " + pvu.hexs(pvu.hello()))
        w("expect_sysex " + pvu.hexs(pvu.answer(0x11, [2, 0, pvu.PIECES & 127, pvu.PIECES >> 7, e["pieces"] & 127,
                                                         e["pieces"] >> 7, nb, 0] + list(e["name"].encode()))))
        bar = 240000.0 / tempo                           # a bar, in ms
        t = [0.0]                                        # since PLAY

        def wait(ms):
            w(f"wait {int(ms)}")
            t[0] += int(ms)

        w("tap PLAY")
        wait(bar + 200)
        w("expect run 1")
        w("expect kit 9")
        w("expect sect 0")
        w(f"expect brk {nb0}")
        w("peakreset")
        wait(1000)
        w("expect peak_db_min -30")
        for g in range(1, e["grooves"]):                 # OCT+: the next groove, on the next eighth note
            w("tap OCT+")
            wait(400)
            w(f"expect sect {g}")
            w(f"expect brk {nb0 + g}")
            w("peakreset")
            wait(bar)
            w("expect peak_db_min -30")
        if e["fills"]:                                   # ARP a third into a bar: the fill from the next eighth note
            wait((0.32 - t[0] / bar) % 1.0 * bar)        # to the bar line, then the groove again
            w("tap ARP")
            wait(bar / 8 + 80)
            w("expect fill 1")
            w(f"expect brk {nb0 + e['grooves']}")
            wait(bar)
            w("expect fill 0")
            w(f"expect brk {nb0 + e['grooves'] - 1}")
        for g in range(e["grooves"] - 1, 0, -1):         # OCT-: back down to A, for the next kit
            w("tap OCT-")
            wait(400)
            w(f"expect sect {g - 1}")
        w("tap PLAY")
        w("wait 300")
        w("expect run 0")
    return "\n".join(L) + "\n"


def main(argv):
    if len(argv) >= 3 and argv[1] == "plan":
        kits, never = parse(argv[2])
        for kit in kits:
            bad = words(kit, never)
            if bad:
                print(f"{kit['name']}: its public words hold {', '.join(bad)}")
            plan_kit(kit, argv[3:])
    elif len(argv) >= 3 and argv[1] == "build":
        build(argv[2:])
    elif len(argv) == 4 and argv[1] == "hostscript":
        sys.stdout.write(hostscript(argv[2], argv[3]))
    elif len(argv) == 3 and argv[1] == "check":
        bad = check(argv[2])
        for b in bad:
            print("FAIL", b)
        if bad:
            raise SystemExit(1)
        n = len(json.load(open(os.path.join(argv[2], "index.json"), encoding="utf-8"))["kits"])
        print(f"kitlib: {n} kits in {argv[2]}, each the file its index names and a kit the FM-1 takes")
    else:
        raise SystemExit(__doc__)


if __name__ == "__main__":
    main(sys.argv)
