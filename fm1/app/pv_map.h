/* PIKOVIBE for the FM-1 - the control map.
 * SPDX-License-Identifier: MIT - Copyright (c) 2026 Evan (ewlusky).
 *
 * One line a setting: the page it is on, the knob, its name, its range, what it does. The firmware's labels, the
 * engine's settings, the manual (fm1/README.md's tables) and tools/check_map.py all come from this file, so a setting
 * can only ever be on one control: the check fails the build when a setting is listed twice, when two settings share
 * a knob on a page, when two knobs of a page share a name, or when the engine never reads one.
 *
 *   PV_PARAMS(X)    X(id, page, slot, "NAME", kind, lo, hi, default, "list|of|names", "what it does")
 *   PV_PAGES(X)     X(page, "NAME", "the button or key that shows it")
 *   PV_CONTROLS(X)  X("control", "its job")            the controls that are not K1..K4
 */
#pragma once

/* how a value reads on the screen */
#define PK_NUM  0   /* a whole number, lo..hi */
#define PK_PCT  1   /* 0..100 */
#define PK_BI   2   /* -50..+50, 0 in the middle */
#define PK_LIST 3   /* one of the names */
#define PK_BPM  4
#define PK_ST   5   /* semitones, signed */
#define PK_NAME 6   /* a break's name, from the bank */
#define PK_NOTE 7   /* a note, as a MIDI number */

#define PV_PAGES(X) \
    X(PG_TOP,     "ALWAYS",  "every page") \
    X(PG_PLAY,    "PLAY",    "HOME") \
    X(PG_GHOST,   "GHOST",   "LFO") \
    X(PG_FEEL,    "FEEL",    "ENV") \
    X(PG_SLICE,   "SLICE",   "EDIT") \
    X(PG_TAPE,    "TAPE",    "GLO") \
    X(PG_ROLL,    "ROLL",    "pad 1 held") \
    X(PG_DIVE,    "DIVE",    "pad 2 held") \
    X(PG_STOP,    "STOP",    "pad 3 held") \
    X(PG_SCRATCH, "SCRATCH", "pad 4 held") \
    X(PG_STRETCH, "STRETCH", "pad 5 held") \
    X(PG_FILTER,  "FILTER",  "pad 6 held") \
    X(PG_CRUSH,   "CRUSH",   "pad 7 held") \
    X(PG_COMB,    "COMB",    "pad 8 held") \
    X(PG_ECHO,    "ECHO",    "pad 9 held") \
    X(PG_VERB,    "VERB",    "pad 10 held") \
    X(PG_REVERSE, "REVERSE", "pad 11 held")

