/* PIKOVIBE – the tape and the mixer (audio flow).
 * SPDX-License-Identifier: MIT – Copyright (c) 2026 Evan (ewlusky).
 *
 * One loop of tape that turns with the clock: it is always where the song is, so what is recorded sits on the beat and
 * stays there. The record head ADDS to what is on the tape (FEEDBACK: how much of the old stays), the tape follows the
 * tempo the way a tape does (faster = higher), SPEED turns it at half or double speed or backwards, WEAR ages it.
 * A second tape keeps what was there before the last recording: UNDO swaps the two.
 *
 * The first loop can be made by hand, as on a loop pedal (LENGTH = FREE): REC starts it, REC ends it. While the break
 * is heard, or a DAW or CLK IN leads, the end waits for the nearest bar and the clock stays as it is. With the break
 * muted or stopped the loop IS the clock: its length gives the tempo and the break comes in on its first beat.
 *
 * GRAB: a third tape always listens. It is never heard: whatever the record head would take is written on it, over what
 * was there, at the place it would have on the tape. So the bars just played can be kept after they were played: GRAB
 * closes a seam on that tape (the audio flow), the control flow lays it on the other tape as a layer – or, on a blank
 * tape, as a new loop of LENGTH bars – and the two swap, as after a recording. UNDO brings the tape before it back.
 *
 * The tape is kept as the Pikocore keeps its samples: 33 kHz, mono (16 bit, so that layers can pile up). */
#include "pv_shared.h"
#include "vibe_dsp.h"

#define TMAX PV_TAPE_MAX
#define FPE_MIN 3240                    /* frames an eighth at 305 BPM … */
#define FPE_MAX 20000                   /* … and at 49.5 BPM: 64 eighths of it are the whole tape */
#define BD (1 << 15)
static int16_t tape[2][TMAX];
typedef struct { int32_t has, e8, fpe; double off; } meta;   /* eighths in the loop · frames an eighth (its tempo) · the clock's eighth the tape's start lies on */
static meta M[2];
static int cur, undo_ok, erasing;
static float SR;

static double pos, c_last;              /* where the tape is (frames) · the clock at the end of the last block (eighths) */
static int locked, tjump;
static double head; static int head_ok, head_back;   /* where the record head (and the shadow's) left off on the tape · it is set down · the tape went backwards */
#define HEAD_GLIDE 16.0                 /* frames of tape the head may be away from its place and still slide there (further: it is set down anew) */
static int rec, len_idx, len_prev = -1;
static float rec_g, play_g, old_lp, rl1, rl2, busprev;
static double rec_run, free_t, close_at, c0;
static int close_e8, close_fpe; static double close_lag;
static int restart_req; static float restart_bpm;
static float tz1, tz2, tdc, tprev, wph1, wph2; static vd_noise hiss;
static float bd[BD]; static uint32_t bw;
static uint32_t gen_cnt;
#define PRE 990                         /* 30 ms of tape: what was played just before the first REC … */
#define PR (1 << 13)                    /* … taken from the last of what the record head saw (output frames) */
static float prb[PR], pre_snap[PRE]; static uint32_t prw = PR * 4u;
static int turn_prev;

/* GRAB (see above). The shadow turns as the tape does; on a blank tape as one of eight bars at this tempo (G), of which
 * GRAB takes the last LENGTH bars. Its values are half as big as the tape's: what comes in may be louder than the tape takes. */
#define GSEAM 660                       /* 20 ms of tape: the seam (what is played now fades into what was played a loop ago) */
#define GEDGE 330                       /* 10 ms: the ends of what was grabbed, where no seam could be closed */
static int16_t shadow[TMAX];
static meta G, g_meta;                  /* the blank tape's stand-in · the tape GRAB makes (kept when it was pressed) */
static struct { int32_t cur, has, e8, fpe, spd; double off; } sg;   /* what the shadow lies on: when that changes, it begins again */
static int sh_fill, sh_next, sh_dir, sh_len, sh_Ln, sh_e;   /* frames written since it began · where the head is, which way, on how long a tape · what GRAB would take: frames, eighths */
static int grab, g_t, g_full, g_hard, g_Ln, g_head, g_dir, g_slen, g_fill;

int16_t *pv_tape_data(int which) { return tape[which & 1]; }
int pv_tape_take_restart(float *bpm) { if (!restart_req) return 0; restart_req = 0; *bpm = restart_bpm; return 1; }

void pv_tape_init(float sr)
{
  SR = sr; hiss.s = 0x7A9E5EEDu; play_g = 0;
}

