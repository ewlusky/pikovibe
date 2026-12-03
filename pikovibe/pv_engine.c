/* PIKOVIBE – the engine (audio flow). A port of the Pikocore's sample mangler to the VIBE FM SDK.
 * SPDX-License-Identifier: MIT – Copyright (c) 2026 Evan (ewlusky).
 * The behaviour – slices on eighth notes, two play heads with a cross-fade, retriggers chosen by a second button,
 * jump / tunnel / reverse / gate probabilities, the wave folder, the 46-step resonant filter, the grain time-stretch and
 * the 128-step sequencer – follows pikocore/src/main.cpp (MIT, Copyright (c) 2023 Zack Scholl). See LICENSE.
 * This port's own: slices that start on the hits found in the sample (CUT = HITS, pv_cut.c), and the clock handed on,
 * frame by frame, to the punch-in effects (pv_fx.c) and the tape (pv_tape.c), which the engine's output runs through.
 *
 * Like the original, the engine runs at its own tick rate: one tick = one 33 kHz frame of the sample, sped up or slowed
 * down by tempo / sample tempo. The filter, the gate and the retriggers count ticks, so everything scales with the tempo
 * the way it does on the Pico. The host's rate only decides how ticks are turned into output samples. */
#include "pv_shared.h"
#include "vibe_dsp.h"
#include "ease_tables.h"

#define NB         16                 /* slice buttons (the Pikocore has 8; the VIBE has 16 pads) */
#define LPF_MAX    45
#define HEAD_SHIFT 10
#define XFADE      (1 << HEAD_SHIFT)
#define XHIT       48                 /* CUT = HITS: a slice that is played comes in within 1.5 ms – the air auto-cut leaves before a hit */
#define NO_END     1e30f
#define NUM_RETRIGS 19
#define GRAIN_LEN  2048.0f
#define GRAIN_HOP  1024.0f

static float SR;
static float lpf_b0[LPF_MAX + 1], lpf_b1[LPF_MAX + 1], lpf_a1[LPF_MAX + 1], lpf_a2[LPF_MAX + 1];

/* ---- the command ring (one writer: control, one reader: audio) ---------------------------------------------- */
#define QN 256
static pv_cmd q[QN];
static volatile uint32_t qw, qr;
void pv_send(int cmd, int a, int b)
{
  uint32_t w = qw;
  if (w - qr >= QN) return;
  q[w % QN].cmd = (uint8_t)cmd; q[w % QN].a = (uint8_t)a; q[w % QN].b = (uint8_t)b;
  VIBE_RELEASE();
  qw = w + 1;
}
volatile uint32_t pv_held, pv_fx_bits;
volatile int32_t pv_stutter, pv_dist_src, pv_fx_src = -1, pv_tape_mute, pv_rt_latency, pv_in_latency;
volatile float pv_clk_bpm;
pv_state_t pv_st;
int32_t pv_cuts[PV_SLOTS + 1][PV_CUTS];

/* ---- the engine's own state (audio only) -------------------------------------------------------------------- */
static uint32_t rng = 0x1234567u;
static int randint(int lo, int hi) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return lo + (int)(rng % (uint32_t)(hi - lo + 1)); }

static int sample_slot, sample_set = -1, sample_beats = 16, frames_per_slice = 4000, slot_len = 1;
static float source_bpm = 165;
static int  valid_list[PV_SLOTS], valid_n;
static float phase_sample[2];         /* source frames */
static int  phase_head, phase_xfade, xfade_len = XFADE;
static float hit_end[2] = { NO_END, NO_END }, hit_g[2] = { 1.0f, 1.0f };   /* HITS: where a played slice stops (the next hit), and its gain */
static int  direction[2] = { 1, 1 }, base_direction = 1;
static int  select_beat, select_beat_freeze;
static uint32_t beat_num_total;
static int  beat_onset, btn_reset, do_mute = 0, do_lock_clock, flag_half_time;
static int  button_on = NB, button_on2 = NB, tap_slice = -1;
static int  fx_retrig, btn_retrig, retrig_sel = 4, retrig_count, retrig_max = 2, retrig_filter, retrig_filter_change;
static int  retrig_pitch_change, retrig_pitch_up, retrig_pitch_down, retrig_volume_reduce, retrig_volume_reduce_change;
static float phase_retrig;
static float noise_gate_val; static int noise_gate_fade, noise_gate_thresh, noise_gate_thresh_use, gate_step;
/* knobs, as the Pico sees them (once per block from the parameters) */
static int distortion, volume_reduce, filter_fc = LPF_MAX + 10, prob_jump, prob_retrig, prob_gate, prob_dir, prob_tunnel;
static int gate_knob = 4095, lofi = 1, slices_override, midi_out, seq_rec, seq_play;
static float stretch = 1.0f, level = 0.8f;
/* the sequencer */
static uint8_t seq_mem[128]; static int seq_len;
/* time-stretch */
static int ts_active, ts_init; static float ts_phase, ts_age[2], ts_start[2];
/* filter state (8-bit domain, centred) */
static float fx1, fx2, fy1, fy2;
/* ticks */
static float tick_acc, out_now, out_prev, out_smooth, crush_hold; static float audio_now = 128.0f;
/* clocks */
static double eighth_acc; static int daw_align, daw_prev, daw_eighth_prev = -1; static float bpm_now = 165;
static uint64_t clk_last, frame_now; static float clk_interval; static int clk_active, clk_paused;
static int gate_out_left, last_midi_note = -1;
/* this port: the hits, the break's own mute, a tempo a hand-made loop asks for, the clock for the effects and the tape */
static int cut_on, mute_break, align_once; static float brk_g = 1.0f, bpm_force, bpm_force_ref;
static float eng_buf[VIBE_MAX_BLOCK], fr_buf[VIBE_MAX_BLOCK]; static int32_t e8_buf[VIBE_MAX_BLOCK];

