/* PIKOVIBE for the FM-1 - the sound engine: kits of drum loops (grooves A to D and a fill, each cut into slices), a
 * library of punch-in effects on eleven keys, a ghost that plays the same slices and keys, a way to keep what just
 * happened and a tape loop.
 * SPDX-License-Identifier: MIT - Copyright (c) 2026 Evan (ewlusky).
 *
 * Plain C with no FM-1 code in it: single-precision maths only (no `double`, no maths library, no 64-bit integers),
 * so the VIBE FM edition can take it whole. Two sides use it:
 *
 *   the main loop   writes settings (pv_val, in the units pv_map.h lists), sends events (pv_ev_*) and reads pv_ui
 *   the hands       a second sender (pv_hand_*) with a queue of its own, for keys read where nothing can hold them
 *                   up (on the FM-1: the 1 kHz timer interrupt). One writer a queue, one reader, no lock
 *   the audio side  pv_begin, pv_main, pv_verb, pv_end, once a block and in that order. pv_verb touches only the
 *                   reverb's own memory (its input is the block before's send), so a second core may run it while
 *                   the first runs pv_main. */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "pv_bank.h"
#include "pv_map.h"

#define PV_MAXBLOCK 256
#define PV_SCENES 16

/* a setting's place and range (pv_map.h); help, and an effect's press, are there only when built with PV_WITH_HELP
 * (nothing on the FM-1 reads them: 201 pointers at nothing were 0.8 KB of its flash) */
typedef struct {
    int8_t page, slot, kind;
    int16_t lo, hi, def;
    const char *name, *list;
#ifdef PV_WITH_HELP
    const char *help;
#endif
} pv_pinfo_t;
extern const pv_pinfo_t pv_pinfo[P_NGLOBAL];
extern const char *const pv_page_name[PG_COUNT];
/* an effect of the library, and its settings (name 0: it has no such setting) */
typedef struct {
    const char *name, *tag, *group, *what;
    uint8_t fam, gw, glo, ghi, gsh, x0, floor;
#ifdef PV_WITH_HELP
    const char *press;
#endif
} pv_fxinfo_t;
extern const pv_fxinfo_t pv_fx[FX_COUNT];
extern const pv_pinfo_t pv_fxp[FX_COUNT][3];

/* the settings in force, in display units; the main loop writes, the engine reads at each block. P_NGLOBAL of the
 * panel's, then every key's effect and its three settings (P_KEY, P_KEYP), then the keys' locks (P_LOCKS, P_ODDS) */
extern volatile int16_t pv_val[P_COUNT];
/* each black key's pressure, 0..127, or PV_NOPRESS when the key is not read (TOUCH off, or one of the top keys) */
#define PV_NOPRESS 255
extern volatile uint8_t pv_press[PV_NKEYS];

void pv_defaults(int16_t *v);            /* every setting's default, the keys' effects among them */
const pv_pinfo_t *pv_info(int id);       /* any setting's name and range as things stand: a key's setting is its effect's */
int pv_clamp(int id, int v);
int pv_param_at(int page, int slot);     /* the panel's setting on a page's knob, -1 none */
void pv_key_set(int16_t *v, int key, int fx);   /* in v, the key takes the effect, with the effect's own defaults */
void pv_fix(int16_t *v);                 /* a scene's numbers, each within its range */
/* a key's lock in v, 0..PV_LOCK_ON (pv_map.h): free, the three part locks, locked on */
int pv_lock_get(const volatile int16_t *v, int key);
void pv_lock_put(int16_t *v, int key, int level);
/* a part lock as things stand: bit b is set when the key's effect is on for beat b of the two bars (0: the key has no
 * part lock), and *beat is the beat they are at. For the screen: it reads the engine's clock without stopping it */
int pv_lock_beats(int key, int *beat);
/* scenes kept by 3.1 (68 numbers a scene), 3.2 or 3.3 (PV_COUNT_33): n rows of `from` numbers, one after another in
 * rows, become n rows of P_COUNT in the same memory (which has room for them). The panel's settings they did not have
 * take their defaults, the keys and the locks keep their places after them, a lock number they did not have is 0 */
void pv_scenes_grow(int16_t *rows, int n, int from);

