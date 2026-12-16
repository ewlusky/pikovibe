// SPDX-License-Identifier: MIT - Copyright (c) 2026 Evan (ewlusky).
// The kit page's core (tools/yours.html, between "---- core" and "---- end core") against tools/pvu.py: a kit made from
// three synthetic loops must pass pvu.py check (the FM-1's pvu_check), its frames must be pvu.py's byte for byte, and
// what the page plays as "the FM-1's" must be what the engine decodes. Run by fm1/build.sh check (Node 18 or later).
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
console.log(fails ? `yours_check: ${fails} failed` : 'yours_check: the kit page makes what the FM-1 takes')
process.exit(fails ? 1 : 0)
