#!/usr/bin/env python3
"""pvb_wav.py - wrap a PIKOVIBE bank (PVB2, fm1/bank/bank.bin) into a WAV: pikovibe-kits.pvb.wav.

Browsers and the Playground take a WAV as a drop or in a Media folder but not a .pvb, so the bank travels as a WAV:
a tenth of a second of silence (any player opens it), then the bank whole in a chunk of its own, "pvb2". PIKOVIBE on
the VIBE FM finds that chunk and loads the kits.

    python3 tools/pvb_wav.py fm1/bank/bank.bin pikovibe-kits.pvb.wav
"""
import struct
import sys


def main(src, dst):
    bank = open(src, 'rb').read()
    if bank[:4] != b'PVB2':
        sys.exit('not a PIKOVIBE bank (PVB2): ' + src)
    rate = 22050
    silence = b'\0\0' * (rate // 10)
    fmt = struct.pack('<HHIIHH', 1, 1, rate, rate * 2, 2, 16)
    chunks = b'fmt ' + struct.pack('<I', len(fmt)) + fmt
    chunks += b'data' + struct.pack('<I', len(silence)) + silence
    chunks += b'pvb2' + struct.pack('<I', len(bank)) + bank + (b'\0' if len(bank) & 1 else b'')
    out = b'RIFF' + struct.pack('<I', 4 + len(chunks)) + b'WAVE' + chunks
    open(dst, 'wb').write(out)
    print(dst, len(out), 'bytes, bank', len(bank), 'bytes')


if __name__ == '__main__':
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    main(sys.argv[1], sys.argv[2])
