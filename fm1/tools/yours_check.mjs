// SPDX-License-Identifier: MIT - Copyright (c) 2026 Evan (ewlusky).
// The kit page's core (tools/yours.html, between "---- core" and "---- end core") against tools/pvu.py: a kit made from
// three synthetic loops must pass pvu.py check (the FM-1's pvu_check), its frames must be pvu.py's byte for byte, and
// what the page plays as "the FM-1's" must be what the engine decodes; and the page's resampler and its reading of a
// file's rate. Run by fm1/build.sh check (Node 18 or later).
import { readFileSync, writeFileSync, mkdtempSync } from 'node:fs'
import { execFileSync } from 'node:child_process'
import { tmpdir } from 'node:os'
import { join, dirname } from 'node:path'
import { fileURLToPath } from 'node:url'

const here = dirname(fileURLToPath(import.meta.url))
const page = readFileSync(join(here, 'yours.html'), 'utf8')
const a = page.indexOf('// ---- core'), b = page.indexOf('// ---- end core')
if (a < 0 || b < 0) throw new Error('yours.html: no core markers')
const P = new Function(page.slice(a, b) + '\nreturn pvYours()')()
let fails = 0
const ok = (cond, what) => { console.log(`${cond ? '  ok ' : 'FAIL '} ${what}`); if (!cond) fails++ }

// three loops at 22,050 Hz: a two-bar groove at 96 (kick, snare, hats), another at 96, a one-bar fill
function loop(rate, bpm, beats, seed) {
  const n = Math.round(rate * 60 / bpm * beats), x = new Float32Array(n), eighth = n / (beats * 2)
  let r = seed
  const rnd = () => ((r = (r * 1103515245 + 12345) >>> 0) / 4294967296) * 2 - 1
  let last = 0
  const hatNoise = () => { const v = rnd(), d = v - last; last = v; return d }   // noise, its top: a hat
  for (let s = 0; s < beats * 2; s++) {
    const at = Math.round(s * eighth + (s % 3) * 40)          // a little off the grid: the cut finds the hit
    const kind = s % 4 === 0 ? 'k' : s % 4 === 2 ? 's' : 'h'
    for (let i = 0; i < eighth * 0.8 && at + i < n; i++) {
      const t = i / rate
      x[at + i] += kind === 'k' ? 0.9 * Math.sin(2 * Math.PI * (55 + 90 * Math.exp(-t * 40)) * t) * Math.exp(-t * 9)
        : kind === 's' ? (0.5 * rnd() + 0.3 * Math.sin(2 * Math.PI * 190 * t)) * Math.exp(-t * 18)
        : 0.3 * hatNoise() * Math.exp(-t * 30)
    }
  }
  return x
}
const rate = 22050
const secs = [loop(rate, 96, 8, 1), loop(rate, 96, 8, 7), loop(rate, 96, 4, 3)]
ok(P.pickRate(secs.map((x) => ({ seconds: x.length / rate }))) === 11025, 'three loops of 12.5 s together: 11,025 Hz is the highest rate that fits')
// five grooves and three fills: the kit takes the first four and the first two, in their order, and a loop it leaves
// out has no say in the rate (until 4.5 it had: a kit that fits at 22,050 Hz went in at 11,025)
{
  const list = [1.5, 1.5, 1.5, 1.5, 3].map((seconds, i) => ({ seconds, fill: false, i })).concat([0.3, 0.3, 3].map((seconds, i) => ({ seconds, fill: true, i: 5 + i })))
  const taken = P.kitTakes(list)
  ok(taken.map((t) => t.i).join() === '0,1,2,3,5,6', 'of five grooves and three fills the kit takes the first four and the first two')
  ok(P.pickRate(taken) === 22050 && P.pickRate(list) === 11025, `the loops left out have no say in the rate: ${P.pickRate(taken)} Hz for the six taken (with the two left out it was ${P.pickRate(list)} Hz)`)
}
const sections = [
  { name: 'groove one.wav', x: secs[0], rate, beats: 8, bpm: 96, fill: false },
  { name: 'Groove 2!.wav', x: secs[1].subarray(0, 50000), rate, beats: 8, bpm: 96 * secs[1].length / 50000, fill: false },
  { name: 'fill.wav', x: secs[2], rate, beats: 4, bpm: 96, fill: true },
]
let img
try {
  img = P.build(sections, 'my kit')
  ok(false, 'a kit past the 147 pieces is refused')
} catch (e) { ok(/pieces/.test(e.message), `a kit past the 147 pieces is refused (${e.message})`) }
sections[2].bpm = 400
try {
  P.build(sections, 'my kit')
  ok(false, 'a tempo the FM-1 would refuse (400) is refused by the page')
} catch (e) { ok(/tempo/.test(e.message), `a tempo the FM-1 would refuse (400) is refused by the page (${e.message})`) }
sections[2].bpm = 96
sections[0].x = secs[0].subarray(0, 40000)
sections[0].bpm = 96 * secs[0].length / 40000
img = P.build(sections, 'my kit')
const k = P.readImage(img)
ok(k.name === 'MY KIT' && k.sections.length === 3 && k.sections[2].fill, `the kit reads back: ${k.name}, ${k.sections.map((s) => s.name).join(', ')}`)
ok(k.sections[1].name === 'GROOVE 2', 'names: upper case, the extension and odd characters gone')
const dir = mkdtempSync(join(tmpdir(), 'yours-'))
const f = join(dir, 'k.pvu')
writeFileSync(f, img)
let out = ''
try { out = execFileSync(process.env.PYTHON || 'python3', [join(here, 'pvu.py'), 'check', f], { encoding: 'utf8' }) } catch (e) { out = (e.stdout || '') + 'FAILED' }
ok(!/PROBLEM|FAILED/.test(out), 'pvu.py check (the FM-1\'s pvu_check) passes it:\n' + out.trimEnd().replace(/^/gm, '        '))

