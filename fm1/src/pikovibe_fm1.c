/* SPDX-License-Identifier: GPL-3.0-only */
/* PIKOVIBE, FM-1 edition: the Pikocore-style break mangler as a firmware of its own for the M-VAVE FM-1.
 * Copyright (C) 2026 Evan (ewlusky)
 *
 * Built on Dinghy (github.com/zvenson/dinghy, GPL-3.0-only, by zvenson and the firmwares it comes from): this file
 * takes the place of Dinghy's firmware/src/dinghy.c. Everything below it is Dinghy's, unchanged: the updater and the
 * USB rescue, MIDI over USB and the TRS jack, USB audio, the keys, the screen, the flash. fm1/build.sh puts the two
 * together. The engine follows the Pikocore (MIT, Copyright (c) 2023 Zack Scholl) by way of the PIKOVIBE Vibe:
 * pk_engine.h. The effects: pk_fx.h. The tape: pk_tape.h. The breaks are made by fm1/tools/gen_data.py (no samples).
 *
 * The panel
 *   white keys     the 16 slices of the break. Running: a tap plays its slice on the next eighth note, a held key
 *                  plays it on every one, two keys retrigger (the second key says how fast). Stopped: it plays now.
 *   black keys     the 11 time effects, on while held: LOOP 1/4 1/8 1/16 1/32, TRIPLET, STUTTER, REVERSE, SCRATCH,
 *                  TAPE STOP, HALF, DOUBLE
 *   OCT-  OCT+     the low-pass and the high-pass sweep, on while held
 *   FX + white 1-5 GATE, LOW-PASS, HI-PASS, CRUSH, ECHO. With FX held any effect key latches on a short press (press
 *                  it again to let it go) and is on while held on a long one. FX tapped again: all latches off
 *   PLAY           starts / stops (a MIDI clock coming in leads: SYNC AUTO)
 *   REC            the tape keeps what was just played (LENGTH bars of it) and plays it as a loop; the break steps
 *                  back (KEYS ONLY) and you play on top; REC again adds that to the loop. SAVE + REC wipes the tape
 *   SELECT         (the knob) the tempo. SEL (the button): tap tempo. SAVE + SEL: the break's own tempo
 *   ALGORITHM      the break (4)          PRESETS   the scene (8)
 *   EDIT ENV LFO   the pages BREAK, TONE, CHAOS: four knobs each
 *   ARP            the TAPE page; again: the break on / keys only
 *   FX             the FX page             SEQ   the SEQ page; again: the sequence on / off
 *   SEQ + keys     a new sequence: each white key is a step (a black key: a step the break plays itself)
 *   GLO            SETUP, again SETUP 2
 *   HOME           the BREAK page; held: the scene as it was kept, all latches off
 *   SAVE held      keeps the scene (it goes to flash when the transport stands and nothing sounds)
 *   MIDI in        notes 36..51 the slices, 53..79 the panel's keys; CC 20..45 the knobs of the first six and a half
 *                  pages in order; program change 1..8 the scene; clock, start, stop
 *
 * The chip's rules (Dinghy docs/RULES.md): integers only, no 64-bit division. */
#include <stdint.h>
static void app_idle(void);
static void clock_rt(uint32_t st);
#define APP_NAME "PIKOVIBE"
#define STORE_MAGIC 0x314B4950u                  /* "PIK1": never another firmware's settings */
#define LCD_IDLE app_idle
#define MIDI_RT_HOOK(st) clock_rt(st)
#define LCD_MIRROR 1
#include "platform.c"
#include "pk_data.h"
#include "ease_tables.h"

/* ---- the clock: the eighth notes of this block, as kit_clock.h meets them (in the audio interrupt) */
static struct { uint32_t ofs, tick; } pk_ev[8];
static uint32_t pk_evn;
static void pk_clock_tick(uint32_t tick, uint32_t ofs)
{
    if (tick % 12u || pk_evn >= 8u) return;
    pk_ev[pk_evn].ofs = ofs; pk_ev[pk_evn].tick = tick;
    pk_evn++;
}
#define CLOCK_TICK(tick, ofs) pk_clock_tick(tick, ofs)
#include "kit_clock.h"

#include "pk_engine.h"
#include "pk_fx.h"
#include "pk_tape.h"

/* ---- the sound (the audio interrupt) */
static volatile uint32_t pk_ready;               /* the main loop has set everything up */
static uint32_t pk_run, pk_was_run, pk_e8, pk_s8, pk_inc = 65536u, pk_inc_fps, pk_inc_spe, pk_cr_ph, pk_quiet;
static int32_t pk_inc_pitch, pk_bg, pk_bdc, pk_bprev, pk_crush, pk_smooth, pk_stopped;

static inline int32_t pk_knee(int32_t x)         /* straight up to 3/4, then a round shoulder: nothing ever clips hard */
{
    int32_t a = x < 0 ? -x : x, d;
    if (a <= 24576) return x;
    d = a - 24576;
    if (d > 16384) d = 16384;
    a = 24576 + d - ((d * d) >> 15);
    if (a > 32767) a = 32767;
    return x < 0 ? -a : a;
}

static void pk_shot(int32_t key)                 /* the transport stands: this slice now */
{
    if (e_set != e_slot) e_timing(e_set);
    e_reset_retrig();
    e_beat_onset = 0;
    e_gate_val = 0; e_gate_fade = 0; e_gate_step = 0; e_gate_use = e_gate_thresh;
    e_switch(PK_XHIT);
    e_dir[e_head] = e_base_dir;
    e_sel_beat = key % e_beats;
    e_place(e_slice_pos(e_sel_beat));
    if (e_ts_active) { e_ts_phase = (uint32_t)e_pos[e_head] << 8; e_ts_init = 0; }
    e_shot_on = 1; e_shot_key = key; e_shot_left = e_fps; e_keyed = 1;
    pk_st_gen = pk_st_gen + 1u;
}

