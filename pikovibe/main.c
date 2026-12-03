/* PIKOVIBE – a Pikocore-style lo-fi breakbeat mangler for VIBE FM, with punch-in effects and a tape loop.
 * The control flow: pages, controls, loading, saving, the display.
 * SPDX-License-Identifier: MIT – Copyright (c) 2026 Evan (ewlusky).
 * After the Pikocore by Zack Scholl / Infinite Digits (pikocore, MIT) – see LICENSE and README.md.
 *
 *   PADS 1-16 / KEYS C3-D#4    hold = play that slice; hold two = retrigger, the second sets the speed
 *   SHIFT + PAD / KEYS E4-G5   a punch-in effect for as long as it is held (on K5 FX the pads ARE the sixteen effects)
 *   K1 BREAK (LOAD) · K2 TONE (LOFI) · K3 CHAOS · K4 TAPE (INPUT) · K5 FX · K6 SEQ (SETUP) – pressed again: the page in brackets
 *   encoders 1-4 the four values shown · A sample · B break · DATA tempo (push = tap)
 *   PLAY from the top · STOP · REC the tape records (SHIFT + REC: until REC again) · HOME: what every control does here
 *   Touch: tabs, the waveform and the slice row (hold = that slice), the effect fields (hold), the four values (drag up / down) */
#include "pv_shared.h"
#include "vibe_gfx.h"
#include "vibe_dsp.h"

VIBE_PARALLEL_AUDIO

int16_t pv_pool[PV_SLOTS + 1][PV_SLOT_FRAMES];           /* (the last one: the bench) */
pv_slot pv_slots[PV_SLOTS + 1];
void pv_breaks_init(void);

/* ---- parameters ---------------------------------------------------------------------------------------------- */
static const char *const LOFI_CH[3] = { "CLEAN", "PIKO", "CRUSH" };
static const char *const SLICE_CH[5] = { "AUTO", "4", "8", "16", "32" };
static const char *const OFFON[2] = { "OFF", "ON" };
static const char *const DIR_CH[2] = { "FWD", "REV" };
static const char *const CUT_CH[2] = { "GRID", "HITS" };
static const char *const LEN_CH[5] = { "FREE", "1 BAR", "2 BARS", "4 BARS", "8 BARS" };
static const char *const IN_CH[3] = { "OFF", "THRU", "TAPE ONLY" };
static const char *const SRC_CH[4] = { "AUTO", "ALL", "INPUT", "BREAK" };
static const char *const SPD_CH[6] = { "REV 2x", "REV", "REV 1/2", "1/2", "1x", "2x" };
static const char *const ETIME_CH[4] = { "1/16", "1/8", "3/16", "1/4" };
static const char *const SWEEP_CH[4] = { "1/2 BAR", "1 BAR", "2 BARS", "4 BARS" };
static const char *const LINK_CH[2] = { "KNOBS", "PICTURE" };
static const char *const INTYPE_CH[3] = { "LINE", "MIC", "GUITAR" };
static const char *const FX_NAME[FX_COUNT] = { "LOOP 1/4", "LOOP 1/8", "LOOP 1/16", "LOOP 1/32", "TRIPLET", "STUTTER", "REVERSE", "SCRATCH",
  "TAPE STOP", "HALF", "DOUBLE", "GATE", "LOW-PASS", "HI-PASS", "CRUSH", "ECHO" };
static const char *const PEDAL_CH[FX_COUNT + 2] = { "TAPE REC", "LOOP 1/4", "LOOP 1/8", "LOOP 1/16", "LOOP 1/32", "TRIPLET", "STUTTER", "REVERSE",
  "SCRATCH", "TAPE STOP", "HALF", "DOUBLE", "GATE", "LOW-PASS", "HI-PASS", "CRUSH", "ECHO", "GRAB" };   /* (GRAB: 1.1, at the end – what was saved stays) */
static const vibe_param PARAMS[P_COUNT] = {
  { "sample",    "Sample",     0, 15, 0,    "",    16, 0 },
  { "break",     "Break",      0, 1, 0,     "",    0, 0 },
  { "tempo",     "Tempo",      50, 305, 165, "BPM", 0, 0 },
  { "volume",    "Volume",     0, 1, 0.61f, "",    0, 0 },
  { "filter",    "Filter",     0, 1, 1,     "",    0, 0 },
  { "stretch",   "Stretch",    0, 1, 0,     "",    0, 0 },
  { "gate",      "Gate",       0, 1, 1,     "",    0, 0 },
  { "gate_prob", "Gate prob",  0, 1, 0,     "",    0, 0 },
  { "jump",      "Jump",       0, 1, 0,     "",    0, 0 },
  { "retrig",    "Retrig",     0, 1, 0,     "",    0, 0 },
  { "tunnel",    "Tunnel",     0, 1, 0,     "",    0, 0 },
  { "reverse",   "Reverse",    0, 1, 0,     "",    0, 0 },
  { "lofi",      "Lo-fi",      0, 2, 1,     "",    3, LOFI_CH },
  { "slices",    "Slices",     0, 4, 0,     "",    5, SLICE_CH },
  { "level",     "Level",      0, 1, 1.0f,  "",    0, 0 },
  { "midi_out",  "MIDI out",   0, 1, 0,     "",    2, OFFON },
  { "seq_rec",   "Seq record", 0, 1, 0,     "",    2, OFFON },
  { "seq_play",  "Seq play",   0, 1, 0,     "",    2, OFFON },
  { "half",      "Half time",  0, 1, 0,     "",    2, OFFON },
  { "lock",      "Clock lock", 0, 1, 0,     "",    2, OFFON },
  { "dir",       "Direction",  0, 1, 0,     "",    2, DIR_CH },
  { "cut",       "Cut",        0, 1, 1,     "",    2, CUT_CH },
  { "tape_len",  "Length",     0, 4, 0,     "",    5, LEN_CH },
  { "tape_fb",   "Feedback",   0, 1, 1,     "",    0, 0 },
  { "tape_wear", "Wear",       0, 1, 0.25f, "",    0, 0 },
  { "tape_level", "Tape level", 0, 1, 0.8f, "",    0, 0 },
  { "input",     "Input",      0, 2, 0,     "",    3, IN_CH },
  { "in_gain",   "In gain",    0, 4, 1,     "",    0, 0 },
  { "tape_src",  "Records",    0, 3, 0,     "",    4, SRC_CH },
  { "tape_speed", "Speed",     0, 5, 4,     "",    6, SPD_CH },
  { "echo_fb",   "Echo",       0, 0.9f, 0.55f, "", 0, 0 },
  { "echo_time", "Echo time",  0, 3, 2,     "",    4, ETIME_CH },
  { "fx_reso",   "Reso",       0, 1, 0.45f, "",    0, 0 },
  { "fx_sweep",  "Sweep",      0, 3, 1,     "",    4, SWEEP_CH },
  { "link_pic",  "FM-1 screen", 0, 1, 0,    "",    2, LINK_CH },
  { "in_type",   "Input type", 0, 2, 0,     "",    3, INTYPE_CH },
  { "pedal",     "Pedal",      0, 17, 0,    "",    18, PEDAL_CH },
  { "mute_break", "Break mute", 0, 1, 0,    "",    2, OFFON },
};
static const char *const GROUPS[P_COUNT] = {
  "BREAK", "BREAK", "BREAK", "BREAK", "TONE", "TONE", "TONE", "TONE", "CHAOS", "CHAOS", "CHAOS", "CHAOS",
  "LOFI", "LOFI", "LOFI", "SETUP", "SEQ", "SEQ", "PLAY", "PLAY", "PLAY",
  "LOFI", "TAPE", "TAPE", "TAPE", "TAPE", "INPUT", "INPUT", "INPUT", "INPUT", "FX", "FX", "FX", "FX", "SETUP", "SETUP", "SETUP", "PLAY" };
static const vibe_card CARDS[] = { { "BREAK", 6, "selector 1 + 8" }, { "TONE", 6, "selector 2 + 3" }, { "CHAOS", 6, "selector 4 + 5" },
  { "LOFI", 6, "the sound of the Pico" }, { "TAPE", 6, "a loop that turns with the clock" }, { "INPUT", 6, "IN 1 / IN 2 onto the tape" },
  { "FX", 6, "the punch-in effects' settings" }, { "SEQ", 6, "128 steps" }, { "PLAY", 6, 0 }, { "SETUP", 6, 0 } };

/* ---- the look ---------------------------------------------------------------------------------------------- */
#define BG      0x09090B
#define PANEL   0x17171C
#define LINE    0x2A2A33
#define DIM     0x6E6E7A
#define TEXT    0xECECEF
#define ACCENT  0xFF5A1F
#define TEAL    0x2EC4B6
#define YELLOW  0xFFD23F
#define PINK    0xFF3D7F
#define VIOLET  0x8C7CFF
#define GREEN   0x4FD06B
#define SKY     0x5CC8FF                /* GRAB: what the tape has heard */

/* six keys, ten views: K1 K2 K4 K6 pressed again open the view behind them (the dots in their tabs) */
enum { V_BREAK, V_TONE, V_CHAOS, V_TAPE, V_FX, V_SEQ, V_LOAD, V_LOFI, V_INPUT, V_SETUP, V_COUNT };
static const char *const VIEW_NAME[V_COUNT] = { "BREAK", "TONE", "CHAOS", "TAPE", "FX", "SEQ", "LOAD", "LOFI", "INPUT", "SETUP" };
static const int8_t ALT[6] = { V_LOAD, V_LOFI, -1, V_INPUT, -1, V_SETUP };
static const uint32_t KCOL[6] = { ACCENT, TEAL, PINK, YELLOW, VIOLET, GREEN };
static const int VIEW_P[V_COUNT][4] = {
  { P_SAMPLE, P_BREAK, P_TEMPO, P_VOLUME }, { P_FILTER, P_STRETCH, P_GATE, P_GATEPROB }, { P_JUMP, P_RETRIG, P_TUNNEL, P_REVERSE },
  { P_TAPE_LEN, P_TAPE_FB, P_TAPE_WEAR, P_TAPE_LEVEL }, { P_ECHO_FB, P_ECHO_TIME, P_FX_RESO, P_FX_SWEEP }, { P_SEQREC, P_SEQPLAY, -2, -3 },
  { -1, -1, -1, -1 }, { P_LOFI, P_SLICES, P_CUT, P_LEVEL }, { P_INPUT, P_IN_GAIN, P_TAPE_SRC, P_TAPE_SPEED }, { P_MIDIOUT, P_LINK_PIC, P_IN_TYPE, P_PEDAL } };
static int kpage, layer;
static int view(void) { return layer && ALT[kpage] >= 0 ? ALT[kpage] : kpage; }
static int is_tape_view(int v) { return v == V_TAPE || v == V_INPUT; }

/* where things are drawn – the touch uses the same numbers */
#define WAVE_X 16
#define WAVE_Y 74
#define WAVE_W 448
#define WAVE_H 78
#define ROW_Y  157                      /* the sixteen slice lights */
#define FXG_X  16                       /* the effect fields: 4 x 4 */
#define FXG_Y  72
#define FXG_W  112
#define FXG_H  32
#define VAL_Y  202                      /* the four values */

static int help, shift, toast_t; static char toast[48];
static uint32_t pad_down, pad_fx, pad_hold;            /* pads held · those pressed as effects · those that hold one (LATCH: a press holds nothing) */
static uint16_t note_cnt[16];                          /* notes held on each slice */
static uint32_t key_on[4]; static uint8_t ext_on[16][128];   /* the notes that hold a slice or an effect: the device's own keys, each once · MIDI's and the host's, counted, channel by channel */
static int touch_slice = -1, seq_cur;
static float enc_acc[P_COUNT], g_sr = 48000.0f;

/* the stage (SDK 23, pv_stage.h further down): a bigger picture for a big screen – its buffer, the slices held on it */
#define SW 960
#define SH 540
static uint16_t stage_px[SW * SH];
static uint32_t st_slices; static int st_live;
static void stage_event(const vibe_event *e);
static void stage_let_go(void);

/* ---- small text helpers (no libc) ---------------------------------------------------------------------------- */
/* A text that was cut in the middle of a character: that piece goes. (The font's reader steps over as many bytes as a lead
 * byte announces, two or three, and does not look for the end on the way: a lone lead byte at the end takes it past the 0.) */
