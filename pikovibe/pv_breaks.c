/* PIKOVIBE – four drum breaks, synthesized at start. No sample is bundled with the firmware (the SDK's rule, and the
 * challenge's: nothing without rights) – every hit here is made from sines and noise, the patterns are this firmware's own.
 * SPDX-License-Identifier: MIT – Copyright (c) 2026 Evan (ewlusky). */
#include "pv_shared.h"
#include "vibe_dsp.h"

static float tmp[PV_SLOT_FRAMES];
static uint32_t seed = 0xC0FFEEu;
static float rnd(void) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return (float)(int32_t)seed * (1.0f / 2147483648.0f); }

enum { KICK, SNARE, HAT, OPEN, RIM };
typedef struct { const char *name; int bpm; float swing; const char *k, *s, *h, *o, *rim; float room, drive; } brk;

/* 2 bars of sixteenths each: X = accent, x = normal, g = ghost, . = none */
static const brk BRK[PV_BUILTIN] = {
  { "HOTWIRE 165", 165, 0.08f,
    "X.X.......X.....X.X.......xX....",
    "....X..g.g..X..g....X..g.g..X.gx",
    "x.x.x.x.x.x.x.x.x.x.x.x.x.x.x...",
    "..............................X.",
    "................................", 0.14f, 1.3f },
  { "SLOWJAM 92", 92, 0.18f,
    "X......X..X.....X......X.XX.....",
    "....X.......X..g....X.......X..g",
    "XxgxXxgxXxgxXxgxXxgxXxgxXxgxXxgx",
    "..........................X.....",
    "..g.......g.......g.......g.....", 0.18f, 1.1f },
  { "STEPPER 172", 172, 0.0f,
    "X.........X.......X.....X.......",
    "....X.......X..g....X.......X...",
    "..x...x...x...x...x...x...x...xx",
    "......X...............X.........",
    "...g.......g.......g......g.....", 0.12f, 1.5f },
  { "SHUFFLE 128", 128, 0.30f,
    "X.....X...X.....X.....X.X.X.....",
    "....X..g...gX.......X..g.g..X...",
    "x.xgx.xgx.xgx.xgx.xgx.xgx.xgx.xg",
    "...............X................",
    "................................", 0.16f, 1.2f },
};

static float vel_of(char c) { return c == 'X' ? 1.0f : c == 'x' ? 0.7f : c == 'g' ? 0.28f : 0.0f; }

static void hit(int kind, int at, float vel, int total, float sr)
{
  vd_svf f1 = { 0, 0 }, f2 = { 0, 0 }; vd_noise nz = { (uint32_t)(at * 2654435761u) | 1u };
  float ph = 0, ph2 = 0, len_s = kind == KICK ? 0.45f : kind == SNARE ? 0.32f : kind == OPEN ? 0.42f : kind == RIM ? 0.08f : 0.09f;
  int len = (int)(len_s * sr);
  float tune = 1.0f + rnd() * 0.015f;                 /* a little life: no two hits the same */
  vd_svf_c hp, bp, lp;
  vd_svf_set(&hp, 7200.0f, 0.7f, sr); vd_svf_set(&bp, 2400.0f, 0.9f, sr); vd_svf_set(&lp, 9000.0f, 0.6f, sr);
  for (int n = 0; n < len && at + n < total; n++) {
    float t = (float)n / sr, s = 0;
    switch (kind) {
    case KICK: {
      float fq = (48.0f + 125.0f * vd_exp2(-t * 38.0f)) * tune; ph += fq / sr; if (ph >= 1) ph -= 1;
      s = vd_sin(ph) * vd_exp2(-t * 11.0f) * 1.5f + vd_noise_next(&nz) * vd_exp2(-t * 500.0f) * 0.3f;
      s = vd_tanh(s * 1.3f);
      break; }
    case SNARE: {
      ph += 182.0f * tune / sr; if (ph >= 1) ph -= 1; ph2 += 331.0f * tune / sr; if (ph2 >= 1) ph2 -= 1;
      float body = (vd_sin(ph) * 0.6f + vd_sin(ph2) * 0.35f) * vd_exp2(-t * 32.0f);
      float nn = vd_svf_tick(&f1, &bp, vd_noise_next(&nz)).bp * 2.2f + vd_svf_tick(&f2, &hp, vd_noise_next(&nz)).hp * 0.5f;
      s = body + nn * vd_exp2(-t * 22.0f) * 0.8f;
      break; }
    case HAT: case OPEN: {
      /* six square partials (the classic metal cluster) plus noise, through a high-pass */
      static const float P[6] = { 205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f };
      float m = 0; for (int k = 0; k < 6; k++) { float p = t * P[k] * 3.17f * tune; p -= (float)(int)p; m += p < 0.5f ? 1.0f : -1.0f; }
      float x = m * 0.12f + vd_noise_next(&nz) * 0.6f;
      s = vd_svf_tick(&f1, &hp, x).hp * vd_exp2(-t * (kind == HAT ? 80.0f : 9.0f)) * 0.45f;
      break; }
    case RIM: {
      ph += 1700.0f / sr; if (ph >= 1) ph -= 1;
      s = (vd_sin(ph) * 0.5f + vd_svf_tick(&f1, &bp, vd_noise_next(&nz)).bp) * vd_exp2(-t * 90.0f);
      break; }
    }
    tmp[at + n] += s * vel;
  }
}

