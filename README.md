# PIKOVIBE

A Pikocore-style lo-fi breakbeat mangler for **VIBE FM**, built with the VIBE FM SDK.

It plays a drum break chopped into eighth-note slices and mangles it live: hold pads to jump to slices, hold two to
retrigger, and let the probabilities (jump, retrigger, tunnel, reverse, gate) and the BREAK macro take it apart. The
engine is a port of the [Pikocore](https://github.com/schollz/pikocore) by Zack Scholl / Infinite Digits (MIT), the
instrument the Erica Synths Pikocore XL is built on. It runs at the Pikocore's own 33 kHz tick rate with 8-bit samples,
so the filter, gate and retriggers move with the tempo, as on the Pico.

![PIKOVIBE on the VIBE display](screenshot.png)

*Built with the VIBE FM SDK.* Not affiliated with Infinite Digits or Erica Synths.

## Build

```sh
git clone https://github.com/Vibe-FM-SDK/vibe-fm-sdk.git && cp -r pikovibe vibe-fm-sdk/ && cd vibe-fm-sdk
sh tools/build.sh pikovibe            # build/pikovibe.wasm + build/pikovibe.zip
node tools/vibe-check.mjs build/pikovibe.wasm
```

Drop `pikovibe.wasm` onto the device in the Playground (https://play.thefirmwarehub.com/), or `pikovibe.zip` onto the
VIBE FM plugin window.

## Sounds

Four breaks are built in and play at once: **HOTWIRE 165, SLOWJAM 92, STEPPER 172, SHUFFLE 128**. They are synthesized
in code when the firmware starts (sine and noise drums, this firmware's own patterns, a small room and tape drive). No
sample ships with the firmware.

Your own breaks: **K4 LOAD** browses the host's media (the VIBE's card or a USB stick, the emulator's Media folder, the
plugin's media folder) and loads WAV files (8/16/24/32-bit, float, mono or stereo, any rate) into slots 5 to 16. Dropping
a WAV onto the plugin's window loads it too. Name files the Pikocore way so the tempo and length are known:
`mybreak_bpm150_beats8.wav` (beats = quarter notes; slices = 2 × beats). Without that, PIKOVIBE guesses a length in
quarter notes that puts the tempo between 70 and 190 BPM. Loaded files are remembered with SAVE and come back at start.

## How the Pikocore maps onto the VIBE

The Pikocore has a selector knob with 8 positions, knobs A and B, and 8 buttons. PIKOVIBE puts two selector positions on
each page, so the four encoders show four values at once.

| Page (key) | Encoder 1 | Encoder 2 | Encoder 3 | Encoder 4 | Pikocore |
|---|---|---|---|---|---|
| **BREAK** (K1, start page) | Sample | Break | Tempo | Volume | selector 1 (A/B) + 8 (B/A) |
| **TONE** (K2) | Filter | Stretch | Gate | Gate prob | selector 2 + 3 |
| **CHAOS** (K3) | Jump | Retrig | Tunnel | Reverse | selector 4 + 5 |
| **LOAD** (K4) | file list | | | | (the Pikocore Loader app) |
| **LOFI** (K5) | Lo-fi CLEAN / PIKO / CRUSH | Slices AUTO/4/8/16/32 | Level | MIDI out | new |
| **SEQ** (K6) | Record | Play | Length | Step slice | selector 6 |

| Control | Does |
|---|---|
| Pads 1–16, keys, MIDI notes | hold = play that slice (and record it while SEQ record is on). Note C3 = slice 1. |
| Two pads held | retrigger; the second pad chooses the speed (pads 1–8 / 9–16: slow to fast) |
| Pads 1+4+5+8 · 2+3+6+7 · 1+2+7+8 | stop/play · clock lock · reset the fx (the Pikocore's button combos) |
| A / B / DATA | sample / break / tempo (DATA push or ENTER = tap tempo) |
| F1–F6 | HALF time · clock LOCK · RESET fx · STUTTER (hold) · REVerse · SAVE (SHIFT+F6 = load) |
| PLAY / STOP / REC | restart from the top / stop / sequencer record |
| CLK IN | 2 PPQN sync in (a pulse per eighth), like the Pikocore's sync jack. Stops when pulses stop. |
| GATE OUT | a 10 ms trigger on every eighth, like the Pikocore's sync out |
| PEDAL (switch) | stutter while held |
| HOME | what every control does on the open page |
| Touch | tap a tab to open it, tap the waveform or slice lights to jump there, tap a file to choose it (tap again to load) |

The DAW: every value is an automatable parameter, the Editor shows cards BREAK, TONE, CHAOS, LOFI, SEQ, PLAY. When the
DAW (or a MIDI clock) plays, PIKOVIBE follows its tempo and position; CLOCK LOCK then keeps the slices on the song's
eighths. When the DAW stops, PIKOVIBE stops.

The SEQ page works without pads (the VIBE Box has none): A chooses a step, B or encoder 4 sets its slice, DATA push adds
the playing slice, F5 deletes the last step.

## What is the same as the Pikocore

Ported from `pikocore/src/main.cpp` with its numbers: eighth-note slices, two play heads with a 1024-tick cross-fade,
retrigger lengths (19 divisions), the random retrigger effects (pitch steps, filter sweep, volume swell and the "delay"
fade), the jump / gate / reverse / tunnel probabilities, the BREAK macro's six easing curves (sampled from its
`easing.h`), the volume dead zone and wave folder, the 46 resonant low-pass steps, the grain time-stretch (2048-frame
grains), clock lock, half time, the 128-step sequencer that records the held slice, tempo 50–305 in steps of 5,
8-bit samples at 33 kHz, the pause when external clock stops.

## What differs (and what is a guess)

- **16 slice buttons instead of 8** (the VIBE has 16 pads). Slices group in 16s, not 8s. The retrigger speed still comes
  from the second button's position within its row of 8.
- **Four selector positions are spread over pages**; SAVE/LOAD are F6 / SHIFT+F6 rather than knob positions, and the
  sequencer is switched by REC / F1 / F2 rather than knob thresholds.
- **The filter** is rebuilt from the original's coefficients (corner 510 Hz to 6.9 kHz at Q ≈ 1.77, measured from
  `filter.h`), not copied table by table. In PIKO mode its output wraps around like the Pico's 8-bit cast.
- **The output stage** (PWM and its RC filter) is modelled as a held value plus a 9 kHz one-pole — a guess, not measured.
- **Retrigger pitch steps** use ~3.67 carrier periods per frame at 33 kHz, worked out from the Pico's clocking — not
  verified against hardware.
- **External clock**: after 3 s without pulses PIKOVIBE goes back to its own tempo (the Pico stays paused).
- **MIDI out**: on (LOFI page) it sends one note per slice from a fixed C-major set; changing a slice's note by holding a
  button and turning the selector is not ported.
- **Samples**: WAV only (no FLAC/MP3), mono, up to 15.9 s each, 12 user slots.
- Not tested on real VIBE hardware (none exists yet outside prototypes). Tested with `vibe-check`, scripted runs in
  `tools/wasmtest.mjs` (44.1, 48 and 96 kHz, DAW sync, CLK IN, media loading, save/restore) and in the SDK's emulator.

## Licence

MIT – see `LICENSE`. The engine follows pikocore (MIT, © 2023 Zack Scholl); the VIBE FM SDK is Apache-2.0.
