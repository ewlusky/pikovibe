/* PIKOVIBE – the punch-in effects (audio flow): sixteen effects, each on as long as its pad, key, field or the pedal is held.
 * SPDX-License-Identifier: MIT – Copyright (c) 2026 Evan (ewlusky).
 *
 * Three units of the same machine: 0 the break, 1 the audio input, 2 the tape as it plays. Each hears its own signal
 * only, so what is held is also what the tape records – and the layers already on the tape stay as they were.
 *
 * Two kinds. The TIME effects play the last seconds again (a ring per unit): the four loops and the triplet, reverse,
 * scratch, tape stop, half and double speed – one at a time, the one pressed last (pv_fx_src). The TONE effects shape
 * what comes out of that and add up: gate, the two filter sweeps, crush, echo. STUTTER is the engine's own retrigger
 * (pv_stutter), so it is not here. All of it is cut to the clock the engine hands over for every frame: the eighth
 * the frame is in (e8) and how far into it (fr, 0..1). */
#include "pv_shared.h"
#include "vibe_dsp.h"

#define UNITS 3
#define RB (1 << 18)                    /* the ring: 5.4 s at 48 kHz */
#define RM (RB - 1)
#define EB (1 << 17)                    /* the echo: up to 2.7 s at 48 kHz */
#define EM (EB - 1)
#define TONE ((1u << FX_GATE) | (1u << FX_LOWPASS) | (1u << FX_HIPASS) | (1u << FX_CRUSH) | (1u << FX_ECHO))

typedef struct {
  float rb[RB];                         /* what came in */
  float lb[RB];                         /* a loop's own copy, from its anchor on (the ring runs on underneath) */
  float eb[EB];
  int64_t t, A;                         /* frames seen · the anchor of the effect that runs */
  int src, e_last, jump, busy;
  int k, len, q4;                       /* loops: frames since the anchor, the loop's length, a quarter note (what is kept) */
  double p, rate, dec;                  /* tape stop: where it reads, how fast, how fast it slows */
  float ph, span;                       /* scratch: its swing (one an eighth) and how far back it reaches */
  double q;                             /* double speed: a quarter note in frames */
  float dc, prev;                       /* a step in the signal becomes an offset that dies away: no click */
  float gate_g, lp_pos, hp_pos;
  vd_svf lp, hp; vd_svf_c lpc, hpc; int ftick;
  float cr_acc, cr_hold;
  float send, dl, ez, ehp; uint32_t ew; int equiet, eidle;
} unit;
static unit U[UNITS];
static float SR, dck, gck, sck, damp;

void pv_fx_init(float sr)
{
  SR = sr;
  dck = vd_coef(0.003f, sr); gck = 1.0f - vd_coef(0.0012f, sr); sck = 1.0f - vd_coef(0.004f, sr);
  damp = 1.0f - vd_coef(1.0f / (VD_TAU * 3800.0f), sr);
  for (int i = 0; i < UNITS; i++) {
    unit *u = &U[i];
    u->t = (int64_t)RB * 4; u->src = -1; u->e_last = -1; u->gate_g = 1; u->eidle = 1; u->ew = EB * 4u; u->dl = sr * 0.25f;
    vd_svf_set(&u->lpc, 14000.0f, 0.7f, sr); vd_svf_set(&u->hpc, 30.0f, 0.7f, sr);
  }
}

static inline float ring(const unit *u, double p)        /* the ring between two frames */
{
  int64_t i = (int64_t)p; float f = (float)(p - (double)i), a = u->rb[i & RM];
  return a + (u->rb[(i + 1) & RM] - a) * f;
}

static int is_loop(int s) { return s >= FX_LOOP4 && s <= FX_TRIPLET; }
static int loop_len(const unit *u, int s)               /* a quarter is a multiple of 24 frames: every size divides it */
{
  return s == FX_LOOP4 ? u->q4 : s == FX_LOOP8 ? u->q4 / 2 : s == FX_LOOP16 ? u->q4 / 4 : s == FX_LOOP32 ? u->q4 / 8 : u->q4 / 3;
}

