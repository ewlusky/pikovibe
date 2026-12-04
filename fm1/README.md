# PIKOVIBE for the FM-1

A break machine that you play together with a ghost. It runs inside the FM-1, on its own chip, with no computer.

A drum break is cut into sixteen slices across the white keys. The black keys are eleven punch-in effects that last as
long as you hold them, and eight of them listen to how hard you lean on the key. One knob brings in the ghost: a
second, invisible player who presses those same slices and effects for you, in time, in the tape-glitch manner of the
Erica Synths Pikocore XL. Every press it makes shows on the key lights. A line on the screen follows the place the
sound is really read from, so rolls, reverses, brakes and scratches all show. One button loops what just happened,
one grabs it to tape, and one puts everything back.

This is version 2.0, written again from nothing. The 0.9 edition (on Dinghy, with synthetic breaks and whole numbers
only) is gone; this one is on [fm1-base](https://github.com/charlesvestal/fm1-base), in floating point and in stereo,
with recorded breaks.

## Install

Open **https://evanlusky.com/fm1/native/** in a browser that speaks Web MIDI (Chrome or Edge on a computer, the
MIDIWeb app on an iPhone), plug the FM-1 in by USB and press Install under PIKOVIBE. The page restarts the FM-1 into
its update mode and writes the package; the FM-1 comes back as PIKOVIBE. Any other FM-1 firmware goes back on the same
way.

## In a minute

1. **PLAY.** The break runs. At first the ghost only touches it now and then.
2. **A white key** plays its slice at once, louder the harder you hit it. Hold it and it repeats; hold several and
   they take turns. Let go and the break is where it would have been: you never lose the beat.
3. **A black key** is an effect for as long as it is down. The first eight read pressure: lean on ROLL and it rolls
   faster, on DIVE and the tape sinks deeper. Hold one and turn K1 to K4 to change how it sounds; it remembers.
4. **K1 on the first page is GHOST.** Turn it up and the ghost plays more: cuts, rolls, tape tricks, colours. At 0
   the break is plain.
5. **Hold ARP** and the ghost goes all in until you let go: a fill.
6. **SEQ** locks the last two bars of cuts, the ghost's and yours, into a loop. Play over it and your presses join
   it. SEQ again sets it free.
7. **REC** grabs the bars you just heard as a tape loop that keeps running in time. REC again adds a layer. Hold REC
   and the loop is wiped. Turn ALGORITHM and play another break over your own loop.
8. **Hold HOME** and everything is back as the scene was saved: latches off, lock off, the ghost and every echo
   cleared, the bar starting again.

SELECT is the tempo (or tap SEL), ALGORITHM picks the break, PRESETS picks one of sixteen scenes.

## The screen

From the top: the name, or what you just did, with the tempo and a square that blinks on the beat. Then the break's
outline in its sixteen slices. **The white line is where the sound is read from at this instant**, and the thin grey
one is where the break is underneath; when they part, something is bending time. The slice that sounds is lit: white
when your key plays it, pink when the ghost cut to it. Under it, the sixteen steps of the two bars: which one is now,
and what happened at each (pink the ghost, white you, green while locked). Then the eleven pads: white under your
finger, pink under the ghost's, amber when latched, with a bar for the pressure. Then the page's name and its four
knobs with their values, the tape loop, and at the foot the break, the pitch, the scene and a hint for the way back.

The last line also carries three figures of the machine itself. **KEY** is how long a key press waits for sound, in
milliseconds: the wait for the next block of audio plus the block (2.9 ms). The keys are read a thousand times a
second by a timer of their own, so the screen can never make one late. **CPU** is the load in percent. **LAG**
appears only when the buttons and knobs went unread for 40 ms or more, and **OVER** counts blocks that took too
long; neither should show.

## Every control

Each setting is on one control and each control has one job on a page. The tables below are made from the same file
the firmware is built from (`app/pv_map.h`), and the build fails when a setting is on two controls, a button is
idle, or this page no longer matches.

<!-- map:begin (made by tools/check_map.py from app/pv_map.h: change that file, then run check_map.py --write) -->

### Buttons

