#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""pvu.py: YOURS, PIKOVIBE FM-1's kit of one's own, as a computer sends it (app/pv_user.h says how it is kept).

    python3 fm1/tools/pvu.py pack BANK.bin [-o yours.pvu] [--kit N] [--sections A,B,FILL1] [--name NAME]
    python3 fm1/tools/pvu.py check yours.pvu | scenes.pvs
    python3 fm1/tools/pvu.py info yours.pvu | scenes.pvs
    python3 fm1/tools/pvu.py hostscript BANK.bin > yours_pc.txt
    python3 fm1/tools/pvu.py scenescript BANK.bin > scenes_pc.txt
    python3 fm1/tools/pvu.py unlog READ.syx OUT.pvu

pack: a kit of a PVB2 bank (tools/prep_bank.py's bank.bin; --kit picks one of several, 0 by default) becomes the
image the FM-1 takes: its directory (3,584 bytes: the head, the bank of one kit, its sections' marks) and then its
sections' pieces of 512 bytes from the ring's place 0. --sections keeps some of its grooves (A to D) and fills (FILL1,
FILL2), in that order, so that a kit fits the 147 pieces (75,264 bytes) there are. check: the image as the FM-1 checks
it (pvu_check), and how much of the ring it takes. The kit page (web) makes the same image from a WAV.
hostscript: a script for fm1-base's host simulator (fm1/build.sh host makes it and runs it with the hand-written
ones): a kit of the bank sent as the kit page sends it, over the FM-1's SysEx (F0 7D 50 56: app/pv_yours.h), and
every answer checked; then the kit read back (READ, from 4.5), every answer checked too. scenescript: another, the
sixteen scenes put back (SCENES, from 4.5), read back, and everything the FM-1 must refuse. unlog: the FM-1's READ
answers as they went out (the simulator's sysex_log, or a capture) become the .pvu the kit page would save, and it is
checked. A .pvs is the sixteen scenes as the kit page saves them (a head of 32 bytes, then the FM-1's own store).
"""
import os
import re
import struct
import sys
import zlib

MAGIC = 0x31555650
USE = 0xE00
PIECE = 512
PIECES = 147
NSEC_MAX = 6
CK = 1024
BRK = 256                     # sizeof(pv_brk_t)
KIT = 24                      # sizeof(pv_kit_t)
HEAD = 32


def crc(b):
    return zlib.crc32(b) & 0xFFFFFFFF


def head(seq, body, first, used, frm=0, tapes=0):
    h = struct.pack("<IIIIHHBB6x", MAGIC, seq, len(body), crc(body), first, used, frm, tapes)
    return h + struct.pack("<I", crc(h))


def read_bank(blob):
    magic, nb, ck, size, nk, _ = struct.unpack_from("<4sHHIHH", blob, 0)
    if magic != b"PVB2" or ck != 10:
        raise SystemExit("not a PIKOVIBE bank (PVB2)")
    brks = [bytearray(blob[16 + BRK * i:16 + BRK * (i + 1)]) for i in range(nb)]
    kits = [bytearray(blob[16 + BRK * nb + KIT * k:16 + BRK * nb + KIT * (k + 1)]) for k in range(nk)]
    return brks, kits


def pack(blob, kit=0, sections=None, name=None):
    """-> the image (bytes) of one kit of the bank blob"""
    brks, kits = read_bank(blob)
    k = kits[kit]
    nsec, nfill = k[12], k[13]
    have = [("ABCD"[i], k[14 + i]) for i in range(nsec)] + [(f"FILL{i + 1}", k[18 + i]) for i in range(nfill)]
    if sections:
        want = [s.strip().upper() for s in sections.split(",")]
        have = [h for w in want for h in have if h[0] == w]
    grooves = [b for n, b in have if not n.startswith("FILL")][:4]
    fills = [b for n, b in have if n.startswith("FILL")][:2]
    if not grooves:
        raise SystemExit("a kit needs a groove")
    order = grooves + fills
    out_brk, cks, pieces, at = [], [], [], 0
    for b in order:
        r = bytearray(brks[b])
        adpcm_off, length, ck_off = struct.unpack_from("<III", r, 12)
        nck = struct.unpack_from("<H", r, 28)[0]
        data = blob[adpcm_off:adpcm_off + (length + 1) // 2]
        data = data + b"\0" * (nck * PIECE - len(data))
        struct.pack_into("<I", r, 12, at * PIECE)
        out_brk.append(r)
        cks.append(blob[ck_off:ck_off + 4 * nck])
        pieces.append(data)
        at += nck
    if at > PIECES:
        raise SystemExit(f"{at} pieces: more than the {PIECES} there are (keep fewer --sections, or make it at a lower rate)")
    kt = bytearray(k)
    if name:
        kt[0:12] = name.upper().encode()[:11].ljust(12, b"\0")
    kt[12], kt[13] = len(grooves), len(fills)
    kt[14:18] = bytes(list(range(len(grooves))) + [0] * (4 - len(grooves)))
    kt[18:20] = bytes(list(range(len(grooves), len(order))) + [0] * (2 - len(fills)))
    hd = 16 + BRK * len(order) + KIT
    off = hd
    for i, r in enumerate(out_brk):
        struct.pack_into("<I", r, 20, off)
        off += len(cks[i])
    body = struct.pack("<4sHHIHH", b"PVB2", len(order), 10, off, 1, 0) + b"".join(out_brk) + bytes(kt) + b"".join(cks)
    if HEAD + len(body) > USE:
        raise SystemExit("the directory is too big")
    d = (head(1, body, 0, at) + body).ljust(USE, b"\0")
    return d + b"".join(pieces)


def check(img):
    """-> (problems, info) of an image as pvu_check sees its directory, and its pieces there"""
    if len(img) < USE or (len(img) - USE) % PIECE:
        return ["the image is not a directory and whole pieces"], {}
    magic, seq, ln, c, first, used, frm, tapes = struct.unpack_from("<IIIIHHBB", img, 0)
    hcrc = struct.unpack_from("<I", img, 28)[0]
    bad = []
    if magic != MAGIC or hcrc != crc(img[:28]):
        return ["no directory head"], {}
    if ln < 16 or ln > USE - HEAD or used > PIECES or first >= PIECES or c != crc(img[HEAD:HEAD + ln]):
        return ["the directory does not check"], {}
    b = img[HEAD:HEAD + ln]
    m, nb, ck, _, nk, _ = struct.unpack_from("<4sHHIHH", b, 0)
    if m != b"PVB2" or ck != 10 or nk != 1 or not 1 <= nb <= NSEC_MAX:
        return ["not a bank of one kit"], {}
    hd = 16 + BRK * nb + KIT
    if hd > ln:
        return ["the bank is cut short"], {}
    k = b[16 + BRK * nb:16 + BRK * nb + KIT]
    kname = k[:12].split(b"\0")[0].decode(errors="replace")
    nsec, nfill = k[12], k[13]
    kbpm = struct.unpack_from("<H", k, 20)[0]
    if not 1 <= nsec <= 4 or nfill > 2 or not 300 <= kbpm <= 3300 or 0 not in k[:12]:
        bad.append("the kit's numbers")
    if any(k[14 + i] >= nb for i in range(nsec)) or any(k[18 + i] >= nb for i in range(nfill)):
        bad.append("the kit names a section that is not there")
    secs = []
    for i in range(nb):
        r = b[16 + BRK * i:16 + BRK * (i + 1)]
        name = r[:12].split(b"\0")[0].decode(errors="replace")
        adpcm_off, length, ck_off, rate, bpm10, nck, beats, flags = struct.unpack_from("<IIIHHHBB", r, 12)
        q = adpcm_off // PIECE
        frm_ = (q + PIECES - first) % PIECES
        if length < CK or length > PIECES * CK or nck != (length + CK - 1) // CK or beats not in (4, 8) or \
                not 4000 <= rate <= 48000 or not 300 <= bpm10 <= 3300 or 0 not in r[:12] or ((flags >> 1) & 3) > 2:
            bad.append(f"section {i} ({name}): its numbers")
        if adpcm_off % PIECE or q >= PIECES or frm_ + nck > used:
            bad.append(f"section {i} ({name}): its pieces are not in the ring's pieces in use")
        if ck_off & 3 or ck_off < hd or ck_off + 4 * nck > ln:
            bad.append(f"section {i} ({name}): its marks")
        elif any(b[ck_off + 4 * s + 2] > 88 for s in range(nck)):
            bad.append(f"section {i} ({name}): a mark's step")
        hit = struct.unpack_from("<16I", r, 32)
        kind = r[96:112]
        top = 2 * length if beats < 8 else length
        if any(h >= top for h in hit) or any(x > 3 for x in kind) or any(hit[s] < hit[s - 1] for s in range(1, 16)):
            bad.append(f"section {i} ({name}): its slices")
        secs.append(dict(name=name, rate=rate, bpm=bpm10 / 10, beats=beats, len=length, pieces=nck, at=q,
                         fill=bool(flags & 1)))
    have = (len(img) - USE) // PIECE
    if first == 0 and used > have and frm == 0:
        bad.append(f"the image holds {have} pieces, the directory uses {used}")
    return bad, dict(kit=kname, nsec=nsec, nfill=nfill, bpm=kbpm / 10, used=used, first=first, seq=seq,
                     sections=secs, frm=frm, tapes=tapes)


# ------------------------------------------------------------------ the SysEx (app/pv_yours.h) ---
SX = bytes([0xF0, 0x7D, 0x50, 0x56])


def u32(v):
    """32 bits as 7-bit groups, the low first"""
    return bytes([v & 127, (v >> 7) & 127, (v >> 14) & 127, (v >> 21) & 127, (v >> 28) & 15])


def seven(data):
    """8 bits to 7: each 7 bytes, a byte of their top bits first (bit j: byte j's)"""
    out = bytearray()
    for i in range(0, len(data), 7):
        g = data[i:i + 7]
        out.append(sum(((b >> 7) & 1) << j for j, b in enumerate(g)))
        out += bytes(b & 127 for b in g)
    return bytes(out)


def frame(cmd, body=b""):
    return SX + bytes([cmd]) + body + b"\xF7"


def hello():
    return frame(0x01)


def begin(img):
    return frame(0x02, u32(len(img)) + u32(crc(img)))


def data(img, off, n=PIECE):
    part = img[off:off + n]
    return frame(0x03, u32(off) + bytes([len(part) & 127, len(part) >> 7]) + seven(part))


def end():
    return frame(0x04)


def erase():
    return frame(0x05)


def answer(cmd, body):
    return frame(cmd, bytes(b & 127 for b in body))


READ_MAX = 256                # bytes a READ gives at most: its answer (308 bytes) fits the FM-1's SysEx ring whole
PVS = 0x31535650              # "PVS1": a scenes file
PK_MAGIC = 0x504B5700         # the scenes' own mark in the FM-1's store, less the numbers a scene holds (app.c)
SCENES = 16


def read(what, off, n=READ_MAX):
    """READ: n bytes at off of kit 10 as DATA sends one (what 0) or of the scenes as SAVE keeps them (what 1)"""
    return frame(0x06, bytes([what]) + u32(off) + bytes([n & 127, n >> 7]))


def read_answer(what, off, part):
    return answer(0x16, bytes([what]) + u32(off) + bytes([0, len(part) & 127, len(part) >> 7]) + seven(part))


def read_refused(what, off, st):
    return answer(0x16, bytes([what]) + u32(off) + bytes([st]))


def unseven(body):
    """7 bits to 8 (seven's other way)"""
    out = bytearray()
    for i in range(0, len(body), 8):
        g = body[i:i + 8]
        out += bytes(b | ((g[0] >> j) & 1) << 7 for j, b in enumerate(g[1:]))
    return bytes(out)


def flash_view(img):
    """the image as READ gives it back: past the directory's own bytes the flash is erased"""
    ln = struct.unpack_from("<I", img, 8)[0]
    return img[:HEAD + ln] + b"\xFF" * (USE - HEAD - ln) + img[USE:]


def read_frames(img):
    """-> [(frame, its answer)]: a kit that came from the computer read whole, as the kit page reads one (the
    directory, the pieces in use, the head once more: it must not have changed meanwhile)"""
    fl, out = flash_view(img), []
    for off in range(0, len(img), READ_MAX):
        out.append((read(0, off), read_answer(0, off, fl[off:off + READ_MAX])))
    out.append((read(0, 0, HEAD), read_answer(0, 0, fl[:HEAD])))
    return out


def unring(d, pieces):
    """the directory as the flash has it and the pieces in use, in the ring's order from its first -> a .pvu image
    (the ring from place 0, seq 1; who made it and its count of takes stay as they were)"""
    ln, first = struct.unpack_from("<I", d, 8)[0], struct.unpack_from("<H", d, 16)[0]
    img = bytearray(d[:HEAD + ln].ljust(USE, b"\0"))
    for i in range(struct.unpack_from("<H", img, HEAD + 4)[0]):
        at = HEAD + 16 + BRK * i + 12
        q = struct.unpack_from("<I", img, at)[0] // PIECE
        struct.pack_into("<I", img, at, (q + PIECES - first) % PIECES * PIECE)
    used, frm, tapes = struct.unpack_from("<HBB", img, 18)
    img[0:HEAD] = head(1, bytes(img[HEAD:HEAD + ln]), 0, used, frm, tapes)
    return bytes(img) + bytes(pieces)


def unlog(raw):
    """the FM-1's answers to READs of kit 10, as they went out one after another -> (problems, the .pvu image)"""
    got = {}
    for f in raw.split(b"\xF0")[1:]:
        f = f.split(b"\xF7")[0]
        if len(f) < 12 or f[:4] != SX[1:] + b"\x16" or f[4] != 0 or f[10] != 0:
            continue
        off = f[5] | f[6] << 7 | f[7] << 14 | f[8] << 21 | f[9] << 28
        part = unseven(f[13:])
        if len(part) == (f[11] | f[12] << 7) and len(part) >= len(got.get(off, b"")):   # (the head read again
            got[off] = part                                                              # is the shorter)
    def at(off, n):
        out = b"".join(got.get(o, b"") for o in range(off, off + n, READ_MAX))
        return out if len(out) == n else None
    d = at(0, USE)
    if d is None:
        return ["the directory was not read whole"], b""
    magic, _, ln, c, first, used = struct.unpack_from("<IIIIHH", d, 0)
    if magic != MAGIC or struct.unpack_from("<I", d, 28)[0] != crc(d[:28]) or ln > USE - HEAD or \
            c != crc(d[HEAD:HEAD + ln]) or first >= PIECES or used > PIECES:
        return ["what was read is not a directory"], b""
    pieces = [at(USE + (first + i) % PIECES * PIECE, PIECE) for i in range(used)]
    if any(x is None for x in pieces):
        return [f"of the {used} pieces in use (from place {first}) some were not read"], b""
    img = unring(d, b"".join(pieces))
    return check(img)[0], img


def scene_numbers():
    """the numbers a scene holds (P_COUNT), counted in app/pv_map.h: the panel's settings, an effect and its three
    settings a black key, three for the locks"""
    text = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "app", "pv_map.h")).read()
    def rows(name):
        return len(re.findall(r"\bX\(", re.search(r"#define %s\(X\)((?:[^\n]*\\\n)*[^\n]*\n)" % name, text).group(1)))
    return rows("PV_PARAMS") + 4 * rows("PV_KEYS") + 3


def scenes_file(store, unix=0):
    """the scenes as a file (.pvs): a head of 32 bytes, then the store's object as the FM-1 keeps it"""
    h = struct.pack("<IHHIIHHII", PVS, 1, HEAD, len(store), crc(store), store[0], SCENES, unix, 0)
    return h + struct.pack("<I", crc(h)) + store


def scenes_check(f):
    """-> (problems, info) of a scenes file"""
    if len(f) < HEAD or struct.unpack_from("<I", f, 0)[0] != PVS or struct.unpack_from("<I", f, 28)[0] != crc(f[:28]):
        return ["not a PIKOVIBE scenes file (.pvs)"], {}
    ver, hd, ln, c, count, nsc, unix = struct.unpack_from("<HHIIHHI", f, 4)
    st = f[hd:hd + ln]
    bad = []
    if ver != 1:
        bad.append("a scenes file of a later kind")
    if len(st) != ln or crc(st) != c:
        bad.append("the scenes do not check")
    elif ln != 8 + 2 * nsc * count or struct.unpack_from("<I", st, 0)[0] != PK_MAGIC + count:
        bad.append("the scenes' own mark and the head do not agree")
    return bad, dict(count=count, scenes=nsc, cur=st[4] if len(st) > 4 else None, unix=unix)


def scenes(store):
    """SCENES: the sixteen scenes coming, as READ gave them (their bytes follow in DATA frames, then END)"""
    return frame(0x07, u32(len(store)) + u32(crc(store)))


def scenes_frames(store):
    """-> [(frame, its answer when all goes well)]: SCENES, every 512 bytes, END"""
    out = [(scenes(store), answer(0x17, [0]))]
    for off in range(0, len(store), PIECE):
        out.append((data(store, off), answer(0x13, u32(off) + bytes([0]))))
    out.append((end(), answer(0x14, [0])))
    return out


def scene_map():
    """app/pv_map.h as far as a scene's numbers go -> (the panel's settings [(id, lo, hi, default)], a fresh scene's
    numbers as pv_defaults makes them, the library's effects in order, {(effect, setting): (lo, hi, default)})"""
    from check_map import macro                          # (the one reader of that file's tables)
    text = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "app", "pv_map.h")).read()
    params = [(r[0], int(r[5]), int(r[6]), int(r[7])) for r in macro(text, "PV_PARAMS")]
    fx = [r[0] for r in macro(text, "PV_FX")]
    fxp = {(r[0], int(r[1])): (int(r[4]), int(r[5]), int(r[6])) for r in macro(text, "PV_FXP")}
    fresh = [p[3] for p in params]
    for _, f in sorted((int(r[0]), r[1]) for r in macro(text, "PV_KEYS")):
        fresh += [fx.index(f)] + [fxp.get((f, i), (0, 0, 0))[2] for i in range(3)]
    return params, fresh + [0, 0, 0], fx, fxp


