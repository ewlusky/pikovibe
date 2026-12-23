// SPDX-License-Identifier: MIT - Copyright (c) 2026 Evan (ewlusky).
// PIKOVIBE FM-1 as an .rfm1 (fm1/build.sh rfm1), played the way a host app (RemoteFM1 on an iPad, an iPhone or a Mac;
// remotefm1.com in a browser) plays it: there is no FM-1, only the module, its panel in its memory and the host's
// clock. A white key plays its slice where there was silence, PLAY gives the break in stereo and a moving screen, STOP
// is silence, what the knobs set is in the scene SAVE keeps, RESAMPLE keeps the tape's loop as kit 10, and a second one
// started from the kept flash image has those scenes and that kit. The file carries its credits and licence texts.
//   node fm1/test/rfm1_play.mjs FILE.rfm1
// The module is driven as RemoteFM1's docs/RFM1-FORMAT.md, section 7, says (fm1-base's own tests/rfm1_test.mjs checks
// the format itself: the manifest, the descriptor, the screen, the flash kept).
import { readFileSync } from "node:fs";

const file = process.argv[2];
if (!file) { console.error("usage: node rfm1_play.mjs FILE.rfm1"); process.exit(2); }
let fails = 0;
const ok = (c, what) => { console.log(`  ${c ? "ok  " : "FAIL"} ${what}`); if (!c) fails++; };

const mod = new WebAssembly.Module(readFileSync(file));
// what the file carries with it (fm1-base's tools/build.py packs them; a text it does not find it leaves out silently)
const sect = (n) => WebAssembly.Module.customSections(mod, n).map((b) => new TextDecoder().decode(b));
const credits = sect("rfm1.credits").join("\n"), lic = [];
for (let n = 0; sect(`rfm1.license.${n}`).length; n++) lic.push(sect(`rfm1.license.${n}`)[0].split("\n")[0]);
ok(/zeptocore/.test(credits) && /PPEAK/.test(credits) && /fm1-base/.test(credits), `the credits are in the file (${credits.length} characters)`);
ok(lic.includes("PIKOVIBE: LICENSE"), "licence text in the file: PIKOVIBE: LICENSE");
for (const want of ["PIKOVIBE: LICENSES/pikocore.txt", "fm1-base: LICENSE", "felucca-bsp: LICENSE", "Emscripten", "musl"])
    ok(lic.some((l) => l.startsWith(want)), `licence text in the file: ${want}`);
function load() {                                   // an instance of the module: an FM-1 of its own
    let m;
    const wasi = {
        fd_write: (fd, iov, n, nw) => {
            const v = new DataView(m.buffer);
            let t = 0;
            for (let i = 0; i < n; i++) t += v.getUint32(iov + 8 * i + 4, true);
            v.setUint32(nw, t, true);
            return 0;
        },
        fd_read: () => 8, fd_close: () => 8, fd_seek: () => 8,
        clock_time_get: (id, prec, out) => { new DataView(m.buffer).setBigUint64(out, 0n, true); return 0; },
        proc_exit: (c) => { throw new Error(`proc_exit ${c}`); },
    };
    const e = new WebAssembly.Instance(mod, { wasi_snapshot_preview1: wasi }).exports;
    m = e.memory;
    if (e._initialize) e._initialize();
    return e;
}
// its start (the format's section 7, step 4): from a flash image, or from a fresh flash
function boot(e, image) {
    const b = () => new Uint8Array(e.memory.buffer);
    const pn = new DataView(e.memory.buffer).getUint32(e.rfm1_get(6) + e.rfm1_layout(30), true);
    if (image) {
        const at = e.rfm1_alloc(image.length);
        if (!at) throw new Error("rfm1_alloc: no room for the flash image (fm1.toml rfm1_memory_mib)");
        b().set(image, at);
        e.rfm1_flash_stage(at, image.length);
        e.rfm1_free(at);
    } else {
        e.rfm1_flash_stage(0, 0);
    }
    const str = e.rfm1_alloc(32);
    b().set(new TextEncoder().encode("fm1core:staged\0"), str);
    e.rfm1_options(str, 0, 0, 1);
    e.rfm1_boot_options(-1, 0, -1);
    b()[pn + e.rfm1_layout(16)] = 2;
    e.rfm1_init(0);
    return pn;
}
const x = load(), mem = x.memory;

const u8 = () => new Uint8Array(mem.buffer);
const dv = () => new DataView(mem.buffer);
const L = (i) => x.rfm1_layout(i);
const panel = boot(x, null);
dv().setInt32(panel + L(6), 1023, true);            // MASTER full