static void app_audio(int32_t *out, uint32_t n)
{
    uint32_t i, evi = 0, spe, bits, peak = 0, tap;
    int32_t src;
    pk_evn = 0;
    clock_audio(n);                              /* the transport first: its eighths for this block */
    if (!pk_ready) return;
    spe = clock_quarter() / 2u;                  /* frames an eighth note */
    if (!clk_run) pk_run = 0;
    if (pk_was_run && !pk_run) pk_stopped = 1;   /* STOP: what the break was at dies away, no click */
    pk_was_run = pk_run;
    e_knobs();
    fx_prepare(spe);
    tp_prepare(spe, (int32_t)pk_run, pk_e8, pk_s8);
    src = fx_src; bits = fx_bits;
    tap = pk_tap_req;
    if (tap != e_tap_seen) {
        e_tap_seen = tap;
        if (pk_run) e_tap = (int32_t)(tap & 255u); else pk_shot((int32_t)(tap & 255u));
    }
    for (i = 0; i < n; i++) {
        int32_t beat = 0, line = 0, b, t, o, tg;
        if (evi < pk_evn && pk_ev[evi].ofs <= i) {   /* an eighth note begins on this frame */
            uint32_t tick = pk_ev[evi].tick;
            evi++;
            if (!tick) { pk_run = 1; pk_was_run = 1; e_restart(); tp_restart(spe); }   /* PLAY: from the top */
            if (pk_run) {
                pk_e8 = tick / 12u; pk_s8 = 0; beat = line = 1;
                e_beat_total = pk_e8;
                tp_line(pk_e8, spe);
            }
        } else if (!pk_run && pk_s8 >= spe) { pk_s8 = 0; pk_e8++; line = 1; }   /* stopped: the effects keep a beat of their own */
        if ((uint32_t)e_fps != pk_inc_fps || e_rt_pitch != pk_inc_pitch || spe != pk_inc_spe) {
            pk_inc_fps = (uint32_t)e_fps; pk_inc_pitch = e_rt_pitch; pk_inc_spe = spe;
            pk_inc = e_tick_inc(spe);
        }
        b = e_frame(beat, (int32_t)pk_run, pk_inc);
        if (e_lofi == 2) {                       /* CRUSH: every other frame, 32 levels */
            if ((pk_cr_ph ^= 1u)) pk_crush = (b / 2048) * 2048;
            b = pk_crush;
        } else if (e_lofi == 1) {                /* PIKO: the little filter behind the Pico's PWM pin */
            pk_smooth += ((b - pk_smooth) * 23677) / 32768;
            b = pk_smooth;
        }
        /* is the break heard? KEYS ONLY: only a slice a key asked for. Stopped: a slice while it lasts or its key is held */
        if (pk_run) tg = !pk_mute || e_keyed;
        else tg = e_shot_on && (e_shot_left > 0 || (pk_held >> (e_shot_key & 15) & 1u));
        tg = tg ? 32768 : 0;
        if (pk_bg < tg) { pk_bg += (((tg - pk_bg) * 735) >> 15) + 1; if (pk_bg > tg) pk_bg = tg; }
        else if (pk_bg > tg) { pk_bg -= (((pk_bg - tg) * 185) >> 15) + 1; if (pk_bg < tg) pk_bg = tg; }
        if (!pk_run && e_shot_on && !tg && !pk_bg) e_shot_on = 0;
        b = (b * (pk_bg >> 1)) / 16384;
        if (pk_stopped) { pk_stopped = 0; pk_bdc = pk_bprev - b; }   /* (exactly the step the stop makes) */
        if (pk_bdc) { b += pk_bdc; pk_bdc = pk_bdc * 127 / 128; }
        pk_bprev = b;
        t = pk_run && tp_m.has ? tp_play() : tp_idle();
        o = pk_knee(fx_frame(b + t, line, pk_s8, pk_e8, src, bits));
        if (pk_run && sh_spe) tp_listen(o);      /* the tape that listens hears what you hear */
        out[2u * i] += o;
        out[2u * i + 1u] += o;
        if (o < 0) o = -o;
        if ((uint32_t)o > peak) peak = (uint32_t)o;
        pk_s8++;
    }
    pk_st_slot = (uint32_t)e_slot; pk_st_beat = (uint32_t)e_sel_beat; pk_st_beats = (uint32_t)e_beats;
    pk_st_frame = (uint32_t)e_pos[e_head]; pk_st_len = (uint32_t)e_len; pk_st_retrig = (uint32_t)e_fx_retrig;
    pk_st_dir = (uint32_t)e_dir[e_head]; pk_st_btn = (uint32_t)e_btn_on; pk_st_shot = (uint32_t)e_shot_on;
    pk_st_gate = (uint32_t)e_gate_fade; pk_st_peak = peak; pk_st_e8 = pk_e8; pk_st_run = pk_run;
    pk_st_heard = pk_bg > 8192;
    pk_quiet = peak < 16u ? pk_quiet + 1u : 0u;
    pk_st_quiet = pk_quiet;
}

/* ---- MIDI in (kit_midi.h): the hooks are further down */
static void pv_midi_note(uint32_t on, uint32_t note, uint32_t vel);
static void pv_midi_cc(uint32_t n, uint32_t v);
static void pv_midi_prog(uint32_t n);
static void pv_midi_panic(void);
static void pv_backup_stop(void);
#define MIDI_NOTE(on, note, vel) pv_midi_note(on, note, vel)
#define MIDI_CC(n, v) pv_midi_cc(n, v)
#define MIDI_PROGRAM(n) pv_midi_prog(n)
#define MIDI_PANIC() pv_midi_panic()
#include "kit_midi.h"
#include "kit_mirror.h"                          /* FM-1 Mirror: the screen on a computer */
#define BACKUP_TAG0 'P'
#define BACKUP_TAG1 'V'
#define BACKUP_STOP() pv_backup_stop()
#include "kit_backup.h"                          /* the backup page: scenes and settings to a file and back */

/* ---- the knobs: eight pages of four */
enum { P_BREAK, P_VOLUME, P_FILTER, P_GATE, P_STRETCH, P_LOFI, P_SLICES, P_GATEPROB, P_JUMP, P_RETRIG, P_REVERSE,
       P_TUNNEL, P_TLEN, P_TLEVEL, P_TSPEED, P_TWEAR, P_ECHO, P_ETIME, P_RESO, P_SWEEP, P_SEQSTEP, P_SEQSLICE,
       P_SEQLEN, P_SEQPLAY, P_LOCK, P_DIR, P_SYNC, P_MIDICH, P_MIDIOUT, P_MUTE, P_X1, P_X2, P_N };
#define P_SCENE 26u                              /* the first 26 belong to a scene; the rest to the instrument */
_Static_assert(P_SYNC == P_SCENE && P_N == 32, "the knob list moved: scenes and CC numbers depend on it");
enum { K_PCT, K_FILT, K_GATE, K_STR, K_LOFI, K_SLICES, K_TLEN, K_SPEED, K_ETIME, K_SWEEP, K_STEP, K_SSLICE, K_SLEN,
       K_ONOFF, K_DIR, K_SYNC, K_CH, K_MUTE, K_NONE };
enum { PG_BREAK, PG_TONE, PG_CHAOS, PG_TAPE, PG_FX, PG_SEQ, PG_SETUP, PG_SETUP2, PG_N };
typedef struct { const char *name; uint8_t max, def, kind; } pv_def_t;
static const pv_def_t PV[P_N] = {
    {"BREAK", 100, 0, K_PCT},   {"VOLUME", 100, 61, K_PCT}, {"FILTER", 100, 100, K_FILT}, {"GATE", 100, 100, K_GATE},
    {"STRETCH", 100, 0, K_STR}, {"LO-FI", 2, 1, K_LOFI},    {"SLICES", 4, 0, K_SLICES},   {"GATE %", 100, 0, K_PCT},
    {"JUMP", 100, 0, K_PCT},    {"RETRIG", 100, 0, K_PCT},  {"REVERSE", 100, 0, K_PCT},   {"TUNNEL", 100, 0, K_PCT},
    {"LENGTH", 4, 3, K_TLEN},   {"LEVEL", 100, 100, K_PCT}, {"SPEED", 3, 2, K_SPEED},     {"WEAR", 100, 0, K_PCT},
    {"ECHO", 100, 60, K_PCT},   {"TIME", 3, 2, K_ETIME},    {"RESO", 100, 45, K_PCT},     {"SWEEP", 3, 1, K_SWEEP},
    {"STEP", 63, 0, K_STEP},    {"SLICE", 32, 0, K_SSLICE}, {"LENGTH", 64, 0, K_SLEN},    {"PLAY", 1, 0, K_ONOFF},
    {"LOCK", 1, 1, K_ONOFF},    {"DIR", 1, 0, K_DIR},       {"SYNC", 1, 0, K_SYNC},       {"MIDI CH", 16, 0, K_CH},
    {"MIDIOUT", 1, 0, K_ONOFF}, {"BREAK", 1, 0, K_MUTE},    {"", 1, 0, K_NONE},           {"", 1, 0, K_NONE},
};
static const char *const PAGE_NAME[PG_N] = {"BREAK", "TONE", "CHAOS", "TAPE", "FX", "SEQ", "SETUP", "SETUP 2"};
static const char *const PAGE_HINT[PG_N] = {
    "WHITE = SLICES  BLACK = FX", "THE SOUND OF THE BREAK", "LEAVE IT TO CHANCE", "REC KEEPS THE LAST BARS",
    "HOLD FX + A KEY = LATCH", "HOLD SEQ + KEYS = STEPS", "SAVE HELD = KEEP THE SCENE", "SAVE + REC = WIPE THE TAPE"};
static const char *const FX_NAME[FX_COUNT] = {"LOOP 1/4", "LOOP 1/8", "LOOP 1/16", "LOOP 1/32", "TRIPLET", "STUTTER",
    "REVERSE", "SCRATCH", "TAPE STOP", "HALF", "DOUBLE", "GATE", "LOW-PASS", "HI-PASS", "CRUSH", "ECHO"};