def scenes_store(rows, cur=0):
    """sixteen scenes' numbers -> the store's object as the FM-1 keeps it (app.c's pk_store_t)"""
    return struct.pack("<IB3x", PK_MAGIC + len(rows[0]), cur) + b"".join(struct.pack("<%dh" % len(r), *r) for r in rows)


def scenes_rows(store):
    count = struct.unpack_from("<I", store, 0)[0] - PK_MAGIC
    return [list(struct.unpack_from("<%dh" % count, store, 8 + 2 * count * i)) for i in range(SCENES)]


NG33 = 23                     # the panel's settings 3.1 to 3.3 had (pv_map.h's PV_NGLOBAL_33); a scene of 3.1 held 68
                              # numbers, of 3.2 and 3.3 70 (the part locks more); the keys' came right after the panel's


def scenes_as(store, frm):
    """this version's scenes as 3.1 (frm 68) or 3.2 and 3.3 (70) kept them: what the app's "as31" and "as33" write"""
    ng = len(scene_map()[0])
    return scenes_store([[r[j if j < NG33 else j + ng - NG33] for j in range(frm)] for r in scenes_rows(store)], store[4])


def scenes_grown(old):
    """an older version's scenes as this one takes them (pv_scenes_grow): the same scenes, and what that version did
    not have yet as a fresh scene has it"""
    params, fresh = scene_map()[:2]
    ng, rows = len(params), []
    for r in scenes_rows(old):
        o = [j if j < NG33 else j - (ng - NG33) for j in range(len(fresh))]
        rows.append([fresh[j] if NG33 <= j < ng else r[o[j]] if o[j] < len(r) else 0 for j in range(len(fresh))])
    return scenes_store(rows, old[4])


