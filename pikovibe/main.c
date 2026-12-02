/* PIKOVIBE – a Pikocore-style lo-fi breakbeat mangler for VIBE FM. The control flow: pages, controls, loading, saving.
 * SPDX-License-Identifier: MIT – Copyright (c) 2026 Evan (ewlusky).
 * After the Pikocore by Zack Scholl / Infinite Digits (pikocore, MIT) – see LICENSE and README.md.
 *
 *   PADS 1-16 / KEYS     hold = play that slice (and record it); hold two = retrigger, the second sets the speed
 *   K1 BREAK  K2 TONE  K3 CHAOS  K4 LOAD  K5 LOFI  K6 SEQ – encoders 1-4 are the four values on the page
 *   A sample · B break · DATA tempo (push = tap) · PLAY restart · STOP stop · REC sequencer record
 *   F1 HALF  F2 LOCK  F3 RESET  F4 STUTTER (hold)  F5 REVERSE  F6 SAVE (SHIFT+F6 load) – HOME: the controls of the page */
#include "pv_shared.h"
#include "vibe_gfx.h"
#include "vibe_dsp.h"

VIBE_PARALLEL_AUDIO

int16_t pv_pool[PV_SLOTS][PV_SLOT_FRAMES];
pv_slot pv_slots[PV_SLOTS];
void pv_breaks_init(void);

/* ---- parameters ---------------------------------------------------------------------------------------------- */
static const char *const LOFI_CH[3] = { "CLEAN", "PIKO", "CRUSH" };
static const char *const SLICE_CH[5] = { "AUTO", "4", "8", "16", "32" };
static const char *const OFFON[2] = { "OFF", "ON" };
static const char *const DIR_CH[2] = { "FWD", "REV" };
static const vibe_param PARAMS[P_COUNT] = {
  { "sample",    "Sample",     0, 15, 0,    "",    16, 0 },
  { "break",     "Break",      0, 1, 0,     "",    0, 0 },
  { "tempo",     "Tempo",      50, 305, 165, "BPM", 52, 0 },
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
};
static const char *const GROUPS[P_COUNT] = {
  "BREAK", "BREAK", "BREAK", "BREAK", "TONE", "TONE", "TONE", "TONE", "CHAOS", "CHAOS", "CHAOS", "CHAOS",
  "LOFI", "LOFI", "LOFI", "LOFI", "SEQ", "SEQ", "PLAY", "PLAY", "PLAY" };
static const vibe_card CARDS[] = { { "BREAK", 6, "selector 1 + 8" }, { "TONE", 6, "selector 2 + 3" }, { "CHAOS", 6, "selector 4 + 5" },
  { "LOFI", 6, "the sound of the Pico" }, { "SEQ", 6, "128 steps" }, { "PLAY", 6, 0 } };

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

enum { PG_BREAK, PG_TONE, PG_CHAOS, PG_LOAD, PG_LOFI, PG_SEQ, PG_COUNT };
static const char *const PAGE_NAME[PG_COUNT] = { "BREAK", "TONE", "CHAOS", "LOAD", "LOFI", "SEQ" };
static const uint32_t PAGE_COL[PG_COUNT] = { ACCENT, TEAL, PINK, YELLOW, 0x8C7CFF, 0x4FD06B };
static const int PAGE_P[PG_COUNT][4] = {
  { P_SAMPLE, P_BREAK, P_TEMPO, P_VOLUME }, { P_FILTER, P_STRETCH, P_GATE, P_GATEPROB }, { P_JUMP, P_RETRIG, P_TUNNEL, P_REVERSE },
  { -1, -1, -1, -1 }, { P_LOFI, P_SLICES, P_LEVEL, P_MIDIOUT }, { P_SEQREC, P_SEQPLAY, -2, -3 } };

static int page, help, shift, toast_t; static char toast[48];
static uint32_t pad_down, note_cnt[16];
static int seq_cur;
static float enc_acc[8];

