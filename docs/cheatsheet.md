# PIKOVIBE on one page

A break machine you play with a ghost (after the Pikocore XL). Version 2.7 for the VIBE FM. The full manual:
[README](../README.md); every page, effect and scene: [the FM-1 edition's tables](../fm1/README.md#pages-k1-to-k4).

## Play

| | |
|---|---|
| PLAY / STOP | start (new dice), and stop with the tape / stop, the tape plays on alone; STOP again: it rests, everything let go |
| Pads, white keys | the sixteen slices |
| SHIFT + pads 1-11, black keys | the effect keys, while held |
| SHIFT + pad 12, K4, a pedal | FILL while held |
| SHIFT + pads 13-16, OCT - / + | the groove: A, B, C, D |
| A / B | kit / scene (on the beat) |
| DATA, ENTER | tempo, tap tempo |
| SHIFT + ENTER | SYNC: follow the host's tempo, or not |
| Encoders 1-4 | the page's four values; pushed (or clicked on the web player): as the scene has it, again: yours |
| An effect key held + 1-4 | its three settings; 4 is its LOCK (a twist right on, left off; click by click 25, 50, 75 %) |
| An effect key held + DATA | another effect on that key |
| Screen | tabs open pages; touch a slice, slide along; touch an effect; drag a value |

## Pages

| Page | Key | 1 | 2 | 3 | 4 |
|---|---|---|---|---|---|
| PLAY | RETURN | GHOST | DJ FILTER | DRIVE | GATE |
| GHOST | K3 | CUTS | ROLLS | WARPS | COLORS |
| DICE | K3 again | PATTERN | DRIFT | PHRASE | HUMAN |
| FEEL | K2 | SWING | AGE | WIDTH | TOUCH |
| SLICE | K1 | START | LENGTH | SNAP | TIME |
| TAPE | F1 | BARS | LEVEL | SPEED | FADE |
| FILL | K4 held | EVERY | CHANCE | SIZE | THEN |

◀ and ▶ step through them; HOME shows every control.

## Buttons

| | |
|---|---|
| REC | the tape: grab the last bars; again: a layer (at rest: play it); hold: wipe |
| K5 | let every lock go |
| K5 held | PLAIN: the ghost rests, your hands alone; again: back |
| K6 | KEEP: the last two bars go round, the ghost's and the rules' hits with them |
| K6 held | KEEP four bars, then eight, then two |
| RETURN held | the scene as saved |
| F2 | A/B: what plays is kept as A, you go on with B; each tap after it brings the other one back on the bar |
| F2 held | save the scene |
| K3 held | VARY: the two bars that play are rolled again, the rest of the pattern stays (F2: back) |
| F3 LIVE | the next two bars of the input become the LIVE kit |
| SHIFT + F3 | OVERDUB: two more bars over the LIVE kit |
| F4 PADS | pads: slices or effects |
| F5 DICE | new dice now |
| SHIFT + F5 | UNDO: the dice before, up to sixteen back |
| F6 THRU | the input through the effects and the tape |

## The ghost and the dice

GHOST (encoder 1 on PLAY) is how much it plays. On its page, CUTS is how often it jumps to another slice, ROLLS,
WARPS and COLORS how often it reaches for each kind of effect key. Every PLAY rolls a PATTERN (1 to 99); on the
DICE page turn PATTERN one click right to keep the one that plays, DRIFT says how fast it moves on. While none is kept
the ghost learns from you: where you jump, when, and which effect keys you use.

## Scenes

1 AMEN, 2 THINK, 3 HERO, 4 SCORPIO, 5 RJPASIN, 6 BUMP, 7 RUSH, 8 WARP, 9 SWUNG, 10 WIDE, 11 DUB, 12 MASH, 13 TAPE,
14 GLITCH, 15 HALF, 16 BLANK (yours to shape). B steps through them; on the stage click a name. Hold F2 to keep yours in
the one that plays; RETURN held brings it back as saved.

## Kits

The FM-1 edition's nine recorded kits, built in: AMEN, THINK, HERO, SCORPIO, RJPASIN, BUMP, FATED, KENSHIN,
APACHE, and LIVE. Another bank (`.pvb.wav`) dropped on the Playground or the plugin, added with **Media**, or on the
VIBE's card or stick (at the top or in `pikovibe/`) takes their place. A WAV loop dropped on the page becomes the
LIVE kit.

## The stage (Playground, plugin)

The whole instrument to click and touch: the kit's arrows (A), the grooves (SHIFT + pads 13-16), FILL (K4), the tempo
(DATA), the scenes by name (B), the slices (pads), the effect keys (hold; drag while held: an XY pad, sideways ENC 1, up
and down ENC 2; scroll while held to lock; its arrows: another of the forty-two effects), the pages
and the four values (drag, or click and scroll), and PLAY, TAPE, KEEP, DICE (SHIFT-click: UNDO), VARY, RESET (hold), UNLOCK (held:
PLAIN), A/B (held: save), LIVE, THRU. A line under the effect keys explains what you pressed last.
Press and slide along the scenes' names to read about each; it goes to the one you let go on.

## MIDI

Notes 36-51 the slices, 60-70 the effect keys. Out: every slice that starts as a drum on channel 10 (36 kick, 38 snare, 42 hat), START/STOP, the clock. In a DAW: thirty parameters, an Editor card a page. A DAW's or a MIDI clock's tempo, start and stop are followed (SHIFT + ENTER: SYNC off and on).

## The rear and the FM-1

GATE OUT: a sixteenth with every kick that plays; CV OUT: that kick's accent, 0-5 V. CLK IN: a clock of sixteenths
sets the tempo, PLAY starts on its next pulse, its bars pull the steps; taps a beat apart set the tempo too. An FM-1 under VIBE FM Link shows PIKOVIBE's
own FM-1 screen.
