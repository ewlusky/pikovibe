/* SPDX-License-Identifier: GPL-3.0-only */
/* PIKOVIBE FM-1 edition - the engine (it runs in the audio interrupt).
 * Copyright (C) 2026 Evan (ewlusky)
 *
 * The Pikocore's sample mangler in whole numbers, for a chip without a floating point unit: slices on eighth notes,
 * two play heads with a cross-fade, retriggers chosen by a second key, the jump / reverse / gate / tunnel
 * probabilities, the wave folder, the 46-step resonant filter, the grain time-stretch and a step sequencer.
 * The behaviour follows pikocore/src/main.cpp (MIT, Copyright (c) 2023 Zack Scholl) by way of the PIKOVIBE Vibe
 * (pikovibe/pv_engine.c, MIT, Copyright (c) 2026 Evan): see fm1/README.md, "Credits".
 *
 * As there, the engine steps at its own rate: one step is one frame of the break (PK_RATE a second at the break's own
 * tempo, faster or slower with ours). The filter, the gate and the retriggers count steps, so all of it moves with
 * the tempo the way it does on the Pico. A sample is a signed 16-bit value here; with LO-FI at PIKO only its top
 * eight bits are used, and every stage rounds to them again, as the Pico's uint8 arithmetic does. */
#pragma once

#define PK_NB 16                                 /* slice keys: the sixteen white keys */
#define PK_LPF_MAX 45
#define PK_XFADE ((int32_t)(PK_RATE * 31u / 1000u))   /* steps the next slice takes to come in: 31 ms, the Pikocore's 1024 */
#define PK_XHIT ((int32_t)(PK_RATE * 15u / 10000u))   /* a slice that is played (a key, the sequencer, a jump): 1.5 ms */
#define PK_NRETRIG 19
#define PK_GATE_STEP ((int32_t)(PK_RATE / 330u)) /* the gate closes a notch every 3 ms of break */
#define PK_GRAIN_HOP ((int32_t)(PK_RATE * 31u / 1000u))
#define PK_GRAIN_LEN (2 * PK_GRAIN_HOP)
#define PK_SEQ_MAX 64u

/* ---- one byte a frame, both ways (the G.711 mu-law curve: sign, 3 bits of segment, 4 of mantissa) */
static int16_t pk_ulaw[256];
static void pk_ulaw_init(void)
{
    uint32_t c;
    for (c = 0; c < 256u; c++) {
        int32_t m = (int32_t)((((2u * (c & 15u) + 33u) << ((c >> 4) & 7u)) - 33u) << 2);
        pk_ulaw[c] = (int16_t)(c & 128u ? -m : m);
    }
}
static inline uint32_t pk_enc(int32_t x)
{
    uint32_t s = 0, a, seg;
    if (x < 0) { x = -x; s = 128u; }
    a = (uint32_t)x >> 2;
    if (a > 8158u) a = 8158u;
    a += 33u;
    seg = a >= 1024u ? (a >= 4096u ? 7u : a >= 2048u ? 6u : 5u)
                     : a >= 256u ? (a >= 512u ? 4u : 3u) : a >= 128u ? 2u : a >= 64u ? 1u : 0u;
    return s | seg << 4 | ((a >> (seg + 1u)) & 15u);
}
static inline int32_t pk_clamp(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }

/* ---- the main loop writes, the interrupt reads (32 bits, one writer each) */
enum { PP_BRK, PP_VRED, PP_DIST, PP_FILTER, PP_GATE, PP_STRETCH, PP_LOFI, PP_SLICES, PP_GATEPROB, PP_JUMP, PP_RETRIG,
       PP_REVERSE, PP_TUNNEL, PP_LOCK, PP_DIR, PP_SEQ_PLAY,
       PP_TAPE_LEN, PP_TAPE_LEVEL, PP_TAPE_SPEED, PP_TAPE_WEAR, PP_ECHO_FB, PP_ECHO_TIME, PP_FX_RESO, PP_FX_SWEEP,
       PP_COUNT };
