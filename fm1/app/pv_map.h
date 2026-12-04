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
 *   PV_BUTTONS(X)   X(button, "NAME", press, while held, long hold, "what it does")     each an action of PV_ACTIONS
 *   PV_KNOBS(X)     X(knob, "NAME", kind of job, which, "what it does")
 *   PV_PADS(X)      X(pad, its page, "NAME", "TAG", "what it does", "what pressure adds")
 *
 * The same check holds the buttons to it: every button and every knob is listed once, no action is on two buttons,
 * no button is idle, and app.c handles each action in exactly one place.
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
    X(P_BREAK,      PG_TOP,     1, "BREAK",   PK_NAME,   0,  31,   0, "", "which break plays; a change lands on the next eighth note, with no gap") \
    X(P_PITCH,      PG_TOP,     2, "PITCH",   PK_ST,   -12,  12,   0, "", "the break's pitch in semitones") \
    \
    X(P_GHOST,      PG_PLAY,    0, "GHOST",   PK_PCT,    0, 100,  25, "", "how much the ghost plays the slices and pads for you") \
    X(P_FILTER,     PG_PLAY,    1, "DJ FILTER", PK_BI, -50,  50,   0, "", "left: low-pass, middle: off, right: high-pass") \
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

/* What a button can do. A button is in PV_BUTTONS once; an action is on one button only. */
#define PV_ACTIONS(X) \
    X(A_NONE) X(A_PLAY) X(A_TAPE) X(A_WIPE) X(A_TAP) X(A_LOCK) X(A_FILL) X(A_LATCH) X(A_UNLATCH) X(A_RESET) X(A_SAVE) \
    X(A_PG_PLAY) X(A_PG_GHOST) X(A_PG_FEEL) X(A_PG_SLICE) X(A_PG_TAPE) X(A_PITCH_DN) X(A_PITCH_UP)

/* The fourteen buttons (plat.h's B_*): what a press does, what holds for as long as the button is down, what a long
 * hold does (PV_HOLD_MS). A button with a "while held" job does its press job on release, and only when nothing was
 * done with it meanwhile (FX alone lets the latches go; FX with a pad latches the pad). */
#define PV_HOLD_MS 600
#define PV_BUTTONS(X) \
    X(B_PLAY,  "PLAY",  A_PLAY,     A_NONE,  A_NONE,  "Start and stop. Every start rolls new dice for the ghost") \
    X(B_REC,   "REC",   A_TAPE,     A_NONE,  A_WIPE,  "Tape: grab the last bars as a loop. Again: add a layer, again: the layer is done. Hold: wipe the loop") \
    X(B_SEL,   "SEL",   A_TAP,      A_NONE,  A_NONE,  "Tap tempo") \
    X(B_SEQ,   "SEQ",   A_LOCK,     A_NONE,  A_NONE,  "LOCK: the last two bars of cuts, the ghost's and yours, loop. Again: free") \
    X(B_ARP,   "ARP",   A_NONE,     A_FILL,  A_NONE,  "FILL: the ghost goes all in for as long as it is held") \
    X(B_FX,    "FX",    A_UNLATCH,  A_LATCH, A_NONE,  "Held, a pad's key latches that pad on or off. Tapped alone, every latch lets go") \
    X(B_HOME,  "HOME",  A_PG_PLAY,  A_NONE,  A_RESET, "PLAY page. Hold: RESET, back to the scene as saved: latches, lock, the ghost and every tail cleared, the bar starts again") \
    X(B_LFO,   "LFO",   A_PG_GHOST, A_NONE,  A_NONE,  "GHOST page") \
    X(B_ENV,   "ENV",   A_PG_FEEL,  A_NONE,  A_NONE,  "FEEL page") \
    X(B_EDIT,  "EDIT",  A_PG_SLICE, A_NONE,  A_NONE,  "SLICE page") \
    X(B_GLO,   "GLO",   A_PG_TAPE,  A_NONE,  A_NONE,  "TAPE page") \
    X(B_SAVE,  "SAVE",  A_NONE,     A_NONE,  A_SAVE,  "Hold: save the scene (the sound stops for a moment while the flash is written)") \
    X(B_OCTDN, "OCT-",  A_PITCH_DN, A_NONE,  A_NONE,  "PITCH down a semitone. With OCT+: back to 0") \
    X(B_OCTUP, "OCT+",  A_PITCH_UP, A_NONE,  A_NONE,  "PITCH up a semitone. With OCT-: back to 0")