/* ---- small text helpers (no libc) ---------------------------------------------------------------------------- */
static int scpy(char *d, const char *s, int max) { int n = 0; while (s && s[n] && n < max - 1) { d[n] = s[n]; n++; } d[n] = 0; return n; }
static int scat(char *d, const char *s, int max) { int n = 0; while (d[n]) n++; return n + scpy(d + n, s, max - n); }
static char lc(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
static void say(const char *s) { scpy(toast, s, sizeof toast); toast_t = 45; }

static void held_update(void)
{
  uint32_t m = pad_down;
  for (int i = 0; i < 16; i++) if (note_cnt[i]) m |= 1u << i;
  pv_held = m;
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

/* ---- saving: the parameters, the sequence, the loaded samples' paths (the Pico's save / load) ------------------ */
#define USER_SLOTS (PV_SLOTS - PV_BUILTIN)
static char user_path[USER_SLOTS][256];
typedef struct { uint32_t magic; float p[P_COUNT]; int32_t seq_len; uint8_t seq[128]; char path[USER_SLOTS][256]; } save_t;
static save_t sv;
static void save_state(int quiet)
{
  sv.magic = 0x31564B50u;   /* "PKV1" */
  for (int i = 0; i < P_COUNT; i++) sv.p[i] = pget(i);
  sv.seq_len = pv_st.seq_len; for (int i = 0; i < 128; i++) sv.seq[i] = pv_st.seq[i];
  for (int i = 0; i < USER_SLOTS; i++) scpy(sv.path[i], user_path[i], 256);
  int r = vibe_store_write("state.bin", &sv, sizeof sv);
  if (!quiet) say(r == 0 ? "SAVED" : "SAVE FAILED");
}
static void queue_load(const char *path, int slot);
static void load_state(int at_start)
{
  if (vibe_store_read("state.bin", &sv, sizeof sv) != (int)sizeof sv || sv.magic != 0x31564B50u) { if (!at_start) say("NOTHING SAVED"); return; }
  for (int i = 0; i < P_COUNT; i++) pset(i, sv.p[i]);
  pv_send(C_SEQ_CLEAR, 0, 0);
  for (int i = 0; i < sv.seq_len && i < 128; i++) pv_send(C_SEQ_SET, i, sv.seq[i]);
  pv_send(C_SEQ_LEN, sv.seq_len, 0);
  if (at_start) for (int i = 0; i < USER_SLOTS; i++) if (sv.path[i][0]) queue_load(sv.path[i], PV_BUILTIN + i);
  if (!at_start) say("LOADED");
}

/* ---- the waveform overview ------------------------------------------------------------------------------------- */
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

/* ---- media: browsing and loading WAVs (SDK 13) – never from the audio --------------------------------------------- */
#define FILEBUF (12 << 20)
static uint8_t filebuf[FILEBUF];
static char cur[VIBE_MEDIA_PATH], lines[64][160]; static int nlines, sel, top, list_want = 1, list_more;
static char srcs[2048];
enum { J_IDLE, J_WAIT, J_READ, J_FREE };
static struct { int state; char path[VIBE_MEDIA_PATH]; int slot; uint64_t off; uint32_t b0; } job;
static struct { char path[VIBE_MEDIA_PATH]; int slot; } jq[16]; static int jq_n;
static int load_slot = PV_BUILTIN;
static char load_err[64];

static const char *field(const char *l, int k) { while (k-- > 0) { while (*l && *l != '\t') l++; if (*l) l++; } return l; }
static int ends_wav(const char *s) { int n = 0; while (s[n]) n++; return n > 4 && s[n - 4] == '.' && lc(s[n - 3]) == 'w' && lc(s[n - 2]) == 'a' && lc(s[n - 1]) == 'v'; }

static void queue_load(const char *path, int slot)
{
  if (jq_n >= 16) return;
  scpy(jq[jq_n].path, path, VIBE_MEDIA_PATH); jq[jq_n].slot = slot; jq_n++;
}
static int next_free_slot(void)
{
  for (int i = PV_BUILTIN; i < PV_SLOTS; i++) if (!pv_slots[i].valid && !user_path[i - PV_BUILTIN][0]) return i;
  return load_slot;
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
static int decode_wav(int n, int slot, const char *name)
{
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
    p += 8 + (int)sz + (int)(sz & 1);
  }
  if (!data || !ch || !rate || !(fmt == 1 || fmt == 3) || !(bits == 8 || bits == 16 || bits == 24 || bits == 32)) { scpy(load_err, "UNSUPPORTED WAV", 64); return -1; }
  int bps = bits / 8, frames = (int)(dlen / (uint32_t)(bps * ch));
  if (frames < 64) { scpy(load_err, "TOO SHORT", 64); return -1; }
  /* mono, then 33 kHz (a low-pass first when coming down, as sox does in the Pikocore's loader) */
  double step = (double)rate / PV_RATE; int out = (int)(frames / step); if (out > PV_SLOT_FRAMES) out = PV_SLOT_FRAMES;
  float lpc = rate > PV_RATE ? 1.0f - vd_coef(1.0f / (VD_TAU * 13000.0f), (float)rate) : 1.0f, z1 = 0, z2 = 0, peak = 0;
  float m0 = 0, m1 = 0; int src = 0;
  for (int o = 0; o < out; o++) {
    double want = o * step;
    while (src <= (int)want + 1 && src < frames) {     /* the next source frame, mono, low-passed */
      const uint8_t *f = data + (size_t)src * (size_t)(bps * ch); float m = 0;
      for (int c = 0; c < ch; c++, f += bps) {
        float v;
        if (fmt == 3 && bits == 32) { union { uint32_t u; float x; } cv; cv.u = rd32(f); v = cv.x; }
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
  float g = peak > 1e-5f ? 0.70f / (peak * 0.5f) : 1.0f;   /* normalise to -3 dB */
  for (int o = 0; o < out; o++) pv_pool[slot][o] = (int16_t)vd_clamp((float)pv_pool[slot][o] * g, -32767.0f, 32767.0f);
  /* tempo and slices: beatsY = quarters (slices = 2 Y, as the Pikocore's loader), bpmX = tempo – else a good guess */
  float secs = (float)out / PV_RATE;
  int beats = num_after(name, "beats"), bpm = num_after(name, "bpm");
  if (!beats && bpm) beats = (int)(secs * bpm / 60.0f + 0.5f);
  if (!beats) {
    int best = 4; float bd = 1e9f;
    for (int q = 1; q <= 128; q *= 2) { float b = q * 60.0f / secs; if (b < 70 || b > 190) continue; float dd = b > 130 ? b - 130 : 130 - b; if (dd < bd) { bd = dd; best = q; } }
    beats = best;
  }
  if (beats < 1) beats = 1; if (beats > 64) beats = 64;
  if (!bpm) bpm = (int)(beats * 60.0f / secs + 0.5f);
  pv_slot *s = &pv_slots[slot];
  s->len = out; s->beats = beats * 2; s->bpm_x100 = bpm * 100;
  const char *b = name; for (const char *p = name; *p; p++) if (*p == '/') b = p + 1;
  int k = 0; while (b[k] && b[k] != '.' && k < 39) { s->name[k] = b[k]; k++; } s->name[k] = 0;
  pv_overview(slot);
  return 0;
}

static int valid_index_of(int slot) { int n = 0; for (int i = 0; i < PV_SLOTS; i++) { if (i == slot) return n; if (pv_slots[i].valid) n++; } return 0; }

static void job_step(void)
{
  for (int guard = 0; guard < 64; guard++) {
    if (job.state == J_IDLE) {
      if (!jq_n) return;
      scpy(job.path, jq[0].path, VIBE_MEDIA_PATH); job.slot = jq[0].slot;
      for (int i = 1; i < jq_n; i++) jq[i - 1] = jq[i]; jq_n--;
      pv_slots[job.slot].valid = 0; VIBE_RELEASE();    /* the audio lets go of it … */
      job.b0 = pv_st.blocks; job.off = 0; job.state = J_READ; load_err[0] = 0;
      say("LOADING …");
    }
    if (job.state == J_READ) {
      if (job.off >= FILEBUF) { job.state = J_WAIT; continue; }
      int want = FILEBUF - (int)job.off; if (want > (1 << 20)) want = 1 << 20;
      int r = vibe_media_read(job.path, job.off, filebuf + job.off, want);
      if (r == VIBE_MEDIA_PENDING) return;
      if (r < 0) { scpy(load_err, "FILE GONE", 64); say("FILE GONE"); job.state = J_IDLE; user_path[job.slot - PV_BUILTIN][0] = 0; continue; }
      if (r == 0) { job.state = J_WAIT; continue; }
      job.off += (uint64_t)r; continue;
    }
    if (job.state == J_WAIT) {                         /* … two whole blocks later it surely has */
      VIBE_ACQUIRE();
      if (pv_st.blocks - job.b0 < 2) return;
      int ok = decode_wav((int)job.off, job.slot, job.path) == 0;
      if (ok) {
        VIBE_RELEASE(); pv_slots[job.slot].valid = 1;
        scpy(user_path[job.slot - PV_BUILTIN], job.path, 256);
        pset(P_SAMPLE, (float)valid_index_of(job.slot));
        say(pv_slots[job.slot].name);
        load_slot = next_free_slot();
      } else { say(load_err); user_path[job.slot - PV_BUILTIN][0] = 0; }
      job.state = J_IDLE;
    }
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
      char key[64]; int k = 0; while (p[k] && p[k] != '\t' && p[k] != '\n' && k < 63) { key[k] = p[k]; k++; } key[k] = 0;
      const char *lab = field(p, 2); char labb[96]; int m = 0; while (lab[m] && lab[m] != '\n' && m < 95) { labb[m] = lab[m]; m++; } labb[m] = 0;
      scpy(lines[nlines], "s\t", 160); scat(lines[nlines], key, 160); scat(lines[nlines], "\t", 160); scat(lines[nlines], labb[0] ? labb : key, 160);
      nlines++; p = *nl ? nl + 1 : nl;
    }
    return;
  }
  int r = vibe_media_list(cur, 0, buf, sizeof buf - 1);
  if (r == VIBE_MEDIA_PENDING) return;
  list_want = 0; nlines = 0;
  if (r < 0) { cur[0] = 0; list_want = 1; return; }
  buf[r] = 0;
  for (char *p = buf; *p && nlines < 64; ) {
    char *nl = p; while (*nl && *nl != '\n') nl++;
    int len = (int)(nl - p); char ln[160]; if (len > 159) len = 159; for (int i = 0; i < len; i++) ln[i] = p[i]; ln[len] = 0;
    if (ln[0] == 'd' || ends_wav(field(ln, 2))) scpy(lines[nlines++], ln, 160);
    p = *nl ? nl + 1 : nl;
  }
  list_more = 0;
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
  else { queue_load(p, load_slot); user_path[load_slot - PV_BUILTIN][0] = 0; }
}

/* ---- init ------------------------------------------------------------------------------------------------- */
void vibe_on_init(float sr)
{
  vibe_notes(VIBE_NOTES);                    /* keys, MIDI and the DAW's notes: slices, like the Pikocore's MIDI-note mode */
  vibe_params(PARAMS, P_COUNT);
  vibe_param_groups(GROUPS);
  vibe_editor_cards(CARDS, sizeof CARDS / sizeof CARDS[0]);
  vibe_editor_accent(ACCENT);
  vibe_editor_control(P_SAMPLE, VIBE_CTL_MENU); vibe_editor_control(P_LOFI, VIBE_CTL_MENU); vibe_editor_control(P_SLICES, VIBE_CTL_MENU);
  for (int p = P_MIDIOUT; p <= P_DIR; p++) vibe_editor_control(p, VIBE_CTL_TOGGLE);
  vibe_param_help(P_BREAK, "The Pikocore's BREAK: every probability and the wave folder at once, each on its own curve.");
  vibe_param_help(P_VOLUME, "Left of the middle: quieter (a dead zone that eats the quiet parts). Right: the wave folder.");
  vibe_param_help(P_FILTER, "A resonant low-pass in 46 steps. Fully right: off. It moves with the tempo, as on the Pico.");
  vibe_param_help(P_STRETCH, "Lo-fi grain time-stretch: the break slows down, the pitch stays. Off at the left.");
  vibe_param_help(P_GATE, "Cuts each slice short. Fully right: off.");
  vibe_param_help(P_TUNNEL, "The chance that a beat comes from another sample.");
  vibe_param_help(P_LOFI, "CLEAN: 16 bit, smooth. PIKO: 8 bit at 33 kHz, held like the Pico's PWM. CRUSH: harder.");
  vf_mode(VF_ON_HOLD); vf_clicks(1);
  vibe_outputs(0);
  pv_engine_init(sr);
  pv_breaks_init();
  { char p[8]; int x, y, pad; vibe_media_dropped(p, 0, &pad, &x, &y); }   /* ask for drops: a WAV onto the window loads it */
  load_state(1);
  load_slot = next_free_slot();
  list_want = 1;
  say("PIKOVIBE");
}

/* ---- events ------------------------------------------------------------------------------------------------ */
static int pad_combo(uint32_t m, int a, int b, int c, int d) { uint32_t want = (1u << a) | (1u << b) | (1u << c) | (1u << d); return (m & 0xFFu) == want; }
static void toggle(int p) { pset(p, pget(p) > 0.5f ? 0 : 1); }
static void turn(int p, float det)
{
  const vibe_param *d = &PARAMS[p];
  if (d->steps > 0) {
    enc_acc[p % 8] += det;
    int s = (int)enc_acc[p % 8]; if (!s) return; enc_acc[p % 8] -= (float)s;
    float st = (d->max - d->min) / (float)(d->steps - 1);
    pset(p, pget(p) + s * st);
  } else pset(p, pget(p) + det * (shift ? 0.002f : 0.0125f) * (d->max - d->min));
  if (p == P_BREAK) apply_break();
  if (p == P_VOLUME) pv_dist_src = 0;
  if (p == P_SEQREC && pget(P_SEQREC) > 0.5f) pset(P_SEQPLAY, 0);    /* recording stops the playing, as on the Pico */
  if (p == P_SEQPLAY && pget(P_SEQPLAY) > 0.5f) pset(P_SEQREC, 0);
}
static uint64_t tap_last; static float tap_avg;
static void tap_tempo(void)
{
  uint64_t now = vibe_frames();
  if (tap_last && now > tap_last) {
    float dt = (float)(now - tap_last) / 48000.0f;    /* (frames of the timeline; the rate is the host's – close enough to 48k) */
    if (dt > 0.2f && dt < 1.5f) { tap_avg = tap_avg > 0 ? tap_avg * 0.6f + dt * 0.4f : dt; pset(P_TEMPO, 60.0f / tap_avg); }
    else tap_avg = 0;
  }
  tap_last = now;
}

static void seq_edit(int step, int value) { int b = pv_st.beats > 0 ? pv_st.beats : 16; value %= b; if (value < 0) value += b; pv_send(C_SEQ_SET, step, value); }

static void soft_key(int k, int down)
{
  if (page == PG_LOAD) {
    if (!down) return;
    switch (k) {
    case 0: browse_up(); break;
    case 1: browse_open(); break;
    case 2: load_slot = load_slot > PV_BUILTIN ? load_slot - 1 : PV_SLOTS - 1; break;
    case 3: load_slot = load_slot < PV_SLOTS - 1 ? load_slot + 1 : PV_BUILTIN; break;
    case 4: if (vibe_media_add(1) < 0) say("NO FOLDER DIALOG HERE"); break;
    case 5: if (shift) load_state(0); else save_state(0); break;
    }
    return;
  }
  if (page == PG_SEQ && k < 5) {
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
  switch (k) {
  case 0: if (down) toggle(P_HALF); break;
  case 1: if (down) toggle(P_LOCK); break;
  case 2: if (down) { pset(P_BREAK, 0); apply_break(); pset(P_VOLUME, PARAMS[P_VOLUME].def); pv_dist_src = 0; say("FX RESET"); } break;
  case 3: pv_stutter = down; break;
  case 4: if (down) toggle(P_DIR); break;
  case 5: if (down) { if (shift) load_state(0); else save_state(0); } break;
  }
}

static int touch_tab(int x, int y) { if (y >= 40 && y < 68 && x >= 10 && x < 470) { int i = (x - 10) / (460 / PG_COUNT); return i < PG_COUNT ? i : -1; } return -1; }

void vibe_on_event(const vibe_event *e)
{
  if (e->type == VIBE_EV_MEDIA) {
    if (e->id == VIBE_MEDIA_EV_SOURCES) { if (!cur[0]) list_want = 1; }
    if (e->id == VIBE_MEDIA_EV_DROPPED) { char p[VIBE_MEDIA_PATH]; int pad, x, y; while (vibe_media_dropped(p, sizeof p, &pad, &x, &y) == 1) if (ends_wav(p)) queue_load(p, load_slot); }
    job_step(); list_step();
    return;
  }
  if (e->type == VIBE_EV_SAVE) { save_state(1); return; }
  if (e->type == VIBE_EV_CLOCK) { pv_send(C_CLOCK, 0, 0); return; }
  if (e->type == VIBE_EV_PEDAL && e->id == VIBE_PEDAL_SWITCH) { pv_stutter = e->down; return; }
  if (e->type == VIBE_EV_PARAM) { if (e->id == P_BREAK) apply_break(); if (e->id == P_VOLUME) pv_dist_src = 0; return; }

  int id, r = vf_event(e, &id);
  if (r != VF_NO) return;

  switch (e->type) {
  case VIBE_EV_PAD:
    if (e->id < 16) {
      if (e->down) pad_down |= 1u << e->id; else pad_down &= ~(1u << e->id);
      held_update();
      if (e->down) {                         /* the Pikocore's four-button combos (pads 1-8) */
        if (pad_combo(pad_down, 2, 3, 4, 5) || pad_combo(pad_down, 1, 2, 5, 6)) { toggle(P_LOCK); say(pget(P_LOCK) > 0.5f ? "CLOCK LOCK ON" : "CLOCK LOCK OFF"); }
        if (pad_combo(pad_down, 0, 1, 6, 7)) { pset(P_BREAK, 0); apply_break(); say("FX RESET"); }
        if (pad_combo(pad_down, 0, 3, 4, 7)) pv_send(C_TOGGLE, 0, 0);
      }
    }
    break;
  case VIBE_EV_NOTE: {
    int s = (e->id - 48) % 16; if (s < 0) s += 16;
    if (e->down) note_cnt[s]++; else if (note_cnt[s]) note_cnt[s]--;
    held_update();
    break; }
  case VIBE_EV_ENCODER: {
    float v = e->value;
    if (e->id <= VE_4) {
      if (page == PG_LOAD) { if (e->id == VE_1) { sel += v > 0 ? 1 : -1; if (sel < 0) sel = 0; if (sel >= nlines) sel = nlines - 1; if (sel < 0) sel = 0; } break; }
      int p = PAGE_P[page][e->id];
      if (p >= 0) turn(p, v);
      else if (p == -2) { int n = pv_st.seq_len + (v > 0 ? 1 : -1); if (n < 0) n = 0; if (n > 128) n = 128; if (n > pv_st.seq_len) pv_send(C_SEQ_SET, n - 1, pv_st.beat); else pv_send(C_SEQ_LEN, n, 0); }
      else if (p == -3) seq_edit(seq_cur, pv_st.seq[seq_cur] + (v > 0 ? 1 : -1));
    } else if (e->id == VE_A) {
      if (page == PG_SEQ) { seq_cur += v > 0 ? 1 : -1; int n = pv_st.seq_len > 0 ? pv_st.seq_len : 1; if (seq_cur < 0) seq_cur = n - 1; if (seq_cur >= n) seq_cur = 0; }
      else turn(P_SAMPLE, v);
    } else if (e->id == VE_B) {
      if (page == PG_SEQ) seq_edit(seq_cur, pv_st.seq[seq_cur] + (v > 0 ? 1 : -1));
      else turn(P_BREAK, v);
    } else if (e->id == VE_DATA) {
      if (page == PG_LOAD) { sel += v > 0 ? 1 : -1; if (sel >= nlines) sel = nlines - 1; if (sel < 0) sel = 0; }
      else turn(P_TEMPO, v);
    }
    break; }
  case VIBE_EV_BUTTON: {
    int b = e->id, d = e->down;
    if (b == VB_SHIFT) { shift = d; break; }
    if (b >= VB_F1 && b <= VB_F6) { if (!help) soft_key(b - VB_F1, d); break; }
    if (!d) break;
    if (b == VB_HOME) { help = !help; break; }
    if (b == VB_RETURN) { if (help) help = 0; else if (page == PG_LOAD && cur[0]) browse_up(); else page = PG_BREAK; break; }
    if (help) break;
    if (b >= VB_K1 && b <= VB_K6) { page = b - VB_K1; if (page == PG_LOAD) list_want = 1; break; }
    if (b == VB_PLAY) { pv_send(pv_st.muted ? C_START : C_RESTART, 0, 0); break; }
    if (b == VB_STOP) { pv_send(C_STOP, 0, 0); break; }
    if (b == VB_REC) { toggle(P_SEQREC); if (pget(P_SEQREC) > 0.5f) pset(P_SEQPLAY, 0); say(pget(P_SEQREC) > 0.5f ? "SEQ RECORD: HOLD PADS" : "SEQ RECORD OFF"); break; }
    if (b == VB_ENTER || b == VB_DATA_PUSH) {
      if (page == PG_LOAD) browse_open();
      else if (page == PG_SEQ) pv_send(C_SEQ_ADD, pv_st.beat, 0);
      else tap_tempo();
      break;
    }
    if (b == VB_LEFT || b == VB_RIGHT) { int n = (page + (b == VB_RIGHT ? 1 : PG_COUNT - 1)) % PG_COUNT; page = n; break; }
    break; }
  case VIBE_EV_TOUCH: {
    if (e->id != VIBE_TOUCH_DOWN || help) break;
    int x = VIBE_TOUCH_X(e), y = VIBE_TOUCH_Y(e), t = touch_tab(x, y);
    if (t >= 0) { page = t; if (page == PG_LOAD) list_want = 1; break; }
    if (page == PG_LOAD && y >= 96 && y < 280) { int i = top + (y - 96) / 20; if (i < nlines) { if (i == sel) browse_open(); else sel = i; } break; }
    if (page == PG_SEQ && y >= 74 && y < 178 && x >= 16 && x < 464) { int i = ((y - 74) / 26) * 32 + (x - 16) / 14; if (i < 128) seq_cur = i; break; }
    if (y >= 74 && y < 176 && x >= 16 && x < 464) {   /* a tap on the waveform or the slice lights: that slice, next beat */
      int b = pv_st.beats > 0 ? pv_st.beats : 16, s = y >= 156 ? (x - 16) * 16 / 448 : (x - 16) * b / 448;
      pv_send(C_TAP, s, 0);
    }
    break; }
  default: break;
  }
}

void vibe_on_audio(const float *in, float *l, float *r, int frames) { (void)in; pv_engine_audio(l, r, frames); }

/* ---- drawing ------------------------------------------------------------------------------------------------ */
static void value_text(int p, char *b, int max)
{
  char t[24]; float v = pget(p); int k = (int)(v * 4095.0f + 0.5f);
  b[0] = 0;
  switch (p) {
  case P_SAMPLE: { int n = 0, want = (int)v, slot = -1; for (int i = 0; i < PV_SLOTS; i++) if (pv_slots[i].valid) { if (n == want) slot = i; n++; }
    if (n && slot < 0) { int w = want % n; n = 0; for (int i = 0; i < PV_SLOTS; i++) if (pv_slots[i].valid) { if (n == w) slot = i; n++; } }
    scpy(b, slot >= 0 ? pv_slots[slot].name : "–", max); return; }
  case P_TEMPO: scpy(b, vg_itoa((int)(v + 0.5f), t), max); return;
  case P_VOLUME: if (k < 2000) { scpy(b, "-", max); scat(b, vg_itoa((2000 - k) * 33 / 2000, t), max); } else if (k > 3000) { scpy(b, "FOLD ", max); scat(b, vg_itoa((k - 3000) * 30 / 1095, t), max); } else scpy(b, "0", max); return;
  case P_FILTER: { int f = k * 55 / 4095; if (f > 45) { scpy(b, "OFF", max); return; } float hz = 510.0f * vd_exp2(f * 0.08471f); if (hz >= 1000) { scpy(b, vg_ftoa(hz / 1000.0f, 1, t), max); scat(b, "k", max); } else scpy(b, vg_itoa((int)hz, t), max); return; }
  case P_STRETCH: { float s = 1.0f + v * v * v * 9.0f; if (s < 1.1f) { scpy(b, "OFF", max); return; } scpy(b, "x", max); scat(b, vg_ftoa(s, 1, t), max); return; }
  case P_GATE: if (k > 3700) { scpy(b, "OFF", max); return; } scpy(b, vg_itoa(k * 100 / 4095, t), max); scat(b, "%", max); return;
  case P_GATEPROB: case P_JUMP: case P_RETRIG: case P_TUNNEL: case P_REVERSE:
    if (k < 200) { scpy(b, "0", max); return; } scpy(b, vg_itoa(k * 100 / 4095, t), max); scat(b, "%", max); return;
  default: break;
  }
  const vibe_param *d = &PARAMS[p];
  if (d->choices) { int i = (int)(v - d->min + 0.5f); if (i < 0) i = 0; if (i >= d->steps) i = d->steps - 1; scpy(b, d->choices[i], max); return; }
  scpy(b, vg_itoa((int)(v * 100 + 0.5f), t), max); scat(b, "%", max);
}

static const char *SOFT[PG_COUNT][6] = {
  { "HALF", "LOCK", "RESET", "STUT", "REV", "SAVE" }, { "HALF", "LOCK", "RESET", "STUT", "REV", "SAVE" },
  { "HALF", "LOCK", "RESET", "STUT", "REV", "SAVE" }, { "UP", "LOAD", "SLOT-", "SLOT+", "+DIR", "SAVE" },
  { "HALF", "LOCK", "RESET", "STUT", "REV", "SAVE" }, { "REC", "PLAY", "CLEAR", "ADD", "DEL", "SAVE" } };
static int soft_on(int k)
{
  if (page == PG_SEQ) return k == 0 ? pget(P_SEQREC) > 0.5f : k == 1 ? pget(P_SEQPLAY) > 0.5f : 0;
  if (page == PG_LOAD) return 0;
  return k == 0 ? pget(P_HALF) > 0.5f : k == 1 ? pget(P_LOCK) > 0.5f : k == 3 ? pv_stutter : k == 4 ? pget(P_DIR) > 0.5f : 0;
}

static const char *const HELP_PLAY[] = {
  "PADS 1-16 / KEYS", "hold: play that slice (and record it)", "TWO PADS", "retrigger – the 2nd pad sets the speed",
  "PADS 1+4+5+8", "stop / play", "PADS 2+3+6+7", "clock lock", "PADS 1+2+7+8", "reset the fx",
  "ENC 1-4", "the four values shown", "A / B", "sample / break", "DATA", "tempo (push: tap tempo)",
  "K1-K6", "BREAK TONE CHAOS LOAD LOFI SEQ", "F1-F6", "half · lock · reset · stutter · reverse · save",
  "SHIFT + F6", "load what was saved", "PLAY / STOP / REC", "restart / stop / record the sequence", "CLK IN / PEDAL", "an eighth a pulse / stutter" };
static const char *const HELP_LOAD[] = {
  "DATA / ENC 1", "choose a WAV or folder", "ENTER / F2", "open it / load it into the slot", "F1 / RETURN", "a folder up",
  "F3 / F4", "the slot to load into (5-16)", "F5", "add a folder (browser)", "DROP A WAV", "onto the window: loaded",
  "NAME", "name_bpm150_beats8.wav: tempo + length", "HOME", "this overview" };
static const char *const HELP_SEQ[] = {
  "REC + HOLD PADS", "each beat records the held slice", "A", "choose a step", "B / ENC 4", "its slice", "ENC 3", "the length",
  "DATA PUSH / F4", "add the playing slice", "F5", "delete the last step", "F3", "clear", "F2 / ENC 2", "play the sequence" };

static void draw_wave(int x0, int y0, int w, int h)
{
  int slot = pv_st.slot; pv_slot *s = &pv_slots[slot];
  vg_rect(x0, y0, w, h, PANEL);
  if (!s->valid) { vg_text("LOADING …", x0 + w / 2, y0 + h / 2 - 8, VG_MED, DIM, VG_CENTER); return; }
  int beats = pv_st.beats > 0 ? pv_st.beats : 16, mid = y0 + h / 2;
  int sb = pv_st.beat % beats;
  vg_rect_a(x0 + sb * w / beats, y0, w / beats + 1, h, PAGE_COL[page], 0.22f);
  for (int c = 0; c < w && c < PV_OVERVIEW; c++) {
    int hi = s->ov_hi[c] * (h / 2 - 2) / 128, lo = s->ov_lo[c] * (h / 2 - 2) / 128;
    int in = (c * beats / w) == sb;
    vg_rect(x0 + c, mid - hi, 1, hi + lo + 1, in ? TEXT : 0x8A8A96);
  }
  for (int i = 1; i < beats; i++) vg_rect(x0 + i * w / beats, y0, 1, h, LINE);
  int len = pv_st.len > 0 ? pv_st.len : 1, px = (int)((int64_t)pv_st.frame * w / len);
  vg_rect(x0 + px, y0, 2, h, PAGE_COL[page]);
}

static void chip(int *x, const char *t, uint32_t c, int on)
{
  int w = vg_text_width(t, VG_SMALL) + 12;
  vg_round(*x, 180, w, 17, 4, on ? c : PANEL);
  vg_text(t, *x + w / 2, 181, VG_SMALL, on ? 0x000000 : 0x4A4A55, VG_CENTER);
  *x += w + 5;
}

static void draw_load(void)
{
  char t[64], b[96];
  scpy(b, "LOAD INTO SLOT ", sizeof b); scat(b, vg_itoa(load_slot + 1, t), sizeof b); scat(b, ": ", sizeof b);
  scat(b, pv_slots[load_slot].valid ? pv_slots[load_slot].name : "(empty)", sizeof b);
  vg_text(b, 16, 74, VG_MED, YELLOW, VG_LEFT);
  vg_text(cur[0] ? cur : "SOURCES", 464, 76, VG_SMALL, DIM, VG_RIGHT);
  if (!nlines) {
    vg_text(cur[0] ? "no WAV files here" : "no media: add a folder (F5), or drop a WAV onto the window", 240, 150, VG_SMALL, DIM, VG_CENTER);
    vg_text("the four built-in breaks always play", 240, 172, VG_SMALL, DIM, VG_CENTER);
  }
  if (sel < top) top = sel; if (sel >= top + 9) top = sel - 8;
  for (int i = top; i < nlines && i < top + 9; i++) {
    int y = 96 + (i - top) * 20; const char *l = lines[i];
    if (i == sel) vg_round(12, y - 1, 456, 19, 4, 0x2B2A1A);
    const char *nm = l[0] == 's' ? field(l, 2) : field(l, 2);
    if (l[0] == 'f') { vg_rect(21, y + 5, 3, 8, YELLOW); vg_rect(24, y + 4, 5, 2, YELLOW); } else vg_text("▸", 20, y, VG_SMALL, TEAL, VG_LEFT);
    vg_text(nm, 36, y, VG_SMALL, TEXT, VG_LEFT);
    if (l[0] == 'f') { int kb = 0; const char *z = field(l, 1); while (*z >= '0' && *z <= '9') { kb = kb * 10 + (*z - '0'); z++; } kb /= 1024; scpy(t, vg_itoa(kb, b), 32); scat(t, " KB", 32); vg_text(t, 462, y, VG_SMALL, DIM, VG_RIGHT); }
  }
  if (job.state != J_IDLE) { scpy(b, "loading ", sizeof b); scat(b, vg_itoa((int)(job.off / 1024), t), sizeof b); scat(b, " KB", sizeof b); vg_text(b, 16, 278 - 16, VG_SMALL, YELLOW, VG_LEFT); }
}

static void draw_seq(void)
{
  int len = pv_st.seq_len, b = pv_st.beats > 0 ? pv_st.beats : 16;
  for (int i = 0; i < 128; i++) {
    int x = 16 + (i % 32) * 14, y = 74 + (i / 32) * 26;
    uint32_t c = PANEL;
    if (i < len) c = vg_mix(0x1E3B26, 0x4FD06B, (float)(pv_st.seq[i] % b) / (float)(b > 1 ? b - 1 : 1));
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

void vibe_on_draw(uint16_t *fb)
{
  (void)fb;
  job_step(); list_step();
  if (toast_t > 0) toast_t--;

  /* lights: the pads show the slice playing (the Pico's LED row), the held pads, the group */
  int beats = pv_st.beats > 0 ? pv_st.beats : 16, cur_s = pv_st.beat % 16;
  for (int i = 0; i < 16; i++) {
    uint32_t c = 0x301008; float lv = i < beats ? 0.25f : 0.05f;
    if (pv_held & (1u << i)) { c = YELLOW; lv = 1; }
    else if (i == cur_s && !pv_st.muted) { c = pv_st.retrig ? PINK : ACCENT; lv = 1; }
    vibe_led_pad(i, c, lv);
  }
  for (int k = 0; k < 6; k++) { vibe_label(VB_F1 + k, SOFT[page][k]); vibe_led_button(VB_F1 + k, PAGE_COL[page], soft_on(k) ? 1.0f : 0.1f);
    vibe_label(VB_K1 + k, PAGE_NAME[k]); vibe_led_button(VB_K1 + k, PAGE_COL[k], k == page ? 1.0f : 0.15f); }
  vibe_led_button(VB_PLAY, 0x4FD06B, pv_st.muted ? 0.1f : ((pv_st.beat_total & 1) ? 1.0f : 0.5f));
  vibe_led_button(VB_REC, PINK, pget(P_SEQREC) > 0.5f ? 1.0f : 0.1f);

  if (help) {
    if (page == PG_LOAD) vg_controls("PIKOVIBE · LOAD", HELP_LOAD, sizeof HELP_LOAD / sizeof HELP_LOAD[0] / 2);
    else if (page == PG_SEQ) vg_controls("PIKOVIBE · SEQ", HELP_SEQ, sizeof HELP_SEQ / sizeof HELP_SEQ[0] / 2);
    else vg_controls("PIKOVIBE", HELP_PLAY, sizeof HELP_PLAY / sizeof HELP_PLAY[0] / 2);
    return;
  }

  char t[32], b[64];
  vg_clear(BG);
  /* header */
  vg_text("PIKO", 12, 7, VG_BIG, ACCENT, VG_LEFT);
  vg_text("VIBE", 12 + vg_text_width("PIKO", VG_BIG), 7, VG_BIG, TEXT, VG_LEFT);
  pv_slot *s = &pv_slots[pv_st.slot];
  vg_text(toast_t > 0 ? toast : (s->valid ? s->name : ""), 240, 11, VG_MED, toast_t > 0 ? YELLOW : TEXT, VG_CENTER);
  scpy(b, vg_itoa((int)(pv_st.bpm + 0.5f), t), sizeof b);
  vg_text(b, 432, 7, VG_BIG, pv_st.muted ? DIM : TEXT, VG_RIGHT);
  vg_text(pv_st.clock_src == CLK_DAW ? "DAW" : pv_st.clock_src == CLK_EXT ? "CLK" : "BPM", 468, 13, VG_SMALL, pv_st.clock_src ? TEAL : DIM, VG_RIGHT);
  if (pv_st.muted) vg_text("STOPPED", 330, 13, VG_SMALL, PINK, VG_RIGHT);
  /* tabs */
  for (int i = 0; i < PG_COUNT; i++) {
    int w = 460 / PG_COUNT, x = 10 + i * w;
    vg_round(x, 41, w - 4, 26, 5, i == page ? PAGE_COL[i] : PANEL);
    vg_text(PAGE_NAME[i], x + (w - 4) / 2, 46, VG_MED, i == page ? 0x000000 : DIM, VG_CENTER);
  }
  /* content */
  if (page == PG_LOAD) draw_load();
  else if (page == PG_SEQ) draw_seq();
  else {
    draw_wave(16, 74, 448, 78);
    for (int i = 0; i < 16; i++) {                       /* the LED row */
      int x = 16 + i * 28, on = i == cur_s && !pv_st.muted, h = (pv_held >> i) & 1;
      uint32_t c = h ? YELLOW : on ? (pv_st.retrig ? PINK : PAGE_COL[page]) : (i < beats ? 0x26262E : 0x141418);
      vg_round(x, 157, 24, 17, 3, c);
      if (i < beats) vg_text(vg_itoa(i + 1, t), x + 12, 158, VG_SMALL, h || on ? 0x000000 : DIM, VG_CENTER);
    }
    int x = 16;
    chip(&x, "RETRIG", PINK, pv_st.retrig); chip(&x, "STRETCH", TEAL, pv_st.stretch); chip(&x, "REV", YELLOW, !pv_st.dir);
    chip(&x, "GATE", ACCENT, pv_st.gate > 0); chip(&x, "HALF", TEXT, pget(P_HALF) > 0.5f); chip(&x, "LOCK", YELLOW, pget(P_LOCK) > 0.5f);
    chip(&x, pget(P_SEQREC) > 0.5f ? "SEQ REC" : "SEQ", 0x4FD06B, pget(P_SEQPLAY) > 0.5f || pget(P_SEQREC) > 0.5f);
    chip(&x, "TUNNEL", 0x8C7CFF, pget(P_TUNNEL) > 0.05f);
    /* the output meter */
    vg_rect(452, 180, 12, 17, PANEL); int m = (int)(pv_st.peak * 17); if (m > 17) m = 17; vg_rect(452, 197 - m, 12, m, m > 15 ? PINK : 0x4FD06B);
  }
  /* the four values */
  vf_begin();
  if (page != PG_LOAD) {
    for (int c = 0; c < 4; c++) {
      int p = PAGE_P[page][c], x = 10 + c * 115;
      const char *nm; float v01;
      if (p >= 0) { nm = PARAMS[p].name; value_text(p, b, sizeof b); v01 = (pget(p) - PARAMS[p].min) / (PARAMS[p].max - PARAMS[p].min); }
      else if (p == -2) { nm = "Length"; scpy(b, vg_itoa(pv_st.seq_len, t), sizeof b); v01 = pv_st.seq_len / 128.0f; }
      else { nm = "Step slice"; int bb = pv_st.beats > 0 ? pv_st.beats : 16; scpy(b, seq_cur < pv_st.seq_len ? vg_itoa(pv_st.seq[seq_cur] % bb + 1, t) : "–", sizeof b); v01 = seq_cur < pv_st.seq_len ? (float)(pv_st.seq[seq_cur] % bb) / (float)bb : 0; }
      vg_round(x + 2, 202, 109, 76, 6, PANEL);
      vg_text(nm, x + 10, 207, VG_SMALL, DIM, VG_LEFT);
      vg_text(b, x + 10, 226, vg_text_width(b, VG_BIG) > 96 ? VG_MED : VG_BIG, TEXT, VG_LEFT);
      vg_rect(x + 10, 262, 93, 5, LINE); vg_rect(x + 10, 262, (int)(93 * vd_clamp(v01, 0, 1)), 5, PAGE_COL[page]);
      vibe_led_ring(VE_1 + c, vd_clamp(v01, 0, 1), 0);
      vibe_link_encoder(VE_1 + c, nm, b);
      vf_encoder(VE_1 + c, x + 2, 202, 109, 76);
    }
  } else {
    vibe_link_encoder(VE_1, "FILE", nlines ? field(lines[sel < nlines ? sel : 0], 2) : "-");
  }
  vibe_link_page(PAGE_NAME[page]);
  { char sb[48]; value_text(P_SAMPLE, sb, sizeof sb); vibe_link_encoder(VE_A, "SAMPLE", sb); value_text(P_BREAK, sb, sizeof sb); vibe_link_encoder(VE_B, "BREAK", sb);
    vibe_link_encoder(VE_DATA, "TEMPO", vg_itoa((int)pget(P_TEMPO), sb)); }
  vibe_led_ring(VE_A, pget(P_SAMPLE) / 15.0f, 0); vibe_led_ring(VE_B, pget(P_BREAK), 0); vibe_led_ring(VE_DATA, (pget(P_TEMPO) - 50) / 255.0f, 0);
  /* soft keys */
  for (int k = 0; k < 6; k++) {
    int x = k * 80;
    vg_round(x + 3, 285, 74, 31, 5, soft_on(k) ? PAGE_COL[page] : PANEL);
    vg_text(SOFT[page][k], x + 40, 293, VG_BOLD, soft_on(k) ? 0x000000 : TEXT, VG_CENTER);
    vf_key(VB_F1 + k, x + 3, 285, 74, 31);
  }
  vf_end(YELLOW);
}