static volatile int32_t pkp[PP_COUNT];           /* each as the engine wants it (pk_push in the main file says how) */
static volatile uint8_t pk_seq[PK_SEQ_MAX];      /* the sequence: a slice a step (0..31), 255 = as the break goes */
static volatile uint32_t pk_seq_len;
static volatile uint32_t pk_held;                /* bit i: slice key i is held */
static volatile uint32_t pk_tap_req;             /* a key went down: count << 8 | slice (a tap shorter than a beat plays
                                                  * on the next one; while the transport stands, it plays now) */
static volatile int32_t pk_mute;                 /* KEYS ONLY: the break is heard only where a key asks for it (a loop
                                                  * that is kept sets it: the break is in the loop then) */
static volatile uint32_t pk_stutter;             /* STUTTER held: retrigger now, and on */
/* ---- the interrupt writes, the main loop reads (the screen and the lights) */
static volatile uint32_t pk_st_slot, pk_st_beat, pk_st_beats, pk_st_frame, pk_st_len, pk_st_retrig, pk_st_gate,
                         pk_st_dir, pk_st_gen, pk_st_shot, pk_st_peak, pk_st_btn, pk_st_e8, pk_st_run, pk_st_heard,
                         pk_st_quiet;

/* ---- the engine's own state (interrupt only) */
static uint32_t e_rng = 19088743u;
static int32_t e_rand(int32_t lo, int32_t hi)
{
    e_rng ^= e_rng << 13; e_rng ^= e_rng >> 17; e_rng ^= e_rng << 5;
    return lo + (int32_t)(e_rng % (uint32_t)(hi - lo + 1));
}

static const uint8_t *e_data = PK_B0;
static int32_t e_slot, e_set, e_beats = 16, e_fps = 4000, e_len = 64000, e_slices = -1;   /* (-1: the first e_knobs sets the timing) */
static int32_t e_pos[2], e_head, e_xfade, e_xrec, e_dir[2] = {1, 1}, e_base_dir = 1;
static const uint8_t *e_hd[2] = {PK_B0, PK_B0};  /* each head keeps the break it was set down on: another break comes in
                                                  * with the next slice and the old one fades out under it, no click */
static int32_t e_hl[2] = {64000, 64000};
#define PK_Q8(x) (((x) + 128) & ~255)            /* eight bits, rounded: no DC comes of it */
static int32_t e_keyed;                          /* the slice that plays was asked for by a key (KEYS ONLY: it is heard) */
static int32_t e_sel_beat, e_beat_freeze, e_beat_onset, e_btn_reset;
static uint32_t e_beat_total;
static int32_t e_btn_on = PK_NB, e_btn_on2 = PK_NB, e_tap = -1;
static uint32_t e_tap_seen;
static int32_t e_fx_retrig, e_btn_retrig, e_rt_sel = 4, e_rt_count, e_rt_max = 2, e_rt_filter, e_rt_filter_chg;
static int32_t e_rt_pitch, e_rt_up, e_rt_down, e_rt_vred, e_rt_vred_chg, e_rt_phase;
static int32_t e_gate_val, e_gate_fade, e_gate_thresh = 1 << 30, e_gate_use = 1 << 30, e_gate_step;
static int32_t e_dist, e_vred, e_fc = PK_LPF_MAX + 10, e_prob_jump, e_prob_retrig, e_prob_gate, e_prob_dir, e_prob_tunnel;
static int32_t e_lofi = 1, e_lock, e_seq_play, e_stretch = 256;
static int32_t e_ts_active, e_ts_init, e_ts_age[2];
static uint32_t e_ts_phase, e_ts_start[2], e_ts_inc = 256;   /* frames x 256 */
static int32_t e_x1, e_x2, e_y1, e_y2;           /* the filter (16 times the sample's scale) */
static uint32_t e_acc;                           /* steps owed, Q16 */
static int32_t e_now, e_prev, e_audio, e_vg = 32768, e_fmix;
static int32_t e_shot_on, e_shot_key, e_shot_left;

static void e_timing(int32_t slot)               /* another break (or another number of slices) */
{
    e_slot = slot;
    e_data = PK_BRK[slot];
    e_len = (int32_t)PK_BRK_LEN[slot];
    e_beats = e_slices ? e_slices : 16;
    e_fps = e_len / e_beats;
    if (e_fps < 1) e_fps = 1;
}

