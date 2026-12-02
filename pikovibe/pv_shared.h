/* PIKOVIBE – shared declarations between the control flow (events, draw, loading) and the audio flow (the engine).
 * SPDX-License-Identifier: MIT – Copyright (c) 2026 Evan (ewlusky). Engine behaviour after pikocore (MIT, (c) 2023 Zack Scholl).
 *
 * Two flows (README "Two flows"): every value below says who writes it. A value of 32 bits written by ONE flow only is
 * safe as it is; bigger hand-overs go through the command ring (control -> audio) or the slot hand-shake. */
#ifndef PV_SHARED_H
#define PV_SHARED_H
#include "vibe.h"

/* ---- samples ------------------------------------------------------------------------------------------------- */
#define PV_RATE        33000          /* the Pikocore's own rate: every sample is kept at 33 kHz, mono (as its loader does) */
#define PV_SLOTS       16             /* 0..3 the built-in synthesized breaks, 4..15 WAVs loaded from the host's media */
#define PV_BUILTIN     4
#define PV_SLOT_FRAMES (1 << 19)      /* 15.9 s at 33 kHz */
#define PV_OVERVIEW    448            /* waveform columns for the display */

typedef struct {
  volatile int32_t valid;             /* control writes: 1 = the audio may play it. 0 = the control is (re)filling it */
  volatile int32_t len;               /* frames (control) */
  volatile int32_t beats;             /* slices = eighth notes (control) */
  volatile int32_t bpm_x100;          /* the tempo the sample was played at (control) */
  char name[40];                      /* control only */
  uint8_t ov_hi[PV_OVERVIEW], ov_lo[PV_OVERVIEW];   /* control only (draw) */
} pv_slot;

extern int16_t pv_pool[PV_SLOTS][PV_SLOT_FRAMES];
extern pv_slot pv_slots[PV_SLOTS];

/* ---- parameters (vibe_params): the DAW automates them, the encoders turn them --------------------------------- */
enum {
  P_SAMPLE, P_BREAK, P_TEMPO, P_VOLUME,          /* K1 BREAK  – selector 1 A/B and 8 B/A */
  P_FILTER, P_STRETCH, P_GATE, P_GATEPROB,       /* K2 TONE   – selector 2 and 3 */
  P_JUMP, P_RETRIG, P_TUNNEL, P_REVERSE,         /* K3 CHAOS  – selector 4 and 5 */
  P_LOFI, P_SLICES, P_LEVEL, P_MIDIOUT,          /* K5 LOFI   – extras of this port */
  P_SEQREC, P_SEQPLAY, P_HALF, P_LOCK, P_DIR,    /* K6 SEQ and the soft keys */
  P_COUNT
};

/* ---- control -> audio --------------------------------------------------------------------------------------- */
enum { C_RESTART = 1, C_START, C_STOP, C_TOGGLE, C_SEQ_CLEAR, C_SEQ_SET, C_SEQ_LEN, C_SEQ_ADD, C_SEQ_DEL,
       C_CLOCK, C_TAP };
typedef struct { uint8_t cmd, a, b, pad_; } pv_cmd;
void pv_send(int cmd, int a, int b);                  /* control flow only */

extern volatile uint32_t pv_held;                     /* control: bit i = slice button i held (pads, keys, notes) */
extern volatile int32_t  pv_stutter;                  /* control: F4 held = retrigger now */
extern volatile int32_t  pv_dist_src;                 /* control: 0 = VOLUME sets the fold, 1 = BREAK sets it (the last one turned) */
extern volatile float    pv_clk_bpm;                  /* control: tempo of CLK IN pulses (0 = none) */

/* ---- audio -> control (the display) ------------------------------------------------------------------------- */
typedef struct {
  volatile int32_t slot, beat, beats, frame, len, retrig, retrig_n, stretch, muted, paused, clock_src, seq_len,
                   seq_pos, seq_rec, seq_play, dir, beat_total, button_on, button_on2, gate;
  volatile float bpm, peak;
  volatile uint32_t blocks;                           /* audio blocks finished: the slot hand-shake counts on it */
  uint8_t seq[128];                                   /* the sequencer's steps (audio writes, control reads) */
} pv_state_t;
extern pv_state_t pv_st;
enum { CLK_INT, CLK_DAW, CLK_EXT };

void pv_engine_init(float host_rate);
void pv_engine_audio(float *l, float *r, int frames);

#endif