static uint8_t pv[P_N];                          /* the knobs as they stand */
static uint32_t ui_page, ui_scene, ui_brk, ui_edited;
static uint32_t ui_btn;                          /* buttons held (kept from the edges) */
static uint32_t ui_touch = 255, ui_touch_t;      /* the knob turned last: its value is shown bright for a moment */
static char ui_toast[36];
static uint32_t ui_toast_t, ui_toast_gen, ui_toast_on, ui_toast_len;
static uint32_t ui_redraw = 1, ui_force;
static uint8_t ui_role[27];                      /* a key: 0..15 the white key's number, 16 + n the n-th black key */
static uint32_t ui_held[2];                      /* slice keys held: on the panel, over MIDI */
static uint32_t ui_set_dirty, ui_set_t, ui_store;   /* settings changed; scenes kept but not in flash yet (bit = scene) */

/* ---- text */
static char *pv_put(char *p, const char *a) { while (*a) *p++ = *a++; *p = 0; return p; }
static char *pv_put_u(char *p, uint32_t v)
{
    char b[10];
    uint32_t n = 0;
    do { b[n++] = (char)('0' + v % 10u); v /= 10u; } while (v);
    while (n) *p++ = b[--n];
    *p = 0;
    return p;
}
static void pv_toast(const char *a)              /* a line at the bottom, for a moment */
{
    uint32_t i = 0;
    while (a[i] && i + 1u < sizeof ui_toast) { ui_toast[i] = a[i]; i++; }
    ui_toast[i] = 0;
    ui_toast_t = fm1_ms; ui_toast_on = 1; ui_toast_len = 1600; ui_toast_gen++;
}
static void pv_toast_n(const char *a, uint32_t n, const char *b)
{
    char s[40], *p = pv_put(s, a);
    p = pv_put_u(p, n);
    pv_put(p, b);
    pv_toast(s);
}

/* ---- the knobs become what the engine wants (pkp[], read by the interrupt) */
static uint32_t pv_stretch(uint32_t v) { return v ? 282u + v * v * v * 2278u / 1000000u : 256u; }   /* x1.1 .. x10 */

static void pk_push(void)
{
    static const uint8_t SL[5] = {0, 4, 8, 16, 32};
    int32_t kv = (int32_t)pv[P_VOLUME] * 4095 / 100, kb = (int32_t)pv[P_BREAK] * 4095 / 100, d1, d2;
    d1 = kb >= 50 ? (int32_t)EASE_ease_distortion[kb >> 3] * 30 / 255 : 0;   /* BREAK brings the wave folder in ... */
    d2 = kv > 3000 ? (kv - 3000) * 30 / 1095 : 0;                            /* ... and so does VOLUME over 3/4 */
    pkp[PP_BRK] = (int32_t)ui_brk;
    pkp[PP_VRED] = kv < 2000 ? (2000 - kv) * 33 / 2000 : 0;
    pkp[PP_DIST] = d1 > d2 ? d1 : d2;
    pkp[PP_FILTER] = (int32_t)pv[P_FILTER] * 55 / 100;        /* over 45: no filter */
    pkp[PP_GATE] = (int32_t)pv[P_GATE] * 4095 / 100;
    pkp[PP_STRETCH] = (int32_t)pv_stretch(pv[P_STRETCH]);
    pkp[PP_LOFI] = pv[P_LOFI];
    pkp[PP_SLICES] = SL[pv[P_SLICES] % 5u];
    pkp[PP_GATEPROB] = (int32_t)pv[P_GATEPROB] * 255 / 100;
    pkp[PP_JUMP] = (int32_t)pv[P_JUMP] * 255 / 100;
    pkp[PP_RETRIG] = (int32_t)pv[P_RETRIG] * 255 / 100;
    pkp[PP_REVERSE] = (int32_t)pv[P_REVERSE] * 255 / 100;
    pkp[PP_TUNNEL] = (int32_t)pv[P_TUNNEL] * 255 / 100;
    pkp[PP_LOCK] = pv[P_LOCK]; pkp[PP_DIR] = pv[P_DIR]; pkp[PP_SEQ_PLAY] = pv[P_SEQPLAY];
    pkp[PP_TAPE_LEN] = pv[P_TLEN]; pkp[PP_TAPE_LEVEL] = (int32_t)pv[P_TLEVEL] * 32768 / 100;
    pkp[PP_TAPE_SPEED] = pv[P_TSPEED]; pkp[PP_TAPE_WEAR] = pv[P_TWEAR];
    pkp[PP_ECHO_FB] = (int32_t)pv[P_ECHO] * 301; pkp[PP_ECHO_TIME] = pv[P_ETIME];
    pkp[PP_FX_RESO] = pv[P_RESO]; pkp[PP_FX_SWEEP] = pv[P_SWEEP];
}

static void pv_macro(void)                       /* BREAK: the Pikocore's one knob for all the chaos (its easing curves) */
{
    uint32_t k = (uint32_t)pv[P_BREAK] * 4095u / 100u, i = k >> 3;
    if (k < 50u) { pv[P_JUMP] = pv[P_RETRIG] = pv[P_GATEPROB] = pv[P_REVERSE] = pv[P_TUNNEL] = 0; return; }
    pv[P_JUMP] = (uint8_t)(((uint32_t)EASE_ease_probability_jump[i] * 100u + 127u) / 255u);
    pv[P_RETRIG] = (uint8_t)(((uint32_t)EASE_ease_probability_retrig[i] * 100u + 127u) / 255u);
    pv[P_GATEPROB] = (uint8_t)(((uint32_t)EASE_ease_probability_gate[i] * 100u + 127u) / 255u);
    pv[P_REVERSE] = (uint8_t)(((uint32_t)EASE_ease_probability_direction[i] * 100u + 127u) / 255u);
    pv[P_TUNNEL] = (uint8_t)(((uint32_t)EASE_ease_probability_tunnel[i] * 100u + 127u) / 255u);
}

static uint32_t pv_seq_get(uint32_t i) { uint32_t v = pk_seq[i & 63u]; return v < 32u ? v + 1u : 0u; }   /* as the SLICE knob shows it */

static void pv_set(uint32_t p, uint32_t v)       /* a knob gets a value */
{
    if (p >= P_N || PV[p].kind == K_NONE) return;
    if (v > PV[p].max) v = PV[p].max;
    pv[p] = (uint8_t)v;
    switch (p) {
    case P_BREAK: pv_macro(); break;
    case P_SEQSTEP: pv[P_SEQSLICE] = (uint8_t)pv_seq_get(v); break;
    case P_SEQSLICE:
        pk_seq[pv[P_SEQSTEP] & 63u] = (uint8_t)(v ? v - 1u : 255u);
        if (v && pv[P_SEQSTEP] >= pk_seq_len) { pk_seq_len = pv[P_SEQSTEP] + 1u; pv[P_SEQLEN] = (uint8_t)pk_seq_len; }
        break;
    case P_SEQLEN: pk_seq_len = v; break;
    case P_SYNC: clock_set_sync(v); break;
    case P_MIDICH: midi_ch = (uint8_t)v; break;
    case P_MUTE: pk_mute = (int32_t)v; break;
    default: break;
    }
    if (p < P_SCENE) { if (p != P_SEQSTEP) ui_edited = 1; }
    else if (p != P_MUTE) { ui_set_dirty = 1; ui_set_t = fm1_ms; }
    ui_touch = p; ui_touch_t = fm1_ms;
    pk_push();
}