static int32_t e_retrig_len(int32_t index)
{
    static const uint16_t Q8[PK_NRETRIG] = {1024, 939, 768, 683, 640, 512, 384, 341, 256, 192, 171, 128, 96, 85, 64,
                                            48, 32, 24, 16};
    int32_t v;
    if (index >= PK_NRETRIG) index = PK_NRETRIG - 1;
    if (index < 0) index = 0;
    v = (e_fps * Q8[index] + 128) >> 8;
    return v > 0 ? v : 1;
}

static void e_reset_retrig(void)
{
    e_rt_filter = 0; e_rt_up = e_rt_down = 0; e_rt_pitch = 0;
    e_rt_vred = 0; e_rt_vred_chg = 0; e_fx_retrig = 0; e_btn_retrig = 0;
}

static void e_switch(int32_t len)                /* the other head takes over, within len steps */
{
    e_head ^= 1;
    e_xfade = len;
    e_xrec = 65536 / len;
}

static void e_restart(void)                      /* PLAY: from the top */
{
    e_btn_on = e_btn_on2 = PK_NB;
    e_reset_retrig();
    e_beat_total = 0; e_sel_beat = 0; e_beat_freeze = 0;
    e_pos[0] = e_pos[1] = 0; e_head = 0; e_xfade = 0; e_rt_phase = 0;
    e_hd[0] = e_hd[1] = e_data; e_hl[0] = e_hl[1] = e_len;
    e_ts_phase = 0; e_ts_init = 0; e_btn_reset = 1;
    e_shot_on = 0; e_keyed = 0; e_tap = -1;
}

static inline int32_t e_is_held(int32_t i) { return (int32_t)((pk_held >> i) & 1u) || i == e_tap; }
static inline int32_t e_slice_pos(int32_t beat) { return (int32_t)(((uint32_t)beat * (uint32_t)e_fps) % (uint32_t)e_len); }

static inline int32_t e_raw(int32_t frame)       /* the break (the time-stretch reads it) */
{
    int32_t s;
    if (frame < 0) frame = 0;
    if (frame >= e_len) frame = e_len - 1;
    s = pk_ulaw[e_data[frame]];
    return e_lofi ? PK_Q8(s) : s;                /* PIKO: eight bits, as the Pikocore keeps its samples */
}
static inline int32_t e_rawh(int32_t h)          /* the break under a head */
{
    int32_t s, frame = e_pos[h];
    if (frame < 0) frame = 0;
    if (frame >= e_hl[h]) frame = e_hl[h] - 1;
    s = pk_ulaw[e_hd[h][frame]];
    return e_lofi ? PK_Q8(s) : s;
}
static inline void e_place(int32_t pos)          /* the head that leads is set down on the break that is on now */
{
    e_pos[e_head] = pos; e_hd[e_head] = e_data; e_hl[e_head] = e_len;
}
static int32_t e_raw_interp(uint32_t pos)        /* frames x 256 */
{
    uint32_t len = (uint32_t)e_len << 8, i, j;
    int32_t a, b;
    while (pos >= len) pos -= len;
    i = pos >> 8;
    j = i + 1u < (uint32_t)e_len ? i + 1u : 0u;
    a = e_raw((int32_t)i); b = e_raw((int32_t)j);
    return a + (((b - a) * (int32_t)(pos & 255u)) >> 8);
}

