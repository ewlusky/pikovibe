/* SPDX-License-Identifier: GPL-3.0-only */
/* PIKOVIBE FM-1 edition - the tape (it runs in the audio interrupt).
 * Copyright (C) 2026 Evan (ewlusky)
 *
 * The FM-1 has no audio input, so its tape is made of what the FM-1 itself plays. Two tapes of the same length: one
 * plays, the other ALWAYS LISTENS to everything that is heard (the break, the keys, the effects, and the tape that
 * plays), at the place the clock is at. REC keeps what it has heard: the last LENGTH bars become the loop, a seam is
 * closed on it (what is played now fades into what was played a loop before), and the two tapes change places. Do it
 * again and what was played on top of the loop is in the loop: layer on layer, as on a loop pedal, and every pass a
 * little more worn, as on tape.
 *
 * The tape turns with the clock: it is always where the song is, and it follows the tempo the way a tape does
 * (faster = higher). SPEED turns it at half or double speed or backwards, LEVEL is how loud it plays (and so how much
 * of the old stays in the next layer), WEAR takes its top off and makes it wobble.
 *
 * A tape frame is a byte (mu-law) at half the sample rate: 4.8 s a tape, 2 bars from 100 BPM up. */
#pragma once

#define TP_N 106496u                             /* frames a tape */
#define TP_SEAM 441                              /* 20 ms of tape: the seam */
#define TP_EDGE 220                              /* 10 ms: the two ends of a loop that was not played all the way round */
static uint8_t tp_buf[2][TP_N] __attribute__((section(".pool")));

typedef struct { int32_t has, e8, fpe, v0, vlen; } tp_meta;   /* eighths in the loop, frames an eighth (its tempo), and
                                                  * what of it was played: vlen frames from v0 (0: all of it) */
static tp_meta tp_m;
static uint32_t tp_cur;                          /* which of the two plays (the other one listens) */

/* the main loop writes, the interrupt reads */
static volatile uint32_t tp_cmd;                 /* count << 8 | 1: keep what was just played, 2: wipe the tape */
/* the interrupt writes, the main loop reads */
static volatile uint32_t tp_st_has, tp_st_e8, tp_st_pos, tp_st_fill, tp_st_len, tp_st_part, tp_st_kept, tp_st_miss;

static uint32_t tp_cmd_seen;
static int32_t tp_pos, tp_inc, tp_tweak, tp_locked, tp_jump, tp_speed = 2, tp_level = 32768, tp_wear, tp_want = 16;
static int32_t tp_z1, tp_z2, tp_dc, tp_prev, tp_lpk = 32768, tp_wa1, tp_wa2;
static uint32_t tp_wph1, tp_wph2;

static uint32_t sh_spe;                          /* the tempo the listening tape lies on (frames an eighth); 0: it does not listen */
static int32_t sh_e8 = 16, sh_fpe = 4008, sh_L = 64128, sh_fill, sh_idx, sh_v0, sh_ph, sh_last;
static int32_t sh_h[7];
static int32_t tp_grab, tp_gt;

static inline int32_t pk_sin(uint32_t ph)        /* a cycle over 2^32 -> -32767 .. 32767 (a parabola, refined) */
{
    int32_t x = (int32_t)ph >> 16, ax = x < 0 ? -x : x, y, ay;
    y = (x * (32768 - ax)) >> 13;
    ay = y < 0 ? -y : y;
    y += ((((y * ay) >> 15) - y) * 7373) >> 15;
    return pk_clamp(y, -32767, 32767);
}

static inline int32_t tp_rd(const uint8_t *b, int32_t i, int32_t L)
{
    int32_t s, k;
    if (i < 0) i += L; else if (i >= L) i -= L;
    s = pk_ulaw[b[i]];
    if (!tp_m.vlen) return s;
    k = i - tp_m.v0;                             /* a loop with two ends: silence outside, a fade at each */
    if (k < 0) k += L;
    if (k >= tp_m.vlen) return 0;
    if (k < TP_EDGE) s = s * k / TP_EDGE;
    if (tp_m.vlen - k <= TP_EDGE) s = s * (tp_m.vlen - k) / TP_EDGE;
    return s;
}

static int32_t tp_base(uint32_t spe)             /* tape frames an output frame (Q12) at this tempo and SPEED */
{
    int32_t b = (int32_t)((((uint32_t)tp_m.fpe << 12) + spe / 2u) / spe);
    return tp_speed == 0 ? -b : tp_speed == 1 ? b / 2 : tp_speed == 3 ? b * 2 : b;
}

static int32_t tp_target(uint32_t e8)            /* where the tape belongs when eighth e8 begins, Q12 */
{
    uint32_t n = (uint32_t)tp_m.e8, f = (uint32_t)tp_m.fpe, L = n * f, t;
    if (tp_speed == 1) t = (e8 % (2u * n)) * f / 2u;
    else if (tp_speed == 3) t = ((2u * e8) % n) * f;
    else t = (e8 % n) * f;
    if (tp_speed == 0) t = t ? L - t : 0u;
    t = (t << 12) + 6144u;                       /* (the listening tape's filter is three output frames late) */
    if (t >= L << 12) t -= L << 12;
    return (int32_t)t;
}