// the slices: on the hits, and kick / snare / hat as made
const m = sections[2].slices
const kinds = m.kind.slice(0, 8).join('')
ok(kinds.startsWith('1') && kinds[2] === '2' && kinds[1] === '3', `the fill's slices marked kick, hat, snare, hat ...: ${kinds}`)
ok(m.hit[1] > 0 && Math.abs(m.hit[1] - Math.round(secs[2].length / 8) - 40) < 60, `a slice cut on its hit, not the grid (${m.hit[1]})`)

// the frames: pvu.py's, byte for byte
const frames = [P.frame(1), P.frame(2, [...P.u32(img.length), ...P.u32(P.crc32(img))])]
for (let off = 0; off < img.length; off += 512) {
  const n = Math.min(512, img.length - off)
  frames.push(P.frame(3, [...P.u32(off), n & 127, n >> 7, ...P.pack7(img.subarray(off, off + n))]))
}
frames.push(P.frame(4), P.frame(5))
const py = `
import sys; sys.path.insert(0, ${JSON.stringify(here)})
import pvu
img = open(${JSON.stringify(f)}, 'rb').read()
fr = [pvu.hello()] + [x for x, _ in pvu.send_frames(img)] + [pvu.erase()]
print("\\n".join(x.hex() for x in fr))`
const pyFrames = execFileSync(process.env.PYTHON || 'python3', ['-c', py], { encoding: 'utf8' }).trim().split('\n')
const jsFrames = frames.map((x) => Buffer.from(x).toString('hex'))
ok(pyFrames.length === jsFrames.length && pyFrames.every((h, i) => h === jsFrames[i]), `${jsFrames.length} frames, the page's and pvu.py's the same`)
ok(Math.max(...frames.map((x) => x.length - 2)) <= 640, `every frame fits the FM-1's 640 bytes (${Math.max(...frames.map((x) => x.length))} with F0 and F7)`)

// what "Hear" plays is what the engine decodes: each piece from its mark, through the image's own bytes
const dv = new DataView(img.buffer)
for (let i = 0; i < 3; i++) {
  const o = 32 + 16 + 256 * i, off = dv.getUint32(o + 12, true), len = dv.getUint32(o + 16, true), ck = dv.getUint32(o + 20, true), nck = dv.getUint16(o + 28, true)
  const marks = [], data = img.subarray(P.USE + off, P.USE + off + nck * 512)
  for (let c = 0; c < nck; c++) marks.push([dv.getInt16(32 + ck + 4 * c, true), img[32 + ck + 4 * c + 2]])
  const d = P.imaDecode(data, marks, len), s = sections[i].decoded
  let same = d.length === s.length
  for (let j = 0; same && j < d.length; j++) same = d[j] === s[j]
  let e = 0, sig = 0
  const g = sections[i].slices.g
  for (let j = 0; j < len; j++) { e += (d[j] - sections[i].x[j] * g) ** 2; sig += (sections[i].x[j] * g) ** 2 }
  ok(same && 10 * Math.log10(sig / e) > 18, `section ${i}: the image decodes to what Hear plays, ${(10 * Math.log10(sig / e)).toFixed(1)} dB over the coder's noise`)
}