/* ---- helpers after the original ---------------------------------------------------------------------------- */
static int retrig_len(int index)
{
  static const uint16_t q8[NUM_RETRIGS] = { 1024, 939, 768, 683, 640, 512, 384, 341, 256, 192, 171, 128, 96, 85, 64, 48, 32, 24, 16 };
  if (index >= NUM_RETRIGS) index = NUM_RETRIGS - 1;
  int v = (frames_per_slice * q8[index] + 128) >> 8;
  return v > 0 ? v : 1;
}

static void refresh_valid(void)
{
  valid_n = 0;
  for (int i = 0; i < PV_SLOTS; i++) if (pv_slots[i].valid) valid_list[valid_n++] = i;
}

static void refresh_sample_timing(int slot)
{
  sample_slot = slot;
  slot_len = pv_slots[slot].len; if (slot_len < 2) slot_len = 2;
  sample_beats = pv_slots[slot].beats;
  if (slices_override) {
    /* the slices knob (this port): 4 / 8 / 16 / 32 slices, the sample's tempo follows */
    int n = slices_override; float f = (float)n / (float)(sample_beats > 0 ? sample_beats : 16);
    source_bpm = pv_slots[slot].bpm_x100 / 100.0f * f;
    sample_beats = n;
  } else source_bpm = pv_slots[slot].bpm_x100 / 100.0f;
  if (sample_beats < 1) sample_beats = 1;
  if (source_bpm < 10) source_bpm = 165;
  frames_per_slice = slot_len / sample_beats; if (frames_per_slice < 1) frames_per_slice = 1;
}

static void reset_retrig_fx(void)
{
  retrig_filter = 0; retrig_pitch_up = retrig_pitch_down = 0; retrig_pitch_change = 0;
  retrig_volume_reduce = 0; retrig_volume_reduce_change = 0; fx_retrig = 0; btn_retrig = 0;
}

static void restart_loop_from_beginning(void)
{
  reset_retrig_fx();
  beat_num_total = 0; select_beat = 0; select_beat_freeze = 0;
  phase_sample[0] = phase_sample[1] = 0; phase_head = 0; phase_xfade = 0; phase_retrig = 0;
  hit_end[0] = hit_end[1] = NO_END; hit_g[0] = hit_g[1] = 1.0f;
  ts_phase = 0; ts_init = 0; eighth_acc = 0; btn_reset = 1;
}

static void do_start_everything(void)
{
  button_on = button_on2 = NB; btn_reset = 1; reset_retrig_fx(); do_mute = 0;
}

static inline int held(int i) { return (int)((pv_held >> i) & 1u) || i == tap_slice; }

/* where slice e's hit is (CUT = HITS: the cut auto-cut found next to its grid line), or the line itself where it found none */
static int hit_of(int e)
{
  int nc = pv_slots[sample_slot].cuts;
  if (nc > 0 && nc <= PV_CUTS && (e * nc) % sample_beats == 0) { int p = pv_cuts[sample_slot][e * nc / sample_beats]; if (p >= 0 && p < slot_len) return p; }
  return (int)(((int64_t)e * frames_per_slice) % slot_len);
}

/* where a slice starts: on the grid, as the Pikocore cuts – or, for a slice that is PLAYED with CUT = HITS, on its hit */
static float slice_pos(int beat, int hit)
{
  int64_t eff = (int64_t)beat << flag_half_time;
  if (hit && sample_beats > 0) return (float)hit_of((int)(eff % sample_beats));
  return (float)((eff * frames_per_slice) % slot_len);
}

/* HITS: the head has just been put on a played slice's hit. It comes in fast, and it stops where the next slice's hit begins
 * if it gets there before its beat is over (it began late): the next hit is the next slice's, not this one's tail. */
static void hit_start(int beat, int both)
{
  int h = phase_head; float pos = phase_sample[h];
  if (both) { phase_sample[1 - h] = pos; phase_xfade = 0; hit_g[1 - h] = 1.0f; hit_end[1 - h] = NO_END; }
  else phase_xfade = xfade_len = XHIT;
  if (flag_half_time || sample_beats < 1) return;
  int e = beat % sample_beats, next = e + 1 < sample_beats ? hit_of(e + 1) : slot_len;
  if ((float)next - pos < (float)(frames_per_slice - 96) && (float)next - pos > 256.0f) hit_end[h] = (float)(next - 64);
}