static void make_break(int slot, const brk *b, float sr)
{
  float sixteenth = 60.0f / (float)b->bpm / 4.0f;
  int total = (int)(sixteenth * 32.0f * sr);
  if (total > PV_SLOT_FRAMES) total = PV_SLOT_FRAMES;
  for (int i = 0; i < total; i++) tmp[i] = 0;
  const char *lane[5] = { b->k, b->s, b->h, b->o, b->rim };
  for (int st = 0; st < 32; st++) {
    float tt = (float)st * sixteenth + ((st & 1) ? b->swing * sixteenth : 0.0f);
    for (int k = 0; k < 5; k++) {
      float v = vel_of(lane[k][st]);
      if (v <= 0) continue;
      if (k == HAT && lane[OPEN][st] != '.') continue;   /* an open hat chokes the closed one */
      float hum = rnd() * 0.004f;                      /* ±4 ms: played, not programmed */
      int at = (int)((tt + (hum > 0 ? hum : 0)) * sr);
      hit(k, at, v * (0.9f + 0.1f * rnd()), total, sr);
    }
  }
  /* a small room (three combs, an all-pass) and a tape-ish drive: it should sound like a record, not a drum machine */
  static float c1[2003], c2[2593], c3[3121], ap[557];
  int i1 = 0, i2 = 0, i3 = 0, ia = 0; float lpz = 0, hpz = 0;
  for (int i = 0; i < 2003; i++) c1[i] = 0; for (int i = 0; i < 2593; i++) c2[i] = 0; for (int i = 0; i < 3121; i++) c3[i] = 0; for (int i = 0; i < 557; i++) ap[i] = 0;
  float peak = 0, pre = 0;
  for (int i = 0; i < total; i++) { float a = tmp[i] < 0 ? -tmp[i] : tmp[i]; if (a > pre) pre = a; }
  float norm = pre > 0 ? 1.0f / pre : 1.0f, tn = vd_tanh(b->drive);
  for (int i = 0; i < total; i++) {
    float x = tmp[i] * norm;
    float y1 = c1[i1], y2 = c2[i2], y3 = c3[i3];
    c1[i1] = x + y1 * 0.62f; c2[i2] = x + y2 * 0.60f; c3[i3] = x + y3 * 0.58f;
    if (++i1 >= 2003) i1 = 0; if (++i2 >= 2593) i2 = 0; if (++i3 >= 3121) i3 = 0;
    float rv = (y1 + y2 + y3) * 0.33f, a = ap[ia]; ap[ia] = rv + a * 0.5f; rv = a - rv * 0.5f; if (++ia >= 557) ia = 0;
    float wet = x + rv * b->room;
    lpz += (wet - lpz) * 0.55f;                       /* a gentle top roll-off */
    hpz += (lpz - hpz) * 0.0025f;                     /* and no rumble */
    float y = vd_tanh((lpz - hpz) * b->drive) / tn + rnd() * 0.002f;   /* a breath of noise floor */
    tmp[i] = y;
    float ay = y < 0 ? -y : y; if (ay > peak) peak = ay;
  }
  float g = peak > 0 ? 0.70f * 32767.0f / peak : 0;     /* -3 dB, as the Pikocore's loader normalises */
  for (int i = 0; i < total; i++) pv_pool[slot][i] = (int16_t)(tmp[i] * g);
  pv_slot *s = &pv_slots[slot];
  s->len = total; s->beats = 16; s->bpm_x100 = b->bpm * 100;
  int k = 0; while (b->name[k] && k < 39) { s->name[k] = b->name[k]; k++; } s->name[k] = 0;
}

void pv_overview(int slot);
void pv_breaks_init(void)
{
  for (int i = 0; i < PV_BUILTIN; i++) {
    make_break(i, &BRK[i], (float)PV_RATE);
    pv_overview(i);
    VIBE_RELEASE();
    pv_slots[i].valid = 1;
  }
}
