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

// ---- kit 10 and the scenes read back, the scenes put back (4.5: READ, SCENES). A model of the FM-1's side of the
// protocol (pv_yours.h: HELLO, BEGIN, DATA, END, ERASE, READ, SCENES) over a model of its flash; the page's own
// client runs against it, and what comes back goes through pvu.py. (The FM-1's own READ and SCENES are held to
// pvu.py's frames in the simulator: 16_yours_pc, 17_scenes_pc.)
const PY = process.env.PYTHON || 'python3'
const py2 = (code) => execFileSync(PY, ['-c', `import sys; sys.path.insert(0, ${JSON.stringify(here)})\nimport pvu\n` + code], { encoding: 'utf8', maxBuffer: 1 << 26 }).trim()
const COUNT = Number(py2('print(pvu.scene_numbers())'))   // the numbers a scene holds, counted in pv_map.h
const TOUCH = Number(py2('print([p[0] for p in pvu.scene_map()[0]].index("P_TOUCH"))'))   // where TOUCH is among them
const SEC = 0x1000, PER = 7
const view = (u) => new DataView(u.buffer, u.byteOffset, u.byteLength)
const alike = (x, y) => x.length === y.length && x.every((v, i) => v === y[i])
const g32 = (p, i) => (p[i] | (p[i + 1] << 7) | (p[i + 2] << 14) | (p[i + 3] << 21) | (p[i + 4] << 28)) >>> 0
function fm1() {
  const fl = new Uint8Array(23 * SEC).fill(0xff)
  const d = { fl, cur: -1, writing: 0, total: 0, crc: 0, erased: 0, dir: new Uint8Array(P.USE), take: 0, full: 0, out: [], longest: 0, reads: 0,
    onRead: null, scenes: new Uint8Array(8 + 32 * COUNT), run: 0, failSave: 0, onData: null, datas: 0, took: 0 }
  view(d.scenes).setUint32(0, 0x504b5700 + COUNT, true)
  d.pieceOff = (q) => (2 + Math.floor(q / PER)) * SEC + (q % PER) * P.PIECE
  const whole = (c) => {
    const x = fl.subarray(c * SEC, c * SEC + P.USE), v = view(x), len = v.getUint32(8, true)
    return v.getUint32(0, true) === 0x31555650 && v.getUint32(28, true) === P.crc32(x, 0, 28) && len <= P.USE - P.HEAD &&
      v.getUint32(12, true) === P.crc32(x, P.HEAD, P.HEAD + len)
  }
  d.attach = () => {                              // the newest whole directory
    let best = 0
    d.cur = -1
    for (let c = 0; c < 2; c++) if (whole(c)) { const sq = view(fl).getUint32(c * SEC + 4, true); if (d.cur < 0 || ((sq - best) | 0) > 0) { best = sq; d.cur = c } }
  }
  d.dirWrite = (c, dir) => {                      // a directory into copy c: its sums made, the sector erased first
    const v = view(dir), len = v.getUint32(8, true)
    v.setUint32(12, P.crc32(dir, P.HEAD, P.HEAD + len), true)
    v.setUint32(28, P.crc32(dir, 0, 28), true)
    fl.fill(0xff, c * SEC, (c + 1) * SEC)
    fl.set(dir.subarray(0, P.HEAD + len), c * SEC)
  }
  const say = (cmd, body) => { const f = Uint8Array.from([0xf0, 0x7d, 0x50, 0x56, cmd, ...body, 0xf7]); d.longest = Math.max(d.longest, f.length); d.out.push(f) }
  d.sysex = (f) => {                              // f: F0 .. F7
    const p = f.subarray(1, f.length - 1), n = p.length
    if (n < 4 || p[0] !== 0x7d || p[1] !== 0x50 || p[2] !== 0x56) return
    switch (p[3]) {
      case 1: {
        const h = d.cur < 0 ? null : view(fl.subarray(d.cur * SEC, d.cur * SEC + P.USE))
        const used = h ? h.getUint16(18, true) : 0, nb = h ? h.getUint16(P.HEAD + 4, true) : 0, name = []
        if (h) for (let o = d.cur * SEC + P.HEAD + 16 + 256 * nb; fl[o]; o++) name.push(fl[o])
        say(0x11, [2, d.writing, P.PIECES & 127, P.PIECES >> 7, used & 127, used >> 7, nb, h ? fl[d.cur * SEC + 20] : 0, ...name])
        break
      }
      case 2: {
        if (n !== 14) { say(0x12, [4]); break }
        const total = g32(p, 4)
        if (total <= P.USE || total > P.USE + P.PIECES * P.PIECE || (total - P.USE) % P.PIECE) { say(0x12, [2]); break }
        if (d.take) { say(0x12, [7]); break }
        fl.fill(0xff, 0, 2 * SEC)
        d.cur = -1; d.total = total; d.crc = g32(p, 9); d.erased = 0; d.writing = 1; d.dir.fill(0)
        say(0x12, [0])
        break
      }
      case 3: {
        if (n < 11) { say(0x13, [4]); break }
        const off = g32(p, 4), cnt = p[9] | (p[10] << 7), bytes = P.unpack7(p.subarray(11))
        let st = 0
        if (d.onData) d.onData(d.datas)
        d.datas++
        if (!d.writing) st = 1
        else if (!cnt || cnt > P.PIECE || bytes.length !== cnt) st = 4
        else if (off > d.total || cnt > d.total - off) st = 2
        else for (let o = off, i = 0; i < cnt;) {
          if (o < P.USE) { const k = Math.min(P.USE - o, cnt - i); d.dir.set(bytes.subarray(i, i + k), o); o += k; i += k } else {
            const q = Math.floor((o - P.USE) / P.PIECE), inn = (o - P.USE) % P.PIECE, k = Math.min(P.PIECE - inn, cnt - i), at = d.pieceOff(q) + inn, sct = Math.floor(q / PER)
            if (!(d.erased & (1 << sct))) { fl.fill(0xff, at & ~0xfff, (at & ~0xfff) + SEC); d.erased |= 1 << sct }
            for (let j = 0; j < k; j++) fl[at + j] &= bytes[i + j]
            o += k; i += k
          }
        }
        say(0x13, [...P.u32(off), st])
        break
      }
      case 4: {
        if (!d.writing) { say(0x14, [1]); break }
        if (d.writing === 2) {                      // the scenes: checked where they came in, and only then the scenes
          d.writing = 0
          const s = d.dir.subarray(0, d.total), count = d.total >= 8 ? view(s).getUint32(0, true) - 0x504b5700 : -1
          const st = d.run ? 8 : P.crc32(s) !== d.crc ? 5 : ![COUNT, 70, 68].includes(count) || d.total !== 8 + 32 * count ? 6 : d.failSave ? 3 : 0
          if (!st) {
            d.took = count                          // (an older version's: grown by the FM-1; the simulator holds it to that)
            if (count === COUNT) {
              const touch = view(d.scenes).getInt16(8 + 2 * TOUCH, true)
              d.scenes = Uint8Array.from(s)
              for (let i = 0; i < 16; i++) view(d.scenes).setInt16(8 + 2 * (COUNT * i + TOUCH), touch, true)   // TOUCH is the panel's
            }
          }
          say(0x14, [st])
          break
        }
        d.writing = 0
        const np = (d.total - P.USE) / P.PIECE, all = new Uint8Array(d.total), v = view(d.dir)
        all.set(d.dir)
        for (let q = 0; q < np; q++) all.set(fl.subarray(d.pieceOff(q), d.pieceOff(q) + P.PIECE), P.USE + q * P.PIECE)
        if (P.crc32(all) !== d.crc) { say(0x14, [5]); break }
        if (v.getUint32(0, true) !== 0x31555650 || v.getUint16(16, true) !== 0 || v.getUint16(18, true) > np) { say(0x14, [6]); break }
        v.setUint32(4, 1, true)
        d.dir[20] = 0
        d.dirWrite(0, d.dir)
        d.attach()
        say(0x14, [0])
        break
      }
      case 5: fl.fill(0xff, 0, 2 * SEC); d.cur = -1; d.writing = 0; say(0x15, [0]); break
      case 6: {                                   // READ what off n -> 16 what off status [n bytes], as pv_yours.h has it
        if (n !== 12) { say(0x16, [4]); break }
        if (d.onRead) d.onRead(d.reads)
        d.reads++
        let off = g32(p, 5), src = d.scenes, room = d.scenes.length, st = 0
        const cnt = p[10] | (p[11] << 7)
        if (!p[4]) {
          const q = off < P.USE ? 0 : Math.floor((off - P.USE) / P.PIECE)
          if (d.take) { st = 7; d.take-- }
          else if (d.cur < 0) st = 9
          else if (off < P.USE) { src = fl.subarray(d.cur * SEC); room = P.USE }
          else if (q < P.PIECES) { src = fl.subarray(d.pieceOff(q)); off -= P.USE + q * P.PIECE; room = P.PIECE }
          else room = 0
        }
        if (!st && (p[4] > 1 || !cnt || cnt > 256 || off > room || cnt > room - off)) st = 2
        if (!st && d.full) { st = 7; d.full-- }   // (the last answer is not out yet)
        say(0x16, st ? [...p.subarray(4, 10), st] : [...p.subarray(4, 10), 0, p[10], p[11], ...P.pack7(src.subarray(off, off + cnt))])
        break
      }
      case 7: {                                   // SCENES total crc -> 17 status: the scenes coming (DATA, END)
        const total = n === 14 ? g32(p, 4) : 0
        const st = n !== 14 ? 4 : total < 8 || total > d.scenes.length ? 2 : d.run ? 8 : d.take ? 7 : 0
        if (st === 7) d.take--
        if (!st) { d.total = total; d.crc = g32(p, 9); d.writing = 2 }
        say(0x17, [st])
        break
      }
    }
  }
  return d
}
// the page's io on the model: sent is everything the page sent, lose(n) says whether the FM-1's n-th answer is lost
function wire(d, lose = () => false) {
  const w = { fast: true, sent: [], got: [], n: 0 }
  w.send = (f) => { w.sent.push(Uint8Array.from(f)); d.sysex(Uint8Array.from(f)) }
  w.next = async () => {
    for (;;) {
      const f = d.out.shift()
      if (!f) return null
      if (lose(++w.n)) continue
      w.got.push(f)
      return f
    }
  }
  return w
}
// a .pvu image as RESAMPLE leaves a kit: the ring from place `first`, a later directory in copy c
function ringed(d, im, c, first, seq, from, tapes) {
  const dirb = Uint8Array.from(im.subarray(0, P.USE)), v = view(dirb), nb = v.getUint16(P.HEAD + 4, true), np = (im.length - P.USE) / P.PIECE
  for (let i = 0; i < nb; i++) {
    const at = P.HEAD + 16 + 256 * i + 12
    v.setUint32(at, ((v.getUint32(at, true) / P.PIECE + first) % P.PIECES) * P.PIECE, true)
  }
  v.setUint32(4, seq, true); v.setUint16(16, first, true); dirb[20] = from; dirb[21] = tapes
  for (let i = 0; i < np; i++) d.fl.set(im.subarray(P.USE + i * P.PIECE, P.USE + (i + 1) * P.PIECE), d.pieceOff((first + i) % P.PIECES))
  d.dirWrite(c, dirb)
  d.attach()
}
const hex = (x) => Buffer.from(x).toString('hex')
{
  const d = fm1(), w = wire(d), c = P.client(w)
  let said = ''
  try { await c.readKit() } catch (e) { said = e.message }
  const h0 = await c.hello()
  ok(h0.version === 2 && /empty/.test(said), `an FM-1 with no kit 10 says so when it is read (${said}); HELLO's protocol is ${h0.version}`)
  await c.write(img)
  w.sent.length = 0; w.got.length = 0
  let steps = 0
  const r = await c.readKit(() => steps++)
  ok(alike(r.image, img), `a kit written is read back byte for byte (${r.image.length} bytes in ${r.frames} READs, ${steps} steps of the bar)`)
  ok(d.longest <= 308, `the FM-1's longest answer is ${d.longest} bytes (its USB queue holds 384)`)
  const pyf = py2(`fr = pvu.read_frames(open(${JSON.stringify(f)}, 'rb').read())\nprint("\\n".join(a.hex() + " " + b.hex() for a, b in fr))`).split('\n').map((l) => l.split(' '))
  ok(pyf.length === w.sent.length && pyf.every((l, i) => l[0] === hex(w.sent[i])), `${w.sent.length} READ frames, the page's and pvu.py's the same`)
  ok(pyf.length === w.got.length && pyf.every((l, i) => l[1] === hex(w.got[i])), 'and the answers are the ones pvu.py holds the FM-1 to in the simulator')
}
{
  // a kit RESAMPLE made: the ring from place 133, round its end, the newest directory in the second copy
  const d = fm1(), np = (img.length - P.USE) / P.PIECE
  ringed(d, img, 0, 0, 6, 1, 1)
  ringed(d, img, 1, 133, 7, 1, 2)
  const r = await P.client(wire(d)).readKit()
  const want = Uint8Array.from(img)
  want[20] = 1; want[21] = 2
  view(want).setUint32(28, P.crc32(want, 0, 28), true)
  ok(133 + np > P.PIECES && alike(r.image, want) && r.from === 1 && r.tapes === 2, `a kit of ${np} pieces from place 133, round the ring's end, reads back as the image from place 0 (made by RESAMPLE, ${r.tapes} takes)`)
  const g = join(dir, 'ring.pvu')
  writeFileSync(g, r.image)
  let said = ''
  try { said = execFileSync(PY, [join(here, 'pvu.py'), 'check', g], { encoding: 'utf8' }) } catch (e) { said = (e.stdout || '') + 'FAILED' }
  ok(!/PROBLEM|FAILED/.test(said), 'pvu.py check passes what was read back')
  let sound = true
  for (let i = 0; i < 3; i++) { const x = P.sectionAudio(r.image, i), y = P.sectionAudio(img, i); sound = sound && x.rate === y.rate && alike(x.x, y.x) && alike(x.x, sections[i].decoded) }
  ok(sound, 'and its three sections play as the kit that was made (what "Save each section as WAV" writes)')
  const hw = P.wav(Float32Array.from([0, 0.5, -1, 1]), 11025), hv = view(hw)
  ok(hw.length === 52 && hv.getUint32(24, true) === 11025 && hv.getInt16(46, true) === 16384 && hv.getInt16(48, true) === -32768 && hv.getInt16(50, true) === 32767, 'a WAV: 16 bits, one channel, the kit\'s rate')
  // the directory and the pieces as READ gave them, through pvu.py's unring: the same image
  const dirb = d.fl.subarray(SEC, SEC + P.USE), pcs = new Uint8Array(np * P.PIECE)
  for (let i = 0; i < np; i++) pcs.set(d.fl.subarray(d.pieceOff((133 + i) % P.PIECES), d.pieceOff((133 + i) % P.PIECES) + P.PIECE), i * P.PIECE)
  writeFileSync(join(dir, 'd.bin'), dirb); writeFileSync(join(dir, 'p.bin'), pcs)
  const pyu = py2(`print(pvu.unring(open(${JSON.stringify(join(dir, 'd.bin'))}, 'rb').read(), open(${JSON.stringify(join(dir, 'p.bin'))}, 'rb').read()).hex())`)
  ok(pyu === hex(P.unring(dirb, pcs)) && pyu === hex(r.image), 'the page\'s unring and pvu.py\'s make the same image')
}
{
  // on the way: an answer lost, the FM-1 busy (a take being written; its last answer not out yet), a take in between
  const d = fm1()
  ringed(d, img, 0, 20, 3, 1, 1)
  const calm = await P.client(wire(d)).readKit()
  const lost = await P.client(wire(d, (n) => n === 9 || n === 40)).readKit()
  ok(alike(lost.image, calm.image) && lost.resent === 2 && lost.frames === calm.frames + 2, `two answers lost on the way: asked again (${lost.resent}), and the kit is whole`)
  d.take = 5; d.full = 3
  const busy = await P.client(wire(d)).readKit()
  ok(alike(busy.image, calm.image) && busy.frames === calm.frames + 8 && busy.resent === 0, `the FM-1 busy eight times (a take being written, an answer not out yet): waited for, ${busy.frames - calm.frames} more READs`)
  d.onRead = (n) => { if (n === 30) { d.onRead = null; ringed(d, img, 1, 60, 4, 1, 2) } }   // a take lands while the pieces are read
  d.reads = 0
  const moved = await P.client(wire(d)).readKit()
  ok(moved.restarts === 1 && moved.tapes === 2 && alike(moved.image.subarray(P.HEAD), calm.image.subarray(P.HEAD)), `a take that lands while kit 10 is read: read again from the start (${moved.restarts} time), and it is the newer kit`)
  d.onRead = (n) => { if (n % 20 === 19) ringed(d, img, n & 1, 5 + n, 10 + n, 1, 3) }
  let said = ''
  try { await P.client(wire(d)).readKit() } catch (e) { said = e.message }
  ok(/kept changing/.test(said), `a kit that keeps changing is given up after four tries (${said})`)
  d.onRead = null
  said = ''
  try { await P.client(wire(d, () => true)).readKit() } catch (e) { said = e.message }
  ok(/no good answer/.test(said), `an FM-1 that does not answer READ (4.4): ${said}`)
}
{
  // the sixteen scenes: read until two passes agree, kept as a .pvs file that pvu.py checks
  const d = fm1(), c = P.client(wire(d))
  let r = 5
  for (let i = 4; i < d.scenes.length; i++) d.scenes[i] = (r = (r * 1103515245 + 12345) >>> 0) >>> 24
  d.scenes[4] = 9; d.scenes[5] = d.scenes[6] = d.scenes[7] = 0
  const st = await c.readScenes()
  ok(alike(st, d.scenes) && d.reads === 22, `the scenes read whole: ${st.length} bytes (${COUNT} numbers a scene), two passes of ${d.reads / 2} READs that agree`)
  d.reads = 0
  d.onRead = (n) => { if (n === 5) d.scenes[100] ^= 0x55 }   // a SAVE in the first pass, behind where it reads
  const st2 = await c.readScenes()
  ok(alike(st2, d.scenes) && d.reads === 33, `a SAVE while they are read: the two passes differ, a third is read (${d.reads} READs), and they are the saved ones`)
  d.onRead = null
  const file = P.scenesFile(st2, 1766450000), g = join(dir, 's.pvs')
  writeFileSync(g, file)
  writeFileSync(join(dir, 's.bin'), st2)
  ok(py2(`print(pvu.scenes_file(open(${JSON.stringify(join(dir, 's.bin'))}, 'rb').read(), 1766450000).hex())`) === hex(file), `the scenes file (.pvs, ${file.length} bytes): the page's and pvu.py's the same`)
  let said = ''
  try { said = execFileSync(PY, [join(here, 'pvu.py'), 'check', g], { encoding: 'utf8' }) } catch (e) { said = (e.stdout || '') + 'FAILED' }
  ok(!/PROBLEM|FAILED/.test(said), 'pvu.py check passes it: ' + said.trim().split('\n').pop().trim())
  const o = P.scenesOpen(file)
  ok(alike(o.store, st2) && o.count === COUNT && o.cur === 9 && o.unix === 1766450000, `and it opens again: ${o.count} numbers a scene, scene ${o.cur + 1} the one in use`)
  const refused = []
  for (const [what, at] of [['a byte of the scenes changed', 200], ['a byte of the head changed', 9], ['cut short', -1]]) {
    const bad = at < 0 ? file.subarray(0, file.length - 40) : Uint8Array.from(file)
    if (at >= 0) bad[at] ^= 1
    try { P.scenesOpen(bad); refused.push(what + ': opened') } catch (e) { refused.push(`${what}: ${e.message}`) }
  }
  ok(refused.every((x) => /damaged|not a PIKOVIBE/.test(x)), `a scenes file that is not whole is refused (${refused.join('; ')})`)
  let other = ''
  view(d.scenes).setUint32(0, 0x12345678, true)
  try { await c.readScenes() } catch (e) { other = e.message }
  ok(/not PIKOVIBE scenes/.test(other), `scenes without PIKOVIBE's mark are not kept (${other})`)
}
{
  // the sixteen scenes put back: the page's frames are pvu.py's, the FM-1 holds what was sent (TOUCH apart), and
  // every refusal is said in words while the scenes stay as they were
  const made = (cur, seed) => {                   // scenes with numbers of their own (TOUCH 3 in all sixteen)
    const s = new Uint8Array(8 + 32 * COUNT), v = view(s)
    v.setUint32(0, 0x504b5700 + COUNT, true)
    s[4] = cur
    for (let i = 0; i < 16 * COUNT; i++) v.setInt16(8 + 2 * i, i % COUNT === TOUCH ? 3 : (i * seed) % 97, true)
    return s
  }
  const d = fm1(), w = wire(d), c = P.client(w)
  for (let i = 0; i < 16; i++) view(d.scenes).setInt16(8 + 2 * (COUNT * i + TOUCH), 2, true)
  const s1 = made(5, 7), want = Uint8Array.from(s1)
  for (let i = 0; i < 16; i++) view(want).setInt16(8 + 2 * (COUNT * i + TOUCH), 2, true)
  const head = await c.scenesHead()
  w.sent.length = 0; w.got.length = 0
  let steps = 0
  const r = await c.writeScenes(s1, () => steps++)
  ok(head.count === COUNT && head.cur === 0 && alike(d.scenes, want) && r.resent === 0 && steps === 5, `the scenes put back: ${s1.length} bytes in ${steps} DATA frames, and the FM-1 holds them, TOUCH still its own; scene ${d.scenes[4] + 1} in hand`)
  writeFileSync(join(dir, 'put.bin'), s1)
  const pyf = py2(`fr = pvu.scenes_frames(open(${JSON.stringify(join(dir, 'put.bin'))}, 'rb').read())\nprint("\\n".join(a.hex() + " " + b.hex() for a, b in fr))`).split('\n').map((l) => l.split(' '))
  ok(pyf.length === w.sent.length && pyf.every((l, i) => l[0] === hex(w.sent[i]) && l[1] === hex(w.got[i])), `${w.sent.length} frames (SCENES, DATA, END), the page's and pvu.py's the same, and the answers the ones the simulator holds the FM-1 to`)
  ok(alike(await c.readScenes(), want), 'read back, they are the ones put back')
  const s2 = made(11, 13)
  const lost = await P.client(wire(d, (n) => n === 3 || n === 5)).writeScenes(s2)
  ok(lost.resent === 2 && d.scenes[4] === 11, `two answers lost on the way: sent again (${lost.resent}), and the scenes are whole`)
  d.take = 3
  await c.writeScenes(s1)
  ok(d.scenes[4] === 5 && d.take === 0, 'the FM-1 busy with a take three times: SCENES asked again, then sent')
  const was = Uint8Array.from(d.scenes), said = []
  const refuse = async (what, store, set, re) => {
    set(true)
    let m = 'taken'
    try { await P.client(wire(d)).writeScenes(store) } catch (e) { m = e.message }
    set(false)
    said.push(`${what}: ${m}`)
    return re.test(m) && alike(d.scenes, was) && d.writing === 0
  }
  const later = new Uint8Array(8 + 32 * (COUNT + 1)), marked = Uint8Array.from(s2), short = s2.subarray(0, s2.length - 2)
  view(later).setUint32(0, 0x504b5700 + COUNT + 1, true)
  view(marked).setUint32(0, 0x504b5700 + COUNT - 1, true)
  const all = [
    await refuse('while it plays', s2, (on) => { d.run = on ? 1 : 0 }, /press PLAY/),
    await refuse('PLAY pressed while they come', s2, (on) => { d.onData = on ? (n) => { if (n === 2) d.run = 1 } : null; d.datas = 0; if (!on) d.run = 0 }, /press PLAY/),
    await refuse('a later version\'s', later, () => {}, /later PIKOVIBE/),
    await refuse('another mark', marked, () => {}, /not scenes this PIKOVIBE takes/),
    await refuse('two bytes short', short, () => {}, /not scenes this PIKOVIBE takes/),
    await refuse('the store fails', s2, (on) => { d.failSave = on ? 1 : 0 }, /could not save/),
    await refuse('a take starts while they come', s2, (on) => { d.onData = on ? (n) => { if (n === 3) d.writing = 0 } : null; d.datas = 0 }, /RESAMPLE/),
    await refuse('a byte changed on the way', s2, (on) => { d.onData = on ? (n) => { if (n === 4) d.dir[77] ^= 1 } : null; d.datas = 0 }, /CRC/),
  ]
  ok(all.every(Boolean), `refused, the scenes as they were each time:\n        ${said.join('\n        ')}`)
  const old = new Uint8Array(8 + 32 * 70)
  view(old).setUint32(0, 0x504b5700 + 70, true)
  await c.writeScenes(old)
  ok(d.took === 70, 'scenes as 3.3 kept them (70 numbers a scene) are sent as they are: the FM-1 grows them')
  let none = ''
  try { await P.client(wire(d, () => true)).writeScenes(s1) } catch (e) { none = e.message }
  ok(/4\.5 or later/.test(none), `an FM-1 that does not answer SCENES (4.4): ${none}`)
}