static float pitch_factor(void)
{
  /* the Pico's retrigger pitch adds whole PWM periods to each source frame: ~3.67 periods per frame at 33 kHz */
  if (!retrig_pitch_change) return 1.0f;
  float speed = bpm_now / source_bpm, period = 3.67f / (speed > 0.05f ? speed : 0.05f), adj = period + (float)retrig_pitch_change;
  if (adj < 1.0f) adj = 1.0f;
  return period / adj;
}

static inline float raw_val(int frame)     /* 8-bit domain 0..255 (centre 128) like the Pico's raw samples */
{
  if (frame < 0) frame = 0; if (frame >= slot_len) frame = slot_len - 1;
  int16_t s = pv_pool[sample_slot][frame];
  if (lofi) return (float)((s >> 8) + 128);   /* 8 bit, as the Pikocore stores it */
  return (float)s * (1.0f / 256.0f) + 128.0f;
}
static inline float raw_interp(float pos)
{
  while (pos >= (float)slot_len) pos -= (float)slot_len;
  while (pos < 0) pos += (float)slot_len;
  int i = (int)pos; float f = pos - (float)i; int j = i + 1 < slot_len ? i + 1 : 0;
  return raw_val(i) + (raw_val(j) - raw_val(i)) * f;
}

/* ---- the time-stretch: two overlapping grains, triangular windows, read at the original pitch ------------------ */
static float render_stretched(float inc)
{
  if (!ts_init) { ts_start[0] = ts_phase; ts_age[0] = 0; ts_start[1] = ts_phase - GRAIN_HOP; ts_age[1] = GRAIN_HOP; ts_init = 1; }
  float mixed = 0;
  for (int g = 0; g < 2; g++) {
    float a = ts_age[g], w = a <= GRAIN_HOP ? a : GRAIN_LEN - a; if (w < 0) w = 0;
    mixed += (raw_interp(ts_start[g] + a) - 128.0f) * w;
    ts_age[g] += inc;
    if (ts_age[g] >= GRAIN_LEN) { ts_start[g] = ts_phase; ts_age[g] -= GRAIN_LEN; }
  }
  ts_phase += inc / stretch;
  if (ts_phase >= (float)slot_len) ts_phase -= (float)slot_len;
  float o = mixed / GRAIN_HOP + 128.0f;
  return o < 0 ? 0 : (o > 255 ? 255 : o);
}

/* ---- one step of the engine: what pwm_interrupt_handler does per carrier period ----------------------------- */
static void beat_logic(int transport_beat)
{
  if (!(transport_beat || btn_reset)) return;
  beat_num_total++;
  beat_onset = 1;
  noise_gate_val = 0;
  gate_out_left = (int)(SR * 0.01f);              /* GATE OUT: a 10 ms trigger per beat, as the Pikocore's trigger out */
  if (btn_reset) beat_num_total = 0;

  /* the first button */
  if (button_on < NB) {
    if (!held(button_on)) {
      button_on = NB; button_on2 = NB; select_beat_freeze = 0;
      retrig_volume_reduce = 0; retrig_volume_reduce_change = 0;
      if (btn_reset) retrig_count = retrig_max;
    }
  } else {
    for (int i = 0; i < NB; i++) if (held(i)) {
      if (button_on >= NB) select_beat_freeze = (select_beat / NB) * NB;
      button_on = i; break;
    }
  }
  /* the second button */
  if (button_on2 < NB && !held(button_on2)) button_on2 = NB;

  if (!ts_active) {
    if (!btn_retrig) {
      if (button_on < NB) {
        for (int i = 0; i < NB; i++) if (i != button_on && held(i)) { btn_retrig = 1; button_on2 = i; }
        if (btn_retrig) select_beat = (button_on + select_beat_freeze) % sample_beats;   /* (two pressed at once: the held slice repeats, not the one that happened to play) */
      } else if (pv_stutter || randint(0, 254) < prob_retrig) btn_retrig = 1;
    } else if (button_on == NB || button_on2 == NB) {
      if (!pv_stutter) retrig_count = retrig_max;
    }
  } else reset_retrig_fx();

  if (!fx_retrig && btn_retrig) {
    fx_retrig = 1;
    int r1 = randint(0, 100), r2 = randint(0, 100), r3 = randint(0, 100), r4 = randint(0, 100);
    retrig_count = 0;
    if (button_on2 >= NB) retrig_sel = randint(2, 16);
    else { int b = button_on2 % 8; retrig_sel = randint(b * 2, b * 2 + 2); }
    retrig_max = randint(3, 16);
    if (retrig_sel < 6) retrig_max /= 2; else if (retrig_sel > 11) retrig_max *= 2;
    if (r1 <= 15) retrig_pitch_up = 1; else if (r2 <= 15) retrig_pitch_down = 1;
    if (r3 < 30) { retrig_filter = retrig_max; retrig_filter_change = (LPF_MAX - 10) / retrig_max; }
    if (r4 < 20 && retrig_sel > 6) {
      retrig_volume_reduce = retrig_max > 5 ? 5 : retrig_max; retrig_volume_reduce_change = 1;
      if (randint(1, 100) < 30) { retrig_volume_reduce_change = 2; retrig_volume_reduce = 1; }   /* the "delay" */
    }
    phase_retrig = (float)((retrig_len(retrig_sel) << flag_half_time) - 1);
  }
  if (fx_retrig && !ts_active) beat_onset = 0;
}

