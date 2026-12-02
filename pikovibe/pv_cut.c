/* PIKOVIBE – auto-cut (control flow): finds the hits in a sample, so that a slice that is PLAYED starts on its hit.
 * SPDX-License-Identifier: MIT – Copyright (c) 2026 Evan (ewlusky).
 *
 * The Pikocore cuts a sample into equal pieces. That is right for a loop cut to the grid, and a little off for
 * everything played by hand – a tape loop above all: the hit a slice is named after comes a moment after its line, or
 * before it. Here every grid line (two a slice: a line per sixteenth) looks for a hit close by and moves onto it; a line
 * with no hit near it stays where it was. The engine uses the lines when CUT is on HITS and a slice is played by a pad,
 * the sequencer, a jump or a retrigger (pv_engine.c, slice_pos); a break that just runs keeps to the grid, as it was
 * played. Called while the slot is not valid: the audio does not read it then.
 *
 * A hit is what is NEW in the sound: louder than everything in the 23 ms before it, or brighter (a hi-hat over a bass
 * note). 23 ms is a whole swing of a note down to 43 Hz, so the slow wave of a bass is not taken for a row of hits. */
#include "pv_shared.h"
#include "vibe_dsp.h"

#define HOP  64                                 /* 1.9 ms */
#define NH   (PV_SLOT_FRAMES / HOP + 8)
#define HOLD 12                                 /* hops looked back at: 23 ms */
#define JOIN 6                                  /* hops: what rises on within 12 ms is one hit */
#define RISE 4                                  /* hops a hit may take to rise: 8 ms (a soft attack), not more – a swell is no hit */
static float ev[NH];                            /* a hit is sure in this hop: how big it is (0..1 of the sample's peak; 0 = none) */
static float fa0[NH], fd0[NH];                  /* at a hit: what was there before it, level and brightness */
static int ev_n, ev_slot = -1, ev_len;
static float gpk = 1, gdk = 1;                  /* the sample's biggest level and biggest step */

static int iabs(int v) { return v < 0 ? -v : v; }

static void analyse(int slot, int len)
{
  const int16_t *x = pv_pool[slot];
  int n = len / HOP; if (n > NH) n = NH;
  gpk = gdk = 1;
  for (int h = 0; h < n; h++) {                 /* the peaks of every hop: of the level, and of the step from frame to frame */
    const int16_t *p = x + h * HOP; int pk = 0, dk = 0, prev = h ? p[-1] : p[0];
    for (int i = 0; i < HOP; i++) { int a = iabs(p[i]), d = iabs(p[i] - prev); if (a > pk) pk = a; if (d > dk) dk = d; prev = p[i]; }
    fa0[h] = (float)pk; fd0[h] = (float)dk;
    if ((float)pk > gpk) gpk = (float)pk; if ((float)dk > gdk) gdk = (float)dk;
  }
  const float fl_a = 0.004f * gpk, fl_d = 0.004f * gdk, small = 0.04f * gpk, bright = 0.7f * gpk / gdk;
  float ra[HOLD], rd[HOLD], la[RISE + 1], ld[RISE + 1], S = 0; int last = -1000, at = 0;
  for (int i = 0; i < HOLD; i++) ra[i] = rd[i] = 0;
  for (int i = 0; i <= RISE; i++) la[i] = ld[i] = 0;
  for (int h = 0; h < n; h++) {
    float pk = fa0[h], dk = fd0[h], A = 0, D = 0;
    for (int i = 0; i < HOLD; i++) { if (ra[i] > A) A = ra[i]; if (rd[i] > D) D = rd[i]; }     /* the loudest of the 23 ms before */
    ra[h % HOLD] = pk; rd[h % HOLD] = dk; ev[h] = 0;
    la[h % (RISE + 1)] = A; ld[h % (RISE + 1)] = D;
    for (int i = 0; i <= RISE; i++) { if (la[i] < A) A = la[i]; if (ld[i] < D) D = ld[i]; }    /* ... as it was before a rise of 8 ms began */
    float v = 0, big = 0.3f * S;                /* a hit that is only louder, not brighter, has to be a real one: 30 % of the loudest lately */
    S = pk > S * 0.992f ? pk : S * 0.992f;
    if (pk >= 1.5f * (A + fl_a) && pk - A > small && pk - A > big) v = pk - A;
    if (dk >= 2.0f * (D + fl_d)) { float w = (dk - D) * bright; if (w > small && w > v) v = w; }
    if (v <= 0) continue;
    if (h - last > JOIN) { at = h; fa0[h] = A; fd0[h] = D; }      /* a new hit; what rises on within 12 ms belongs to it */
    last = h;
    v /= gpk; if (v > 1) v = 1; if (v > ev[at]) ev[at] = v;
  }
  ev_n = n; ev_slot = slot; ev_len = len;
}