/* PG_TOP's slots are the three named knobs and the octave buttons: 0 SELECT, 1 ALGORITHM, 2 OCT- / OCT+ */
#define PV_PARAMS(X) \
    X(P_TEMPO,      PG_TOP,     0, "TEMPO",   PK_BPM,   60, 300, 165, "", "beats a minute") \
    X(P_BREAK,      PG_TOP,     1, "BREAK",   PK_NAME,   0,  31,   0, "", "which break plays; the change lands on the next beat") \
    X(P_PITCH,      PG_TOP,     2, "PITCH",   PK_ST,   -12,  12,   0, "", "the break's pitch in semitones") \
    \
    X(P_GHOST,      PG_PLAY,    0, "GHOST",   PK_PCT,    0, 100,  25, "", "how much the ghost plays the slices and pads for you") \
    X(P_FILTER,     PG_PLAY,    1, "FILTER",  PK_BI,   -50,  50,   0, "", "left: low-pass, middle: off, right: high-pass") \
    X(P_DRIVE,      PG_PLAY,    2, "DRIVE",   PK_PCT,    0, 100,  20, "", "clean, then saturated, then folded") \
    X(P_GATE,       PG_PLAY,    3, "GATE",    PK_PCT,    5, 100, 100, "", "how much of each slice sounds") \
    \
    X(P_CUTS,       PG_GHOST,   0, "CUTS",    PK_PCT,    0, 100,  60, "", "how often the ghost jumps to another slice") \
    X(P_ROLLS,      PG_GHOST,   1, "ROLLS",   PK_PCT,    0, 100,  50, "", "how often it rolls") \
    X(P_WARPS,      PG_GHOST,   2, "WARPS",   PK_PCT,    0, 100,  35, "", "how often it dives, stops, scratches, stretches or reverses the tape") \
    X(P_COLORS,     PG_GHOST,   3, "COLORS",  PK_PCT,    0, 100,  35, "", "how often it reaches for filter, crush, comb, echo or reverb") \
    \
    X(P_SWING,      PG_FEEL,    0, "SWING",   PK_PCT,    0, 100,   0, "", "pushes every second eighth note late") \
    X(P_AGE,        PG_FEEL,    1, "AGE",     PK_PCT,    0, 100,  10, "", "tape wow, hiss and dullness") \
    X(P_WIDTH,      PG_FEEL,    2, "WIDTH",   PK_PCT,    0, 100,  50, "", "how far the slices spread across the stereo field") \
    X(P_TOUCH,      PG_FEEL,    3, "TOUCH",   PK_LIST,   0,   3,   2, "OFF|LIGHT|NORMAL|FIRM", "how the keys answer velocity and pressure") \
    \
    X(P_START,      PG_SLICE,   0, "START",   PK_NUM,    1,  16,   1, "", "which slice is step 1") \
    X(P_LENGTH,     PG_SLICE,   1, "LENGTH",  PK_NUM,    1,  16,  16, "", "how many steps the break loops over") \
    X(P_SNAP,       PG_SLICE,   2, "SNAP",    PK_PCT,    0, 100, 100, "", "slices start on the even grid (0) or on the drum hits (100)") \
    X(P_TIME,       PG_SLICE,   3, "TIME",    PK_LIST,   0,   1,   0, "TAPE|GRAIN", "TAPE: pitch follows tempo. GRAIN: pitch stays") \
    \
    X(P_BARS,       PG_TAPE,    0, "BARS",    PK_LIST,   0,   2,   1, "1|2|4", "how many bars REC grabs") \
    X(P_TLEVEL,     PG_TAPE,    1, "LEVEL",   PK_PCT,    0, 100,  80, "", "the tape loop's volume") \
    X(P_TSPEED,     PG_TAPE,    2, "SPEED",   PK_LIST,   0,   3,   1, "HALF|NORMAL|DOUBLE|REVERSE", "the tape loop's speed") \
    X(P_TFADE,      PG_TAPE,    3, "FADE",    PK_PCT,    0, 100,   0, "", "how much the old layers fade when a new one is added") \
    \
    X(P_ROLL_RATE,  PG_ROLL,    0, "RATE",    PK_LIST,   0,   8,   2, "1/8|1/8T|1/16|1/16T|1/32|1/32T|1/64|1/64T|1/128", "how fast it repeats; pressure makes it faster") \
    X(P_ROLL_BEND,  PG_ROLL,    1, "BEND",    PK_BI,   -50,  50,   0, "", "each repeat lower (left) or higher (right)") \
    X(P_ROLL_RAMP,  PG_ROLL,    2, "RAMP",    PK_BI,   -50,  50,   0, "", "each repeat quieter (left) or a swell from quiet (right)") \
    X(P_ROLL_SWEEP, PG_ROLL,    3, "SWEEP",   PK_PCT,    0, 100,   0, "", "each repeat duller") \
    \
    X(P_DIVE_DEPTH, PG_DIVE,    0, "DEPTH",   PK_NUM,    1,  24,  12, "", "how many semitones the tape drops at full pressure") \
    X(P_DIVE_GLIDE, PG_DIVE,    1, "GLIDE",   PK_PCT,    0, 100,  30, "", "how slowly it gets there") \
    \
    X(P_STOP_BRAKE, PG_STOP,    0, "BRAKE",   PK_PCT,    0, 100,  40, "", "how long the tape takes to stop; pressure brakes harder") \
    X(P_STOP_SPIN,  PG_STOP,    1, "SPIN-UP", PK_PCT,    0, 100,  20, "", "how long it takes to come back") \
    \
    X(P_SCR_RATE,   PG_SCRATCH, 0, "RATE",    PK_LIST,   0,   5,   1, "1/4|1/8|1/8T|1/16|1/16T|1/32", "one push and pull lasts this long; pressure makes it faster") \
    X(P_SCR_REACH,  PG_SCRATCH, 1, "REACH",   PK_PCT,    0, 100,  50, "", "how far the record moves") \
    X(P_SCR_EDGE,   PG_SCRATCH, 2, "EDGE",    PK_PCT,    0, 100,   0, "", "smooth, or chopped as with a crossfader") \
    \
    X(P_STR_AMOUNT, PG_STRETCH, 0, "AMOUNT",  PK_PCT,    0, 100,  50, "", "how slow; full pressure freezes") \
    X(P_STR_GRAIN,  PG_STRETCH, 1, "GRAIN",   PK_PCT,    0, 100,  40, "", "the grains' size") \
    X(P_STR_SPRAY,  PG_STRETCH, 2, "SPRAY",   PK_PCT,    0, 100,  10, "", "how far the grains scatter") \
    \
    X(P_FLT_TARGET, PG_FILTER,  0, "TARGET",  PK_BI,   -50,  50, -35, "", "where the sweep ends: low (left) or high (right)") \
    X(P_FLT_PEAK,   PG_FILTER,  1, "PEAK",    PK_PCT,    0, 100,  60, "", "the resonance") \
    \
    X(P_CR_RATE,    PG_CRUSH,   0, "RATE",    PK_PCT,    0, 100,  60, "", "how far the sample rate falls") \
    X(P_CR_BITS,    PG_CRUSH,   1, "BITS",    PK_PCT,    0, 100,  30, "", "how far the bit depth falls") \
    \
    X(P_CB_NOTE,    PG_COMB,    0, "NOTE",    PK_NOTE,  28,  76,  45, "", "the note it rings at") \
    X(P_CB_RING,    PG_COMB,    1, "RING",    PK_PCT,    0, 100,  70, "", "how long it rings") \
    X(P_CB_SPREAD,  PG_COMB,    2, "SPREAD",  PK_PCT,    0, 100,  30, "", "left and right tuned apart") \
    \
    X(P_EC_TIME,    PG_ECHO,    0, "TIME",    PK_LIST,   0,   4,   3, "1/16|1/8T|1/8|3/16|1/4", "the time between repeats") \
    X(P_EC_REPEATS, PG_ECHO,    1, "REPEATS", PK_PCT,    0, 100,  55, "", "how long it goes on") \
    X(P_EC_TONE,    PG_ECHO,    2, "TONE",    PK_BI,   -50,  50, -15, "", "each repeat darker (left) or thinner (right)") \
    X(P_EC_WOBBLE,  PG_ECHO,    3, "WOBBLE",  PK_PCT,    0, 100,  20, "", "tape flutter on the repeats") \
    \
    X(P_VB_SIZE,    PG_VERB,    0, "SIZE",    PK_PCT,    0, 100,  55, "", "the room's size") \
    X(P_VB_DAMP,    PG_VERB,    1, "DAMP",    PK_PCT,    0, 100,  50, "", "how fast the highs die") \
    X(P_VB_GATED,   PG_VERB,    2, "GATED",   PK_LIST,   0,   1,   0, "OFF|ON", "the room is cut off after each hit")