// ---- the kit library (fm1/kits: tools/kitlib.py builds it, the kit page lists it as cards). Each file is what its
// line of the index says, the page reads it as a kit, it goes to the model FM-1 as the page sends it and comes back
// the same, and what the card's Hear plays (asFm1: the part as the FM-1's engine reads it, with the highs it
// rebuilds over the part's own cut) has those highs at the level the builder measured with the engine's sum
{
  const lib = join(here, '..', 'kits')
  let index = null
  try { index = JSON.parse(readFileSync(join(lib, 'index.json'), 'utf8')) } catch (e) {}
  if (!index) console.log('  (no fm1/kits/index.json: the kit library is not checked)')
  else {
    ok(index.format === 1 && index.pvu === 'PVU1' && index.kits.length > 0, `the kit library: ${index.kits.length} kits in its index`)
    for (const e of index.kits) {
      const b = new Uint8Array(readFileSync(join(lib, e.file)))
      const whole = b.length === e.bytes && P.crc32(b).toString(16).padStart(8, '0') === e.crc32
      let k = null, said = ''
      try { k = P.readImage(b) } catch (x) { said = x.message }
      const fits = k && k.name === e.name && Math.abs(k.bpm - e.bpm) < 0.06 && k.sections.length === e.sections.length &&
        k.sections.filter((s) => !s.fill).length === e.grooves && k.sections.filter((s) => s.fill).length === e.fills &&
        e.sections.every((s, i) => s.rate === k.sections[i].rate && s.beats === k.sections[i].beats)
      ok(whole && fits, `${e.file}: ${e.bytes} bytes with the index's sum, read by the page as ${k ? `${k.name} at ${k.bpm} BPM, ${e.grooves} grooves and ${e.fills} fill${e.fills === 1 ? '' : 's'}` : said}`)
      if (!k) continue
      let worst = 0
      const tops = e.sections.map((s, i) => {
        const r = P.asFm1(b, i, 44117.647)
        let top = 0, dry = 0
        for (let j = 0; j < r.x.length; j++) { top += r.top[j] * r.top[j]; dry += (r.x[j] - r.top[j]) ** 2 }
        const got = 10 * Math.log10(Math.max(top / dry, 1e-12))
        if (s.top !== null && s.top !== undefined) worst = Math.max(worst, Math.abs(got - s.top))
        return s.top === null || s.top === undefined ? 'none' : got.toFixed(1)
      })
      ok(worst < 1, `${e.file}: Hear's rebuilt highs against the dry part, dB: ${tops.join(', ')} (the builder's figures within ${worst.toFixed(2)} dB)`)
      const d = fm1(), c = P.client(wire(d))
      await c.write(b)
      const h = await c.hello(), r = await c.readKit()
      ok(h.sections === e.sections.length && alike(r.image, b), `${e.file}: written to the model FM-1 as the page sends it and read back byte for byte (${h.sections} sections)`)
    }
  }
}
console.log(fails ? `yours_check: ${fails} failed` : 'yours_check: the kit page makes what the FM-1 takes')
process.exit(fails ? 1 : 0)
