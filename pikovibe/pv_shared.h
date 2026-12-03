/* PIKOVIBE – shared declarations between the control flow (events, draw, loading) and the audio flow (the engine).
 * SPDX-License-Identifier: MIT – Copyright (c) 2026 Evan (ewlusky). Engine behaviour after pikocore (MIT, (c) 2023 Zack Scholl).
 *
 * Two flows (README "Two flows"): every value below says who writes it. A value of 32 bits written by ONE flow only is
 * safe as it is; bigger hand-overs go through the command ring (control -> audio) or the slot hand-shake. */
#ifndef PV_SHARED_H
#define PV_SHARED_H
#include "vibe.h"
void *memset(void *d, int c, size_t n);           /* the SDK brings them (no libc here) */
void *memcpy(void *d, const void *s, size_t n);

/* ---- samples ------------------------------------------------------------------------------------------------- */
#define PV_RATE        33000          /* the Pikocore's own rate: every sample is kept at 33 kHz, mono (as its loader does) */
#define PV_SLOTS       16             /* 0..3 the built-in synthesized breaks, 4..15 WAVs loaded from the host's media */
#define PV_BUILTIN     4
#define PV_SLOT_FRAMES (1 << 19)      /* 15.9 s at 33 kHz */
#define PV_OVERVIEW    448            /* waveform columns for the display */
#define PV_CUTS        256            /* auto-cut: a cut point per sixteenth (two per slice) */

typedef struct {
  volatile int32_t valid;             /* control writes: 1 = the audio may play it. 0 = the control is (re)filling it */
  volatile int32_t len;               /* frames (control) */
  volatile int32_t beats;             /* slices = eighth notes (control) */
  volatile int32_t bpm_x100;          /* the tempo the sample was played at (control) */
  volatile int32_t cuts;              /* how many cut points pv_cuts holds for it (control; 0 = none: the plain grid) */
  char name[40];                      /* control only */
  uint8_t ov_hi[PV_OVERVIEW], ov_lo[PV_OVERVIEW];   /* control only (draw) */
} pv_slot;

#define PV_BENCH PV_SLOTS             /* (1.1.3) one more, never valid and never played: a WAV is made ready there, and the slot it is meant for plays on meanwhile */
extern int16_t pv_pool[PV_SLOTS + 1][PV_SLOT_FRAMES];
extern pv_slot pv_slots[PV_SLOTS + 1];
extern int32_t pv_cuts[PV_SLOTS + 1][PV_CUTS];        /* control writes them while the slot is not valid; the audio reads */
void pv_autocut(int slot);                            /* control flow: finds the hits and fills pv_cuts (pv_cut.c) */
int  pv_trim_start(int slot, int len);                /* control flow: leading silence off; returns the new length */
float pv_grid_score(int slot, int len, int quarters); /* control flow: how well the hits sit on a grid of that many beats */

/* ---- parameters (vibe_params): the DAW automates them, the encoders turn them --------------------------------- */
enum {
  P_SAMPLE, P_BREAK, P_TEMPO, P_VOLUME,          /* K1 BREAK  – selector 1 A/B and 8 B/A */
  P_FILTER, P_STRETCH, P_GATE, P_GATEPROB,       /* K2 TONE   – selector 2 and 3 */
  P_JUMP, P_RETRIG, P_TUNNEL, P_REVERSE,         /* K3 CHAOS  – selector 4 and 5 */
  P_LOFI, P_SLICES, P_LEVEL, P_MIDIOUT,          /* extras of this port (K2 again: LOFI; K6 again: SETUP) */
  P_SEQREC, P_SEQPLAY, P_HALF, P_LOCK, P_DIR,    /* K6 SEQ and the soft keys */
  /* ---- 1.0: everything below is new; the order above is 0.9's and stays (saved states, automation) ---- */
  P_CUT,                                         /* GRID / HITS: slices on the grid or on the hits found in the audio */
  P_TAPE_LEN, P_TAPE_FB, P_TAPE_WEAR, P_TAPE_LEVEL,   /* K4 TAPE */
  P_INPUT, P_IN_GAIN, P_TAPE_SRC, P_TAPE_SPEED,       /* K4 again: INPUT */
  P_ECHO_FB, P_ECHO_TIME, P_FX_RESO, P_FX_SWEEP,      /* K5 FX */
  P_LINK_PIC, P_IN_TYPE, P_PEDAL, P_MUTE_BREAK,       /* SETUP, and the TAPE page's BREAK key */
  P_COUNT
};

/* ---- the punch-in effects (K5 FX; pad n, the upper keys, a cell on the touch screen) ---------------------------- */
enum { FX_LOOP4, FX_LOOP8, FX_LOOP16, FX_LOOP32, FX_TRIPLET, FX_STUTTER, FX_REVERSE, FX_SCRATCH,
       FX_STOP, FX_HALF, FX_DOUBLE, FX_GATE, FX_LOWPASS, FX_HIPASS, FX_CRUSH, FX_ECHO, FX_COUNT };
extern volatile uint32_t pv_fx_bits;                  /* control: bit i = effect i is on (held or latched) */
extern volatile int32_t  pv_fx_src;                   /* control: the time effect in charge (the last one pressed), -1 = none */

