# a test input for LIVE: a plucked riff, two bars at 165 then more (48 kHz mono 16-bit)
import math, struct, sys, wave
sr = 48000; n = sr * 14
notes = [45, 48, 52, 55, 57, 55, 52, 48]
out = []
for i in range(n):
    t = i / sr; step = int(t / (60 / 165 / 2)); tt = t - step * (60 / 165 / 2)
    f = 440 * 2 ** ((notes[step % 8] - 69) / 12)
    out.append(0.5 * math.sin(2 * math.pi * f * tt) * math.exp(-tt * 9))
w = wave.open(sys.argv[1], "wb"); w.setnchannels(1); w.setsampwidth(2); w.setframerate(sr)
w.writeframes(b"".join(struct.pack("<h", int(max(-1, min(1, s)) * 32767)) for s in out)); w.close()