static void new_slice(void)              /* a beat that is not eaten by a retrigger: choose the next slice */
{
  int do_switch = 1, slot_before = sample_slot;
  int played = 0, first = 0;               /* HITS: this slice is chosen (a pad, the sequencer, a jump), not just the next one */
  /* tunnel: another sample for this beat */
  int add = 0;
  if (prob_tunnel > 0 && valid_n > 1 && randint(0, 255) < prob_tunnel) add = randint(0, valid_n - 1);
  if (valid_n > 0) {
    int idx = (sample_set + add) % valid_n;
    if (valid_list[idx] != sample_slot || add) refresh_sample_timing(valid_list[idx]);
  }
  beat_onset = 0;
  if (do_lock_clock || align_once) select_beat = (int)(beat_num_total % (uint32_t)sample_beats);
  else select_beat++;
  align_once = 0;
  if (flag_half_time) { select_beat++; if (select_beat % 2) select_beat++; }
  if (select_beat >= sample_beats) { do_switch = 0; select_beat = 0; }
  if (prob_jump > 0 && randint(0, 255) < prob_jump) { select_beat = randint(0, sample_beats - 1); played = 1; }
  if (prob_gate > 0 && randint(0, 255) < prob_gate) noise_gate_thresh_use = frames_per_slice * randint(800, 1000) / 1000;
  else noise_gate_thresh_use = noise_gate_thresh;
  if (btn_reset) { btn_reset = 0; select_beat = 0; played = first = 1; }
  if (seq_play && seq_len > 0) { select_beat = seq_mem[beat_num_total % (uint32_t)seq_len] % sample_beats; played = 1; }
  if (button_on < NB) {
    select_beat = (button_on + select_beat_freeze) % sample_beats; played = 1;
    if (seq_rec && seq_len < 128) seq_mem[seq_len++] = (uint8_t)select_beat;   /* record what is held */
  }
  if (tap_slice >= 0 && button_on == NB) { select_beat = tap_slice % sample_beats; played = 1; }
  tap_slice = -1;
  if (sample_slot != slot_before) played = 1;
  if (midi_out) {                         /* each slice a note (the Pikocore's MIDI out: 8 notes, C major from C2) */
    static const uint8_t notes[8] = { 36, 38, 40, 41, 43, 45, 47, 48 };
    if (last_midi_note >= 0) vibe_midi_send(0x80, (uint8_t)last_midi_note, 0);
    last_midi_note = notes[select_beat % 8]; vibe_midi_send(0x90, (uint8_t)last_midi_note, 127);
  }
  /* HITS: a slice that is played starts on its hit. A break that simply plays on keeps to the grid – its own feel, as with GRID */
  int hit = cut_on && played && pv_slots[sample_slot].cuts > 0;
  if (hit) do_switch = 1;
  if (do_switch) { phase_head = 1 - phase_head; phase_xfade = xfade_len = XFADE; }
  if (prob_dir > 0) {
    int r = randint(0, 255);
    if (direction[phase_head] == base_direction) { if (r < prob_dir) direction[phase_head] = 1 - base_direction; }
    else if (r > prob_dir) direction[phase_head] = base_direction;
  } else direction[phase_head] = base_direction;
  if (!direction[phase_head]) hit = 0;    /* (backwards: from the line, as ever) */
  phase_sample[phase_head] = slice_pos(select_beat, hit);
  hit_g[phase_head] = 1.0f; hit_end[phase_head] = NO_END;
  if (hit) hit_start(select_beat << flag_half_time, first);
}