// the clock: a tick every millisecond, a frame every 15, the audio in blocks of 128 as they fall due
const SR = 44100, clock = { now: 0, due: 0 }, block = x.rfm1_alloc(128 * 4);
function run(ms, keep) {                            // (kept: left + right, with their difference as .side)
    const out = [], side = [];
    for (let i = 0; i < ms; i++, clock.now++) {
        x.rfm1_tick(clock.now);
        if (clock.now % 15 === 0) x.rfm1_frame(); else x.rfm1_idle();
        while (clock.due <= clock.now) {
            x.rfm1_audio(block, 128);
            if (keep) {
                const b = new Int16Array(mem.buffer, block, 256);
                for (let k = 0; k < 128; k++) { out.push((b[2 * k] + b[2 * k + 1]) / 65536); side.push((b[2 * k] - b[2 * k + 1]) / 65536); }
            }
            clock.due += 128 * 1000 / SR;
        }
    }
    return Object.assign(Float64Array.from(out), { side: Float64Array.from(side) });
}
const rms = (a) => Math.sqrt(a.reduce((s, v) => s + v * v, 0) / Math.max(1, a.length));
const peak = (a) => a.reduce((m, v) => Math.max(m, Math.abs(v)), 0);
const db = (v) => (20 * Math.log10(Math.max(v, 1e-9))).toFixed(1);
// the panel: the labels in fm1-base's order (FX SEL ENV LFO EDIT GLO HOME SAVE ARP SEQ PLAY REC OCT- OCT+), the knobs'
// roles (SELECT ALGORITHM PRESETS K1 K2 K3 K4)
const B = { GLO: 5, HOME: 6, SAVE: 7, PLAY: 10, REC: 11 }, E = { SELECT: 0, ALGO: 1 };
const btnId = () => u8().subarray(panel + L(13), panel + L(13) + 14);
const hold = (b, ms) => { dv().setUint32(panel + L(2), 1 << btnId()[b], true); run(ms); dv().setUint32(panel + L(2), 0, true); run(60); };
const tap = (b) => hold(b, 60);                     // (a finger's tap: down for 60 ms)
const turn = (e, n) => { dv().setInt32(panel + L(5) + 4 * u8()[panel + L(14) + e], n, true); run(60); };   // (+: clockwise)
const lcd = () => new Uint16Array(mem.buffer, panel + L(11), 240 * 240);
const writes = () => dv().getUint32(panel + L(12), true);
const leds = () => [...u8().subarray(panel + L(9), panel + L(9) + 44)].filter((v) => v).length + (u8()[panel + L(10)] ? 1 : 0);

run(2000);
ok(x.rfm1_halted() === 0, "booted and running");   // (always 0 in fm1-base's glue: a crash is a trap, which ends this script)
const lit0 = lcd().filter((v) => v !== 0).length;
ok(lit0 > 500, `the screen has a picture (${lit0} lit pixels)`);
const quiet = run(500, true);
ok(rms(quiet) < 1e-4 && u8()[panel + L(10)] === 0, `stopped, it is silent (${db(rms(quiet))} dBFS), PLAY's green light off`);

// a white key held (C4) while it stands: its slice, where there was silence (held, it comes again every eighth note)
u8()[panel + L(7) + 7] = 100;
dv().setUint32(panel + L(1), 1 << 7, true);
const key = run(600, true);
dv().setUint32(panel + L(1), 0, true);
u8()[panel + L(7) + 7] = 0;
run(1500);
ok(rms(key) > 0.005, `a white key held: its slice sounds (${db(rms(key))} dBFS)`);

// PLAY: the break, the screen moving, PLAY's light
const w0 = writes(), shot0 = lcd().slice();
tap(B.PLAY);
run(400);
const play = run(3000, true);
ok(rms(play) > 0.01, `PLAY: the break sounds (${db(rms(play))} dBFS)`);
ok(peak(play) < 0.999, `and does not clip (peak ${db(peak(play))} dBFS)`);   // (the engine tops at 0.96; 0.9999 is the hard clamp behind it)
ok(rms(play.side) > 1e-4, `in stereo, as headphones get it: there is no FM-1 speaker to voice it for (left - right ${db(rms(play.side))} dBFS)`);
const moved = lcd().reduce((n, v, i) => n + (v !== shot0[i] ? 1 : 0), 0);
ok(writes() > w0 + 20 && moved > 50, `the screen moves with it (${writes() - w0} writes, ${moved} pixels changed)`);
ok(u8()[panel + L(10)] > 0 && leds() > 0, `PLAY's green light is on (${leds()} lights lit)`);

// ALGORITHM a click: the next kit, from the next eighth note (that it is kit 2 is read from the saved scene, below)
turn(E.ALGO, 1);
run(600);
const kit2 = run(1500, true);
ok(rms(kit2) > 0.01, `ALGORITHM a click: it plays on (${db(rms(kit2))} dBFS)`);

// STOP is silence, once the echoes and the room have rung out
tap(B.PLAY);
const tail = run(1000, true);
run(5000);
const after = run(500, true);
ok(rms(after) < 1e-3 && rms(after) < rms(kit2) / 100 && u8()[panel + L(10)] === 0, `STOP: silence (${db(rms(tail))} dBFS in its first second, ${db(rms(after))} dBFS six seconds on)`);