static void fx_start(unit *u, int src, float f, float spe)
{
  u->jump = 1;
  if (is_loop(src)) {
    if (!is_loop(u->src)) {
      /* the loop begins on the sixteenth nearest to the press: one just gone is taken from the ring, one just ahead is waited for */
      float s = f * 2.0f; s -= (float)(int)s; if (s >= 0.5f) s -= 1.0f;
      int back = (int)(s * spe * 0.5f);
      u->q4 = (int)(2.0f * spe / 24.0f + 0.5f) * 24;
      if (u->q4 < 96) u->q4 = 96; if (u->q4 > RB - 48) u->q4 = (RB - 48) / 24 * 24;
      if (back > u->q4) back = u->q4;
      u->A = u->t - back; u->k = back;
      for (int i = 0; i < back; i++) u->lb[i] = u->rb[(u->A + i) & RM];
    }
    u->len = loop_len(u, src);                          /* another size while a loop is held: the same anchor, the same beat */
  } else if (src == FX_SCRATCH) {
    u->A = u->t; u->ph = 0; u->span = vd_clamp(0.6f * spe, 64.0f, (float)(RB / 2));
  } else if (src == FX_STOP) {
    float d = 2.0f * spe; if (d < 0.35f * SR) d = 0.35f * SR;
    u->p = (double)u->t; u->rate = 1.0; u->dec = 1.0 / (double)d;
  } else if (src == FX_DOUBLE) {
    u->A = u->t; u->q = 2.0 * (double)spe; if (u->q > RB - 1024) u->q = RB - 1024;
  } else u->A = u->t;                                   /* reverse, half */
  u->src = src;
}