static inline float knee(float x, float th)              /* straight up to th, then bending over towards 1: tape, not a wall */
{
  float a = x < 0 ? -x : x;
  if (a <= th) return x;
  float w = 1.0f - th, y = w < 1e-3f ? 1.0f : th + w * vd_tanh((a - th) / w);
  return x < 0 ? -y : y;
}
static inline double dfloor(double x) { int64_t i = (int64_t)x; return (double)((double)i > x ? i - 1 : i); }
static inline double dceil(double x) { int64_t i = (int64_t)x; return (double)((double)i < x ? i + 1 : i); }
static inline float t16(const int16_t *b, int i, int L) { if (i < 0) i += L; else if (i >= L) i -= L; return (float)b[i]; }
static const float SPD[6] = { -2.0f, -1.0f, -0.5f, 0.5f, 1.0f, 2.0f };
static const int CAND[9] = { 1, 2, 4, 8, 16, 24, 32, 48, 64 };   /* how long a loop made by hand may be, in eighths */

static double target(const meta *m, double c, float sp)  /* where the tape belongs at clock position c */
{
  double len = (double)m->e8, q = (c - m->off) * (double)(sp < 0 ? -sp : sp), mm = q - len * dfloor(q / len);
  if (sp < 0) { mm = len - mm; if (mm >= len) mm -= len; }
  return mm * (double)m->fpe;
}

/* ---- the first loop, made by hand ------------------------------------------------------------------------------- */
static void first_done(meta *m, int e, int fpe, double off, double at)
{
  m->has = 1; m->e8 = e; m->fpe = fpe; m->off = off - (double)e * dfloor(off / (double)e);
  double L = (double)e * fpe;
  pos = at - L * dfloor(at / L); locked = 0;
  rec = TR_OFF; rec_g = 0;                               /* (the end is faded on the tape itself, below) */
  pv_st.tape_gen = pv_st.tape_gen + 1;
}
static void pre_take(void)                                /* REC on a blank tape: keep the 30 ms before it (a note struck a moment early) */
{
  double st = (double)SR / PV_RATE;
  for (int i = 0; i < PRE; i++) {
    double q = (double)prw - (double)(PRE - i) * st; int64_t k = (int64_t)q; float f = (float)(q - (double)k);
    float a = prb[(uint32_t)k & (PR - 1)], b = prb[(uint32_t)(k + 1) & (PR - 1)];
    pre_snap[i] = a + (b - a) * f;
  }
}
/* the loop's seam. Its last 30 ms run over into what was played just before the first REC (half of that to cross over,
 * the last 15 ms are the lead-in alone), so the tape goes round as the playing did: the end leads into the beginning, a
 * note struck a moment before REC keeps its attack, and there is no step. What was played beyond the end (REC came
 * late) is wiped: LENGTH may open the tape further later on. */
static void seam(int L, int T)
{
  int16_t *b = tape[cur]; int n = PRE; if (n > L / 2) n = L / 2;
  for (int i = 0; i < n; i++) {
    float t = (float)(i + 1) * 2.0f / (float)n; if (t > 1.0f) t = 1.0f;
    float v = (float)b[L - n + i] * (1.0f - t) + knee(pre_snap[PRE - n + i], 0.75f) * 32767.0f * t;
    b[L - n + i] = (int16_t)(v > 32767.0f ? 32767.0f : v < -32767.0f ? -32767.0f : v);
  }
  for (int i = L; i < T + 2 && i < TMAX; i++) b[i] = 0;
}
static void close_first(float bpm, float bpm_wish, int flags)
{
  meta *m = &M[cur]; int T = (int)free_t;
  if (T < 1024) { for (int i = 0; i < T + 2 && i < TMAX; i++) tape[cur][i] = 0; rec = TR_OFF; rec_g = 0; return; }   /* a slip of the finger */
  if ((flags & RUN_INTERNAL) && !(flags & RUN_BREAK)) {
    /* the loop is the clock: of the lengths it may have, the one whose tempo is nearest to the TEMPO shown */
    int best = 0; float bdist = 1e9f;
    for (int e = 1; e <= 64; e *= 2) {                    /* (whole bars, halves, doubles: three bars are for SHIFT + LENGTH) */
      float fpe = (float)T / (float)e; if (fpe < FPE_MIN || fpe > FPE_MAX + 0.5f) continue;
      float d = vd_log2(990000.0f / fpe / bpm_wish); if (d < 0) d = -d;
      if (d < bdist) { bdist = d; best = e; }
    }
    if (!best) best = T < FPE_MIN ? 1 : 64;
    int fpe = (T + best / 2) / best; if (fpe < 1) fpe = 1; if (fpe > FPE_MAX) fpe = FPE_MAX;
    seam(best * fpe, T);
    /* what is at the tape's start was played when REC was pressed, and came in a little later: the clock's one is there */
    first_done(m, best, fpe, -(double)pv_in_latency * PV_RATE / ((double)SR * fpe), 0);
    restart_req = 1; restart_bpm = 990000.0f / (float)fpe;
    return;
  }
  /* the clock stays: the loop ends on the nearest of those lengths, and waits for it if the press came early */
  int fpe = (int)(990000.0f / bpm + 0.5f); if (fpe < 1) fpe = 1;
  int best = 0; float bdist = 1e9f, have = (float)T / (float)fpe;
  for (int i = 0; i < 9; i++) {
    if ((double)CAND[i] * fpe > TMAX) break;
    float d = vd_log2(have / (float)CAND[i]); if (d < 0) d = -d;
    if (d < bdist) { bdist = d; best = CAND[i]; }
  }
  if (!best) { best = 1; fpe = T < TMAX ? T : TMAX; }     /* (slower than the tape is long: the loop as it is) */
  close_e8 = best; close_fpe = fpe; close_at = (double)best * fpe;
  close_lag = (double)pv_rt_latency * bpm / (30.0 * SR);  /* (what was played with a beat came in that much after it) */
  if ((double)T >= close_at) { seam((int)close_at, T); first_done(m, best, fpe, c0 - close_lag, (double)T); }
  else rec = TR_CLOSING;
}