void pv_init(const uint8_t *bank, float sr);
int pv_nbreaks(void);                    /* the bank's sections, every kit's in a row */
const pv_brk_t *pv_break(int i);
int pv_nkits(void);                      /* the bank's, and YOURS after them when there is one */
const pv_kit_t *pv_kit(int i);
int pv_nkits_bank(void);                 /* the bank's alone: kit pv_nkits_bank() is YOURS */
/* YOURS: a kit of one's own after the bank's (the FM-1 keeps one in its flash: pv_user.h). bank: a PVB2 bank of one
 * kit; piece(q): the 512 bytes of its q-th piece (its sections' adpcm_off are pieces x 512, and q runs on past the
 * last as the reader likes: piece() takes it round). 0: none. Taken at the next block's start; pv_user_now() is 1
 * once it is, and from then on nothing reads what was given before. Main loop. */
void pv_user(const uint8_t *bank, const uint8_t *(*piece)(uint32_t q));
int pv_user_now(void);
extern const int16_t pv_ima_step[89];    /* the bank's coding: IMA ADPCM's steps (the reader's, and RESAMPLE's coder's) */
/* the tape's loop as it stands, for RESAMPLE: 0 = there is one (playing, or taking a layer) */
typedef struct {
    const uint8_t *buf;                  /* mu-law, a byte a sample */
    const int16_t *mu;                   /* a byte's 16-bit value */
    int32_t size, org, len, beats;       /* the buffer's size; the loop: len samples from org (round the buffer), beats */
    int32_t bar0;                        /* the loop's sample where a bar began */
    float rate;                          /* its samples a second */
} pv_tape_t;
int pv_tape_get(pv_tape_t *t);
/* the loop kept outside the engine, and brought back (at rest: silent until PLAY or REC). No block runs meanwhile, or the
 * audio side calls. keep: its bytes (mu-law), written to `to` from its beginning; 0 = none, or more than cap. bring: 0 = in */
#define PV_TAPE_MAX 120000
typedef struct { int32_t len, beats, bar0, top, div; } pv_loop_t;   /* its samples and beats; where in it a bar and the
                                                                    * break's two bars began; how coarse it is */
int pv_tape_keep(pv_loop_t *h, uint8_t *to, int cap);
int pv_tape_bring(const pv_loop_t *h, const uint8_t *from);
float pv_speaker_trim(void);             /* the groove or fill that plays: its trim on the FM-1's built-in speaker,
                                          * as a gain (spk_voice.h) */

/* events, from the main loop */
void pv_ev_play(int on);
void pv_ev_key(int slice, int down, int vel);    /* a white key, 0..15; vel 1..127 */
void pv_ev_pad(int key, int down);       /* a black key, 0..10: its effect for as long as it is down */
void pv_ev_keep(void);                   /* KEEP: the last two (four, eight) bars go round; toggles */
void pv_ev_keep_bars(int i);             /* KEEP so many bars, i 0..2: two, four, eight; those up to KEEP's press, and on */
void pv_ev_plain(int on);                /* PLAIN: the ghost quiet and KEEP let go, the knobs as they are; 0: the ghost back */
void pv_ev_bar(void);                    /* a MIDI clock's bar line: the steps are pulled towards it */
void pv_clock(float bpm);                /* a MIDI clock's tempo, finer than TEMPO's; 0: none, TEMPO rules */
void pv_ev_fill(int on);                 /* FILL: the kit's fill, from the next step to the bar line and for as long as it is on */
void pv_ev_tape(void);                   /* REC: grab, or add a layer; at rest: play again */
void pv_ev_wipe(void);
void pv_ev_rest(int echo);               /* a STOP that means the tape's loop too: out, and standing, until PLAY or REC.
                                          * echo: the echo's tape as well, which can ring on for a minute, is wiped */
void pv_ev_scene(const int16_t *v, int now);   /* v[P_COUNT] stays valid; loads on the next bar, or at once */
int pv_scene_pending(void);                    /* 1 while a scene waits for the bar (pv_val is still the old one's) */
int pv_vary_pending(void);                     /* 1 while a VARY waits for the bar, or for KEEP to let go */
void pv_ev_reset(const int16_t *v);      /* back to v at once: the keys, KEEP, the ghost, tails and all */
/* the same two from the hands: they do what pv_ev_key and pv_ev_pad do */
void pv_hand_key(int slice, int down, int vel);
void pv_hand_pad(int key, int down);

/* the audio side */
void pv_input(const float *in, float gain);   /* in[n] for the next pv_main(n): played through the colours, the echo, the
                                               * room and onto the tape, as the break is (the VIBE's THRU); 0: none */
