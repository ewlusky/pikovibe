// SPDX-License-Identifier: MIT - Copyright (c) 2026 Evan (ewlusky).
// The kit page (tools/yours.html) from a command line: its own core (between "---- core" and "---- end core"), the same
// frames, the same answers awaited, over a Web MIDI-style requestMIDIAccess that you name (in a browser the page has
// its own; on a PC, a module that gives one over the system's MIDI ports, e.g. RtMidi's).
//
//   node yours_send.mjs --webmidi MODULE.js [--port NAME] hello            what kit 10 holds now
//   node yours_send.mjs --webmidi MODULE.js [--port NAME] write KIT.pvu    the kit to kit 10 (STOP the FM-1 first)
//   node yours_send.mjs --webmidi MODULE.js [--port NAME] write --test     a made-up kit (two grooves and a fill)
//   node yours_send.mjs --webmidi MODULE.js [--port NAME] erase            kit 10 empty again
//   node yours_send.mjs --webmidi MODULE.js [--port NAME] read OUT.pvu     kit 10 as a kit file (4.5 on; it may play)
//   node yours_send.mjs --webmidi MODULE.js [--port NAME] scenes-read OUT.pvs   the sixteen scenes as a file (4.5 on)
//   node yours_send.mjs --webmidi MODULE.js [--port NAME] scenes-write IN.pvs   that file's scenes put back: all
//                                                                               sixteen replaced (STOP first)
//   node yours_send.mjs pack-test OUT.pvu                                   that made-up kit, as a file
// The port: the first whose name has "FM-1" or "PIKOVIBE" in it, unless --port names one. Exit status 1 on a refusal.
import { readFileSync, writeFileSync } from 'node:fs'
import { join, dirname, resolve } from 'node:path'
import { fileURLToPath, pathToFileURL } from 'node:url'

const here = dirname(fileURLToPath(import.meta.url))
const page = readFileSync(join(here, 'yours.html'), 'utf8')
const a = page.indexOf('// ---- core'), b = page.indexOf('// ---- end core')
if (a < 0 || b < 0) throw new Error('yours.html: no core markers')
const P = new Function(page.slice(a, b) + '\nreturn pvYours()')()

const args = process.argv.slice(2)
const opt = (k) => { const i = args.indexOf(k); if (i < 0) return null; const v = args[i + 1]; args.splice(i, 2); return v }
const webmidi = opt('--webmidi'), portName = opt('--port')
const [cmd, arg] = args

function testKit() {                    // two grooves at 96 BPM and a one-bar fill, kick / snare / hats, 11,025 Hz
  const rate = 11025
  function loop(bpm, beats, seed) {
    const n = Math.round(rate * 60 / bpm * beats), x = new Float32Array(n), eighth = n / (beats * 2)
    let r = seed, last = 0
    const rnd = () => ((r = (r * 1103515245 + 12345) >>> 0) / 4294967296) * 2 - 1
    for (let s = 0; s < beats * 2; s++) {
      const at = Math.round(s * eighth), kind = s % 4 === 0 ? 'k' : s % 4 === 2 ? 's' : 'h'
      for (let i = 0; i < eighth * 0.8 && at + i < n; i++) {
        const t = i / rate
        let v = 0
        if (kind === 'k') v = 0.9 * Math.sin(2 * Math.PI * (55 + 90 * Math.exp(-t * 40)) * t) * Math.exp(-t * 9)
        else if (kind === 's') v = (0.5 * rnd() + 0.3 * Math.sin(2 * Math.PI * 190 * t)) * Math.exp(-t * 18)
        else { const w = rnd(); v = 0.3 * (w - last) * Math.exp(-t * 30); last = w }
        x[at + i] += v
      }
    }
    return x
  }
  return P.build([
    { name: 'test a', x: loop(96, 8, 1), rate, beats: 8, bpm: 96, fill: false },
    { name: 'test b', x: loop(96, 8, 7), rate, beats: 8, bpm: 96, fill: false },
    { name: 'test fill', x: loop(96, 4, 3), rate, beats: 4, bpm: 96, fill: true },
  ], 'test kit')
}

function show(h) {
  if (!h) return 'no answer: is PIKOVIBE 4.4 or later running on it?'
  return h.sections ? `kit 10: ${h.name || '(no name)'}, ${h.sections} sections, ${h.used} of ${h.pieces} pieces, ` +
    `${h.from ? 'made on the FM-1 (RESAMPLE)' : 'from a computer'}${h.writing ? ', a write under way' : ''}`
    : `kit 10 is empty (${h.pieces} pieces free)`
}