static void pv_value(char *s, uint32_t p)        /* what a knob shows (up to 7 characters) */
{
    static const char *const LOFI[3] = {"CLEAN", "PIKO", "CRUSH"};
    static const char *const SLC[5] = {"AUTO", "4", "8", "16", "32"};
    static const char *const TLEN[5] = {"1 BEAT", "1/2 BAR", "1 BAR", "2 BARS", "4 BARS"};
    static const char *const SPD[4] = {"REV", "1/2", "1x", "2x"};
    static const char *const ETM[4] = {"1/16", "1/8", "3/16", "1/4"};
    static const char *const SWP[4] = {"1/2 BAR", "1 BAR", "2 BARS", "4 BARS"};
    uint32_t v = pv[p], x;
    char *q;
    s[0] = 0;
    switch (PV[p].kind) {
    case K_PCT: pv_put_u(s, v); break;
    case K_FILT:
        x = v * 55u / 100u;
        if (x > (uint32_t)PK_LPF_MAX) { pv_put(s, "OPEN"); break; }
        x = PK_LPF_HZ[x];
        if (x >= 1000u) { q = pv_put_u(s, x / 1000u); *q++ = '.'; *q++ = (char)('0' + x % 1000u / 100u); pv_put(q, "K"); }
        else pv_put_u(s, x);
        break;
    case K_GATE: if (v > 90u) pv_put(s, "OFF"); else pv_put_u(s, v); break;
    case K_STR:
        if (!v) { pv_put(s, "OFF"); break; }
        x = pv_stretch(v) * 10u / 256u;
        q = pv_put(s, "x"); q = pv_put_u(q, x / 10u); *q++ = '.'; *q++ = (char)('0' + x % 10u); *q = 0;
        break;
    case K_LOFI: pv_put(s, LOFI[v % 3u]); break;
    case K_SLICES: pv_put(s, SLC[v % 5u]); break;
    case K_TLEN: pv_put(s, TLEN[v % 5u]); break;
    case K_SPEED: pv_put(s, SPD[v & 3u]); break;
    case K_ETIME: pv_put(s, ETM[v & 3u]); break;
    case K_SWEEP: pv_put(s, SWP[v & 3u]); break;
    case K_STEP: pv_put_u(s, v + 1u); break;
    case K_SSLICE: case K_SLEN: if (v) pv_put_u(s, v); else pv_put(s, "--"); break;
    case K_ONOFF: pv_put(s, v ? "ON" : "OFF"); break;
    case K_DIR: pv_put(s, v ? "REV" : "FWD"); break;
    case K_SYNC: pv_put(s, v ? "INT" : "AUTO"); break;
    case K_CH: if (v) pv_put_u(s, v); else pv_put(s, "OMNI"); break;
    case K_MUTE: pv_put(s, v ? "KEYS" : "ON"); break;
    default: break;
    }
}

/* ---- scenes: a break, a tempo, the knobs of the first pages and a sequence. Eight of them, a blob each */
#define SC_VER 1u
typedef struct { uint8_t ver, brk_no, tempo, seq_len, v[P_SCENE], seq[64]; } pv_scene_t;
static pv_scene_t ui_sc[8];
#define SET_VER 1u
static struct { uint8_t ver, scene, ch, sync_int, midi_out, pad[3]; } ui_set = {SET_VER, 0, 0, 0, 0, {0, 0, 0}};

static void pv_scene_factory(uint32_t i, pv_scene_t *s)
{
    static const uint8_t F[8][2] = {{0, 165}, {1, 92}, {2, 172}, {3, 128}, {0, 140}, {1, 110}, {2, 172}, {3, 150}};
    static const uint8_t SEQ8[16] = {0, 0, 2, 3, 4, 4, 6, 3, 8, 0, 10, 11, 12, 13, 12, 15};
    uint32_t k;
    i &= 7u;
    s->ver = SC_VER; s->brk_no = F[i][0]; s->tempo = F[i][1]; s->seq_len = 0;
    for (k = 0; k < P_SCENE; k++) s->v[k] = PV[k].def;
    for (k = 0; k < 64u; k++) s->seq[k] = 255;
    switch (i) {
    case 1: s->v[P_FILTER] = 80; s->v[P_TWEAR] = 35; s->v[P_ECHO] = 70; s->v[P_ETIME] = 3; break;
    case 2: s->v[P_GATEPROB] = 10; s->v[P_JUMP] = 12; s->v[P_RETRIG] = 18; s->v[P_REVERSE] = 5; break;
    case 3: s->v[P_LOFI] = 0; s->v[P_GATE] = 70; s->v[P_RETRIG] = 8; break;
    case 4: s->v[P_VOLUME] = 85; s->v[P_FILTER] = 72; s->v[P_JUMP] = 6; s->v[P_RETRIG] = 10; break;
    case 5: s->v[P_LOFI] = 2; s->v[P_GATEPROB] = 15; s->v[P_JUMP] = 10; s->v[P_RETRIG] = 14; s->v[P_REVERSE] = 8;
            s->v[P_TUNNEL] = 25; s->v[P_TLEN] = 2; break;
    case 6: s->v[P_SLICES] = 4; s->v[P_FILTER] = 90; break;
    case 7: for (k = 0; k < 16u; k++) s->seq[k] = SEQ8[k];
            s->seq_len = 16; s->v[P_SEQLEN] = 16; s->v[P_SEQPLAY] = 1; break;
    default: break;
    }
}

static void pv_scene_apply(uint32_t i)           /* scene i as it was kept */
{
    const pv_scene_t *s;
    uint32_t k;
    i &= 7u;
    s = &ui_sc[i];
    ui_scene = i;
    ui_brk = s->brk_no % PK_NBRK;
    clk_tempo = s->tempo < 40u ? 40u : s->tempo > 240u ? 240u : s->tempo;
    for (k = 0; k < P_SCENE; k++) pv[k] = s->v[k] > PV[k].max ? PV[k].def : s->v[k];
    pk_seq_len = 0;
    for (k = 0; k < 64u; k++) pk_seq[k] = s->seq[k];
    pk_seq_len = s->seq_len > 64u ? 0u : s->seq_len;
    pv[P_SEQLEN] = (uint8_t)pk_seq_len; pv[P_SEQSTEP] = 0; pv[P_SEQSLICE] = (uint8_t)pv_seq_get(0);
    ui_edited = 0;
    pk_push();
}

static void pv_scene_keep(void)                  /* SAVE held: the scene is as things stand now */
{
    pv_scene_t *s = &ui_sc[ui_scene & 7u];
    uint32_t k;
    s->ver = SC_VER; s->brk_no = (uint8_t)ui_brk; s->tempo = (uint8_t)clk_tempo; s->seq_len = (uint8_t)pk_seq_len;
    for (k = 0; k < P_SCENE; k++) s->v[k] = pv[k];
    s->v[P_SEQSTEP] = 0; s->v[P_SEQSLICE] = 0;
    for (k = 0; k < 64u; k++) s->seq[k] = pk_seq[k];
    ui_store |= 1u << (ui_scene & 7u);
    ui_edited = 0;
    pv_toast_n("SCENE ", ui_scene + 1u, clk_run ? " KEPT - STOP TO STORE" : " KEPT");
}

static void pv_scene_go(uint32_t i)              /* PRESETS, a program change */
{
    pv_scene_apply(i);
    ui_set.scene = (uint8_t)ui_scene;
    ui_set_dirty = 1; ui_set_t = fm1_ms;
}

static void pv_load(void)                        /* power-on: what the flash holds, else the factory's */
{
    uint32_t i;
    for (i = 0; i < 8u; i++) {
        if (blob_load(i, &ui_sc[i], sizeof ui_sc[i]) || ui_sc[i].ver != SC_VER) pv_scene_factory(i, &ui_sc[i]);
    }
    if (settings_load(&ui_set, sizeof ui_set) || ui_set.ver != SET_VER) {
        ui_set.ver = SET_VER; ui_set.scene = 0; ui_set.ch = 0; ui_set.sync_int = 0; ui_set.midi_out = 0;
    }
    if (ui_set.scene > 7u) ui_set.scene = 0;
    if (ui_set.ch > 16u) ui_set.ch = 0;
    pv[P_SYNC] = ui_set.sync_int & 1u; pv[P_MIDICH] = ui_set.ch; pv[P_MIDIOUT] = ui_set.midi_out & 1u;
    midi_ch = ui_set.ch;
    clock_set_sync(pv[P_SYNC]);
}

static void pv_store(void)                       /* each pass: to flash what waits for it, when nothing can hear it */
{
    uint32_t i;
    if (clk_run || pk_st_quiet < 60u) return;    /* (an erase stalls the sound for 50 ms: stopped, and silent for 0.35 s) */
    for (i = 0; i < 8u; i++)
        if (ui_store >> i & 1u) {
            ui_store &= ~(1u << i);
            if (blob_save(i, &ui_sc[i], sizeof ui_sc[i])) pv_toast("COULD NOT STORE THE SCENE");
            else pv_toast_n("SCENE ", i + 1u, " STORED");
            return;
        }
    if (ui_set_dirty && fm1_ms - ui_set_t > 2000u) {
        ui_set.ver = SET_VER; ui_set.scene = (uint8_t)ui_scene; ui_set.ch = pv[P_MIDICH]; ui_set.sync_int = pv[P_SYNC];
        ui_set.midi_out = pv[P_MIDIOUT];
        settings_save(&ui_set, sizeof ui_set);
        ui_set_dirty = 0;
    }
}