void pv_begin(int n);
void pv_main(int n);
void pv_verb(int n);
int pv_verb_busy(void);                  /* 0: the room is empty and pv_verb costs next to nothing */
void pv_end(float *l, float *r, int n);  /* the block, about -1..1 */
#ifndef __wasm__
/* (the FM-1's and the host's builds, not the VIBE's) where a block's work goes, for the FM-1's readout (app.c app_log):
 * called, when set, as the heads end (1) and the colours (2), and at each slice started (10), step (11) and piece of
 * ADPCM decoded (12). The audio side calls it */
extern void (*pv_prof)(int at);
#endif

/* what the screen and the lights show; written by the audio side */
enum { PV_TAPE_EMPTY, PV_TAPE_WAIT, PV_TAPE_PLAY, PV_TAPE_ADD };
enum { PV_ACT_NONE, PV_ACT_CUT, PV_ACT_TUNNEL };
#define PV_DICE_CUT 1u
#define PV_DICE_REST 2u
typedef struct {
    uint8_t run, keep, fill, tape;
    uint8_t tape_rest;                   /* the tape's loop rests (tape says PLAY then): it is there and silent */
    uint8_t plain;                       /* PLAIN: the ghost is quiet */
    uint8_t keep_step;                   /* the step of the kept bars that plays, 0..63 */
    uint8_t keep_bars;                   /* how many bars KEEP holds: 2, 4 or 8 */
    uint8_t brk;                         /* the section sounding, as its place in the bank */
    uint8_t kit, sect;                   /* the kit and the groove in force (a fill plays over the groove) */
    int8_t slice;                        /* the slice sounding, -1 none */
    int8_t base_slice;                   /* the slice the break is at underneath */
    int8_t ghost_slice;                  /* the slice the ghost cut to, -1 none */
    int8_t key_slice;                    /* the slice a held white key plays, -1 none */
    uint8_t step;                        /* 0..15 in the two bars */
    uint8_t beat;                        /* 1 on the first half of every beat */
    uint8_t tape_div;                    /* the tape's rate is the output's divided by this */
    uint8_t dice;                        /* this step, a rule: PV_DICE_CUT played another slice or section than the groove's
                                          * own, PV_DICE_REST let the sound run on; rat: it plays the step this many times */
    uint8_t rat;
    uint16_t pads_on;                    /* bit k: black key k's effect sounds (held, locked or the ghost's) */
    uint16_t pads_ghost;                 /* bit k: the ghost holds it */
    uint16_t head;                       /* where the sound is read from, 0..65535 of the two bars */
    uint16_t base;                       /* where the kit is underneath */
    uint16_t tape_pos;                   /* 0..65535 of the loop */
    uint16_t peak;                       /* the output's peak this block, 0..1000 */
    uint16_t scene_gen;                  /* goes up when the engine loaded a scene into pv_val */
    uint32_t steps;                      /* steps since PLAY */
    uint32_t head_fine;                  /* the head in 256ths of a source sample (the tests check the sound against it) */
    uint32_t decodes;                    /* 1024-sample pieces decoded since the start */
} pv_ui_t;
extern volatile pv_ui_t pv_ui;

/* The dice of everything that plays by chance. With PATTERN at 0 they are the seed given here (the app rolls one at
 * each PLAY: pv_pattern_seed of a number 1 to 99, so that what plays always has a number PATTERN can name); with
 * PATTERN at n they are pv_pattern_seed(n), whatever was rolled. PLAY and RESET start them from the top again. */
void pv_seed(uint32_t s);
uint32_t pv_pattern_seed(int n);
/* The dice as they stand, to keep and to bring back (A/B, NEW): the seed PLAY rolled, and how often DRIFT (or VARY)
 * has rolled each part of the phrase and each key's part lock again. */
typedef struct {
    uint32_t rolled;
    uint8_t dv[8], lkv[PV_NKEYS];
} pv_dice_t;
void pv_dice_get(pv_dice_t *d);
/* The same, or the dice on their way to the next bar when there are some: then it gives the PATTERN that comes with
 * them (-1: none does, or no dice are on their way) */
int pv_dice_next(pv_dice_t *d);
/* These dice from the next bar on (at once when stopped), with a scene on its way if there is one; pattern >= 0: and
 * PATTERN at that number with them. The ghost takes them at that bar, as if the two bars had begun with them. */
void pv_ev_dice(const pv_dice_t *d, int pattern);
/* VARY: at the next bar, the two bars of the phrase in play and every key's part lock are rolled again (the rest of
 * the phrase stays), and the ghost takes them at once */
void pv_ev_vary(void);
void pv_ev_idle(int on);                       /* 1: the ghost plays at 60 at least (the app: a minute untouched) */
