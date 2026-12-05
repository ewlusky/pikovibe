// what a wasmtest audio.wav holds, second by second: the level (dBFS, RMS and peak) and clipped samples
import fs from 'fs';
const b = fs.readFileSync(process.argv[2]);
let p = 12, fmt, data, dlen;
while (p + 8 <= b.length) { const id = b.toString('latin1', p, p + 4), len = b.readUInt32LE(p + 4); if (id === 'fmt ') fmt = { ch: b.readUInt16LE(p + 10), sr: b.readUInt32LE(p + 12), bits: b.readUInt16LE(p + 22), f: b.readUInt16LE(p + 8) }; if (id === 'data') { data = p + 8; dlen = len; break; } p += 8 + len + (len & 1); }
const bps = fmt.bits / 8, frames = Math.floor(dlen / (bps * fmt.ch));
const rd = (i) => fmt.f === 3 ? b.readFloatLE(data + i * bps) : fmt.bits === 16 ? b.readInt16LE(data + i * bps) / 32768 : b.readInt32LE(data + i * bps) / 2147483648;
const line = [];
for (let s = 0; s * fmt.sr < frames; s++) {
  let sum = 0, pk = 0, clip = 0, n = 0;
  for (let i = s * fmt.sr; i < Math.min(frames, (s + 1) * fmt.sr); i++) for (let c = 0; c < fmt.ch; c++) { const v = rd(i * fmt.ch + c); sum += v * v; n++; const a = Math.abs(v); if (a > pk) pk = a; if (a >= 0.999) clip++; }
  line.push(`${s}s ${(10 * Math.log10(sum / n + 1e-12)).toFixed(1)}/${(20 * Math.log10(pk + 1e-9)).toFixed(1)}${clip ? ' CLIP ' + clip : ''}`);
}
console.log(line.join(' | '));