static inline void sh_put(uint32_t code)         /* the listening tape's head: it writes over what is there */
{
    tp_buf[tp_cur ^ 1u][sh_idx] = (uint8_t)code;
    sh_last = (int32_t)code;
    if (sh_fill < sh_L) sh_fill++;
    if (++sh_idx >= sh_L) sh_idx = 0;
}

static void sh_begin(uint32_t spe, uint32_t e8, uint32_t s8)   /* it begins to listen (again): at this tempo, from here */
{
    sh_spe = spe; sh_fpe = (int32_t)(spe / 2u); sh_e8 = tp_want; sh_L = sh_e8 * sh_fpe;
    sh_idx = (int32_t)((((e8 % (uint32_t)sh_e8) * spe + s8) / 2u) % (uint32_t)sh_L);
    sh_v0 = sh_idx; sh_fill = 0; sh_ph = 0; tp_grab = 0;
}

static void tp_restart(uint32_t spe)             /* PLAY: from the top */
{
    tp_locked = 0; tp_tweak = 0;
    sh_begin(spe, 0, 0);
}

static void tp_freeze(int32_t full)              /* what the listening tape holds is the tape now; the other one listens */
{
    tp_m.has = 1; tp_m.e8 = sh_e8; tp_m.fpe = sh_fpe;
    if (full) { tp_m.v0 = 0; tp_m.vlen = 0; }
    else { tp_m.v0 = sh_v0; tp_m.vlen = sh_fill; }
    tp_cur ^= 1u;
    tp_pos = (sh_idx << 12) + 6144;
    if (tp_pos >= sh_L << 12) tp_pos -= sh_L << 12;
    tp_tweak = 0; tp_inc = tp_base(sh_spe);
    tp_locked = tp_speed == 2;                   /* (at another SPEED its place is another: the next eighth puts it there) */
    tp_jump = 1;
    sh_v0 = sh_idx; sh_fill = 0; tp_grab = 0;
    pk_mute = 1;                                 /* the break is in the loop now: it steps back, the keys play on top */
    tp_st_kept = tp_st_kept + 1u;
}

/* an eighth note begins: the tape is put on the clock again (a hair off: it speeds up or slows down a little, far off:
 * it jumps there), and so is the head of the tape that listens */
static void tp_line(uint32_t e8, uint32_t spe)
{
    if (tp_m.has) {
        int32_t Lq = (tp_m.e8 * tp_m.fpe) << 12, tg = tp_target(e8), err = tg - tp_pos;
        if (err > Lq / 2) err -= Lq; else if (err < -(Lq / 2)) err += Lq;
        if (!tp_locked || err > (600 << 12) || err < -(600 << 12)) { tp_pos = tg; tp_jump = 1; tp_locked = 1; err = 0; }
        tp_tweak = err / (int32_t)spe;
        tp_inc = tp_base(spe) + tp_tweak;
    }
    if (sh_spe) {
        int32_t want = (int32_t)(e8 % (uint32_t)sh_e8) * sh_fpe, d = want - sh_idx;
        if (d > sh_L / 2) d -= sh_L; else if (d < -(sh_L / 2)) d += sh_L;
        if (d > 0 && d <= 64) { while (d--) sh_put((uint32_t)sh_last); }   /* (a clock from outside is never quite even: a small gap is held) */
        else if (d) {
            if (d < -64 || d > 64) { sh_fill = 0; sh_v0 = want; tp_grab = 0; }   /* a jump in the song: what was heard is not on this tape */
            sh_idx = want;
        }
    }
}