void pv_fx_block(int unit_i, float *buf, int frames, const int32_t *e8, const float *fr, float spe, int src, uint32_t bits)
{
  unit *u = &U[unit_i];
  if (frames <= 0) return;
  if (src == FX_STUTTER || src < 0 || src > FX_DOUBLE) src = -1;
  if (spe < 64.0f) spe = 64.0f;
  uint32_t tone = bits & TONE;
  if (src < 0 && u->src < 0 && !tone && !u->busy) {     /* nothing held, nothing ringing: only remember */
    for (int n = 0; n < frames; n++) { u->rb[u->t & RM] = buf[n]; u->t++; }
    u->e_last = e8[frames - 1]; u->prev = buf[frames - 1];
    return;
  }
  if (src != u->src) fx_start(u, src, fr[0], spe);

  int gate_on = (bits >> FX_GATE) & 1, lp_on = (bits >> FX_LOWPASS) & 1, hp_on = (bits >> FX_HIPASS) & 1,
      crush = (bits >> FX_CRUSH) & 1, echo = (bits >> FX_ECHO) & 1;
  static const float SWEEP[4] = { 4, 8, 16, 32 }, ETIME[4] = { 0.5f, 1.0f, 1.5f, 2.0f };
  float reso = vibe_param_get(P_FX_RESO), qf = 0.7f + reso * reso * 9.0f;
  float up = 1.0f / (SWEEP[(int)vibe_param_get(P_FX_SWEEP) & 3] * spe), down = 1.0f / (0.08f * SR);
  float efb = vd_clamp(vibe_param_get(P_ECHO_FB), 0.0f, 0.92f);
  float dl_t = vd_clamp(ETIME[(int)vibe_param_get(P_ECHO_TIME) & 3] * spe, 32.0f, (float)(EB - 64));
  float crate = 5500.0f / SR, ispe = 1.0f / spe;

  for (int n = 0; n < frames; n++) {
    float x = buf[n], y = x, f = fr[n];
    int e = e8[n], line = e != u->e_last, jump = u->jump;
    u->e_last = e; u->jump = 0;
    u->rb[u->t & RM] = x;

    switch (u->src) {
    case FX_LOOP4: case FX_LOOP8: case FX_LOOP16: case FX_LOOP32: case FX_TRIPLET:
      if (u->k >= 0) {
        if (u->k < u->q4) u->lb[u->k] = x;
        int m = u->k % u->len;
        if (m == 0 && u->k > 0) jump = 1;
        y = u->lb[m];
      }
      if (++u->k >= 2 * u->q4) u->k -= u->q4;
      break;
    case FX_REVERSE:                                    /* each eighth: the one before it, backwards */
      if ((line && u->t > u->A) || u->t - u->A > RB / 2) { u->A = u->t; jump = 1; }
      y = u->rb[(2 * u->A - u->t) & RM];
      break;
    case FX_SCRATCH:                                    /* back and forth over the last bit, once an eighth */
      if (u->t - u->A > RB - (int64_t)u->span - 2048) { u->A = u->t; u->ph = 0; jump = 1; }
      y = ring(u, (double)u->A - (double)(u->span * (0.5f - 0.5f * vd_sin(u->ph + 0.25f))));
      u->ph += ispe; if (u->ph >= 1.0f) u->ph -= 1.0f;
      break;
    case FX_STOP:                                       /* the motor is switched off */
      if (u->rate > 0) { y = ring(u, u->p) * (float)u->rate; u->p += u->rate; u->rate -= u->dec; } else y = 0;
      break;
    case FX_HALF:                                       /* half speed, from the top again every half note */
      if ((line && (e & 3) == 0 && u->t > u->A) || u->t - u->A > RB) { u->A = u->t; jump = 1; }
      y = ring(u, (double)u->A + (double)(u->t - u->A) * 0.5);
      break;
    case FX_DOUBLE: {                                   /* double speed: each quarter starts a quarter back and catches up */
      if ((line && (e & 1) == 0 && u->t > u->A) || (double)(u->t - u->A) > u->q) { u->A = u->t; jump = 1; }
      double p = (double)u->A - u->q + 2.0 * (double)(u->t - u->A);
      y = p >= (double)u->t ? x : ring(u, p);
      break; }
    default: break;
    }
    if (jump) u->dc += u->prev - y;
    if (u->dc != 0) { y += u->dc; u->dc *= dck; if (u->dc < 1e-5f && u->dc > -1e-5f) u->dc = 0; }
    u->prev = y;
    u->t++;

    if (gate_on || u->gate_g < 0.9999f) {               /* gate: the first half of every sixteenth */
      float s = f * 2.0f; s -= (float)(int)s;
      float tg = gate_on ? (s < 0.5f ? 1.0f : 0.0f) : 1.0f;
      u->gate_g += (tg - u->gate_g) * gck; y *= u->gate_g;
    }
    if (lp_on || u->lp_pos > 0) {                       /* the sweeps: down (or up) while held, back in a moment when let go */
      u->lp_pos += lp_on ? up : -down; if (u->lp_pos > 1) u->lp_pos = 1;
      if (!(u->ftick & 15)) vd_svf_set(&u->lpc, 14000.0f * vd_exp2(-6.3f * vd_maxf(u->lp_pos, 0.0f)), qf, SR);
      y = vd_svf_tick(&u->lp, &u->lpc, y).lp;
      if (u->lp_pos <= 0) { u->lp_pos = 0; u->lp.ic1 = u->lp.ic2 = 0; }
    }
    if (hp_on || u->hp_pos > 0) {
      u->hp_pos += hp_on ? up : -down; if (u->hp_pos > 1) u->hp_pos = 1;
      if (!(u->ftick & 15)) vd_svf_set(&u->hpc, 30.0f * vd_exp2(7.4f * vd_maxf(u->hp_pos, 0.0f)), qf, SR);
      y = vd_svf_tick(&u->hp, &u->hpc, y).hp;
      if (u->hp_pos <= 0) { u->hp_pos = 0; u->hp.ic1 = u->hp.ic2 = 0; }
    }
    u->ftick++;
    if (crush) {                                        /* 5.5 kHz, fifteen levels */
      u->cr_acc += crate;
      if (u->cr_acc >= 1.0f) { u->cr_acc -= 1.0f; float v = y * 7.0f; u->cr_hold = (float)(int)(v + (v >= 0 ? 0.5f : -0.5f)) * (1.0f / 7.0f); }
      y = u->cr_hold;
    }
    if (echo || !u->eidle) {                            /* echo: fed while held, it rings out by itself */
      u->eidle = 0;
      u->send += ((echo ? 1.0f : 0.0f) - u->send) * sck;
      u->dl += (dl_t - u->dl) * 0.0003f;               /* a new time is reached like a tape head moved: it glides */
      int di = (int)u->dl; float a = u->eb[(u->ew - (uint32_t)di) & EM], wet = a + (u->eb[(u->ew - (uint32_t)di - 1u) & EM] - a) * (u->dl - (float)di);
      u->ez += (wet - u->ez) * damp;                    /* every repeat a little duller */
      float rep = u->ez - u->ehp; u->ehp += rep * 0.002f;
      u->eb[u->ew & EM] = y * u->send + rep * efb;
      u->ew++;
      y += rep * 0.8f;
      if (u->send < 1e-3f && rep < 3e-5f && rep > -3e-5f) { if (++u->equiet > EB) { u->eidle = 1; u->ez = u->ehp = 0; } } else u->equiet = 0;
    }
    buf[n] = y;
  }
  u->busy = u->dc != 0 || u->gate_g < 0.9999f || u->lp_pos > 0 || u->hp_pos > 0 || !u->eidle;
}