static void tick(int audio_tick, float inc)   /* one engine step: inc = source frames this tick (1, or less on a beat) */
{
  if (ts_active) {
    if (audio_tick) {
      noise_gate_val += 1;
      if (noise_gate_val < 10 && noise_gate_fade > 0) noise_gate_fade--;
      else if (noise_gate_val > noise_gate_thresh_use && ((int)noise_gate_val % 100) == 0 && noise_gate_fade < 8) noise_gate_fade++;
      audio_now = render_stretched(1.0f);
      phase_sample[0] = phase_sample[1] = ts_phase; phase_xfade = 0;
    }
    if (beat_onset) { beat_onset = 0; btn_reset = 0; }
  } else {
    if (beat_onset && !fx_retrig) new_slice();
    else if (audio_tick) {
      noise_gate_val += 1;
      if (noise_gate_val < 10 && noise_gate_fade > 0) noise_gate_fade--;
      else if (noise_gate_val > noise_gate_thresh_use && ++gate_step >= 100) { gate_step = 0; if (noise_gate_fade < 8) noise_gate_fade++; }
      for (int i = 0; i < 2; i++) {
        if (direction[i]) { phase_sample[i] += 1; if (phase_sample[i] >= (float)(slot_len - 1)) phase_sample[i] = 0; }
        else { if (phase_sample[i] < 1) phase_sample[i] = (float)(slot_len - 2); else phase_sample[i] -= 1; }
        if (phase_sample[i] >= hit_end[i]) { hit_g[i] *= 0.93f; if (hit_g[i] < 1e-4f) hit_g[i] = 0; }   /* HITS: the next slice's hit is not ours */
      }
    }
    if (fx_retrig && audio_tick) {
      phase_retrig += 1; noise_gate_fade = 0; noise_gate_val = 0;
      int rl = retrig_len(retrig_sel) << flag_half_time;
      if (phase_retrig >= (float)rl) {
        phase_retrig -= (float)rl;
        retrig_count++;
        if (retrig_filter > 0) retrig_filter--;
        if (retrig_volume_reduce_change == 1 && retrig_volume_reduce > 0) {
          if (retrig_sel > 11) { if (retrig_count % 2 == 0) retrig_volume_reduce--; } else retrig_volume_reduce--;
        } else if (retrig_volume_reduce_change == 2 && retrig_volume_reduce < 8 && retrig_count % 2 == 0) {
          if (retrig_sel > 11) { if (retrig_count % 4 == 0) retrig_volume_reduce++; } else retrig_volume_reduce++;
        }
        if (retrig_pitch_up) retrig_pitch_change++; else if (retrig_pitch_down) retrig_pitch_change--;
        if (retrig_count >= retrig_max && !(pv_stutter && button_on == NB)) reset_retrig_fx();
        else if (retrig_count >= retrig_max) retrig_count = 0;   /* F4 held: keep stuttering */
        phase_head = 1 - phase_head; phase_xfade = xfade_len = XFADE;
        { int hit = cut_on && direction[phase_head] && pv_slots[sample_slot].cuts > 0;    /* (HITS: every repeat is the hit) */
          phase_sample[phase_head] = slice_pos(select_beat, hit);
          hit_g[phase_head] = 1.0f; hit_end[phase_head] = NO_END;
          if (hit) phase_xfade = xfade_len = XHIT; }
      }
    }
  }
  (void)inc;
  /* the sample under the heads */
  float a;
  if (ts_active) a = audio_now;
  else if (phase_xfade == 0) {
    a = raw_val((int)phase_sample[phase_head]);
    if (hit_g[phase_head] != 1.0f) { a = 128.0f + (a - 128.0f) * hit_g[phase_head]; if (lofi) a = (float)(int)a; }
  } else {
    if (audio_tick) phase_xfade--;
    float u = raw_val((int)phase_sample[phase_head]), v = raw_val((int)phase_sample[1 - phase_head]);
    if (hit_g[phase_head] != 1.0f) u = 128.0f + (u - 128.0f) * hit_g[phase_head];
    if (hit_g[1 - phase_head] != 1.0f) v = 128.0f + (v - 128.0f) * hit_g[1 - phase_head];
    float t = (float)phase_xfade / (float)xfade_len;
    a = u * (1.0f - t) + v * t;
    if (lofi) a = (float)(int)a;
  }
  /* <volume>: the wave folder, the dead zone, the shifts – in the Pico's 8-bit domain */
  if (volume_reduce >= 30) a = 128;
  if (a != 128.0f) {
    if (distortion > 0) {
      float d = (float)distortion, div = (float)((distortion >> 4) + 1);
      if (a > 128) { a = a < 255 - d ? a + d : 255 - d; a = 128 + (a - 128) / div; }
      else { a = a > d ? a - d : d - a; a = 128 - (128 - a) / div; }
      if (lofi) a = (float)(int)a;
    }
    if (volume_reduce > 0) {
      if (a > 128) { a -= (float)volume_reduce; if (a < 128) a = 128; }
      else { a += (float)volume_reduce; if (a > 128) a = 128; }
    }
    int sh = retrig_volume_reduce + noise_gate_fade;
    if (sh > 0) { float m = 1.0f / (float)(1 << (sh > 15 ? 15 : sh)); a = 128 + (a - 128) * m; if (lofi) a = (float)(int)a; }
  }
  /* <filter>: one of 46 resonant low-passes, designed for the Pico's tick rate – it moves with the tempo, as there */
  int f = filter_fc - retrig_filter * retrig_filter_change;
  if (f <= LPF_MAX) {
    if (f < 0) f = 0;
    float x = a - 128.0f;
    if (audio_tick) {
      float y = lpf_b0[f] * x + lpf_b1[f] * fx1 + lpf_b0[f] * fx2 - lpf_a1[f] * fy1 - lpf_a2[f] * fy2;
      if (y > 1e6f || y < -1e6f || y != y) y = 0;
      fx2 = fx1; fx1 = x; fy2 = fy1; fy1 = y;
    }
    float y = fy1;
    if (lofi) { int iy = (int)y + 128; a = (float)(iy & 255); }     /* the Pico's uint8 cast wraps: its resonant crunch */
    else a = vd_clamp(y + 128.0f, 0.0f, 255.0f);
  }
  out_now = (a - 128.0f) * (1.0f / 128.0f);
}