// a kit file whose tempo the FM-1 would refuse is refused when it is opened (the FM-1 says so only after the old kit went)
const sums = (im) => {
  const v = new DataView(im.buffer)
  v.setUint32(12, P.crc32(im, 32, 32 + v.getUint32(8, true)), true)
  v.setUint32(28, P.crc32(im, 0, 28), true)
  return im
}
for (const [what, at] of [['a section at 20 BPM', 32 + 16 + 26], ['the kit at 0 BPM', 32 + 16 + 256 * 3 + 20]]) {
  const bad = Uint8Array.from(img)
  new DataView(bad.buffer).setUint16(at, what.includes('20') ? 200 : 0, true)
  let said = ''
  try { P.readImage(sums(bad)) } catch (e) { said = e.message }
  ok(/tempo/.test(said), `a kit file with ${what} is refused when it is opened (${said || 'it was read'})`)
}
ok(P.readImage(sums(Uint8Array.from(img))).sections.length === 3, 'and the same file with its sums made again reads')

// the page's own resampler: loops of one second at 44,100 and 48,000 Hz brought to each of the kit's rates. A tone
// 1 kHz over half the kit's rate must be gone (it folded back into the kit before 4.4's fixes), a tone inside must
// come through as it was, to the first and the last sample (the filter reads round the loop's seam)
const part = (x, f, rate) => {
  let re = 0, im = 0
  for (let i = 0; i < x.length; i++) { re += x[i] * Math.cos(2 * Math.PI * f * i / rate); im += x[i] * Math.sin(2 * Math.PI * f * i / rate) }
  return 2 * Math.hypot(re, im) / x.length
}
const dB = (v) => 20 * Math.log10(Math.max(v, 1e-12))
let worstFold = -999, worstErr = 0
for (const from of [44100, 48000]) for (const to of [22050, 16000, 11025, 8000]) {
  const over = Math.floor(to / 2) + 1000, inside = Math.round(to * 0.2), x = new Float32Array(from)
  for (let i = 0; i < from; i++) x[i] = 0.5 * Math.sin(2 * Math.PI * over * i / from) + 0.25 * Math.sin(2 * Math.PI * inside * i / from + 1)
  const y = P.resample(x, to)
  worstFold = Math.max(worstFold, dB(part(y, to - over, to) / 0.5))
  for (let i = 0; i < to; i++) worstErr = Math.max(worstErr, Math.abs(y[i] - 0.25 * Math.sin(2 * Math.PI * inside * i / to + 1)))
}
ok(worstFold < -80, `the resampler: a tone 1 kHz over half the kit's rate comes out at ${worstFold.toFixed(1)} dB at the worst (eight pairs of rates)`)
ok(worstErr < 1e-4, `the resampler: a tone inside comes through as it was, seam and all (largest error ${worstErr.toExponential(1)})`)
{
  // a file at 96,000 Hz brought to 8,000 (a twelfth): the filter is longer there, and a tone 500 Hz over is gone too
  const x = new Float32Array(96000)
  for (let i = 0; i < 96000; i++) x[i] = 0.5 * Math.sin(2 * Math.PI * 4500 * i / 96000)
  const fold = dB(part(P.resample(x, 8000), 3500, 8000) / 0.5)
  ok(fold < -80, `the resampler, 96,000 down to 8,000 Hz: a tone 500 Hz over half the kit's rate comes out at ${fold.toFixed(1)} dB`)
}
{
  // a hit on the loop's seam and one 0.3 s in, 48,000 to 16,000 Hz: each where it was, the one on the seam whole
  const from = 48000, to = 16000, x = new Float32Array(from), at = 0.3 * from + 0.4, w = 0.001 * from
  const bell = (d) => Math.exp(-0.5 * (d / w) * (d / w))
  for (let i = 0; i < from; i++) x[i] = bell(Math.min(i, from - i)) + bell(i - at)
  const y = P.resample(x, to)
  let k = Math.round(at * to / from)
  const fit = 0.5 * (Math.log(y[k - 1]) - Math.log(y[k + 1])) / (Math.log(y[k - 1]) - 2 * Math.log(y[k]) + Math.log(y[k + 1]))
  ok(Math.abs(k + fit - at * to / from) < 0.01, `the resampler: a hit stays where it was (${(k + fit - at * to / from).toFixed(4)} of a sample off)`)
  ok(Math.abs(y[0] - 1) < 1e-3 && Math.abs(y[1] - y[to - 1]) < 1e-4, `the resampler: a hit on the loop's seam is whole (${y[0].toFixed(5)}, ${y[1].toFixed(5)} after it, ${y[to - 1].toFixed(5)} before)`)
  const up = new Float32Array(16000)
  for (let i = 0; i < 16000; i++) up[i] = 0.5 * Math.sin(2 * Math.PI * 3000 * i / 16000)
  const u = P.resample(up, 22050)
  ok(Math.abs(dB(part(u, 3000, 22050) / 0.5)) < 0.01 && dB(part(u, 22050 - 13000, 22050) / 0.5) < -80,
    `the resampler, 16,000 up to 22,050 Hz: the tone at ${dB(part(u, 3000, 22050) / 0.5).toFixed(3)} dB, its image ${dB(part(u, 9050, 22050) / 0.5).toFixed(1)} dB`)
  const same = P.resample(up, 16000)
  ok(same.length === 16000 && same.every((v, i) => v === up[i]), 'the resampler: a loop already at the kit\'s rate is left as it is')
}