/* ---- the effects, as the panel and MIDI hold them */
static uint32_t ufx_hold[3];                     /* held: by a key, by OCT- / OCT+, over MIDI (bit = FX_...) */
static uint32_t ufx_latch, ufx_cand;             /* latched; pressed with FX held (a short press will latch) */
static uint32_t ufx_t[FX_COUNT], ufx_ord[FX_COUNT], ufx_count;

static uint32_t ufx_on(void) { return ufx_hold[0] | ufx_hold[1] | ufx_hold[2] | ufx_latch; }

static void ufx_down(uint32_t id, uint32_t can_latch, uint32_t who)
{
    uint32_t bit;
    if (id >= FX_COUNT) return;
    bit = 1u << id;
    if (ufx_latch & bit) { ufx_latch &= ~bit; return; }   /* latched: this press lets it go */
    ufx_hold[who] |= bit;
    ufx_t[id] = fm1_ms; ufx_ord[id] = ++ufx_count;
    if (can_latch) ufx_cand |= bit; else ufx_cand &= ~bit;
}
static void ufx_up(uint32_t id, uint32_t who)
{
    uint32_t bit;
    if (id >= FX_COUNT) return;
    bit = 1u << id;
    if (!(ufx_hold[who] & bit)) return;
    ufx_hold[who] &= ~bit;
    if ((ufx_cand & bit) && fm1_ms - ufx_t[id] < 350u) ufx_latch |= bit;
    ufx_cand &= ~bit;
}
static void ufx_push(void)                       /* each pass: to the interrupt. Of the time effects the one pressed last leads */
{
    uint32_t on = ufx_on(), i, best = 0;
    int32_t src = -1;
    for (i = FX_LOOP4; i <= FX_DOUBLE; i++)
        if (i != FX_STUTTER && (on >> i & 1u) && ufx_ord[i] >= best) { best = ufx_ord[i]; src = (int32_t)i; }
    fx_bits = on;
    fx_src = src;
    pk_stutter = on >> FX_STUTTER & 1u;
}

/* ---- slices and the sequence */
static uint32_t ui_seq_keys, ui_seq_fresh, ui_seq_was, ui_seq_t, ui_fx_keys, ui_fx_was, ui_fx_t;

static void pv_slice(uint32_t s, uint32_t on, uint32_t who)   /* a slice key (who: 0 the panel, 1 MIDI) */
{
    s &= 15u;
    if (on) {
        ui_held[who] |= 1u << s;
        pk_tap_req = (((pk_tap_req >> 8) + 1u) << 8) | s;
    } else ui_held[who] &= ~(1u << s);
    pk_held = ui_held[0] | ui_held[1];
}

static void pv_seq_enter(uint32_t v)             /* SEQ held, a key: the next step (v: a slice, 255: as the break goes) */
{
    uint32_t n;
    if (ui_seq_fresh) {                          /* the first key since SEQ went down: a new sequence */
        ui_seq_fresh = 0;
        pk_seq_len = 0;
        for (n = 0; n < 64u; n++) pk_seq[n] = 255;
    }
    n = pk_seq_len;
    if (n < 64u) { pk_seq[n] = (uint8_t)v; pk_seq_len = n + 1u; }
    pv[P_SEQLEN] = (uint8_t)pk_seq_len;
    pv[P_SEQSTEP] = (uint8_t)(pk_seq_len ? pk_seq_len - 1u : 0u);
    pv[P_SEQSLICE] = (uint8_t)pv_seq_get(pv[P_SEQSTEP]);
    ui_seq_keys++;
    ui_edited = 1;
}

/* ---- MIDI in */
static uint32_t ui_mnote[4];                     /* notes that are on (a note off for one that is not does nothing) */
static void pv_midi_note(uint32_t on, uint32_t note, uint32_t vel)
{
    uint32_t bit, *w, r;
    (void)vel;
    if (note > 127u) return;
    bit = 1u << (note & 31u); w = &ui_mnote[note >> 5 & 3u];
    if (on) { if (*w & bit) return; *w |= bit; }
    else { if (!(*w & bit)) return; *w &= ~bit; }
    if (note >= 36u && note < 52u) pv_slice(note - 36u, on, 1);
    else if (note >= 53u && note < 80u) {        /* the panel's keys, where they are on any keyboard */
        r = ui_role[note - 53u];
        if (r < 16u) pv_slice(r, on, 1);
        else if (on) ufx_down(r - 16u, 0, 2);
        else ufx_up(r - 16u, 2);
    }
}
static void pv_midi_cc(uint32_t n, uint32_t v)   /* CC 20..45: the knobs of the scene, in order */
{
    uint32_t p;
    if (n < 20u || n >= 20u + P_SCENE) return;
    p = n - 20u;
    if (p == P_SEQSTEP || p == P_SEQSLICE) return;
    pv_set(p, ((v & 127u) * PV[p].max + 63u) / 127u);
}
static void pv_midi_prog(uint32_t n) { pv_scene_go(n & 7u); }
static void pv_midi_panic(void)
{
    ui_held[1] = 0; ufx_hold[2] = 0;
    ui_mnote[0] = ui_mnote[1] = ui_mnote[2] = ui_mnote[3] = 0;
    pk_held = ui_held[0];
}
static void pv_backup_stop(void)                 /* a restore from the backup page begins: everything quiet */
{
    pv_midi_panic();
    ufx_hold[0] = ufx_hold[1] = ufx_latch = 0;
    ui_held[0] = 0; pk_held = 0;
    clock_stop();
}

/* ---- the screen. Seven strips, each drawn again only when what it shows has changed, one a pass */
#define COL_DIM RGB(110, 110, 122)
#define COL_TEXT RGB(236, 236, 239)
#define COL_ACC RGB(255, 90, 31)
#define COL_TEAL RGB(46, 196, 182)
#define COL_YEL RGB(255, 210, 63)
#define COL_PINK RGB(255, 61, 127)
#define COL_VIO RGB(140, 124, 255)
#define COL_GRN RGB(79, 208, 107)
#define COL_SKY RGB(92, 200, 255)
#define COL_PANEL RGB(34, 34, 42)
#define COL_LINE RGB(60, 60, 72)
#define COL_WAVE RGB(96, 96, 112)
#define COL_YELD RGB(120, 96, 20)
#define COL_SKYD RGB(36, 84, 112)
static const uint16_t PAGE_COL[PG_N] = {COL_ACC, COL_TEAL, COL_PINK, COL_YEL, COL_VIO, COL_GRN, COL_SKY, COL_SKY};
enum { RG_HEAD, RG_FX, RG_PAGE, RG_CELLS, RG_MSG, RG_TAPE, RG_WAVE, RG_N };
static uint32_t ui_sig[RG_N], ui_wave_t, ui_tape_t;

static uint32_t pv_mix(uint32_t h, uint32_t v) { return (h ^ v) * 16777619u; }

static void pv_draw_head(void)                   /* the scene, the break, the tempo, the transport */
{
    char s[24], *p;
    int32_t i;
    cv_begin(240, 18, C_BLACK);
    cv_rect(2, 1, 16, 16, COL_ACC);
    s[0] = (char)('1' + (ui_scene & 7u)); s[1] = 0;
    cv_text(2 + (16 - text_w(&FONT_S, s)) / 2, 1, &FONT_S, s, C_BLACK);
    p = pv_put(s, PK_BRK_NAME[ui_brk % PK_NBRK]);
    if (ui_edited) pv_put(p, " *");
    cv_text(26, 1, &FONT_S, s, COL_TEXT);
    p = pv_put_u(s, (clock_bpm10() + 5u) / 10u);
    pv_put(p, clk_ext() ? " EXT" : " BPM");
    cv_text(220 - text_w(&FONT_S, s), 1, &FONT_S, s, clk_run ? COL_TEXT : COL_DIM);
    if (clk_run) { for (i = 0; i < 6; i++) cv_rect(227 + i, 3 + i, 1, 12 - 2 * i, COL_GRN); }
    else cv_rect(227, 4, 9, 9, COL_DIM);
    cv_blit(0, 0);
}