/* ---- init ------------------------------------------------------------------------------------------------- */
void pv_engine_init(float host_rate)
{
  SR = host_rate;
  /* the 46 filters of pikocore/doth/filter.h, rebuilt from their corner frequencies at 24 kHz (Q 1.77) */
  for (int k = 0; k <= LPF_MAX; k++) {
    float fc = 510.0f * vd_exp2((float)k * 0.08471f);       /* 510 Hz … 6.87 kHz, 1/12-octave-ish steps */
    float w = VD_TAU * fc / 24000.0f, cw = vd_sin(w / VD_TAU + 0.25f), sw = vd_sin(w / VD_TAU), al = sw / (2.0f * 1.77f);
    float a0 = 1 + al;
    lpf_b0[k] = (1 - cw) * 0.5f / a0; lpf_b1[k] = (1 - cw) / a0; lpf_a1[k] = -2 * cw / a0; lpf_a2[k] = (1 - al) / a0;
  }
  noise_gate_thresh = noise_gate_thresh_use = 1 << 30;
  pv_fx_init(host_rate); pv_tape_init(host_rate);
  restart_loop_from_beginning();
}

/* ---- the knobs, read once per block ----------------------------------------------------------------------- */
static int knob(int p) { float v = vibe_param_get(p); if (v < 0) v = 0; if (v > 1) v = 1; return (int)(v * 4095.0f + 0.5f); }
static int prob_of(int k) { return k < 200 ? 0 : k * 254 / 4095; }
static void read_knobs(void)
{
  int kv = knob(P_VOLUME), kb = knob(P_BREAK);
  int dist_vol = 0; volume_reduce = 0;
  if (kv < 2000) volume_reduce = (2000 - kv) * 33 / 2000;
  else if (kv > 3000) dist_vol = (kv - 3000) * 30 / 1095;
  int dist_brk = kb < 50 ? 0 : EASE_ease_distortion[kb >> 3] * 30 / 255;
  distortion = pv_dist_src ? dist_brk : dist_vol;
  int kf = knob(P_FILTER); filter_fc = kf * (LPF_MAX + 10) / 4095;
  int ks = knob(P_STRETCH); float e = (float)ks / 4095.0f; stretch = 1.0f + e * e * e * 9.0f;
  gate_knob = knob(P_GATE);
  prob_gate = prob_of(knob(P_GATEPROB)); prob_jump = prob_of(knob(P_JUMP)); prob_retrig = prob_of(knob(P_RETRIG));
  prob_tunnel = prob_of(knob(P_TUNNEL)); prob_dir = prob_of(knob(P_REVERSE));
  lofi = (int)vibe_param_get(P_LOFI);
  static const int SL[5] = { 0, 4, 8, 16, 32 };
  int so = SL[(int)vibe_param_get(P_SLICES) % 5];
  if (so != slices_override) { slices_override = so; refresh_sample_timing(sample_slot); }
  level = vibe_param_get(P_LEVEL);
  midi_out = vibe_param_get(P_MIDIOUT) > 0.5f;
  seq_rec = vibe_param_get(P_SEQREC) > 0.5f; seq_play = vibe_param_get(P_SEQPLAY) > 0.5f;
  flag_half_time = vibe_param_get(P_HALF) > 0.5f;
  do_lock_clock = vibe_param_get(P_LOCK) > 0.5f;
  base_direction = vibe_param_get(P_DIR) > 0.5f ? 0 : 1;
  cut_on = vibe_param_get(P_CUT) > 0.5f; mute_break = vibe_param_get(P_MUTE_BREAK) > 0.5f;
  if (valid_n > 0) sample_set = (int)vibe_param_get(P_SAMPLE) % valid_n; else sample_set = 0;
  noise_gate_thresh = gate_knob > 3700 ? frames_per_slice * 4 : frames_per_slice * (gate_knob * 1000 / 4095) / 1000;
  if (noise_gate_thresh < 1) noise_gate_thresh = 1;
}