/* everything that is not K1..K4, in the manual's order */
#define PV_CONTROLS(X) \
    X("White keys (16)",  "Play slice 1 to 16 at once. Hold to repeat it, hold several to cycle them. Let go: the break carries on where it would have been") \
    X("Black keys (11)",  "The punch-in pads, for as long as they are held. Hold one and turn K1 to K4 to tune it") \
    X("PLAY",             "Start and stop") \
    X("REC",              "Tape: grab the last bars as a loop. Again: add a layer. Hold: wipe it") \
    X("SELECT knob",      "TEMPO") \
    X("SEL",              "Tap tempo") \
    X("ALGORITHM knob",   "BREAK") \
    X("PRESETS knob",     "Scene: loads on the next bar") \
    X("SAVE (hold)",      "Save the scene") \
    X("OCT- and OCT+",    "PITCH down and up a semitone. Both together: back to 0") \
    X("FX (hold) + pad",  "Latch that pad on or off. FX alone lets every latch go") \
    X("SEQ",              "LOCK: loop the last two bars of cuts, the ghost's and yours. Again: free") \
    X("ARP (hold)",       "FILL: the ghost goes all in until you let go") \
    X("HOME",             "PLAY page. Hold: RESET to the scene as saved") \
    X("LFO",              "GHOST page") \
    X("ENV",              "FEEL page") \
    X("EDIT",             "SLICE page") \
    X("GLO",              "TAPE page") \
    X("MASTER",           "Volume")

/* the pads, left to right on the black keys; the first PV_PRESS_PADS are on keys that read pressure */
#define PV_PADS(X) \
    X(PAD_ROLL,    PG_ROLL,    "ROLL",    "the current slice repeats",                          "faster") \
    X(PAD_DIVE,    PG_DIVE,    "DIVE",    "the tape's pitch drops, still in time",              "deeper") \
    X(PAD_STOP,    PG_STOP,    "STOP",    "tape brake; lets go with a spin-up",                 "a harder brake") \
    X(PAD_SCRATCH, PG_SCRATCH, "SCRATCH", "the record is pushed and pulled",                    "faster") \
    X(PAD_STRETCH, PG_STRETCH, "STRETCH", "grainy slow motion, down to a freeze",               "slower") \
    X(PAD_FILTER,  PG_FILTER,  "FILTER",  "a resonant sweep",                                   "further") \
    X(PAD_CRUSH,   PG_CRUSH,   "CRUSH",   "sample rate and bit depth fall",                     "lower") \
    X(PAD_COMB,    PG_COMB,    "COMB",    "a tuned metallic ring",                              "more ring") \
    X(PAD_ECHO,    PG_ECHO,    "ECHO",    "throws the sound into a tape echo; the tail rings on", "") \
    X(PAD_VERB,    PG_VERB,    "VERB",    "throws the sound into a room",                       "") \
    X(PAD_REVERSE, PG_REVERSE, "REVERSE", "plays backwards, in time",                           "")
#define PV_PRESS_PADS 8

enum {
#define X(id, name, button) id,
    PV_PAGES(X)
#undef X
    PG_COUNT
};
enum {
#define X(id, page, slot, name, kind, lo, hi, def, list, help) id,
    PV_PARAMS(X)
#undef X
    P_COUNT
};
enum {
#define X(id, page, name, what, press) id,
    PV_PADS(X)
#undef X
    PV_NPADS
};