// SAVE held: the scene is in the flash image the host keeps (the tempo changed first, so there is something to keep)
const image = () => { x.rfm1_flash_sync(); return new Uint8Array(mem.buffer, x.rfm1_flash(), 0x100000).slice(); };
const storeLen = (m) => (new DataView(m.buffer).getUint32(0, true) === 0x31424D46 ? 16 + new DataView(m.buffer).getUint32(8, true) : 0);
const img0 = image(), wr0 = x.rfm1_flash_dirty();
turn(E.SELECT, 3);
hold(B.SAVE, 900);
run(2500);
const img1 = image();
const changed = img1.reduce((n, v, i) => n + (v !== img0[i] ? 1 : 0), 0);
ok(storeLen(img1) > 0 && changed > 0, `SAVE held: the scenes are in the flash image (${storeLen(img1)} bytes of saved objects, ${storeLen(img0)} before; ${changed} bytes changed, ${x.rfm1_flash_dirty() - wr0} writes)`);
// (the scene in hand as saved: object 0's bytes start at 20, app.c's pk_store_t: its mark, the scene in hand, then the
// scenes' numbers from 28, TEMPO first and KIT second, pv_map.h)
const scn = new DataView(img1.buffer, 28);
ok(storeLen(img1) > 32 && scn.getInt16(0, true) > 165 && scn.getInt16(2, true) === 1, `the saved scene has what the knobs set: TEMPO ${scn.getInt16(0, true)}, KIT ${scn.getInt16(2, true) + 1}`);
// a second FM-1 started from a flash image (no audio is asked of it): its clock, its buttons and knobs, its image
function second(img) {
    const e = load(), pn = boot(e, img);
    const v = () => new DataView(e.memory.buffer), b = () => new Uint8Array(e.memory.buffer);
    let t = 0;
    const go = (ms) => { for (const to = t + ms; t < to; t++) { e.rfm1_tick(t); if (t % 15 === 0) e.rfm1_frame(); else e.rfm1_idle(); } };
    go(1500);
    return {
        e, go,
        hold(btn, ms) { v().setUint32(pn + L(2), 1 << b()[pn + L(13) + btn], true); go(ms); v().setUint32(pn + L(2), 0, true); go(100); },
        turn(enc, n) { v().setInt32(pn + L(5) + 4 * b()[pn + L(14) + enc], n, true); go(60); },
        image() { e.rfm1_flash_sync(); return new Uint8Array(e.memory.buffer, e.rfm1_flash(), 0x100000).slice(); },
    };
}
// ... and one started from that image comes up with it: SAVE held on that one writes the same scenes again
const y = second(img1);
y.hold(B.SAVE, 900);
const img2 = y.image();
ok(y.e.rfm1_halted() === 0 && y.e.rfm1_flash_dirty() >= 1 && img1.subarray(0, storeLen(img1)).every((v, i) => v === img2[i]), "a second one started from that image runs, and saves the same scenes again");

// RESAMPLE: REC grabs the last bars as the tape's loop, and GLO held keeps that loop for good as kit 10's first groove
// (pv_user.h: the directory, "PVU1", in one of the two sectors from 0xE5000, its pieces in the ring from 0xE7000)
tap(B.PLAY);
run(4000);
tap(B.REC);
run(300);
hold(B.GLO, 800);
run(3000);
const img3 = image(), v3 = new DataView(img3.buffer);
const dir = [0xE5000, 0xE6000].find((at) => v3.getUint32(at, true) === 0x31555650);
const ring = img3.subarray(0xE7000, 0xFC000).reduce((n, v) => n + (v !== 0xFF ? 1 : 0), 0);
ok(dir !== undefined && img3[dir + 20] === 1 && img3[dir + 21] === 1 && v3.getUint16(dir + 18, true) > 0 && ring > 4096,
    `RESAMPLE: the tape's loop is kit 10's first groove in the flash image (${dir === undefined ? "no directory" : `take ${img3[dir + 21]}, ${v3.getUint16(dir + 18, true)} pieces`}, ${ring} bytes of sound)`);
hold(B.REC, 900);                                   // (REC held: the loop is wiped)
tap(B.PLAY);
run(6000);
// ... and one started from that image has kit 10: ALGORITHM turned all the way reaches it (nine kits without it)
const z = second(img3);
z.turn(E.ALGO, 20);
z.hold(B.SAVE, 900);
const kit = new DataView(z.image().buffer).getInt16(30, true) + 1;
ok(z.e.rfm1_halted() === 0 && kit === 10, `a second one started from that image has kit 10 (ALGORITHM turned all the way: KIT ${kit} in its saved scene)`);
const end = run(400, true);
ok(x.rfm1_halted() === 0 && rms(end) < 1e-3, `still running, still silent (${db(rms(end))} dBFS)`);
console.log(fails ? `rfm1_play: ${fails} FAILED` : "rfm1_play: all ok");
process.exit(fails ? 1 : 0);