static int refine(int slot, int len, int h)     /* the frame just before the hit that is sure in hop h */
{
  const int16_t *x = pv_pool[slot];
  float ta = 1.25f * (fa0[h] + 0.004f * gpk), td = 1.6f * (fd0[h] + 0.004f * gdk);
  int a = (h - RISE) * HOP, b = (h + 1) * HOP, at = h * HOP; if (a < 1) a = 1; if (b > len) b = len;
  for (int i = a; i < b; i++) if ((float)iabs(x[i]) > ta || (float)iabs(x[i] - x[i - 1]) > td) { at = i; break; }
  at -= 48;                                     /* 1.5 ms of air before it: the engine fades a played slice in over them */
  return at < 0 ? 0 : at;
}

void pv_autocut(int slot)
{
  pv_slot *s = &pv_slots[slot];
  int len = s->len, n = s->beats * 2;
  s->cuts = 0;
  if (len < HOP * 16 || n < 2 || n > PV_CUTS) return;
  analyse(slot, len);
  float six = (float)len / (float)n;            /* frames a sixteenth */
  /* how far a line may move. A hit may come early (25 %, 40 ms at most) and, more often, late: 36 % for a line between
   * two slices, and 74 % for the line a slice begins on – that is where the off-beat of a shuffle lies */
  int we = (int)(six * 0.25f), wl = (int)(six * 0.36f), ws = (int)(six * 0.74f);
  if (we > 1320) we = 1320; if (wl > 2178) wl = 2178; if (ws > 4950) ws = 4950;
  if (we < HOP) we = HOP; if (wl < HOP) wl = HOP; if (ws < wl) ws = wl;
  int prevcut = -1;
  for (int k = 0; k < n; k++) {
    int g = (int)((int64_t)k * len / n), best = -1, late = k & 1 ? wl : ws; float bs = -1e9f;
    int h0 = (g - we) / HOP, h1 = (g + late) / HOP; if (g - we < 0) h0 = 0; if (h1 >= ev_n) h1 = ev_n - 1;
    for (int h = h0; h <= h1; h++) {
      if (ev[h] <= 0) continue;
      int d = h * HOP + HOP / 2 - g;
      float sc = 1.5f * vd_log2(ev[h]) - 2.5f * (d < 0 ? (float)-d / (float)we : (float)d / (float)wl);   /* the bigger, and the nearer, the better */
      if (sc > bs) { bs = sc; best = h; }
    }
    int cut = best >= 0 ? refine(slot, len, best) : g;
    if (cut <= prevcut) cut = prevcut + 1;
    if (cut > len - 2) cut = len - 2;
    pv_cuts[slot][k] = cut; prevcut = cut;
  }
  ev_slot = -1;
  s->cuts = n;
}
/* a WAV that begins with a little silence (a sloppy edit): off with it, so that slice 1 is the first hit. A long silence is
 * left alone – that is a rest someone meant. Returns the new length. */
int pv_trim_start(int slot, int len)
{
  int16_t *x = pv_pool[slot]; int pk = 0;
  ev_slot = -1;
  for (int i = 0; i < len; i++) if (iabs(x[i]) > pk) pk = iabs(x[i]);
  if (pk < 256) return len;
  int th = pk / 100, first = 0;
  while (first < len && iabs(x[first]) < th) first++;
  first -= 32;
  if (first < 66 || first > 1980) return len;   /* under 2 ms: nothing to gain · over 60 ms: a rest */
  for (int i = 0; i < len - first; i++) x[i] = x[i + first];
  for (int i = len - first; i < len; i++) x[i] = 0;
  return len - first;
}

/* how much of what happens in the sample happens ON a grid of that many quarter notes (0..1; a quarter of it by chance):
 * tells a loop of four beats from one of three or six when the file's name does not say. */
float pv_grid_score(int slot, int len, int quarters)
{
  if (ev_slot != slot || ev_len != len) analyse(slot, len);
  int n = quarters * 4; if (n < 1 || !ev_n) return 0;
  float six = (float)len / (float)n, on = 0, all = 0;
  int win = (int)(six * 0.12f);
  for (int h = 0; h < ev_n; h++) all += ev[h];
  if (all <= 0) return 0;
  for (int k = 0; k < n; k++) {
    int g = (int)((int64_t)k * len / n), h0 = (g - win + HOP / 2) / HOP, h1 = (g + win + HOP / 2) / HOP;
    if (g - win < 0) h0 = 0; if (h1 >= ev_n) h1 = ev_n - 1;
    for (int h = h0; h <= h1; h++) on += ev[h];
  }
  return on / all;
}
