# PIKOVIBE

**A lo-fi breakbeat mangler with a tape loop that always listens and sixteen punch-in effects, for VIBE FM.**

![PIKOVIBE's stage: the waveform and its slices, the sixteen effects, the tape loop as a ring, the BREAK dial](docs/stage.png)

PIKOVIBE is four things in one instrument:

- **A break mangler** after the [Pikocore](https://github.com/schollz/pikocore) by Zack Scholl / Infinite Digits, the
  instrument inside the Erica Synths Pikocore XL. A drum break in eighth-note slices, two play heads, the jump,
  retrigger, tunnel, reverse and gate probabilities, the BREAK macro that moves them all, the wave folder, the resonant
  filter, the grain stretch and the 128-step sequencer, at the Pikocore's own 33 kHz and 8 bits.
- **A tape loop for the audio input, played like a loop pedal.** REC, play your riff, REC again: the loop turns, and
  its length is the tempo. Layer on top of it, take the last layer back, age the tape, run it at half speed or
  backwards. One key turns the loop into a sample **cut on its hits**, and the pads play your own riff.
- **A tape that always listens.** Nothing has to be armed. Play, and when it was good, **GRAB** keeps the bars you
  just played: as the loop on a blank tape, as one more layer on a loop that turns.
- **Sixteen punch-in effects**, each on for as long as you hold it: beat loops down to 1/32, triplet, stutter,
  reverse, scratch, tape stop, half and double speed, gate, two filter sweeps, crush and echo. They work on the break,
  on what you play in and on the tape, and the tape records them.

![The BREAK, TAPE, FX and CHAOS pages](docs/screens.png)

*Built with the [VIBE FM SDK](https://github.com/Vibe-FM-SDK/vibe-fm-sdk).* Not affiliated with Infinite Digits or
Erica Synths. One page with every control: [docs/cheatsheet.md](docs/cheatsheet.md).

## The first two minutes

1. Drop `pikovibe.wasm` onto the device in the [Playground](https://play.thefirmwarehub.com/), or `pikovibe.zip` onto
   the VIBE FM plugin's window. A break plays at once. In the Playground PIKOVIBE opens with its **stage**: all of
   the steps below can be done there with the mouse, and the line at the bottom names the control of the device that
   each click stands for. Esc shows the device.
2. **Hold a pad** (or a key from C3, or a finger on the waveform): that slice plays on every beat. **Hold two**: a
   retrigger, and the second one sets its speed.
3. **Turn B (BREAK)** to the right: jumps, retriggers, reverses, other samples and the wave folder come in, each on its
   own curve. K3 CHAOS shows where they went, and lets you set each one by itself.
4. **K5 FX**: the sixteen pads (and the sixteen fields on the display) are the effects. Hold LOOP 1/16, add ECHO, let go.
5. **K4 TAPE.** The blue line in the GRAB light grows: the tape hears what you do. Mangle the break for a few bars,
   then press **ENTER** (or push DATA): the last two bars are a loop. The tape plays what you just did to the break,
   and the break is free for something else.
6. **Your own riff**: F4 twice for a blank tape. K4 again opens INPUT: set Input to THRU. Play along with the break.
   **GRAB** when a pass was good, play something over it, GRAB again: a layer. F3 takes the last one back.
7. **The loop-pedal way**: a blank tape, and F5 makes the break quiet. REC, play, REC: the loop is the tempo now. F5
   brings the break back, in time with your loop. REC again adds a layer.
8. **F6 >SLOT**: the loop becomes sample 5, cut on its hits. K1, and the pads play your riff slice by slice.

HOME shows what every control does on the page that is open, and K1 to K6 leaf through those pages. Nothing stops
while you read: pads, keys, knobs, PLAY, STOP and REC work as always.

## What the VIBE does here that an FM-1 cannot

| On the VIBE | What PIKOVIBE does with it |
|---|---|
| Audio inputs IN 1 / IN 2 (line, mic, guitar) | The tape loop records what you play, and GRAB keeps what you just played. The input runs through the punch-in effects, and the round-trip latency the host reports is taken out, so a layer lands where you played it. |
| The 480 × 320 touch display | The waveform with its slices and the hits found in it, the tape with its bar lines, sixteen effect fields. A finger plays slices, holds effects and drags the four values. |
| Sixteen pads | Sixteen slices, retriggers with two pads, and all sixteen effects on K5. |
| The stage | The whole instrument on one 960 × 540 picture in the Playground, played with a mouse or several fingers: [the stage](#the-stage). |
| Memory and media | Twelve of your own WAVs of up to 15.9 s each from the card, a USB stick or a folder, and three tapes of up to 38 s: the loop, the one before it for UNDO, and the one that listens for GRAB. |
| The DAW's tempo and song position | The break and the tape follow the song. CLOCK LOCK keeps every slice on the song's eighth. Every value is a parameter the DAW can automate. |
| PEDAL, CLK IN, GATE OUT, MIDI OUT | REC by foot, as on a loop pedal (or GRAB, or one effect). Sync in at 2 PPQN, a trigger out on every eighth, a note out for every slice. |
| VIBE FM Link | An FM-1 plays PIKOVIBE with its keys and knobs, and shows it on its own screen (below). |

## With an FM-1

An FM-1 running the **VIBE FM Link** firmware is PIKOVIBE's keyboard and its eight knobs. PIKOVIBE itself runs in the
Playground, in the VIBE FM plugin or on a VIBE Box, and the FM-1 is connected to that over USB.

| On the FM-1 | In PIKOVIBE |
|---|---|
| Keys C3 to D#4 | hold = play slice 1 to 16, two keys = retrigger |
| Keys E4 to G5 | the sixteen punch-in effects. The pattern repeats every three octaves, so the octave keys bring the effects you want under your fingers. |
| KNOB 1 to 4 | the four values of the page |
| ALGORITHM / PRESETS / SELECT | sample / BREAK / tempo |
| EDIT, ENV, LFO, ARP, FX, SEQ | the six pages K1 to K6. Pressed again (or GLO tapped): the page behind |
| GLO held + those six | F1 to F6 |
| PLAY, REC, SAVE + PLAY | play from the top, the tape records, stop (and stop again: see STOP below) |
| SAVE held | SHIFT |
| SEL | tap tempo. On the TAPE and INPUT pages: GRAB |

![PIKOVIBE on the FM-1's own screen](docs/fm1-screen.png)

The FM-1's 240 × 240 screen shows the page with KNOB 1 to 4, their names and values (Link 0.3). With **SETUP → FM-1
SCREEN = PICTURE** it shows PIKOVIBE's own picture instead (Link 0.4): the tempo, the slice that plays, the effect
that is held, the tape and the four knobs.

## Without pads or keys (the VIBE Box)

The VIBE Box has neither, and nothing in PIKOVIBE needs them:

- **Slices**: hold a finger on the waveform or on a slice light. Slide it and the slice follows.
- **Effects**: on K5 hold a field, slide from one to the next. F3 LATCH makes them stay on until touched again.
  F4 STUT is the stutter on the BREAK, TONE, CHAOS and FX pages.
- **The tape**: REC, the pedal, F1 to F6 on K4. DATA pushed, or a finger on the GRAB light, keeps the bars just played.
- **The sequencer** (K6): A chooses a step, B (or encoder 4) its slice, encoder 3 the length. DATA pressed adds the slice
  that is playing, F5 deletes the last step, F2 plays.
- **Values**: the four encoders, or drag a value up and down.
- **Notes** from MIDI IN or a USB keyboard play slices and effects exactly as the keys do.

## Pages and controls

Six keys, ten pages. K1, K2, K4 and K6 pressed again open the page behind them (two dots in the tab).

| Key | Page | Encoder 1 | Encoder 2 | Encoder 3 | Encoder 4 | F1 to F6 |
|---|---|---|---|---|---|---|
| K1 | **BREAK** | Sample | Break | Tempo | Volume | HALF · LOCK · RESET · STUT · REV · SAVE |
| K1 again | **LOAD** | file list | | | | UP · LOAD · SLOT− · SLOT+ · +DIR · SAVE |
| K2 | **TONE** | Filter | Stretch | Gate | Gate prob | as BREAK |
| K2 again | **LOFI** | Lo-fi | Slices | Cut | Level | as BREAK |
| K3 | **CHAOS** | Jump | Retrig | Tunnel | Reverse | as BREAK |
| K4 | **TAPE** | Length | Feedback | Wear | Tape level | REC · TAPE · UNDO · ERASE · BREAK · >SLOT |
| K4 again | **INPUT** | Input | In gain | Records | Speed | as TAPE |
| K5 | **FX** | Echo | Echo time | Reso | Sweep | HALF · LOCK · LATCH · STUT · REV · SAVE |
| K6 | **SEQ** | Record | Play | Length | Step slice | REC · PLAY · CLEAR · ADD · DEL · SAVE |
| K6 again | **SETUP** | MIDI out | FM-1 screen | Input type | Pedal | as BREAK |

| Control | Does |
|---|---|
| Pads 1 to 16, keys C3 to D#4, MIDI notes | hold = play that slice (and record it while SEQ record is on) |
| MIDI notes | as the keys, counted channel by channel: two notes on one slice or effect hold it until both are let go. All Notes Off and All Sound Off (CC 123, CC 120) let go of what that channel holds |
| Two of them | retrigger. The second one chooses the speed, slow to fast along each row of eight |
| SHIFT + pad, keys E4 to G5 | a punch-in effect while held. On K5 the pads are the effects and SHIFT + pad is a slice |
| Pads 1+4+5+8 · 2+3+6+7 · 1+2+7+8 | stop or play · clock lock · reset the BREAK knob (the Pikocore's button combos) |
| A / B / DATA | sample / BREAK / tempo (SHIFT: tenths of a BPM). DATA pressed, or ENTER: tap tempo. On the TAPE and INPUT pages: GRAB |
| ENTER or DATA held for 0.6 s | FOCUS, as in every VIBE firmware: DATA walks a frame over the page (the GRAB light, the effect fields, the four values, F1 to F6), ENTER presses or edits. Held again, or RETURN: off |
| PLAY / STOP / REC | from the top / stop / the tape records one pass. SHIFT + REC: until REC again |
| STOP while it stands still | if a slice or an effect is still on (latched, or a key whose release got lost): it asks, and STOP once more lets everything go. With nothing on it is a plain STOP |
| F1 HALF · F2 LOCK · F3 RESET | half time · clock lock · BREAK and VOLUME back to rest |
| F4 STUT · F5 REV · F6 SAVE | stutter while held · play backwards · save (SHIFT + F6 loads: while SHIFT is down the header says SHIFT and F6 reads LOAD) |
| ◀ ▶ · MENU · RETURN · HOME | the page before or after · the page behind · back to BREAK · the controls of this page. With those open, K1 to K6 and ◀ ▶ leaf through them, and F1 to F6, ENTER, RETURN or a touch bring the page back |
| Touch | tabs, the waveform and the slice lights (hold), the effect fields (hold), the four values (drag), the GRAB light, a step, a file |
| PEDAL | REC by foot: a press starts, a press stops. Or GRAB, or one effect while it is down (SETUP → Pedal) |
| CLK IN | a pulse is an eighth (2 PPQN, as the Pikocore's sync in). The break waits when the pulses stop |
| GATE OUT | a 10 ms trigger on every eighth |
| MIDI OUT | with SETUP → MIDI out: a note for every slice, ended when the break stops |

## The tape

One loop of tape that turns with the clock. It is always where the song is, so what you record sits on the beat and
stays there, and it follows the tempo the way a tape does: faster is higher.

- **The first loop, by hand** (LENGTH = FREE, a blank tape): REC starts, REC ends. While the break is heard, or a DAW
  or CLK IN leads, the loop closes on the nearest whole length (1, 2, 4, 8, 16, 24, 32, 48 or 64 eighths) and waits for
  it if you pressed early. With the break muted (F5) or stopped, **the loop is the clock**: its length gives the tempo,
  TEMPO goes there, and the break comes in on the loop's first beat. The 30 ms before your first REC are kept, so a note
  struck a moment early keeps its attack, and the end of the loop runs into its beginning without a step.
- **Counted wrong?** SHIFT + encoder 1 on the TAPE page counts the same loop as more or fewer bars, and the tempo follows.
- **LENGTH = 1, 2, 4 or 8 bars**: REC records a tape of that length at the tempo that plays, and stops by itself.
- **Layers**: REC records one pass over what is there. SHIFT + REC, or the pedal, records until pressed again.
  FEEDBACK is how much of the old stays under a new layer: 100 % piles them up, less lets the old ones fade.
- **GRAB** (ENTER or DATA pushed on the TAPE and INPUT pages, the GRAB light under a finger, the pedal if SETUP says
  so): the tape listens all the time, to whatever REC would record. On a loop, GRAB makes the turn just played a
  layer, the same layer REC would have recorded had it been on: same feedback, same wear, in the same place. On a
  blank tape the bars just played become the loop, at the tempo that plays: LENGTH says how many (FREE takes two),
  and it can still be turned after playing, up to eight bars. The blue line in the GRAB light shows how much is
  there. The tape begins to listen anew when PLAY starts from the top, when the tempo or the tape's speed changes,
  and after a take, a GRAB or UNDO. STOP keeps what was heard: stop, think, GRAB.
- **F3 UNDO** swaps in the tape as it was before the last take or the last GRAB, and swaps back. **F4 ERASE**,
  pressed twice, gives a blank tape. UNDO brings the old one back.
- **WEAR** ages the tape: duller, wow and flutter, hiss, and what is recorded over loses its top.
- **SPEED** (INPUT page): half, double, and all three backwards, also while it records.
- **RECORDS** (INPUT page): the input, the break, or both. AUTO takes the input when it is on, else the break.
- **INPUT**: THRU is heard and recorded, TAPE ONLY is recorded but not heard (for when you hear yourself anyway).
  In a DAW the input is the plugin's sidechain.
- **F2 TAPE** mutes the tape (it keeps turning), **F5 BREAK** mutes the break (the clock runs on).
- **F6 >SLOT**: the loop becomes a sample in the next free slot, starting on the clock's one and cut on its hits. The
  break plays on as that sample from the slice the tape is at, and the tape turns on unheard, ready for F2.

The tape is kept the way the Pikocore keeps its samples (33 kHz, mono), but in 16 bits so that layers can pile up.
It can be up to 38 s long. It is not saved: what you want to keep, send to a slot with F6.

## The stage

In the Playground PIKOVIBE draws a second, bigger picture (960 × 540) and opens with it: the whole instrument at
once, for a mouse or for several fingers. Esc shows the device. (The SDK names the plugin's window as the next place
for stages, and the VIBE's HDMI output after that.)

| On the stage | Is |
|---|---|
| The waveform and the row of sixteen under it | hold = that slice, as the pads. Two held: a retrigger. Slide along and the slice follows. |
| The sixteen tiles | hold = that effect, as the pads on K5. Right-click or SHIFT-click: it stays on. |
| The ring | the tape loop: once round is once through, the white hand is where it plays. A click = REC (SHIFT-click: until clicked again). The blue rim is what the tape has heard, and **GRAB** beside it keeps that. **IN** switches the input. Under the ring F1 to F6 of K4. |
| The dial and the five bars | BREAK (encoder B) and the five chances it moves: jump, retrigger, tunnel, reverse (K3 CHAOS) and gate (K2 TONE). Drag any of them. |
| The six tabs and the four rows | K1 to K6 and encoders 1 to 4, as on the display. |
| The header | sample (A), PLAY, STOP, HALF, REV, LATCH and the tempo (DATA). |
| The mouse wheel | turns what was touched last. |

The stage is a view and a shortcut, never the only way. Every element is one control of the device and does exactly
what that control does, and the line at the bottom says which when you press it, so the stage teaches the device.
While HOME's list of controls covers the display, that line says so, and the stage plays on.
The firmware sounds the same with and without it, and a host that shows no stage misses nothing.

## The punch-in effects

On while held: pads on K5, SHIFT + pad anywhere, keys E4 to G5, the fields on the display, the pedal. F3 LATCH on K5
makes them toggles.

| | | | |
|---|---|---|---|
| **LOOP 1/4** | **LOOP 1/8** | **LOOP 1/16** | **LOOP 1/32** |
| **TRIPLET** a loop of a triplet eighth | **STUTTER** the Pikocore's own retrigger | **REVERSE** each eighth backwards | **SCRATCH** back and forth, once an eighth |
| **TAPE STOP** the motor switched off | **HALF** speed, from the top every half note | **DOUBLE** speed, each quarter catches up | **GATE** the first half of every sixteenth |
| **LOW-PASS** sweeps down while held | **HI-PASS** sweeps up while held | **CRUSH** 5.5 kHz, fifteen levels | **ECHO** fed while held, rings out by itself |

The loops, triplet, reverse, scratch, tape stop, half and double play with time, one at a time: the one pressed last
leads, and the one before it comes back when you let go. A loop begins on the sixteenth nearest to your press, and
another loop size pressed while one is held keeps its beat. STUTTER goes with any of them. The last five shape the
sound and add up. The FX page's encoders set the echo (feedback and time), the sweeps' resonance and how long a sweep
takes.

Each effect works on the break, on the input and on the tape as it plays, separately. So what you hold is what the
tape records, and the layers already on the tape stay as they were.

## Slices on the hits

The Pikocore cuts a sample into equal pieces. That is right for a loop cut to the grid, and a little off for anything
played by hand: the hit a slice is named after comes a moment after its line, or before it. PIKOVIBE looks for the hits
in every sample (what is suddenly louder or brighter than the 23 ms before it) and moves each line onto the hit next to
it. A line with no hit close by stays where it was.

With **CUT = HITS** (LOFI page, the default) a slice you *play* starts on its hit: a pad, a key, a finger, the
sequencer, a jump, a retrigger. A break that simply runs keeps to the grid and sounds as it was played, exactly as
with CUT = GRID. The small marks above the waveform show where each slice really starts.

## Sounds

Four breaks are built in: **HOTWIRE 165, SLOWJAM 92, STEPPER 172, SHUFFLE 128**. They are made in code when the
firmware starts (sine and noise drums, this firmware's own patterns, a small room and tape drive). No sample ships
with the firmware.

Your own: **K1 again (LOAD)** browses the host's media (the VIBE's card or a USB stick, the Playground's media folder,
the plugin's) and loads WAV files (8, 16, 24 or 32 bit, float, mono or stereo, any rate) into slots 5 to 16. A WAV
dropped onto the plugin's window is loaded too.
Named the Pikocore way, `mybreak_bpm150_beats8.wav` (beats are quarter notes), a file brings its tempo and length along. Without that PIKOVIBE takes a little silence off the front and works the
length out: the number of beats that puts the tempo between 70 and 190 BPM (as near to 130 as it gets), and three, six
or twelve beats where the hits say so clearly.

**In the Playground, drop a file onto the device.** The page puts a dropped file among the firmware's own files and
says nothing about it, so PIKOVIBE looks there twice a second: a WAV that turns up goes into the slot the LOAD page
names, plays, and stays as that slot's own copy, the way a loop sent to a slot does (SAVE keeps it; the dropped file
itself is cleared away). The page turns other formats into WAV on the way in, so a FLAC or an OGG loads as well (and
AIFF or M4A where the browser can read them). An MP3 does not, and PIKOVIBE says so. The page writes a dropped file's
name in small letters and cuts it to 27 characters, so a `_bpm150_beats8` at the end of a long name can get lost on
the way. A dropped folder becomes media to browse, as before.

A file comes in a piece with every picture the host draws, each piece about a millisecond of work, so loading does
not hold up the sound. Where one thread makes both the sound and the picture, as in the SDK's emulator page, 1.1.2
stopped both for as long as a whole file took; the Playground itself computes the sound a little ahead and was hardly
touched by it. A sixteen-second WAV is in after two thirds of a second. It is made ready beside the slots: the
slot it is meant for plays on until the new sample is complete and gives way only then, for one step at most. Where
no pictures come (the plugin with its window closed) a file is loaded in one go, as before.

Several WAVs dropped at once each get a slot of their own, until the twelve are full. SAVE remembers which file is in
which slot. When a file's stick is not in at the next start, or the browser has not let the page read its folder
again yet (after a reload it wants one click on the Playground's media button), the slot waits for it: the LOAD page
says how many samples wait, and they come in the moment the stick or the folder does. A load that fails (the file is
gone, it is no WAV) leaves the slot as it was. A waiting slot is kept for its sample: a dropped file takes another one.

SAMPLE stays on the sample it is on when the slots around it fill and empty; only its number moves along. In the
list, a file name too long for its row shows its beginning and its end (the end is what tells `…_01` from `…_02`),
and the FM-1's knob list, which has eleven characters, does the same.

## The DAW, the clock, saving

Every value is an automatable parameter, and the Editor shows them on cards BREAK, TONE, CHAOS, LOFI, TAPE, INPUT, FX,
SEQ, PLAY and SETUP. When the DAW plays, PIKOVIBE follows its tempo and position and stops when it stops. CLOCK LOCK
then keeps the slices on the song's eighths.

F6 SAVE (and the host's own save) keeps every value, the sequence, the WAVs that are loaded and the loops sent to
slots. They come back at the next start. A state saved by PIKOVIBE 0.9 or 1.0 loads as it was.

## Build

```sh
git clone https://github.com/Vibe-FM-SDK/vibe-fm-sdk.git && cp -r pikovibe vibe-fm-sdk/ && cd vibe-fm-sdk
sh tools/build.sh pikovibe            # build/pikovibe.wasm + build/pikovibe.zip
node tools/vibe-check.mjs build/pikovibe.wasm
```

| File | What is in it |
|---|---|
| `main.c` | pages, controls, loading, saving, the display, the FM-1's picture |
| `pv_stage.h` | the stage (a part of `main.c`) |
| `pv_engine.c` | the Pikocore's engine and the clock |
| `pv_tape.c` | the tape and the mixer |
| `pv_fx.c` | the sixteen punch-in effects |
| `pv_cut.c` | finding the hits |
| `pv_breaks.c` | the four built-in breaks |

## What is the same as the Pikocore

Ported from `pikocore/src/main.cpp` with its numbers: eighth-note slices, two play heads with a 1024-tick cross-fade,
the retrigger lengths (19 divisions), the random retrigger effects (pitch steps, filter sweep, volume swell and the
"delay" fade), the jump, gate, reverse and tunnel probabilities, the BREAK macro's six easing curves (sampled from its
`easing.h`), the volume dead zone and the wave folder, the 46 resonant low-pass steps, the grain time-stretch
(2048-frame grains), clock lock, half time, the 128-step sequencer that records the held slice, 8-bit samples at
33 kHz, the pause when the external clock stops. With CUT = GRID the break plays as it did in PIKOVIBE 0.9.

## What differs, and what is a guess

- **16 slice buttons instead of 8** (the VIBE has 16 pads). Slices group in 16s. The retrigger speed still comes from
  the second button's position within its row of 8.
- **The selector's positions are spread over pages**, SAVE and LOAD are F6 and SHIFT + F6, the sequencer is switched on
  K6, and REC belongs to the tape.
- **The tape with GRAB, the punch-in effects, the hit finder and the stage are this port's own.** The Pikocore has
  none of them.
- **The filter** is rebuilt from the original's coefficients (corner 510 Hz to 6.9 kHz at Q ≈ 1.77, measured from
  `filter.h`), not copied table by table. In PIKO mode its output wraps around like the Pico's 8-bit cast.
- **The output stage** (PWM and its RC filter) is modelled as a held value and a 9 kHz one-pole. A guess, not measured.
- **Retrigger pitch steps** use about 3.67 carrier periods a frame at 33 kHz, worked out from the Pico's clocking and
  not checked against hardware.
- **External clock**: after 3 s without pulses PIKOVIBE goes back to its own tempo (the Pico stays paused).
- **MIDI out** sends one note per slice from a fixed C major set. Changing a slice's note is not ported.
- **Samples**: WAV only, mono, up to 15.9 s each, 12 user slots. A tape longer than that goes to a slot at half its
  bandwidth.

## How it was tested

By script, in the SDK's own runtime: `vibe-check`, and scripted runs that press, turn, touch and play audio in while
the output is measured. Among them: the hit finder against 13 loops whose hits are known (188 of 196 lines on their
hit), a riff played by hand into a free loop, sent to a slot and played back from the pads (every hit within 1.5 ms of
its beat), CUT = GRID against version 0.9 (the same but for the new soft knee at the output), DAW sync, CLK IN, tempo
changes with a tape running, saving and loading, 44.1, 48 and 96 kHz, and block sizes from 1 to 256 frames (the same
output to −86 dB). With everything switched on at once it takes between 1 and 1.5 % of one core in Node.

GRAB was checked against a real recording of the same bars (the same tape to −80 dB) at every tape speed, with wear
and feedback, at three sample rates and with a latency to take out, with a held tone across its seam (no step bigger
than the tone's own), after STOP, under CLK IN and a DAW's clock, and on the longest tape. The stage was played by
scripted pointers and in the SDK's emulator in a headless browser. All 91 scripted runs made for version 1.0 give the
same output in 1.1, sample for sample.

Version 1.1.1 came out of a stress test and a review of what it led to. The stress test: storms of random pad, key,
knob, pedal, touch and stage events, up to forty a second, some with a third of all releases missing and some with a
latency that the host keeps correcting, and afterwards a check that nothing hangs, nothing is louder than full scale
and the tape still records (43 storms). It found three faults. A press that arrived twice with no release between (a
key held while the browser window loses the keyboard) left its effect or slice on for good. The overview under HOME
swallowed PLAY, STOP and the page keys. GRAB refused on a loop shorter than a quarter second. The review found ten
smaller things, among them FOCUS pressing a control hidden under the overview, MIDI notes on two channels sharing one
hold, and a MIDI OUT note left on at STOP.

It also found one that was not small. With a latency to take out (a browser always reports one), the tape's record
head could leave out or double a single frame of tape where two audio blocks met: a crackle on what was recorded, at
some tempos and latencies a few frames in a loop, at others hundreds. The head now goes on from where the last frame
left it and slides to its place when that moves. 152 runs with a held tone count the frames that are off, at four
sample rates, block sizes from 1 to 256, every tape speed, and with the tempo, WEAR and the latency moving while it
records: 1.1 has 28,751 of them, 1.1.1 has 6, all where the host's latency jumps by 5 ms at once. And in the SDK's
emulator page in a headless browser (it reports 1,764 frames of latency), with a held tone as the microphone: two
bars grabbed by 1.1 carry three clicks, heard again on every lap, and the same two bars grabbed by 1.1.1 carry none.
Each fault has its own test now, and all 125 scripted runs made before give the same output and pass through the
same states in 1.1.1 as in 1.1.

Version 1.1.2 came out of building on the loader. A sample saved from a stick or a folder was forgotten when that
source was not there at the next start, and in a browser that is every reload until the folder is allowed again.
Several files dropped at once all went into one slot, a load that failed emptied the slot it was meant for, and the
LOAD page drew a question mark in front of every folder (a character the SDK's font does not have). A long sample name
ran under the next card on the display: it now takes two lines there, and ends in … where it has one.

These changes were then read by reviewers who had not written them, each finding checked by a second one. Eleven
held, and all are fixed. A save in the first moments after a start, while the saved WAVs were still on their way in,
wrote empty paths and forgot every sample (a host that never draws did not load them at all). A slot that waited for
its stick was the next dropped file's target, and the stick's WAV could come in over a newer one. SAMPLE could end on
another break than the one saved, and another break played until the saved one was in. A WAV whose header claims a
chunk of two gigabytes hung or crashed the firmware. On the display and the FM-1's screen, the LOAD page's lower
rows could not be touched, its title, path, names and sizes ran into each other, a name with an umlaut could be cut
inside the character (and was then drawn to its end, over what stands beside it), and a long name's message covered
the logo.

15 scripted runs cover the loader's first faults (sticks that come and go, a start without the stick and a save in
between, five and fourteen files dropped together, a file that is no WAV, a stick pulled while it is read, the tape
erased in the moment it becomes a sample); run against 1.1.1, they show each of them. The eleven findings have 62
checks of their own, among them WAVs with broken headers and a host that never draws, and the build before the fixes
fails the checks of every one of the eleven. Of the 130 runs made before, 127 give the same output and pass through
the same states in 1.1.2 as in 1.1.1. Three differ, as meant: in two a saved sample plays from the first frame (1.1.1
played another break for the first 150 ms), and in one, with all twelve slots full at the start, the LOAD page names
slot 5 (1.1.1 named slot 8 there). 43 runs of random events (keys, knobs, drops, sticks pulled) end with no slot lost
and nothing hung.

Version 1.1.3 came out of trying 1.1.2 in a browser. A single WAV dropped onto the Playground did nothing: the page
puts such a file among the firmware's own files without a word, and PIKOVIBE looked for samples only in the media. And
a WAV was made ready in one step, which stops the sound for as long as it takes wherever one thread makes both the
sound and the picture, as the SDK's emulator page does. Now PIKOVIBE finds a dropped file, loads it and keeps it as
the slot's own copy, and every file comes in a piece a picture: read, brought to 33 kHz mono, levelled, trimmed,
measured and cut, with the same arithmetic in the same order as before. The pieces are sized for a browser's slow
first tier, in which a firmware runs five to eight times slower for its first moments.

Fifteen kinds of WAV (8 to 32 bit and float, mono and stereo, 22 to 192 kHz, 2 to 30 seconds, with and without a tempo
in the name) give the slot 1.1.2 gave, bit for bit. In Node, while a sixteen-second file comes in and pads are played
fifty times a second, the longest step is 2.4 ms (1.1.2: 23 ms in one piece). In the SDK's emulator page in a headless
browser, where the audio thread pauses for 11 to 18 ms with nothing going on, ten loads of files of sixteen seconds
and more gave a longest pause of 29 ms in the middle and 55 at most with 1.1.2, and of 13 in the middle and 24 at most
with 1.1.3. A WAV, a FLAC and an OGG dropped onto the device there play; an MP3 is refused.

On the Playground itself (play.thefirmwarehub.com on 3 December 2026, in a headless browser) 1.1.3 starts and plays,
a WAV, a FLAC and an OGG dropped onto the device load and play, and an MP3 is refused; in 1.1.2 a dropped file did
nothing there. That page is newer than the SDK's: it runs a firmware in a thread of its own and computes the sound a
little ahead, so a long step costs less. In three runs each of loading files of 2 to 30 seconds from a media folder,
the page's log of slow steps (those over 8 ms) showed 8 to 16 ms for 1.1.2's loads and a single step of 9 ms for
1.1.3, and neither lost a block of sound over it. A walk through 1.1.3's pages, keys and pads showed no step over
8 ms. So the dropped files are what 1.1.3 changes on the Playground; the loading in pieces matters where the sound
and the picture share a thread.

41 checks cover the rest: one, three and fourteen files dropped, an MP3, a file that is no WAV, the same name twice, a
host that will not delete, 9 MB in a folder, SAVE and a new start, a host that never draws, pictures that stop half
way (a hidden tab), >SLOT and a drop in the same moment, and a WAV into the slot that is playing (1.1.2 played another
break for as long as the file took to read, 1.1.3 does so for one step at the end). Reading the changes once more
turned up an older fault: a float WAV with one value that is no number lost the rest of its sound, because the
build's fast maths had taken out the guard against it. The guard now reads the bits. 1.1.2 fails every check that
tests something new, and the 83 checks made for 1.1.2 all pass. Of the 130 runs made before, 119 give the same
output and pass through the same states in 1.1.3 as in 1.1.2. The eleven that differ all load a WAV while the break
plays: it is in a few pictures later, the break changes to it a step or two later, and at the end the slots hold the
same samples. 43 storms of random events end with nothing hung.

One thing is the page's own and stays as it is. In the SDK's emulator page of 27 November 2026, and on the Playground
of 3 December 2026, a file dropped onto the device stops the page from writing to the browser's storage until it is
loaded again (its status line stays at "Adding music"). The sample plays and can be saved for the session, but neither
it nor anything saved after it is there after a reload. Samples from a media folder are not affected.

Not tested: real VIBE hardware (only prototypes exist), a real FM-1 under Link, and human ears on a real loop pedal
session. Reports are welcome.

## Licence

MIT, see `LICENSE`. The engine follows pikocore (MIT, © 2023 Zack Scholl). The VIBE FM SDK is Apache-2.0.

`fm1/` holds a separate firmware, the FM-1 edition: PIKOVIBE written again for the FM-1's own chip, so it runs inside
an FM-1 without a computer (`fm1/README.md`). It is MIT too, and is built on fm1-base and felucca-bsp (MPL-2.0), which
are fetched when it is built and not copied here. The breaks it carries are their makers' (`fm1/bank/SOURCES.md`).
Nothing of it is in the Vibe, and nothing of the Vibe's build uses it.
