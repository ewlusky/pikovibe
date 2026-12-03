# PIKOVIBE, FM-1 edition

PIKOVIBE as a firmware of its own for the M-VAVE FM-1: the break mangler runs inside the FM-1. No computer and no
VIBE FM are needed to play it. It is a separate build from the PIKOVIBE Vibe in this repository (`pikovibe/`, MIT):
the same idea and the same engine, written again in whole numbers for the FM-1's chip.

**Status: 0.9, not yet tried on a real FM-1.** It is tested on a computer (Dinghy's host harness runs the firmware
unchanged, scripts press the keys), its package is built on GitHub, and the package boots and plays in the
[FM-1 emulator](https://github.com/joakimeriksson/fm1-emu). Installing any firmware on an FM-1 is at your own risk;
the way back is under "Getting back".

What it is: four breaks made of sines and noise (no samples), cut into 16 slices on the white keys; the Pikocore's
chaos knobs (jump, retrigger, reverse, gate, tunnel, the wave folder, the 46-step filter, the time stretch); eleven
time effects on the black keys and five tone effects behind FX; a tape that always listens to what the FM-1 plays and
keeps the last bars as a loop when you press REC, layer on layer; eight scenes; a 64-step slice sequencer; MIDI clock
sync, USB audio and the updater from Dinghy.

## The panel

| | |
| --- | --- |
| White keys | The 16 slices of the break. Running: a tap plays its slice on the next eighth note, a held key on every one, two keys retrigger (the second key says how fast). Stopped: the slice plays at once. |
| Black keys | The time effects, on while held: LOOP 1/4, 1/8, 1/16, 1/32, TRIPLET, STUTTER, REVERSE, SCRATCH, TAPE STOP, HALF, DOUBLE (left to right). |
| OCT- / OCT+ | The low-pass and the high-pass sweep, on while held. |
| FX + white keys 1 to 5 | GATE, LOW-PASS, HI-PASS, CRUSH, ECHO. With FX held, a short press on any effect key latches it (press it again to let it go), a long press keeps it on while held. FX tapped again on its page: all latches off. |
| PLAY | Start and stop. A MIDI clock coming in leads (SYNC AUTO). |
| REC | The tape keeps what was just played (LENGTH bars) and plays it as a loop. The break steps back (KEYS ONLY) and you play on top. REC again adds that to the loop. SAVE + REC wipes the tape and brings the break back. |
| SELECT | Turned: the tempo. Pressed: tap tempo. SAVE + SELECT pressed: the break's own tempo. |
| ALGORITHM | The break (4). |
| PRESETS | The scene (8). |
| EDIT, ENV, LFO | The pages BREAK, TONE and CHAOS. KNOB 1 to 4 are the four values on the screen. |
| ARP | The TAPE page. Again: the break on, or keys only. |
| FX | The FX page. |
| SEQ | The SEQ page. Again: the sequence on or off. SEQ held + keys: a new sequence, each white key a step, a black key a step the break plays by itself. |
| GLO | SETUP, again SETUP 2. |
| HOME | The BREAK page. Held: the scene as it was kept, all latches off. |
| SAVE held | Keeps the scene. It goes to flash when the transport stands and nothing sounds (the light is on until then). |

The pages and their knobs:

| Page | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
| --- | --- | --- | --- | --- |
| BREAK | BREAK (the Pikocore's one knob for all the chaos) | VOLUME (under half quieter, over 3/4 into the wave folder) | FILTER | GATE |
| TONE | STRETCH | LO-FI (CLEAN, PIKO, CRUSH) | SLICES (AUTO, 4, 8, 16, 32) | GATE % |
| CHAOS | JUMP | RETRIG | REVERSE | TUNNEL |
| TAPE | LENGTH (1 beat to 4 bars) | LEVEL | SPEED (REV, 1/2, 1x, 2x) | WEAR |
| FX | ECHO (feedback) | TIME | RESO | SWEEP |
| SEQ | STEP | SLICE | LENGTH | PLAY |
| SETUP | LOCK | DIR | SYNC (AUTO, INT) | MIDI CH |
| SETUP 2 | MIDI OUT | BREAK (ON, KEYS) | | |

MIDI in (USB or the TRS jack): notes 36 to 51 are the slices, 53 to 79 the panel's own keys; CC 20 to 45 are the knobs
of the pages BREAK to SEQ and LOCK and DIR, in order; a program change 1 to 8 calls a scene; clock, start and stop.
With MIDI OUT on, each slice that plays goes out as a note (36 + slice).

The tape has no audio input to record: the FM-1 has none. It records what the FM-1 itself plays, at half the sample
rate and one byte a frame, so every layer is a little more worn than the last. A tape holds 4.8 seconds: two bars from
100 BPM up, fewer below.

## Install

1. Connect the FM-1 to a computer by USB (a data cable) and switch it on. Close other tabs and apps that use MIDI.
2. Open <https://evanlusky.com/fm1/native/> in Chrome or Edge (Web MIDI is needed), press **Install** on PIKOVIBE,
   then **Write it**, and allow MIDI when the browser asks. The same page has **Try it**, which runs the package in
   the FM-1 emulator in the browser, and **Check**, which only reads what is on the FM-1.
   Without the page: Dinghy's `tools/fm1_install.py pikovibe-fm1-0.9.fwsc`.
3. Wait until it says Done and the FM-1 restarts by itself (about two minutes). Do not unplug it while it writes.
   An install that was cut off goes on where it stopped: replug and press Install again.

## Getting back

- Any other firmware installs over PIKOVIBE the same way, from the [FM-1 Firmware Hub](https://thefirmwarehub.com) or
  any web installer: the updater is Dinghy's and always answers.
- If the FM-1 does not start: hold **OCT-** while switching it on. That is the USB rescue: no sound, only the updater.
  Install any firmware from there. Two crashes at boot lead there by themselves.

## Build

`fm1/build.sh host` runs the firmware on a computer (a C compiler, Python 3 with numpy and Pillow): the scripts in
`fm1/tests/scripts/` press the keys, `fm1/tests/report.py` says what was heard and seen.

`fm1/build.sh` builds the package, `fm1/out/pikovibe-fm1-<version>.fwsc`. It fetches Dinghy at a pinned commit, lays
`fm1/src/` and the generated break data over it and runs Dinghy's own build, which needs JieLi's Linux toolchain and
three files of JieLi's AC79 SDK (Dinghy's README says where they come from). `.github/workflows/fm1-build.yml` does
all of that on GitHub. The package identity is `FM-1_951`.

## Credits and licence

This folder is GPL-3.0-only (`LICENSE`), because the firmware is built on Dinghy. The Vibe in `pikovibe/` stays MIT.

- [Dinghy](https://github.com/zvenson/dinghy) by zvenson (GPL-3.0-only): the platform under this firmware, itself
  based on [Felucca](https://github.com/hugelton/Felucca) by Leo Kuroshita (Hügelton Instruments) as
  [SLOOP](https://github.com/isod89/sloop-fm1) (isod89) carries it, with the kit from OberVave. Dinghy's
  `LICENSING.md` lists everyone whose work is in it. It is fetched at build time and not copied into this repository.
- [Pikocore](https://github.com/schollz/pikocore) by Zack Scholl (MIT): the instrument this follows. The engine's
  behaviour and the easing curves of the BREAK knob (`pikovibe/ease_tables.h`) come from it.
- The breaks are made by `fm1/tools/gen_data.py` from sines and noise. No samples are in the firmware.

"M-VAVE" and "FM-1" belong to their owners. This firmware is not made or endorsed by them.