static void commands(void)
{
  uint32_t w = qw;
  VIBE_ACQUIRE();
  for (uint32_t k = qr; k != w; k++) {
    pv_cmd c = q[k % QN];
    switch (c.cmd) {
    case C_RESTART: do_start_everything(); restart_loop_from_beginning(); break;
    case C_START: do_start_everything(); restart_loop_from_beginning(); break;
    case C_STOP: do_mute = 1; break;
    case C_TOGGLE: if (do_mute) { do_start_everything(); restart_loop_from_beginning(); } else do_mute = 1; break;
    case C_SEQ_CLEAR: seq_len = 0; break;
    case C_SEQ_SET: if (c.a < 128) { seq_mem[c.a] = c.b; if (c.a >= seq_len) seq_len = c.a + 1; } break;
    case C_SEQ_LEN: seq_len = c.a > 128 ? 128 : c.a; break;
    case C_SEQ_ADD: if (seq_len < 128) seq_mem[seq_len++] = c.a; break;
    case C_SEQ_DEL: if (seq_len > 0) seq_len--; break;
    case C_CLOCK: {                     /* CLK IN: one pulse = one eighth (2 PPQN, as the Pikocore's sync in) */
      if (clk_last && frame_now > clk_last) { float iv = (float)(frame_now - clk_last); clk_interval = clk_interval > 0 ? clk_interval * 0.5f + iv * 0.5f : iv; }
      clk_last = frame_now; clk_active = 1;
      if (clk_paused) { clk_paused = 0; }
      eighth_acc = -1.0;                /* the pulse is the beat: fire it now */
      break; }
    case C_TAP: tap_slice = c.a; break;
    case C_ALIGN: align_once = 1; break;
    case C_TAPE_REC: case C_TAPE_ERASE: case C_TAPE_UNDO: case C_TAPE_REBAR: case C_TAPE_GRAB:
      pv_tape_cmd(c.cmd, c.a, bpm_now, vibe_param_get(P_TEMPO),
                  (!do_mute && !clk_paused ? RUN_PLAY : 0) | (!daw_prev && !clk_active ? RUN_INTERNAL : 0) | (!do_mute && !mute_break ? RUN_BREAK : 0));
      break;
    }
  }
  VIBE_RELEASE();
  qr = w;
}