| Button | What it does |
|---|---|
| PLAY | Start and stop. Every start rolls new dice for the ghost |
| REC | Tape: grab the last bars as a loop. Again: add a layer, again: the layer is done. Hold: wipe the loop |
| SEL | Tap tempo |
| SEQ | LOCK: the last two bars of cuts, the ghost's and yours, loop. Again: free |
| ARP | FILL: the ghost goes all in for as long as it is held |
| FX | Held, a pad's key latches that pad on or off. Tapped alone, every latch lets go |
| HOME | PLAY page. Hold: RESET, back to the scene as saved: latches, lock, the ghost and every tail cleared, the bar starts again |
| LFO | GHOST page |
| ENV | FEEL page |
| EDIT | SLICE page |
| GLO | TAPE page |
| SAVE | Hold: save the scene (the sound stops for a moment while the flash is written) |
| OCT- | PITCH down a semitone. With OCT+: back to 0 |
| OCT+ | PITCH up a semitone. With OCT-: back to 0 |

### Knobs and keys

| Control | What it does |
|---|---|
| SELECT | TEMPO |
| ALGORITHM | BREAK: a change lands on the next eighth note |
| PRESETS | SCENE 1 to 16: loads on the next bar, at once when stopped |
| K1 | the first setting of the page shown |
| K2 | the second |
| K3 | the third |
| K4 | the fourth |
| White keys (16) | Play slice 1 to 16 at once. Hold to repeat it, hold several to cycle them. Let go: the break carries on where it would have been |
| Black keys (11) | The punch-in pads, for as long as they are held; the first eight answer pressure. Hold one and turn K1 to K4 to tune it |
| MASTER | Volume |

### Pages (K1 to K4)

**PLAY** (HOME)

| Knob | Setting | Range | Starts at | What it does |
|---|---|---|---|---|
| K1 | GHOST | 0 to 100 | 25 | how much the ghost plays the slices and pads for you |
| K2 | DJ FILTER | -50 to +50 | 0 | left: low-pass, middle: off, right: high-pass |
| K3 | DRIVE | 0 to 100 | 20 | clean, then saturated, then folded |
| K4 | GATE | 5 to 100 | 100 | how much of each slice sounds |

**GHOST** (LFO)

| Knob | Setting | Range | Starts at | What it does |
|---|---|---|---|---|
| K1 | CUTS | 0 to 100 | 60 | how often the ghost jumps to another slice |
| K2 | ROLLS | 0 to 100 | 50 | how often it rolls |
| K3 | WARPS | 0 to 100 | 35 | how often it dives, stops, scratches, stretches or reverses the tape |
| K4 | COLORS | 0 to 100 | 35 | how often it reaches for filter, crush, comb, echo or reverb |

**FEEL** (ENV)

| Knob | Setting | Range | Starts at | What it does |
|---|---|---|---|---|
| K1 | SWING | 0 to 100 | 0 | pushes every second eighth note late |
| K2 | AGE | 0 to 100 | 10 | tape wow, hiss and dullness |
| K3 | WIDTH | 0 to 100 | 50 | how far the slices spread across the stereo field |
| K4 | TOUCH | OFF, LIGHT, NORMAL, FIRM | NORMAL | how the keys answer velocity and pressure |

**SLICE** (EDIT)

| Knob | Setting | Range | Starts at | What it does |
|---|---|---|---|---|
| K1 | START | 1 to 16 | 1 | which slice is step 1 |
| K2 | LENGTH | 1 to 16 | 16 | how many steps the break loops over |
| K3 | SNAP | 0 to 100 | 100 | slices start on the even grid (0) or on the drum hits (100) |
| K4 | TIME | TAPE, GRAIN | TAPE | TAPE: pitch follows tempo. GRAIN: pitch stays |

**TAPE** (GLO)

| Knob | Setting | Range | Starts at | What it does |
|---|---|---|---|---|
| K1 | BARS | 1, 2, 4 | 2 | how many bars REC grabs |
| K2 | LEVEL | 0 to 100 | 80 | the tape loop's volume |
| K3 | SPEED | HALF, NORMAL, DOUBLE, REVERSE | NORMAL | the tape loop's speed |
| K4 | FADE | 0 to 100 | 0 | how much the old layers fade when a new one is added |