/* the time-stretch: two overlapping grains with triangular windows, read at the break's own pitch */
static int32_t e_stretched(void)
{
    int32_t mixed = 0, g, o;
    uint32_t len = (uint32_t)e_len << 8;
    if (!e_ts_init) {
        uint32_t back = (uint32_t)PK_GRAIN_HOP << 8;
        e_ts_start[0] = e_ts_phase; e_ts_age[0] = 0;
        e_ts_start[1] = e_ts_phase >= back ? e_ts_phase - back : e_ts_phase + len - back; e_ts_age[1] = PK_GRAIN_HOP;
        e_ts_init = 1;
    }
    for (g = 0; g < 2; g++) {
        int32_t age = e_ts_age[g], w = age <= PK_GRAIN_HOP ? age : PK_GRAIN_LEN - age;
        if (w < 0) w = 0;
        mixed += (e_raw_interp(e_ts_start[g] + ((uint32_t)age << 8)) >> 2) * w;
        if (++e_ts_age[g] >= PK_GRAIN_LEN) { e_ts_start[g] = e_ts_phase; e_ts_age[g] -= PK_GRAIN_LEN; }
    }
    e_ts_phase += e_ts_inc;
    if (e_ts_phase >= len) e_ts_phase -= len;
    o = pk_clamp(mixed / PK_GRAIN_HOP * 4, -32768, 32767);
    return e_lofi ? PK_Q8(o) : o;
}

/* ---- a beat (an eighth note) begins: the keys, the retriggers */
static void e_beat_logic(void)
{
    int32_t i;
    e_beat_onset = 1;
    e_gate_val = 0;
    if (e_btn_on < PK_NB) {                      /* the first key */
        if (!e_is_held(e_btn_on)) {
            e_btn_on = PK_NB; e_btn_on2 = PK_NB; e_beat_freeze = 0;
            e_rt_vred = 0; e_rt_vred_chg = 0;
            if (e_btn_reset) e_rt_count = e_rt_max;
        }
    } else {
        for (i = 0; i < PK_NB; i++)
            if (e_is_held(i)) {
                e_beat_freeze = (e_sel_beat / PK_NB) * PK_NB;   /* (32 slices: the sixteen keys play the half it is in) */
                e_btn_on = i;
                break;
            }
    }
    if (e_btn_on2 < PK_NB && !e_is_held(e_btn_on2)) e_btn_on2 = PK_NB;   /* the second key */

    if (!e_ts_active) {
        if (!e_btn_retrig) {
            if (e_btn_on < PK_NB) {
                for (i = 0; i < PK_NB; i++)
                    if (i != e_btn_on && e_is_held(i)) { e_btn_retrig = 1; e_btn_on2 = i; }
                if (e_btn_retrig) e_sel_beat = (e_btn_on + e_beat_freeze) % e_beats;   /* (two keys: the held slice repeats) */
            } else if (pk_stutter || e_rand(0, 254) < e_prob_retrig) e_btn_retrig = 1;
        } else if (e_btn_on == PK_NB || e_btn_on2 == PK_NB) {
            if (!pk_stutter) e_rt_count = e_rt_max;
        }
    } else e_reset_retrig();

    if (!e_fx_retrig && e_btn_retrig) {          /* a retrigger starts: how fast, how long, and what happens to it */
        int32_t r1 = e_rand(0, 100), r2 = e_rand(0, 100), r3 = e_rand(0, 100), r4 = e_rand(0, 100);
        e_fx_retrig = 1;
        e_rt_count = 0;
        if (e_btn_on2 >= PK_NB) e_rt_sel = e_rand(2, 16);
        else { int32_t b = e_btn_on2 % 8; e_rt_sel = e_rand(b * 2, b * 2 + 2); }
        e_rt_max = e_rand(3, 16);
        if (e_rt_sel < 6) e_rt_max /= 2; else if (e_rt_sel > 11) e_rt_max *= 2;
        if (e_rt_max < 1) e_rt_max = 1;
        if (r1 <= 15) e_rt_up = 1; else if (r2 <= 15) e_rt_down = 1;
        if (r3 < 30) { e_rt_filter = e_rt_max; e_rt_filter_chg = (PK_LPF_MAX - 10) / e_rt_max; }
        if (r4 < 20 && e_rt_sel > 6) {
            e_rt_vred = e_rt_max > 5 ? 5 : e_rt_max; e_rt_vred_chg = 1;
            if (e_rand(1, 100) < 30) { e_rt_vred_chg = 2; e_rt_vred = 1; }   /* the "delay" */
        }
        e_rt_phase = e_retrig_len(e_rt_sel) - 1;
    }
    if (e_fx_retrig && !e_ts_active) e_beat_onset = 0;
}