/* ---- GRAB ----------------------------------------------------------------------------------------------------------- */
static void would_be(float bpm, int flags)               /* a blank tape: the eight bars the shadow keeps, and how many of them GRAB would take (LENGTH; FREE: two) */
{
  int fpe = (int)(990000.0f / bpm + 0.5f), E = 64, e = len_idx ? 4 << len_idx : 16;
  if (fpe < FPE_MIN) fpe = FPE_MIN; if (fpe > TMAX) fpe = TMAX;
  if (G.has && !(flags & RUN_INTERNAL)) {                /* a clock from outside is never quite still: near enough is the same tape */
    int d = fpe - G.fpe; if (d < 0) d = -d;
    if (d * 64 < G.fpe) fpe = G.fpe;
  }
  while (E > 1 && (double)E * fpe > TMAX) E >>= 1;
  if (e > E) e = E;
  G.has = 1; G.e8 = E; G.fpe = fpe; G.off = 0; sh_e = e;
}
static void sh_freeze(int hard)                          /* the shadow stands still: the control flow takes it from here */
{
  g_hard = hard; g_head = sh_next; g_dir = sh_dir; g_slen = sh_len;
  g_fill = g_full ? g_Ln : (sh_fill < g_Ln - 1 ? sh_fill : g_Ln - 1);
  grab = 2;
}
/* the shadow's head: it writes over what is there. While a seam closes (GRAB was pressed) what comes in fades into what
 * was played a loop before it, frame by frame – the loop then goes round as the playing did. */
static void sh_span(int L, double w0, double w1, float v0, float v1)
{
  int64_t i0, i1; int step; double s;
  if (w1 > w0) { i0 = (int64_t)w0 + 1; i1 = (int64_t)w1; step = 1; s = 1.0 / (w1 - w0); }
  else if (w1 < w0) { i1 = (int64_t)w1; if ((double)i1 < w1) i1++; i0 = (int64_t)w0; if ((double)i0 >= w0) i0--; step = -1; s = 1.0 / (w0 - w1); }
  else return;
  for (int64_t i = i0; step > 0 ? i <= i1 : i >= i1; i += step) {
    int k = (int)(i % L);
    double x = (double)i - w0; if (x < 0) x = -x;
    float v = (v0 + (v1 - v0) * (float)(x * s)) * 16384.0f;
    if (grab == 1) {
      float t = (float)g_t * (1.0f / GSEAM), o = 0.0f;
      if (g_full) { int j = k - step * g_Ln; if (j < 0) j += L; else if (j >= L) j -= L; o = (float)shadow[j]; }
      v = o * t + v * (1.0f - t);
    }
    shadow[k] = (int16_t)(v > 32767.0f ? 32767.0f : v < -32767.0f ? -32767.0f : v);
    if (sh_fill < L) sh_fill++;
    sh_dir = step; sh_len = L; sh_next = k + step; if (sh_next >= L) sh_next = 0; else if (sh_next < 0) sh_next = L - 1;
    if (grab == 1 && ++g_t >= GSEAM) { sh_freeze(0); return; }
  }
}
/* Control flow, while pv_st.grab == 2 (nothing else touches the shadow or the other tape then): the grabbed bars onto
 * the other tape, as the record head would have laid them there – on top of the loop, or alone. */