### The top row

| Setting | Control | Range | Starts at | What it does |
|---|---|---|---|---|
| TEMPO | SELECT | 60 to 300 | 165 | beats a minute |
| BREAK | ALGORITHM | the breaks | the first | which break plays; a change lands on the next eighth note, with no gap |
| PITCH | OCT- and OCT+ | -12 to +12 | 0 | the break's pitch in semitones |

### Pads (the black keys, left to right)

| Pad | What it does | Pressing harder | Its knobs while held |
|---|---|---|---|
| ROLL | the current slice repeats | faster | K1 RATE: how fast it repeats; pressure makes it faster; K2 BEND: each repeat lower (left) or higher (right); K3 RAMP: each repeat quieter (left) or a swell from quiet (right); K4 SWEEP: each repeat duller |
| DIVE | the tape's pitch drops, still in time | deeper | K1 DEPTH: how many semitones the tape drops at full pressure; K2 GLIDE: how slowly it gets there |
| STOP | tape brake; lets go with a spin-up | a harder brake | K1 BRAKE: how long the tape takes to stop; pressure brakes harder; K2 SPIN-UP: how long it takes to come back |
| SCRATCH | the record is pushed and pulled | faster | K1 RATE: one push and pull lasts this long; pressure makes it faster; K2 REACH: how far the record moves; K3 EDGE: smooth, or chopped as with a crossfader |
| STRETCH | grainy slow motion, down to a freeze | slower | K1 AMOUNT: how slow; full pressure freezes; K2 GRAIN: the grains' size; K3 SPRAY: how far the grains scatter |
| FILTER | a resonant sweep | further | K1 TARGET: where the sweep ends: low (left) or high (right); K2 PEAK: the resonance |
| CRUSH | sample rate and bit depth fall | lower | K1 RATE: how far the sample rate falls; K2 BITS: how far the bit depth falls |
| COMB | a tuned metallic ring | more ring | K1 NOTE: the note it rings at; K2 RING: how long it rings; K3 SPREAD: left and right tuned apart |
| ECHO | a throw into a tape echo that rings on | (no pressure on this key) | K1 TIME: the time between repeats; K2 REPEATS: how long it goes on; K3 TONE: each repeat darker (left) or thinner (right); K4 WOBBLE: tape flutter on the repeats |
| VERB | a throw into a room | (no pressure on this key) | K1 SIZE: the room's size; K2 DAMP: how fast the highs die; K3 GATED: the room is cut off after each hit |
| REVERSE | plays backwards, in time | (no pressure on this key) | none |

<!-- map:end -->

A latched pad stays on with nobody holding it: hold FX and press the pad. FX and the pad again lets it go; FX tapped
by itself lets every latch go.

## Scenes

A scene is every setting at once: the break, the tempo, the ghost, each pad's tuning. PRESETS steps through sixteen;
while the break plays, the new one lands on the next bar. Hold SAVE to keep the settings as they are in the scene
shown (a `*` by its number means it has changes you have not saved). Hold HOME to throw the changes away.

| | Scene | What it is |
|---|---|---|
| 1 | AMEN | the Amen at 165, a little ghost |
| 2 | JUNGLE | 172, more cuts and rolls |
| 3 | ROLLER | 174, driven, few tape tricks |
| 4 | DIGISCAT | 174, fast rolls |
| 5 | IDM | 155, the ghost bends time and colours it |
| 6 | TWOSTEP | 135, swung |
| 7 | JAZZ | 132, wide and worn |
| 8 | FUNK | 122, worn and warm |
| 9 | DRAMA | 92, a big room |
| 10 | VINYL | 88, dusty |
| 11 | DUB | the Amen at 140 in echoes |
| 12 | MASH | 180, the ghost nearly all in |
| 13 | TAPE | dives, brakes and scratches |
| 14 | GLITCH | grains and crushed rolls |
| 15 | HALF | the Amen at 84, half speed and an octave down |
| 16 | BLANK | no ghost: yours to shape |

## The breaks