static void e_new_slice(void)                    /* a beat no retrigger eats: which slice is next */
{
    int32_t do_switch = 1, add = 0, idx, played = 0;   /* played: this slice is chosen, not just the next one */
    if (e_prob_tunnel > 0 && e_rand(0, 255) < e_prob_tunnel) add = e_rand(0, (int32_t)PK_NBRK - 1);   /* tunnel: another break for this beat */
    idx = (e_set + add) % (int32_t)PK_NBRK;
    if (idx != e_slot) { e_timing(idx); played = 1; }
    e_keyed = 0;
    e_beat_onset = 0;
    if (e_lock) e_sel_beat = (int32_t)(e_beat_total % (uint32_t)e_beats);
    else e_sel_beat++;
    if (e_sel_beat >= e_beats) { do_switch = 0; e_sel_beat = 0; }
    if (e_prob_jump > 0 && e_rand(0, 255) < e_prob_jump) { e_sel_beat = e_rand(0, e_beats - 1); played = 1; }
    if (e_prob_gate > 0 && e_rand(0, 255) < e_prob_gate) e_gate_use = e_fps * e_rand(800, 1000) / 1000;
    else e_gate_use = e_gate_thresh;
    if (e_btn_reset) { e_btn_reset = 0; e_sel_beat = 0; played = 1; }
    if (e_seq_play) {
        uint32_t n = pk_seq_len, v;
        if (n && n <= PK_SEQ_MAX && (v = pk_seq[e_beat_total % n]) < 64u) { e_sel_beat = (int32_t)v % e_beats; played = 1; }
    }
    if (e_btn_on < PK_NB) { e_sel_beat = (e_btn_on + e_beat_freeze) % e_beats; played = 1; e_keyed = 1; }
    if (e_tap >= 0 && e_btn_on == PK_NB) { e_sel_beat = e_tap % e_beats; played = 1; e_keyed = 1; }
    e_tap = -1;
    if (played || do_switch) e_switch(played ? PK_XHIT : PK_XFADE);
    if (e_prob_dir > 0) {
        int32_t r = e_rand(0, 255);
        if (e_dir[e_head] == e_base_dir) { if (r < e_prob_dir) e_dir[e_head] = 1 - e_base_dir; }
        else if (r > e_prob_dir) e_dir[e_head] = e_base_dir;
    } else e_dir[e_head] = e_base_dir;
    e_place(e_slice_pos(e_sel_beat));
    pk_st_gen = pk_st_gen + 1u;
}

static inline void e_gate_count(void)            /* the gate: open at the beat, then closing a notch at a time */
{
    e_gate_val++;
    if (e_gate_val < 10 && e_gate_fade > 0) e_gate_fade--;
    else if (e_gate_val > e_gate_use && ++e_gate_step >= PK_GATE_STEP) { e_gate_step = 0; if (e_gate_fade < 8) e_gate_fade++; }
}