float pv_tape_grab_mix(void)
{
  if (grab != 2) return 0.0f;
  const int L = g_meta.e8 * g_meta.fpe, Ls = g_slen, dir = g_dir, av = g_fill;
  if (L < 16 || L > TMAX || Ls < L || Ls > TMAX || av < 1 || av > L) return 0.0f;
  int sn = g_head - dir; if (sn < 0) sn += Ls; else if (sn >= Ls) sn -= Ls;   /* the last frame written */
  int pk = 0;
  for (int a = 0, q = sn; a < av; a++) { int v = shadow[q]; if (v < 0) v = -v; if (v > pk) pk = v; q -= dir; if (q < 0) q += Ls; else if (q >= Ls) q -= Ls; }
  float peak = (float)pk * (1.0f / 16384.0f);
  if (peak < 0.004f) return 0.0f;                        /* nothing was played */
  const int16_t *old = M[cur].has ? tape[cur] : 0; int16_t *dst = tape[1 - cur];
  float fb = vibe_param_get(P_TAPE_FB), wear = vibe_param_get(P_TAPE_WEAR), wa = 1.0f - 0.55f * wear * wear;
  int edge_old = g_hard || !g_full, edge_new = g_hard;
  int q = sn - dir * (L - 1); if (q < 0) q += Ls; else if (q >= Ls) q -= Ls;
  int i = q % L;
  float lp = old ? (float)old[i] * (1.0f / 32768.0f) : 0.0f;
  for (int a = L - 1; a >= 0; a--) {                     /* in the order the head went over it: the oldest first */
    float o = old ? (float)old[i] * (1.0f / 32768.0f) : 0.0f;
    lp += (o - lp) * wa;
    if (a >= av) dst[i] = old ? old[i] : 0;              /* (not played yet when it began to listen: as it was) */
    else {
      float gg = 1.0f;
      if (edge_old && av - a < GEDGE) gg = (float)(av - a) * (1.0f / GEDGE);
      if (edge_new && a < GEDGE) gg *= (float)(a + 1) * (1.0f / GEDGE);
      float v = (float)shadow[q] * (1.0f / 16384.0f);
      dst[i] = (int16_t)(knee(o + gg * (lp * fb + v - o), 0.75f) * 32767.0f);
    }
    q += dir; if (q >= Ls) q = 0; else if (q < 0) q = Ls - 1;
    i += dir; if (i >= L) i = 0; else if (i < 0) i = L - 1;
  }
  if (old) memcpy(dst + L, old + L, (size_t)(TMAX - L) * sizeof(int16_t)); else memset(dst + L, 0, (size_t)(TMAX - L) * sizeof(int16_t));   /* (beyond the loop: as it was – LENGTH may open the tape further) */
  return peak;
}