Ten recorded breaks, two bars each, cut on their drum hits and brought to the same loudness. Each slice is marked
kick, snare or hat, so that when the ghost swaps one for another it still sounds like drumming. With TIME at TAPE a
break's pitch follows the tempo, as a record's would; at GRAIN the pitch stays.

AMEN 165, JUNGLE 175, ROLLER 170, DIGISCAT 174, IDM 155, TWOSTEP 135, JAZZ 125, FUNK 122, DRAMA 92, VINYL 88 (the
tempo each was played at). Where each comes from: [bank/SOURCES.md](bank/SOURCES.md).

## MIDI

Notes play it too, over USB or the MIDI jack: 36 to 51 (C1 up) are the sixteen slices, with velocity; 60 to 70 (C4
up) are the eleven pads. To a computer or a phone the FM-1 is also a USB sound card, so it can be recorded with no
other cable.

## What it does with the FM-1's chip

| The board has | PIKOVIBE uses it for |
|---|---|
| Key velocity and pressure, read from the key matrix with no change to the hardware (20 of the 27 keys) | Slices that answer how hard they are hit; eight pads that answer how hard they are leant on |
| A floating-point unit | The whole engine in floating point: interpolated tape speed, smooth filters, real saturation |
| Two processor cores | The reverb runs on the second core beside everything else (a unit whose second core fails plays on with one) |
| Stereo output | WIDTH, a ping-pong echo, a stereo comb and room |
| Audio in blocks of 128 frames, half the usual | A key reaches the sound one block sooner |
| Flash that is read in place | The breaks stay packed in the flash and are unpacked a piece at a time, so any slice of any break is ready at once and changing the break leaves no gap |

## Building and testing it

```
sh fm1/build.sh check     # the one-job-per-control check and the engine's bench tests: a C compiler, Python 3, numpy
sh fm1/build.sh host      # the whole firmware in fm1-base's simulator, played by the scripts in fm1/app/tests
sh fm1/build.sh           # the FM-1 package, fm1/out/pikovibe-fm1-<version>.fwsc (needs JieLi's toolchain, Linux)
```

`.github/workflows/fm1-build.yml` does all three on GitHub for every push that touches `fm1/`.

- `tools/check_map.py` reads the control table and fails when a setting is listed twice, two settings share a knob,
  a button or a knob has no job or two, the firmware handles a button's action anywhere but in its one place, or the
  tables above are out of step.
- `test/test_engine.py` plays scripts through the real engine and measures what comes out: that the sound is the
  break at the place the playhead says (plain, played by hand, and with the ghost all in), that the break underneath
  never loses its place, that RESET gives the very samples of a fresh start, that every setting changes the sound and
  no two in the same way, that nothing clips, that the tape loop never drifts from the beat.
- `app/tests/*.txt` press the simulated FM-1's buttons, keys and knobs and check what the firmware did, with
  screenshots and recordings.
- `tools/demos.py OUTDIR` plays the sixteen scenes, every pad and the ghost through the engine by itself and writes
  them as WAV: what it sounds like, before anything is installed.
- `tools/emu_tap.js`, pasted into the FM-1 emulator's page, measures what any firmware sounds like there (level, tone,
  width, hits a bar, how much comes back two bars later), and `tools/compare.py` takes the same figures of the engine
  on the bench: PIKOVIBE beside CHOPPAH is in [DESIGN.md](DESIGN.md).

How it is made, what was learned from the Pikocore, CHOPPAH and LOAF BREAKER sources, and how each part goes back to
the VIBE edition: [DESIGN.md](DESIGN.md).

## Licence and credits

MIT (the repository's `LICENSE`). Built on [fm1-base](https://github.com/charlesvestal/fm1-base) by Charles Vestal
and [felucca-bsp](https://github.com/hugelton/felucca-bsp) by Leo Kuroshita, both MPL-2.0, fetched at pinned commits
when it is built; nothing of theirs is copied into this repository. The ghost's manner follows the open
[pikocore](https://github.com/schollz/pikocore) and [zeptocore](https://github.com/schollz/_core) firmwares by Zack
Scholl, read for how they decide and written anew. The breaks are listed in [bank/SOURCES.md](bank/SOURCES.md).