static void pv_draw_wave(void)                   /* the break: its 224 columns, the slice that plays, where the head is */
{
    uint32_t bk = (pk_st_run ? pk_st_slot : ui_brk) % PK_NBRK, beats = pk_st_beats ? pk_st_beats : 16u;
    uint32_t live = pk_st_run ? pk_st_heard : pk_st_shot, beat = pk_st_beat, c;
    uint32_t c0 = beat * PK_COLS / beats, c1 = (beat + 1u) * PK_COLS / beats;
    uint32_t head = pk_st_len ? (pk_st_frame % pk_st_len) * PK_COLS / pk_st_len : 0u;
    const uint8_t *ov = &PK_OV[bk * PK_COLS * 2u];
    cv_begin(240, 64, C_BLACK);
    for (c = 0; c < PK_COLS; c++) {
        int32_t lo = ov[2u * c], hi = ov[2u * c + 1u];
        cv_rect(8 + (int32_t)c, 31 - hi, 1, hi + lo + 1, live && c >= c0 && c < c1 ? PAGE_COL[ui_page % PG_N] : COL_WAVE);
    }
    for (c = 0; c <= 16u; c++) cv_rect(8 + (int32_t)c * 14, 61, 1, 3, COL_LINE);
    if (pk_st_run || pk_st_shot) cv_rect(8 + (int32_t)head, 2, 1, 58, C_WHITE);
    cv_blit(0, 20);
}

static void pv_draw_seq(void)                    /* the SEQ page: 64 steps, four rows of sixteen */
{
    uint32_t len = pk_seq_len, i, cur = pv[P_SEQSTEP];
    uint32_t on = pk_st_run && pv[P_SEQPLAY] && len, at = on ? pk_st_e8 % len : 64u;
    cv_begin(240, 64, C_BLACK);
    for (i = 0; i < 64u; i++) {
        int32_t x = 8 + (int32_t)(i & 15u) * 14, y = (int32_t)(i >> 4) * 16;
        uint32_t v = pk_seq[i];
        if (i < len) {
            cv_rect(x, y, 13, 15, COL_PANEL);
            if (v < 32u) {
                int32_t h = 3 + (int32_t)v * 10 / 31;
                cv_rect(x + 2, y + 14 - h, 9, h, i == at ? C_WHITE : COL_GRN);
            } else cv_rect(x + 5, y + 7, 3, 2, i == at ? C_WHITE : COL_DIM);
        } else cv_rect(x + 6, y + 7, 1, 1, COL_LINE);
        if (i == cur) {
            cv_rect(x, y, 13, 1, C_WHITE); cv_rect(x, y + 14, 13, 1, C_WHITE);
            cv_rect(x, y, 1, 15, C_WHITE); cv_rect(x + 12, y, 1, 15, C_WHITE);
        }
    }
    cv_blit(0, 20);
}

static void pv_draw_fx(void)                     /* the effects that are on (a latched one in yellow) */
{
    uint32_t on = ufx_on(), i;
    int32_t x = 4;
    cv_begin(240, 16, C_BLACK);
    if (ui_btn >> BTN_FX & 1u) cv_text(4, 0, &FONT_S, "1GATE 2LOW 3HIGH 4CRUSH 5ECHO", COL_VIO);
    else if (!on) cv_text(4, 0, &FONT_S, "BLACK KEYS: EFFECTS", COL_DIM);
    else
        for (i = 0; i < FX_COUNT; i++)
            if (on >> i & 1u) {
                if (x + text_w(&FONT_S, FX_NAME[i]) > 238) break;
                x = cv_text(x, 0, &FONT_S, FX_NAME[i], ufx_latch >> i & 1u ? COL_YEL : COL_TEXT) + 10;
            }
    cv_blit(0, 86);
}

static void pv_draw_page(void)                   /* the page's name, and what stands */
{
    uint16_t col = PAGE_COL[ui_page % PG_N];
    int32_t x = 236;
    cv_begin(240, 18, C_BLACK);
    cv_text(4, 0, &FONT_S, PAGE_NAME[ui_page % PG_N], col);
    if (pk_mute) { x -= text_w(&FONT_S, "KEYS ONLY"); cv_text(x, 0, &FONT_S, "KEYS ONLY", COL_YEL); x -= 12; }
    if (pv[P_SEQPLAY] && pk_seq_len) { x -= text_w(&FONT_S, "SEQ"); cv_text(x, 0, &FONT_S, "SEQ", COL_GRN); }
    cv_rect(0, 17, 240, 1, col);
    cv_blit(0, 104);
}

static void pv_draw_cells(uint32_t hot)          /* the four knobs of the page: name, value, a bar */
{
    uint32_t i;
    cv_begin(240, 56, C_BLACK);
    for (i = 0; i < 4u; i++) {
        uint32_t p = (ui_page % PG_N) * 4u + i;
        int32_t x = (int32_t)i * 60 + 4;
        char s[16];
        if (PV[p].kind == K_NONE) continue;
        cv_text(x, 2, &FONT_S, PV[p].name, COL_DIM);
        pv_value(s, p);
        cv_text(x, 21, &FONT_S, s, p == hot ? C_WHITE : COL_TEXT);
        cv_rect(x, 44, 52, 5, COL_LINE);
        cv_rect(x, 44, (int32_t)((uint32_t)pv[p] * 52u / PV[p].max), 5, PAGE_COL[ui_page % PG_N]);
    }
    cv_blit(0, 126);
}

static void pv_draw_tape(void)                   /* the loop and where it is; below it, what the listening tape has heard */
{
    uint32_t has = tp_st_has, fill = tp_st_fill > 240u ? 240u : tp_st_fill, pos = tp_st_pos > 239u ? 239u : tp_st_pos;
    cv_begin(240, 16, C_BLACK);
    cv_text(4, 0, &FONT_S, "TAPE", has ? COL_YEL : COL_DIM);
    cv_rect(44, 2, 192, 5, has ? COL_YELD : COL_PANEL);
    cv_rect(44, 9, 192, 5, COL_PANEL);
    cv_rect(44, 9, (int32_t)(fill * 192u / 240u), 5, fill >= 240u ? COL_SKY : COL_SKYD);
    if (has) cv_rect(44 + (int32_t)(pos * 190u / 239u), 1, 2, 7, C_WHITE);
    cv_blit(0, 188);
}