static int utf8_end(char *s) __attribute__((noinline));   /* (seldom needed: not copied into every place that copies a text) */
static int utf8_end(char *s)
{
  int i = 0;
  while (s[i]) {
    unsigned char c = (unsigned char)s[i]; int n = (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : 1;
    for (int k = 1; k < n; k++) if (!s[i + k]) { s[i] = 0; return i; }
    i += n;
  }
  return i;
}
static int scpy(char *d, const char *s, int max) { int n = 0; while (s && s[n] && n < max - 1) { d[n] = s[n]; n++; } d[n] = 0; return s && s[n] ? utf8_end(d) : n; }
static int scat(char *d, const char *s, int max) { int n = 0; while (d[n]) n++; return n + scpy(d + n, s, max - n); }
static char lc(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
static void say(const char *s) { scpy(toast, s, sizeof toast); toast_t = 45; }
static int starts(const char *s, const char *p) { while (*p) if (*s++ != *p++) return 0; return 1; }
static int same(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static const char *plain(const char *s) { return (unsigned char)s[0] >= 0x80 ? "-" : s; }   /* (an FM-1's screen has no dash) */
static void fit_dots(char *s, int max, int font, int w)   /* a text too wide for its place ends in … (a sample has its file's name: up to 39 characters) */
{
  char t[64]; int n = 0;
  if (vg_text_width(s, font) <= w) return;
  while (s[n]) n++;
  while (n > 0) {
    n--; while (n > 0 && ((unsigned char)s[n] & 0xC0) == 0x80) n--;   /* a whole character off */
    while (n > 0 && s[n - 1] == ' ') n--;                             /* and the blank before it */
    if (n + 4 > max || n + 4 > (int)sizeof t) continue;
    for (int i = 0; i < n; i++) t[i] = s[i];
    t[n] = 0; scat(t, "…", sizeof t);
    if (vg_text_width(t, font) <= w) { scpy(s, t, max); return; }
  }
  s[0] = 0;
}
static void fit_mid(char *s, int max, int font, int w)    /* a file's name too wide for its place: its beginning, … and its end – the end tells one of a pack from the next (…_01, …_02) */
{
  char t[160]; int n = 0, e, k = 0;
  if (vg_text_width(s, font) <= w) return;
  while (s[n]) n++;
  for (e = n; e > 0 && k < 12; k++) { e--; while (e > 0 && ((unsigned char)s[e] & 0xC0) == 0x80) e--; }   /* its last twelve characters */
  for (int h = e; h > 0; ) {                              /* and as much of its beginning as fits before them */
    h--; while (h > 0 && ((unsigned char)s[h] & 0xC0) == 0x80) h--;
    if (h + 4 + (n - e) >= (int)sizeof t) continue;
    for (int i = 0; i < h; i++) t[i] = s[i];
    t[h] = 0; scat(t, "…", sizeof t); scat(t, s + e, sizeof t);
    if (vg_text_width(t, font) <= w) { scpy(s, t, max); return; }
  }
  fit_dots(s, max, font, w);                              /* (no room for both) */
}
/* a value on its card (w wide): big; a longer one smaller; a sample's long name on two lines, broken at a blank, _ or -
 * (else where the line is full) – what the second line cannot hold ends in … */
static void value_card(const char *v, int x, int y, int w)
{
  char a[64], c[64], k; int cut = -1, skip = 0;
  if (vg_text_width(v, VG_BIG) <= w) { vg_text(v, x, y, VG_BIG, TEXT, VG_LEFT); return; }
  if (vg_text_width(v, VG_MED) <= w) { vg_text(v, x, y, VG_MED, TEXT, VG_LEFT); return; }
  scpy(a, v, sizeof a);
  for (int i = 1; a[i]; i++) {                         /* the last place to break at that the first line fits before */
    int sp = a[i] == ' ', e = sp ? i : i + 1;          /* (a blank goes, _ and - stay on the first line) */
    if ((!sp && a[i] != '_' && a[i] != '-') || !a[e]) continue;
    k = a[e]; a[e] = 0; if (vg_text_width(a, VG_MED) <= w) { cut = e; skip = sp; } a[e] = k;
  }
  if (cut < 0) for (int i = 1; a[i]; i++) {            /* one long word: as much of it as fits */
    if (((unsigned char)a[i] & 0xC0) == 0x80) continue;
    k = a[i]; a[i] = 0; if (vg_text_width(a, VG_MED) <= w) cut = i; a[i] = k;
  }
  if (cut < 0) cut = 1;
  scpy(c, a + cut + skip, sizeof c); a[cut] = 0; fit_dots(c, sizeof c, VG_MED, w);
  vg_text(a, x, y - 3, VG_MED, TEXT, VG_LEFT); vg_text(c, x, y + 14, VG_MED, TEXT, VG_LEFT);
}

static void held_update(void)
{
  uint32_t m = pad_down & ~pad_fx;
  for (int i = 0; i < 16; i++) if (note_cnt[i]) m |= 1u << i;
  if (touch_slice >= 0 && touch_slice < 16) m |= 1u << touch_slice;
  pv_held = m | st_slices;
}

static float pget(int p) { return vibe_param_get(p); }
static void pset(int p, float v) { const vibe_param *d = &PARAMS[p]; vibe_param_set(p, vd_clamp(v, d->min, d->max)); }

/* the BREAK knob moves every probability (and the fold) at once, as on the Pico – the CHAOS page shows where they went */
#include "ease_tables.h"
static void apply_break(void)
{
  int k = (int)(pget(P_BREAK) * 4095.0f + 0.5f); if (k > 4095) k = 4095;
  float j = 0, r = 0, g = 0, d = 0, t = 0;
  if (k >= 50) {
    j = EASE_ease_probability_jump[k >> 3] / 254.0f; r = EASE_ease_probability_retrig[k >> 3] / 254.0f;
    g = EASE_ease_probability_gate[k >> 3] / 254.0f; d = EASE_ease_probability_direction[k >> 3] / 254.0f;
    t = EASE_ease_probability_tunnel[k >> 3] / 254.0f;
  }
  pset(P_JUMP, j); pset(P_RETRIG, r); pset(P_GATEPROB, g); pset(P_REVERSE, d); pset(P_TUNNEL, t);
  pv_dist_src = 1;
}

/* ---- the punch-in effects: who holds what ---------------------------------------------------------------------- */
static uint16_t fx_cnt[FX_COUNT]; static uint8_t fx_stack[FX_COUNT];   /* how many fingers hold each · the time effects in the order pressed */
static uint32_t fx_latched; static int fx_sp, fx_latch_mode, f4_stutter, pedal_fx = -1;
static int fx_is_time(int i) { return i <= FX_DOUBLE && i != FX_STUTTER; }
static uint32_t fx_bits_now(void) { uint32_t b = fx_latched; for (int i = 0; i < FX_COUNT; i++) if (fx_cnt[i]) b |= 1u << i; return b; }
static void fx_update(void)
{
  uint32_t bits = fx_bits_now(); int n = 0;
  for (int i = 0; i < fx_sp; i++) if ((bits >> fx_stack[i]) & 1u) fx_stack[n++] = fx_stack[i];   /* let go: off the stack */
  fx_sp = n;
  pv_fx_src = n ? fx_stack[n - 1] : -1;                /* of the time effects, the one pressed last leads */
  pv_fx_bits = bits;
  pv_stutter = f4_stutter || ((bits >> FX_STUTTER) & 1u);
}
static void fx_push(int i)
{
  int n = 0;
  for (int k = 0; k < fx_sp; k++) if (fx_stack[k] != i) fx_stack[n++] = fx_stack[k];
  fx_stack[n++] = (uint8_t)i; fx_sp = n;
}
static int fx_press(int i, int down)                   /* a pad, a key, a finger, the pedal. 1: the presser holds it now, and lets it go with (i, 0) */
{
  int holds = 0;
  if (i < 0 || i >= FX_COUNT) return 0;
  if (!down) { if (fx_cnt[i]) fx_cnt[i]--; }
  else if (fx_latch_mode) { fx_latched ^= 1u << i; if (((fx_latched >> i) & 1u) && fx_is_time(i)) fx_push(i); }
  else { fx_cnt[i]++; if (fx_is_time(i)) fx_push(i); holds = 1; }
  fx_update();
  return holds;
}
static void fx_toggle(int i) { fx_latched ^= 1u << i; if (((fx_latched >> i) & 1u) && fx_is_time(i)) fx_push(i); fx_update(); }
static int note_hold(int k, int down)                  /* a note on a slice (k 0 to 15) or on an effect (16 to 31). 1: the note holds it now */
{
  if (k >= 16) return fx_press(k - 16, down);
  if (down) note_cnt[k]++; else if (note_cnt[k]) note_cnt[k]--;
  held_update();
  return 1;
}

/* ---- saving: the parameters, the sequence, the loaded samples' paths (the Pico's save / load) ------------------ */
#define USER_SLOTS (PV_SLOTS - PV_BUILTIN)
#define SAVE_P 64
static char user_path[USER_SLOTS][256];
/* SAMPLE counts the slots that hold something – so when a slot comes or goes, the same number means another slot. on_slot is
 * the slot SAMPLE is on: looked up whenever the number has changed (a knob, the host, the stage: sample_on), and the number is
 * moved along when slots before that one come and go (slot_set). It can be a slot that is still to come: what was saved, on
 * its way in or waiting for its stick. SAMPLE is on it when it comes – unless it was turned meanwhile. */
static int on_slot = -1, on_idx = -1, saved_slot = -1;
static int boot = 1;                                   /* the start: SAMPLE is looked at when everything is set up */
static uint32_t ever;                                  /* the slots that have held something since the start: the audio may have read those */
#define SAVE_ON (SAVE_P - 1)                           /* (1.1.2) the last number saved is no parameter: the slot SAMPLE is on, + 1 · 0: an older file */
typedef struct { uint32_t magic; int32_t n; float p[SAVE_P]; int32_t seq_len; uint8_t seq[128]; char path[USER_SLOTS][256]; } save_t;
typedef struct { uint32_t magic; float p[21]; int32_t seq_len; uint8_t seq[128]; char path[USER_SLOTS][256]; } save09_t;   /* what 0.9 wrote */
static union { save_t v; save09_t old; } sv;
static int sample_on(void);
static void sample_to(int slot);
static void save_state(int quiet)
{
  sv.v.magic = 0x32564B50u;   /* "PKV2" */
  sv.v.n = P_COUNT;
  for (int i = 0; i < SAVE_P; i++) sv.v.p[i] = i < P_COUNT ? pget(i) : 0;
  sv.v.p[SAVE_ON] = (float)(sample_on() + 1);
  sv.v.seq_len = pv_st.seq_len; for (int i = 0; i < 128; i++) sv.v.seq[i] = pv_st.seq[i];
  for (int i = 0; i < USER_SLOTS; i++) scpy(sv.v.path[i], user_path[i], 256);
  int r = vibe_store_write("state.bin", &sv.v, sizeof sv.v);
  if (!quiet) say(r == 0 ? "SAVED" : "SAVE FAILED");
}
static void queue_load(const char *path, int slot, int restore);
static int take_load(int slot, const char *file);
static void input_apply(void);
static int was_filled(const char *p) { return p[0] != 0; }   /* did a slot of yours hold something when this was saved? */
static int saved_on(int idx, char (*path)[256])        /* a file from before 1.1.2 names SAMPLE by its number among the slots that held something then: which slot was that? */
{
  int n = PV_BUILTIN, k;
  for (int i = 0; i < USER_SLOTS; i++) if (was_filled(path[i])) n++;
  k = (idx < 0 ? 0 : idx) % n;
  if (k < PV_BUILTIN) return k;
  k -= PV_BUILTIN;
  for (int i = 0; i < USER_SLOTS; i++) if (was_filled(path[i]) && k-- == 0) return PV_BUILTIN + i;
  return 0;
}
static void load_state(int at_start)
{
  int got = vibe_store_read("state.bin", &sv, sizeof sv), seq_len, on = -1; const uint8_t *seq; char (*path)[256];
  if (got == (int)sizeof sv.v && sv.v.magic == 0x32564B50u) {
    for (int i = 0; i < P_COUNT && i < sv.v.n && i < SAVE_P; i++) pset(i, sv.v.p[i]);
    seq_len = sv.v.seq_len; seq = sv.v.seq; path = sv.v.path;
    on = (int)sv.v.p[SAVE_ON] - 1;
  } else if (got == (int)sizeof sv.old && sv.old.magic == 0x31564B50u) {   /* "PKV1": the first 21 parameters are the same */
    for (int i = 0; i < 21; i++) pset(i, sv.old.p[i]);
    seq_len = sv.old.seq_len; seq = sv.old.seq; path = sv.old.path;
  } else { if (!at_start) say("NOTHING SAVED"); return; }
  if (on < 0 || on >= PV_SLOTS) on = saved_on((int)pget(P_SAMPLE), path);
  pset(P_SEQREC, 0);
  if (at_start) pset(P_MUTE_BREAK, 0);                 /* the tape is blank after a start: the break must be heard */
  if (at_start) saved_slot = on;                       /* (vibe_on_init: SAMPLE is on that slot, also while its WAV is still to come) */
  else if (pv_slots[on].valid) sample_to(on);          /* loaded by hand: the slots are what they are – SAMPLE goes to the one it was saved on if that holds something */
  pv_send(C_SEQ_CLEAR, 0, 0);
  for (int i = 0; i < seq_len && i < 128; i++) pv_send(C_SEQ_SET, i, seq[i]);
  pv_send(C_SEQ_LEN, seq_len, 0);
  if (at_start) for (int k = 0; k < USER_SLOTS; k++) {  /* (the slot SAMPLE is on first: a WAV comes in a piece a picture, and that one is the one waited for) */
    int f = on >= PV_BUILTIN ? on - PV_BUILTIN : 0, i = k == 0 ? f : k <= f ? k - 1 : k;
    if (!path[i][0]) continue;
    if (starts(path[i], "store:")) { if (take_load(PV_BUILTIN + i, path[i] + 6) == 0) scpy(user_path[i], path[i], 256); }
    else { scpy(user_path[i], path[i], 256); queue_load(path[i], PV_BUILTIN + i, 1); }   /* the slot is that WAV's from here on: a save before it is in keeps it, and nothing else is put there unasked */
  }
  input_apply();
  if (!at_start) say("LOADED");
}

/* ---- the waveform overviews ------------------------------------------------------------------------------------ */
void pv_overview(int slot)
{
  pv_slot *s = &pv_slots[slot];
  int len = s->len > 0 ? s->len : 1;
  for (int c = 0; c < PV_OVERVIEW; c++) {
    int a = (int)((int64_t)c * len / PV_OVERVIEW), b = (int)((int64_t)(c + 1) * len / PV_OVERVIEW); if (b <= a) b = a + 1;
    int lo = 0, hi = 0;
    for (int i = a; i < b && i < len; i += 4) { int v = pv_pool[slot][i]; if (v < lo) lo = v; if (v > hi) hi = v; }
    s->ov_hi[c] = (uint8_t)(hi >> 8); s->ov_lo[c] = (uint8_t)((-lo) >> 8);
  }
}
static uint8_t tov_hi[PV_OVERVIEW], tov_lo[PV_OVERVIEW]; static uint32_t tov_gen = 0xFFFFFFFFu; static int tov_wait;
static void tape_overview(void)                        /* the tape, read while it may be written: a picture, nothing more */
{
  int L = pv_st.tape_len; const int16_t *t = pv_tape_data(pv_st.tape_buf);
  if (L > PV_TAPE_MAX) L = PV_TAPE_MAX;
  for (int c = 0; c < PV_OVERVIEW; c++) {
    int lo = 0, hi = 0;
    if (L > 0) {
      int a = (int)((int64_t)c * L / PV_OVERVIEW), b = (int)((int64_t)(c + 1) * L / PV_OVERVIEW), st = (b - a) / 48 + 1;
      for (int i = a; i < b; i += st) { int v = t[i]; if (v < lo) lo = v; if (v > hi) hi = v; }
    }
    tov_hi[c] = (uint8_t)(hi >> 8); tov_lo[c] = (uint8_t)((-lo) >> 8);
  }
}

/* ---- media: browsing and loading WAVs (SDK 13) – never from the audio --------------------------------------------- */
#define FILEBUF (12 << 20)
static uint8_t filebuf[FILEBUF];
static char cur[VIBE_MEDIA_PATH], lines[64][160]; static int nlines, sel, top, list_want = 1;
static char srcs[2048];
enum { J_IDLE, J_READ, J_DECODE, J_KEEP, J_WAIT };     /* a file is read · made ready on the bench · (a dropped one: kept as a take) · the audio lets go of the slot, and it is in */
static struct { int state; char path[VIBE_MEDIA_PATH]; int slot, restore, was, fresh, early; uint64_t off; uint32_t b0, gen; } job;   /* was: the slot held a sample when the job took it · fresh: it never has, since the start · early: the slot was taken from the audio when the job began */
static struct { char path[VIBE_MEDIA_PATH]; int slot, restore; } jq[16]; static int jq_n;   /* restore: a WAV that comes back (after a start, when its stick comes) – SAMPLE is not moved to it */
static uint32_t src_wait;                              /* your slots (bit 0: slot 5) whose WAV waits for its source – a stick that is not in, a folder the browser may not read yet */
static uint32_t src_gen;                               /* how often a source has come */
static struct { int state, slot, was; uint32_t b0; } bnc; static int take_no;   /* the tape on its way into a slot (>SLOT, further down) */
static int load_slot = PV_BUILTIN, load_hand;          /* the slot the LOAD page names · chosen by hand (F3 / F4)? */
static char load_err[64];

static const char *field(const char *l, int k) { while (k-- > 0) { while (*l && *l != '\t') l++; if (*l) l++; } return l; }
static int ends_wav(const char *s) { int n = 0; while (s[n]) n++; return n > 4 && s[n - 4] == '.' && lc(s[n - 3]) == 'w' && lc(s[n - 2]) == 'a' && lc(s[n - 1]) == 'v'; }

static int srcs_read(void) { int r = vibe_media_sources(srcs, sizeof srcs - 1); srcs[r > 0 ? r : 0] = 0; return r > 0; }   /* the host's sources, now */
static int src_listed(const char *path)                /* is the source that path begins with among them? */
{
  int k = 0;
  while (path[k] && path[k] != '/') k++;
  for (const char *p = srcs; *p; ) {
    int i = 0; while (i < k && p[i] == path[i]) i++;
    if (i == k && p[i] == '\t') return 1;
    while (*p && *p != '\n') p++;
    if (*p) p++;
  }
  return 0;
}
static int src_here(const char *path) { return srcs_read() && src_listed(path); }
static int slot_busy(int slot)                         /* is a WAV, or the tape, on its way into it? */
{
  if ((job.state != J_IDLE && job.slot == slot) || (bnc.state && bnc.slot == slot)) return 1;
  for (int q = 0; q < jq_n; q++) if (jq[q].slot == slot) return 1;
  return 0;
}
static int slot_waits(int slot) { return slot >= PV_BUILTIN && ((src_wait >> (slot - PV_BUILTIN)) & 1u); }   /* does its WAV wait for its source? */
static void queue_load(const char *path, int slot, int restore)
{
  if (jq_n >= 16) return;
  scpy(jq[jq_n].path, path, VIBE_MEDIA_PATH); jq[jq_n].slot = slot; jq[jq_n].restore = restore; jq_n++;
}
static int valid_index_of(int slot) { int n = 0; for (int i = 0; i < PV_SLOTS; i++) { if (i == slot) return n; if (pv_slots[i].valid) n++; } return 0; }
static int slot_of_index(int idx)                      /* the slot SAMPLE = idx plays (as the engine counts: the valid ones, round and round) · -1: none */
{
  int v = 0, n = 0;
  for (int i = 0; i < PV_SLOTS; i++) if (pv_slots[i].valid) v++;
  if (!v || idx < 0) return -1;
  idx %= v;
  for (int i = 0; i < PV_SLOTS; i++) if (pv_slots[i].valid && n++ == idx) return i;
  return -1;
}
static int sample_on(void)                             /* the slot SAMPLE is on */
{
  int i = (int)pget(P_SAMPLE);
  if (i != on_idx || on_slot < 0 || (!pv_slots[on_slot].valid && !slot_waits(on_slot) && !slot_busy(on_slot))) { on_idx = i; on_slot = slot_of_index(i); }   /* turned – or nothing is to come into that slot any more */
  return on_slot;
}
static void sample_to(int slot) { on_slot = slot; on_idx = valid_index_of(slot); pset(P_SAMPLE, (float)on_idx); }   /* SAMPLE onto a slot that holds something */
static void slot_set(int slot, int v)                  /* a slot comes (1) or goes (0): what SAMPLE is on stays what it is on */
{
  int now;
  if (boot) { pv_slots[slot].valid = v; if (v) ever |= 1u << slot; return; }
  sample_on();
  now = slot_of_index(on_idx);                         /* what plays: the slot SAMPLE is on – or, while that one is still to come, the one its number means meanwhile */
  pv_slots[slot].valid = v; if (v) ever |= 1u << slot;
  if (on_slot >= 0 && pv_slots[on_slot].valid) now = on_slot;
  if (now >= 0 && pv_slots[now].valid && valid_index_of(now) != on_idx) { on_idx = valid_index_of(now); pset(P_SAMPLE, (float)on_idx); }
}
static int next_free_slot(void)                        /* the slot the LOAD page names next: the first empty one */
{
  for (int i = PV_BUILTIN; i < PV_SLOTS; i++) if (!pv_slots[i].valid && !user_path[i - PV_BUILTIN][0]) return i;
  if (slot_waits(load_slot) && !load_hand)             /* none is empty: the one it names – but, unless chosen by hand, not one whose WAV waits while another does not */
    for (int i = PV_BUILTIN; i < PV_SLOTS; i++) if (!slot_waits(i)) return i;
  return load_slot;
}
static void load_next(void) { int s = next_free_slot(); if (s != load_slot) { load_slot = s; load_hand = 0; } }
static int load_target(void)                           /* where a WAV goes now: the slot the LOAD page names · while another is still on its way into that one
                                                          (several dropped at once, LOAD pressed again), the next empty slot · -1: there is none */
{
  if (!slot_busy(load_slot)) return load_slot;
  for (int i = PV_BUILTIN; i < PV_SLOTS; i++) if (!pv_slots[i].valid && !user_path[i - PV_BUILTIN][0] && !slot_busy(i)) return i;
  return -1;
}

/* the file's own name tells its tempo and length the Pikocore way: "my break_bpm150_beats8.wav" */
static int num_after(const char *s, const char *key)
{
  for (const char *p = s; *p; p++) {
    int k = 0; while (key[k] && lc(p[k]) == key[k]) k++;
    if (!key[k]) { const char *q = p + k; int v = 0, any = 0; while (*q >= '0' && *q <= '9') { v = v * 10 + (*q - '0'); q++; any = 1; } if (any) return v; }
  }
  return 0;
}
static uint32_t rd32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
/* A WAV into a slot, a piece at a time (1.1.3). In a browser a firmware has one flow: a picture or an event that takes long
 * holds the sound up, and a WAV of sixteen seconds took 20 ms in one go. decode_open reads the header – and says no before a
 * single frame is written –, decode_run does a piece: the frames, then the level, then the tempo, then the slices. The sums
 * are the same ones in the same order, so a slot holds exactly what it held when this was done in one step. */
static struct {
  int phase;                                           /* 0: nothing open · 1 the frames · 2 the level · 3 the silence in front · 4 tempo and length · 5 the picture, the slices */
  int slot, fmt, ch, bits, bps, frames, out, src, o;
  const uint8_t *data; const char *name; double step;
  float lpc, z1, z2, peak, m0, m1;
} dec;
#define DEC_PIECE 48000                                /* a piece: about that many frames written – a millisecond or so of a desktop's time, less once the browser has made fast code of this */
static int decode_open(int n, int slot, const char *name)   /* -1: not a WAV this can read – said before a single frame is written, the slot is as it was */
{
  dec.phase = 0;
  if (n < 44 || rd32(filebuf) != 0x46464952u || rd32(filebuf + 8) != 0x45564157u) { scpy(load_err, "NOT A WAV FILE", 64); return -1; }
  int fmt = 0, ch = 0, bits = 0; uint32_t rate = 0; const uint8_t *data = 0; uint32_t dlen = 0;
  for (int p = 12; p + 8 <= n; ) {
    uint32_t id = rd32(filebuf + p), sz = rd32(filebuf + p + 4);
    if (id == 0x20746D66u && p + 24 <= n) {      /* "fmt " */
      fmt = filebuf[p + 8] | (filebuf[p + 9] << 8); ch = filebuf[p + 10] | (filebuf[p + 11] << 8);
      rate = rd32(filebuf + p + 12); bits = filebuf[p + 22] | (filebuf[p + 23] << 8);
      if (fmt == 0xFFFE && p + 34 <= n) fmt = filebuf[p + 32] | (filebuf[p + 33] << 8);
    } else if (id == 0x61746164u) {               /* "data" */
      data = filebuf + p + 8; dlen = sz; if ((int64_t)(p + 8) + dlen > n) dlen = (uint32_t)(n - p - 8);
      break;
    }
    if (sz > (uint32_t)(n - p - 8)) break;             /* a chunk that says it is longer than the file: no step is taken with that number */
    p += 8 + (int)sz + (int)(sz & 1);
  }
  if (!data || !ch || !rate || !(fmt == 1 || fmt == 3) || !(bits == 8 || bits == 16 || bits == 24 || bits == 32)) { scpy(load_err, "UNSUPPORTED WAV", 64); return -1; }
  int bps = bits / 8, frames = (int)(dlen / (uint32_t)(bps * ch));
  if (frames < 64) { scpy(load_err, "TOO SHORT", 64); return -1; }
  /* mono, then 33 kHz (a low-pass first when coming down, as sox does in the Pikocore's loader) */
  dec.step = (double)rate / PV_RATE; dec.out = (int)(frames / dec.step); if (dec.out > PV_SLOT_FRAMES) dec.out = PV_SLOT_FRAMES;
  dec.lpc = rate > PV_RATE ? 1.0f - vd_coef(1.0f / (VD_TAU * 13000.0f), (float)rate) : 1.0f;
  dec.z1 = dec.z2 = dec.peak = dec.m0 = dec.m1 = 0; dec.src = dec.o = 0;
  dec.slot = slot; dec.name = name; dec.fmt = fmt; dec.ch = ch; dec.bits = bits; dec.bps = bps; dec.frames = frames; dec.data = data;
  dec.phase = 1;
  return 0;
}
static int decode_run(int piece)                       /* the next piece (piece: about that many frames · 0: all that is left) · 1: more is to come */
{
  int slot = dec.slot, out = dec.out;
  if (dec.phase == 1) {
    const int fmt = dec.fmt, ch = dec.ch, bits = dec.bits, bps = dec.bps, frames = dec.frames; const uint8_t *const data = dec.data; const double step = dec.step;
    const float lpc = dec.lpc; float z1 = dec.z1, z2 = dec.z2, peak = dec.peak, m0 = dec.m0, m1 = dec.m1; int src = dec.src, o = dec.o, end = out;
    if (piece) { int k = (int)((double)piece / (1.0 + step * 0.25)); if (k < out - o) end = o + k; }   /* (a frame read costs a quarter of what a frame written does) */
    for (; o < end; o++) {
      double want = o * step;
      while (src <= (int)want + 1 && src < frames) {     /* the next source frame, mono, low-passed */
        const uint8_t *f = data + (size_t)src * (size_t)(bps * ch); float m = 0;
        for (int c = 0; c < ch; c++, f += bps) {
          float v;
          if (fmt == 3 && bits == 32) {                  /* (1.1.3) a float that is no number, or an absurd one (8 and up), is a zero: one of them made the rest
                                                            of the sample silent. Read from its bits – the build's fast maths takes "v != v" for never true */
            union { uint32_t u; float x; } cv; cv.u = rd32(f); if ((cv.u & 0x7F800000u) >= 0x41000000u) cv.u = 0; v = cv.x; }
          else if (bits == 8) v = ((float)f[0] - 128.0f) / 128.0f;
          else if (bits == 16) v = (float)(int16_t)(f[0] | (f[1] << 8)) / 32768.0f;
          else if (bits == 24) v = (float)((int32_t)((uint32_t)f[0] << 8 | (uint32_t)f[1] << 16 | (uint32_t)f[2] << 24) >> 8) / 8388608.0f;
          else v = (float)(int32_t)rd32(f) / 2147483648.0f;
          m += v;
        }
        m /= (float)ch;
        z1 += (m - z1) * lpc; z2 += (z1 - z2) * lpc;
        m0 = m1; m1 = z2; src++;
      }
      float fr = (float)(want - (double)(src - 2)); if (fr < 0) fr = 0; if (fr > 1) fr = 1;
      float v = m0 + (m1 - m0) * fr;
      if (v != v || v > 8 || v < -8) v = 0;
      float av = v < 0 ? -v : v; if (av > peak) peak = av;
      pv_pool[slot][o] = (int16_t)vd_clamp(v * 16383.0f, -32767.0f, 32767.0f);   /* half scale for now, normalised below */
    }
    dec.z1 = z1; dec.z2 = z2; dec.peak = peak; dec.m0 = m0; dec.m1 = m1; dec.src = src; dec.o = o;
    if (o < out) return 1;
    dec.phase = 2; dec.o = 0; if (piece) return 1;
  }
  if (dec.phase == 2) {
    float g = dec.peak > 1e-5f ? 0.70f / (dec.peak * 0.5f) : 1.0f;   /* normalise to -3 dB */
    int o = dec.o, end = out;
    if (piece && piece * 6 < out - o) end = o + piece * 6;
    for (; o < end; o++) pv_pool[slot][o] = (int16_t)vd_clamp((float)pv_pool[slot][o] * g, -32767.0f, 32767.0f);
    dec.o = o;
    if (o < out) return 1;
    dec.phase = 3; if (piece) return 1;
  }
  /* tempo and slices: beatsY = quarters (slices = 2 Y, as the Pikocore's loader), bpmX = tempo – else worked out here */
  if (dec.phase == 3) {
    if (!num_after(dec.name, "beats") && !num_after(dec.name, "bpm")) {   /* a nameless file: a little silence in front goes */
      dec.out = out = pv_trim_start(slot, out);
      dec.phase = 4; if (piece) return 1;
    } else dec.phase = 4;
  }
  if (dec.phase == 4) {
    const char *name = dec.name;
    int beats = num_after(name, "beats"), bpm = num_after(name, "bpm"), bpm_x100 = bpm * 100;
    float secs = (float)out / PV_RATE;
    if (!beats && bpm) beats = (int)(secs * bpm / 60.0f + 0.5f);
    if (!beats) {
      int best = 4, tern = 0; float bd = 1e9f;
      for (int q = 1; q <= 64; q *= 2) { float b = q * 60.0f / secs; if (b < 70 || b > 190) continue; float dd = b > 130 ? b - 130 : 130 - b; if (dd < bd) { bd = dd; best = q; } }
      bd = 1e9f;                                         /* three, six, twelve beats? only where the hits say so clearly */
      for (int q = 3; q <= 48; q *= 2) { float b = q * 60.0f / secs; if (b < 70 || b > 190) continue; float dd = b > 130 ? b - 130 : 130 - b; if (dd < bd) { bd = dd; tern = q; } }
      if (tern && pv_grid_score(slot, out, tern) > pv_grid_score(slot, out, best) + 0.12f) best = tern;
      beats = best;
    }
    if (beats < 1) beats = 1; if (beats > 64) beats = 64;
    if (!bpm_x100) bpm_x100 = (int)(beats * 6000.0f / secs + 0.5f);
    pv_slot *s = &pv_slots[slot];
    s->len = out; s->beats = beats * 2; s->bpm_x100 = bpm_x100;
    const char *b = name; for (const char *p = name; *p; p++) if (*p == '/') b = p + 1;
    int k = 0; while (b[k] && b[k] != '.' && k < 39) { s->name[k] = b[k]; k++; } s->name[k] = 0; utf8_end(s->name);
    dec.phase = 5; if (piece) return 1;
  }
  if (dec.phase == 5) { pv_overview(slot); pv_autocut(slot); dec.phase = 0; }
  return 0;
}

static void media_back(void);
static void take_save(int from, int slot);
static void in_remove(const char *name);
static int job_own(void) { return starts(job.path, "store:"); }   /* the job's file is one of the firmware's own: what the Playground dropped there (further down: the inbox) */
static void job_end(const char *err)                   /* the job is over · err: it failed – before the slot was touched: it is what it was */
{
  int j = job.slot - PV_BUILTIN;
  if (err) {
    VIBE_RELEASE(); slot_set(job.slot, job.was);
    if (!job.was && !slot_waits(job.slot)) user_path[j][0] = 0;
    if (err != load_err) scpy(load_err, err, 64);
    say(load_err);
  }
  if (job_own()) in_remove(job.path + 6);              /* a dropped file is taken once: in the slot now (and kept as its take), or said no to */
  job.state = J_IDLE;
  if (src_wait) media_back();                          /* (one whose source came while its slot was busy) */
}
/* (1.1.3) A WAV on its way in no longer stops anything. It is read and made ready on the bench, a piece with every picture,
 * while the slot it is meant for plays on; only then does the audio let go of that slot, for the moment the frames take to
 * go over. Where no pictures come – the plugin with its window closed sends events only – the whole of it is done with the
 * event, as it always was. */
static int drawn; static uint64_t drawn_at;            /* a picture has been drawn · the frame count then */
static int pictures(void) { return drawn && vibe_frames() - drawn_at < (uint64_t)(0.5f * g_sr); }
static void job_step(int draw)                         /* draw: called for a picture */
{
  int piece = draw || pictures(), got = 0;             /* in pieces? then the long steps are a picture's, an event in between leaves them alone */
  for (int guard = 0; guard < 64; guard++) {
    if (job.state == J_IDLE) {
      if (!jq_n || bnc.state) return;                  /* (the tape on its way into a slot: that first) */
      scpy(job.path, jq[0].path, VIBE_MEDIA_PATH); job.slot = jq[0].slot; job.restore = jq[0].restore;
      for (int i = 1; i < jq_n; i++) jq[i - 1] = jq[i];
      jq_n--;
      job.was = pv_slots[job.slot].valid; job.fresh = !((ever >> job.slot) & 1u);
      job.off = 0; job.gen = src_gen; job.state = J_READ; load_err[0] = 0;
      job.early = !piece;                              /* no pictures come: nothing would end the job after the audio has let go of the slot. So it lets go now,
                                                          as in 1.1.2, and the event that brings the file's last part ends the job */
      if (job.early) { slot_set(job.slot, 0); VIBE_RELEASE(); job.b0 = pv_st.blocks; }
      say("LOADING …");
    }
    if (job.state == J_READ) {
      int want = FILEBUF - (int)job.off, r = 0; if (want > (1 << 20)) want = 1 << 20;
      if (want <= 0) r = 0;                            /* (the buffer is full: what is there is the file) */
      else if (job_own()) {                            /* one of the firmware's own files: it is there at once – two megabytes a picture */
        if (piece && (!draw || got >= 2)) return;
        r = vibe_store_read_at(job.path + 6, (int)job.off, filebuf + job.off, want); got++;
        if (r < 0) { job_end("FILE GONE"); continue; }
      } else {
        r = vibe_media_read(job.path, job.off, filebuf + job.off, want);
        if (r == VIBE_MEDIA_PENDING) return;
        if (r < 0) {
          if (job.restore && job.gen != src_gen) { job.gen = src_gen; job.off = 0; continue; }   /* a source came while it was asked for: once more, from the top */
          if (job.restore && !job.was && !src_here(job.path)) {   /* what was saved, and its source is not here: the slot waits for it (media_back) */
            scpy(user_path[job.slot - PV_BUILTIN], job.path, 256); src_wait |= 1u << (job.slot - PV_BUILTIN);
            say("SAMPLES WAIT FOR THEIR MEDIA"); job_end(0);
          } else job_end("FILE GONE");
          continue;
        }
      }
      if (r > 0) { job.off += (uint64_t)r; continue; }
      if (decode_open((int)job.off, PV_BENCH, job_own() ? job.path + 6 : job.path) < 0) { job_end(load_err); continue; }   /* (no WAV: said before anything is touched) */
      job.state = J_DECODE;
    }
    if (job.state == J_DECODE) {                       /* onto the bench: a piece a picture */
      if (piece && !draw) return;
      if (decode_run(piece ? DEC_PIECE : 0)) return;
      job.state = J_KEEP;
      if (piece && job_own()) return;                  /* (its take: the next picture's) */
    }
    if (job.state == J_KEEP) {
      if (job_own()) {                                 /* what was dropped stays as the slot's take (as the tape does with >SLOT): SAVE keeps it, the file itself goes (job_end) */
        if (piece && !draw) return;
        take_save(PV_BENCH, job.slot);
      }
      if (!job.early) { slot_set(job.slot, 0); VIBE_RELEASE(); job.b0 = pv_st.blocks; }   /* only now does the audio let go of the slot: it played on until here … */
      job.state = J_WAIT;
    }
    if (job.state == J_WAIT) {                         /* … two whole blocks later it surely has. (A WAV that comes back into a slot that has held nothing since
                                                          the start does not wait: the audio has never read that slot – and so a host that does not draw, the
                                                          plugin with its window closed, gets its samples too) */
      int j = job.slot - PV_BUILTIN; pv_slot *s = &pv_slots[job.slot], *n = &pv_slots[PV_BENCH];
      VIBE_ACQUIRE();
      if (!(job.restore && job.fresh) && pv_st.blocks - job.b0 < 2) return;
      memcpy(pv_pool[job.slot], pv_pool[PV_BENCH], (size_t)n->len * 2);   /* from the bench into the slot: short – an event's as well as a picture's */
      memcpy(pv_cuts[job.slot], pv_cuts[PV_BENCH], sizeof pv_cuts[0]);
      s->len = n->len; s->beats = n->beats; s->bpm_x100 = n->bpm_x100; s->cuts = n->cuts;
      memcpy(s->name, n->name, sizeof s->name); memcpy(s->ov_hi, n->ov_hi, sizeof s->ov_hi); memcpy(s->ov_lo, n->ov_lo, sizeof s->ov_lo);
      VIBE_RELEASE(); slot_set(job.slot, 1);
      if (!job_own()) { scpy(user_path[j], job.path, 256); src_wait &= ~(1u << j); }   /* (a dropped file's slot is its take's already) */
      if (!job.restore) sample_to(job.slot);
      say(s->name);
      job_end(0);
      load_next();
      if (piece) return;                               /* (the next file is the next picture's) */
    }
  }
}
static void media_back(void)                           /* a source has come: the WAVs that waited for it come in (SAMPLE stays on its slot: slot_set) */
{
  if (!srcs_read()) return;
  for (int k = 0; k < USER_SLOTS; k++) {               /* (the slot SAMPLE is on first) */
    int f = on_slot >= PV_BUILTIN ? on_slot - PV_BUILTIN : 0, j = k == 0 ? f : k <= f ? k - 1 : k;
    if (!((src_wait >> j) & 1u) || jq_n >= 16 || slot_busy(PV_BUILTIN + j) || !src_listed(user_path[j])) continue;   /* (busy: something else is on its way into that slot – if it fails, job_end asks again) */
    src_wait &= ~(1u << j);
    queue_load(user_path[j], PV_BUILTIN + j, 1);
  }
}

/* ---- (1.1.3) a file dropped onto the Playground --------------------------------------------------------------------
 * The plugin hands a dropped file over (vibe_media_dropped, above). The browser's page does not: it puts music dropped onto
 * the device into the running firmware's own files and says nothing. So those files are looked at twice a second, and a
 * WAV that was not there at the start is a dropped one: it goes into a slot like any other, is kept as that slot's take and
 * leaves the files again – they stay the firmware's own (state.bin, the takes), and the same file dropped once more is new
 * once more. (The page turns FLAC, AIFF, OGG and M4A into WAV itself. An MP3 it leaves as it is, and this reads none.) */
#define INBOX 16384                                    /* (names beyond that many bytes are not seen) */
static char in_first[INBOX], in_now[INBOX]; static int in_off, in_tick;
static void in_remove(const char *name) { vibe_store_delete(name); if (vibe_store_size(name) >= 0) in_off = 1; }   /* (a host that does not let go of it: no more looking – or the same file came in for ever) */
static int ends_mp3(const char *s, int n) { return n > 4 && s[n - 4] == '.' && lc(s[n - 3]) == 'm' && lc(s[n - 2]) == 'p' && s[n - 1] == '3'; }
static int in_listed(const char *list, const char *name, int n)   /* is that name a line of the list? */
{
  for (const char *p = list; *p; ) {
    int i = 0; while (i < n && p[i] == name[i]) i++;
    if (i == n && (p[i] == '\n' || !p[i])) return 1;
    while (*p && *p != '\n') p++;
    if (*p) p++;
  }
  return 0;
}
static int in_on_its_way(const char *path)             /* asked for already? */
{
  if (job.state != J_IDLE && same(job.path, path)) return 1;
  for (int q = 0; q < jq_n; q++) if (same(jq[q].path, path)) return 1;
  return 0;
}
static void inbox(int at_start)
{
  char *l = at_start ? in_first : in_now, path[VIBE_MEDIA_PATH]; int r;
  if (in_off) return;
  r = vibe_store_list(l, INBOX - 1);
  if (r < 0) { in_off = 1; return; }                   /* (a host that cannot list its files drops none into them) */
  l[r] = 0;
  if (at_start) return;
  for (const char *p = l; *p; ) {
    int n = 0; while (p[n] && p[n] != '\n') n++;
    if (n > 4 && n < VIBE_MEDIA_PATH - 8 && !in_listed(in_first, p, n)) {
      scpy(path, "store:", sizeof path); for (int i = 0; i < n; i++) path[6 + i] = p[i]; path[6 + n] = 0;
      if (ends_mp3(p, n)) { in_remove(path + 6); say("MP3 DOES NOT LOAD · DROP A WAV"); }
      else if (ends_wav(path) && !in_on_its_way(path) && jq_n < 16) {   /* (the queue is full: with the next look) */
        int s = load_target();
        if (s < 0) { in_remove(path + 6); say("THE SLOTS ARE FULL"); } else queue_load(path, s, 0);
      }
    }
    p += n; if (*p) p++;
  }
}

static void list_step(void)
{
  if (!list_want) return;
  static char buf[8192];
  if (!cur[0]) {
    int r = vibe_media_sources(srcs, sizeof srcs - 1);
    list_want = 0; nlines = 0;
    if (r <= 0) return;
    srcs[r] = 0;
    for (char *p = srcs; *p && nlines < 64; ) {
      char *nl = p; while (*nl && *nl != '\n') nl++;
      /* "<key>\t<flags>\t<label>" -> a row "s\t<key>\t<label>" */
      char key[64]; int k = 0; while (p[k] && p[k] != '\t' && p[k] != '\n' && k < 63) { key[k] = p[k]; k++; } key[k] = 0; utf8_end(key);
      const char *lab = field(p, 2); char labb[96]; int m = 0; while (lab[m] && lab[m] != '\n' && m < 95) { labb[m] = lab[m]; m++; } labb[m] = 0; utf8_end(labb);
      scpy(lines[nlines], "s\t", 160); scat(lines[nlines], key, 160); scat(lines[nlines], "\t", 160); scat(lines[nlines], labb[0] ? labb : key, 160);
      nlines++; p = *nl ? nl + 1 : nl;
    }
    return;
  }
  int r = vibe_media_list(cur, 0, buf, sizeof buf - 1);
  if (r == VIBE_MEDIA_PENDING) return;
  list_want = 0; nlines = 0;
  if (r < 0) { cur[0] = 0; list_want = 1; sel = top = 0; return; }   /* the folder is gone (a stick pulled): back to the sources */
  buf[r] = 0;
  for (char *p = buf; *p && nlines < 64; ) {
    char *nl = p; while (*nl && *nl != '\n') nl++;
    int len = (int)(nl - p); char ln[160]; if (len > 159) len = 159; for (int i = 0; i < len; i++) ln[i] = p[i]; ln[len] = 0; utf8_end(ln);
    if (ln[0] == 'd' || ends_wav(field(ln, 2))) scpy(lines[nlines++], ln, 160);
    p = *nl ? nl + 1 : nl;
  }
}

static void browse_up(void)
{
  int n = 0; while (cur[n]) n++;
  while (n > 0 && cur[n - 1] != '/') n--;
  if (n > 0) cur[n - 1] = 0; else cur[0] = 0;
  list_want = 1; sel = top = 0;
}
static void browse_open(void)
{
  if (sel >= nlines) return;
  const char *l = lines[sel];
  if (l[0] == 's') { const char *k = field(l, 1); int i = 0; while (k[i] && k[i] != '\t' && i < 200) { cur[i] = k[i]; i++; } cur[i] = 0; list_want = 1; sel = top = 0; return; }
  char p[VIBE_MEDIA_PATH]; scpy(p, cur, sizeof p); scat(p, "/", sizeof p); scat(p, field(l, 2), sizeof p);
  if (l[0] == 'd') { scpy(cur, p, sizeof cur); list_want = 1; sel = top = 0; }
  else { int s = load_target(); if (s < 0) say("ONE MOMENT …"); else queue_load(p, s, 0); }
}

static const char *link_name(const char *s)            /* a name for the FM-1's knob list, which shows eleven characters: of a longer one its beginning, .. and its end */
{
  static char d[12]; int n = 0;
  while (s[n]) n++;
  if (n > 11 && ends_wav(s)) n -= 4;                   /* (a file: first without its .wav) */
  if (n <= 11) { for (int i = 0; i < n; i++) d[i] = s[i]; d[n] = 0; return d; }
  for (int i = 0; i < 4; i++) d[i] = s[i];
  d[4] = d[5] = '.';
  for (int i = 0; i < 5; i++) d[6 + i] = s[n - 5 + i];
  d[11] = 0;
  return d;
}

static int load_reading(void) { return job.state != J_IDLE; }                 /* a file is being read: the LOAD page's last line says how far */
static int load_rows(void) { return load_reading() || src_wait ? 8 : 9; }     /* the rows of its list (the last row's place is the status line's while there is one) */

/* ---- the tape's keys -------------------------------------------------------------------------------------------- */
static int tape_hold; static uint32_t tape_hold_b; static uint64_t erase_until;
static struct { int state; uint32_t b0; } grb;         /* a GRAB under way: 1 = asked for (the audio closes the seam) · 2 = laid on the tape (the audio swaps the two) */
static int tape_ready(void)                            /* after UNDO / ERASE / GRAB: nothing new until the audio has done it */
{
  if (tape_hold && pv_st.blocks - tape_hold_b >= 2) tape_hold = 0;
  return !tape_hold && !pv_st.tape_erasing && !grb.state;
}
static void tape_rec(int hold)
{
  if (pv_st.tape_rec) { pv_send(C_TAPE_REC, 0, 0); return; }
  if (!tape_ready()) { say("ONE MOMENT …"); return; }
  int c = pv_st.tape_buf;                              /* the tape as it is now: what UNDO brings back */
  memcpy(pv_tape_data(1 - c), pv_tape_data(c), (size_t)PV_TAPE_MAX * sizeof(int16_t));
  pv_send(C_TAPE_REC, hold ? 2 : 1, 0);
  if (!pv_st.tape_has && (int)pget(P_TAPE_LEN) == 0) say("RECORDING · REC AGAIN CLOSES THE LOOP");
  else say(hold ? "TAPE RECORDS · REC STOPS IT" : "TAPE RECORDS ONE PASS");
}
static void tape_undo(void)
{
  if (!pv_st.tape_other) { say("NOTHING TO UNDO"); return; }
  if (!tape_ready()) return;
  pv_send(C_TAPE_UNDO, 0, 0); tape_hold = 1; tape_hold_b = pv_st.blocks; say("UNDO");
}
static void tape_erase(void)
{
  if (!pv_st.tape_has && !pv_st.tape_rec) { say("THE TAPE IS BLANK"); return; }
  if (!tape_ready()) return;
  if (vibe_frames() > erase_until) { erase_until = vibe_frames() + (uint64_t)(2.5f * g_sr); say("ERASE THE TAPE? PRESS AGAIN"); return; }
  erase_until = 0;
  pv_send(C_TAPE_ERASE, 0, 0); tape_hold = 1; tape_hold_b = pv_st.blocks; say("TAPE ERASED · UNDO BRINGS IT BACK");
}

/* ---- tape to sample: the loop becomes a sample of its own, cut on its hits, kept with the firmware's files ------------ */
typedef struct { uint32_t magic; int32_t len, beats, bpm_x100; char name[40]; } take_hdr;   /* then len frames, 16 bit */
static void take_file(char *d, int slot) { char t[8]; scpy(d, slot < 9 ? "take0" : "take", 16); scat(d, vg_itoa(slot + 1, t), 16); scat(d, ".pvs", 16); }
static void take_save(int from, int slot)              /* the sample in `from` – the slot itself, or the bench with what is on its way into it – as that slot's take */
{
  pv_slot *s = &pv_slots[from]; take_hdr h; char f[16];
  h.magic = 0x31545650u; h.len = s->len; h.beats = s->beats; h.bpm_x100 = s->bpm_x100; scpy(h.name, s->name, 40);
  memcpy(filebuf, &h, sizeof h); memcpy(filebuf + sizeof h, pv_pool[from], (size_t)s->len * 2);
  take_file(f, slot);
  char *p = user_path[slot - PV_BUILTIN]; p[0] = 0; src_wait &= ~(1u << (slot - PV_BUILTIN));
  if (vibe_store_write(f, filebuf, (int)sizeof h + s->len * 2) == 0) { scpy(p, "store:", 256); scat(p, f, 256); }
}
static int take_load(int slot, const char *file)       /* at the start only: the audio does not run yet */
{
  take_hdr h; int n = vibe_store_read(file, filebuf, FILEBUF);
  if (n < (int)sizeof h) return -1;
  memcpy(&h, filebuf, sizeof h);
  if (h.magic != 0x31545650u || h.len < 64 || h.len > PV_SLOT_FRAMES || h.beats < 1 || h.beats > 128 || n < (int)sizeof h + h.len * 2) return -1;
  memcpy(pv_pool[slot], filebuf + sizeof h, (size_t)h.len * 2);
  pv_slot *s = &pv_slots[slot]; s->len = h.len; s->beats = h.beats; s->bpm_x100 = h.bpm_x100; h.name[39] = 0; scpy(s->name, h.name, 40); utf8_end(s->name);
  pv_overview(slot); pv_autocut(slot); slot_set(slot, 1);
  return 0;
}
static void bounce_start(void)
{
  if (!pv_st.tape_has) { say("THE TAPE IS BLANK"); return; }
  if (pv_st.tape_rec) { say("STOP THE RECORDING FIRST"); return; }
  if (job.state != J_IDLE || jq_n || bnc.state || grb.state) { say("ONE MOMENT …"); return; }
  bnc.slot = load_slot; bnc.was = pv_slots[bnc.slot].valid; bnc.state = 1;
  slot_set(bnc.slot, 0); VIBE_RELEASE();
  bnc.b0 = pv_st.blocks;
}
static void bounce_step(void)
{
  if (bnc.state != 1) return;
  VIBE_ACQUIRE();
  if (pv_st.blocks - bnc.b0 < 2) return;               /* the audio has let go of the slot */
  int slot = bnc.slot, L = pv_st.tape_len, e8 = pv_st.tape_e8, off = pv_st.tape_off; float bpm = pv_st.tape_bpm;
  if (!pv_st.tape_has || L < 256 || L > PV_TAPE_MAX || e8 < 1 || e8 > 128) { say("THE TAPE IS BLANK"); VIBE_RELEASE(); slot_set(slot, bnc.was); bnc.state = 0; return; }   /* (nothing was written: SAMPLE, if it was on that slot, still is) */
  const int16_t *t = pv_tape_data(pv_st.tape_buf);
  int k = (L + PV_SLOT_FRAMES - 1) / PV_SLOT_FRAMES, out = L / k, peak = 1;   /* longer than a slot: every 2nd or 3rd frame, the tempo says so */
  if (off < 0 || off >= L) off = 0;
  for (int o = 0; o < out; o++) {
    int a = 0, i = (int)(((int64_t)o * k + off) % L);
    for (int j = 0; j < k; j++) { a += t[i]; if (++i >= L) i = 0; }
    a /= k; pv_pool[slot][o] = (int16_t)a;
    if (a < 0) a = -a; if (a > peak) peak = a;
  }
  if (peak > 64) { float g = 22937.0f / (float)peak; if (g > 8) g = 8; for (int o = 0; o < out; o++) pv_pool[slot][o] = (int16_t)vd_clamp((float)pv_pool[slot][o] * g, -32767.0f, 32767.0f); }
  pv_slot *s = &pv_slots[slot]; char n[8];
  s->len = out; s->beats = e8; s->bpm_x100 = (int)(bpm * 100.0f * (float)k + 0.5f);
  scpy(s->name, "TAPE ", 40); scat(s->name, vg_itoa(++take_no, n), 40);
  pv_overview(slot); pv_autocut(slot);
  VIBE_RELEASE(); slot_set(slot, 1); bnc.state = 0;
  take_save(slot, slot);
  sample_to(slot);
  pset(P_MUTE_BREAK, 0); pv_tape_mute = 1;             /* the hand-over: the loop plays on as the break, the tape turns unheard */
  pv_send(C_ALIGN, 0, 0);                              /* ... from the slice the tape is at */
  { char m[48]; scpy(m, "THE TAPE IS NOW SAMPLE ", sizeof m); scat(m, vg_itoa(valid_index_of(slot) + 1, n), sizeof m); say(m); }
  load_next();
}

/* ---- GRAB: the bars just played, kept after they were played (the tape always listens: pv_tape.c) --------------------- */
static void bars_text(char *b, int max, int e8)        /* "2 BARS" */
{
  char t[16];
  if (e8 >= 8 && e8 % 8 == 0) { scpy(b, vg_itoa(e8 / 8, t), max); scat(b, e8 == 8 ? " BAR" : " BARS", max); }
  else { scpy(b, vg_itoa(e8, t), max); scat(b, "/8", max); }
}
static void tape_grab(void)
{
  if (pv_st.tape_rec) { say("THE TAPE RECORDS ALREADY"); return; }
  if (bnc.state || !tape_ready()) { say("ONE MOMENT …"); return; }
  if (pv_st.grab_fill < pv_grab_min(pv_st.grab_len)) { say(pv_st.muted || pv_st.paused ? "NOTHING TO GRAB · PLAY FIRST" : "NOTHING TO GRAB YET"); return; }
  pv_send(C_TAPE_GRAB, 0, 0); grb.state = 1; grb.b0 = pv_st.blocks;
}
static void grab_step(void)
{
  if (!grb.state) return;
  uint32_t waited = pv_st.blocks - grb.b0;             /* (read first: what is read after it is no older) */
  if (grb.state == 2) { if (waited >= 2) grb.state = 0; return; }
  int g = pv_st.grab;
  VIBE_ACQUIRE();
  if (g == 2) {                                        /* the seam is closed, the shadow stands still: onto the other tape with it */
    int had = pv_st.tape_has, e8 = pv_st.grab_e8; char m[48], t[16];
    float pk = pv_tape_grab_mix();
    VIBE_RELEASE();
    pv_send(C_TAPE_GRAB, pk > 0.0f ? 1 : 2, 0); grb.state = 2; grb.b0 = pv_st.blocks;
    if (pk <= 0.0f) { say("NOTHING PLAYED · NOTHING GRABBED"); return; }
    scpy(m, "GRABBED · ", sizeof m);
    if (had) scat(m, "A LAYER", sizeof m); else { bars_text(t, sizeof t, e8); scat(m, t, sizeof m); }
    scat(m, pv_tape_mute ? " · THE TAPE IS MUTED" : " · UNDO: BACK", sizeof m); say(m);
  } else if (g == 0 && waited >= 3) { grb.state = 0; say("NOTHING TO GRAB YET"); }   /* (the audio would not: something changed in between) */
}

/* ---- the audio input ---------------------------------------------------------------------------------------------- */
static int in_asked;
static void input_apply(void)
{
  static const int MODE[3] = { VIBE_IN_LINE, VIBE_IN_MIC, VIBE_IN_HIZ };
  int t = (int)pget(P_IN_TYPE); if (t < 0 || t > 2) t = 0;
  if ((int)pget(P_INPUT) > 0 && !in_asked) { vibe_request(VIBE_REQ_AUDIO_INPUT); in_asked = 1; }   /* (the browser asks its user once) */
  vibe_input_mode(0, MODE[t]); vibe_input_mode(1, MODE[t]);
}

static uint32_t req_seen;
static void poll(int draw)                             /* the jobs that wait for the audio or the host: from every event and every draw (draw: for a picture) */
{
  sample_on();                                         /* (SAMPLE turned since the last look: it is on what its number means now) */
  if (draw) { drawn = 1; drawn_at = vibe_frames(); if (++in_tick >= 15) { in_tick = 0; inbox(0); } }
  job_step(draw); list_step(); bounce_step(); grab_step();
  uint32_t g = pv_st.req_gen;
  if (g != req_seen) {                                 /* a loop made by hand set the tempo: TEMPO goes there */
    VIBE_ACQUIRE(); req_seen = g;
    char t[16], m[48]; float b = pv_st.req_bpm; int e8 = pv_st.tape_e8;
    pset(P_TEMPO, b);
    scpy(m, "LOOP · ", sizeof m);
    if (e8 >= 8 && e8 % 8 == 0) { scat(m, vg_itoa(e8 / 8, t), sizeof m); scat(m, e8 == 8 ? " BAR · " : " BARS · ", sizeof m); }
    scat(m, vg_ftoa(b, 1, t), sizeof m); scat(m, " BPM", sizeof m); say(m);
  }
}

/* ---- init ------------------------------------------------------------------------------------------------- */
void vibe_on_init(float sr)
{
  g_sr = sr;
  vibe_notes(VIBE_NOTES);                    /* keys, MIDI and the DAW's notes: slices and effects, like the Pikocore's MIDI-note mode */
  vibe_params(PARAMS, P_COUNT);
  vibe_param_groups(GROUPS);
  vibe_editor_cards(CARDS, sizeof CARDS / sizeof CARDS[0]);
  vibe_editor_accent(ACCENT);
  for (int p = 0; p < P_COUNT; p++) if (PARAMS[p].steps == 2) vibe_editor_control(p, VIBE_CTL_TOGGLE); else if (PARAMS[p].steps > 2) vibe_editor_control(p, VIBE_CTL_MENU);
  vibe_param_help(P_BREAK, "The Pikocore's BREAK: every probability and the wave folder at once, each on its own curve.");
  vibe_param_help(P_VOLUME, "Left of the middle: quieter (a dead zone that eats the quiet parts). Right: the wave folder.");
  vibe_param_help(P_FILTER, "A resonant low-pass in 46 steps. Fully right: off. It moves with the tempo, as on the Pico.");
  vibe_param_help(P_STRETCH, "Lo-fi grain time-stretch: the break slows down, the pitch stays. Off at the left.");
  vibe_param_help(P_GATE, "Cuts each slice short. Fully right: off.");
  vibe_param_help(P_TUNNEL, "The chance that a beat comes from another sample.");
  vibe_param_help(P_LOFI, "CLEAN: 16 bit, smooth. PIKO: 8 bit at 33 kHz, held like the Pico's PWM. CRUSH: harder.");
  vibe_param_help(P_CUT, "GRID: equal slices, as the Pikocore cuts. HITS: each slice starts on the hit found next to its line.");
  vibe_param_help(P_TAPE_LEN, "FREE: REC starts the first loop, REC ends it, as on a loop pedal. Else the tape is that many bars.");
  vibe_param_help(P_TAPE_FB, "How much of what is on the tape stays when you record over it. 100 %: layers pile up.");
  vibe_param_help(P_TAPE_WEAR, "Ages the tape: duller, wow and flutter, hiss, and what is recorded over loses its top.");
  vibe_param_help(P_INPUT, "IN 1 / IN 2 (the plugin: its sidechain). THRU: heard and recorded. TAPE ONLY: recorded, not heard.");
  vibe_param_help(P_TAPE_SRC, "What the tape records. AUTO: the input when it is on, else the break.");
  vibe_param_help(P_TAPE_SPEED, "The tape at half or double speed, or backwards – also while it records.");
  vibe_param_help(P_LINK_PIC, "An FM-1 under VIBE FM Link: its own screen shows a picture of PIKOVIBE instead of the knob list.");
  vf_mode(VF_ON_HOLD);
  vibe_stage(stage_px, SW, SH, BG, VIBE_STAGE_REPLACES);   /* a host with a big screen opens with the stage; the device is a key away */
  vibe_outputs(0);
  pv_engine_init(sr);
  pv_breaks_init();
  for (int i = 0; i < PV_BUILTIN; i++) pv_autocut(i);
  { char p[8]; int x, y, pad; vibe_media_dropped(p, 0, &pad, &x, &y); }   /* ask for drops: a WAV onto the window loads it */
  load_state(1);
  boot = 0; on_idx = (int)pget(P_SAMPLE); on_slot = saved_slot;   /* SAMPLE is on the slot it was saved on – also when that one's WAV is still to come */
  if (on_slot >= 0 && pv_slots[on_slot].valid) sample_to(on_slot);
  sample_on();
  load_slot = next_free_slot();
  list_want = 1;
  fx_update(); held_update();
  say("PIKOVIBE");
  inbox(1);                                            /* the firmware's own files as they are now: what comes later was dropped */
  poll(0);                                             /* what was saved starts to come in now, not with the first picture: a host that does not draw sends events only */
}

/* ---- events ------------------------------------------------------------------------------------------------ */
static int pad_combo(uint32_t m, int a, int b, int c, int d) { uint32_t want = (1u << a) | (1u << b) | (1u << c) | (1u << d); return (m & 0xFFu) == want; }
static void toggle(int p) { pset(p, pget(p) > 0.5f ? 0 : 1); }
static void param_changed(int p)                       /* what follows a change, whoever made it */
{
  if (p == P_BREAK) apply_break();
  if (p == P_VOLUME) pv_dist_src = 0;
  if (p == P_INPUT || p == P_IN_TYPE) input_apply();
}
static void turn(int p, float det)
{
  const vibe_param *d = &PARAMS[p];
  if (p == P_TAPE_LEN && shift) {                      /* SHIFT + LENGTH: the loop that is there counts as more or fewer bars */
    enc_acc[p] += det; int s = (int)enc_acc[p]; if (!s) return;
    enc_acc[p] = 0;
    if (!pv_st.tape_has) say("NO LOOP YET"); else if (pv_st.clock_src != CLK_INT) say("THE TEMPO IS NOT OURS"); else pv_send(C_TAPE_REBAR, s > 0, 0);
    return;
  }
  if (p == P_TEMPO) {                                  /* a BPM a click, SHIFT: a tenth */
    float v = pget(p) + det * (shift ? 0.1f : 1.0f);
    pset(p, shift ? v : (float)(int)(v + 0.5f));
  } else if (d->steps > 0) {
    enc_acc[p] += det;
    int s = (int)enc_acc[p]; if (!s) return;
    enc_acc[p] -= (float)s;
    float st = (d->max - d->min) / (float)(d->steps - 1);
    pset(p, pget(p) + s * st);
  } else pset(p, pget(p) + det * (shift ? 0.002f : 0.0125f) * (d->max - d->min));
  param_changed(p);
  if (p == P_SEQREC && pget(P_SEQREC) > 0.5f) pset(P_SEQPLAY, 0);    /* recording stops the playing, as on the Pico */
  if (p == P_SEQPLAY && pget(P_SEQPLAY) > 0.5f) pset(P_SEQREC, 0);
}
static uint64_t tap_last; static float tap_avg;
static void tap_tempo(void)
{
  uint64_t now = vibe_frames();
  if (tap_last && now > tap_last) {
    float dt = (float)(now - tap_last) / g_sr;
    if (dt > 0.2f && dt < 1.5f) { tap_avg = tap_avg > 0 ? tap_avg * 0.6f + dt * 0.4f : dt; pset(P_TEMPO, 60.0f / tap_avg); }
    else tap_avg = 0;
  }
  tap_last = now;
}

static void seq_edit(int step, int value) { int b = pv_st.beats > 0 ? pv_st.beats : 16; value %= b; if (value < 0) value += b; pv_send(C_SEQ_SET, step, value); }

static void open_k(int k)                              /* a page key, or its tab: again = the view behind it */
{
  if (k == kpage) { if (ALT[k] >= 0) layer = !layer; } else { kpage = k; layer = 0; }
  if (view() == V_LOAD) list_want = 1;
}

static void tape_key(int k)                            /* F1-F6 on the TAPE and INPUT pages – and the six keys under the stage's ring */
{
  switch (k) {
  case 0: tape_rec(shift); break;
  case 1: pv_tape_mute = !pv_tape_mute; say(pv_tape_mute ? "TAPE MUTED" : "TAPE ON"); break;
  case 2: tape_undo(); break;
  case 3: tape_erase(); break;
  case 4: toggle(P_MUTE_BREAK); say(pget(P_MUTE_BREAK) > 0.5f ? "BREAK MUTED · THE CLOCK RUNS ON" : "BREAK ON"); break;
  case 5: bounce_start(); break;
  }
}

static void soft_key(int k, int down)
{
  int v = view();
  if (k == 3 && !down && f4_stutter) { f4_stutter = 0; fx_update(); }   /* (let go on whatever page) */
  if (v == V_LOAD) {
    if (!down) return;
    switch (k) {
    case 0: browse_up(); break;
    case 1: browse_open(); break;
    case 2: load_slot = load_slot > PV_BUILTIN ? load_slot - 1 : PV_SLOTS - 1; load_hand = 1; break;
    case 3: load_slot = load_slot < PV_SLOTS - 1 ? load_slot + 1 : PV_BUILTIN; load_hand = 1; break;
    case 4: if (vibe_media_add(1) < 0) say("NO FOLDER DIALOG HERE"); break;
    case 5: if (shift) load_state(0); else save_state(0); break;
    }
    return;
  }
  if (v == V_SEQ && k < 5) {
    if (!down) return;
    switch (k) {
    case 0: toggle(P_SEQREC); if (pget(P_SEQREC) > 0.5f) pset(P_SEQPLAY, 0); break;
    case 1: toggle(P_SEQPLAY); if (pget(P_SEQPLAY) > 0.5f) pset(P_SEQREC, 0); break;
    case 2: pv_send(C_SEQ_CLEAR, 0, 0); seq_cur = 0; say("SEQUENCE CLEARED"); break;
    case 3: pv_send(C_SEQ_ADD, pv_st.beat, 0); break;
    case 4: pv_send(C_SEQ_DEL, 0, 0); break;
    }
    return;
  }
  if (is_tape_view(v)) { if (down) tape_key(k); return; }
  switch (k) {
  case 0: if (down) toggle(P_HALF); break;
  case 1: if (down) toggle(P_LOCK); break;
  case 2:
    if (!down) break;
    if (v == V_FX) { fx_latch_mode = !fx_latch_mode; if (!fx_latch_mode) fx_latched = 0; fx_update(); say(fx_latch_mode ? "LATCH: EFFECTS STAY ON" : "LATCH OFF"); }
    else { pset(P_BREAK, 0); apply_break(); pset(P_VOLUME, PARAMS[P_VOLUME].def); pv_dist_src = 0; say("FX RESET"); }
    break;
  case 3: if (down) { f4_stutter = 1; fx_update(); } break;
  case 4: if (down) toggle(P_DIR); break;
  case 5: if (down) { if (shift) load_state(0); else save_state(0); } break;
  }
}

static void pedal(int down)
{
  int m = (int)pget(P_PEDAL);
  if (!down) { if (pedal_fx >= 0) { fx_press(pedal_fx, 0); pedal_fx = -1; } return; }
  if (m == FX_COUNT + 1) { tape_grab(); return; }      /* by foot: "keep that" */
  if (m <= 0 || m > FX_COUNT) { tape_rec(1); return; }  /* by foot: a press starts, a press stops – no surprises */
  if (pedal_fx >= 0) fx_press(pedal_fx, 0);
  pedal_fx = fx_press(m - 1, 1) ? m - 1 : -1;
}

static void encoder_turn(int id, float v)
{
  int vw = view();
  if (id <= VE_4) {
    if (vw == V_LOAD) { if (id == VE_1) { sel += v > 0 ? 1 : -1; if (sel >= nlines) sel = nlines - 1; if (sel < 0) sel = 0; } return; }
    int p = VIEW_P[vw][id];
    if (p >= 0) turn(p, v);
    else if (p == -2) { int n = pv_st.seq_len + (v > 0 ? 1 : -1); if (n < 0) n = 0; if (n > 128) n = 128; if (n > pv_st.seq_len) pv_send(C_SEQ_SET, n - 1, pv_st.beat); else pv_send(C_SEQ_LEN, n, 0); }
    else if (p == -3) seq_edit(seq_cur, pv_st.seq[seq_cur] + (v > 0 ? 1 : -1));
  } else if (id == VE_A) {
    if (vw == V_SEQ) { seq_cur += v > 0 ? 1 : -1; int n = pv_st.seq_len > 0 ? pv_st.seq_len : 1; if (seq_cur < 0) seq_cur = n - 1; if (seq_cur >= n) seq_cur = 0; }
    else turn(P_SAMPLE, v);
  } else if (id == VE_B) {
    if (vw == V_SEQ) seq_edit(seq_cur, pv_st.seq[seq_cur] + (v > 0 ? 1 : -1));
    else turn(P_BREAK, v);
  } else if (id == VE_DATA) {
    if (vw == V_LOAD) { sel += v > 0 ? 1 : -1; if (sel >= nlines) sel = nlines - 1; if (sel < 0) sel = 0; }
    else turn(P_TEMPO, v);
  }
}

/* ---- touch: every finger is ours ("touch": "drag"), only the soft keys stay the host's ------------------------------- */
static int t_kind, t_col, t_y, t_fx = -1;              /* what the finger holds: 1 a value, 2 a slice, 3 an effect */
static int grab_x = -100, grab_w;                      /* where the TAPE page's GRAB light was drawn */
#define VF_GRAB 200                                    /* … and its name for FOCUS (the effect fields are 100 to 115) */
static int touch_tab(int x, int y) { if (y >= 40 && y < 68 && x >= 10 && x < 470) { int i = (x - 10) / (460 / 6); return i < 6 ? i : -1; } return -1; }
static int fx_cell_at(int x, int y)
{
  if (x < FXG_X || y < FXG_Y) return -1;
  int c = (x - FXG_X) / FXG_W, r = (y - FXG_Y) / FXG_H;
  return c < 4 && r < 4 ? r * 4 + c : -1;
}
static int slice_at(int x, int y, int down)            /* the slice under the finger (-1: none, or one beyond the sixteen: tapped) */
{
  if (x < WAVE_X || x >= WAVE_X + WAVE_W) return -1;
  int beats = pv_st.beats > 0 ? pv_st.beats : 16;
  if (y >= ROW_Y && y < ROW_Y + 20) return (x - WAVE_X) / 28;
  if (y >= WAVE_Y && y < WAVE_Y + WAVE_H) {
    int s = (x - WAVE_X) * beats / WAVE_W;
    if (beats <= 16) return s;
    if (down) pv_send(C_TAP, s, 0);
  }
  return -1;
}
static void touch_end(void)
{
  if (t_kind == 2) { touch_slice = -1; held_update(); }
  if (t_kind == 3 && t_fx >= 0) fx_press(t_fx, 0);
  t_kind = 0; t_fx = -1;
}
static void touch(int id, int x, int y)
{
  int v = view();
  if (id == VIBE_TOUCH_UP) { touch_end(); return; }
  if (id == VIBE_TOUCH_MOVE) {
    if (t_kind == 1) { if (y != t_y) { encoder_turn(VE_1 + t_col, (float)(t_y - y) / 5.0f); t_y = y; } }
    else if (t_kind == 2) { int s = slice_at(x, y, 0); if (s >= 0 && s != touch_slice) { touch_slice = s; held_update(); } }
    else if (t_kind == 3 && !fx_latch_mode) { int c = fx_cell_at(x, y); if (c >= 0 && c != t_fx) { fx_press(t_fx, 0); t_fx = c; fx_press(c, 1); } }   /* (LATCH switched on meanwhile: it keeps the one it holds) */
    return;
  }
  touch_end();                                         /* a finger down */
  if (help) { help = 0; return; }
  int t = touch_tab(x, y);
  if (t >= 0) { open_k(t); return; }
  if (v == V_LOAD) {                                   /* a row of its list, down to the last one drawn (the page has no value cards) */
    if (y >= 96 && y < 96 + load_rows() * 20) { int i = top + (y - 96) / 20; if (i < nlines) { if (i == sel) browse_open(); else sel = i; } }
    return;
  }
  if (y >= VAL_Y - 2 && y < 282) { t_kind = 1; t_col = (x - 10) / 115; if (t_col < 0) t_col = 0; if (t_col > 3) t_col = 3; t_y = y; return; }
  if (v == V_SEQ) { if (y >= 74 && y < 178 && x >= 16 && x < 464) { int i = ((y - 74) / 26) * 32 + (x - 16) / 14; if (i < 128) seq_cur = i; } return; }
  if (v == V_FX) {
    int c = fx_cell_at(x, y);
    if (c >= 0) { fx_press(c, 1); if (!fx_latch_mode) { t_kind = 3; t_fx = c; } }
    return;
  }
  if (is_tape_view(v)) { if (y >= 168 && y < 200 && x >= grab_x - 12 && x < grab_x + grab_w + 12) tape_grab(); return; }   /* (the GRAB light is a key too) */
  int s = slice_at(x, y, 1);
  if (s >= 0) { t_kind = 2; touch_slice = s; held_update(); }
}

/* Whatever hangs is let go – a key whose release never came (a controller unplugged, a window that lost the keyboard),
 * an effect left on LATCH. (SHIFT alone does not count as hanging: on an FM-1 it is down with every STOP – SAVE + PLAY. One
 * whose release got lost is shown, and a tap on SHIFT ends it.) */
static int hangs(void) { return pv_held != 0 || pv_fx_bits != 0 || pv_stutter != 0; }
static void let_go(void)
{
  touch_end(); stage_let_go();
  pad_down = pad_fx = pad_hold = 0; shift = 0;
  for (int i = 0; i < 16; i++) note_cnt[i] = 0;
  for (int i = 0; i < 4; i++) key_on[i] = 0;
  memset(ext_on, 0, sizeof ext_on);
  for (int i = 0; i < FX_COUNT; i++) fx_cnt[i] = 0;
  fx_latched = 0; fx_sp = 0; f4_stutter = 0; pedal_fx = -1;
  fx_update(); held_update();
  say("ALL LET GO");
}
/* PLAY and STOP – the keys, and their fields on the stage. STOP while it stands still and something hangs asks, STOP once
 * more does it (as ERASE does): so a STOP on its own never takes anything away, whoever stopped the break before it – the
 * player, a DAW, the four-pad combo, a host's play / stop toggle that lost count. 1: it let go. */
static uint64_t stop_until;                            /* until then the next STOP lets go (0: it did not ask) */
static void play_press(void) { stop_until = 0; pv_send(pv_st.muted ? C_START : C_RESTART, 0, 0); }
static int stop_press(void)
{
  int ask = pv_st.muted && hangs(), go = ask && stop_until && vibe_frames() < stop_until;
  if (go) let_go();
  stop_until = ask && !go ? vibe_frames() + (uint64_t)(2.5f * g_sr) : 0;
  if (stop_until) say("STOP AGAIN: ALL LET GO");
  pv_send(C_STOP, 0, 0);
  return go;
}

/* the way in and the way round, for the tape (0: the host does not know) – looked up with every picture and every event (a
 * host that does not draw still sends those) */
static void latency_take(void) { int li = vibe_latency_in(); pv_in_latency = li; pv_rt_latency = li + vibe_latency_out(); }

void vibe_on_event(const vibe_event *e)
{
  latency_take();
  if (e->type == VIBE_EV_MEDIA) {
    if (e->id == VIBE_MEDIA_EV_SOURCES) { if (!cur[0] || !e->down) list_want = 1; if (e->down) { src_gen++; media_back(); } }   /* (one went: the folder shown may be gone with it) */
    if (e->id == VIBE_MEDIA_EV_DROPPED) {              /* several at once: each a slot of its own */
      char p[VIBE_MEDIA_PATH]; int pad, x, y;
      while (vibe_media_dropped(p, sizeof p, &pad, &x, &y) == 1) if (ends_wav(p)) { int s = load_target(); if (s < 0) say("THE SLOTS ARE FULL"); else queue_load(p, s, 0); }
    }
    poll(0);
    return;
  }
  if (e->type == VIBE_EV_SAVE) { save_state(1); poll(0); return; }   /* (a host that does not draw – the plugin, its window closed – sends events only: they carry the loading on) */
  if (e->type == VIBE_EV_CLOCK) { pv_send(C_CLOCK, 0, 0); return; }
  if (e->type == VIBE_EV_PEDAL) { if (e->id == VIBE_PEDAL_SWITCH) pedal(e->down); poll(0); return; }
  if (e->type == VIBE_EV_PARAM) { param_changed(e->id); poll(0); return; }
  poll(0);
  if (e->type == VIBE_EV_STAGE) { stage_event(e); return; }

  int id = -1, r = help ? VF_NO : vf_event(e, &id);     /* (under the overview FOCUS rests: its frame is covered, DATA and ENTER do what the overview says) */
  if (r == VF_PRESS) {                                  /* FOCUS pressed a field – one of the page that is open (a host that does not draw leaves FOCUS the last page's) */
    if (id >= 100 && id < 100 + FX_COUNT && view() == V_FX) { fx_toggle(id - 100); return; }   /* an effect field: on / off */
    if (id == VF_GRAB && is_tape_view(view())) { tape_grab(); return; }                        /* the TAPE page's GRAB light */
    r = VF_NO;                                          /* (not this page's: the key is the page's own) */
  }
  if (r != VF_NO) return;

  switch (e->type) {
  case VIBE_EV_PAD:
    if (e->id < 16) {
      uint32_t bit = 1u << e->id;
      if (pad_down & bit) {                  /* let go – or pressed again and never let go (a release that got lost): let go first */
        pad_down &= ~bit; pad_fx &= ~bit;
        if (pad_hold & bit) { pad_hold &= ~bit; fx_press(e->id, 0); }
      }
      if (e->down) {
        pad_down |= bit;
        if ((view() == V_FX) != (shift != 0)) { pad_fx |= bit; if (fx_press(e->id, 1)) pad_hold |= bit; }   /* on FX the pads are the effects – SHIFT turns that round */
        else {                               /* the Pikocore's four-button combos (pads 1-8) */
          uint32_t m = pad_down & ~pad_fx;
          if (pad_combo(m, 2, 3, 4, 5) || pad_combo(m, 1, 2, 5, 6)) { toggle(P_LOCK); say(pget(P_LOCK) > 0.5f ? "CLOCK LOCK ON" : "CLOCK LOCK OFF"); }
          if (pad_combo(m, 0, 1, 6, 7)) { pset(P_BREAK, 0); apply_break(); say("FX RESET"); }
          if (pad_combo(m, 0, 3, 4, 7)) pv_send(C_TOGGLE, 0, 0);
        }
      }
      held_update();
    }
    break;
  case VIBE_EV_NOTE: {                       /* three octaves: sixteen slices, sixteen effects, four free – from C3, and again above and below */
    int n = e->id & 127, k = (n - 48) % 36; if (k < 0) k += 36;
    if (e->midi[1] == VIBE_NOTE_MIDI || e->midi[1] == VIBE_NOTE_HOST) {   /* MIDI's notes and the host's: counted, a note off takes back one note on */
      uint8_t *c = &ext_on[e->midi[0] & 15][n];
      if (!e->down) { if (*c) { (*c)--; note_hold(k, 0); } }
      else if (*c < 255 && note_hold(k, 1)) (*c)++;
    } else {                                 /* the device's own keys: each note once – struck again with no release between (one that got lost): let go first */
      uint32_t *w = &key_on[n >> 5], bit = 1u << (n & 31);
      if (*w & bit) { *w &= ~bit; note_hold(k, 0); }
      if (e->down && note_hold(k, 1)) *w |= bit;
    }
    break; }
  case VIBE_EV_MIDI:                         /* MIDI's own "let go" – all notes off, all sound off: what that channel's notes held */
    if ((e->midi[0] & 0xF0) == 0xB0 && (e->midi[1] == 120 || e->midi[1] == 123)) {
      uint8_t *c = ext_on[e->midi[0] & 15];
      for (int n = 0; n < 128; n++) { int k = (n - 48) % 36; if (k < 0) k += 36; while (c[n]) { c[n]--; note_hold(k, 0); } }
    }
    break;
  case VIBE_EV_ENCODER: encoder_turn(e->id, e->value); break;
  case VIBE_EV_BUTTON: {
    int b = e->id, d = e->down, v = view();
    if (b == VB_SHIFT) { shift = d; break; }
    /* The overview (HOME) is a picture over the page, not a stop: pads, keys, knobs, PLAY, STOP, REC and the pedal go on
     * working, and K1 to K6 leaf through its pages. Only what a page's own keys do is not done unseen: F1 to F6 and ENTER
     * bring the page back first. */
    if (b >= VB_F1 && b <= VB_F6) { if (help && d) help = 0; else soft_key(b - VB_F1, d); break; }
    if (!d) break;
    if (b == VB_HOME) { help = !help; break; }
    if (b == VB_RETURN) { if (help) help = 0; else if (v == V_LOAD && cur[0]) browse_up(); else { kpage = 0; layer = 0; } break; }
    if (b >= VB_K1 && b <= VB_K6) { open_k(b - VB_K1); break; }
    if (b == VB_PLAY) { play_press(); break; }
    if (b == VB_STOP) { stop_press(); break; }           /* (once more while it stands still: and nothing hangs) */
    if (b == VB_REC) { tape_rec(shift); break; }
    if (b == VB_ENTER || b == VB_DATA_PUSH) {
      if (help) { help = 0; break; }
      if (v == V_LOAD) browse_open();
      else if (v == V_SEQ) pv_send(C_SEQ_ADD, pv_st.beat, 0);
      else if (is_tape_view(v)) tape_grab();             /* on the tape's pages: keep what was just played */
      else tap_tempo();
      break;
    }
    if (b == VB_LEFT || b == VB_RIGHT) { kpage = (kpage + (b == VB_RIGHT ? 1 : 5)) % 6; layer = 0; if (view() == V_LOAD) list_want = 1; break; }
    if (b == VB_MENU) { open_k(kpage); break; }          /* (an FM-1's GLO tapped: the view behind this one) */
    break; }
  case VIBE_EV_TOUCH: touch(e->id, VIBE_TOUCH_X(e), VIBE_TOUCH_Y(e)); break;
  default: break;
  }
}

void vibe_on_audio(const float *in, float *l, float *r, int frames) { pv_engine_audio(in, l, r, frames); }

/* ---- drawing ------------------------------------------------------------------------------------------------ */
static void value_text(int p, char *b, int max)
{
  char t[24]; float v = pget(p); int k = (int)(v * 4095.0f + 0.5f);
  b[0] = 0;
  switch (p) {
  case P_SAMPLE: { int n = 0, want = (int)v, slot = -1; for (int i = 0; i < PV_SLOTS; i++) if (pv_slots[i].valid) { if (n == want) slot = i; n++; }
    if (n && slot < 0) { int w = want % n; n = 0; for (int i = 0; i < PV_SLOTS; i++) if (pv_slots[i].valid) { if (n == w) slot = i; n++; } }
    scpy(b, slot >= 0 ? pv_slots[slot].name : "–", max); return; }
  case P_TEMPO: { int x10 = (int)(v * 10.0f + 0.5f); scpy(b, x10 % 10 ? vg_ftoa(v, 1, t) : vg_itoa(x10 / 10, t), max); return; }
  case P_VOLUME: if (k < 2000) { scpy(b, "-", max); scat(b, vg_itoa((2000 - k) * 33 / 2000, t), max); } else if (k > 3000) { scpy(b, "FOLD ", max); scat(b, vg_itoa((k - 3000) * 30 / 1095, t), max); } else scpy(b, "0", max); return;
  case P_FILTER: { int f = k * 55 / 4095; if (f > 45) { scpy(b, "OFF", max); return; } float hz = 510.0f * vd_exp2(f * 0.08471f); if (hz >= 1000) { scpy(b, vg_ftoa(hz / 1000.0f, 1, t), max); scat(b, "k", max); } else scpy(b, vg_itoa((int)hz, t), max); return; }
  case P_STRETCH: { float s = 1.0f + v * v * v * 9.0f; if (s < 1.1f) { scpy(b, "OFF", max); return; } scpy(b, "x", max); scat(b, vg_ftoa(s, 1, t), max); return; }
  case P_GATE: if (k > 3700) { scpy(b, "OFF", max); return; } scpy(b, vg_itoa(k * 100 / 4095, t), max); scat(b, "%", max); return;
  case P_GATEPROB: case P_JUMP: case P_RETRIG: case P_TUNNEL: case P_REVERSE:
    if (k < 200) { scpy(b, "0", max); return; } scpy(b, vg_itoa(k * 100 / 4095, t), max); scat(b, "%", max); return;
  case P_IN_GAIN: { if (v < 0.01f) { scpy(b, "OFF", max); return; } float db = 6.0206f * vd_log2(v); int d = (int)(db < 0 ? db - 0.5f : db + 0.5f);
    scpy(b, d > 0 ? "+" : "", max); scat(b, vg_itoa(d, t), max); scat(b, " dB", max); return; }
  case P_ECHO_FB: scpy(b, vg_itoa((int)(v / 0.9f * 100.0f + 0.5f), t), max); scat(b, "%", max); return;
  default: break;
  }
  const vibe_param *d = &PARAMS[p];
  if (d->choices) { int i = (int)(v - d->min + 0.5f); if (i < 0) i = 0; if (i >= d->steps) i = d->steps - 1; scpy(b, d->choices[i], max); return; }
  scpy(b, vg_itoa((int)((v - d->min) / (d->max - d->min) * 100 + 0.5f), t), max); scat(b, "%", max);
}

static const char *const SOFT_MAIN[6] = { "HALF", "LOCK", "RESET", "STUT", "REV", "SAVE" };
static const char *const SOFT_LOAD[6] = { "UP", "LOAD", "SLOT-", "SLOT+", "+DIR", "SAVE" };
static const char *const SOFT_TAPE[6] = { "REC", "TAPE", "UNDO", "ERASE", "BREAK", ">SLOT" };
static const char *const SOFT_FX[6] = { "HALF", "LOCK", "LATCH", "STUT", "REV", "SAVE" };
static const char *const SOFT_SEQ[6] = { "REC", "PLAY", "CLEAR", "ADD", "DEL", "SAVE" };
static const char *const *soft_names(int v) { return v == V_LOAD ? SOFT_LOAD : is_tape_view(v) ? SOFT_TAPE : v == V_FX ? SOFT_FX : v == V_SEQ ? SOFT_SEQ : SOFT_MAIN; }
static int soft_on(int v, int k)
{
  if (v == V_SEQ) return k == 0 ? pget(P_SEQREC) > 0.5f : k == 1 ? pget(P_SEQPLAY) > 0.5f : 0;
  if (v == V_LOAD) return 0;
  if (is_tape_view(v)) return k == 0 ? pv_st.tape_rec != TR_OFF : k == 1 ? !pv_tape_mute : k == 3 ? vibe_frames() <= erase_until : k == 4 ? pget(P_MUTE_BREAK) < 0.5f : k == 5 ? bnc.state : 0;
  if (v == V_FX && k == 2) return fx_latch_mode;
  return k == 0 ? pget(P_HALF) > 0.5f : k == 1 ? pget(P_LOCK) > 0.5f : k == 3 ? pv_stutter : k == 4 ? pget(P_DIR) > 0.5f : 0;
}

static const char *const HELP_PLAY[] = {
  "PADS / KEYS C3-D#4", "hold: play that slice", "TWO OF THEM", "retrigger – the 2nd sets the speed",
  "SHIFT+PAD / KEYS E4-", "a punch-in effect (K5: all sixteen)", "TOUCH", "waveform: slices · values: drag",
  "ENC 1-4", "the four values shown", "A / B / DATA", "sample / break / tempo (push: tap)",
  "K1-K6", "pages – again: the page behind", "F1-F6", "half · lock · reset · stutter · rev · save",
  "PLAY / STOP / REC", "from the top / stop / the tape records", "SHIFT + F6", "load what was saved",
  "PADS 1458 · 2367 · 1278", "stop-play · clock lock · reset fx" };
static const char *const HELP_LOAD[] = {
  "DATA / ENC 1", "choose a WAV or folder", "ENTER / F2", "open it / load it into the slot", "F1 / RETURN", "a folder up",
  "F3 / F4", "the slot to load into (5-16)", "F5", "add a folder (browser)", "DROP A WAV", "onto the window: loaded",
  "NAME", "name_bpm150_beats8.wav: tempo + length", "NO SUCH NAME", "length and beats are worked out",
  "K1 AGAIN", "back to BREAK", "HOME", "this overview" };
static const char *const HELP_SEQ[] = {
  "F1 REC + HOLD PADS", "each beat records the held slice", "A", "choose a step", "B / ENC 4", "its slice", "ENC 3", "the length",
  "DATA PUSH / F4", "add the playing slice", "F5", "delete the last step", "F3", "clear", "F2 / ENC 2", "play the sequence",
  "K6 AGAIN", "SETUP: MIDI out, FM-1 screen, input, pedal" };
static const char *const HELP_TAPE[] = {
  "REC / F1", "record one pass · again: stop", "SHIFT + REC / PEDAL", "record until pressed again",
  "ENTER / DATA PUSH", "GRAB: keep the bars just played",
  "LENGTH = FREE", "blank tape: REC starts, REC ends the loop", "… BREAK MUTED (F5)", "your loop sets the tempo",
  "F2 TAPE · F3 UNDO", "heard or not · the tape before the last take",
  "F4 ERASE", "twice: a blank tape (UNDO: back)", "F6 >SLOT", "the tape becomes a sample to slice",
  "ENC 1-4", "length · feedback · wear · level", "SHIFT + ENC 1", "the loop counts as more / fewer bars",
  "K4 AGAIN", "INPUT: on, gain, what records, speed" };
static const char *const HELP_FX[] = {
  "PADS 1-16", "hold an effect (SHIFT: slices)", "KEYS E4-G5", "the same sixteen (C3-D#4: slices)",
  "TOUCH", "hold a field", "F3 LATCH", "they stay on until pressed again",
  "ROWS 1-3", "time: loops, reverse, scratch, stop …", "LAST FIVE", "tone: gate, filters, crush, echo",
  "ENC 1-4", "echo · echo time · reso · sweep", "REC", "the tape records what you do",
  "F4 / F6", "stutter / save", "PEDAL", "one effect by foot (SETUP)" };
static const char *const HELP_SETUP[] = {
  "ENC 1", "MIDI out: a note per slice", "ENC 2", "FM-1 screen: knob list or picture",
  "ENC 3", "IN 1 / 2: line, mic or guitar", "ENC 4", "the pedal: tape REC, GRAB or an effect",
  "FM-1 (VIBE FM LINK)", "keys = slices + effects, KNOB 1-4,", "", "ALGORITHM sample, PRESETS break, SELECT tempo",
  "VIBE BOX", "touch plays slices and effects", "CLK IN", "a pulse = an eighth (2 PPQN)",
  "K6 AGAIN", "back to SEQ" };

static void draw_wave(int x0, int y0, int w, int h)
{
  int slot = pv_st.slot; pv_slot *s = &pv_slots[slot];
  vg_rect(x0, y0, w, h, PANEL);
  if (!s->valid) { vg_text("LOADING …", x0 + w / 2, y0 + h / 2 - 8, VG_MED, DIM, VG_CENTER); return; }
  int beats = pv_st.beats > 0 ? pv_st.beats : 16, mid = y0 + h / 2;
  int sb = pv_st.beat % beats, len = pv_st.len > 0 ? pv_st.len : 1;
  vg_rect_a(x0 + sb * w / beats, y0, w / beats + 1, h, KCOL[kpage], 0.22f);
  for (int c = 0; c < w && c < PV_OVERVIEW; c++) {
    int hi = s->ov_hi[c] * (h / 2 - 2) / 128, lo = s->ov_lo[c] * (h / 2 - 2) / 128;
    int in = (c * beats / w) == sb;
    vg_rect(x0 + c, mid - hi, 1, hi + lo + 1, in ? TEXT : 0x8A8A96);
  }
  for (int i = 1; i < beats; i++) vg_rect(x0 + i * w / beats, y0, 1, h, LINE);
  if (pget(P_CUT) > 0.5f && s->cuts == s->beats * 2 && s->len > 0 && beats == s->beats)   /* HITS: where each slice really starts */
    for (int i = 0; i < beats; i++) { int px = (int)((int64_t)pv_cuts[slot][i * 2] * w / s->len); vg_rect(x0 + px, y0, 2, 7, KCOL[kpage]); }
  vg_rect(x0 + (int)((int64_t)pv_st.frame * w / len), y0, 2, h, KCOL[kpage]);
}

static void chip(int *x, const char *t, uint32_t c, int on)
{
  int w = vg_text_width(t, VG_SMALL) + 12;
  vg_round(*x, 180, w, 17, 4, on ? c : PANEL);
  vg_text(t, *x + w / 2, 181, VG_SMALL, on ? 0x000000 : 0x4A4A55, VG_CENTER);
  *x += w + 5;
}
static void meter(int x, float peak, uint32_t c)
{
  vg_rect(x, 180, 12, 17, PANEL);
  int m = (int)(peak * 17); if (m > 17) m = 17; if (m < 0) m = 0;
  vg_rect(x, 197 - m, 12, m, m > 15 ? PINK : c);
}

static void loop_text(char *b, int max)                /* "4 BARS · 118.3 BPM" */
{
  char t[16];
  bars_text(b, max, pv_st.tape_e8);
  scat(b, " · ", max); scat(b, vg_ftoa(pv_st.tape_bpm, 1, t), max); scat(b, " BPM", max);
}
static void draw_tape(void)
{
  char t[24], b[80];
  int x0 = WAVE_X, y0 = WAVE_Y, w = WAVE_W, h = WAVE_H, mid = y0 + h / 2;
  int rec = pv_st.tape_rec, has = pv_st.tape_has, e8 = pv_st.tape_e8, first = rec == TR_FIRST || rec == TR_CLOSING;
  vg_rect(x0, y0, w, h, PANEL);
  if (has || first) {
    uint32_t wc = rec ? 0xFF8FB0 : (pv_tape_mute ? 0x5A5A66 : 0xD8C06A);
    for (int c = 0; c < w && c < PV_OVERVIEW; c++) {
      int hi = tov_hi[c] * (h / 2 - 2) / 128, lo = tov_lo[c] * (h / 2 - 2) / 128;
      vg_rect(x0 + c, mid - hi, 1, hi + lo + 1, wc);
    }
  }
  if (has && e8 > 0) {
    int len = pv_st.tape_len > 0 ? pv_st.tape_len : 1, one = (int)((int64_t)pv_st.tape_off * w / len);
    int div = e8 > 16 ? 8 : (e8 > 4 ? 2 : 1);          /* bars, quarters or eighths: whatever gives a few lines */
    for (int i = 0; i < e8; i += div) { int px = (one + i * w / e8) % w; vg_rect(x0 + px, y0, 1, h, i ? LINE : DIM); }
    vg_tri((float)(x0 + one - 4), (float)y0, (float)(x0 + one + 5), (float)y0, (float)(x0 + one) + 0.5f, (float)(y0 + 6), TEXT);   /* the clock's one */
    vg_rect(x0 + (int)(pv_st.tape_pos * (float)(w - 2)), y0, 2, h, rec ? PINK : YELLOW);
  } else if (!first) {
    vg_text(pv_st.tape_erasing ? "ERASING …" : "BLANK TAPE", x0 + w / 2, y0 + 5, VG_BIG, DIM, VG_CENTER);
    int li = (int)pget(P_TAPE_LEN);
    if (li == 0) vg_text(pget(P_MUTE_BREAK) > 0.5f || pv_st.muted ? "REC: play · REC again: that is the loop, and the tempo" : "REC: play · REC again closes the loop on the bar",
                         x0 + w / 2, y0 + 36, VG_SMALL, DIM, VG_CENTER);
    else { scpy(b, "REC records ", sizeof b); scat(b, LEN_CH[li], sizeof b); scat(b, " and stops by itself", sizeof b); vg_text(b, x0 + w / 2, y0 + 36, VG_SMALL, DIM, VG_CENTER); }
    scpy(b, "ENTER / DATA: GRAB keeps the last ", sizeof b); bars_text(t, sizeof t, pv_st.grab_e8); scat(b, t, sizeof b); scat(b, " played", sizeof b);
    vg_text(b, x0 + w / 2, y0 + 55, VG_SMALL, pv_st.grab_fill >= pv_grab_min(pv_st.grab_len) ? SKY : DIM, VG_CENTER);
  }
  if (rec) vg_frame(x0 - 2, y0 - 2, w + 4, h + 4, 2, PINK);
  /* what the tape is doing */
  uint32_t sc = rec ? PINK : (has ? TEXT : DIM);
  if (rec == TR_FIRST) { scpy(b, "RECORDING ", sizeof b); scat(b, vg_ftoa((float)pv_st.tape_len / PV_RATE, 1, t), sizeof b); scat(b, " s · REC CLOSES THE LOOP", sizeof b); }
  else if (rec == TR_CLOSING) scpy(b, "CLOSING ON THE BAR …", sizeof b);
  else if (has) {
    loop_text(b, sizeof b);
    if (rec == TR_PASS) scat(b, " · RECORDING ONE PASS", sizeof b); else if (rec == TR_HOLD) scat(b, " · RECORDING", sizeof b);
    else if (pv_tape_mute) scat(b, " · MUTED", sizeof b);
  } else scpy(b, "NO LOOP YET", sizeof b);
  vg_text(b, x0, ROW_Y, VG_MED, sc, VG_LEFT);
  int in = (int)pget(P_INPUT), src = (int)pget(P_TAPE_SRC), sp = (int)pget(P_TAPE_SPEED);
  if (src == 0) src = in ? 2 : 3;
  scpy(b, "RECORDS ", sizeof b); scat(b, SRC_CH[src], sizeof b);
  if (sp != 4) { scat(b, " · ", sizeof b); scat(b, SPD_CH[sp < 0 || sp > 5 ? 4 : sp], sizeof b); }
  vg_text(b, x0 + w, ROW_Y + 1, VG_SMALL, DIM, VG_RIGHT);
  int x = x0;
  chip(&x, "REC", PINK, rec != TR_OFF); chip(&x, "TAPE", YELLOW, has && !pv_tape_mute); chip(&x, "BREAK", ACCENT, pget(P_MUTE_BREAK) < 0.5f && !pv_st.muted);
  chip(&x, "UNDO", TEAL, pv_st.tape_other); chip(&x, in == 2 ? "IN > TAPE" : "INPUT", GREEN, in > 0);
  chip(&x, "FX", VIOLET, pv_fx_bits != 0);
  { int gl = pv_st.grab_len, gf = pv_st.grab_fill, ok = gf >= pv_grab_min(gl), full = ok && gf >= gl, cw = vg_text_width("GRAB", VG_SMALL) + 12;   /* GRAB: how much of what it would take is there */
    vg_round(x, 180, cw, 17, 4, grb.state ? TEXT : full ? SKY : PANEL);
    if (ok && !full && !grb.state) vg_rect(x + 3, 194, (int)((int64_t)gf * (cw - 6) / (gl > 0 ? gl : 1)), 2, SKY);
    vg_text("GRAB", x + cw / 2, 181, VG_SMALL, full || grb.state ? 0x000000 : ok ? TEXT : 0x4A4A55, VG_CENTER);
    grab_x = x; grab_w = cw; vf_button(VF_GRAB, x, 180, cw, 17); }
  vg_text("IN", 420, 181, VG_SMALL, DIM, VG_RIGHT); meter(424, pv_st.in_peak, GREEN);
  meter(438, pv_st.tape_peak, YELLOW); meter(452, pv_st.peak, GREEN);
}

static void draw_fx(void)
{
  uint32_t bits = pv_fx_bits; int lead = pv_fx_src;
  for (int i = 0; i < FX_COUNT; i++) {
    int x = FXG_X + (i % 4) * FXG_W, y = FXG_Y + (i / 4) * FXG_H, on = (bits >> i) & 1, tone = i > FX_DOUBLE;
    uint32_t c = tone ? TEAL : (i == FX_STUTTER ? PINK : VIOLET);
    vg_round(x, y, FXG_W - 4, FXG_H - 4, 5, on ? c : PANEL);
    if (!on) vg_rect(x + 4, y + FXG_H - 8, 10, 2, c);  /* (its kind, at a glance) */
    if (on && i == lead) vg_frame(x, y, FXG_W - 4, FXG_H - 4, 2, TEXT);
    vg_text(FX_NAME[i], x + (FXG_W - 4) / 2, y + 6, VG_MED, on ? 0x000000 : TEXT, VG_CENTER);
    if ((fx_latched >> i) & 1) vg_rect(x + FXG_W - 14, y + 5, 5, 5, 0x000000);
    vf_button(100 + i, x, y, FXG_W - 4, FXG_H - 4);
  }
}

static void tail_text(char *out, int max, const char *s, int font, int w)   /* s – or, too wide for its place, … and as much of its end as fits (a path: its end says where one is) */
{
  int n = 0;
  while (s[n]) n++;
  if (n < max && vg_text_width(s, font) <= w) { scpy(out, s, max); return; }
  for (int i = n > max - 8 ? n - (max - 8) : 1; i < n; i++) {
    if (((unsigned char)s[i] & 0xC0) == 0x80) continue;   /* (whole characters) */
    scpy(out, "…", max); scat(out, s + i, max);
    if (vg_text_width(out, font) <= w) return;
  }
  out[0] = 0;
}
static void draw_load(void)
{
  char t[64], b[160], w[96]; int room, pw;               /* (b: a whole line of the list – its end is shown too) */
  scpy(b, "LOAD INTO SLOT ", sizeof b); scat(b, vg_itoa(load_slot + 1, t), sizeof b); scat(b, ": ", sizeof b);
  scat(b, pv_slots[load_slot].valid ? pv_slots[load_slot].name : slot_waits(load_slot) ? "(waits for its media)" : user_path[load_slot - PV_BUILTIN][0] ? "(loading)" : "(empty)", sizeof b);
  room = 436 - vg_text_width(b, VG_MED); if (room < 110) room = 110;   /* the line is the title's and the path's: neither runs into the other */
  tail_text(w, sizeof w, cur[0] ? cur : "SOURCES", VG_SMALL, room);   /* where the page is */
  pw = vg_text(w, 464, 76, VG_SMALL, DIM, VG_RIGHT);
  fit_dots(b, sizeof b, VG_MED, 436 - pw);
  vg_text(b, 16, 74, VG_MED, YELLOW, VG_LEFT);
  if (!nlines) {
    vg_text(cur[0] ? "no WAV files here" : "no media: add a folder (F5), or drop a WAV onto the window", 240, 150, VG_SMALL, DIM, VG_CENTER);
    vg_text("the four built-in breaks always play", 240, 172, VG_SMALL, DIM, VG_CENTER);
  }
  int reading = load_reading(), rows = load_rows();
  if (sel < top) top = sel;
  if (sel >= top + rows) top = sel - rows + 1;
  for (int i = top; i < nlines && i < top + rows; i++) {
    int y = 96 + (i - top) * 20, tw = 0; const char *l = lines[i];
    if (i == sel) vg_round(12, y - 1, 456, 19, 4, 0x2B2A1A);
    if (l[0] == 'f') { vg_rect(21, y + 5, 3, 8, YELLOW); vg_rect(24, y + 4, 5, 2, YELLOW); } else vg_text("▶", 20, y, VG_SMALL, TEAL, VG_LEFT);
    t[0] = 0;                                          /* at the right: a file's size */
    if (l[0] == 'f') { int kb = 0; const char *z = field(l, 1); while (*z >= '0' && *z <= '9') { kb = kb * 10 + (*z - '0'); z++; } kb /= 1024; scpy(t, vg_itoa(kb, b), 32); scat(t, " KB", 32); }
    if (t[0]) tw = vg_text(t, 462, y, VG_SMALL, DIM, VG_RIGHT) + 10;
    scpy(b, field(l, 2), sizeof b); fit_mid(b, sizeof b, VG_SMALL, 426 - tw);   /* the name: what is left of the row (of a long one the beginning, … and the end) */
    vg_text(b, 36, y, VG_SMALL, TEXT, VG_LEFT);
  }
  if (reading) { scpy(b, "loading ", sizeof b); scat(b, vg_itoa((int)(job.off / 1024), t), sizeof b); scat(b, " KB", sizeof b); vg_text(b, 16, 278 - 16, VG_SMALL, YELLOW, VG_LEFT); }
  else if (src_wait) {                                 /* samples that were saved and whose stick or folder is not here: they come when it does */
    int n = 0; for (int j = 0; j < USER_SLOTS; j++) n += (src_wait >> j) & 1u;
    scpy(b, vg_itoa(n, t), sizeof b); scat(b, n == 1 ? " sample waits: its stick or folder is not here" : " samples wait: their stick or folder is not here", sizeof b);
    vg_text(b, 16, 278 - 16, VG_SMALL, YELLOW, VG_LEFT);
  }
}

static void draw_seq(void)
{
  int len = pv_st.seq_len, b = pv_st.beats > 0 ? pv_st.beats : 16;
  for (int i = 0; i < 128; i++) {
    int x = 16 + (i % 32) * 14, y = 74 + (i / 32) * 26;
    uint32_t c = PANEL;
    if (i < len) c = vg_mix(0x1E3B26, GREEN, (float)(pv_st.seq[i] % b) / (float)(b > 1 ? b - 1 : 1));
    if (i < len && i == pv_st.seq_pos && pget(P_SEQPLAY) > 0.5f) c = TEXT;
    vg_rect(x, y, 12, 22, c);
    if (i == seq_cur) vg_frame(x - 1, y - 1, 14, 24, 2, YELLOW);
  }
  char t[24], s[80];
  scpy(s, "STEP ", sizeof s); scat(s, vg_itoa(seq_cur + 1, t), sizeof s); scat(s, " / ", sizeof s); scat(s, vg_itoa(len, t), sizeof s);
  if (seq_cur < len) { scat(s, "  ·  SLICE ", sizeof s); scat(s, vg_itoa(pv_st.seq[seq_cur] % b + 1, t), sizeof s); }
  if (pget(P_SEQREC) > 0.5f) scat(s, "  ·  RECORDING: HOLD PADS", sizeof s);
  vg_text(s, 16, 180, VG_SMALL, pget(P_SEQREC) > 0.5f ? PINK : DIM, VG_LEFT);
}

/* ---- an FM-1 under VIBE FM Link: a picture of PIKOVIBE for its own 240 x 240 screen (SETUP: FM-1 SCREEN = PICTURE) ------
 * Flat colours and few moving parts on purpose: the host sends only the rows that changed, run-length coded. */
static uint16_t link_px[240 * 240]; static int link_on, link_tick;
static void draw_link(uint16_t *fb, int v)
{
  char t[24], b[160];
  vg_begin_size(link_px, 240, 240);
  vg_clear(BG);
  vg_text("PIKO", 8, 5, VG_BOLD, ACCENT, VG_LEFT); vg_text("VIBE", 8 + vg_text_width("PIKO", VG_BOLD), 5, VG_BOLD, TEXT, VG_LEFT);
  vg_text(VIEW_NAME[v], 232, 5, VG_BOLD, KCOL[kpage], VG_RIGHT);
  vg_rect(0, 25, 240, 1, LINE);
  /* the tempo, big; beside it what plays */
  int tw = vg_text(vg_itoa((int)(pv_st.bpm + 0.5f), t), 8, 28, VG_HUGE, pv_st.muted ? DIM : TEXT, VG_LEFT);
  pv_slot *s = &pv_slots[pv_st.slot];
  vg_text(pv_st.clock_src == CLK_DAW ? "DAW" : pv_st.clock_src == CLK_EXT ? "CLK" : "BPM", 232, 34, VG_SMALL, pv_st.clock_src ? TEAL : DIM, VG_RIGHT);
  scpy(b, pv_st.muted ? "STOPPED" : (pget(P_MUTE_BREAK) > 0.5f ? "BREAK MUTED" : (s->valid ? s->name : "")), sizeof b); fit_dots(b, sizeof b, VG_SMALL, 216 - tw);   /* (beside the tempo) */
  vg_text(b, 232, 54, VG_SMALL, pv_st.muted ? PINK : TEXT, VG_RIGHT);
  { uint32_t bits = pv_fx_bits; const char *fx = 0; int lead = pv_fx_src;
    if (lead >= 0) fx = FX_NAME[lead]; else for (int i = 0; i < FX_COUNT; i++) if ((bits >> i) & 1) { fx = FX_NAME[i]; break; }
    if (fx) { int w = vg_text_width(fx, VG_BOLD) + 12; vg_round(232 - w, 72, w, 19, 4, VIOLET); vg_text(fx, 232 - w / 2, 74, VG_BOLD, 0x000000, VG_CENTER); } }
  /* the sixteen slices */
  int beats = pv_st.beats > 0 ? pv_st.beats : 16, cs = pv_st.beat % 16;
  for (int i = 0; i < 16; i++) {
    int hd = (pv_held >> i) & 1;
    vg_rect(4 + i * 15, 100, 12, 10, hd ? YELLOW : (i == cs && !pv_st.muted ? (pv_st.retrig ? PINK : ACCENT) : (i < beats ? 0x2A2A33 : 0x141418)));
  }
  /* the tape */
  int rec = pv_st.tape_rec, has = pv_st.tape_has;
  vg_rect(4, 118, 232, 12, PANEL);
  if (has) vg_rect(4, 118, (int)(pv_st.tape_pos * 232.0f), 12, rec ? PINK : (pv_tape_mute ? 0x5A5A66 : YELLOW));
  else if (rec) vg_rect(4, 118, 232, 12, PINK);
  if (has) loop_text(b, sizeof b); else scpy(b, rec ? "RECORDING" : "TAPE: BLANK", sizeof b);
  vg_text(b, 4, 133, VG_SMALL, rec ? PINK : (has ? TEXT : DIM), VG_LEFT);
  if (rec) vg_text("REC", 236, 133, VG_BOLD, PINK, VG_RIGHT);
  /* KNOB 1-4 as on the display, then ALGORITHM · PRESETS · SELECT */
  vg_rect(0, 153, 240, 1, LINE);
  for (int c = 0; c < 4; c++) {                        /* a row a knob: its number, its name, its value */
    int p = VIEW_P[v][c], y = 156 + c * 14; const char *nm = "";
    b[0] = 0;
    if (p >= 0) { nm = PARAMS[p].name; value_text(p, b, sizeof b); }
    else if (p == -2) { nm = "Length"; scpy(b, vg_itoa(pv_st.seq_len, t), sizeof b); }
    else if (p == -3) { nm = "Step slice"; int bb = pv_st.beats > 0 ? pv_st.beats : 16; scpy(b, seq_cur < pv_st.seq_len ? vg_itoa(pv_st.seq[seq_cur] % bb + 1, t) : "-", sizeof b); }
    else if (c == 0 && v == V_LOAD) { nm = "File"; scpy(b, nlines ? field(lines[sel < nlines ? sel : 0], 2) : "-", sizeof b); }
    if (!nm[0]) continue;
    vg_text(vg_itoa(c + 1, t), 4, y, VG_SMALL, KCOL[kpage], VG_LEFT);
    int nw = vg_text(nm, 16, y, VG_SMALL, DIM, VG_LEFT);
    if (p < 0 && v == V_LOAD) fit_mid(b, sizeof b, VG_BOLD, 212 - nw); else fit_dots(b, sizeof b, VG_BOLD, 212 - nw);   /* (a long name: what there is room for beside the knob's own) */
    vg_text(plain(b), 236, y, VG_BOLD, TEXT, VG_RIGHT);
  }
  vg_rect(0, 215, 240, 1, LINE);
  scpy(b, "BRK ", sizeof b); scat(b, vg_itoa((int)(pget(P_BREAK) * 100.0f + 0.5f), t), sizeof b);
  int bw = vg_text(b, 236, 220, VG_SMALL, DIM, VG_RIGHT);
  value_text(P_SAMPLE, b, sizeof b); fit_dots(b, sizeof b, VG_SMALL, 224 - bw);
  vg_text(b, 4, 220, VG_SMALL, ACCENT, VG_LEFT);
  vg_begin(fb);
}

static void link_picture(uint16_t *fb, int v)          /* the FM-1's own screen – it goes on while the overview covers ours */
{
  int want = pget(P_LINK_PIC) > 0.5f;
  if (want) { if (!link_on || ++link_tick >= 2) { link_tick = 0; draw_link(fb, v); vibe_link_screen(link_px); } }
  else if (link_on) vibe_link_screen(0);
  link_on = want;
}

#include "pv_stage.h"                                   /* the stage: its input and its picture */

void vibe_on_draw(uint16_t *fb)
{
  poll(1);
  if (toast_t > 0) toast_t--;
  if (!pv_st.muted) stop_until = 0;                     /* (it plays again, whoever started it: STOP's question is off) */
  latency_take();
  int v = view();
  uint32_t col = KCOL[kpage], bits = pv_fx_bits;
  if (st_live > 0) st_live--;
  if (is_tape_view(v) || st_live > 0 || (link_on && pv_st.tape_rec)) {   /* the tape's picture follows what is on it */
    if (tov_wait > 0) tov_wait--;
    if (pv_st.tape_gen != tov_gen && !tov_wait) { tov_gen = pv_st.tape_gen; tov_wait = 3; tape_overview(); }
  }

  /* lights: the pads show the slice playing (the Pico's LED row) and the held ones – on FX (or with SHIFT) the effects */
  int beats = pv_st.beats > 0 ? pv_st.beats : 16, cur_s = pv_st.beat % 16, pads_fx = (v == V_FX) != (shift != 0);
  for (int i = 0; i < 16; i++) {
    uint32_t c = 0x301008; float lv = i < beats ? 0.25f : 0.05f;
    if (pads_fx) { c = i > FX_DOUBLE ? TEAL : (i == FX_STUTTER ? PINK : VIOLET); lv = (bits >> i) & 1 ? 1.0f : 0.18f; }
    else if (pv_held & (1u << i)) { c = YELLOW; lv = 1; }
    else if (i == cur_s && !pv_st.muted) { c = pv_st.retrig ? PINK : ACCENT; lv = 1; }
    vibe_led_pad(i, c, lv);
  }
  const char *soft[6];
  for (int k = 0; k < 6; k++) soft[k] = soft_names(v)[k];
  if (shift && !is_tape_view(v)) soft[5] = "LOAD";       /* SHIFT held: F6 says what it does now */
  for (int k = 0; k < 6; k++) {
    vibe_label(VB_F1 + k, soft[k]); vibe_led_button(VB_F1 + k, col, soft_on(v, k) ? 1.0f : 0.1f);
    vibe_label(VB_K1 + k, VIEW_NAME[k == kpage ? v : k]); vibe_led_button(VB_K1 + k, KCOL[k], k == kpage ? 1.0f : 0.15f);
  }
  vibe_led_button(VB_PLAY, GREEN, pv_st.muted ? 0.1f : ((pv_st.beat_total & 1) ? 1.0f : 0.5f));
  vibe_led_button(VB_REC, PINK, pv_st.tape_rec ? 1.0f : 0.1f);

  if (help) {
    if (v == V_LOAD) vg_controls("PIKOVIBE · LOAD", HELP_LOAD, sizeof HELP_LOAD / sizeof HELP_LOAD[0] / 2);
    else if (v == V_SEQ) vg_controls("PIKOVIBE · SEQ", HELP_SEQ, sizeof HELP_SEQ / sizeof HELP_SEQ[0] / 2);
    else if (is_tape_view(v)) vg_controls("PIKOVIBE · TAPE", HELP_TAPE, sizeof HELP_TAPE / sizeof HELP_TAPE[0] / 2);
    else if (v == V_FX) vg_controls("PIKOVIBE · FX", HELP_FX, sizeof HELP_FX / sizeof HELP_FX[0] / 2);
    else if (v == V_SETUP) vg_controls("PIKOVIBE · SETUP", HELP_SETUP, sizeof HELP_SETUP / sizeof HELP_SETUP[0] / 2);
    else vg_controls("PIKOVIBE", HELP_PLAY, sizeof HELP_PLAY / sizeof HELP_PLAY[0] / 2);
    vibe_link_page("CONTROLS");
    link_picture(fb, v);
    return;
  }

  char t[32], b[64];
  vg_clear(BG);
  /* header */
  int lx = 12 + vg_text("PIKO", 12, 7, VG_BIG, ACCENT, VG_LEFT), rx;
  lx += vg_text("VIBE", lx, 7, VG_BIG, TEXT, VG_LEFT) + 8;   /* where the logo ends … */
  { float bp = pv_st.bpm; int x10 = (int)(bp * 10.0f + 0.5f);
    scpy(b, x10 % 10 && bp < 400 ? vg_ftoa(bp, 1, t) : vg_itoa((int)(bp + 0.5f), t), sizeof b); }
  rx = 424 - vg_text(b, 432, 7, VG_BIG, pv_st.muted ? DIM : TEXT, VG_RIGHT);   /* … and where the tempo begins */
  pv_slot *s = &pv_slots[pv_st.slot];
  if (toast_t > 0) {                                    /* a word from the firmware: in the middle, and between those two – a long one (a sample's name) ends in … */
    scpy(b, toast, sizeof b); fit_dots(b, sizeof b, VG_MED, rx - lx);
    int w = vg_text_width(b, VG_MED), x0 = 232 - w / 2;
    if (x0 + w > rx) x0 = rx - w;
    if (x0 < lx) x0 = lx;
    vg_text(b, x0, 11, VG_MED, YELLOW, VG_LEFT);
  } else if (s->valid) { scpy(b, s->name, sizeof b); fit_dots(b, sizeof b, VG_MED, 188); vg_text(b, 232, 11, VG_MED, TEXT, VG_CENTER); }   /* (188: STOPPED and REC stand right of it) */
  vg_text(pv_st.clock_src == CLK_DAW ? "DAW" : pv_st.clock_src == CLK_EXT ? "CLK" : "BPM", 468, 13, VG_SMALL, pv_st.clock_src ? TEAL : DIM, VG_RIGHT);
  if (shift) vg_text("SHIFT", 468, 25, VG_SMALL, YELLOW, VG_RIGHT);   /* (held – or one whose release got lost: tap it) */
  if (toast_t <= 0) {
    if (pv_st.tape_rec) { vg_circle(352, 19, 5, PINK); vg_text("REC", 361, 12, VG_BOLD, PINK, VG_LEFT); }
    else if (pv_st.muted) vg_text("STOPPED", 384, 13, VG_SMALL, PINK, VG_RIGHT);
  }
  /* tabs: the six keys, each showing the view it is on; two dots where a second one lies behind */
  for (int i = 0; i < 6; i++) {
    int w = 460 / 6, x = 10 + i * w, on = i == kpage;
    vg_round(x, 41, w - 4, 26, 5, on ? KCOL[i] : PANEL);
    vg_text(VIEW_NAME[on ? v : i], x + (w - 4) / 2 - (ALT[i] >= 0 ? 4 : 0), 46, VG_MED, on ? 0x000000 : DIM, VG_CENTER);
    if (ALT[i] >= 0) {
      uint32_t d0 = on ? (layer ? 0x7A3A1A : 0x000000) : KCOL[i], d1 = on ? (layer ? 0x000000 : 0x7A3A1A) : 0x3A3A44;
      if (on) { d0 = layer ? vg_mix(KCOL[i], 0x000000, 0.35f) : 0x000000; d1 = layer ? 0x000000 : vg_mix(KCOL[i], 0x000000, 0.35f); }
      vg_rect(x + w - 15, 46, 4, 4, d0); vg_rect(x + w - 15, 57, 4, 4, d1);
    }
  }
  /* content */
  vf_begin();
  if (v == V_LOAD) draw_load();
  else if (v == V_SEQ) draw_seq();
  else if (v == V_FX) draw_fx();
  else if (is_tape_view(v)) draw_tape();
  else {
    draw_wave(WAVE_X, WAVE_Y, WAVE_W, WAVE_H);
    for (int i = 0; i < 16; i++) {                       /* the LED row */
      int x = WAVE_X + i * 28, on = i == cur_s && !pv_st.muted, h = (pv_held >> i) & 1;
      uint32_t c = h ? YELLOW : on ? (pv_st.retrig ? PINK : col) : (i < beats ? 0x26262E : 0x141418);
      vg_round(x, ROW_Y, 24, 17, 3, c);
      if (i < beats) vg_text(vg_itoa(i + 1, t), x + 12, ROW_Y + 1, VG_SMALL, h || on ? 0x000000 : DIM, VG_CENTER);
    }
    int x = WAVE_X;
    chip(&x, "RETRIG", PINK, pv_st.retrig); chip(&x, "STRETCH", TEAL, pv_st.stretch); chip(&x, "REV", YELLOW, !pv_st.dir);
    chip(&x, "GATE", ACCENT, pv_st.gate > 0); chip(&x, "HALF", TEXT, pget(P_HALF) > 0.5f); chip(&x, "LOCK", YELLOW, pget(P_LOCK) > 0.5f);
    chip(&x, pget(P_SEQREC) > 0.5f ? "SEQ REC" : "SEQ", GREEN, pget(P_SEQPLAY) > 0.5f || pget(P_SEQREC) > 0.5f);
    chip(&x, "FX", VIOLET, bits != 0);
    chip(&x, pv_st.tape_rec ? "TAPE REC" : "TAPE", pv_st.tape_rec ? PINK : YELLOW, pv_st.tape_rec || (pv_st.tape_has && !pv_tape_mute));
    meter(452, pv_st.peak, GREEN);
  }
  /* the four values */
  if (v != V_LOAD) {
    for (int c = 0; c < 4; c++) {
      int p = VIEW_P[v][c], x = 10 + c * 115;
      const char *nm; float v01;
      if (p >= 0) { nm = PARAMS[p].name; value_text(p, b, sizeof b); v01 = (pget(p) - PARAMS[p].min) / (PARAMS[p].max - PARAMS[p].min); }
      else if (p == -2) { nm = "Length"; scpy(b, vg_itoa(pv_st.seq_len, t), sizeof b); v01 = pv_st.seq_len / 128.0f; }
      else { nm = "Step slice"; int bb = pv_st.beats > 0 ? pv_st.beats : 16; scpy(b, seq_cur < pv_st.seq_len ? vg_itoa(pv_st.seq[seq_cur] % bb + 1, t) : "–", sizeof b); v01 = seq_cur < pv_st.seq_len ? (float)(pv_st.seq[seq_cur] % bb) / (float)bb : 0; }
      vg_round(x + 2, VAL_Y, 109, 76, 6, t_kind == 1 && t_col == c ? 0x202028 : PANEL);
      vg_text(nm, x + 10, VAL_Y + 5, VG_SMALL, DIM, VG_LEFT);
      value_card(b, x + 10, VAL_Y + 24, 96);
      vg_rect(x + 10, VAL_Y + 60, 93, 5, LINE); vg_rect(x + 10, VAL_Y + 60, (int)(93 * vd_clamp(v01, 0, 1)), 5, col);
      vibe_led_ring(VE_1 + c, vd_clamp(v01, 0, 1), 0);
      vibe_link_encoder(VE_1 + c, nm, link_name(plain(b)));
      vf_encoder(VE_1 + c, x + 2, VAL_Y, 109, 76);
    }
  } else {
    vibe_link_encoder(VE_1, "FILE", nlines ? link_name(field(lines[sel < nlines ? sel : 0], 2)) : "-");
  }
  vibe_link_page(VIEW_NAME[v]);
  { char sb[48]; value_text(P_SAMPLE, sb, sizeof sb); vibe_link_encoder(VE_A, "SAMPLE", link_name(plain(sb))); value_text(P_BREAK, sb, sizeof sb); vibe_link_encoder(VE_B, "BREAK", sb);
    value_text(P_TEMPO, sb, sizeof sb); vibe_link_encoder(VE_DATA, "TEMPO", sb); }
  vibe_led_ring(VE_A, pget(P_SAMPLE) / 15.0f, 0); vibe_led_ring(VE_B, pget(P_BREAK), 0); vibe_led_ring(VE_DATA, (pget(P_TEMPO) - 50) / 255.0f, 0);
  /* soft keys */
  for (int k = 0; k < 6; k++) {
    int x = k * 80, on = soft_on(v, k);
    vg_round(x + 3, 285, 74, 31, 5, on ? col : PANEL);
    vg_text(soft[k], x + 40, 293, VG_BOLD, on ? 0x000000 : TEXT, VG_CENTER);
    vf_key(VB_F1 + k, x + 3, 285, 74, 31);
  }
  vf_end(YELLOW);

  link_picture(fb, v);
}