void pv_engine_audio(const float *in, float *l, float *r, int frames)
{
  if (frames > VIBE_MAX_BLOCK) frames = VIBE_MAX_BLOCK;
  commands();
  { float want;                                         /* a loop made by hand is the clock now: from its top, at its tempo */
    if (pv_tape_take_restart(&want)) {
      do_start_everything(); restart_loop_from_beginning();
      bpm_force = want; bpm_force_ref = vibe_param_get(P_TEMPO);
      pv_st.req_bpm = want; VIBE_RELEASE(); pv_st.req_gen = pv_st.req_gen + 1;   /* (the control turns TEMPO there; until then: held here) */
    } }
  refresh_valid();
  VIBE_ACQUIRE();                                      /* the slots' flags first, then their data */
  if (!pv_slots[sample_slot].valid || pv_slots[sample_slot].len != slot_len) {   /* the control took it away: another */
    if (valid_n) refresh_sample_timing(valid_list[0]);
  }
  read_knobs();
  if (sample_set < 0) sample_set = 0;

  const vibe_transport_info *tp = vibe_transport();
  int daw = tp->has && tp->playing && tp->bpm > 0;
  if (daw && !daw_prev) { do_start_everything(); restart_loop_from_beginning(); btn_reset = 0; daw_align = 1; daw_eighth_prev = -1; clk_active = 0; }
  if (!daw && daw_prev) do_mute = 1;                   /* the DAW stopped: so do we (as on MIDI STOP) */
  daw_prev = daw;
  float bpm_param = vibe_param_get(P_TEMPO);
  if (bpm_force > 0) { if (bpm_param != bpm_force_ref) bpm_force = 0; else bpm_param = bpm_force; }
  if (clk_active && clk_interval > 0) {
    float since = (float)(frame_now - clk_last);
    if (since > 2.5f * clk_interval) clk_paused = 1;   /* two pulses missing: hold and mute, as the Pikocore does */
    if (since > 3.0f * SR) { clk_active = 0; clk_paused = 0; clk_interval = 0; }   /* (this port: back to its own clock) */
  }
  if (last_midi_note >= 0 && (do_mute || clk_paused || !midi_out || !valid_n)) { vibe_midi_send(0x80, (uint8_t)last_midi_note, 0); last_midi_note = -1; }   /* MIDI OUT: it stopped – no note is left on */
  bpm_now = daw ? tp->bpm : (clk_active && clk_interval > 0 ? 60.0f * SR / (2.0f * clk_interval) : bpm_param);
  if (bpm_now < 20) bpm_now = 20; if (bpm_now > 400) bpm_now = 400;
  double per_frame = daw ? tp->bpm / 60.0 / SR : 0;

  /* stretch on/off (update_timestretch_state) */
  if (stretch < 1.1f) { if (ts_active) { phase_sample[0] = phase_sample[1] = ts_phase; phase_xfade = 0; ts_init = 0; } ts_active = 0; }
  else if (!ts_active) { ts_phase = phase_sample[phase_head]; ts_init = 0; reset_retrig_fx(); ts_active = 1; }

  float peak = 0, bgk = 1.0f - vd_coef(0.004f, SR);
  float smooth_c = 1.0f - vd_coef(1.0f / (VD_TAU * 9000.0f), SR);   /* (PIKO: the PWM's RC filter after the pin – a guess) */
  for (int n = 0; n < frames; n++) {
    int transport_beat = 0; float frac = 0;
    if (daw) {
      double q8 = (tp->beat + n * per_frame) * 2.0 + 1e-9;
      int e8 = (int)q8; frac = (float)(q8 - (double)e8); if (frac < 0) frac = 0;
      if (e8 != daw_eighth_prev) {
        transport_beat = 1; daw_eighth_prev = e8;
        if (daw_align) {                               /* joined mid-song: the slice the song is at (resume_transport_phase) */
          int b = sample_beats > 0 ? sample_beats : 1, m = (e8 - 1) % b; if (m < 0) m += b;
          select_beat = m; daw_align = 0;
        }
        beat_num_total = (uint32_t)(e8 - 1);            /* the song's eighth (beat_logic adds the one): CLOCK LOCK and the tape follow the song */
      }
    } else if (!clk_active) {
      eighth_acc += bpm_now / 30.0 / SR;
      if (eighth_acc >= 1.0) { eighth_acc -= 1.0; transport_beat = 1; }
      frac = (float)eighth_acc;
    } else {
      if (eighth_acc < 0) { eighth_acc = 0; transport_beat = 1; }
      frac = clk_interval > 0 ? (float)(frame_now - clk_last) / clk_interval : 0; if (frac > 0.999f) frac = 0.999f;
    }

    float o = 0;
    if (valid_n && !clk_paused) {
      if (transport_beat || btn_reset) beat_logic(transport_beat);
      if (do_mute) beat_onset = 0;
      float speed = bpm_now / source_bpm * pitch_factor();
      if (beat_onset) tick(0, 0);
      tick_acc += (float)PV_RATE * speed / SR;
      int nt = 0;
      while (tick_acc >= 1.0f && nt < 16) { tick_acc -= 1.0f; out_prev = out_now; tick(1, 1); nt++; }
      if (tick_acc > 4) tick_acc = 0;
      if (lofi) { o = out_now; }                         /* PIKO / CRUSH: the tick's value held, as the PWM does */
      else o = out_prev + (out_now - out_prev) * tick_acc;   /* CLEAN: in between ticks, linear */
      if (do_mute) o = 0;
    }
    if (lofi == 2) {                                     /* CRUSH: 5 bits and a harsher hold (this port's extra) */
      if ((n & 1) == 0) crush_hold = (float)((int)(o * 16.0f)) / 16.0f;
      o = crush_hold;
    }
    out_smooth += (o - out_smooth) * (lofi == 1 ? smooth_c : 1.0f);
    float y = out_smooth * level;
    if (y > 1) y = 1; if (y < -1) y = -1;
    brk_g += ((mute_break ? 0.0f : 1.0f) - brk_g) * bgk;
    eng_buf[n] = y * brk_g; e8_buf[n] = (int32_t)beat_num_total; fr_buf[n] = frac;
    if (gate_out_left > 0) { if (--gate_out_left == 0) vibe_gate_out(0); }
    frame_now++;
  }
  if (gate_out_left > 0) vibe_gate_out(1);
  /* the break, the input and the tape through the punch-in effects, onto the tape and out (pv_tape.c) */
  pv_mix(in, eng_buf, e8_buf, fr_buf, (!do_mute && !clk_paused && valid_n ? RUN_PLAY : 0) | (!daw && !clk_active ? RUN_INTERNAL : 0) | (!do_mute && !mute_break ? RUN_BREAK : 0),
         bpm_now, l, r, frames);
  for (int n = 0; n < frames; n++) { float ay = l[n] < 0 ? -l[n] : l[n]; if (ay > peak) peak = ay; }

  /* for the display */
  pv_st.slot = sample_slot; pv_st.beat = select_beat; pv_st.beats = sample_beats;
  pv_st.frame = (int)phase_sample[phase_head]; pv_st.len = slot_len; pv_st.retrig = fx_retrig;
  pv_st.retrig_n = retrig_sel; pv_st.stretch = ts_active; pv_st.muted = do_mute; pv_st.paused = clk_paused;
  pv_st.clock_src = daw ? CLK_DAW : (clk_active ? CLK_EXT : CLK_INT);
  pv_st.seq_len = seq_len; pv_st.seq_pos = seq_len ? (int)(beat_num_total % (uint32_t)seq_len) : 0;
  pv_st.dir = direction[phase_head]; pv_st.beat_total = (int)beat_num_total;
  pv_st.button_on = button_on; pv_st.button_on2 = button_on2; pv_st.gate = noise_gate_fade;
  pv_st.bpm = bpm_now; pv_st.peak = peak;
  for (int i = 0; i < 128; i++) pv_st.seq[i] = seq_mem[i];
  VIBE_RELEASE();
  pv_st.blocks = pv_st.blocks + 1;
}