void pv_tape_cmd(int cmd, int a, float bpm, float bpm_wish, int flags)
{
  meta *m = &M[cur];
  if (bpm < 20) bpm = 20; if (bpm_wish < 20) bpm_wish = 20;
  switch (cmd) {
  case C_TAPE_REC:
    if (erasing) break;
    if (a == 0 || rec) {                                 /* REC while it records: enough */
      if (rec == TR_FIRST) close_first(bpm, bpm_wish, flags);
      else if (rec != TR_CLOSING) rec = TR_OFF;
      break;
    }
    if (grab) break;                                     /* (the other tape is being written: the control waits for it too) */
    M[1 - cur] = *m; undo_ok = 1;                        /* (the control copied the tape itself before it sent this) */
    if (!m->has && len_idx == 0) {                       /* FREE: the first loop by hand */
      rec = TR_FIRST; free_t = 0; c0 = c_last; rec_g = 1; pre_take();   /* (no fade: the seam takes care of the join) */
      break;
    }
    if (!m->has) {                                       /* a fresh tape of LENGTH bars at this tempo */
      int fpe = (int)(990000.0f / bpm + 0.5f), e = 4 << len_idx;
      if (fpe < FPE_MIN) fpe = FPE_MIN;
      while (e > 1 && (double)e * fpe > TMAX) e >>= 1;
      if (fpe > TMAX) fpe = TMAX;
      m->has = 1; m->e8 = e; m->fpe = fpe; m->off = 0; locked = 0;
    }
    rec = a == 2 ? TR_HOLD : TR_PASS; rec_run = 0;
    break;
  case C_TAPE_UNDO:
    if (erasing || !undo_ok || grab) break;
    rec = TR_OFF; rec_g = 0; cur ^= 1; locked = 0;
    pv_st.tape_gen = pv_st.tape_gen + 1;
    break;
  case C_TAPE_ERASE:                                     /* onto the other tape, which is wiped: UNDO brings this one back */
    if (erasing || grab || (!m->has && rec == TR_OFF)) break;
    if (rec == TR_FIRST || rec == TR_CLOSING) { rec = TR_OFF; rec_g = 0; erasing = TMAX; break; }   /* (a first loop given up: wipe what was played) */
    rec = TR_OFF; rec_g = 0; cur ^= 1; M[cur].has = 0; erasing = TMAX; undo_ok = 1; locked = 0;
    break;
  case C_TAPE_REBAR: {                                   /* the same loop counted as more or fewer eighths: the tempo follows */
    if (!m->has || rec || erasing || grab || !(flags & RUN_INTERNAL)) break;
    double T = (double)m->e8 * m->fpe; int at = 0;
    for (int i = 0; i < 9; i++) if (CAND[i] <= m->e8) at = i;
    for (int i = at + (a ? 1 : -1); i >= 0 && i < 9; i += a ? 1 : -1) {
      double fpe = T / CAND[i];
      if (fpe < FPE_MIN || fpe > FPE_MAX + 0.5) continue;
      m->e8 = CAND[i]; m->fpe = (int)(fpe + 0.5); m->off = 0; locked = 0;
      restart_req = 1; restart_bpm = 990000.0f / (float)m->fpe;
      break;
    }
    break; }
  case C_TAPE_GRAB:
    if (a == 0) {                                        /* keep what was just played */
      if (grab || erasing || rec != TR_OFF || sh_fill < pv_grab_min(sh_Ln)) break;   /* (a loop shorter than that: once round it is enough) */
      if (m->has) g_meta = *m; else { g_meta.has = 1; g_meta.e8 = sh_e; g_meta.fpe = G.fpe; g_meta.off = 0; }
      g_Ln = g_meta.e8 * g_meta.fpe;
      if (g_Ln != sh_Ln || sh_len < g_Ln || sh_len % g_Ln) break;   /* (something changed in this very block) */
      g_full = sh_fill >= g_Ln; g_t = 0;
      if ((flags & RUN_PLAY) && locked) grab = 1;        /* the head closes the seam … */
      else sh_freeze(1);                                 /* … or it stands still already (STOP): its two ends are faded instead */
    } else if (grab == 2) {
      if (a == 1) { M[1 - cur] = g_meta; cur ^= 1; undo_ok = 1; locked = 0; pv_st.tape_gen = pv_st.tape_gen + 1; }   /* it is on the other tape: that is the tape now */
      grab = 0; sh_fill = 0;
    }
    break;
  default: break;
  }
}

/* the record head: every tape frame passed between two positions gets what the bus held there, on top of the old */
static inline void put(int16_t *b, int i, float v, float g, float fb, float wa)
{
  float old = (float)b[i] * (1.0f / 32768.0f);
  old_lp += (old - old_lp) * wa;                         /* WEAR: what is recorded over loses its top, pass by pass */
  b[i] = (int16_t)(knee(old + g * (old_lp * fb + v - old), 0.75f) * 32767.0f);
}
static void write_span(int16_t *b, int L, double w0, double w1, float v0, float v1, float g, float fb, float wa)
{
  if (w1 > w0) {
    int64_t i0 = (int64_t)w0 + 1, i1 = (int64_t)w1; double s = 1.0 / (w1 - w0);
    for (int64_t i = i0; i <= i1; i++) put(b, (int)(L ? i % L : i), v0 + (v1 - v0) * (float)(((double)i - w0) * s), g, fb, wa);
  } else if (w1 < w0) {
    int64_t i1 = (int64_t)w1; if ((double)i1 < w1) i1++;
    int64_t i0 = (int64_t)w0; if ((double)i0 >= w0) i0--;
    double s = 1.0 / (w0 - w1);
    for (int64_t i = i0; i >= i1; i--) put(b, (int)(L ? i % L : i), v0 + (v1 - v0) * (float)((w0 - (double)i) * s), g, fb, wa);
  }
}