def send_frames(img):
    """-> [(frame, its answer when all goes well)]: BEGIN, every 512 bytes, END (a BEGIN answered 7, busy: the FM-1
    lets go of the kit there was; the sender asks again a moment later)"""
    out = [(begin(img), answer(0x12, [0]))]
    for off in range(0, len(img), PIECE):
        out.append((data(img, off), answer(0x13, u32(off) + bytes([0]))))
    out.append((end(), answer(0x14, [0])))
    return out


def hexs(b):
    return " ".join(f"{x:02X}" for x in b) if len(b) < 40 else b.hex().upper()


def hostscript(blob, go=False):
    """-> the host simulator's script: YOURS from a computer (go: with what a kit that came whole does to KIT and
    TEMPO, in its first build)"""
    thk = pack(blob, kit=1)                              # THINK: two grooves and a fill, 92 pieces
    bad, inf = check(thk)
    assert not bad, bad
    nb = len(inf["sections"])
    small = bytearray(pack(blob, kit=0, sections="A"))   # a kit the FM-1 must refuse: its sections' count past six
    struct.pack_into("<H", small, HEAD + 4, 7)
    body = bytes(small[HEAD:HEAD + struct.unpack_from("<I", small, 8)[0]])
    small[0:HEAD] = head(1, body, 0, struct.unpack_from("<H", small, 18)[0])
    small = bytes(small)
    count = scene_numbers()
    mark = struct.pack("<IB3x", PK_MAGIC + count, 0)     # the scenes' first eight bytes: their mark, the scene in hand
    fl = flash_view(thk)
    L = []
    w = L.append
    w("# PIKOVIBE FM-1 in the host simulator: YOURS from a computer, as the kit page sends it (SysEx F0 7D 50 56,")
    w("# app/pv_yours.h). Made by tools/pvu.py hostscript from bank.bin (fm1/build.sh host): not edited by hand.")
    w("wait 700")
    w("master 4096")
    w("listen")
    w("expect kits 9")
    w("expect yours 0")
    w("# HELLO: the protocol 2 (READ is there), not writing, 147 pieces, none in use, no sections")
    w("sysex " + hexs(hello()))
    w("expect_sysex " + hexs(answer(0x11, [2, 0, 147 & 127, 147 >> 7, 0, 0, 0, 0])))
    w(f"# READ with no kit 10: nothing there (9). The scenes are always there: their mark ({count} numbers a scene) and")
    w("# the scene in hand, the first")
    w("sysex " + hexs(read(0, 0, HEAD)))
    w("expect_sysex " + hexs(read_refused(0, 0, 9)))
    w("sysex " + hexs(read(1, 0, 8)))
    w("expect_sysex " + hexs(read_answer(1, 0, mark)))
    w("# while it plays: STOP first (8); DATA before a BEGIN: not writing (1)")
    w("tap PLAY")
    w("wait 300")
    w("sysex " + hexs(begin(thk)))
    w("expect_sysex " + hexs(answer(0x12, [8])))
    w("tap PLAY")
    w("wait 300")
    w("expect run 0")
    w("sysex " + hexs(data(thk, 0)))
    w("expect_sysex " + hexs(answer(0x13, u32(0) + bytes([1]))))
    w("# a BEGIN too big for the ring (2)")
    w("sysex " + hexs(frame(0x02, u32(USE + (PIECES + 1) * PIECE) + u32(0))))
    w("expect_sysex " + hexs(answer(0x12, [2])))
    w(f"# THINK, kit 2 of the bank: {len(thk)} bytes, {inf['used']} pieces, {nb} sections")
    def send(img, answers=True, change=None):
        w("sysex_out")                                   # (what went out before: forgotten, so each answer is this send's)
        for i, (f, a) in enumerate(send_frames(img)):
            if i == 0:                                   # (BEGIN: once more after a moment, as the page does on 7)
                w("sysex " + hexs(f))
                w("wait 10")
            if change is not None and i == 1 + change // PIECE:
                bad = bytearray(img)
                bad[change] ^= 0x55
                f = data(bytes(bad), change // PIECE * PIECE)
            w("sysex " + hexs(f))
            if answers:
                w("expect_sysex " + hexs(a))
        w("wait 10")                                     # (the engine takes the kit at its next block)
    send(thk)
    w("expect kits 10")
    w(f"expect yours {nb}")
    w("expect yours_from 0")
    w("said YOURS THINK")
    tempo = int(inf["bpm"] * 10 + 5) // 10
    if go:
        w(f"# ... and it is the kit in hand, at the tempo it was played at ({tempo}): at the app's next frame")
        w("wait 30")
        w("expect v.KIT 9")
        w(f"expect v.TEMPO {tempo}")
        w("expect dirty 1")
    nm = list(b"THINK")
    w("sysex " + hexs(hello()))
    w("expect_sysex " + hexs(answer(0x11, [2, 0, 147 & 127, 147 >> 7, inf["used"] & 127, inf["used"] >> 7, nb, 0] + nm)))
    fr = read_frames(thk)
    w(f"# and read back whole, as the kit page reads it to keep it: {len(fr)} READs of 256 bytes, every answer exact (the")
    w("# directory's bytes past its own are the erased flash's, FF; a wait lets an answer's 308 bytes leave the FM-1)")
    w("sysex_out")
    for i, (f, a) in enumerate(fr):
        if i and i % 64 == 0:
            w("sysex_out")                               # (the simulator keeps 64 KB of what went out)
        w("sysex " + hexs(f))
        w("expect_sysex " + hexs(a))
        w("wait 6")
    w("# READ refused with 2: past the ring, no bytes, more than 256, over a piece's end, over the directory's end, a")
    w("# thing that is not there, past the scenes' end; a frame cut short: 4")
    for what, off, n in ((0, USE + PIECES * PIECE, 256), (0, 0, 0), (0, 0, 257), (0, USE + 400, 256), (0, USE - 100, 256),
                         (2, 0, 8), (1, 8 + 2 * SCENES * count - 4, 8)):
        w("sysex " + hexs(read(what, off, n)))
        w("expect_sysex " + hexs(read_refused(what, off, 2)))
    w("sysex " + hexs(frame(0x06, bytes([0]))))
    w("expect_sysex " + hexs(answer(0x16, [4])))
    w("# kit 10 plays it")
    if go:
        w("turn SELECT 30 20")                           # (it went there once: the knobs have it again)
        w(f"expect v.TEMPO >{tempo}")
        w("turn ALGO -20 90")
        w("expect v.KIT 0")
    w("turn ALGO 20 90")
    w("expect v.KIT 9")
    w("tap PLAY")
    w("wait 3000")
    w("expect kit 9")
    w("# ... and is read while it plays: the head, the directory's start, the first piece, the last one's second half,")
    w("# the scenes' mark; the sound goes on")
    w("sysex_out")
    for off, n in ((0, HEAD), (0, READ_MAX), (USE, READ_MAX), (USE + PIECE * (inf["used"] - 1) + READ_MAX, READ_MAX)):
        w("sysex " + hexs(read(0, off, n)))
        w("expect_sysex " + hexs(read_answer(0, off, fl[off:off + n])))
        w("wait 6")
    w("sysex " + hexs(read(1, 0, 8)))
    w("expect_sysex " + hexs(read_answer(1, 0, mark)))
    w("peakreset")
    w("wait 1000")
    w("expect peak_db_min -30")
    w("shot yours.png")
    w("tap PLAY")
    w("wait 300")
    w("# it stays through a restart")
    w("reboot")
    w("wait 700")
    w("expect kits 10")
    w(f"expect yours {nb}")
    w("# a kit that does not check (7 sections): refused (6), and nothing of YOURS is left")
    send(small, answers=False)
    w("expect_sysex " + hexs(answer(0x12, [0])))
    w("expect_sysex " + hexs(answer(0x14, [6])))
    w("said YOURS NOT A KIT")
    w("expect kits 9")
    w("expect yours 0")
    w("# THINK again, a byte of a piece changed on the way: the CRC (5)")
    send(thk, answers=False, change=USE + 700)
    w("expect_sysex " + hexs(answer(0x14, [5])))
    w("said YOURS DID NOT COME WHOLE")
    w("expect kits 9")
    w("# and whole: THINK is back; ERASE: gone")
    send(thk, answers=False)
    w("expect_sysex " + hexs(answer(0x14, [0])))
    w("expect kits 10")
    if go:
        w("wait 30")
        w("expect v.KIT 9")
        w(f"expect v.TEMPO {tempo}")
    w("# RESAMPLE over a kit from the computer: only on a second hold (within 4 s), then TAPE 1 is all there is")
    w("turn PRESET 6")
    w("tap PLAY")
    w("wait 3300")
    w("tap REC")
    w("wait 300")
    w("press GLO")
    w("wait 700")
    w("release GLO")
    w("said HOLD AGAIN: THINK GOES")
    w("wait 300")
    w("expect yours_from 0")
    w(f"expect yours {nb}")
    w("press GLO")
    w("wait 700")
    w("release GLO")
    w("said TAKING THE LOOP")
    w("wait 2000")
    w("expect yours_job 0")
    w("said TAPE 1 KIT 10, GROOVE A")
    w("expect yours_from 1")
    w("expect yours 1")
    w("expect kits 10")
    w("tap PLAY")
    w("wait 300")
    w("# the take read back: the directory and every place of the ring, the answers kept as they went out (tape.syx).")
    w("# fm1/build.sh host makes the .pvu of them that the kit page would save, and checks it as the FM-1 checks a kit")
    w("sysex_out")
    w("sysex_log out:tape.syx")                         # (out: into this script's own folder of the build)
    for off in range(0, USE + PIECES * PIECE, READ_MAX):
        w("sysex " + hexs(read(0, off)))
        w("wait 6")
    w("sysex_log off")
    w("sysex_out")
    w("sysex " + hexs(erase()))
    w("wait 20")
    w("sysex " + hexs(erase()))
    w("expect_sysex " + hexs(answer(0x15, [0])))
    w("said YOURS GONE")
    w("wait 10")
    w("expect kits 9")
    w("expect yours 0")
    w("reboot")
    w("wait 700")
    w("expect kits 9")
    return "\n".join(L) + "\n"


def scenescript(blob):
    """-> the host simulator's script: the sixteen scenes put back from a computer"""
    params, fresh, fx, fxp = scene_map()
    at = {p[0]: i for i, p in enumerate(params)}
    ng, count = len(params), len(fresh)
    crush = fx.index("FX_CRUSH")
    touch = fresh[at["P_TOUCH"]]                         # (the panel's, as the factory's scenes have it: NORMAL)

    def rows(ghost, cur):                                # sixteen scenes, each with numbers of its own
        out = []
        for i in range(SCENES):
            r = list(fresh)
            r[at["P_TEMPO"]] = 100 + 4 * i
            r[at["P_KIT"]] = i % 9
            r[at["P_GHOST"]] = ghost(i)
            r[at["P_DRIFT"]] = 5 * i + 10
            r[at["P_TOUCH"]] = 3                         # FIRM in the file: the FM-1 keeps its panel's
            r[ng + 4 * 2: ng + 4 * 3] = [crush, fxp[(fx[crush], 0)][2], fxp[(fx[crush], 1)][1], fxp[(fx[crush], 2)][2]]
            r[count - 3] = 1 << 8                        # the ninth key locked on
            r[count - 1] = 1 << 1                        # the second part locked at 50 %
            out.append(r)
        return scenes_store(out, cur)

    def kept(store):                                     # what the FM-1 holds once it has taken them: TOUCH its own
        rw = scenes_rows(store)
        for r in rw:
            r[at["P_TOUCH"]] = touch
        return scenes_store(rw, store[4])

    s1, s2, s3 = rows(lambda i: 3 * i + 2, 5), rows(lambda i: 90 - i, 11), rows(lambda i: 50 + i, 14)
    thk = pack(blob, kit=1)
    L = []
    w = L.append
    hello0 = answer(0x11, [2, 0, 147 & 127, 147 >> 7, 0, 0, 0, 0])
    hello2 = answer(0x11, [2, 2, 147 & 127, 147 >> 7, 0, 0, 0, 0])

    def ask(f, a):
        w("sysex " + hexs(f))
        w("expect_sysex " + hexs(a))

    def send(store, last=0, change=None, upto=None):     # SCENES, its DATA, END (answered `last`)
        w("sysex_out")                                   # (what went out before: forgotten, so each answer is this send's)
        fr = scenes_frames(store)
        for i, (f, a) in enumerate(fr[:upto]):
            if change is not None and i == 1 + change // PIECE:
                bad = bytearray(store)
                bad[change] ^= 0x55
                f = data(bytes(bad), change // PIECE * PIECE)
            ask(f, answer(0x14, [last]) if i == len(fr) - 1 else a)
        w("wait 10")                                     # (the engine goes to the scene at its next block)

    def there(store, say):                               # the scenes are these: the one in hand, its numbers, its start
        k = scenes_rows(store)[store[4]]
        w(f"# {say}")
        w(f"expect scene {store[4] + 1}")
        w(f"expect s.TEMPO {k[at['P_TEMPO']]}")
        w(f"expect s.GHOST {k[at['P_GHOST']]}")
        w("sysex_out")
        ask(read(1, 0), read_answer(1, 0, store[:READ_MAX]))
        w("wait 6")

    def whole(store):                                    # ... read back whole
        w("sysex_out")
        for off in range(0, len(store), READ_MAX):
            n = min(READ_MAX, len(store) - off)
            ask(read(1, off, n), read_answer(1, off, store[off:off + n]))
            w("wait 6")

    def now(store):                                      # what plays is the scene in hand
        k = scenes_rows(store)[store[4]]
        for n in ("TEMPO", "KIT", "GHOST", "DRIFT", "TOUCH"):
            w(f"expect v.{n} {k[at['P_' + n]]}")
        w(f"expect v.key3 {k[ng + 8]}")
        w(f"expect v.key3.2 {k[ng + 10]}")
        w(f"expect v.locks {k[count - 3]}")
        w("expect v.lock9 4")
        w(f"expect v.lock2 {2 if k[count - 1] else 0}")
        w("expect dirty 0")

    w("# PIKOVIBE FM-1 in the host simulator: the sixteen scenes put back from a computer, as the kit page sends a")
    w("# .pvs (SysEx F0 7D 50 56 07 SCENES, then DATA and END: app/pv_yours.h). Made by tools/pvu.py scenescript from")
    w("# app/pv_map.h and bank.bin (fm1/build.sh host): not edited by hand.")
    w("wait 700")
    w("master 4096")
    w("listen")
    w("expect scene 1")
    w("expect v.GHOST 25")
    w(f"# sixteen scenes, each with a tempo, a kit, a GHOST and a DRIFT of its own, CRUSH on the third key, the ninth")
    w(f"# locked on, the second part locked, TOUCH at FIRM, the sixth in hand: {len(s1)} bytes in {len(scenes_frames(s1)) - 2} DATA frames. While")
    w("# they come HELLO says so (writing 2), and nothing changes before END")
    w("sysex_out")
    fr = scenes_frames(s1)
    ask(*fr[0])
    ask(hello(), hello2)
    for f, a in fr[1:-1]:
        ask(f, a)
    w("expect scene 1")
    w("expect v.GHOST 25")
    ask(*fr[-1])
    w("wait 10")
    w("said SCENES FROM THE COMPUTER")
    e1 = kept(s1)
    there(e1, "the FM-1 is at the file's scene, and TOUCH is still the panel's (NORMAL)")
    now(e1)
    ask(hello(), hello0)
    w("# read back whole: the file's bytes, TOUCH apart")
    whole(e1)
    w("# the next scene is the file's seventh; a restart: the sixth again, as it was put back")
    w("turn PRESET 1")
    w("expect scene 7")
    w("wait 100")
    w(f"expect v.GHOST {3 * 6 + 2}")
    w(f"expect v.TEMPO {100 + 4 * 6}")
    w("reboot")
    w("wait 700")
    w("listen")
    there(e1, "after the restart")
    now(e1)
    w("# what is refused, and each time the scenes stay as they are. While it plays: STOP first (8)")
    w("tap PLAY")
    w("wait 300")
    w("sysex_out")
    ask(scenes(s2), answer(0x17, [8]))
    ask(hello(), hello0)
    w("tap PLAY")
    w("wait 300")
    w("expect run 0")
    there(e1, "(as they were)")
    w("# PLAY between the last DATA and END: 8, and END once more: not writing (1)")
    send(s2, upto=-1)
    w("tap PLAY")
    w("wait 300")
    w("sysex_out")
    ask(end(), answer(0x14, [8]))
    w("tap PLAY")
    w("wait 300")
    w("expect run 0")
    w("sysex_out")
    ask(end(), answer(0x14, [1]))
    there(e1, "(as they were)")
    w("# a byte changed on the way: the CRC (5)")
    send(s2, last=5, change=1000)
    there(e1, "(as they were)")
    w("# scenes with a mark no version had (77 numbers), and ones two bytes short: not scenes this version takes (6)")
    send(struct.pack("<I", PK_MAGIC + count - 1) + s2[4:], last=6)
    send(s2[:-2], last=6)
    there(e1, "(as they were)")
    w("# scenes of a later version (79 numbers), and no scenes at all: out of range (2); a frame cut short: 4; DATA")
    w("# after any of them: not writing (1)")
    w("sysex_out")
    ask(frame(0x07, u32(8 + 2 * SCENES * (count + 1)) + u32(0)), answer(0x17, [2]))
    ask(frame(0x07, u32(4) + u32(0)), answer(0x17, [2]))
    ask(frame(0x07, u32(len(s2))), answer(0x17, [4]))
    ask(data(s2, 0), answer(0x13, u32(0) + bytes([1])))
    w("# DATA past the scenes' end is refused (2), so nothing but the scenes' own bytes is ever taken; END: the CRC")
    w("sysex_out")
    ask(scenes(s3), answer(0x17, [0]))
    off = len(s3) - 100
    ask(frame(0x03, u32(off) + bytes([PIECE & 127, PIECE >> 7]) + seven(bytes(PIECE))), answer(0x13, u32(off) + bytes([2])))
    ask(data(thk, USE), answer(0x13, u32(USE) + bytes([2])))
    ask(end(), answer(0x14, [5]))
    there(e1, "(as they were)")
    w("# the store does not take them (a flash that fails): 3, SAVE FAILED, and the scenes are the store's again")
    w("flash_fail 1")
    send(s2, last=3)
    w("said SAVE FAILED")
    w("flash_fail 0")
    there(e1, "(as they were)")
    now(e1)
    w("# SCENES while a kit is on its way from the computer: the scenes take over (the kit's DATA is then out of")
    w("# range), and kit 10 stays empty")
    w("sysex_out")
    w("sysex " + hexs(begin(thk)))
    w("wait 10")
    ask(begin(thk), answer(0x12, [0]))
    ask(data(thk, 0), answer(0x13, u32(0) + bytes([0])))
    fr = scenes_frames(s3)
    ask(*fr[0])
    ask(hello(), hello2)
    ask(data(thk, USE), answer(0x13, u32(USE) + bytes([2])))
    for f, a in fr[1:]:
        ask(f, a)
    w("wait 10")
    w("said SCENES FROM THE COMPUTER")
    e3 = kept(s3)
    there(e3, "the fifteenth scene of these")
    now(e3)
    w("expect kits 9")
    w("expect yours 0")
    w("# scenes as 3.3 kept them (70 numbers a scene, no DICE and FILL pages): taken, each key's numbers in their new")
    w("# places, what 3.3 did not have as a fresh scene has it (DRIFT 25)")
    o33 = scenes_as(s1[:4] + bytes([9]) + s1[5:], 70)
    send(o33)
    w("said SCENES FROM THE COMPUTER")
    e33 = kept(scenes_grown(o33))
    there(e33, "the tenth scene of the first file")
    now(e33)
    whole(e33)
    w("# ... and as 3.1 kept them (68 numbers: no part locks)")
    o31 = scenes_as(s1[:4] + bytes([2]) + s1[5:], 68)
    send(o31)
    e31 = kept(scenes_grown(o31))
    there(e31, "the third scene")
    now(e31)
    whole(e31)
    w("reboot")
    w("wait 700")
    w("listen")
    there(e31, "after the restart")
    now(e31)
    w("# a RESAMPLE take that starts while scenes are on their way ends the transfer (the two share a buffer): END")
    w("# is then answered 1, and the scenes are as they were")
    w("tap PLAY")
    w(f"wait {8 * 60000 // scenes_rows(e31)[e31[4]][at['P_TEMPO']] + 700}")   # (two bars of it, for REC to grab)
    w("tap REC")
    w("wait 300")
    w("tap PLAY")
    w("wait 300")
    w("expect run 0")
    send(s2, upto=-1)
    w("press GLO")
    w("wait 700")
    w("release GLO")
    w("said TAKING THE LOOP")
    w("wait 2000")
    w("expect yours_job 0")
    w("expect yours 1")
    w("sysex_out")
    ask(end(), answer(0x14, [1]))
    there(e31, "(as they were)")
    w("# SCENES while a take is written: busy (7). (GLO's hold starts the take 600 ms after the press, and writing")
    w("# these two bars takes it more than 80 ms.) The page asks again; once the take is kept, SCENES is taken")
    w("sysex_out")
    w("press GLO")
    w("wait 630")
    ask(scenes(s2), answer(0x17, [7]))
    w("release GLO")
    w("wait 2000")
    w("expect yours_job 0")
    w("expect yours 2")
    send(s2)
    w("said SCENES FROM THE COMPUTER")
    e2 = kept(s2)
    there(e2, "the twelfth scene of the second file")
    now(e2)
    w("expect kits 10")
    w("expect yours 2")
    return "\n".join(L) + "\n"


def main(argv):
    if len(argv) < 3 or argv[1] not in ("pack", "check", "info", "hostscript", "scenescript", "unlog") or (argv[1] == "unlog" and len(argv) < 4):
        print(__doc__)
        return 2
    if argv[1] == "unlog":
        try:
            bad, img = unlog(open(argv[2], "rb").read())
        except OSError as e:
            bad, img = [str(e)], b""
        if img:
            open(argv[3], "wb").write(img)
        if bad:
            print("FAIL unlog: " + "; ".join(bad))
            return 1
        inf = check(img)[1]
        print(f"  ok kit {inf['kit']} read back from the FM-1 ({'its own takes' if inf['frm'] else 'a kit from a computer'}): "
              f"{len(inf['sections'])} sections in {inf['used']} pieces, and it checks as a kit ({argv[3]}, {len(img)} bytes)")
        return 0
    if argv[1] == "hostscript":
        sys.stdout.write(hostscript(open(argv[2], "rb").read(), "--go" in argv[3:]))
        return 0
    if argv[1] == "scenescript":
        sys.stdout.write(scenescript(open(argv[2], "rb").read()))
        return 0
    if argv[1] == "pack":
        a = argv[2:]
        out, kit, sections, name = "yours.pvu", 0, None, None
        src = a[0]
        i = 1
        while i < len(a):
            if a[i] == "-o":
                out = a[i + 1]
            elif a[i] == "--kit":
                kit = int(a[i + 1])
            elif a[i] == "--sections":
                sections = a[i + 1]
            elif a[i] == "--name":
                name = a[i + 1]
            i += 2
        img = pack(open(src, "rb").read(), kit, sections, name)
        open(out, "wb").write(img)
        bad, inf = check(img)
        print(f"{out}: {len(img)} bytes, kit {inf.get('kit')}, {inf.get('used')} of {PIECES} pieces"
              + ("" if not bad else "; " + "; ".join(bad)))
        return 1 if bad else 0
    img = open(argv[2], "rb").read()
    if img[:4] == struct.pack("<I", PVS):                # the scenes
        bad, inf = scenes_check(img)
        if inf:
            print(f"{inf['scenes']} scenes of {inf['count']} numbers each, scene {(inf['cur'] or 0) + 1} in hand"
                  + (f", saved at {inf['unix']} (Unix seconds)" if inf["unix"] else ""))
        for b in bad:
            print("PROBLEM: " + b)
        return 1 if bad else 0
    bad, inf = check(img)
    if inf:
        print(f"kit {inf['kit']} at {inf['bpm']:g} BPM: {inf['nsec']} grooves, {inf['nfill']} fills, "
              f"{inf['used']} of {PIECES} pieces (seq {inf['seq']})")
        for s in inf["sections"]:
            print(f"  {s['name']:<12} {s['rate']} Hz, {s['bpm']:g} BPM, {s['beats']} beats, {s['len']} samples, "
                  f"{s['pieces']} pieces from {s['at']}{', fill' if s['fill'] else ''}")
    for b in bad:
        print("PROBLEM: " + b)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
