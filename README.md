# PIKOVIBE

A break machine that you play together with a ghost, after the Erica Synths Pikocore XL. A drum kit plays its
groove cut into sixteen slices; you play the slices and eleven punch-in effect keys, and a second, invisible player
(the ghost) presses those same slices and keys for you, in time, in the Pikocore's tape-glitch manner. Every
press, yours or the ghost's, shows on the screen and the lights.

There are two editions with one engine:

- **PIKOVIBE for the VIBE FM, 2.7** (`pikovibe/`): the VIBE FM, its plugin (VST3, AU, CLAP) and the
  [Playground](https://play.thefirmwarehub.com/?fw=pikovibe-vibe), where this link opens the latest
  [release](https://github.com/ewlusky/pikovibe/releases) ready to play. This page.
- **PIKOVIBE for the FM-1, 4.4** (`fm1/`): native on the M-VAVE FM-1, on its own chip. [fm1/README.md](fm1/README.md)
  has its manual, and the full tables of the pages, the effects and the scenes, which are the same here.

![PIKOVIBE 2.7 on the VIBE FM: the stage. RUSH plays with its SUB locked on, the ghost holds ROLL and CHOP, and the line under the scenes says what MASH is](docs/stage.png)

Watch: [docs/pikovibe-in-60-seconds.mp4](docs/pikovibe-in-60-seconds.mp4) (58 s, sound and picture straight from the
firmware, VIBE 2.7.3, played with the mouse: PLAY, the ghost turned up, the scenes by name, an effect key dragged as an
XY pad, the arrows through all forty-two effects, A/B, a LIVE take of a synthesised guitar on the input, VARY and KEEP).

Inside: forty-two punch-in effects, any of them on any key, each with three settings you can hear from one end
to the other and a lock of its own; nine recorded kits with grooves A to D and a fill the band plays into; sixteen
scenes by name; the ghost's dice (a PATTERN with a number, DRIFT, PHRASE, HUMAN), rules that play by chance and come
round again, UNDO, VARY and A/B; a fill that can come by itself; and a tape that grabs the last bars. Around it is what only the VIBE
has: the big screen to touch, sixteen pads, the audio input (LIVE), banks and loops from a card, a stick, a folder or
a drop, the stage, MIDI out, the DAW's parameters, and GATE, CV and CLK IN for a modular.

**New in 2.7:**

- **The scenes by name.** The stage shows all sixteen in a row: click one and it comes in on the next bar, with a line
  that says what is in it. Hold the mouse and slide along the names to read about the others first.
- **All forty-two effects by the mouse.** Two arrows on every effect key put the next one, or the one before, on it.
- **Four new effects**, from the FM-1 edition: **SUB**, a sine under every kick; **ACCENT**, steps thrown loud, dark or
  into the echo; **ROULETTE**, two breaks turn and turn about; **SWAP**, one drum from another kit. RUSH starts with SUB
  on, MASH with ROULETTE.
- **A/B.** Tap F2 (or A/B on the stage): what plays is kept as A and you go on with B; each tap after it brings the
  other one back on the next bar, with every setting, the keys and the dice.
- **VARY.** Hold K3 (or click VARY): only the two bars that play are rolled again. F2 brings the ones before back.
- **The ghost learns from you**: while no PATTERN is kept it picks up where you jump, when, and which effect keys you
  use, and plays more like you the more you play.
- **A project comes back as you left it** (2.7.1). In a DAW the song keeps the scene with everything you turned, every
  key's effect and lock, A and B, your LIVE take and the loop on the tape.
- **A line that explains**: press anything on the stage and the line under the effect keys says what it is and what a
  click, a hold, a drag or the wheel does there. After the first PLAY it says what to try next.

What changed in every version is in [Version history](#version-history) at the end.

**On one page:** every control is in [docs/cheatsheet.md](docs/cheatsheet.md).

## The first minute

1. **PLAY**, or the big button on the groove (Space on the web player). The first kit plays. Every PLAY rolls new dice for the ghost.
2. **Pads** (or the white keys) play the sixteen slices. **SHIFT + pads 1 to 11** (or the black keys) hold the
   effects. Or touch a slice or an effect on the screen.
3. **Encoder 1** is GHOST: turn it up and the ghost joins in.
4. **OCT +** and **OCT -** step through the kit's grooves A to D. Hold **K4** for the fill.
5. **A** changes the kit, **B** the scene (on the stage: click its name). Both land on the beat, with no gap.
6. **F3 LIVE**, then play something into the input: the next two bars become a kit of their own, cut on their hits.
   **SHIFT + F3** plays two more bars over it.
7. Hold **K5** for PLAIN (the ghost rests), **K6** to KEEP four, eight or two bars going round.
8. **HOME** shows what every control does.

## What PIKOVIBE does with the VIBE

| On the VIBE | In PIKOVIBE |
|---|---|
| The 480 × 320 touch screen | the groove with the line that reads it, the steps, the effect keys, the values; tabs, slices, effects and values answer a finger |
| Sixteen RGB pads | the slices, lit as they sound (white yours, pink the ghost's), or the effect keys, FILL and the grooves |
| The audio input | LIVE: two bars of what you play become a kit, OVERDUB grows it; THRU puts it through the effects and the tape |
| Seven encoders, four with rings | the four values of the page (their rings show them), the kit, the scene, the tempo |
| Media: card, stick, folder, drop | another bank, loops into LIVE |
| The stage (Playground, plugin) | the whole instrument in 960 × 540 to click, drag, scroll and touch; the scenes by name; each effect key is an XY pad; a line explains what you press |
| MIDI out | every slice as a drum note on channel 10, START, STOP and the clock |
| The DAW and the Editor | thirty parameters on cards, seven buttons |
| The DAW or a MIDI clock | the tempo, start and stop follow it, and each bar line pulls the steps to it (SYNC) |
| CV OUT, GATE OUT, CLK IN | the kicks to a modular (gate a sixteenth, CV the accent); a clock of sixteenths leads the tempo and the bar |
| VIBE FM Link | an FM-1 shows PIKOVIBE's FM-1 screen and plays it with its knobs and keys |
| 96 kHz | runs at any rate and block size the host gives (above 50 kHz the engine runs at a half, a quarter or an eighth and is brought up) |
| FOCUS and HOME | every control by DATA and ENTER; HOME shows them all |

## Controls

| Control | What it does |
|---|---|
| Pads 1 to 16 | the sixteen slices, with velocity |
| SHIFT + pads (or F4 PADS) | pads 1 to 11 the effect keys, 12 FILL, 13 to 16 the grooves A to D |
| Keys | white: the slices; black: the effect keys |
| Encoders 1 to 4 | the four values of the page. With an effect key held: its three settings, and 4 its LOCK |
| Encoders 1 to 4 pushed (clicked, on the web player) | the value as the scene has it; pushed again: yours. With an effect key held, 4 locks it and lets it go |
| DATA | the tempo. With an effect key held: which effect the key holds |
| A / B | the kit / the scene |
| OCT - / OCT + | the groove: A, B, C, D |
| K1 K2 K3 | the SLICE, FEEL and GHOST pages (K3 again: DICE) |
| K3 held | VARY: the two bars that play are rolled again from the next bar, the rest of the pattern stays; F2 brings the ones before back |
| K4 | FILL while held; its four values are the FILL page |
| K5 / K6 | let every lock go / KEEP the last two bars going round |
| K5 held / K6 held | PLAIN: the ghost rests, your hands alone (again: back) / KEEP four bars, then eight, then two |
| ENTER | tap tempo |
| SHIFT + ENTER | SYNC: follow the host's tempo and transport, or not (on at the start) |
| PLAY | start (new dice), and stop with everything, the tape's loop too; PLAY again brings both back in step |
| STOP | stop the groove; a loop on the tape plays on alone, and STOP again rests it, ends the echo and lets go of every key |
| REC | the tape: grab the last bars, again for a layer (a loop at rest: play it again); hold to wipe |
| RETURN | the PLAY page; hold: back to the scene as saved |
| F1 | the TAPE page |
| F2 A/B SAVE | tap: what plays is kept as A and you go on with B; each tap after it brings the other one back on the next bar, settings, keys and dice. Hold: save the scene |
| F3 LIVE | the next two bars of the input become the LIVE kit; with SHIFT (OVERDUB) they go over it |
| F4 PADS | pads: slices or effects |
| F5 DICE | new dice now (unless the DICE page's PATTERN names one); with SHIFT (UNDO) the dice before, up to sixteen back |
| F6 THRU | the input through the effects and the tape, as if it were the kit |
| ◀ / ▶ | the pages, one after another |
| HOME | what every control does; HOME again or RETURN closes it |
| The screen | the tabs open the pages; touch a slice to play it, slide to the next; touch an effect to hold it; drag a value up or down |
| A pedal | FILL while it is down |
| MIDI | notes 36 to 51 the slices, 60 to 70 the effect keys, as on the FM-1 |
| A DAW or a MIDI clock | its tempo (fractions too), its start and stop, its bar lines (SHIFT + ENTER: SYNC off and on) |
| CLK IN | a clock of sixteenths: its tempo, PLAY on its next pulse, its bars pull the steps (a DAW or MIDI clock goes first) |
| GATE OUT / CV OUT | a sixteenth of gate with every kick that plays / that kick's accent, 0 to 5 V |

Every control is also reachable with DATA and ENTER alone (FOCUS: hold ENTER), for a controller with few knobs.

## The screen

At the top the name, or what you just did, the kit with its grooves (the one that plays lit, FILL in pink while a
fill plays), the tempo with a dot on the beat, and the scene (`*` when it has changes not saved). Under it the
pages as tabs. Then the groove in its sixteen slices: **the white line is where the sound is read from at this
instant**, so rolls, reverses, brakes and scratches all show; the slice that sounds is lit, white when you play
it, pink when the ghost cut to it. Under it the sixteen steps of the two bars, then the eleven effect keys with
the effect each holds (white under your finger, pink under the ghost's, amber when locked). While a key is held
the tab line names its effect and says what it does. Then the four values, and the six F keys' captions.

## The stage

The Playground and the plugin open on the stage, in the device's place (the device is one key away: STAGE or Esc).
Each part of it is one of the VIBE's own controls, and says which under it:

- **The kit** (encoder A): the arrows step through the kits; drag the name up or down, or click it and scroll.
- **The grooves A to D** (SHIFT + pads 13 to 16; OCT - and OCT + step through them) and **FILL** (K4, held: the fill
  plays while the mouse is down).
- **The tempo** (DATA): drag it, or click it and scroll.
- **The scenes** (encoder B): the sixteen by name. A click goes to one, on the next bar while it plays. The line under
  them says what is in the one that plays (a dot on it: changes not saved). Press and slide along the names and it reads
  each out; it goes to the one you let go on, and to none if you let go beside the row. A scene you have saved with another kit, groove or tempo goes by its kit's name.
- **The groove**, the sixteen slices (pads 1 to 16, the white keys): click one, hold it, or drag across them.
- **The effect keys** (the black keys, SHIFT + pads 1 to 11): hold one to play it, and scroll while it is held to lock
  it (encoder 4, as on the device). Its picture moves while it sounds. Drag a held key and it is an **XY pad**:
  sideways turns the effect's first setting (encoder 1), up and down its second (encoder 2), a square over the groove
  shows them, and they stay where you leave them when you let go. A hand that only holds the key turns nothing (it
  must move a little first), and with two keys held the pad turns the last one pressed, as the encoders do.
  **The arrows** in a key's lower corners put the next of the forty-two effects on it, or the one before (DATA with the
  key held, on the device); after a click on one the wheel goes on through them.

![The XY pad: STRETCH held and dragged right and up, AMOUNT 78 and GRAIN 68](docs/stage-xy.png)

- **The line under the effect keys** is about what you pressed last: an effect in a few words, a page and its values, a
  button, and what a hold, a drag or the wheel does there. The wheel turns that thing for the next eight seconds (the
  page does not tell a firmware where the mouse is).
- **The pages** (MENU ◀ ▶) and **the four values** (encoders 1 to 4): drag up or down, or click and scroll. While an effect key
  is held (a key on the keyboard, or a finger on a touch screen) the values are its three settings and its LOCK.
- **The buttons**: PLAY, TAPE (REC; held: wipe), KEEP (K6; held: four, eight, two bars), DICE (F5; SHIFT-click:
  UNDO), VARY (K3 held), RESET (RETURN held: hold it), UNLOCK (K5: every lock off; held: PLAIN, and it says PLAIN while
  the ghost is quiet), A/B (F2; held: the scene is saved), LIVE (F3; SHIFT-click: OVERDUB), THRU (F6).

What the last press did shows over the groove, as on the display. Everything on the stage is also on the display and
the controls, and the sound is the same whether the stage is shown or not.

## In a DAW: parameters, the Editor, MIDI out

- **Thirty parameters**: the tempo, the kit (by name), the groove and every page's four values (PLAY, GHOST, DICE,
  FILL, FEEL, SLICE, TAPE), with their own names and ranges. The DAW automates them; a knob turned on PIKOVIBE goes back
  to the DAW, also while the plugin's window is closed. The kit's range follows the bank: a bank of twelve kits gives
  KIT thirteen steps, LIVE the last. The plugin's Editor shows them on two tabs, PLAY and SOUND, a card a page, with
  seven buttons: PLAY / STOP, NEW DICE, UNDO DICE, VARY, A / B, KEEP and RESET.
- **A project comes back as you left it** (2.7.1): the scene and what you turned since it was saved, every key's effect
  with its settings and lock, A and B with their dice, the LIVE take, SYNC, PLAIN, THRU and what the pads are on, and
  the loop on the tape (2.7.2), at rest until PLAY or REC. What KEEP holds is not kept. An opened project makes no sound
  before it is played. (In a browser nothing asks PIKOVIBE to save: there it keeps the scenes you saved with F2, and
  starts with the last one of them.)
- **MIDI out**: every slice that starts goes out on channel 10 as the drum it is (kick 36, snare 38, hat 42), as loud
  as the slice, so a drum machine or a DAW track plays along with the cuts; START and STOP with PLAY; a MIDI clock at
  the tempo (silent while a DAW or another clock leads).

## The rear: GATE, CV and CLK IN

- **GATE OUT** goes up for a sixteenth (half a step) with every kick that sounds: the groove's, a slice you play, the
  ghost's cut to one. **CV OUT** holds that kick's accent from 0 to 5 V until the next. Patch the gate into a kick
  drum or an envelope and the modular plays the break's kicks as they are cut; the CV can open a filter on the loud
  ones. STOP lets the gate down.
- **CLK IN** takes a clock of sixteenths (four pulses a beat, as most modular clocks and drum machines send). After two
  pulses the tempo is the clock's and TEMPO shows it; PLAY waits for the next pulse and starts on it, and every
  sixteen pulses a bar line pulls the steps onto the clock, as a DAW's does. Pulses slower than a sixteenth at 60 BPM
  are quarter notes, as a hand taps them (in the Playground: the rear's CLK IN set to Tap, then Pulse): the tempo
  follows the taps, and the bar is left alone. When the pulses stop for a second, TEMPO stays where they left it.
  SHIFT + ENTER (SYNC off) ignores the clock; a DAW or a MIDI clock goes first.

## On an FM-1 under VIBE FM Link

VIBE FM Link 0.4 plays a Vibe from an FM-1. PIKOVIBE sends that FM-1 its own screen, the one the FM-1 edition draws:
the groove with the line that reads it, the sixteen steps, the keys, the page's tabs and knobs, the tape and what
the last press did. The FM-1's knobs are the page's four values (their names on its display), SELECT the tempo,
ALGORITHM the kit and PRESETS the scene, as in the FM-1 edition.

## Without pads

The 25 keys do all the playing: the white keys are the slices (left to right), the black keys the effect keys. In the
Playground the computer keyboard plays them, and the screen and the stage take clicks: slices, effect keys, tabs and
values. FILL is K4, the grooves OCT - and OCT +.

## The kits

The FM-1 edition's nine recorded kits are built in (since 2.2), cut with fills the band plays into, and LIVE after
them:

| | Kit | Tempo | Grooves | Fill | What it is |
|---|---|---|---|---|---|
| 1 | AMEN | 165 | A B C | yes | the Amen break |
| 2 | THINK | 113 | A B | no | the Think break, the shouts and the tambourine left in |
| 3 | HERO | 160 | A to D | yes | a chip song over a live break, the chords moving from groove to groove |
| 4 | SCORPIO | 119 | A B C | yes | a band, worn and warm |
| 5 | RJPASIN | 170 | A to D | yes | guitars over a rolling break, the chords moving from A to D |
| 6 | BUMP | 97 | A to D | yes | late-night jazz on vinyl over a slowed break |
| 7 | FATED | 193 | A to D | yes | a game tune over a break |
| 8 | KENSHIN | 125 | A B C | yes | a guitar over a jazz break, i, iv and v |
| 9 | APACHE | 116 | A B | no | the Apache break |
| 10 | LIVE | | A | | two bars of your input (F3), or a loop you dropped (until then it is empty, and says so) |

The sixteen scenes are the FM-1's (see [its table](fm1/README.md#scenes)) and play the same kits: AMEN, THINK, HERO,
SCORPIO, RJPASIN, BUMP, RUSH, WARP, SWUNG, WIDE, DUB, MASH, TAPE, GLITCH, HALF and BLANK. The effects and their settings
are in [its table](fm1/README.md#the-effects-selects-order) too.

**Another bank.** A bank file (`.pvb.wav`: a tenth of a second of silence and the bank in a chunk of its own, made
from a bank by `tools/pvb_wav.py`) takes the place of the built-in kits until the firmware starts again. Give it
to PIKOVIBE in any of these ways:

- **The VIBE**: put it on the card or a USB stick, at the top or in a folder `pikovibe`. It loads when the firmware
  starts or the stick goes in.
- **The Playground**: drop it onto the page, or add its folder with the page's **Media** button.
- **The plugin**: drop it onto its window, or put it in the plugin's media folder.

[`kits/pikovibe-kits.pvb.wav`](kits/pikovibe-kits.pvb.wav) is the built-in kits as such a file (it is how 2.1 and
older got them). Built without the bank (see Build), PIKOVIBE makes seven kits in code instead (JUNGLE, FUNK,
CHIPHERO, DISCO, DNBGUITAR, BUMP, HYPER).

## LIVE: your own two bars

Press **F3** and play into the VIBE's input (the browser asks for the microphone or an input first). While the
groove runs, the take starts on the next bar; stopped, it starts at once. Two bars at the tempo are recorded, the
latency the host reports is taken out, and the take becomes the LIVE kit: cut into sixteen slices on its hits,
each marked kick, snare or hat for the ghost, brought to the kits' loudness. It plays at its own pitch at the tempo
it was taken at. Press F3 again for another take; the one before goes on playing until the new one is ready.
**SHIFT + F3** (OVERDUB) records two more bars on the next bar and lays them over the take that plays, so a riff
can grow layer by layer; the mix is brought back under its peak. The take stays when you drop another bank, and a DAW's
project keeps it (2.7.1).
**F6 THRU** sends the input through the effects and the tape: hold a black key and it stutters, filters or
echoes what you play; REC grabs it with the groove.

**A loop from a file**: drop a WAV onto the Playground or the plugin (16 or 24 bit, or float; mono or stereo). It
becomes the LIVE kit; its length is taken as two bars (or four, or one, whichever gives a tempo from 75 to 190), and
the tempo is set to it.

## Build

The `vibe-build` workflow (`.github/workflows/vibe-build.yml`) builds it with the VIBE FM SDK's own build at a
pinned SDK commit, runs `vibe-check`, and plays the scripts in `vibe-test/` with the SDK's `wasmtest` (the display as
PNG, the sound as WAV, at 48 and 96 kHz), and runs `vibe-test/host_test.sh`: the firmware's own C under a small
host with the address and undefined sanitizers (the tempo at every rate and block size, a host's tempo with a
fraction for two minutes, damaged files, files dropped before the sound runs). By hand, with the SDK (the first line builds the kits in, as
`pikovibe/pv_bank_data.c`, which is not kept in the repository):

```sh
python3 /path/to/pikovibe/fm1/tools/bank_c.py /path/to/pikovibe/fm1/bank/bank.bin /path/to/pikovibe/pikovibe/pv_bank_data.c ../fm1/app/pv_bank.h
sh tools/build.sh /path/to/pikovibe/pikovibe           # -> build/pikovibe.wasm and build/pikovibe.zip
node tools/vibe-check.mjs build/pikovibe.wasm --manifest /path/to/pikovibe/pikovibe/firmware.json
python3 /path/to/pikovibe/tools/pvb_wav.py fm1/bank/bank.bin kits/pikovibe-kits.pvb.wav   # the bank as a WAV
```

`pikovibe/main.c` is the VIBE: it gives the FM-1 app the platform it expects (buttons, keys, knobs, lights, the
store) and runs the app and the engine in the audio flow, fed by one ring of events from the controls, so the
engine is never touched by two flows. `pikovibe/kits.c` cuts the LIVE takes (and makes the kits in code when the
bank is not built in).

## How it was tested

- `vibe-check` (SDK stage 1): PASSED. Two flows, no storage or logging in the audio, 30 s of random events with no
  crash and no NaN, HOME, the tab row, the knob rings, the store and the media; the stage drawn 60 times under 10 ms
  each, its clicks, drags and wheel taken, the same sound with and without it; the parameters and MIDI out.
- The scripts: playing, effects, the GHOST page, kits and grooves, the fill, a touch on a slice, HOME, the tape;
  every kit for four seconds; a LIVE take of a riff on the input; the recorded bank from a media folder. At 48 and
  96 kHz, with the screens and the sound checked.
- `vibe-test/host_test.sh` (2.3.1): TEMPO 165 plays as 165.0 at 44.1, 48, 88.2, 96 and 192 kHz in blocks of 1, 33,
  127, 128 and 255; a host at 127.5, 128 and 87.3 keeps every step within 5 ms of its eighths for two minutes; a WAV
  whose chunk length turns the reader round, a WAV at four billion Hz and two damaged banks are refused; the sound
  of the scripts above is bit for bit 2.3.0's.
- `vibe-test/host_test.sh` (2.4.0): SHIFT + DICE gives back sixteen rolls in turn and says when there is none, also
  from the Editor and the stage, and leaves a kept PATTERN alone; a clock on CLK IN at 60, 100 and 127.5 BPM sets the
  tempo, PLAY pressed between two pulses starts on the next, and for over a minute every bar line of the clock finds
  the step it should (none off); the tempo stays when the clock stops, and SYNC off ignores it; taps a beat apart
  (a little off each time) set 120 BPM, PLAY starts on a tap and the groove runs two steps a tap (2.4.1); every kick opens the
  gate for a sixteenth (within 10 ms) with its accent on CV, and STOP closes it; the FM-1 screen is drawn in every band
  and sent again when it changes. The scripts' sound is bit for bit that of the build before these were added.
- `vibe-test/host_test.sh` (2.6.0): STOP pressed twice before a block stops the break and it stays stopped, and STOP
  when stopped lets every held key go; with no frame drawn (a plugin's closed window) a turned encoder reaches the DAW,
  the DAW's own moves and the host's tempo are not sent back as moves, and a LIVE take becomes the LIVE kit; KIT has
  as many steps as the bank has kits (five, nine and twelve, LIVE the last) and the DAW's pick plays; the XY pad: a
  hand shaking a little on a held key turns nothing, dragged right and up it turns encoders 1 and 2, with a second
  key held it turns that one, let go the settings stay, and hiding the stage mid-drag lets everything go. 2.5.1
  fails the new STOP, DAW and KIT checks. The scripts' sound is bit for bit 2.5.1's, at 48 and 96 kHz.
- `vibe-test/host_test.sh` (2.6.1): each encoder pushed as a host sends it while stopped makes no sound; a page's value,
  a held effect's setting and its lock go back and come again; a double click is one push, a step that slips in with it
  moves nothing; under HOME's page and on A and B nothing happens; a tap on HOME's page closes it and plays nothing.
  2.6.0 fails it.
- `vibe-test/host_test.sh` (2.6.2): on the first screen, the display's and the stage's, PLAY's light breathes with no sound
  running and with it; a slice beside the big PLAY plays and starts nothing; the big PLAY starts the groove and is gone,
  also when stopped again (the same place is a slice then), and a DAW's start takes it away too. The big PLAY, PLAY itself
  and the lit PLAY tab, pressed twice in a hurry, play on; later presses stop and start as ever.
- `vibe-test/host_test.sh` (2.7.0): a click on a scene's name goes to it, at once when stopped and on the next bar while it
  plays, and a second click changes nothing; pressed and moved along the row it takes none on the way, goes to the one it
  is let go on, and to none beside the row; the wheel leaves the scenes alone; a scene saved with another kit goes by
  that kit's name; a key's arrow steps through all forty-two effects and round to the first, without playing the key, and the wheel
  after it does the same, with a notch of any size and a trackpad's hundredths, and no longer eight seconds on; A/B
  brings back every setting, the keys and the dice, and UNDO does not count it as a roll; VARY from every page rolls the
  two bars that play and leaves the page as it was; RESET on the stage wants a hold; and some
  fifteen thousand places of the stage are pressed and drawn, on every page, with a key held and without. Twelve of the sixteen scenes sound
  bit for bit as the engine of the FM-1 edition 4.4 plays them; the four with a new effect on a key are within 0.4 LU of
  what they were.
- `vibe-test/host_test.sh` (2.7.1): a project saved by one start and opened by the next has the scene as it stood, every
  setting, the keys and locks, A and B, SYNC, PLAIN, THRU and a LIVE take bit for bit, tells the DAW its values and makes
  no sound until PLAY; saved while a scene waits for the bar it opens on that scene; a kit of a bank that is read after
  the start comes back with it; damaged files (cut, too long, any numbers) do no harm; a dropped bank leaves what was
  turned and LIVE's take, and never ends on an empty LIVE; each of the forty-two effects locked on, STOP is silence.
  2.7.0 fails the project, the bank and the STOP checks. The scripts' sound is bit for bit 2.7.0's, at 48 and 96 kHz.
- `vibe-test/host_test.sh` (2.7.2): a slice played with the groove stopped, under each of the forty-two effects, held or
  locked, ends when it is let go; the tape's loop of one, two and four bars, grabbed at six odd moments each, is in step with
  the groove after PLAY and RESET to a thousandth of a beat; PLAY and a host's transport stop both, STOP leaves the loop alone
  and STOP again rests it and ends the echo; another bank and a project leave it there, bit for bit, also at another sample
  rate; numbers at the input that are none, under every effect, with THRU, LIVE and the tape on: a sound comes out each time.
  2.7.1 fails every one of these. And a program that plays at random, everything at once, then lets go and presses STOP: 160
  sessions of 48 seconds at three sample rates, and not one that sounded on. The scripts' sound is bit for bit 2.7.1's.
- `vibe-test/host_test.sh` (2.7.3): each of the 25 keys, the 16 pads and the stage's slices and effects tapped over the
  groove, pressed and let go between two blocks: down for 100 ms and heard; held for 50 ms, it ends as it is let go; a slide
  over the slices plays them one at a time. 2.7.2 fails it. KIT on an empty LIVE says what fills it, until a take is in.
  And the program that plays at random is in the checks now (`vibe-test/random_test.c`): 24 visitors, 20 seconds each, and
  STOP is silence after every one.
- The VIBE FM plugin 0.9.1 (Linux) under a small CLAP host of our own: it loads, plays with the host at 44.1, 48 and
  96 kHz in blocks of 128, 512 and 1024, and a project saved there and opened in a new instance is the same project.
- The live Playground (play.thefirmwarehub.com) in headless Chromium: it starts and plays; pages, keys, pads, F
  keys, HOME, STOP and PLAY take no step over 8 ms and no block is lost; a dropped WAV becomes the LIVE kit.

Not yet tried on a VIBE Box or in a DAW with its window open, and the FM-1 screen not yet on an FM-1 (it was checked as the runtime
hands it to the host, drawn into pictures).

## Version history

Each version, oldest first. PIKOVIBE for the FM-1 has its own list in [fm1/README.md](fm1/README.md).

**2.0** is a new firmware. 1.1.3 was a tape looper with sixteen effects; 2.0 runs the FM-1 edition's app and engine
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

**2.2** plays the FM-1 edition's nine recorded kits from the first press of PLAY: they are built into the
firmware (1.5 MB in all), so there is nothing to find, drop or load. The sixteen scenes are now exactly the FM-1's.

**2.3** has a stage: in the Playground and the plugin PIKOVIBE opens on a big picture of its own (960 × 540) that you
play with the mouse or a finger, the groove in full width, the effect keys with their moving pictures, the kit, the
grooves, the values and the buttons. Every slice that starts goes out as a MIDI drum note (with START, STOP and the
clock), and every page value is a DAW parameter, on cards in the plugin's Editor.

**2.3.1** changes no sound; it mends what a review found. In a DAW the break now stays on the
bar: the host's tempo is taken with its fractions and every bar line pulls the steps towards it (at 127.5 the break
was more than a second late after five minutes). Above 50 kHz the tempo is right at every block size (at 96 kHz a
host that gave odd blocks made it play fast, a block of one frame at twice the speed), and 176.4 and 192 kHz are
safe. A damaged WAV or bank that is dropped is refused instead of stopping the screen or the sound.

**2.4** reaches past the box. **SHIFT + F5** (UNDO) brings back the dice before, up to sixteen rolls back, so a roll
that lost a good groove costs nothing (also SHIFT-click DICE on the stage, and UNDO DICE in the Editor). On the
VIBE's rear, **GATE OUT** opens for a sixteenth with every kick that plays, yours, the ghost's or the groove's, and
**CV OUT** holds that kick's accent (0 to 5 V), so a modular kick or envelope plays along with the cuts; a clock on
**CLK IN** (a pulse a sixteenth) sets the tempo, PLAY waits for its next pulse, and each of its bars pulls the steps
onto it. An FM-1 under VIBE FM Link now shows PIKOVIBE's own FM-1 screen, the groove with its read line, the steps,
the keys and the values, as the FM-1 edition draws it. And the kits sound as in the FM-1 edition 4.1: every slice
placed in stereo by what it is (the kick's body in the middle, snares and hats to the sides), the nine kits matched
in loudness (1.6 LU apart instead of 3.2, measured on this edition), their rates chosen by ear and coded with less
noise.

**2.4.1**: pulses at CLK IN slower than a sixteenth at 60 BPM are taken as quarter notes, as a hand taps them (the
Playground's Pulse button on the rear): the tempo follows the taps. 2.4.0 read them as sixteenths, so a few taps on
that button slowed the break to a quarter of their tempo (taps at 120 played it at 30).

**2.5** gives the kits their highs back. Most parts are kept at 11,025 to 15,750 Hz so that nine kits fit, and so the
air of the hats and cymbals over about half that rate was gone. The engine now rebuilds it as it plays, as the FM-1
edition 4.2 does: noise over each part's cut, shaped by the level just under it so it comes and goes with each hat and
crash, as loud in each slice as the recording's own top was there, and the same every time the slice plays. It moves
with the tape (BEND and the tape tricks carry it along), and the sound under the cut does not change.

**2.5.1** sounds the same and works less. A real FM-1 showed that the engine decoded HERO's last and first pieces of
sound over and over at the end of each bar (they shared one place in a head's store); now any piece can go in any
place. The FM-1 edition is 4.2.1.

**2.6** makes every effect key on the stage an XY pad. Hold a key and drag: sideways turns its first setting
(encoder 1), up and down its second (encoder 2), and a square over the groove shows where the two stand while the
effect plays. Let go and the effect ends with its settings kept, as when the device's encoders turn them. 2.6 also
mends three things a review found: two presses of STOP in one moment no longer start the break again; with the
plugin's window closed, the DAW still hears every value that is turned and a LIVE take still becomes the LIVE kit; and
the DAW's KIT parameter follows a bank that brings more or fewer kits. The sound is bit for bit 2.5.1's.

**2.6.1**: a push on encoders 1 to 4 puts the value back as the scene has it, and a second push brings yours again (with an
effect key held: its three settings, and 4 its lock, on and off). The web player sends a push for a click on a knob
since December 2026, the iPad page for a tap, and the VIBE's own encoders are buttons. PIKOVIBE did not take them, so the host
played pads 1 to 4 for them: a click on a knob hit a slice, loud. And a tap on the controls' page (HOME) closes it; it
played the slice, or opened the page, that lies under it. The sound is bit for bit 2.6.0's.

**2.6.2** is for whoever opens it for the first time: a big PLAY lies on the groove, on the display and on the stage, until
the break has run once; a tap or a click starts it, and so does the lit PLAY tab. A double click is one: for 0.6 s the
first PLAY counts once, wherever it is pressed (the second press stopped the break before it had played a bar). The big
PLAY makes room while a slice sounds. PLAY's light breathes until then, also before the first click, when a browser still
holds the sound back, and RETURN, whose white light was the brightest on the panel, waits. The sound is bit for bit
2.6.1's.

**2.7** is what a mouse can find. The stage shows the sixteen scenes by name with a line that says what each is, puts
all forty-two effects a click away with two arrows on every key, says under the keys what the thing you pressed does, and
after the first PLAY what to try next. A trackpad and a mouse on a scaled screen turn values with the wheel too (parts of
a step were lost). A tap of F2 is A/B: what plays is kept as A while you change it, and each tap brings the other one back on the bar
(holding F2 saves the scene, as before). K3 held is VARY: the two bars that play are rolled again and the rest of the
pattern stays. Both are buttons on the stage and in the plugin's Editor. The engine is the FM-1 edition 4.4's: SUB,
ACCENT, ROULETTE and SWAP are new here (RUSH and MASH start with one of them locked on, THINK and SCORPIO have one on a
key), and the ghost learns from what you play while no PATTERN is kept.

**2.7.1** is for the plugin in a song. A DAW's project now brings back the scene and all you did to it, the keys, the
locks, A and B and a LIVE take; before, only the thirty values the DAW itself keeps came back, on the first scene. With
ROLL, BOUNCE, BUILD or NOISE locked on, STOP is silence (the lock went on sounding; it still works under a slice you play
by hand). A dropped bank no longer takes back what you had turned, nor the LIVE take. The sound is bit for bit 2.7.0's.

**2.7.2** is about the tape and STOP. The loop REC grabs stays in step with the groove: after PLAY or RESET it used to come
back out of step, by up to almost four beats, unless REC had been pressed right on the bar. It stops now, too: PLAY and a
DAW stop it with the groove, STOP leaves it playing alone, as before, and STOP again lays it to rest (it could only be wiped); PLAY
or REC brings it back. It is still there after another bank is dropped, and in a DAW's project. A slice played while the
groove stands, with STOP, SCRATCH, STRETCH or HALF held or locked, went on for good when it was let go: it ends. STOP pressed again
ends an echo that would ring for a minute. And a number that is none, which a host can send at the input, no longer silences
PIKOVIBE until it is opened again. What you play sounds bit for bit as in 2.7.1.

**2.7.3**: the quickest tap is heard. A tap on a laptop's trackpad lets a key go a millisecond or two after it was pressed.
Both fell into one block of sound: an effect was never on, and a slice over the running groove was gone before it was
heard. What a hand lets go sooner than any finger can (30 ms) now lasts 100 ms, on the keys, the pads, the display and the
stage. MIDI ends where it says, and a drag across the groove plays its slices one after another, as before. And KIT turned
to LIVE before anything was recorded was a flat line and silence: the wave says now what fills it. The rest sounds bit for
bit as in 2.7.2.

## Licence and credits

MIT (`LICENSE`; the pikocore port's notice and the SDK's are in `NOTICE`).
The engine and the app are the FM-1 edition's; see [its credits](fm1/README.md#licence-and-credits):
the ghost's manner after Zack Scholl's open pikocore and zeptocore firmwares, the effects after the Pocket
Operators' punch-in effects and pestrela's DJ knowledge base, the dice and the rules after Mr-Roboto's fm1-tangram,
Vald Labs, the OXI One and the Hapax, all written anew. FATED is PPEAK's "fated encounter" (CC BY 4.0). Built with
the [VIBE FM SDK](https://github.com/Vibe-FM-SDK/vibe-fm-sdk).