static void pv_draw(void)
{
    uint32_t sig, i, pg = ui_page % PG_N, hot;
    if (ui_redraw) {                             /* everything again (power-on, a new FM-1 Mirror viewer) */
        ui_redraw = 0;
        lcd_fill(0, 0, 240, 240, C_BLACK);
        ui_force = (1u << RG_N) - 1u;
    }
    sig = ui_scene | ui_brk << 4 | ui_edited << 8 | clk_run << 9 | (uint32_t)clk_ext() << 10 | ((clock_bpm10() + 5u) / 10u) << 12;
    if (sig != ui_sig[RG_HEAD] || (ui_force >> RG_HEAD & 1u)) {
        ui_sig[RG_HEAD] = sig; ui_force &= ~(1u << RG_HEAD);
        pv_draw_head();
        return;
    }
    sig = pv_mix(pv_mix(ufx_on(), ufx_latch), ui_btn >> BTN_FX & 1u);
    if (sig != ui_sig[RG_FX] || (ui_force >> RG_FX & 1u)) {
        ui_sig[RG_FX] = sig; ui_force &= ~(1u << RG_FX);
        pv_draw_fx();
        return;
    }
    sig = pg | (uint32_t)(pk_mute != 0) << 4 | (uint32_t)(pv[P_SEQPLAY] && pk_seq_len) << 5;
    if (sig != ui_sig[RG_PAGE] || (ui_force >> RG_PAGE & 1u)) {
        ui_sig[RG_PAGE] = sig; ui_force &= ~(1u << RG_PAGE);
        pv_draw_page();
        return;
    }
    hot = ui_touch < P_N && fm1_ms - ui_touch_t < 1200u ? ui_touch : 255u;
    sig = pv_mix(pg, hot);
    for (i = 0; i < 4u; i++) sig = pv_mix(sig, pv[pg * 4u + i]);
    if (sig != ui_sig[RG_CELLS] || (ui_force >> RG_CELLS & 1u)) {
        ui_sig[RG_CELLS] = sig; ui_force &= ~(1u << RG_CELLS);
        pv_draw_cells(hot);
        return;
    }
    if (ui_toast_on && fm1_ms - ui_toast_t > ui_toast_len) ui_toast_on = 0;
    sig = ui_toast_on ? ui_toast_gen : (1u << 30) + pg;
    if (sig != ui_sig[RG_MSG] || (ui_force >> RG_MSG & 1u)) {
        ui_sig[RG_MSG] = sig; ui_force &= ~(1u << RG_MSG);
        draw_text_box(0, 212, 240, &FONT_S, ui_toast_on ? ui_toast : PAGE_HINT[pg], ui_toast_on ? COL_TEXT : COL_DIM, 1);
        return;
    }
    if (fm1_ms - ui_tape_t >= 50u || (ui_force >> RG_TAPE & 1u)) {
        sig = tp_st_has | (tp_st_pos * 190u / 239u) << 2 | (tp_st_fill * 192u / 240u) << 12;
        if (sig != ui_sig[RG_TAPE] || (ui_force >> RG_TAPE & 1u)) {
            ui_sig[RG_TAPE] = sig; ui_force &= ~(1u << RG_TAPE);
            ui_tape_t = fm1_ms;
            pv_draw_tape();
            return;
        }
    }
    if (fm1_ms - ui_wave_t >= 40u || (ui_force >> RG_WAVE & 1u)) {
        if (pg == PG_SEQ) {
            sig = pv_mix(pk_seq_len + 77u, pv[P_SEQSTEP]);
            sig = pv_mix(sig, pk_st_run && pv[P_SEQPLAY] && pk_seq_len ? pk_st_e8 % pk_seq_len : 64u);
            for (i = 0; i < 64u; i++) sig = pv_mix(sig, pk_seq[i]);
        } else {
            sig = pv_mix(pk_st_run ? pk_st_slot : ui_brk, pk_st_beats);
            sig = pv_mix(sig, pk_st_beat | pk_st_run << 8 | pk_st_shot << 9 | pk_st_heard << 10 | pg << 12);
            sig = pv_mix(sig, pk_st_len ? (pk_st_frame % pk_st_len) * PK_COLS / pk_st_len : 0u);
        }
        if (sig != ui_sig[RG_WAVE] || (ui_force >> RG_WAVE & 1u)) {
            ui_sig[RG_WAVE] = sig; ui_force &= ~(1u << RG_WAVE);
            ui_wave_t = fm1_ms;
            if (pg == PG_SEQ) pv_draw_seq(); else pv_draw_wave();
        }
    }
}

/* ---- the lights */
static void pv_leds(void)
{
    static uint32_t beat_seen, beat_t;
    uint32_t k, on = ufx_on(), fxh = ui_btn >> BTN_FX & 1u, held = ui_held[0] | ui_held[1];
    uint32_t live = pk_st_run ? pk_st_heard : pk_st_shot, cur = pk_st_beat % 16u, ready = tp_st_fill >= 240u;
    for (k = 0; k < 27u; k++) {
        uint32_t r = ui_role[k], lit, glow = 0;
        if (r < 16u) {
            if (fxh) { lit = r < 5u && (on >> (FX_GATE + r) & 1u); glow = r < 5u; }   /* FX held: the five tone effects */
            else lit = (held >> r & 1u) || (live && r == cur);
        } else { lit = on >> (r - 16u) & 1u; glow = 1; }
        fm1_led_key(KEY_LED(k), (int)lit);
        fm1_led_key_glow(KEY_LED(k), (int)(glow && !lit));
    }
    fm1_led_key(BTN_OCT_DOWN, (int)(on >> FX_LOWPASS & 1u));
    fm1_led_key(BTN_OCT_UP, (int)(on >> FX_HIPASS & 1u));
    fm1_led_key(BTN_EDIT, ui_page == PG_BREAK);
    fm1_led_key(BTN_ENV, ui_page == PG_TONE);
    fm1_led_key(BTN_LFO, ui_page == PG_CHAOS);
    fm1_led_key(BTN_ARP, ui_page == PG_TAPE);
    fm1_led_key(BTN_FX, ui_page == PG_FX || fxh);
    fm1_led_key(BTN_SEQ, ui_page == PG_SEQ);
    fm1_led_key(BTN_GLO, ui_page == PG_SETUP || ui_page == PG_SETUP2);
    fm1_led_key(BTN_SAVE, ui_store != 0u);
    /* REC: lit with a loop on the tape (blinking until the next layer can be kept); without one it glows when it can keep one */
    fm1_led_key(BTN_REC, (int)(tp_st_has && (ready || !clk_run || (fm1_ms >> 8 & 1u))));
    fm1_led_key_glow(BTN_REC, (int)(!tp_st_has && ready));
    if (clk_ui_beat != beat_seen) { beat_seen = clk_ui_beat; beat_t = fm1_ms; }
    fm1_led_key(BTN_PLAY, clk_run && fm1_ms - beat_t > 90u);   /* PLAY: out for a moment on each beat */
}

/* ---- the panel */
static void pv_buttons(void)
{
    static uint32_t save_t, save_arm, home_t, home_arm;
    uint32_t rel, b = fm1_input_edges(&rel), sv, fxh;
    sv = (ui_btn | b) >> BTN_SAVE & 1u;          /* SAVE is held: REC and SELECT mean something else */
    fxh = (ui_btn | b) >> BTN_FX & 1u;
    ui_btn = (ui_btn | b) & ~rel;
    if (b & (1u << BTN_PLAY)) clock_toggle();
    if (b & (1u << BTN_SAVE)) { save_t = fm1_ms; save_arm = 1; }
    if (b & (1u << BTN_REC)) {
        if (sv) {                                /* SAVE + REC: the tape is empty, the break is back */
            tp_cmd = (((tp_cmd >> 8) + 1u) << 8) | 2u;
            pk_mute = 0;
            save_arm = 0;
            pv_toast("TAPE WIPED");
        } else if (!clk_run) pv_toast("PRESS PLAY FIRST");
        else tp_cmd = (((tp_cmd >> 8) + 1u) << 8) | 1u;
    }
    if (b & (1u << BTN_SEL)) {
        if (sv) { clk_tempo = PK_BRK_BPM[ui_brk % PK_NBRK]; save_arm = 0; pv_toast("THE BREAK'S OWN TEMPO"); }
        else clock_tap();
        ui_edited = 1;
    }
    if (save_arm && (ui_btn >> BTN_SAVE & 1u) && fm1_ms - save_t >= 700u) { save_arm = 0; pv_scene_keep(); }
    if (rel & (1u << BTN_SAVE)) save_arm = 0;
    if (b & (1u << BTN_HOME)) { ui_page = PG_BREAK; home_t = fm1_ms; home_arm = 1; }
    if (home_arm && (ui_btn >> BTN_HOME & 1u) && fm1_ms - home_t >= 700u) {   /* HOME held: a clean slate */
        home_arm = 0;
        pv_scene_apply(ui_scene);
        ufx_latch = 0;
        pv_toast_n("SCENE ", ui_scene + 1u, " AS IT WAS KEPT");
    }
    if (rel & (1u << BTN_HOME)) home_arm = 0;
    if (b & (1u << BTN_EDIT)) ui_page = PG_BREAK;
    if (b & (1u << BTN_ENV)) ui_page = PG_TONE;
    if (b & (1u << BTN_LFO)) ui_page = PG_CHAOS;
    if (b & (1u << BTN_ARP)) {
        if (ui_page == PG_TAPE) {                /* again: the break on / keys only */
            pk_mute = !pk_mute;
            pv_toast(pk_mute ? "BREAK: KEYS ONLY" : "BREAK: ON");
        } else ui_page = PG_TAPE;
    }
    if (b & (1u << BTN_FX)) { ui_fx_was = ui_page == PG_FX; ui_page = PG_FX; ui_fx_keys = 0; ui_fx_t = fm1_ms; }
    if (rel & (1u << BTN_FX)) {
        if (ui_fx_was && !ui_fx_keys && fm1_ms - ui_fx_t < 400u && ufx_latch) { ufx_latch = 0; pv_toast("ALL LATCHES OFF"); }
    }
    if (b & (1u << BTN_SEQ)) { ui_seq_was = ui_page == PG_SEQ; ui_page = PG_SEQ; ui_seq_keys = 0; ui_seq_fresh = 1; ui_seq_t = fm1_ms; }
    if (rel & (1u << BTN_SEQ)) {
        if (ui_seq_keys) { pv_set(P_SEQPLAY, 1); pv_toast_n("A SEQUENCE OF ", pk_seq_len, pk_seq_len == 1u ? " STEP" : " STEPS"); }
        else if (ui_seq_was && fm1_ms - ui_seq_t < 400u) {
            pv_set(P_SEQPLAY, !pv[P_SEQPLAY]);
            pv_toast(!pk_seq_len ? "NO SEQUENCE YET" : pv[P_SEQPLAY] ? "SEQUENCE ON" : "SEQUENCE OFF");
        }
        ui_seq_fresh = 0;
    }
    if (b & (1u << BTN_GLO)) ui_page = ui_page == PG_SETUP ? PG_SETUP2 : PG_SETUP;
    if (b & (1u << BTN_OCT_DOWN)) { ufx_down(FX_LOWPASS, fxh, 1); if (fxh) ui_fx_keys++; }
    if (rel & (1u << BTN_OCT_DOWN)) ufx_up(FX_LOWPASS, 1);
    if (b & (1u << BTN_OCT_UP)) { ufx_down(FX_HIPASS, fxh, 1); if (fxh) ui_fx_keys++; }
    if (rel & (1u << BTN_OCT_UP)) ufx_up(FX_HIPASS, 1);
}