/* ---- one step of the engine: what the Pico does per PWM period (step 0: a beat's own step, nothing moves) */
static void e_tick(int32_t step)
{
    int32_t a, f, i;
    if (e_ts_active) {
        if (step) {
            e_gate_count();
            e_audio = e_stretched();
            e_pos[0] = e_pos[1] = (int32_t)(e_ts_phase >> 8); e_xfade = 0;
        }
        if (e_beat_onset) {
            e_beat_onset = 0; e_btn_reset = 0;
            if (e_set != e_slot) {               /* another break: the grains start again on it */
                e_timing(e_set);
                e_ts_phase %= (uint32_t)e_len << 8; e_ts_init = 0;
            }
        }
    } else {
        if (e_beat_onset && !e_fx_retrig) e_new_slice();
        else if (step) {
            e_gate_count();
            for (i = 0; i < 2; i++) {
                if (e_dir[i]) { if (++e_pos[i] >= e_hl[i] - 1) e_pos[i] = 0; }
                else if (e_pos[i] < 1) e_pos[i] = e_hl[i] - 2;
                else e_pos[i]--;
            }
        }
        if (e_fx_retrig && step) {
            int32_t rl = e_retrig_len(e_rt_sel);
            e_rt_phase++; e_gate_fade = 0; e_gate_val = 0;
            if (e_rt_phase >= rl) {
                e_rt_phase -= rl;
                e_rt_count++;
                if (e_rt_filter > 0) e_rt_filter--;
                if (e_rt_vred_chg == 1 && e_rt_vred > 0) {
                    if (e_rt_sel > 11) { if (e_rt_count % 2 == 0) e_rt_vred--; } else e_rt_vred--;
                } else if (e_rt_vred_chg == 2 && e_rt_vred < 8 && e_rt_count % 2 == 0) {
                    if (e_rt_sel > 11) { if (e_rt_count % 4 == 0) e_rt_vred++; } else e_rt_vred++;
                }
                if (e_rt_up) e_rt_pitch++; else if (e_rt_down) e_rt_pitch--;
                if (e_rt_count >= e_rt_max && !(pk_stutter && e_btn_on == PK_NB)) e_reset_retrig();
                else if (e_rt_count >= e_rt_max) e_rt_count = 0;   /* STUTTER held: it goes on */
                e_switch(e_dir[e_head ^ 1] ? PK_XHIT : PK_XFADE);   /* (every repeat is the hit) */
                e_place(e_slice_pos(e_sel_beat));
            }
        }
    }
    /* the sample under the heads */
    if (e_ts_active) a = e_audio;
    else if (!e_xfade) a = e_rawh(e_head);
    else {
        int32_t u = e_rawh(e_head), v = e_rawh(e_head ^ 1);
        a = u + (((v - u) * ((e_xfade * e_xrec) >> 2)) >> 14);
        if (step) e_xfade--;
        if (e_lofi) a = PK_Q8(a);
    }
    /* VOLUME: the wave folder, the dead zone, the shifts (a retrigger fading, the gate) */
    if (e_vred >= 30) a = 0;
    if (a) {
        if (e_dist > 0) {
            int32_t d = e_dist << 8, div = (e_dist >> 4) + 1;
            if (a > 0) { a = a < 32512 - d ? a + d : 32512 - d; a /= div; }
            else { a = a + 32768 > d ? a - d : d - a - 65536; a = -(-a / div); }
            if (e_lofi) a = PK_Q8(a);
        }
        if (e_vred > 0) {
            int32_t r = e_vred << 8;
            if (a > 0) { a -= r; if (a < 0) a = 0; } else { a += r; if (a > 0) a = 0; }
        }
    }
    /* the shifts (a retrigger fading, the gate): the Pico shifts at once, here the gain gets there within a
     * millisecond, so a retrigger that ends in the middle of a beat makes no step */
    i = e_rt_vred + e_gate_fade;
    if (i > 15) i = 15;
    if (step) {
        int32_t d = (32768 >> i) - e_vg;
        e_vg += d / 8 + (d > 0) - (d < 0);
    }
    if (e_vg < 32768) {
        a = a * e_vg / 32768;
        if (e_lofi) a = PK_Q8(a);
    }
    /* FILTER: one of the 46 resonant low-passes; it moves with the tempo, as on the Pico. It always runs (open: the
     * highest of them), and what is heard fades between it and the plain sound when it comes or goes */
    f = e_fc - e_rt_filter * e_rt_filter_chg;
    {
        int32_t on = f <= PK_LPF_MAX, k = f < 0 ? 0 : f > PK_LPF_MAX ? PK_LPF_MAX : f, x = a * 16, y;
        const int32_t *c = &PK_LPF[k * 4];
        if (step) {
            int64_t s = (int64_t)c[0] * (x + e_x2) + (int64_t)c[1] * e_x1 + (int64_t)c[2] * e_y1 + (int64_t)c[3] * e_y2;
            y = pk_clamp((int32_t)((s + 32768) >> 16), -8000000, 8000000);
            e_x2 = e_x1; e_x1 = x; e_y2 = e_y1; e_y1 = y;
            if (on) { if (e_fmix < 256) e_fmix += 16; } else if (e_fmix > 0) e_fmix -= 16;
        }
        if (e_fmix) {
            y = e_y1;
            if (e_lofi) y = (((y / 4096 + 128) & 255) - 128) * 256;   /* the Pico's uint8 wraps: its resonant crunch */
            else y = pk_clamp(y / 16, -32768, 32767);
            a = e_fmix >= 256 ? y : a + (y - a) * e_fmix / 256;
        }
    }
    e_now = a;
}

