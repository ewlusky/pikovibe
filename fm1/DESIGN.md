# PIKOVIBE for the FM-1: how it is made, and why

## Why it was written again

The 0.9 edition worked and was no fun. Its code says why: its four breaks were made of sines and noise; three jobs
(gate, filter, echo) each sat on two controls; the line across the wave only counted time, whatever the sound did;
and the platform under it had whole numbers only, which left every effect thin. 2.0 keeps none of it.

The aim: the tape-glitch break style of the Erica Synths Pikocore XL, as an instrument for the hands. Fun before
anything, nothing to learn before the first sound, every control with one job, and a way back from anything.

## What the sources showed

| Read | What it does well | What PIKOVIBE takes |
|---|---|---|
| [pikocore](https://github.com/schollz/pikocore) (the Pikocore XL runs it) | Every eighth note it rolls dice for a jump, a retrigger, a gate, a reverse, a tunnel into another sample. Retriggers bend pitch, filter and volume. One knob scales all of it. | The whole generator, as the ghost |
| [zeptocore](https://github.com/schollz/_core), its break knob | Sixteen effects, each with a length and a rest time, so effects never pile into mush | Every ghost effect has a length and a rest |
| [CHOPPAH](https://github.com/profikid/fm1-break-choppah) | Real Amen breaks matched in loudness, slices on the drum hits, hold a pad and turn a knob to tune it, ADPCM read from the flash in place | The break preparation, hold-and-turn, the flash reading |
| [LOAF BREAKER](https://github.com/FLEXOR-R/loaf-breaker) | The second processor core, the packed memory layout | Both |
| [fm1-base](https://github.com/charlesvestal/fm1-base), [felucca-bsp](https://github.com/hugelton/felucca-bsp) | A float unit, two cores, key velocity and pressure with no change to the hardware, 128-frame audio blocks | See "The chip" |

Neither break firmware on the FM-1 reads key pressure, and neither has a generator that plays the very pads the
player has. Those two are PIKOVIBE's own ground.

## The rules of play

1. **The break is always underneath.** A key, a pad or the ghost takes the sound somewhere else; the break keeps its
   place in the bar, and when the hand lets go the sound is back where the break would have been. Nothing a player
   does can lose the beat.
2. **The ghost has no powers of its own.** It presses the same sixteen slices and eleven pads, each pad tuned as the
   player tuned it, with a depth where the player has pressure. So everything it does can be seen on the key lights,
   learned from, and done by hand. It listens to the phrase: little on the downbeat, most at the end of every second
   bar; a kick is swapped for a kick; an echo is thrown on a snare.
3. **One control, one job.** A setting is on one knob of one page. A button does one thing when pressed and at most
   one more when held. No setting is reached two ways.
4. **A way back.** GHOST at 0 is the plain break. FX tapped lets every latch go. SEQ frees a lock. Hold REC and the
   loop is wiped. Hold HOME and everything is as the scene was saved, the bar from its start: the same samples a
   fresh start would give.
5. **The screen tells the truth.** The white line is the position the sound is read from, sent by the engine every
   block. It is not a clock.

## The engine (`app/pv_engine.c`)

Plain C in floating point with nothing of the FM-1 in it: no `double`, no maths library, no 64-bit division. It is
told the sample rate and the block size. The audio side calls `pv_begin`, `pv_main`, `pv_verb`, `pv_end` once a block;
the main loop writes the settings (`pv_val`), sends events (`pv_ev_*`) and reads what to show (`pv_ui`); the keys
have a sender of their own (`pv_hand_*`) with its own queue, so each queue has one writer and one reader and there is
no lock anywhere.

- **The clock** counts eighth-note steps, sixteen to the two bars, with swing. At each step the break moves on a
  slice and one thing decides what sounds: a held white key, the locked pattern, the ghost's cut, or the break.
- **Three heads** read the break and take turns with a 2 ms crossfade, so a cut never clicks. A head decodes its
  ADPCM from the flash 1,024 samples at a time into its own small cache: any slice of any break is at hand, and a
  break change costs nothing and leaves no gap.
- **One tape speed for everything that bends time.** DIVE, STOP, SCRATCH, REVERSE and the tape's wow are one signed
  speed for every sample, which the heads follow with interpolation. STRETCH and TIME at GRAIN read in grains.
- **The colours** come after: drive, the DJ filter, CRUSH, the FILTER pad, AGE, COMB, ECHO, VERB, the tape loop, a
  limiter. ECHO and VERB are throws: the pad opens the send, the tail rings on after it.
- **A pad** is "on" and a depth from 0 to 1. The depth is the key's pressure for the player and a chosen ramp for the
  ghost. That is the whole interface between the ghost and the sound.
- **The lock** keeps a record of what was cut and which pads were on at each of the last thirty-two steps. LOCK
  makes the last sixteen the pattern; what is played over it joins it.
- **The tape loop** always records the output into a ring. REC marks the last one, two or four bars as the loop; it
  is read back by the beat, not by a counter, so it cannot drift from the break whatever the tempo does. A layer is
  the output added into the ring for one pass.
- **RESET** puts every piece of state back: the settings, the latches, the lock, the ghost's dice, the filters'
  memories and every delay line.

## The firmware around it (`app/app.c`)

- **One table** (`app/pv_map.h`) lists every setting with its page and knob, every button with its press, held and
  long-hold jobs, every knob and every pad. The firmware's labels, its dispatch and the manual's tables all come from
  it. `tools/check_map.py` reads it at every build and fails when a rule of "one control, one job" is broken; it then
  breaks each rule on purpose in a copy and makes sure it would have noticed.
- **The audio interrupt** runs the engine and nothing else. The reverb goes to the second core only while there is
  sound in the room.
- **The keys are read in the 1 kHz timer interrupt** (`app_tick`), right after the key scan in that same interrupt,
  and sent to the engine from there. A slice or a pad is in the engine's queue within a millisecond, whatever the
  main loop is doing. That matters twice on an FM-1: a strip of the screen takes milliseconds to reach the LCD, and
  while no USB cable is in the platform tries to start USB once a second, which holds the main loop for 25 ms (the
  FM-1 emulator showed it: 28 ms once a second). A firmware that reads its keys in the main loop is late by up to
  that much, once a second, on battery.
- **The main loop** reads the buttons and the knobs, then draws. The screen is drawn in strips, each only when what
  it shows has changed, and the panel is read again between strips.
- **What it measures of itself**, on the last line of the screen: how long a key waited for its block of audio, the
  load, the longest the buttons and knobs went unread (when over 40 ms), and blocks that took too long.

## The chip

JieLi AC791N: two pi32v2 cores at 360 MHz, a single-precision float unit, 1 MiB of flash, about 464 KB of memory.

| | |
|---|---|
| Audio blocks | 128 frames (2.9 ms), half fm1-base's usual. A key waits at most one block for its sound to start being made |
| Timer | the 1 kHz tick reads the keys and sends them to the engine: at most 1 ms from the scan to the queue, and nothing in the main loop can add to it |
| Second core | the reverb, when the room is not empty; a unit whose second core fails plays on with one |
| Keys | velocity and pressure from fm1-base's touch library: twenty keys are sensed; the eight leftmost black keys carry the pads that want pressure, the three on the top row the pads that do not |
| Flash | the bank is 386 KB and stays in the flash; the app's area is the default one |
| Memory | the engine keeps about 265 KB: the tape loop's ring, the echo and room lines, the heads' caches |
| Load | on a desk computer the engine takes about 505 instructions a sample playing plainly and about 1,100 with every pad latched and the tape running; one core of the FM-1 has about 8,160 cycles a sample. The FM-1's own figure is the CPU number on its screen |

Held back for later: a larger app area for more breaks (`app_end`, up to about 820 KB), the 396 MHz clock, and sound
coming in over USB as something for the pads and the tape to work on.

## What is proven, and how

| Claim | Proof |
|---|---|
| One job a control, nothing idle | `tools/check_map.py`, at every build, with its own self-test |
| The playhead is where the sound is | `test/test_engine.py`: the output is compared with the break read at the reported position, in 3 ms windows: plain, played by hand, and with the ghost all in |
| The break never loses its place | the same tests: after keys, pads and the ghost, the break is where a plain run is |
| RESET is complete | after anything, the next bars are the same samples as a fresh start |
| Every setting does something, and no two the same thing | each setting is moved by itself and the change in the sound measured; no two changes are alike |
| The tape loop stays on the beat | measured over tempo changes |
| The keys' own queue does what the main loop's does | the same playing sent both ways gives the same samples; a burst from both in one block loses nothing |
| The firmware does what the table says | `app/tests/*.txt` in fm1-base's simulator: buttons, keys with velocity and pressure, knobs, scenes, a restart |

In the FM-1 emulator (fm1-emu 0.5.1, the package as built): it starts, plays and shows 12 % load at an emulated
240 MHz with the ghost at 25.

### Beside CHOPPAH

Both firmwares as they are handed out (CHOPPAH 1.6, PIKOVIBE 2.0), each in the same emulator at 240 MHz with MASTER
where the emulator leaves it, each playing its own Amen at 170 BPM: sixteen bars plain, sixteen with its generator
half up, sixteen with it all the way (CHOPPAH's CMPLX, PIKOVIBE's GHOST). `tools/emu_tap.js` takes the sound on its
way out of the page and measures it; nothing was judged by ear. The method checks itself: PIKOVIBE's plain break
measured through the emulator gives the bench's figures (`tools/compare.py`) to a tenth of a dB in every band, the
level and the peak both 2.3 dB lower (a plain gain: where the emulator leaves MASTER).

| | CHOPPAH, plain | half | all | PIKOVIBE, plain | half | all |
|---|---|---|---|---|---|---|
| Level, dBFS | -18.9 | -19.2 | -18.7 | -15.1 | -15.3 | -14.7 |
| Peak, dBFS | -3.3 | -3.3 | -3.3 | -5.2 | -5.0 | -3.6 |
| Peak over level, dB | 15.6 | 15.9 | 15.4 | 9.9 | 10.3 | 11.1 |
| Side against the middle, dB | -161 (mono) | -161 | -161 | -21.7 | -17.4 | -16.0 |
| Energy under 60 Hz, dB | -20.1 | -20.3 | -20.9 | -18.0 | -16.2 | -15.8 |
| 60 to 250 Hz | -3.8 | -4.3 | -3.9 | -4.0 | -4.0 | -3.9 |
| 250 Hz to 2 kHz | -3.8 | -3.5 | -3.7 | -4.7 | -4.6 | -4.3 |
| 2 to 6 kHz | -9.6 | -8.9 | -9.4 | -6.7 | -7.0 | -7.8 |
| above 6 kHz | -14.1 | -13.6 | -14.0 | -15.0 | -15.2 | -15.2 |
| 95 % of the energy lies under, Hz | 5233 | 5728 | 5286 | 5416 | 5243 | 5179 |
| Drum hits a bar | 10.3 | 10.4 | 10.0 | 10.7 | 11.8 | 12.2 |
| The level's shape, alike two bars later (1: it repeats) | 0.71 | 0.55 | 0.48 | 0.94 | 0.57 | 0.15 |

What it says:

- **Tone:** the same balance to about a dB from 60 Hz to 2 kHz. PIKOVIBE has 2 dB more under 60 Hz, about 3 dB more
  from 2 to 6 kHz and a dB less above. Both stop near 5.3 kHz, as both play 22 kHz recordings.
- **Level:** at the same MASTER, PIKOVIBE is 3.8 dB louder with peaks 1.9 dB lower. Neither clips.
- **The hits are flatter:** 9.9 dB of peak over level against 15.6. Part is the recording (Cyberworm's Amen is 13.6 as
  it lies in the bank; CHOPPAH's is the record), part is DRIVE, which starts at 20: at 0 the bench gives 12.0. It is
  a choice (the Pikocore's own sound is a saturated one) and a knob, and the one figure here that ears should settle.
- **Width:** CHOPPAH is mono to the last bit; PIKOVIBE is stereo, wider as the ghost plays more.
- **How much happens:** CHOPPAH's generator rearranges the break: as many hits, bars less alike. The ghost reaches
  further both ways: at 0 the break is the break (0.94), all the way up almost nothing comes back (0.15) and there
  are more hits a bar (the rolls).
- **What it costs:** while they played, the emulator ran CHOPPAH about 4.7 times as fast as an FM-1 and PIKOVIBE
  about 2.2 times (its status line, a reading each): about twice the work, for the float engine, stereo and the
  room. PIKOVIBE's own meter read 13 % then.

Not measured: a Pikocore XL (no recording of one was at hand), and what either feels like under the fingers.

Waiting for a real FM-1: the load and the key-to-sound time on the unit, the feel of the pressure, and ears.

## Back to the VIBE

The engine goes over whole. What differs:

| Part | Here | On the VIBE |
|---|---|---|
| Breaks | carried in the flash, prepared on a computer (`tools/prep_bank.py`: two bars, loudness, hits, kick / snare / hat) | loaded from the host as WAV (the challenge allows no samples in a firmware), so that preparation has to run inside the firmware when a file arrives; the heads then read PCM and need no cache |
| Keys | sixteen white, eleven black, pressure on eight | the same notes this edition takes over MIDI (36 to 51 the slices, 60 to 70 the pads), which is how an FM-1 under VIBE FM Link plays it; pressure from aftertouch where it is sent, the pad's tuned depth where it is not |
| Pages and knobs | five buttons, K1 to K4 | the VIBE's page control with the same table of settings |
| Buttons | `PV_BUTTONS` | a table of the VIBE's own controls, held to the same check |
| Second core | the reverb | one thread: `pv_verb` called in line |
| Tape loop | 120,000 bytes, 8 bits | more memory: longer, 16 bits |
| Screen | 240 x 240, in strips | the VIBE's display, and the FM-1's Link screen for the knobs |
| Decays | the engine's own maths | the same: it does not use the SDK's `vd_exp2`, which cannot make a long decay |
