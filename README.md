# PIKOVIBE

A break machine that you play together with a ghost, after the Erica Synths Pikocore XL. A drum kit plays its
groove cut into sixteen slices; you play the slices and eleven punch-in effect keys, and a second, invisible player
(the ghost) presses those same slices and keys for you, in time, in the Pikocore's tape-glitch manner. Every
press, yours or the ghost's, shows on the screen and the lights.

There are two editions with one engine:

- **PIKOVIBE for the VIBE FM, 2.1.0** (`pikovibe/`): the VIBE FM, its plugin (VST3, AU, CLAP) and the
  [Playground](https://play.thefirmwarehub.com/). This page.
- **PIKOVIBE for the FM-1, 4.0** (`fm1/`): native on the M-VAVE FM-1, on its own chip. [fm1/README.md](fm1/README.md)
  has its manual, and the full tables of the pages, the effects and the scenes, which are the same here.

![PIKOVIBE 2.0 on the VIBE FM](docs/screens.png)

2.0 is a new firmware. 1.1.3 was a tape looper with sixteen effects; 2.0 runs the FM-1 edition's app and engine
unchanged (`fm1/app/app.c`, `fm1/app/pv_engine.c`), so everything that edition grew in its versions 2.0 to 3.6 is
here: thirty-eight punch-in effects, any of them on any key with settings and a lock of its own; kits with grooves
A to D and a fill the band plays into; the ghost's dice (a PATTERN with a number, DRIFT, PHRASE, HUMAN), six rules
that play by chance and come round again; a fill that can come by itself; sixteen scenes; and the tape that grabs
the last bars. Around it is what only the VIBE has: the big screen to touch, sixteen pads, the audio input (LIVE),
banks and loops from the card, a stick, a folder or a drop.

**2.1** gives every effect three settings that you can hear from one end to the other (a test plays each one and
fails the build if it is not heard), a little moving picture of each effect while it plays, PLAIN (hold K5: the
ghost rests, your hands alone) and KEEP for four, eight or two bars (hold K6). The input now goes through the
effects and onto the tape (F6 THRU), and SHIFT + F3 records two more bars over the LIVE kit (overdub). SHIFT +
ENTER (SYNC) stops following the host's tempo, or starts again.

## The first minute

1. **PLAY**. The first kit plays. Every PLAY rolls new dice for the ghost.
2. **Pads** (or the white keys) play the sixteen slices. **SHIFT + pads 1 to 11** (or the black keys) hold the
   effects. Or touch a slice or an effect on the screen.
3. **Encoder 1** is GHOST: turn it up and the ghost joins in.
4. **OCT +** and **OCT -** step through the kit's grooves A to D. Hold **K4** for the fill.
5. **A** changes the kit, **B** the scene. Both land on the beat, with no gap.
6. **F3 LIVE**, then play something into the input: the next two bars become a kit of their own, cut on their hits.
   **SHIFT + F3** plays two more bars over it.
7. Hold **K5** for PLAIN (the ghost rests), **K6** to KEEP four, eight or two bars going round.
8. **HOME** shows what every control does.

## Controls

| Control | What it does |
|---|---|
| Pads 1 to 16 | the sixteen slices, with velocity |
| SHIFT + pads (or F4 PADS) | pads 1 to 11 the effect keys, 12 FILL, 13 to 16 the grooves A to D |
| Keys | white: the slices; black: the effect keys |
| Encoders 1 to 4 | the four values of the page. With an effect key held: its three settings, and 4 its LOCK |
| DATA | the tempo. With an effect key held: which effect the key holds |
| A / B | the kit / the scene |
| OCT - / OCT + | the groove: A, B, C, D |
| K1 K2 K3 | the SLICE, FEEL and GHOST pages (K3 again: DICE) |
| K4 | FILL while held; its four values are the FILL page |
| K5 / K6 | let every lock go / KEEP the last two bars going round |
| K5 held / K6 held | PLAIN: the ghost rests, your hands alone (again: back) / KEEP four bars, then eight, then two |
| ENTER | tap tempo |
| SHIFT + ENTER | SYNC: follow the host's tempo and transport, or not (on at the start) |
| PLAY / STOP | start (new dice) and stop; STOP while stopped lets go of everything |
| REC | the tape: grab the last bars, again for a layer; hold to wipe |
| RETURN | the PLAY page; hold: back to the scene as saved |
| F1 / F2 | the TAPE page / hold: save the scene |
| F3 LIVE | the next two bars of the input become the LIVE kit; with SHIFT (OVERDUB) they go over it |
| F4 PADS | pads: slices or effects |
| F5 DICE | new dice now (unless the DICE page's PATTERN names one) |
| F6 THRU | the input through the effects and the tape, as if it were the kit |
| ◀ / ▶ | the pages, one after another |
| HOME | what every control does; HOME again or RETURN closes it |
| The screen | the tabs open the pages; touch a slice to play it, slide to the next; touch an effect to hold it; drag a value up or down |
| A pedal | FILL while it is down |
| MIDI | notes 36 to 51 the slices, 60 to 70 the effect keys, as on the FM-1 |
| A DAW or a MIDI clock | its tempo, its start and stop (SHIFT + ENTER: SYNC off and on) |

Every control is also reachable with DATA and ENTER alone (FOCUS: hold ENTER), for a controller with few knobs.

## The screen

At the top the name, or what you just did, the kit with its grooves (the one that plays lit, FILL in pink while a
fill plays), the tempo with a dot on the beat, and the scene (`*` when it has changes not saved). Under it the
pages as tabs. Then the groove in its sixteen slices: **the white line is where the sound is read from at this
instant**, so rolls, reverses, brakes and scratches all show; the slice that sounds is lit, white when you play
it, pink when the ghost cut to it. Under it the sixteen steps of the two bars, then the eleven effect keys with
the effect each holds (white under your finger, pink under the ghost's, amber when locked). While a key is held
the tab line names its effect and says what it does. Then the four values, and the six F keys' captions.

## The kits

The firmware holds no recordings (a VIBE FM firmware brings no samples of its own), so it makes seven kits in code
when it starts, at the FM-1 bank's tempos: drums, a bass and chords of their own, each groove two bars, the fill one.

| | Kit | Tempo | Grooves | Fill | What it is |
|---|---|---|---|---|---|
| 1 | JUNGLE | 165 | A B C | yes | a chopped break, sub bass, a pad |
| 2 | FUNK | 113 | A B | no | a dry funk beat, plucked bass, organ |
| 3 | CHIPHERO | 160 | A to D | yes | a chip song: square bass, arpeggios, a lead with slides and late vibrato |
| 4 | DISCO | 119 | A to D | yes | four on the floor, octave bass, electric piano |
| 5 | DNBGUITAR | 170 | A to D | yes | a rolling break, a reese bass, a plucked guitar |
| 6 | BUMP | 97 | A to D | yes | a swung, dusty beat, upright bass, electric piano |
| 7 | HYPER | 193 | A to D | yes | fast and hard, reese and stabs |
| 8 | LIVE | | A | | two bars of your input (F3), or a loop you dropped |

**The recorded kits.** The FM-1 edition's nine kits (AMEN, THINK, HERO, SCORPIO, RJPASIN, BUMP, FATED, KENSHIN and
APACHE, from records and sample packs, cut with fills the band plays into) come as one file,
[`kits/pikovibe-kits.pvb.wav`](kits/pikovibe-kits.pvb.wav) (724 KB). It is a WAV so that every host takes it: a
tenth of a second of silence, and the bank in a chunk of its own. Give it to PIKOVIBE in any of these ways, and
the recorded kits take the place of the ones made in code (until the firmware starts again):

- **The VIBE**: put it on the card or a USB stick, at the top or in a folder `pikovibe`. It loads when the firmware
  starts or the stick goes in.
- **The Playground**: drop it onto the page, or add its folder with the page's **Media** button.
- **The plugin**: drop it onto its window, or put it in the plugin's media folder.

The sixteen scenes are the FM-1's (see [its table](fm1/README.md#scenes)); each plays the kit in its place, so with
the recorded kits they are exactly the FM-1's. [fm1/bank/SOURCES.md](fm1/bank/SOURCES.md) says where every
recording comes from.

## LIVE: your own two bars

Press **F3** and play into the VIBE's input (the browser asks for the microphone or an input first). While the
groove runs, the take starts on the next bar; stopped, it starts at once. Two bars at the tempo are recorded, the
latency the host reports is taken out, and the take becomes the LIVE kit: cut into sixteen slices on its hits,
each marked kick, snare or hat for the ghost, brought to the kits' loudness. It plays at its own pitch at the tempo
it was taken at. Press F3 again for another take; the one before goes on playing until the new one is ready.
**SHIFT + F3** (OVERDUB) records two more bars on the next bar and lays them over the take that plays, so a riff
can grow layer by layer; the mix is brought back under its peak.
**F6 THRU** sends the input through the effects and the tape: hold a black key and it stutters, filters or
echoes what you play; REC grabs it with the groove.

**A loop from a file**: drop a WAV onto the Playground or the plugin (16 or 24 bit, or float; mono or stereo). It
becomes the LIVE kit; its length is taken as two bars (or four, or one, whichever gives a tempo from 75 to 190), and
the tempo is set to it.

## What PIKOVIBE does with the VIBE

| On the VIBE | In PIKOVIBE |
|---|---|
| The 480 × 320 touch screen | the groove with the line that reads it, the steps, the effect keys, the values; tabs, slices, effects and values answer a finger |
| Sixteen RGB pads | the slices, lit as they sound (white yours, pink the ghost's), or the effect keys, FILL and the grooves |
| The audio input | LIVE: two bars of what you play become a kit, OVERDUB grows it; THRU puts it through the effects and the tape |
| Seven encoders, four with rings | the four values of the page (their rings show them), the kit, the scene, the tempo |
| Media: card, stick, folder, drop | the recorded kits, loops into LIVE |
| The DAW or a MIDI clock | the tempo, start and stop follow it (SYNC) |
| 96 kHz | runs at any rate the host gives (above 50 kHz the engine runs at half and is brought up) |
| FOCUS and HOME | every control by DATA and ENTER; HOME shows them all |

## Build

The `vibe-build` workflow (`.github/workflows/vibe-build.yml`) builds it with the VIBE FM SDK's own build at a
pinned SDK commit, runs `vibe-check`, and plays the scripts in `vibe-test/` with the SDK's `wasmtest` (the display as
PNG, the sound as WAV, at 48 and 96 kHz). By hand, with the SDK:

```sh
sh tools/build.sh /path/to/pikovibe/pikovibe           # -> build/pikovibe.wasm and build/pikovibe.zip
node tools/vibe-check.mjs build/pikovibe.wasm --manifest /path/to/pikovibe/pikovibe/firmware.json
python3 /path/to/pikovibe/tools/pvb_wav.py fm1/bank/bank.bin kits/pikovibe-kits.pvb.wav   # the bank as a WAV
```

`pikovibe/main.c` is the VIBE: it gives the FM-1 app the platform it expects (buttons, keys, knobs, lights, the
store) and runs the app and the engine in the audio flow, fed by one ring of events from the controls, so the
engine is never touched by two flows. `pikovibe/kits.c` makes the kits and cuts the LIVE takes.

## How it was tested

- `vibe-check` (SDK stage 1): PASSED. Two flows, no storage or logging in the audio, 30 s of random events with no
  crash and no NaN, HOME, the tab row, the knob rings, the store and the media.
- The scripts: playing, effects, the GHOST page, kits and grooves, the fill, a touch on a slice, HOME, the tape;
  every kit for four seconds; a LIVE take of a riff on the input; the recorded bank from a media folder. At 48 and
  96 kHz, with the screens and the sound checked.
- The live Playground (play.thefirmwarehub.com) in headless Chromium: it starts and plays; pages, keys, pads, F
  keys, HOME, STOP and PLAY take no step over 8 ms and no block is lost; a dropped WAV becomes the LIVE kit.

Not yet tried on a VIBE Box or in a DAW.

## Licence and credits

MIT (`LICENSE`). The engine and the app are the FM-1 edition's; see [its credits](fm1/README.md#licence-and-credits):
the ghost's manner after Zack Scholl's open pikocore and zeptocore firmwares, the effects after the Pocket
Operators' punch-in effects and pestrela's DJ knowledge base, the dice and the rules after Mr-Roboto's fm1-tangram,
Vald Labs, the OXI One and the Hapax, all written anew. FATED is PPEAK's "fated encounter" (CC BY 4.0). Built with
the [VIBE FM SDK](https://github.com/Vibe-FM-SDK/vibe-fm-sdk).