/* ---- control -> audio --------------------------------------------------------------------------------------- */
enum { C_RESTART = 1, C_START, C_STOP, C_TOGGLE, C_SEQ_CLEAR, C_SEQ_SET, C_SEQ_LEN, C_SEQ_ADD, C_SEQ_DEL,
       C_CLOCK, C_TAP,
       C_TAPE_REC,        /* a: 0 = stop (or close the first loop), 1 = one pass, 2 = until stopped */
       C_TAPE_ERASE, C_TAPE_UNDO,
       C_TAPE_REBAR,      /* a: 1 = the loop counts as more bars, 0 = as fewer: the tempo follows */
       C_ALIGN,           /* the next slice is the one the clock is at (once): a tape that became a sample plays on where it was */
       C_TAPE_GRAB };     /* a: 0 = keep what was just played (the audio closes the seam) · 1 = the control has laid it on the other tape: swap · 2 = let it be */
typedef struct { uint8_t cmd, a, b, pad_; } pv_cmd;
void pv_send(int cmd, int a, int b);                  /* control flow only */

extern volatile uint32_t pv_held;                     /* control: bit i = slice button i held (pads, keys, notes) */
extern volatile int32_t  pv_stutter;                  /* control: F4 held = retrigger now */
extern volatile int32_t  pv_dist_src;                 /* control: 0 = VOLUME sets the fold, 1 = BREAK sets it (the last one turned) */
extern volatile float    pv_clk_bpm;                  /* control: tempo of CLK IN pulses (0 = none) */
extern volatile int32_t  pv_tape_mute;                /* control: 1 = the tape is not heard (it keeps turning) */
extern volatile int32_t  pv_rt_latency;               /* control: frames from the output to the input and back (0 = unknown) */
extern volatile int32_t  pv_in_latency;               /* control: frames from the input jack to us (0 = unknown) */

/* ---- audio -> control (the display) ------------------------------------------------------------------------- */
typedef struct {
  volatile int32_t slot, beat, beats, frame, len, retrig, retrig_n, stretch, muted, paused, clock_src, seq_len,
                   seq_pos, seq_rec, seq_play, dir, beat_total, button_on, button_on2, gate;
  volatile float bpm, peak;
  volatile uint32_t blocks;                           /* audio blocks finished: the slot hand-shake counts on it */
  uint8_t seq[128];                                   /* the sequencer's steps (audio writes, control reads) */
  /* the tape (pv_tape.c) */
  volatile int32_t tape_buf, tape_has, tape_rec, tape_len, tape_e8, tape_erasing, tape_other, tape_off;
  volatile float tape_pos, tape_bpm, tape_peak, in_peak;
  volatile uint32_t tape_gen;                         /* +1 whenever the tape's content changed (the overview follows) */
  volatile float req_bpm;                             /* a first loop closed by hand: the tempo it asks for … */
  volatile uint32_t req_gen;                          /* … +1 each time (the control sets the TEMPO parameter) */
  /* GRAB: the tape always listens (1.1) */
  volatile int32_t grab;                              /* 0 = it listens · 1 = GRAB pressed: the seam is being closed · 2 = it stands still: the control lays it on the tape */
  volatile int32_t grab_fill, grab_len, grab_e8;      /* frames of what was just played that are there · of how many GRAB would take · the eighths that would be */
  volatile float grab_pos;                            /* where the head is on the tape GRAB would make (0..1) */
} pv_state_t;
extern pv_state_t pv_st;
enum { CLK_INT, CLK_DAW, CLK_EXT };
enum { TR_OFF, TR_PASS, TR_HOLD, TR_FIRST, TR_CLOSING };   /* pv_st.tape_rec: one pass · until stopped · the first loop, by hand · … to its bar line */

void pv_engine_init(float host_rate);
void pv_engine_audio(const float *in, float *l, float *r, int frames);
enum { RUN_PLAY = 1, RUN_INTERNAL = 2, RUN_BREAK = 4 };   /* the transport runs · the clock is our own · the break is heard */

/* ---- the effects and the tape (audio flow; called by the engine) ---------------------------------------------- */
#define PV_TAPE_MAX 1280000                           /* 8 bars at 50 BPM, at 33 kHz */
void pv_fx_init(float sr);
void pv_fx_block(int unit, float *buf, int frames, const int32_t *e8, const float *fr, float spe, int src, uint32_t bits);
void pv_tape_init(float sr);
void pv_tape_cmd(int cmd, int a, float bpm, float bpm_wish, int flags);   /* audio flow: C_TAPE_* (flags: RUN_*) */
int  pv_tape_take_restart(float *bpm);                /* audio flow: 1 = a first loop was closed: start the clock at its top, at this tempo */
void pv_mix(const float *in, float *eng, const int32_t *e8, const float *fr, int flags, float bpm, float *l, float *r, int frames);
int16_t *pv_tape_data(int which);                     /* control: the overview, the bounce, the copy for UNDO (see pv_tape.c) */
#define PV_GRAB_MIN 8250                              /* a quarter of a second: less than that is nothing to grab … */
static inline int pv_grab_min(int len) { return len > 0 && len < PV_GRAB_MIN ? len : PV_GRAB_MIN; }   /* … unless the loop is shorter still: then once round it */
float pv_tape_grab_mix(void);                         /* control, while pv_st.grab == 2: what was grabbed onto the other tape; returns its peak (0: nothing was played, nothing written) */

#endif