/* once a block: the knobs, REC and the wipe, what the screen shows. run: the transport runs (the tape turns) */
static void tp_prepare(uint32_t spe, int32_t run, uint32_t e8, uint32_t s8)
{
    static const uint8_t LEN[5] = {2, 4, 8, 16, 32};
    int32_t want = LEN[pk_clamp(pkp[PP_TAPE_LEN], 0, 4)], wear = pk_clamp(pkp[PP_TAPE_WEAR], 0, 100), sp = pkp[PP_TAPE_SPEED] & 3;
    uint32_t c = tp_cmd;
    while (want > 1 && (uint32_t)want * (spe / 2u) > TP_N) want >>= 1;   /* (a slow tempo: as many bars as the tape holds) */
    tp_want = want;
    tp_level = pk_clamp(pkp[PP_TAPE_LEVEL], 0, 32768);
    if (sp != tp_speed) { tp_speed = sp; tp_locked = 0; }
    tp_wear = wear; tp_lpk = 32768 - wear * 199; tp_wa1 = wear * wear * 8; tp_wa2 = wear * wear / 3;
    if (tp_m.has) tp_inc = tp_base(spe) + tp_tweak;
    if (!run) { sh_spe = 0; tp_grab = 0; tp_locked = 0; }
    else if (sh_spe != spe || sh_e8 != want) sh_begin(spe, e8, s8);   /* another tempo or LENGTH: what was heard does not lie on this tape */
    if (c != tp_cmd_seen) {
        tp_cmd_seen = c;
        if ((c & 255u) == 2u) { tp_m.has = 0; tp_grab = 0; }
        else if ((c & 255u) == 1u) {
            if (!run || !sh_spe || tp_grab) tp_st_miss = tp_st_miss + 1u;
            else if (sh_fill >= sh_L) { tp_grab = 1; tp_gt = 0; }   /* all the way round: the head closes the seam ... */
            else if (sh_fill >= sh_fpe) tp_freeze(0);               /* ... or what there is, with its two ends */
            else tp_st_miss = tp_st_miss + 1u;
        }
    }
    tp_st_has = (uint32_t)tp_m.has; tp_st_e8 = (uint32_t)tp_m.e8; tp_st_part = tp_m.vlen != 0;
    tp_st_pos = tp_m.has ? (uint32_t)(tp_pos >> 12) * 240u / (uint32_t)(tp_m.e8 * tp_m.fpe) : 0u;
    tp_st_fill = sh_spe ? (uint32_t)sh_fill * 240u / (uint32_t)sh_L : 0u;
    tp_st_len = (uint32_t)want;
}

static inline int32_t tp_play(void)              /* one frame of the tape */
{
    const uint8_t *b = tp_buf[tp_cur];
    int32_t L = tp_m.e8 * tp_m.fpe, Lq = L << 12, p = tp_pos, i, f, s0, s1, s2, s3, c1, c2, c3, y;
    if (tp_wa1 >= 200) {                         /* WEAR: wow and flutter */
        p += ((pk_sin(tp_wph1) >> 3) * tp_wa1 + (pk_sin(tp_wph2) >> 3) * tp_wa2) >> 12;
        tp_wph1 += 68174u; tp_wph2 += 613566u;   /* 0.7 Hz, 6.3 Hz */
        if (p >= Lq) p -= Lq; else if (p < 0) p += Lq;
    }
    i = p >> 12; f = (p >> 1) & 2047;            /* between four frames: a cubic through them */
    s0 = tp_rd(b, i - 1, L); s1 = tp_rd(b, i, L); s2 = tp_rd(b, i + 1, L); s3 = tp_rd(b, i + 2, L);
    c1 = s2 - s0; c2 = 2 * s0 - 5 * s1 + 4 * s2 - s3; c3 = s3 - s0 + 3 * (s1 - s2);
    y = (c3 * f) >> 11; y = ((y + c2) * f) >> 11; y = ((y + c1) * f) >> 11;
    y = pk_clamp(s1 + (y >> 1), -32767, 32767);
    if (tp_wear) {                               /* WEAR: the top goes */
        tp_z1 += ((y - tp_z1) * (tp_lpk >> 1)) >> 14;
        tp_z2 += ((tp_z1 - tp_z2) * (tp_lpk >> 1)) >> 14;
        y = tp_z2;
    } else tp_z1 = tp_z2 = y;
    y = (y * tp_level) >> 15;
    if (tp_jump) { tp_dc += tp_prev - y; tp_jump = 0; }
    if (tp_dc) { y += tp_dc; tp_dc = tp_dc * 127 / 128; }
    tp_prev = y;
    tp_pos += tp_inc;
    if (tp_pos >= Lq) tp_pos -= Lq; else if (tp_pos < 0) tp_pos += Lq;
    return y;
}

static inline int32_t tp_idle(void)              /* the tape stands still: its last value dies away */
{
    int32_t y;
    if (tp_prev) { tp_dc += tp_prev; tp_prev = 0; }
    if (!tp_dc) return 0;
    y = tp_dc; tp_dc = tp_dc * 127 / 128;
    return y;
}

/* what is heard goes past the head of the tape that listens: every other frame, through a half-band filter */
static inline void tp_listen(int32_t o)
{
    int32_t v;
    sh_h[0] = sh_h[1]; sh_h[1] = sh_h[2]; sh_h[2] = sh_h[3]; sh_h[3] = sh_h[4]; sh_h[4] = sh_h[5]; sh_h[5] = sh_h[6];
    sh_h[6] = o;
    if ((sh_ph ^= 1)) return;
    v = (16 * sh_h[3] + 9 * (sh_h[2] + sh_h[4]) - sh_h[0] - sh_h[6]) / 32;
    if (tp_grab) {                               /* REC was pressed: what comes in fades into what was played a loop before it */
        int32_t old = pk_ulaw[tp_buf[tp_cur ^ 1u][sh_idx]];
        v = (old * tp_gt + v * (TP_SEAM - tp_gt)) / TP_SEAM;
        sh_put(pk_enc(pk_clamp(v, -32767, 32767)));
        if (++tp_gt >= TP_SEAM) tp_freeze(1);
        return;
    }
    sh_put(pk_enc(pk_clamp(v, -32767, 32767)));
}