/* The seven knobs (plat.h's EN_*): a PG_TOP setting, the scene, or one of the four settings of the page shown. */
#define KJ_PARAM 0     /* the setting named */
#define KJ_SCENE 1
#define KJ_SLOT  2     /* slot N of the page shown */
#define PV_KNOBS(X) \
    X(EN_SELECT, "SELECT",    KJ_PARAM, P_TEMPO, "TEMPO") \
    X(EN_ALGO,   "ALGORITHM", KJ_PARAM, P_BREAK, "BREAK: a change lands on the next eighth note") \
    X(EN_PRESET, "PRESETS",   KJ_SCENE, 0,       "SCENE 1 to 16: loads on the next bar, at once when stopped") \
    X(EN_K1,     "K1",        KJ_SLOT,  0,       "the first setting of the page shown") \
    X(EN_K2,     "K2",        KJ_SLOT,  1,       "the second") \
    X(EN_K3,     "K3",        KJ_SLOT,  2,       "the third") \
    X(EN_K4,     "K4",        KJ_SLOT,  3,       "the fourth")

/* the rest of the panel, for the manual */
#define PV_PANEL(X) \
    X("White keys (16)",  "Play slice 1 to 16 at once. Hold to repeat it, hold several to cycle them. Let go: the break carries on where it would have been") \
    X("Black keys (11)",  "The punch-in pads, for as long as they are held; the first eight answer pressure. Hold one and turn K1 to K4 to tune it") \
    X("MASTER",           "Volume")

/* the pads, left to right on the black keys; the first PV_PRESS_PADS are on keys that read pressure */
#define PV_PADS(X) \
    X(PAD_ROLL,    PG_ROLL,    "ROLL",    "ROL", "the current slice repeats",                          "faster") \
    X(PAD_DIVE,    PG_DIVE,    "DIVE",    "DIV", "the tape's pitch drops, still in time",              "deeper") \
    X(PAD_STOP,    PG_STOP,    "STOP",    "STP", "tape brake; lets go with a spin-up",                 "a harder brake") \
    X(PAD_SCRATCH, PG_SCRATCH, "SCRATCH", "SCR", "the record is pushed and pulled",                    "faster") \
    X(PAD_STRETCH, PG_STRETCH, "STRETCH", "STR", "grainy slow motion, down to a freeze",               "slower") \
    X(PAD_FILTER,  PG_FILTER,  "FILTER",  "FLT", "a resonant sweep",                                   "further") \
    X(PAD_CRUSH,   PG_CRUSH,   "CRUSH",   "CRU", "sample rate and bit depth fall",                     "lower") \
    X(PAD_COMB,    PG_COMB,    "COMB",    "CMB", "a tuned metallic ring",                              "more ring") \
    X(PAD_ECHO,    PG_ECHO,    "ECHO",    "ECH", "a throw into a tape echo that rings on",              "") \
    X(PAD_VERB,    PG_VERB,    "VERB",    "VRB", "a throw into a room",                                "") \
    X(PAD_REVERSE, PG_REVERSE, "REVERSE", "REV", "plays backwards, in time",                           "")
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
#define X(id, page, name, tag, what, press) id,
    PV_PADS(X)
#undef X
    PV_NPADS
};
enum {
#define X(id) id,
    PV_ACTIONS(X)
#undef X
    A_COUNT
};
