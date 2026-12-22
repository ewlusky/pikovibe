#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""pvu.py: YOURS, PIKOVIBE FM-1's kit of one's own, as a computer sends it (app/pv_user.h says how it is kept).

    python3 fm1/tools/pvu.py pack BANK.bin [-o yours.pvu] [--kit N] [--sections A,B,FILL1] [--name NAME]
    python3 fm1/tools/pvu.py check yours.pvu
    python3 fm1/tools/pvu.py info yours.pvu
    python3 fm1/tools/pvu.py hostscript BANK.bin > yours_pc.txt

pack: a kit of a PVB2 bank (tools/prep_bank.py's bank.bin; --kit picks one of several, 0 by default) becomes the
image the FM-1 takes: its directory (3,584 bytes: the head, the bank of one kit, its sections' marks) and then its
sections' pieces of 512 bytes from the ring's place 0. --sections keeps some of its grooves (A to D) and fills (FILL1,
FILL2), in that order, so that a kit fits the 147 pieces (75,264 bytes) there are. check: the image as the FM-1 checks
it (pvu_check), and how much of the ring it takes. The kit page (web) makes the same image from a WAV.
hostscript: a script for fm1-base's host simulator (fm1/build.sh host makes it and runs it with the hand-written
ones): a kit of the bank sent as the kit page sends it, over the FM-1's SysEx (F0 7D 50 56: app/pv_yours.h), and
every answer checked.
"""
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


def hostscript(blob):
    """-> the host simulator's script: YOURS from a computer"""
    thk = pack(blob, kit=1)                              # THINK: two grooves and a fill, 92 pieces
    bad, inf = check(thk)
    assert not bad, bad
    nb = len(inf["sections"])
    small = bytearray(pack(blob, kit=0, sections="A"))   # a kit the FM-1 must refuse: its sections' count past six
    struct.pack_into("<H", small, HEAD + 4, 7)
    body = bytes(small[HEAD:HEAD + struct.unpack_from("<I", small, 8)[0]])
    small[0:HEAD] = head(1, body, 0, struct.unpack_from("<H", small, 18)[0])
    small = bytes(small)
    L = []
    w = L.append
    w("# PIKOVIBE FM-1 in the host simulator: YOURS from a computer, as the kit page sends it (SysEx F0 7D 50 56,")
    w("# app/pv_yours.h). Made by tools/pvu.py hostscript from bank.bin (fm1/build.sh host): not edited by hand.")
    w("wait 700")
    w("master 4096")
    w("listen")
    w("expect kits 9")
    w("expect yours 0")
    w("# HELLO: the protocol 1, not writing, 147 pieces, none in use, no sections")
    w("sysex " + hexs(hello()))
    w("expect_sysex " + hexs(answer(0x11, [1, 0, 147 & 127, 147 >> 7, 0, 0, 0, 0])))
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
    nm = list(b"THINK")
    w("sysex " + hexs(hello()))
    w("expect_sysex " + hexs(answer(0x11, [1, 0, 147 & 127, 147 >> 7, inf["used"] & 127, inf["used"] >> 7, nb, 0] + nm)))
    w("# kit 10 plays it")
    w("turn ALGO 20 90")
    w("expect v.KIT 9")
    w("tap PLAY")
    w("wait 3000")
    w("expect kit 9")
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


def main(argv):
    if len(argv) < 3 or argv[1] not in ("pack", "check", "info", "hostscript"):
        print(__doc__)
        return 2
    if argv[1] == "hostscript":
        sys.stdout.write(hostscript(open(argv[2], "rb").read()))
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