// the rate a file names (the page decodes at it, so the browser does not resample)
{
  const bytes = (...p) => Uint8Array.from(p.flatMap((v) => typeof v === 'string' ? [...v].map((c) => c.charCodeAt(0)) : v))
  const le = (v, n = 4) => Array.from({ length: n }, (_, i) => (v >>> (8 * i)) & 255)
  const wav = (rate, extra = []) => bytes('RIFF', le(0), 'WAVE', extra, 'fmt ', le(16), le(1, 2), le(2, 2), le(rate), le(rate * 4), le(4, 2), le(16, 2), 'data', le(0))
  const got = [
    P.fileRate(wav(44100)), P.fileRate(wav(96000, Array.from(bytes('LIST', le(5), 'INFOx', [0])))),
    P.fileRate(bytes('FORM', le(0), 'AIFF', 'COMM', [0, 0, 0, 18], [0, 2], [0, 0, 0, 0], [0, 16], [0x40, 0x0e, 0xbb, 0x80, 0, 0, 0, 0, 0, 0])),
    P.fileRate(bytes('fLaC', [0x80, 0, 0, 34], [16, 0, 16, 0], [0, 0, 0, 0, 0, 0], [0x0a, 0xc4, 0x42, 0xf0])),
    P.fileRate(bytes('OggS', new Array(22).fill(0), [1], [30], '\x01vorbis', le(0), [2], le(32000))),
    P.fileRate(bytes('ID3', [4, 0, 0], [0, 0, 0, 5], [0, 0, 0, 0, 0], [0xff, 0xfb, 0x90, 0x00])),
    P.fileRate(bytes([0xff, 0xf3, 0x54, 0x00])), P.fileRate(bytes('not a sound at all')), P.fileRate(new Uint8Array(0)),
    P.fileRate(bytes([0x1a, 0x45, 0xdf, 0xa3], new Array(40).fill(7), [0xff, 0xfb, 0x90, 0x00])), P.fileRate(bytes([0, 0, 0, 0x20], 'ftypM4A ', new Array(20).fill(0), [0xff, 0xfb, 0x90, 0x00])),
  ]
  ok(got.join() === '44100,96000,48000,44100,32000,44100,24000,0,0,0,0', `the rate a file names (WAV, WAV after a LIST, AIFF, FLAC, Ogg, MP3 after ID3, MPEG 2, none, empty, and a WebM and an MP4 with a chance MPEG head inside): ${got.join(', ')}`)
}
console.log(fails ? `yours_check: ${fails} failed` : 'yours_check: the kit page makes what the FM-1 takes')
process.exit(fails ? 1 : 0)