if (cmd === 'pack-test') {
  const img = testKit()
  writeFileSync(arg, img)
  const k = P.readImage(img)
  console.log(`${arg}: ${img.length} bytes, ${k.name}, ${k.sections.map((s) => s.name).join(', ')}`)
  process.exit(0)
}
if (!webmidi || !['hello', 'write', 'erase', 'read', 'scenes-read', 'scenes-write'].includes(cmd) || (/read|scenes/.test(cmd) && !arg)) {
  console.error('usage: node yours_send.mjs --webmidi MODULE.js [--port NAME] hello | write KIT.pvu | write --test | erase |\n' +
    '                                                                   read OUT.pvu | scenes-read OUT.pvs | scenes-write IN.pvs\n' +
    '       node yours_send.mjs pack-test OUT.pvu')
  process.exit(2)
}
const { requestMIDIAccess } = await import(pathToFileURL(resolve(webmidi)).href)
const access = await requestMIDIAccess({ sysex: true })
const pick = (m) => [...m.values()].find((p) => (portName ? p.name === portName : /fm-?1|pikovibe/i.test(p.name)))
const out = pick(access.outputs), inp = pick(access.inputs)
if (!out || !inp) {
  console.error(`no port ${portName ? `named ${portName}` : 'with FM-1 or PIKOVIBE in its name'}; there are: ` +
    [...access.outputs.values()].map((p) => p.name).join(', '))
  process.exit(1)
}
const queue = [], waiters = []
await inp.open()
await out.open()
inp.onmidimessage = (e) => {
  if (e.data[0] !== 0xf0) return
  if (waiters.length) waiters.shift()(e.data)
  else queue.push(e.data)
}
const io = {
  send: (bytes) => out.send(bytes),
  next: (ms) => new Promise((done) => {
    if (queue.length) return done(queue.shift())
    const w = (d) => { clearTimeout(t); done(d) }
    const t = setTimeout(() => { const i = waiters.indexOf(w); if (i >= 0) waiters.splice(i, 1); done(null) }, ms)
    waiters.push(w)
  }),
}
let status = 0
try {
  console.log(`${out.name}: ${show(await P.client(io).hello())}`)
  if (cmd === 'erase') {
    await P.client(io).erase()
    console.log('erased')
  } else if (cmd === 'write') {
    const img = arg === '--test' ? testKit() : new Uint8Array(readFileSync(arg))
    const k = P.readImage(img)
    console.log(`writing ${k.name}: ${k.sections.map((s) => s.name).join(', ')}, ${img.length} bytes`)
    const t0 = Date.now()
    let shown = 0
    const r = await P.client(io, (s) => console.log('  ' + s)).write(img, (n, total) => {
      if (n === total || n - shown >= 16384) { shown = n; console.log(`  ${n} of ${total}`) }
    })
    console.log(`kept, ${((Date.now() - t0) / 1000).toFixed(1)} s, ${r.resent} frames sent again`)
  } else if (cmd === 'read') {
    const t0 = Date.now()
    let shown = 0
    const r = await P.client(io, (s) => console.log('  ' + s)).readKit((n, total) => {
      if (n === total || n - shown >= 16384) { shown = n; console.log(`  ${n} of ${total}`) }
    })
    const k = P.readImage(r.image)
    writeFileSync(arg, r.image)
    console.log(`${arg}: ${r.image.length} bytes, ${k.name}: ${k.sections.map((s) => s.name).join(', ')}; ${r.from ? `made on the FM-1 (${r.tapes} takes)` : 'from a computer'}; ` +
      `${((Date.now() - t0) / 1000).toFixed(1)} s, ${r.frames} READs, ${r.resent} asked again, ${r.restarts} starts over`)
  } else if (cmd === 'scenes-read') {
    const st = await P.client(io).readScenes()
    writeFileSync(arg, P.scenesFile(st, Math.floor(Date.now() / 1000)))
    console.log(`${arg}: the sixteen scenes, ${st[0]} numbers each, scene ${st[4] + 1} the one in use`)
  } else if (cmd === 'scenes-write') {
    const f = P.scenesOpen(new Uint8Array(readFileSync(arg))), c = P.client(io, (s) => console.log('  ' + s))
    const mine = await c.scenesHead()
    console.log(`putting back ${arg}: sixteen scenes of ${f.count} numbers each (the FM-1 keeps ${mine.count}), scene ${f.cur + 1} in hand`)
    if (f.count > mine.count) throw new Error('these scenes are from a later PIKOVIBE than the FM-1 runs')
    const t0 = Date.now(), r = await c.writeScenes(f.store)
    const now = await c.scenesHead()
    console.log(`put back, ${((Date.now() - t0) / 1000).toFixed(1)} s, ${r.resent} frames sent again; the FM-1 is at scene ${now.cur + 1}`)
  }
  if (cmd === 'write' || cmd === 'erase') console.log(`${out.name}: ${show(await P.client(io).hello())}`)
} catch (e) {
  console.error('refused: ' + e.message)
  status = 1
}
inp.onmidimessage = null
await inp.close()
await out.close()
process.exit(status)