void pv_mix(const float *in, float *brk, const int32_t *e8, const float *fr, int flags, float bpm, float *l, float *r, int frames)
{
  static float inp[VIBE_MAX_BLOCK], tp[VIBE_MAX_BLOCK];
  static double wp[VIBE_MAX_BLOCK + 1];
  if (frames > VIBE_MAX_BLOCK) frames = VIBE_MAX_BLOCK;
  if (bpm < 20) bpm = 20;
  float spe = SR * 30.0f / bpm;
  uint32_t bits = pv_fx_bits; int src = pv_fx_src;
  int running = (flags & RUN_PLAY) != 0;

  /* the knobs */
  int in_mode = (int)vibe_param_get(P_INPUT), rsrc = (int)vibe_param_get(P_TAPE_SRC), spd = (int)vibe_param_get(P_TAPE_SPEED);
  float in_gain = vibe_param_get(P_IN_GAIN), fb = vibe_param_get(P_TAPE_FB), wear = vibe_param_get(P_TAPE_WEAR), lvl = vibe_param_get(P_TAPE_LEVEL);
  if (spd < 0) spd = 0; if (spd > 5) spd = 5;
  len_idx = (int)vibe_param_get(P_TAPE_LEN); if (len_idx < 0) len_idx = 0; if (len_idx > 4) len_idx = 4;
  int have_in = in != 0 && in_mode != 0;
  if (rsrc == 0) rsrc = have_in ? 2 : 3;                 /* AUTO: the input when there is one, else the break */

  if (erasing > 0) {                                     /* wiping a tape, a piece a block */
    int n = erasing < 32768 ? erasing : 32768; int16_t *b = tape[cur] + (TMAX - erasing);
    for (int i = 0; i < n; i++) b[i] = 0;
    erasing -= n; if (!erasing) pv_st.tape_gen = pv_st.tape_gen + 1;
  }
  meta *m = &M[cur];
  if (len_idx != len_prev && !grab) {                    /* LENGTH turned to a number of bars: the loop is that long from now on */
    if (len_prev >= 0 && len_idx > 0 && m->has && (double)(4 << len_idx) * m->fpe <= TMAX) { m->e8 = 4 << len_idx; pv_st.tape_gen = pv_st.tape_gen + 1; }
    len_prev = len_idx;
  }
  if (!running && (rec == TR_PASS || rec == TR_HOLD)) rec = TR_OFF;

  /* 1. the break and the input through the effects */
  pv_fx_block(0, brk, frames, e8, fr, spe, src, bits);
  float ipk = 0;
  if (have_in) {
    const float *in2 = vibe_input(1);
    for (int n = 0; n < frames; n++) {
      float v = (in[n] + (in2 ? in2[n] : 0.0f)) * in_gain;
      if (v != v) v = 0; if (v > 4) v = 4; if (v < -4) v = -4;
      float a = v < 0 ? -v : v; if (a > ipk) ipk = a;
      inp[n] = v;
    }
    pv_fx_block(1, inp, frames, e8, fr, spe, src, bits);
  }

  /* 2. the tape turns and plays – a blank one turns too, unheard: the shadow lies on it (GRAB) */
  float sp = SPD[spd], asp = sp < 0 ? -sp : sp; int dir = sp < 0 ? -1 : 1;
  const meta *g = m;
  if (!m->has) { would_be(bpm, flags); g = &G; }
  int Li = g->e8 * g->fpe; double L = (double)Li, inc = 0, inc0 = 0;
  int going = running && !erasing && Li > 8 && rec != TR_FIRST && rec != TR_CLOSING;
  int turning = going && m->has;
  sh_Ln = m->has ? Li : sh_e * G.fpe;
  if (sg.cur != cur || sg.has != m->has || sg.e8 != g->e8 || sg.fpe != g->fpe || sg.off != g->off || sg.spd != spd) {
    if (grab == 1) sh_freeze(1);                         /* (another tape, tempo or speed: what was played does not lie on it) */
    sg.cur = cur; sg.has = m->has; sg.e8 = g->e8; sg.fpe = g->fpe; sg.off = g->off; sg.spd = spd; sh_fill = 0;
  }
  if (rec != TR_OFF) sh_fill = 0;                        /* (what is recorded is on the tape already) */
  float tpk = 0;
  if (going) {
    double tg = target(g, (double)e8[0] + (double)fr[0], sp), err = tg - pos;
    if (err > L * 0.5) err -= L; else if (err < -L * 0.5) err += L;
    inc = inc0 = (double)dir * asp * ((double)bpm / 30.0 / SR) * g->fpe;
    if (!locked || err > 660.0 || err < -660.0) {        /* a restart, a jump in the song: go there */
      if (grab == 1) sh_freeze(1);
      pos = tg; err = 0; locked = 1; tjump = 1; sh_fill = 0;
    }
    inc += err * (1.0 / 1500.0);                         /* stay on the clock gently */
  } else locked = head_ok = 0;
  if (turning) {
    if (!turn_prev) { turn_prev = 1; play_g = pv_tape_mute ? 0.0f : 1.0f; }             /* (it starts as the break does: at once – the step is taken out below) */
    const int16_t *b = tape[cur];
    float w2 = wear * wear, wa1 = 30.0f * w2, wa2 = 1.25f * w2, th = 1.0f - 0.7f * wear, hs = 0.0025f * w2;
    float lpk = 1.0f - vd_coef(1.0f / (VD_TAU * 15000.0f * vd_exp2(-2.1f * wear)), SR), dck = vd_coef(0.003f, SR);
    float pgk = 1.0f - vd_coef(0.004f, SR), pgt = pv_tape_mute ? 0.0f : 1.0f, d1 = 0.7f / SR, d2 = 6.3f / SR;
    for (int n = 0; n < frames; n++) {
      wp[n] = pos;
      double rp = pos;
      if (w2 > 1e-4f) {                                  /* wow and flutter */
        rp += (double)(wa1 * vd_sin(wph1) + wa2 * vd_sin(wph2));
        wph1 += d1; if (wph1 >= 1) wph1 -= 1; wph2 += d2; if (wph2 >= 1) wph2 -= 1;
        if (rp >= L) rp -= L; else if (rp < 0) rp += L;
      }
      int i = (int)rp; float f = (float)(rp - (double)i);
      float a = t16(b, i - 1, Li), bb = t16(b, i, Li), c = t16(b, i + 1, Li), d = t16(b, i + 2, Li);
      float c1 = 0.5f * (c - a), c2 = a - 2.5f * bb + 2.0f * c - 0.5f * d, c3 = 0.5f * (d - a) + 1.5f * (bb - c);
      float y = (((c3 * f + c2) * f + c1) * f + bb) * (1.0f / 32768.0f);
      tz1 += (y - tz1) * lpk; tz2 += (tz1 - tz2) * lpk;
      y = knee(tz2, th) + vd_noise_next(&hiss) * hs;
      play_g += (pgt - play_g) * pgk;
      y *= lvl * play_g;
      if (tjump) { tdc += tprev - y; tjump = 0; }
      if (tdc != 0) { y += tdc; tdc *= dck; if (tdc < 1e-5f && tdc > -1e-5f) tdc = 0; }
      tprev = y; tp[n] = y;
      float ay = y < 0 ? -y : y; if (ay > tpk) tpk = ay;
      pos += inc; if (pos >= L) pos -= L; else if (pos < 0) pos += L;
    }
    wp[frames] = pos;
  } else {
    float dck = vd_coef(0.003f, SR);
    if (tprev != 0) { tdc += tprev; tprev = 0; }         /* the tape stood still: its last value dies away */
    for (int n = 0; n < frames; n++) { tp[n] = tdc; tdc *= dck; if (tdc < 1e-5f && tdc > -1e-5f) tdc = 0; }
    turn_prev = 0; tz1 = tz2 = 0;
    if (going) {                                         /* (the blank tape: where it is, nothing more) */
      for (int n = 0; n < frames; n++) { wp[n] = pos; pos += inc; if (pos >= L) pos -= L; else if (pos < 0) pos += L; }
      wp[frames] = pos;
    }
  }
  pv_fx_block(2, tp, frames, e8, fr, spe, src, bits);

  /* 3. the record head, and the three together */
  int lag = pv_rt_latency; if (lag < 0) lag = 0; if (lag > BD - 64) lag = BD - 64;
  double lagl = (double)lag * (inc0 < 0 ? -inc0 : inc0), lagf = lagl;           /* the head writes where the tape was that long ago (at the tape's own speed:
                                                                                   what the lock on the clock adds changes from block to block) */
  /* ... and always a little behind the play head (which looks two frames to each side, and as far as the wow takes it):
     what is recorded is heard when the tape comes round, never in the same pass – whatever the size of the blocks */
  float wow = 31.25f * wear * wear; int wowi = (int)(wow + 0.999f);
  lagf += 3.0 + (double)wowi;
  if (L > 0) lagf -= L * dfloor(lagf / L);
  lagf *= (double)dir;
  double spare = (lagl > HEAD_GLIDE ? HEAD_GLIDE : lagl) + (double)((float)wowi - wow) + 0.99;   /* how far ahead of its place the head is still behind the play head */
  float rk = 1.0f - vd_coef(1.0f / (VD_TAU * 13000.0f * (asp < 1 ? asp : 1.0f)), SR);
  float rgk = 1.0f - vd_coef(0.004f, SR), rak = 1.0f - vd_coef(0.0012f, SR);   /* the head lifts gently and comes down fast: a note struck with REC keeps its attack */
  float wa = 1.0f - 0.55f * wear * wear;
  double fstep = (double)PV_RATE / SR;
  int16_t *wb = tape[cur];
  int thru = have_in && in_mode == 1;
  int sh_run = going && rec == TR_OFF && grab != 2;      /* the shadow's head is down */
  if (grab == 1 && !sh_run) sh_freeze(1);
  for (int n = 0; n < frames; n++) {
    bd[bw & (BD - 1)] = brk[n];
    float bus = 0;
    if (rsrc != 2) bus += bd[(bw - (uint32_t)lag) & (BD - 1)];   /* the break as it was heard when what comes in now was played */
    bw++;
    if (rsrc != 3 && have_in) bus += inp[n];
    rl1 += (bus - rl1) * rk; rl2 += (rl1 - rl2) * rk; bus = rl2;
    prb[prw & (PR - 1)] = bus; prw++;
    int first = rec == TR_FIRST || rec == TR_CLOSING;
    if (rec != TR_OFF) rec_g += (1.0f - rec_g) * rak; else rec_g -= rec_g * rgk;
    double h0 = 0, hd = 0;                               /* the head's way over the tape in this frame: from h0, hd far */
    if (going) {
      hd = wp[n + 1] - wp[n];
      if (hd > L * 0.5) hd -= L; else if (hd < -L * 0.5) hd += L;
      h0 = wp[n] - lagf + 2.0 * L;                       /* its place (2 L: never below zero, whatever the direction) */
      /* ... and it goes on from where the last frame left it, so that every frame of the tape is passed once and only once – also when
         its place moves by a hair between two blocks (the tempo, WEAR, a latency the host corrects): a frame left out or laid down
         twice is a click on the tape. Far from its place, or the tape turned round: it is set down anew. */
      if (head_ok && (hd < 0) == head_back) {
        double hh = head, e = h0 - hh;
        if (e > L * 0.5 || e < -L * 0.5) { hh += L * dfloor(e / L + 0.5); e = h0 - hh; }
        if (hd < 0 ? dceil(hh) != dceil(h0) : dfloor(hh) != dfloor(h0)) {       /* a frame of the tape lies between the two */
          double ahead = hd < 0 ? e : -e;                /* (ahead of its place: only as far as it stays behind the play head) */
          if (ahead <= spare && ahead >= -HEAD_GLIDE) {
            double a = e * (1.0 / 32.0), lim = (hd < 0 ? -hd : hd) * 0.125;
            h0 = hh; hd += a > lim ? lim : a < -lim ? -lim : a;
          }
        }
      }
      head = h0 + hd; head_ok = 1; head_back = hd < 0;
    }
    if (first) {
      double w1 = free_t + fstep;
      if (w1 >= TMAX - 2) { if (rec == TR_FIRST) close_first(bpm, bpm, flags); if (rec == TR_CLOSING) close_at = free_t; }   /* the tape is full: that is the loop */
      else { write_span(wb, 0, free_t, w1, busprev, bus, rec_g, 0.0f, 1.0f); free_t = w1; }
      if (rec == TR_CLOSING && free_t >= close_at) { seam((int)close_at, (int)free_t); first_done(m, close_e8, close_fpe, c0 - close_lag, 0.0); }
    } else if (rec_g > 1e-4f && turning) {
      write_span(wb, Li, h0, h0 + hd, busprev, bus, rec_g, fb, wa);
      rec_run += hd < 0 ? -hd : hd;
      if (rec == TR_PASS && rec_run >= L) rec = TR_OFF;   /* once round: done */
    }
    if (sh_run && grab != 2) sh_span(Li, h0, h0 + hd, busprev, bus);   /* the tape that always listens */
    busprev = bus;
    float o = knee(brk[n] + (thru ? inp[n] : 0.0f) + tp[n], 0.7f);
    l[n] = r[n] = o;
  }
  c_last = (double)e8[frames - 1] + (double)fr[frames - 1];

  /* for the display */
  if (rec_g > 1e-4f && (gen_cnt += (uint32_t)frames) > (uint32_t)(SR * 0.15f)) { gen_cnt = 0; pv_st.tape_gen = pv_st.tape_gen + 1; }
  m = &M[cur];
  pv_st.tape_buf = cur; pv_st.tape_has = m->has; pv_st.tape_rec = rec; pv_st.tape_erasing = erasing > 0; pv_st.tape_other = undo_ok;
  pv_st.tape_e8 = m->has ? m->e8 : 0; pv_st.tape_len = m->has ? m->e8 * m->fpe : (int)free_t;
  pv_st.tape_bpm = m->has ? 990000.0f / (float)m->fpe : 0.0f;
  pv_st.tape_pos = m->has ? (float)(pos / ((double)m->e8 * m->fpe)) : 0.0f;
  { double o = -m->off, len = (double)(m->e8 > 0 ? m->e8 : 1); o -= len * dfloor(o / len); pv_st.tape_off = (int32_t)(o * m->fpe); }
  pv_st.tape_peak = tpk; pv_st.in_peak = ipk;
  { int ok = !erasing && rec == TR_OFF, f = sh_fill < sh_Ln ? sh_fill : sh_Ln;
    double q = sh_Ln > 0 ? pos / (double)sh_Ln : 0.0;
    pv_st.grab_fill = ok ? f : 0; pv_st.grab_len = sh_Ln; pv_st.grab_e8 = m->has ? m->e8 : sh_e; pv_st.grab_pos = (float)(q - dfloor(q)); }
  VIBE_RELEASE();
  pv_st.grab = grab;
}