static void pv_keys(void)
{
    static uint32_t prev;
    static uint8_t fn[27];                       /* what a held key is doing: 0 nothing, 1 + slice, 64 + effect */
    uint32_t keys = fm1_in.notes & 0x7FFFFFFu, down = keys & ~prev, up = prev & ~keys, k;
    uint32_t fxh = ui_btn >> BTN_FX & 1u, seqh = ui_btn >> BTN_SEQ & 1u;
    prev = keys;
    for (k = 0; k < 27u; k++) {
        uint32_t r = ui_role[k];
        if (up >> k & 1u) {
            if (fn[k] >= 64u) ufx_up(fn[k] - 64u, 0);
            else if (fn[k]) pv_slice(fn[k] - 1u, 0, 0);
            fn[k] = 0;
        }
        if (!(down >> k & 1u)) continue;
        if (seqh) {                              /* SEQ held: a step (and you hear it) */
            pv_seq_enter(r < 16u ? r : 255u);
            if (r < 16u) pk_tap_req = (((pk_tap_req >> 8) + 1u) << 8) | r;
        } else if (r < 16u && fxh && r < 5u) {   /* FX + white 1..5: the tone effects */
            ufx_down(FX_GATE + r, 1, 0);
            fn[k] = (uint8_t)(64u + FX_GATE + r);
            ui_fx_keys++;
        } else if (r < 16u) {
            pv_slice(r, 1, 0);
            fn[k] = (uint8_t)(1u + r);
        } else {                                 /* a black key: its time effect */
            ufx_down(r - 16u, fxh, 0);
            fn[k] = (uint8_t)(64u + r - 16u);
            if (fxh) ui_fx_keys++;
        }
    }
}

static int32_t pv_enc(uint32_t id, uint32_t fast)   /* detents; a knob turned fast goes further */
{
    static uint32_t t[8];
    int32_t e = fm1_enc_take(id);
    uint32_t dt;
    if (!e) return 0;
    dt = fm1_ms - t[id & 7u];
    t[id & 7u] = fm1_ms;
    if (fast && (e == 1 || e == -1)) e *= dt < 25u ? 4 : dt < 60u ? 2 : 1;
    return e;
}

static void pv_encoders(void)
{
    int32_t e, v;
    uint32_t i;
    if ((e = pv_enc(ENC_SELECT, 1)) != 0) {      /* the tempo */
        v = (int32_t)clk_tempo + e;
        v = v < 40 ? 40 : v > 240 ? 240 : v;
        if ((uint32_t)v != clk_tempo) { clk_tempo = (uint32_t)v; ui_edited = 1; }
    }
    if ((e = pv_enc(ENC_ALGORITHM, 0)) != 0) {   /* the break */
        v = (int32_t)ui_brk + e;
        v = v < 0 ? 0 : v > (int32_t)PK_NBRK - 1 ? (int32_t)PK_NBRK - 1 : v;
        if ((uint32_t)v != ui_brk) { ui_brk = (uint32_t)v; ui_edited = 1; pk_push(); }
    }
    if ((e = pv_enc(ENC_PRESETS, 0)) != 0) {     /* the scene */
        v = (int32_t)ui_scene + e;
        v = v < 0 ? 0 : v > 7 ? 7 : v;
        if ((uint32_t)v != ui_scene) pv_scene_go((uint32_t)v);
    }
    for (i = 0; i < 4u; i++) {                   /* the four knobs of the page */
        uint32_t p = (ui_page % PG_N) * 4u + i;
        if ((e = pv_enc(ENC_KNOB1 + i, PV[p].max >= 64u)) == 0 || PV[p].kind == K_NONE) continue;
        v = (int32_t)pv[p] + e;
        v = v < 0 ? 0 : v > (int32_t)PV[p].max ? (int32_t)PV[p].max : v;
        if ((uint32_t)v != pv[p]) pv_set(p, (uint32_t)v);
    }
}

static void pv_events(void)                      /* what the interrupt reports; the slices out over MIDI */
{
    static uint32_t kept, miss, gen, note = 255;
    uint32_t v;
    if ((v = tp_st_kept) != kept) {
        kept = v;
        pv_toast(tp_m.vlen ? "KEPT WHAT WAS PLAYED" : "LOOP KEPT - PLAY ON TOP");
    }
    if ((v = tp_st_miss) != miss) { miss = v; pv_toast("NOTHING HEARD YET"); }
    pv[P_MUTE] = pk_mute ? 1u : 0u;
    v = pk_st_gen;
    if (v != gen) {
        gen = v;
        if (pv[P_MIDIOUT]) {
            if (note < 128u) midi_send(0x80u | midi_out_ch(), note, 0);
            note = 36u + pk_st_beat % 16u;
            midi_send(0x90u | midi_out_ch(), note, 100);
        }
    }
    if (note < 128u && (!pv[P_MIDIOUT] || !(pk_st_run || pk_st_shot))) {
        midi_send(0x80u | midi_out_ch(), note, 0);
        note = 255;
    }
}

/* ---- MIDI in, also while the screen draws (LCD_IDLE) */
static uint32_t ui_idle_ok;
static void app_idle(void)
{
    if (ui_idle_ok) midi_poll(1);
}

static void app_main(void)
{
    uint32_t i, w = 0, bk = 0;
    pk_ulaw_init();
    for (i = 0; i < 27u; i++)                    /* key 0 = F3: which keys are black */
        ui_role[i] = (0x54Au >> ((53u + i) % 12u)) & 1u ? (uint8_t)(16u + bk++) : (uint8_t)w++;
    for (i = 0; i < P_N; i++) pv[i] = PV[i].def;
    pv_load();
    pv_scene_apply(ui_set.scene);
    pk_ready = 1;
    pv_toast(APP_NAME " FM-1  v" APP_VER);
    ui_toast_len = 3000;                         /* (this one stays for three seconds) */

    for (;;) {
        if (mirror_poll()) ui_redraw = 1;        /* FM-1 Mirror opened: everything drawn again */
        if (backup_poll()) { platform_poll(); continue; }   /* a restore from the backup page: nothing else runs */
        platform_poll();
        clock_poll();
        pv_buttons();
        pv_keys();
        pv_encoders();
        midi_poll(0);
        ufx_push();
        pv_events();
        pv_leds();
        ui_idle_ok = 1;                          /* the drawing may read MIDI meanwhile */
        pv_draw();
        ui_idle_ok = 0;
        pv_store();
    }
}