/* ---- once a block: the knobs */
static uint32_t e_tick_inc(uint32_t spe)         /* steps an output frame (Q16): a slice lasts an eighth note */
{
    uint32_t inc = (uint32_t)e_fps * 65536u / spe, sp8, den;
    if (!e_rt_pitch) return inc;
    /* a retrigger's pitch: the Pico adds whole PWM periods to each frame, ~3.67 of them a frame at its own tempo */
    sp8 = ((inc >> 4) * (FS / 100u)) / (PK_RATE / 100u) >> 4;   /* how fast we go against the break's own tempo, Q8 */
    if (sp8 < 1u) sp8 = 1u;
    den = (uint32_t)pk_clamp(940 + e_rt_pitch * (int32_t)sp8, (int32_t)sp8, 1 << 24);
    return (uint32_t)(((uint64_t)inc * (61603840u / den)) >> 16);
}

static void e_knobs(void)
{
    int32_t s = pkp[PP_SLICES], g = pkp[PP_GATE], st = pk_clamp(pkp[PP_STRETCH], 256, 2560);
    e_vred = pkp[PP_VRED]; e_dist = pkp[PP_DIST];
    e_fc = pkp[PP_FILTER];
    e_prob_gate = pkp[PP_GATEPROB]; e_prob_jump = pkp[PP_JUMP]; e_prob_retrig = pkp[PP_RETRIG];
    e_prob_tunnel = pkp[PP_TUNNEL]; e_prob_dir = pkp[PP_REVERSE];
    e_lofi = pkp[PP_LOFI];
    e_lock = pkp[PP_LOCK]; e_seq_play = pkp[PP_SEQ_PLAY];
    e_base_dir = pkp[PP_DIR] ? 0 : 1;
    e_set = pk_clamp(pkp[PP_BRK], 0, (int32_t)PK_NBRK - 1);
    if (s != e_slices) { e_slices = s; e_timing(e_slot); }
    e_gate_thresh = g > 3700 ? e_fps * 4 : e_fps * (g * 1000 / 4095) / 1000;
    if (e_gate_thresh < 1) e_gate_thresh = 1;
    /* STRETCH on / off */
    e_stretch = st;
    e_ts_inc = 65536u / (uint32_t)st;
    if (st < 282) {
        if (e_ts_active) {
            e_pos[0] = e_pos[1] = (int32_t)(e_ts_phase >> 8); e_xfade = 0; e_ts_init = 0;
            e_hd[0] = e_hd[1] = e_data; e_hl[0] = e_hl[1] = e_len;
        }
        e_ts_active = 0;
    } else if (!e_ts_active) {
        e_ts_phase = (uint32_t)e_pos[e_head] << 8; e_ts_init = 0; e_reset_retrig(); e_ts_active = 1;
    }
}

/* ---- one output frame of the break (beat: an eighth begins on it). Q15 */
static int32_t e_frame(int32_t beat, int32_t run, uint32_t inc)
{
    int32_t o, nt = 0;
    if (run) {
        if (beat || e_btn_reset) e_beat_logic();
        if (e_beat_onset) e_tick(0);
    } else if (!e_shot_on) return 0;
    e_acc += inc;
    while (e_acc >= 65536u && nt < 16) {
        e_acc -= 65536u; e_prev = e_now;
        e_tick(1);
        nt++;
        if (e_shot_on && !run && e_shot_left > 0) e_shot_left--;
    }
    if (e_acc > 4u * 65536u) e_acc = 0;
    if (e_lofi) o = e_now;                       /* PIKO, CRUSH: a step's value held, as the PWM holds it */
    else o = e_prev + (((e_now - e_prev) * (int32_t)(e_acc >> 1)) >> 15);   /* CLEAN: a line between two steps */
    return o;
}
