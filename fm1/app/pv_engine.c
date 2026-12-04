/* PIKOVIBE for the FM-1 - the sound engine (pv_engine.h says what it is and how it is called).
 * SPDX-License-Identifier: MIT - Copyright (c) 2026 Evan (ewlusky).
 *
 * How a block is made:
 *   the clock    eighth-note steps; at each one the break moves on a slice, and something decides what sounds: a held
 *                white key, the locked pattern, the ghost's dice, or the break itself
 *   the heads    three readers that take turns with a short crossfade. A head reads its slice straight from the
 *                bank: the ADPCM is decoded 1024 samples at a time into the head's own eight-piece cache, so any
 *                slice of any break is at hand and a break change costs nothing
 *   the tape     everything that bends time (DIVE, STOP, SCRATCH, REVERSE, the tape's wow) is one signed speed for
 *                every sample of the block, which the heads follow; STRETCH and TIME GRAIN read in grains
 *   the colours  drive, the FILTER knob, CRUSH, the FILTER pad, AGE, COMB, ECHO, VERB, the tape loop, the limiter
 * The pads are the same for the player and the ghost: each has "on" and a depth x (the key's pressure, or what the
 * ghost chose), so whatever the ghost does is something the player could have done. */
#include "pv_engine.h"

void *memset(void *, int, size_t);
void *memcpy(void *, const void *, size_t);

/* ================================================================ maths ========================================= */
typedef union { float f; uint32_t u; } fbits;
static float SR, ISR;
static float SIN[1025];
static inline float fsin(float ph)                         /* ph in turns, any value */
{
    ph -= (float)(int)ph;
    if (ph < 0.0f)
        ph += 1.0f;
    float x = ph * 1024.0f;
    int i = (int)x;
    return SIN[i] + (SIN[i + 1] - SIN[i]) * (x - (float)i);
}
/* 2^x: the whole part by the exponent, the rest (-0.5 to 0.5) by a series; right to a millionth near 0, where a
 * one-pole's factor lives */
static float f_exp2(float x)
{
    if (x < -100.0f)
        return 0.0f;
    if (x > 100.0f)
        x = 100.0f;
    int i = (int)(x + 100.5f) - 100;
    float f = x - (float)i;
    float p = 1.0f + f * (0.69314718f + f * (0.24022651f + f * (0.05550411f + f * (0.00961813f + f * (0.00133336f + f * 0.00015404f)))));
    fbits b;
    b.u = (uint32_t)(i + 127) << 23;
    return p * b.f;
}
static inline float f_coef(float s) { return s <= 0.0f ? 1.0f : 1.0f - f_exp2(-1.442695f / (s * SR)); }   /* a one-pole's step for s seconds */
static inline float f_clamp(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
static inline float rest(float v) { return v < 1e-15f && v > -1e-15f ? 0.0f : v; }   /* a filter's memory never idles in tiny numbers */
static inline float f_tanh(float x)
{
    if (x > 3.0f)
        return 1.0f;
    if (x < -3.0f)
        return -1.0f;
    float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}
static uint32_t rng = 0x1234abcdu, rng_seed = 0x1234abcdu;
static inline uint32_t rnd_u(void)
{
    uint32_t x = rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rng = x;
    return x;
}
static inline float rf(void) { return (float)(rnd_u() >> 8) * (1.0f / 16777216.0f); }      /* 0..1 */
static inline int rn(int n) { return n <= 1 ? 0 : (int)((rnd_u() >> 8) % (uint32_t)n); }   /* 0..n-1 */
static uint32_t nz = 0x9e3779b9u;                          /* the hiss has a generator of its own: the ghost's dice stay the ghost's */
static inline float noise(void)
{
    uint32_t x = nz;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    nz = x;
    return (float)(int32_t)x * (1.0f / 2147483648.0f);
}
static inline int16_t q16(float x)                         /* -1..1 into 16 bits, never past the ends */
{
    x *= 32767.0f;
    if (x > 32766.0f)
        x = 32766.0f;
    if (x < -32766.0f)
        x = -32766.0f;
    return (int16_t)((int)(x + 32768.5f) - 32768);
}

/* a state-variable filter in its trapezoidal form: low, band and high from one step */
typedef struct { float k, a1, a2, a3; } svfc;
static void svf_set(svfc *c, float fc, float q)
{
    fc = f_clamp(fc, 16.0f, SR * 0.45f);
    float ph = fc * ISR * 0.5f;                            /* tan(pi fc / sr) as sin / cos */
    float g = fsin(ph) / fsin(ph + 0.25f);
    c->k = 1.0f / (q < 0.3f ? 0.3f : q);
    c->a1 = 1.0f / (1.0f + g * (g + c->k));
    c->a2 = g * c->a1;
    c->a3 = g * c->a2;
}
#define SVF_STEP(i1, i2, c, in, v1, v2) do { float v3_ = (in) - (i2); v1 = (c).a1 * (i1) + (c).a2 * v3_; \
    v2 = (i2) + (c).a2 * (i1) + (c).a3 * v3_; (i1) = 2.0f * v1 - (i1); (i2) = 2.0f * v2 - (i2); } while (0)

/* ================================================================ the settings =================================== */
const pv_pinfo_t pv_pinfo[P_COUNT] = {
#define X(id, page, slot, name, kind, lo, hi, def, list, help) { page, slot, kind, lo, hi, def, name, list, help },
    PV_PARAMS(X)
#undef X
};
const char *const pv_page_name[PG_COUNT] = {
#define X(id, name, button) name,
    PV_PAGES(X)
#undef X
};
const char *const pv_pad_name[PV_NPADS] = {
#define X(id, page, name, tag, what, press) name,
    PV_PADS(X)
#undef X
};
const uint8_t pv_pad_page[PV_NPADS] = {
#define X(id, page, name, tag, what, press) page,
    PV_PADS(X)
#undef X
};
volatile int16_t pv_val[P_COUNT];
volatile uint8_t pv_press[PV_NPADS];
volatile pv_ui_t pv_ui;

static const uint8_t *BK;
static const pv_brk_t *BR;
static int NB;

int pv_nbreaks(void) { return NB; }
const pv_brk_t *pv_break(int i) { return &BR[i < 0 ? 0 : i >= NB ? NB - 1 : i]; }
int pv_clamp(int id, int v)
{
    int lo = pv_pinfo[id].lo, hi = id == P_BREAK ? NB - 1 : pv_pinfo[id].hi;
    return v < lo ? lo : v > hi ? hi : v;
}
void pv_defaults(int16_t *v)
{
    for (int i = 0; i < P_COUNT; i++)
        v[i] = pv_pinfo[i].def;
}
int pv_param_at(int page, int slot)
{
    for (int i = 0; i < P_COUNT; i++)
        if (pv_pinfo[i].page == page && pv_pinfo[i].slot == slot)
            return i;
    return -1;
}
static inline float pct(int id) { return (float)pv_val[id] * 0.01f; }                       /* 0..1 */
static inline float bip(int id) { return (float)pv_val[id] * 0.02f; }                       /* -1..1 */
static inline int ival(int id) { return pv_clamp(id, pv_val[id]); }

/* ================================================================ the bank and the heads ========================= */
static const int16_t STEPT[89] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107,
    118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963,
    1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894,
    6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794,
    32767 };
static const int8_t IDXT[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };
static uint32_t n_decodes;

/* piece c of a break (PV_CK samples from its mark), decoded into out */
static void dec_chunk(const pv_brk_t *b, uint32_t c, int16_t *out)
{
    const pv_ck_t *ck = (const pv_ck_t *)(const void *)(BK + b->ck_off) + c;
    const uint8_t *d = BK + b->adpcm_off + (c << (PV_CK_SHIFT - 1));
    int pred = ck->pred, idx = ck->index;
    uint32_t n = b->len - (c << PV_CK_SHIFT), i;
    if (n > PV_CK)
        n = PV_CK;
    for (i = 0; i < n; i++) {
        int code = (i & 1u) ? d[i >> 1] >> 4 : d[i >> 1] & 15;
        int step = STEPT[idx], diff = step >> 3;
        if (code & 4)
            diff += step;
        if (code & 2)
            diff += step >> 1;
        if (code & 1)
            diff += step >> 2;
        pred += (code & 8) ? -diff : diff;
        if (pred > 32767)
            pred = 32767;
        if (pred < -32768)
            pred = -32768;
        idx += IDXT[code & 7];
        if (idx < 0)
            idx = 0;
        if (idx > 88)
            idx = 88;
        out[i] = (int16_t)pred;
    }
    for (; i < PV_CK; i++)
        out[i] = 0;
    n_decodes++;
}

#define NHEAD 3
#define NCH 8                            /* pieces a head keeps: 8192 samples around where it reads */
#define XF 96                            /* a crossfade, in samples (2.2 ms) */
/* a place in a break: the sample, and how far on towards the next. Kept apart, because one float cannot hold both:
 * 60,000 samples in, it would only move in steps of a 256th, and the tape's speed would be wrong by up to 13 cents */
typedef struct {
    int32_t i;
    float f;
} place_t;
static inline place_t pl_at(float p, int32_t len)
{
    place_t q;
    int32_t i = (int32_t)p;
    if ((float)i > p)
        i--;
    q.f = p - (float)i;
    i %= len;
    q.i = i < 0 ? i + len : i;
    return q;
}
static inline void pl_move(place_t *q, float d, int32_t len)   /* |d| is less than the break */
{
    float f = q->f + d;
    int32_t k = (int32_t)f;
    if ((float)k > f)
        k--;
    q->f = f - (float)k;
    k += q->i;
    q->i = k >= len ? k - len : k < 0 ? k + len : k;
}
static inline float pl_f(place_t q) { return (float)q.i + q.f; }
typedef struct {
    const pv_brk_t *b;
    int32_t bi, len;
    uint8_t on, grain, slice;
    place_t pos;                         /* where it reads */
    float unit;                          /* source samples a step: a sixteenth of the break, or a little more to catch up */
    float rs, as;                        /* the read's speed and the place's advance, source samples a sample */
    float bend, amp, panl, panr;
    float plt, prt;                      /* where the pan is going (a slice that carries on into the next) */
    float g, gt, gstep;                  /* its fade */
    float lpz, lpc;                      /* a roll's sweep: one pole */
    int32_t life;                        /* samples left, < 0: until the next slice */
    float gph;                           /* grains: the window's phase */
    place_t gp[2];                       /* and each grain's place */
    int32_t tag[NCH];
    int16_t buf[NCH][PV_CK];
} head_t;
static head_t HD[NHEAD];
static int cur;                          /* the head that sounds */

static inline float hd_s(head_t *h, int32_t i)             /* sample i, 0 <= i < len */
{
    uint32_t c = (uint32_t)i >> PV_CK_SHIFT, s = c & (NCH - 1u);
    int32_t tag = (h->bi << 16) | (int32_t)c;
    if (h->tag[s] != tag) {
        dec_chunk(h->b, c, h->buf[s]);
        h->tag[s] = tag;
    }
    return (float)h->buf[s][(uint32_t)i & (PV_CK - 1u)];
}
static inline float hd_read(head_t *h, place_t p)          /* between the samples: four points (Hermite) */
{
    int32_t len = h->len, i = p.i;
    float f = p.f;
    int32_t im = i - 1, i1 = i + 1, i2 = i + 2;
    if (im < 0)
        im += len;
    if (i1 >= len)
        i1 -= len;
    if (i2 >= len)
        i2 -= len;
    float ym = hd_s(h, im), y0 = hd_s(h, i), y1 = hd_s(h, i1), y2 = hd_s(h, i2);
    float c1 = 0.5f * (y1 - ym), c2 = ym - 2.5f * y0 + 2.0f * y1 - 0.5f * y2, c3 = 0.5f * (y2 - ym) + 1.5f * (y0 - y1);
    return ((c3 * f + c2) * f + c1) * f + y0;
}
static inline float wrapf(float p, float len)
{
    while (p >= len)
        p -= len;
    while (p < 0.0f)
        p += len;
    return p;
}

/* ================================================================ what is in force =============================== */
/* the clock */
static uint8_t run;
static float sps, inv_sps;               /* samples an eighth note, and 1 over it */
static int32_t step_len, step_pos;       /* this step's length (swing), and where we are in it */
static int32_t beat_off;                 /* samples of this beat that went before this step */
static float step_acc;                   /* the part of a sample the steps owe */
static int32_t base_step;                /* the break's step, 0..LENGTH-1 */
static uint32_t gstep;                   /* steps since PLAY (the phrase) */
static int cur_brk;                      /* the break in force: BREAK takes effect at a step */
static float tempo;

/* settings as the engine uses them (apply) */
static float pitchm, snap, gate_frac, swing, width, age;
static int time_grain, loop_start, loop_len;
static float ghost_amt, w_cuts, w_rolls, w_warps, w_cols;
static float drive_g, drive_mk, drive_fold;
static svfc djc;
static int dj_mode;                      /* 0 off, 1 low-pass, 2 high-pass */
static float age_lp;

/* the white keys */
static uint8_t held[PV_NSL];
static int nheld, cyc;
static float held_amp[PV_NSL];
static int8_t carry_slice = -1;

/* the pads */
static uint8_t pad_held[PV_NPADS], pad_latch[PV_NPADS], pad_gh[PV_NPADS], pad_on[PV_NPADS];
static float pad_ghx[PV_NPADS], pad_x[PV_NPADS], pad_xs[PV_NPADS];   /* the ghost's depth, the depth in force, smoothed */
static const float PAD_X0[PV_NPADS] = { 0.0f, 1.0f, 0.0f, 0.0f, 0.5f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
static uint8_t fill_on, locked;

/* time: one signed speed a sample for every head */
static float TM[PV_MAXBLOCK], GE[PV_MAXBLOCK];
static float divem = 1.0f, dive_tgt = 1.0f, dive_c;
static float stopm = 1.0f, brake_rate, spin_rate;
static float sgn = 1.0f;                 /* the direction, eased through 0 */
static float scr_ph, scr_inc, scr_fac, scr_edge, scr_g = 1.0f;
static float strm = 1.0f;                /* STRETCH: how much of its usual pace the place keeps */
static float grain_inc, grain_spray;
static float wow_ph1, wow_ph2;
static float gate_e = 1.0f;
static uint8_t hold_heads;               /* STOP, SCRATCH or STRETCH: no slice is started at the steps */
static uint8_t rev_was;                  /* REVERSE was on in the block before */
static int blk_n = PV_MAXBLOCK;          /* the block's length */

/* the roll */
static uint8_t roll_on;
static int roll_brk, roll_k, roll_slice;
static float roll_start, roll_next;

/* the ghost */
static uint8_t g_left[PV_NPADS], g_total[PV_NPADS];
static float g_x0[PV_NPADS], g_x1[PV_NPADS];
static uint8_t g_rest[4];                /* steps of rest: cuts, rolls, warps, colours */
static int8_t g_cut_slice = -1, g_cut_brk = -1;
static uint8_t g_cut_left, g_side;

/* the lock: what happened at each step */
typedef struct {
    int8_t slice, brk;
    uint16_t pads;
    uint8_t x[PV_NPADS];
} pstep_t;
static pstep_t hist[32], pat[PV_NSL], rec, prec;
static uint8_t prec_any;

/* a scene on its way */
static const int16_t *volatile scene_ptr;
static volatile uint8_t scene_due;

/* what sounds, for the screen */
static int8_t ui_slice = -1;
static float cur_start;

/* ================================================================ slices and heads =============================== */
static inline float sl_unit(const pv_brk_t *b) { return (float)b->len * (1.0f / PV_NSL); }
/* where a slice starts when it is played: on the even grid, or (SNAP) on its drum hit */
static inline float sl_start(const pv_brk_t *b, int s)
{
    float g = (float)s * sl_unit(b);
    return g + snap * ((float)b->hit[s] - g);
}
/* where a slice sits between the speakers: kicks in the middle, snares a little off, hats and rests wide and
 * alternating; the ghost's cuts and a roll's repeats swing from side to side */
static float sl_pan(const pv_brk_t *b, int s, int who)
{
    float p;
    if (who == 2)
        p = (g_side ^= 1) ? 0.85f : -0.85f;
    else if (who == 3)
        p = (roll_k & 1) ? 0.6f : -0.6f;
    else if (b->kind[s] == PV_KIND_KICK)
        p = 0.0f;
    else if (b->kind[s] == PV_KIND_SNARE)
        p = (s & 2) ? 0.2f : -0.2f;
    else
        p = (s & 1) ? 0.7f : -0.7f;
    return p * width;
}
static void head_speeds(head_t *h)
{
    float tape = h->unit * inv_sps * pitchm * h->bend;
    if (!h->grain) {
        h->rs = tape;
        h->as = tape;
    } else if (time_grain) {
        h->rs = (float)h->b->rate * ISR * pitchm * h->bend;
        h->as = h->unit * inv_sps * strm;
    } else {
        h->rs = tape;
        h->as = tape * strm;
    }
}
static void trig(int bi, int slice, float start, float amp, float pan, float bend, float lpc, int xf)
{
    head_t *h;
    for (int i = 0; i < NHEAD; i++)
        if (HD[i].on) {
            HD[i].gt = 0.0f;
            HD[i].gstep = -1.0f / (float)xf;
        }
    cur = (cur + 1) % NHEAD;
    h = &HD[cur];
    h->b = &BR[bi];
    h->bi = bi;
    h->len = (int32_t)h->b->len;
    h->unit = sl_unit(h->b);
    cur_start = start;
    if (pad_on[PAD_REVERSE])
        start += h->unit - 2.0f;                           /* backwards: from the slice's end */
    h->pos = pl_at(start, h->len);
    h->on = 1;
    h->slice = (uint8_t)slice;
    h->amp = amp;
    h->panl = h->plt = pan > 0.0f ? 1.0f - pan : 1.0f;
    h->panr = h->prt = pan < 0.0f ? 1.0f + pan : 1.0f;
    h->bend = bend;
    h->lpc = lpc;
    h->lpz = 0.0f;
    h->g = 0.0f;
    h->gt = 1.0f;
    h->gstep = 1.0f / (float)xf;
    h->grain = (uint8_t)(time_grain || pad_on[PAD_STRETCH]);
    h->gph = 0.0f;
    h->gp[0] = h->gp[1] = h->pos;
    h->life = !run ? (int32_t)sps : swing > 0.001f && !hold_heads ? (int32_t)(sps * 1.02f) : -1;
    head_speeds(h);
    ui_slice = (int8_t)slice;
}
static inline int base_slice(void)
{
    int s = loop_start + (base_step < 0 ? 0 : base_step);
    return s & (PV_NSL - 1);
}
/* A slice at this step. Played (a key, the ghost, a roll: who 1 to 3) it starts on its hit. The break itself (who 0)
 * is not cut at all: it is the recording as it was played, the drummer's own timing and swing included, so a head
 * that is already on the break's own time just carries on. Coming back from somewhere else it lands where the
 * break would have been; if this slice's hit came a little early in the recording it starts on the hit, so that no
 * attack is ever chopped. Within 3 % of a step of the break's time it runs that much faster or slower for the
 * step, and is exactly on it by the next. */
static void trig_slice_at(int bi, int s, float frac, float amp, int who)
{
    const pv_brk_t *b = &BR[bi];
    float u = sl_unit(b), st, lag = 0.0f;
    head_t *h = &HD[cur];
    if (who != 0) {
        trig(bi, s, sl_start(b, s) + frac * u, amp, sl_pan(b, s, who), 1.0f, 1.0f, XF);
        return;
    }
    st = ((float)s + frac) * u;
    if (h->on && h->gt > 0.0f && h->bi == bi && !h->grain && !time_grain && !pad_on[PAD_REVERSE] && h->bend == 1.0f &&
        h->amp == amp && sgn > 0.99f) {
        float d = pl_f(h->pos) - wrapf(st, (float)b->len), half = (float)b->len * 0.5f, reach = u * 0.03f;
        if (d > half)
            d -= (float)b->len;
        if (d < -half)
            d += (float)b->len;
        if (d < reach && d > -reach) {                     /* near enough to be back on the break's time within the step */
            float pan = sl_pan(b, s, 0);
            h->slice = (uint8_t)s;
            h->unit = u - d;
            h->plt = pan > 0.0f ? 1.0f - pan : 1.0f;
            h->prt = pan < 0.0f ? 1.0f + pan : 1.0f;
            h->life = !run ? (int32_t)sps : swing > 0.001f && !hold_heads ? (int32_t)(sps * 1.02f) : -1;
            head_speeds(h);
            cur_start = sl_start(b, s);
            ui_slice = (int8_t)s;
            return;
        }
    }
    if (frac <= 0.0f) {
        float hs = sl_start(b, s);
        if (hs < st && st - hs < (float)b->rate * 0.045f) {
            lag = st - hs;
            st = hs;
        }
    }
    trig(bi, s, st, amp, sl_pan(b, s, 0), 1.0f, 1.0f, XF);
    if (lag > 0.0f) {
        h = &HD[cur];
        h->unit = u + lag > u * 1.03f ? u * 1.03f : u + lag;
        head_speeds(h);
    }
}
/* back to where the break is underneath (a key or a pad let go) */
static void resync(void)
{
    int s, bi;
    if (!run)
        return;
    s = g_cut_slice >= 0 ? g_cut_slice : base_slice();
    bi = g_cut_slice >= 0 && g_cut_brk >= 0 ? g_cut_brk : cur_brk;
    trig_slice_at(bi, s, step_len > 0 ? (float)step_pos / (float)step_len : 0.0f, 1.0f, g_cut_slice >= 0 ? 2 : 0);
}

/* ================================================================ the roll ======================================= */
static const float ROLL_FRAC[13] = { 1.0f, 0.666667f, 0.5f, 0.333333f, 0.25f, 0.166667f, 0.125f, 0.083333f, 0.0625f,
                                     0.0416667f, 0.03125f, 0.03125f, 0.03125f };
static float roll_interval(void)
{
    int idx = ival(P_ROLL_RATE) + (int)(pad_x[PAD_ROLL] * 4.99f);
    float iv = sps * ROLL_FRAC[idx > 12 ? 12 : idx];
    return iv < 48.0f ? 48.0f : iv;
}
static void roll_tick(void)
{
    float iv = roll_interval(), k = (float)roll_k;
    float bend = bip(P_ROLL_BEND), ramp = bip(P_ROLL_RAMP), sweep = pct(P_ROLL_SWEEP);
    float st = f_clamp(bend * 2.0f * k, -24.0f, 24.0f);    /* up to two semitones a repeat */
    float amp = ramp < 0.0f ? f_exp2(ramp * 0.45f * k) : ramp > 0.0f ? f_clamp(1.0f - ramp + ramp * 0.18f * k, 0.12f, 1.0f) : 1.0f;
    float lpc = sweep > 0.0f ? f_clamp(f_exp2(-sweep * 0.7f * k), 0.02f, 1.0f) : 1.0f;
    int xf = (int)(iv * 0.25f);
    trig(roll_brk, roll_slice, roll_start, amp < 0.03f ? 0.03f : amp, sl_pan(&BR[roll_brk], roll_slice, 3),
         f_exp2(st * (1.0f / 12.0f)), lpc, xf > XF ? XF : xf < 16 ? 16 : xf);
    roll_k++;
    roll_next = ((float)(int)((float)step_pos / iv) + 1.0f) * iv;
}

/* ================================================================ the ghost ====================================== */
static void g_press(int pad, int steps, float x0, float x1)
{
    pad_gh[pad] = 1;
    g_left[pad] = g_total[pad] = (uint8_t)steps;
    g_x0[pad] = x0;
    g_x1[pad] = x1;
    pad_ghx[pad] = x0;
}
/* how ready the phrase is for something to happen: little on the downbeats, most at the end of every second bar */
static float phrase_w(uint32_t g)
{
    uint32_t p = g & 15u, second = (g >> 4) & 1u;
    if (p == 0u)
        return 0.12f;
    if (p == 8u)
        return 0.3f;
    if (p >= 12u)
        return second ? 1.5f : 1.0f;
    if (p >= 8u)
        return second ? 0.75f : 0.6f;
    return 0.5f;
}
static void ghost_cut(float g)
{
    const pv_brk_t *b = &BR[cur_brk];
    int s = base_slice(), t = s, r = rn(100), i;
    if (r < 40) {                                          /* the same place in another beat */
        static const int8_t D[4] = { 4, -4, 8, 2 };
        t = (s + D[rn(4)]) & 15;
    } else if (r < 70) {                                   /* another slice of the same kind */
        int k = b->kind[s], n = 0, pick;
        for (i = 0; i < PV_NSL; i++)
            n += b->kind[i] == k && i != s;
        if (n) {
            pick = rn(n);
            for (i = 0; i < PV_NSL; i++)
                if (b->kind[i] == k && i != s && pick-- == 0)
                    t = i;
        }
    } else if (r < 88) {                                   /* the slice before, again */
        t = (s + 15) & 15;
    } else {
        t = rn(PV_NSL);
    }
    if (b->kind[t] == PV_KIND_REST && b->kind[s] != PV_KIND_REST)   /* never a hole where a hit was */
        t = (t + 1) & 15;
    g_cut_slice = (int8_t)t;
    g_cut_brk = -1;
    if (g > 0.7f && NB > 1 && rn(100) < 15) {              /* a tunnel: the same slice of another break */
        g_cut_brk = (int8_t)((cur_brk + 1 + rn(NB - 1)) % NB);
        g_cut_slice = (int8_t)s;
    }
    g_cut_left = rn(4) == 0 ? 2 : 1;
}
static void ghost_step(void)
{
    float g = fill_on ? 1.0f : ghost_amt, w = phrase_w(gstep), rest_k;
    int p, i, to_end = 16 - (int)(gstep & 15u);
    /* what is running moves on */
    for (p = 0; p < PV_NPADS; p++)
        if (g_left[p]) {
            if (--g_left[p] == 0)
                pad_gh[p] = 0;
            else
                pad_ghx[p] = g_x0[p] + (g_x1[p] - g_x0[p]) * (1.0f - (float)g_left[p] / (float)g_total[p]);
        }
    if (g_cut_left && --g_cut_left == 0) {
        g_cut_slice = -1;
        g_cut_brk = -1;
    }
    for (i = 0; i < 4; i++)
        if (g_rest[i])
            g_rest[i]--;
    if (locked && !fill_on) {                              /* the pattern plays, nothing is thrown */
        const pstep_t *q = &pat[gstep & 15u];
        for (p = 0; p < PV_NPADS; p++) {
            pad_gh[p] = (uint8_t)((q->pads >> p) & 1u);
            pad_ghx[p] = (float)q->x[p] * (1.0f / 255.0f);
            g_left[p] = 0;
        }
        g_cut_slice = q->slice;
        g_cut_brk = q->brk;
        g_cut_left = q->slice >= 0 ? 1 : 0;
        return;
    }
    if (g <= 0.001f)
        return;
    g = g * (0.4f + 0.6f * g);                             /* the knob's first half is gentle */
    rest_k = 1.3f - g;
    /* cuts */
    if (!g_cut_left && !g_rest[0] && rf() < g * w_cuts * (0.25f + 0.75f * w) * 0.9f) {
        ghost_cut(g);
        g_rest[0] = (uint8_t)(g_cut_left + (int)(rest_k * (float)rn(3)));
    }
    /* rolls */
    if (!g_left[PAD_ROLL] && !g_rest[1] && rf() < g * w_rolls * w * 0.55f) {
        static const uint8_t L[4] = { 1, 2, 2, 4 };
        int len = L[rn(4)];
        float x0 = rf() * 0.5f;
        if (len > to_end)
            len = to_end;
        g_press(PAD_ROLL, len, x0, rn(100) < 40 ? f_clamp(x0 + 0.5f, 0.0f, 1.0f) : x0);
        g_rest[1] = (uint8_t)(len + 1 + (int)(rest_k * (float)rn(4)));
    }
    /* warps: one at a time */
    if (!g_left[PAD_DIVE] && !g_left[PAD_STOP] && !g_left[PAD_SCRATCH] && !g_left[PAD_STRETCH] && !g_left[PAD_REVERSE] &&
        !g_rest[2] && rf() < g * w_warps * w * 0.42f) {
        int r = rn(12), len;
        if (r < 3) {
            len = 2 + rn(3);
            g_press(PAD_DIVE, len > to_end ? to_end : len, rn(2) ? 0.2f : 0.6f, 0.6f + 0.4f * rf());
        } else if (r < 5 && (to_end == 2 || to_end == 4)) {
            len = to_end;                                  /* the brake ends on the bar: the spin-up lands on the one */
            g_press(PAD_STOP, len, len == 2 ? 0.7f : 0.3f, len == 2 ? 0.7f : 0.3f);
        } else if (r < 7) {
            len = 1 + rn(2);
            g_press(PAD_SCRATCH, len, rf(), rf());
        } else if (r < 9) {
            len = 2 + rn(3);
            g_press(PAD_STRETCH, len > to_end ? to_end : len, 0.2f + 0.4f * rf(), 0.5f + 0.45f * rf());
        } else {
            len = to_end <= 4 && rn(2) ? to_end : 1 + rn(2);
            g_press(PAD_REVERSE, len, 1.0f, 1.0f);
        }
        g_rest[2] = (uint8_t)(len + 2 + (int)(rest_k * (float)rn(6)));
    }
    /* colours: one at a time */
    if (!g_left[PAD_FILTER] && !g_left[PAD_CRUSH] && !g_left[PAD_COMB] && !g_left[PAD_ECHO] && !g_left[PAD_VERB] &&
        !g_rest[3] && rf() < g * w_cols * (0.4f + 0.6f * w) * 0.36f) {
        int r = rn(12), len = 1, snare = BR[cur_brk].kind[base_slice()] == PV_KIND_SNARE;
        if (r < 3) {
            len = 4 + rn(5);
            if (rn(2))
                g_press(PAD_FILTER, len, 0.0f, 1.0f);
            else
                g_press(PAD_FILTER, len, 1.0f, 0.0f);
        } else if (r < 5) {
            len = 1 + rn(4);
            g_press(PAD_CRUSH, len, 0.4f + 0.6f * rf(), 0.4f + 0.6f * rf());
        } else if (r < 7) {
            len = 1 + rn(2);
            g_press(PAD_COMB, len, 0.5f + 0.5f * rf(), 0.5f + 0.5f * rf());
        } else if (r < 10) {
            if (snare || rn(2))
                g_press(PAD_ECHO, 1, 1.0f, 1.0f);
        } else if (snare || rn(2)) {
            g_press(PAD_VERB, 1, 1.0f, 1.0f);
        }
        g_rest[3] = (uint8_t)(len + 1 + (int)(rest_k * (float)rn(6)));
    }
}

/* ================================================================ the clock ====================================== */
static void rec_clear(pstep_t *r)
{
    memset(r, 0, sizeof *r);
    r->slice = -1;
    r->brk = -1;
}
static void lock_take(void)                                /* the last sixteen steps become the pattern */
{
    for (uint32_t ph = 0; ph < PV_NSL; ph++) {
        uint32_t a = ph, b = ph + 16u, now = gstep & 31u;
        /* of the two entries with this phase, the one written last */
        uint32_t da = (now - a) & 31u, db = (now - b) & 31u;
        pat[ph] = hist[da <= db ? a : b];
    }
    if (run) {                                             /* and this step, so far */
        pstep_t *q = &pat[gstep & 15u];
        q->pads |= rec.pads;
        if (rec.slice >= 0) {
            q->slice = rec.slice;
            q->brk = rec.brk;
        }
    }
}
static void step_begin_len(void)
{
    float want = sps * ((gstep & 1u) ? 1.0f - swing : 1.0f + swing) + step_acc;
    step_len = (int32_t)want;
    step_acc = want - (float)step_len;
    if (step_len < 64)
        step_len = 64;
}
static void step_tick(void)
{
    /* the step that ends goes into the record */
    if (run) {
        hist[gstep & 31u] = rec;
        if (locked && prec_any) {                          /* played over a lock: it joins the pattern */
            pstep_t *q = &pat[gstep & 15u];
            if (prec.slice >= 0) {
                q->slice = prec.slice;
                q->brk = -1;
            }
            q->pads |= prec.pads;
            for (int p = 0; p < PV_NPADS; p++)
                if (prec.x[p] > q->x[p])
                    q->x[p] = prec.x[p];
        }
        gstep++;
        base_step = (base_step + 1) % loop_len;
    }
    rec_clear(&rec);
    rec_clear(&prec);
    prec_any = 0;
    beat_off = run && (gstep & 1u) ? step_len : 0;
    step_pos = 0;
    step_begin_len();
    if (scene_due && (!run || (gstep & 7u) == 0u)) {       /* a scene on its way lands on the bar */
        const int16_t *v = scene_ptr;
        if (v)
            for (int i = 0; i < P_COUNT; i++)
                pv_val[i] = v[i];
        scene_due = 0;
        pv_ui.scene_gen++;
    }
    cur_brk = ival(P_BREAK);
    if (run)
        ghost_step();
    if (carry_slice >= 0) {                                /* a key pressed just before the step belongs to it */
        rec.slice = prec.slice = carry_slice;
        prec_any = 1;
        carry_slice = -1;
    }
    if (g_cut_slice >= 0 && rec.slice < 0) {
        rec.slice = g_cut_slice;
        rec.brk = g_cut_brk;
    }
    if (hold_heads && HD[cur].on && HD[cur].gt > 0.0f)     /* a tape that is held is left alone; with none, there is one to hold */
        return;
    if (roll_on) {
        roll_next = 0.0f;                                  /* the roll's grid starts again with the step */
        return;
    }
    if (nheld) {                                           /* held keys take turns */
        int s;
        cyc = (cyc + 1) % nheld;
        s = held[cyc];
        trig_slice_at(cur_brk, s, 0.0f, held_amp[cyc], 1);
        rec.slice = prec.slice = (int8_t)s;
        rec.brk = -1;
        prec_any = 1;
        return;
    }
    if (!run)
        return;
    if (g_cut_slice >= 0)
        trig_slice_at(g_cut_brk >= 0 ? g_cut_brk : cur_brk, g_cut_slice, 0.0f, 1.0f, 2);
    else
        trig_slice_at(cur_brk, base_slice(), 0.0f, 1.0f, 0);
}

/* ================================================================ the colours' memory ============================ */
/* drive, the two filters, crush, age */
static float dj1[2], dj2[2];
static svfc pfc;
static float pf1[2], pf2[2];
static int pf_mode;
static float cr_ph, cr_hold[2], cr_inc, cr_q;
static float age1[2], hiss_env;
/* the comb */
#define CB_N 1280
static float cb_buf[2][CB_N];
static int cb_w;
static float cb_len[2], cb_fb, cb_in, cb_lp[2], cb_quiet;
/* the echo: a tape at a quarter of the sample rate, two taps (left, then right) */
#define EC_N 16384
static int16_t ec_buf[EC_N];
static int ec_w, ec_cnt;
static float ec_acc, ec_send, ec_t, ec_tgt, ec_r, ec_lp, ec_hp, ec_tone, ec_wob, ec_wph;
static float ec_a0, ec_a1, ec_b0, ec_b1;
static int ec_quiet = EC_N * 8;
/* the room: four delay lines that feed each other, at half the sample rate (pv_verb's own) */
#define VB_N 2048
#define VB_AP 512
static float vb_line[4][VB_N], vb_ap[2][VB_AP];
static int vb_w, vb_apw;
static int vb_len[4];
static float vb_fb[4], vb_damp, vb_lpz[4], vb_o0l, vb_o0r, vb_gate = 1.0f, vb_env;
static float vb_send[2][PV_MAXBLOCK], vb_wl[PV_MAXBLOCK], vb_wr[PV_MAXBLOCK];
static int vb_cur;
static int vb_gated, vb_hold;
static float vb_in_gain;
static int vb_quiet = 1 << 20;
/* the tape loop: 8 bits, mu-law, at the sample rate over tp_div */
#define TP_N 120000
static uint8_t tp_buf[TP_N];
static int16_t MU[256];
static int tp_state, tp_div = 2, tp_w, tp_fill, tp_len, tp_org, tp_cnt, tp_last = -1, tp_left;
static place_t tp_pos;
static float tp_acc, tp_lp, tp_level, tp_fade, tp_spd, tp_spd_was, tp_dub_acc, tp_dip = 1.0f;
static int tp_dub_n;
/* the loop is tied to the beat: its place at the start of beat tp_beat0 was tp_pos0, and it moves tp_per tape
 * samples a beat, so it can never drift from the break however long it runs or wherever the tempo goes */
static int32_t tp_beat0, tp_beats;
static float tp_pos0, tp_per, tp_inc;
/* the limiter */
static float lim_env;
/* the block */
static float BL[PV_MAXBLOCK], BRt[PV_MAXBLOCK];

static inline uint8_t mu_enc(int s)
{
    int sign = 0, exp = 7, mask = 0x4000;
    if (s < 0) {
        s = -s;
        sign = 0x80;
    }
    if (s > 32635)
        s = 32635;
    s += 0x84;
    while (!(s & mask) && exp > 0) {
        exp--;
        mask >>= 1;
    }
    return (uint8_t)~(sign | (exp << 4) | ((s >> (exp + 3)) & 0x0F));
}

static void fx_clear(void)                                 /* every tail and every filter's memory */
{
    memset(cb_buf, 0, sizeof cb_buf);
    memset(ec_buf, 0, sizeof ec_buf);
    memset(vb_line, 0, sizeof vb_line);
    memset(vb_ap, 0, sizeof vb_ap);
    memset(vb_send, 0, sizeof vb_send);
    memset(vb_wl, 0, sizeof vb_wl);
    memset(vb_wr, 0, sizeof vb_wr);
    dj1[0] = dj1[1] = dj2[0] = dj2[1] = pf1[0] = pf1[1] = pf2[0] = pf2[1] = 0.0f;
    cr_ph = cr_hold[0] = cr_hold[1] = age1[0] = age1[1] = hiss_env = 0.0f;
    cb_lp[0] = cb_lp[1] = cb_in = 0.0f;
    cb_w = 0;
    cb_quiet = 0.0f;
    ec_w = ec_cnt = 0;
    ec_acc = ec_send = ec_lp = ec_hp = ec_a0 = ec_a1 = ec_b0 = ec_b1 = ec_wph = 0.0f;
    ec_t = ec_tgt;
    ec_quiet = EC_N * 8;
    vb_w = vb_apw = 0;
    vb_lpz[0] = vb_lpz[1] = vb_lpz[2] = vb_lpz[3] = vb_o0l = vb_o0r = vb_env = 0.0f;
    vb_gate = 1.0f;
    vb_hold = 0;
    vb_quiet = 1 << 20;
    vb_in_gain = 0.0f;
    lim_env = 0.0f;
}

/* ================================================================ settings into numbers ========================== */
static const float EC_FRAC[5] = { 0.5f, 0.666667f, 1.0f, 1.5f, 2.0f };
static const float SCR_FRAC[8] = { 2.0f, 1.0f, 0.666667f, 0.5f, 0.333333f, 0.25f, 0.166667f, 0.125f };
static void apply(int n)
{
    float v, a, t;
    int i;
    tempo = (float)ival(P_TEMPO);
    sps = SR * 30.0f / tempo;
    inv_sps = 1.0f / sps;
    pitchm = f_exp2((float)ival(P_PITCH) * (1.0f / 12.0f));
    ghost_amt = pct(P_GHOST);
    w_cuts = pct(P_CUTS);
    w_rolls = pct(P_ROLLS);
    w_warps = pct(P_WARPS);
    w_cols = pct(P_COLORS);
    gate_frac = pct(P_GATE);
    swing = pct(P_SWING) * 0.33f;
    age = pct(P_AGE);
    width = pct(P_WIDTH);
    loop_start = ival(P_START) - 1;
    loop_len = ival(P_LENGTH);
    snap = pct(P_SNAP);
    time_grain = ival(P_TIME);
    /* DRIVE: more level into a soft clip, the loudness kept; past 60 the wave folds over */
    a = pct(P_DRIVE);
    drive_g = f_exp2(a * 3.4f);
    drive_mk = f_exp2(-a * 2.05f) * 1.12f;
    drive_fold = a > 0.6f ? (a - 0.6f) * 2.5f : 0.0f;
    /* FILTER: one knob, low-pass to the left, high-pass to the right */
    v = bip(P_FILTER);
    if (v < -0.03f) {
        dj_mode = 1;
        svf_set(&djc, 18000.0f * f_exp2(v * 7.5f), 0.9f - 0.6f * v);
    } else if (v > 0.03f) {
        dj_mode = 2;
        svf_set(&djc, 20.0f * f_exp2(v * 8.2f), 0.9f + 0.6f * v);
    } else {
        dj_mode = 0;
    }
    age_lp = age > 0.005f ? f_coef(1.0f / (6.2832f * 19000.0f * f_exp2(-age * 2.1f))) : 1.0f;

    /* the pads' depths, eased (15 ms) */
    a = f_coef(0.015f / (float)n);
    for (i = 0; i < PV_NPADS; i++)
        pad_xs[i] += ((pad_on[i] ? pad_x[i] : 0.0f) - pad_xs[i]) * a;
    /* DIVE */
    dive_tgt = pad_on[PAD_DIVE] ? f_exp2(-(float)ival(P_DIVE_DEPTH) * (0.35f + 0.65f * pad_x[PAD_DIVE]) * (1.0f / 12.0f)) : 1.0f;
    dive_c = f_coef(0.004f + pct(P_DIVE_GLIDE) * pct(P_DIVE_GLIDE) * 0.6f);
    /* STOP: the brake's time, shorter under pressure; the spin-up's */
    t = (0.04f + pct(P_STOP_BRAKE) * pct(P_STOP_BRAKE) * 1.4f) * (1.0f - 0.8f * pad_x[PAD_STOP]);
    brake_rate = 1.0f / (t * SR);
    spin_rate = 1.0f / ((0.015f + pct(P_STOP_SPIN) * pct(P_STOP_SPIN) * 0.8f) * SR);
    /* SCRATCH: a push and a pull in RATE's time, REACH of a slice each way */
    i = ival(P_SCR_RATE) + (int)(pad_x[PAD_SCRATCH] * 2.99f);
    t = SCR_FRAC[i > 7 ? 7 : i];
    scr_inc = inv_sps / t;
    scr_fac = 1.5f * (0.15f + 0.85f * pct(P_SCR_REACH)) / t;
    scr_edge = pct(P_SCR_EDGE) * 0.45f;
    /* STRETCH: the place moves on slower, down to not at all */
    if (pad_on[PAD_STRETCH]) {
        float x = pad_xs[PAD_STRETCH];
        strm = x > 0.96f ? 0.0f : 1.0f / (1.0f + (0.1f + pct(P_STR_AMOUNT)) * 14.0f * (0.3f + 0.7f * x));
    } else {
        strm = 1.0f;
    }
    t = 0.018f + pct(P_STR_GRAIN) * 0.11f;                 /* a grain: 18 to 128 ms */
    if (time_grain && !pad_on[PAD_STRETCH])
        t = 0.045f;
    grain_inc = 1.0f / (t * SR);
    grain_spray = pct(P_STR_SPRAY) * 1800.0f;
    /* the FILTER pad: from open to TARGET as the depth grows */
    v = bip(P_FLT_TARGET);
    a = pad_xs[PAD_FILTER];
    if (a < 0.002f) {
        pf_mode = 0;
    } else if (v < 0.0f) {
        pf_mode = 1;
        svf_set(&pfc, 18000.0f * f_exp2(v * 7.5f * a), 0.7f + pct(P_FLT_PEAK) * pct(P_FLT_PEAK) * 9.0f);
    } else {
        pf_mode = 2;
        svf_set(&pfc, 20.0f * f_exp2(v * 8.2f * a), 0.7f + pct(P_FLT_PEAK) * pct(P_FLT_PEAK) * 9.0f);
    }
    /* CRUSH */
    a = pad_xs[PAD_CRUSH];
    cr_inc = 1.0f / (1.0f + a * (0.3f + 0.7f * a) * pct(P_CR_RATE) * 38.0f);
    cr_q = a > 0.002f ? f_exp2(15.0f - a * pct(P_CR_BITS) * 12.5f) : 0.0f;
    /* COMB */
    t = SR / (8.1757989f * f_exp2((float)ival(P_CB_NOTE) * (1.0f / 12.0f)));
    cb_len[0] = f_clamp(t, 8.0f, (float)CB_N - 4.0f);
    cb_len[1] = f_clamp(t * f_exp2(-pct(P_CB_SPREAD) * (0.35f / 12.0f)), 8.0f, (float)CB_N - 4.0f);
    cb_fb = 0.6f + 0.385f * pct(P_CB_RING) * (0.5f + 0.5f * (pad_on[PAD_COMB] ? pad_x[PAD_COMB] : 1.0f));
    /* ECHO: the time between repeats, in quarter-rate samples; halved until both taps fit the tape */
    t = sps * EC_FRAC[ival(P_EC_TIME)] * 0.25f;
    while (t * 2.0f > (float)EC_N - 80.0f)
        t *= 0.5f;
    ec_tgt = t;
    ec_r = 0.25f + 0.67f * pct(P_EC_REPEATS);
    ec_tone = bip(P_EC_TONE);
    ec_wob = pct(P_EC_WOBBLE) * 9.0f;
    /* VERB */
    a = 0.55f + 0.42f * pct(P_VB_SIZE);
    {
        static const int16_t L[4] = { 1123, 1373, 1637, 1949 };
        float rt = 0.35f + pct(P_VB_SIZE) * pct(P_VB_SIZE) * 3.2f;
        for (i = 0; i < 4; i++) {
            vb_len[i] = (int)((float)L[i] * a);
            vb_fb[i] = f_exp2(-9.966f * (float)vb_len[i] / (rt * SR * 0.5f));
        }
    }
    vb_damp = 0.08f + 0.9f * (1.0f - pct(P_VB_DAMP)) * (1.0f - pct(P_VB_DAMP));
    vb_gated = ival(P_VB_GATED);
    /* the tape loop */
    tp_level = pct(P_TLEVEL) * pct(P_TLEVEL) * 1.5f;
    tp_fade = pct(P_TFADE);
    {
        static const float S[4] = { 0.5f, 1.0f, 2.0f, -1.0f };
        tp_spd = S[ival(P_TSPEED)];
    }
}

/* ================================================================ the pads ======================================= */
static void pads_update(void)
{
    uint16_t on = 0, gh = 0, la = 0;
    int p, time_was = hold_heads, was_roll = roll_on;
    for (p = 0; p < PV_NPADS; p++) {
        uint8_t was = pad_on[p];
        float x;
        if (pad_held[p]) {
            uint8_t pr = pv_press[p];
            x = pr == PV_NOPRESS || p >= PV_PRESS_PADS ? PAD_X0[p] : (float)(pr > 127 ? 127 : pr) * (1.0f / 127.0f);
            if (p == PAD_DIVE || p == PAD_FILTER || p == PAD_CRUSH || p == PAD_COMB)
                x = pr == PV_NOPRESS ? 1.0f : 0.25f + 0.75f * x;       /* held at all is already something */
            pad_on[p] = 1;
        } else if (pad_latch[p]) {
            x = PAD_X0[p];
            pad_on[p] = 1;
        } else if (pad_gh[p]) {
            x = pad_ghx[p];
            pad_on[p] = 1;
        } else {
            x = 0.0f;
            pad_on[p] = 0;
        }
        if (pad_gh[p] && pad_ghx[p] > x)
            x = pad_ghx[p];
        pad_x[p] = x;
        if (pad_on[p]) {
            on |= (uint16_t)(1u << p);
            if (pad_held[p] || pad_gh[p]) {                /* what a lock keeps: the momentary presses */
                uint8_t q = (uint8_t)(x * 255.0f);
                rec.pads |= (uint16_t)(1u << p);
                if (q > rec.x[p])
                    rec.x[p] = q;
                if (pad_held[p]) {
                    prec.pads |= (uint16_t)(1u << p);
                    if (q > prec.x[p])
                        prec.x[p] = q;
                    prec_any = 1;
                }
            }
        }
        if (pad_gh[p])
            gh |= (uint16_t)(1u << p);
        if (pad_latch[p])
            la |= (uint16_t)(1u << p);
        /* edges */
        if (pad_on[p] && !was) {
            if (p == PAD_STRETCH) {
                head_t *h = &HD[cur];
                if (h->on && !h->grain) {
                    h->grain = 1;
                    h->gph = 0.0f;
                    h->gp[0] = h->gp[1] = h->pos;
                }
                h->life = -1;
            } else if (p == PAD_SCRATCH) {
                scr_ph = 0.0f;
                HD[cur].life = -1;
            } else if (p == PAD_STOP) {
                HD[cur].life = -1;
            }
        }
    }
    hold_heads = (uint8_t)(pad_on[PAD_STOP] || pad_on[PAD_SCRATCH] || pad_on[PAD_STRETCH]);
    roll_on = (uint8_t)(pad_on[PAD_ROLL] && !hold_heads);
    if (roll_on && !was_roll) {                            /* the roll takes the slice that sounds */
        head_t *h = &HD[cur];
        roll_k = 0;
        if (h->on && h->gt > 0.0f) {
            roll_brk = h->bi;
            roll_slice = h->slice;
            roll_start = sl_start(&BR[roll_brk], roll_slice);
        } else {
            roll_brk = cur_brk;
            roll_slice = base_slice();
            roll_start = sl_start(&BR[cur_brk], roll_slice);
        }
        roll_tick();
    }
    /* a time pad let go: back to the break (REVERSE too: its edge is in the main loop below) */
    if ((time_was && !hold_heads) || (was_roll && !roll_on && !hold_heads)) {
        if (roll_on)
            roll_tick();
        else if (nheld)
            trig_slice_at(cur_brk, held[cyc < nheld ? cyc : 0], 0.0f, held_amp[cyc < nheld ? cyc : 0], 1);
        else
            resync();
    }
    pv_ui.pads_on = on;
    pv_ui.pads_ghost = gh;
    pv_ui.pads_latched = la;
}

/* ================================================================ events ========================================= */
enum { EV_PLAY, EV_KEY, EV_PAD, EV_LATCH, EV_UNLATCH, EV_LOCK, EV_FILL, EV_TAPE, EV_WIPE, EV_RESET };
#define EVQ 64u
/* Two writers, a queue each, so neither waits for the other and there is no lock: [0] the main loop's, [1] the hands'
 * (pv_hand_*: the keys, read in a timer interrupt). The one reader, events() at the start of a block, takes both. */
static volatile uint32_t evq[2][EVQ];
static volatile uint32_t ev_w[2], ev_r[2];
static void ev_put(int q, uint32_t type, uint32_t a, uint32_t b, uint32_t c)
{
    uint32_t w = ev_w[q], nx = (w + 1u) & (EVQ - 1u);
    if (nx == ev_r[q])
        return;                                            /* full: the newest is dropped */
    evq[q][w] = type << 24 | (a & 255u) << 16 | (b & 255u) << 8 | (c & 255u);
    ev_w[q] = nx;
}
void pv_ev_play(int on) { ev_put(0, EV_PLAY, (uint32_t)on, 0, 0); }
void pv_ev_key(int slice, int down, int vel) { ev_put(0, EV_KEY, (uint32_t)slice, (uint32_t)down, (uint32_t)vel); }
void pv_ev_pad(int pad, int down) { ev_put(0, EV_PAD, (uint32_t)pad, (uint32_t)down, 0); }
void pv_ev_latch(int pad) { ev_put(0, EV_LATCH, (uint32_t)pad, 0, 0); }
void pv_ev_unlatch(void) { ev_put(0, EV_UNLATCH, 0, 0, 0); }
void pv_ev_lock(void) { ev_put(0, EV_LOCK, 0, 0, 0); }
void pv_ev_fill(int on) { ev_put(0, EV_FILL, (uint32_t)on, 0, 0); }
void pv_ev_tape(void) { ev_put(0, EV_TAPE, 0, 0, 0); }
void pv_ev_wipe(void) { ev_put(0, EV_WIPE, 0, 0, 0); }
void pv_hand_key(int slice, int down, int vel) { ev_put(1, EV_KEY, (uint32_t)slice, (uint32_t)down, (uint32_t)vel); }
void pv_hand_pad(int pad, int down) { ev_put(1, EV_PAD, (uint32_t)pad, (uint32_t)down, 0); }
void pv_hand_latch(int pad) { ev_put(1, EV_LATCH, (uint32_t)pad, 0, 0); }
void pv_ev_scene(const int16_t *v, int now)
{
    scene_ptr = v;
    if (now) {
        for (int i = 0; i < P_COUNT; i++)
            pv_val[i] = v[i];
        scene_due = 0;
        pv_ui.scene_gen++;
    } else {
        scene_due = 1;
    }
}
void pv_ev_reset(const int16_t *v)
{
    scene_ptr = v;
    ev_put(0, EV_RESET, 0, 0, 0);
}
void pv_seed(uint32_t s) { rng = rng_seed = s ? s : 1u; }

static void ghost_clear(void)
{
    memset(pad_gh, 0, sizeof pad_gh);
    memset(g_left, 0, sizeof g_left);
    memset(g_rest, 0, sizeof g_rest);
    g_cut_slice = g_cut_brk = -1;
    g_cut_left = 0;
    g_side = 0;
}
static void tape_wipe(void)
{
    tp_state = PV_TAPE_EMPTY;
    tp_fill = 0;
    tp_cnt = 0;
    tp_acc = 0.0f;
}
static void do_reset(void)
{
    const int16_t *v = scene_ptr;
    int i;
    if (v)
        for (i = 0; i < P_COUNT; i++)
            pv_val[i] = v[i];
    scene_due = 0;
    pv_ui.scene_gen++;
    memset(pad_latch, 0, sizeof pad_latch);
    memset(pad_on, 0, sizeof pad_on);                      /* a pad still held comes on again, as a new press */
    locked = 0;
    fill_on = 0;
    ghost_clear();
    rng = rng_seed;
    nz = 0x9e3779b9u;
    for (i = 0; i < PV_NPADS; i++)
        pad_xs[i] = pad_x[i] = pad_ghx[i] = 0.0f;
    hold_heads = roll_on = rev_was = 0;
    divem = dive_tgt = 1.0f;
    stopm = 1.0f;
    sgn = 1.0f;
    strm = 1.0f;
    scr_g = 1.0f;
    scr_ph = 0.0f;
    gate_e = 1.0f;
    wow_ph1 = wow_ph2 = 0.0f;
    for (i = 0; i < NHEAD; i++)
        HD[i].on = 0;
    ui_slice = -1;
    apply(blk_n);                                          /* the scene's numbers, before the tails are cleared to them */
    fx_clear();
    for (i = 0; i < 32; i++)
        rec_clear(&hist[i]);
    for (i = 0; i < PV_NSL; i++)
        rec_clear(&pat[i]);
    rec_clear(&rec);
    rec_clear(&prec);
    prec_any = 0;
    carry_slice = -1;
    step_acc = 0.0f;
    step_pos = step_len = 0;
    beat_off = 0;
    if (run) {                                             /* the break starts its bar again, and the tape loop with it */
        base_step = -1;
        gstep = 0xFFFFFFFFu;
        tp_beat0 = 0;
        tp_pos0 = 0.0f;
    }
}
static void tape_tap(void)
{
    if (tp_state == PV_TAPE_EMPTY)
        tp_state = PV_TAPE_WAIT;                           /* taken as soon as the bars are all there */
    else if (tp_state == PV_TAPE_WAIT)
        tp_state = PV_TAPE_EMPTY;
    else if (tp_state == PV_TAPE_PLAY) {
        tp_state = PV_TAPE_ADD;
        tp_left = tp_len;
        tp_last = -1;
        tp_dub_acc = 0.0f;
        tp_dub_n = 0;
    } else {
        tp_state = PV_TAPE_PLAY;
    }
}
static void events(void)
{
    int q = 1;                                             /* (the hands' first) */
    for (;;) {
        uint32_t e, type, a, b, c;
        int i;
        if (ev_r[q] == ev_w[q]) {
            if (q == 0)
                break;
            q = 0;
            continue;
        }
        e = evq[q][ev_r[q]];
        type = e >> 24;
        a = (e >> 16) & 255u;
        b = (e >> 8) & 255u;
        c = e & 255u;
        ev_r[q] = (ev_r[q] + 1u) & (EVQ - 1u);
        switch (type) {
        case EV_PLAY:
            if (a && !run) {
                run = 1;
                base_step = -1;
                gstep = 0xFFFFFFFFu;                        /* the first tick makes it 0 */
                step_pos = step_len = 0;
                step_acc = 0.0f;
                beat_off = 0;
                ghost_clear();
                rng = rng_seed;
                tp_beat0 = 0;                              /* the loop starts again with the break */
                tp_pos0 = 0.0f;
            } else if (!a && run) {
                run = 0;
                ghost_clear();
                for (i = 0; i < NHEAD; i++)
                    if (HD[i].on) {
                        HD[i].gt = 0.0f;
                        HD[i].gstep = -1.0f / 256.0f;
                    }
            }
            break;
        case EV_KEY:
            if (a >= PV_NSL)
                break;
            for (i = 0; i < nheld; i++)                    /* out of the list, wherever it was */
                if (held[i] == a) {
                    for (; i + 1 < nheld; i++) {
                        held[i] = held[i + 1];
                        held_amp[i] = held_amp[i + 1];
                    }
                    nheld--;
                    break;
                }
            if (b) {
                float amp = 0.45f + 0.75f * (float)(c > 127u ? 127u : c) * (1.0f / 127.0f);
                if (nheld < PV_NSL) {
                    held[nheld] = (uint8_t)a;
                    held_amp[nheld] = amp;
                    cyc = nheld++;
                }
                if (roll_on) {                             /* a key under a roll: the roll takes that slice */
                    roll_brk = cur_brk;
                    roll_slice = (int)a;
                    roll_start = sl_start(&BR[cur_brk], (int)a);
                    roll_k = 0;
                    roll_tick();
                } else {
                    if (hold_heads)
                        HD[cur].life = -1;
                    trig_slice_at(cur_brk, (int)a, 0.0f, amp, 1);
                    if (hold_heads)
                        HD[cur].life = -1;
                }
                if (run && step_len > 0 && step_pos * 10 > step_len * 7)
                    carry_slice = (int8_t)a;               /* late in the step: it is the next one's */
                else {
                    rec.slice = prec.slice = (int8_t)a;
                    rec.brk = -1;
                    prec_any = 1;
                }
            } else if (!nheld && !roll_on && !hold_heads) {
                resync();
            }
            break;
        case EV_PAD:
            if (a < PV_NPADS)
                pad_held[a] = (uint8_t)b;
            break;
        case EV_LATCH:
            if (a < PV_NPADS)
                pad_latch[a] ^= 1u;
            break;
        case EV_UNLATCH:
            memset(pad_latch, 0, sizeof pad_latch);
            break;
        case EV_LOCK:
            if (!locked)
                lock_take();
            locked ^= 1u;
            if (!locked)
                ghost_clear();
            break;
        case EV_FILL:
            fill_on = (uint8_t)a;
            break;
        case EV_TAPE:
            tape_tap();
            break;
        case EV_WIPE:
            tape_wipe();
            break;
        case EV_RESET:
            do_reset();
            break;
        default:
            break;
        }
    }
}

/* ================================================================ the block: heads =============================== */
static void heads(float *l, float *r, int i0, int m)
{
    for (int k = 0; k < NHEAD; k++) {
        head_t *h = &HD[k];
        float rs, as, g, gt, gs, amp, pl, pr, plt, prt;
        int32_t len;
        place_t pos;
        int i;
        if (!h->on)
            continue;
        len = h->len;
        rs = h->rs;
        as = h->as;
        g = h->g;
        gt = h->gt;
        gs = h->gstep;
        amp = h->amp * (1.0f / 32768.0f);
        pl = h->panl;
        pr = h->panr;
        plt = h->plt;
        prt = h->prt;
        pos = h->pos;
        for (i = i0; i < i0 + m; i++) {
            float s, tm = TM[i];
            if (!h->grain) {
                s = hd_read(h, pos);
            } else {                                       /* two grains half a window apart: their windows add to 1 */
                float ph = h->gph, ph1 = ph + 0.5f, w0, w1, d = rs * tm;
                if (ph1 >= 1.0f)
                    ph1 -= 1.0f;
                w0 = fsin(ph * 0.5f);
                w1 = fsin(ph1 * 0.5f);
                s = w0 * w0 * hd_read(h, h->gp[0]) + w1 * w1 * hd_read(h, h->gp[1]);
                pl_move(&h->gp[0], d, len);
                pl_move(&h->gp[1], d, len);
                ph += grain_inc;
                if (ph >= 1.0f) {                          /* a grain ends where its window is 0: it starts again at the place */
                    ph -= 1.0f;
                    h->gp[0] = pos;
                    if (grain_spray > 0.0f)
                        pl_move(&h->gp[0], noise() * grain_spray, len);
                } else if (ph >= 0.5f && ph - grain_inc < 0.5f) {
                    h->gp[1] = pos;
                    if (grain_spray > 0.0f)
                        pl_move(&h->gp[1], noise() * grain_spray, len);
                }
                h->gph = ph;
            }
            pl_move(&pos, as * tm, len);
            if (h->lpc < 1.0f) {
                h->lpz += h->lpc * (s - h->lpz);
                s = h->lpz;
            }
            if (g != gt) {
                g += gs;
                if (g >= 1.0f)
                    g = 1.0f;
                if (g <= 0.0f) {
                    g = 0.0f;
                    if (gt <= 0.0f) {
                        h->on = 0;
                        break;
                    }
                }
            }
            s *= g * amp * GE[i];
            pl += (plt - pl) * 0.006f;                     /* a slice that carried on: its pan glides over (4 ms) */
            pr += (prt - pr) * 0.006f;
            l[i] += s * pl;
            r[i] += s * pr;
            if (h->life > 0 && --h->life == 0) {
                gt = 0.0f;
                gs = -1.0f / 128.0f;
            }
        }
        h->pos = pos;
        h->panl = pl - plt < 0.001f && plt - pl < 0.001f ? plt : pl;
        h->panr = pr - prt < 0.001f && prt - pr < 0.001f ? prt : pr;
        h->g = g;
        h->gt = gt;
        h->gstep = gs;
    }
}

/* the time and the level of every sample of a stretch of the block */
static void time_fill(int i0, int m)
{
    float wow = 1.0f, gl = (float)step_len * gate_frac, ga = f_coef(0.0004f), gr = f_coef(0.004f);
    int stop = pad_on[PAD_STOP], scr = pad_on[PAD_SCRATCH], rev = pad_on[PAD_REVERSE];
    int gate_on = gate_frac < 0.995f && run && !hold_heads;
    if (age > 0.005f) {
        wow_ph1 += 0.55f * ISR * (float)m;
        wow_ph2 += 6.1f * ISR * (float)m;
        wow_ph1 -= (float)(int)wow_ph1;
        wow_ph2 -= (float)(int)wow_ph2;
        wow = 1.0f + age * (0.0045f * fsin(wow_ph1) + 0.0016f * fsin(wow_ph2));
    }
    for (int i = i0; i < i0 + m; i++) {
        float st, tgt, lvl = 1.0f;
        divem += (dive_tgt - divem) * dive_c;
        if (stop) {
            stopm -= brake_rate;
            if (stopm < 0.0f)
                stopm = 0.0f;
            st = stopm * stopm;
        } else {
            stopm += spin_rate;
            if (stopm > 1.0f)
                stopm = 1.0f;
            st = stopm;
        }
        if (st < 0.125f)
            lvl = st * 8.0f;                               /* a tape nearly still is nearly silent */
        if (scr) {
            float ph = scr_ph, half;
            tgt = ph < 0.5f ? scr_fac : -scr_fac;
            half = ph < 0.5f ? ph * 2.0f : ph * 2.0f - 1.0f;
            scr_g += ((half < scr_edge ? 0.0f : 1.0f) - scr_g) * 0.03f;
            lvl *= scr_g;
            ph += scr_inc;
            if (ph >= 1.0f)
                ph -= 1.0f;
            scr_ph = ph;
        } else {
            tgt = rev ? -1.0f : 1.0f;
            scr_g = 1.0f;
        }
        sgn += (tgt - sgn) * 0.02f;
        TM[i] = sgn * divem * st * wow;
        if (gate_on) {
            float open = (float)(step_pos + (i - i0)) < gl ? 1.0f : 0.0f;
            gate_e += (open - gate_e) * (open > gate_e ? ga : gr);
        } else {
            gate_e += (1.0f - gate_e) * ga;
        }
        GE[i] = gate_e * lvl;
    }
}

/* ================================================================ the block ====================================== */
void pv_begin(int n)
{
    blk_n = n < 1 ? 1 : n > PV_MAXBLOCK ? PV_MAXBLOCK : n;
    vb_cur ^= 1;
    events();
    apply(blk_n);
    {                                                      /* REVERSE let go: back to the break */
        uint8_t was = rev_was;
        pads_update();
        rev_was = pad_on[PAD_REVERSE];
        if (was && !rev_was && !hold_heads && !roll_on && !nheld)
            resync();
    }
    for (int k = 0; k < NHEAD; k++)
        if (HD[k].on)
            head_speeds(&HD[k]);
}

static void colours(float *l, float *r, int n)
{
    int i, c;
    float *ch[2];
    ch[0] = l;
    ch[1] = r;
    /* DRIVE */
    if (drive_g > 1.02f) {
        for (c = 0; c < 2; c++) {
            float *x = ch[c];
            for (i = 0; i < n; i++) {
                float u = x[i] * drive_g, y = f_tanh(u);
                if (drive_fold > 0.0f)
                    y += drive_fold * (fsin(u * 0.2f * (1.0f + drive_fold)) - y);
                x[i] = y * drive_mk;
            }
        }
    }
    /* the FILTER knob */
    if (dj_mode) {
        for (c = 0; c < 2; c++) {
            float *x = ch[c], i1 = dj1[c], i2 = dj2[c], v1, v2;
            for (i = 0; i < n; i++) {
                SVF_STEP(i1, i2, djc, x[i], v1, v2);
                x[i] = dj_mode == 1 ? v2 : x[i] - djc.k * v1 - v2;
            }
            dj1[c] = rest(i1);
            dj2[c] = rest(i2);
        }
    } else {
        dj1[0] = dj1[1] = dj2[0] = dj2[1] = 0.0f;
    }
    /* CRUSH: the sample held, then rounded to fewer steps */
    if (cr_q > 0.0f) {
        float ph = cr_ph, h0 = cr_hold[0], h1 = cr_hold[1], q = cr_q, iq = 1.0f / cr_q;
        for (i = 0; i < n; i++) {
            ph += cr_inc;
            if (ph >= 1.0f) {
                ph -= 1.0f;
                h0 = (float)(int)(l[i] * q + (l[i] < 0.0f ? -0.5f : 0.5f)) * iq;
                h1 = (float)(int)(r[i] * q + (r[i] < 0.0f ? -0.5f : 0.5f)) * iq;
            }
            l[i] = h0;
            r[i] = h1;
        }
        cr_ph = ph;
        cr_hold[0] = h0;
        cr_hold[1] = h1;
    }
    /* the FILTER pad */
    if (pf_mode) {
        for (c = 0; c < 2; c++) {
            float *x = ch[c], i1 = pf1[c], i2 = pf2[c], v1, v2;
            for (i = 0; i < n; i++) {
                SVF_STEP(i1, i2, pfc, x[i], v1, v2);
                x[i] = pf_mode == 1 ? v2 : x[i] - pfc.k * v1 - v2;
            }
            pf1[c] = rest(i1);
            pf2[c] = rest(i2);
        }
    } else {
        pf1[0] = pf1[1] = pf2[0] = pf2[1] = 0.0f;
    }
    /* AGE: duller, and a little hiss */
    if (age > 0.005f) {
        float hs, pk = 0.0f;
        for (i = 0; i < n; i += 8)
            if (l[i] > pk)
                pk = l[i];
            else if (-l[i] > pk)
                pk = -l[i];
        hiss_env += ((pk > 0.01f ? 1.0f : 0.0f) - hiss_env) * (pk > 0.01f ? 0.5f : 0.03f);   /* no tape running, no hiss */
        hs = age * age * 0.0035f * hiss_env;
        for (c = 0; c < 2; c++) {
            float *x = ch[c], z = age1[c];
            for (i = 0; i < n; i++) {
                z += age_lp * (x[i] - z);
                x[i] = z + hs * noise();
            }
            age1[c] = rest(z);
        }
    }
    /* COMB: what goes in while the pad is down rings on after it */
    {
        float in_t = pad_xs[PAD_COMB] > 0.002f ? 1.0f : 0.0f, pk = 0.0f;
        if (in_t > 0.0f || cb_quiet > 1e-5f) {
            for (i = 0; i < n; i++) {
                cb_in += (in_t - cb_in) * 0.002f;
                for (c = 0; c < 2; c++) {
                    float rp = (float)cb_w - cb_len[c], f, d, x = ch[c][i];
                    int a, b;
                    if (rp < 0.0f)
                        rp += (float)CB_N;
                    a = (int)rp;
                    f = rp - (float)a;
                    b = a + 1 >= CB_N ? 0 : a + 1;
                    d = cb_buf[c][a] + (cb_buf[c][b] - cb_buf[c][a]) * f;
                    cb_lp[c] += 0.55f * (d - cb_lp[c]);
                    cb_buf[c][cb_w] = x * cb_in * 0.5f + cb_lp[c] * cb_fb;
                    ch[c][i] = x * (1.0f - 0.35f * cb_in) + d * 0.9f;
                    if (d > pk)
                        pk = d;
                    else if (-d > pk)
                        pk = -d;
                }
                if (++cb_w >= CB_N)
                    cb_w = 0;
            }
            cb_quiet = pk > cb_quiet ? pk : cb_quiet * 0.9f + pk * 0.1f;
        }
    }
    /* ECHO and the VERB's send */
    {
        float es = pad_on[PAD_ECHO] ? 1.0f : 0.0f, vs = pad_on[PAD_VERB] ? 1.0f : 0.0f;
        float lpc = ec_tone < 0.0f ? 0.9f * f_exp2(ec_tone * 3.2f) + 0.02f : 0.92f;
        float hpc = ec_tone > 0.0f ? 0.004f + ec_tone * 0.22f : 0.004f;
        float *send = vb_send[vb_cur];
        int busy = es > 0.0f || ec_send > 0.0005f || ec_quiet < EC_N * 6;
        for (i = 0; i < n; i++) {
            float m = (l[i] + r[i]) * 0.5f;
            vb_in_gain += (vs - vb_in_gain) * 0.003f;
            send[i] = m * vb_in_gain;
            if (!busy)
                continue;
            ec_send += (es - ec_send) * 0.003f;
            ec_acc += m * ec_send;
            if (++ec_cnt >= 4) {                           /* a quarter-rate step of the tape */
                float x = ec_acc * 0.25f, ta, tb, fb, rp, f, wob;
                int a, b;
                ec_cnt = 0;
                ec_acc = 0.0f;
                ec_t += (ec_tgt - ec_t) * 0.0015f;         /* a change of time bends the pitch, as tape does */
                ec_wph += 0.9f * 4.0f * ISR;
                if (ec_wph >= 1.0f)
                    ec_wph -= 1.0f;
                wob = ec_wob * fsin(ec_wph);
                rp = (float)ec_w - ec_t - wob;
                while (rp < 0.0f)
                    rp += (float)EC_N;
                a = (int)rp;
                f = rp - (float)a;
                b = (a + 1) & (EC_N - 1);
                ta = ((float)ec_buf[a] + ((float)ec_buf[b] - (float)ec_buf[a]) * f) * (1.0f / 32767.0f);
                rp = (float)ec_w - 2.0f * ec_t - wob;
                while (rp < 0.0f)
                    rp += (float)EC_N;
                a = (int)rp;
                f = rp - (float)a;
                b = (a + 1) & (EC_N - 1);
                tb = ((float)ec_buf[a] + ((float)ec_buf[b] - (float)ec_buf[a]) * f) * (1.0f / 32767.0f);
                fb = tb * ec_r * ec_r;
                ec_lp += lpc * (fb - ec_lp);
                ec_hp += hpc * (ec_lp - ec_hp);
                fb = f_tanh((ec_lp - ec_hp) * 1.1f);
                ec_buf[ec_w] = q16(x + fb);
                ec_w = (ec_w + 1) & (EC_N - 1);
                ec_a0 = ec_a1;
                ec_a1 = ta * ec_r;
                ec_b0 = ec_b1;
                ec_b1 = tb * ec_r * ec_r;
                if (x > 0.0004f || x < -0.0004f || ta > 0.0004f || ta < -0.0004f || tb > 0.0004f || tb < -0.0004f)
                    ec_quiet = 0;
                else if (ec_quiet < EC_N * 8)
                    ec_quiet++;
            }
            {                                              /* back up to the full rate: a straight line between steps */
                float t = (float)(ec_cnt + 1) * 0.25f;
                float ea = ec_a0 + (ec_a1 - ec_a0) * t, eb = ec_b0 + (ec_b1 - ec_b0) * t;
                l[i] += ea * 1.25f + eb * 0.3f;
                r[i] += eb * 1.25f + ea * 0.3f;
            }
        }
    }
}

void pv_main(int n)
{
    int i = 0;
    if (n > PV_MAXBLOCK)
        n = PV_MAXBLOCK;
    memset(BL, 0, (size_t)n * sizeof(float));
    memset(BRt, 0, (size_t)n * sizeof(float));
    while (i < n) {
        int m = n - i, left;
        if (step_pos >= step_len)
            step_tick();
        if (roll_on && (float)step_pos >= roll_next)
            roll_tick();
        left = step_len - step_pos;
        if (left < m)
            m = left;
        if (roll_on) {
            left = (int)(roll_next - (float)step_pos) + 1;
            if (left < m)
                m = left;
        }
        if (m < 1)
            m = 1;
        time_fill(i, m);
        heads(BL, BRt, i, m);
        step_pos += m;
        i += m;
    }
    colours(BL, BRt, n);
    /* what the screen shows */
    {
        head_t *h = &HD[cur];
        const pv_brk_t *b = &BR[cur_brk];
        pv_ui.run = run;
        pv_ui.locked = locked;
        pv_ui.fill = fill_on;
        pv_ui.step = (uint8_t)(gstep & 15u);
        pv_ui.beat = (uint8_t)(run && ((gstep & 1u) == 0u));
        pv_ui.steps = run ? gstep : 0u;
        pv_ui.base_slice = (int8_t)(run ? base_slice() : -1);
        pv_ui.ghost_slice = g_cut_slice;
        pv_ui.key_slice = (int8_t)(nheld ? held[cyc < nheld ? cyc : 0] : -1);
        if (h->on && h->gt > 0.0f) {
            pv_ui.brk = (uint8_t)h->bi;
            pv_ui.slice = ui_slice;
            pv_ui.head = (uint16_t)(pl_f(h->pos) * 65535.0f / (float)h->len);
            pv_ui.head_fine = ((uint32_t)h->pos.i << 8) | (uint32_t)(h->pos.f * 256.0f);
        } else {
            pv_ui.brk = (uint8_t)cur_brk;
            pv_ui.slice = -1;
        }
        if (run && step_len > 0) {
            float p = ((float)base_slice() + (float)step_pos / (float)step_len) * sl_unit(b);
            pv_ui.base = (uint16_t)(wrapf(p, (float)b->len) * 65535.0f / (float)b->len);
        }
        pv_ui.decodes = n_decodes;
    }
}

/* the room has something in it (or had, in the last eight seconds): worth a core of its own */
int pv_verb_busy(void) { return vb_quiet <= (int)(SR * 8.0f); }

/* the room. Its input is the send of the block before; nothing here is touched by pv_main */
void pv_verb(int n)
{
    const float *in = vb_send[vb_cur ^ 1];
    int i;
    float pk = 0.0f;
    if (n > PV_MAXBLOCK)
        n = PV_MAXBLOCK;
    for (i = 0; i < n; i++)
        if (in[i] > pk)
            pk = in[i];
        else if (-in[i] > pk)
            pk = -in[i];
    if (pk > 0.0002f)
        vb_quiet = 0;
    else if (vb_quiet < (1 << 20))
        vb_quiet += n;
    if (vb_quiet > (int)(SR * 8.0f)) {                     /* nothing in it: nothing to do */
        memset(vb_wl, 0, (size_t)n * sizeof(float));
        memset(vb_wr, 0, (size_t)n * sizeof(float));
        return;
    }
    for (i = 0; i + 1 < n; i += 2) {
        float x = (in[i] + in[i + 1]) * 0.5f, a, y[4], s, ol, orr, e;
        int k, rp;
        /* gated: the room is open while hits come, and shut soon after */
        e = x < 0.0f ? -x : x;
        if (e > vb_env)
            vb_env = e;
        else
            vb_env *= 0.9995f;
        if (vb_gated) {
            if (e > 0.25f * vb_env && e > 0.01f)
                vb_hold = (int)(SR * 0.5f * 0.11f);
            if (vb_hold > 0) {
                vb_hold--;
                vb_gate += (1.0f - vb_gate) * 0.05f;
            } else {
                vb_gate *= 0.985f;
            }
        } else {
            vb_gate += (1.0f - vb_gate) * 0.05f;
        }
        /* two all-passes smear the hit */
        for (k = 0; k < 2; k++) {
            static const int APL[2] = { 157, 419 };
            rp = vb_apw - APL[k];
            if (rp < 0)
                rp += VB_AP;
            a = vb_ap[k][rp];
            s = x + a * 0.6f;
            vb_ap[k][vb_apw] = s;
            x = a - s * 0.6f;
        }
        if (++vb_apw >= VB_AP)
            vb_apw = 0;
        /* four lines; each takes the others' sum less its own (a Householder mix) */
        s = 0.0f;
        for (k = 0; k < 4; k++) {
            rp = vb_w - vb_len[k];
            if (rp < 0)
                rp += VB_N;
            vb_lpz[k] += vb_damp * (vb_line[k][rp] - vb_lpz[k]);
            y[k] = vb_lpz[k];
            s += y[k];
        }
        s *= 0.5f;
        for (k = 0; k < 4; k++)
            vb_line[k][vb_w] = x + (y[k] - s) * vb_fb[k];
        if (++vb_w >= VB_N)
            vb_w = 0;
        ol = (y[0] - y[2] + 0.5f * y[1]) * vb_gate * 0.7f;
        orr = (y[1] - y[3] + 0.5f * y[2]) * vb_gate * 0.7f;
        vb_wl[i] = (vb_o0l + ol) * 0.5f;
        vb_wl[i + 1] = ol;
        vb_wr[i] = (vb_o0r + orr) * 0.5f;
        vb_wr[i + 1] = orr;
        vb_o0l = ol;
        vb_o0r = orr;
    }
}

/* the tape's speed from here to the next beat: there it is exactly where the beat says. Called every block. */
static void tape_aim(void)
{
    float nominal = tp_spd * tp_per / (2.0f * sps), left, want, err, len = (float)tp_len, lim;
    int32_t nb;
    tp_inc = nominal;
    if (tp_state < PV_TAPE_PLAY || !run)
        return;                                            /* stopped, the loop runs on by itself */
    left = (float)(step_len - step_pos) + ((gstep & 1u) ? 0.0f : sps * (1.0f - swing));   /* to the next beat */
    if (left < 1.0f)
        left = 1.0f;
    nb = ((int32_t)(gstep >> 1) + 1 - tp_beat0) % (tp_beats * 2);
    if (nb < 0)
        nb += tp_beats * 2;
    want = tp_pos0 + (float)nb * tp_spd * tp_per;
    want -= len * (float)(int32_t)(want / len);
    if (want < 0.0f)
        want += len;
    err = want - pl_f(tp_pos) - nominal * left;            /* how far off it would land */
    err -= len * (float)(int32_t)(err / len);
    if (err > len * 0.5f)
        err -= len;
    if (err < -len * 0.5f)
        err += len;
    if (err > tp_per * 0.25f || err < -tp_per * 0.25f) {   /* far off (PLAY, a new SPEED): it goes there, through a dip */
        tp_pos = pl_at(want - nominal * left, tp_len);
        tp_dip = 0.0f;
        return;
    }
    lim = (nominal < 0.0f ? -nominal : nominal) * 0.03f;   /* else it leans that way, 3 % at most */
    err /= left;
    tp_inc = nominal + (err > lim ? lim : err < -lim ? -lim : err);
}
/* the loop's place is given, here and now: the beat's count starts from it */
static void tape_anchor(void)
{
    float into = run ? (float)(beat_off + step_pos) / (2.0f * sps) : 0.0f;
    tp_beat0 = run ? (int32_t)(gstep >> 1) : 0;
    tp_pos0 = pl_f(tp_pos) - into * tp_spd * tp_per;
    tp_spd_was = tp_spd;
}

/* the tape loop: one sample of it; live is what it hears */
static inline float tape_step(float live)
{
    float out, a, b;
    int ia, ib, ja, jb;
    if (tp_state == PV_TAPE_EMPTY || tp_state == PV_TAPE_WAIT) {
        tp_acc += live;
        if (++tp_cnt >= tp_div) {
            tp_buf[tp_w] = mu_enc((int)(f_clamp(tp_acc / (float)tp_div, -1.0f, 1.0f) * 32000.0f));
            if (++tp_w >= TP_N)
                tp_w = 0;
            if (tp_fill < TP_N)
                tp_fill++;
            tp_cnt = 0;
            tp_acc = 0.0f;
            if (tp_state == PV_TAPE_WAIT && tp_fill >= tp_len && tp_len > 64) {   /* the bars are there: it is a loop */
                static const uint8_t BARS[3] = { 1, 2, 4 };
                tp_org = tp_w - tp_len;
                if (tp_org < 0)
                    tp_org += TP_N;
                tp_pos.i = 0;
                tp_pos.f = 0.0f;
                tp_beats = BARS[ival(P_BARS)] * 4;
                tp_per = (float)tp_len / (float)tp_beats;
                tp_state = PV_TAPE_PLAY;
                tp_lp = 0.0f;
                tp_dip = 1.0f;
                tape_anchor();
                tape_aim();
            }
        }
        return 0.0f;
    }
    ia = tp_pos.i;
    ib = ia + 1 >= tp_len ? 0 : ia + 1;
    ja = tp_org + ia;
    if (ja >= TP_N)
        ja -= TP_N;
    jb = tp_org + ib;
    if (jb >= TP_N)
        jb -= TP_N;
    a = (float)MU[tp_buf[ja]];
    b = (float)MU[tp_buf[jb]];
    out = (a + (b - a) * tp_pos.f) * (1.0f / 32000.0f);
    if (tp_state == PV_TAPE_ADD) {                         /* a layer: what sounds joins what is there */
        if (ia != tp_last) {
            if (tp_last >= 0 && tp_dub_n) {
                float v = tp_dub_acc / (float)tp_dub_n;
                int j = tp_last, dir = tp_inc < 0.0f ? -1 : 1, guard = 0;
                while (j != ia && guard++ < 4) {           /* every sample the tape passed, also at DOUBLE */
                    int q = tp_org + j;
                    float old;
                    if (q >= TP_N)
                        q -= TP_N;
                    old = (float)MU[tp_buf[q]] * (1.0f / 32000.0f);
                    tp_buf[q] = mu_enc((int)(f_clamp(old * (1.0f - tp_fade) + v, -1.0f, 1.0f) * 32000.0f));
                    j += dir;
                    if (j >= tp_len)
                        j = 0;
                    else if (j < 0)
                        j = tp_len - 1;
                    if (--tp_left <= 0) {                  /* once round: the layer is on */
                        tp_state = PV_TAPE_PLAY;
                        break;
                    }
                }
            }
            tp_last = ia;
            tp_dub_acc = 0.0f;
            tp_dub_n = 0;
        }
        tp_dub_acc += live;
        tp_dub_n++;
    }
    pl_move(&tp_pos, tp_inc, tp_len);
    tp_dip += (1.0f - tp_dip) * 0.01f;
    tp_lp += (out - tp_lp) * (tp_div <= 2 ? 0.75f : tp_div <= 4 ? 0.5f : 0.3f);
    return tp_lp * tp_level * tp_dip;
}

void pv_end(float *l, float *r, int n)
{
    int i;
    float pk = 0.0f, rel = f_coef(0.09f);
    if (n > PV_MAXBLOCK)
        n = PV_MAXBLOCK;
    /* the tape's rate: the slowest that still holds BARS in its memory; a change of it starts the run-in again */
    {
        static const uint8_t D[8] = { 2, 3, 4, 6, 8, 12, 16, 24 };
        static const uint8_t BARS[3] = { 1, 2, 4 };
        float need = (float)BARS[ival(P_BARS)] * 8.0f * sps;
        int d = 24, k;
        for (k = 0; k < 8; k++)
            if (need / (float)D[k] <= (float)(TP_N - 2)) {
                d = D[k];
                break;
            }
        if (tp_state == PV_TAPE_EMPTY || tp_state == PV_TAPE_WAIT) {
            int want = (int)(need / (float)d + 0.5f);
            if (d != tp_div || want != tp_len) {
                tp_div = d;
                tp_len = want;
                tp_fill = 0;
                tp_cnt = 0;
                tp_acc = 0.0f;
            }
        }
    }
    if (tp_state >= PV_TAPE_PLAY) {
        if (tp_spd != tp_spd_was)                          /* a new SPEED: from where the loop is now */
            tape_anchor();
        tape_aim();
    }
    for (i = 0; i < n; i++) {
        float a = BL[i] + vb_wl[i], b = BRt[i] + vb_wr[i], t, e, g;
        t = tape_step((a + b) * 0.5f);
        a += t;
        b += t;
        /* the limiter: both sides together, fast down, slow back; then a soft ceiling */
        e = a < 0.0f ? -a : a;
        if (b > e)
            e = b;
        else if (-b > e)
            e = -b;
        if (e > lim_env)
            lim_env += (e - lim_env) * 0.25f;
        else
            lim_env += (e - lim_env) * rel;
        g = lim_env > 0.7f ? 0.7f / lim_env : 1.0f;
        a = f_tanh(a * g * 1.25f) * 0.97f;
        b = f_tanh(b * g * 1.25f) * 0.97f;
        l[i] = a;
        r[i] = b;
        e = a < 0.0f ? -a : a;
        if (e > pk)
            pk = e;
    }
    pv_ui.peak = (uint16_t)(pk * 1000.0f);
    pv_ui.tape = (uint8_t)tp_state;
    pv_ui.tape_div = (uint8_t)tp_div;
    pv_ui.tape_pos = (uint16_t)(tp_len > 0 && tp_state >= PV_TAPE_PLAY ? pl_f(tp_pos) * 65535.0f / (float)tp_len : 0.0f);
}

/* ================================================================ the start ====================================== */
void pv_init(const uint8_t *bank, float sr)
{
    const pv_bank_hdr_t *hd = (const pv_bank_hdr_t *)(const void *)bank;
    int i;
    SR = sr;
    ISR = 1.0f / sr;
    for (i = 0; i <= 1024; i++) {                          /* a sine by its series, a quarter at a time */
        int qd = (i >> 8) & 3, rr = i & 255;
        float x = (float)((qd & 1) ? 256 - rr : rr) * (1.5707963f / 256.0f), x2 = x * x;
        float y = x * (1.0f - x2 * (1.0f / 6.0f - x2 * (1.0f / 120.0f - x2 * (1.0f / 5040.0f - x2 * (1.0f / 362880.0f - x2 * (1.0f / 39916800.0f))))));
        SIN[i] = (qd & 2) ? -y : y;
    }
    for (i = 0; i < 256; i++) {                            /* mu-law back to 16 bits */
        int u = ~i & 255, s = (((u & 0x0F) << 3) + 0x84) << ((u >> 4) & 7);
        s -= 0x84;
        MU[i] = (int16_t)((u & 0x80) ? -s : s);
    }
    BK = bank;
    NB = hd->nbreaks;
    BR = (const pv_brk_t *)(const void *)(bank + sizeof(pv_bank_hdr_t));
    for (i = 0; i < P_COUNT; i++)
        pv_val[i] = (int16_t)pv_clamp(i, pv_pinfo[i].def);
    for (i = 0; i < PV_NPADS; i++)
        pv_press[i] = PV_NOPRESS;
    for (i = 0; i < NHEAD; i++) {
        memset(&HD[i], 0, sizeof HD[i]);
        for (int k = 0; k < NCH; k++)
            HD[i].tag[k] = -1;
        HD[i].b = &BR[0];
        HD[i].len = (int32_t)BR[0].len;
    }
    run = 0;                                               /* (everything, not only what a power-on left at zero:
                                                            * the simulator starts the engine again in one process) */
    nheld = cyc = 0;
    carry_slice = -1;
    ev_w[0] = ev_r[0] = ev_w[1] = ev_r[1] = 0;
    cur_brk = 0;
    scene_ptr = 0;
    memset(pad_held, 0, sizeof pad_held);
    do_reset();
    tape_wipe();
    memset((void *)&pv_ui, 0, sizeof pv_ui);
    pv_ui.slice = pv_ui.base_slice = pv_ui.ghost_slice = pv_ui.key_slice = -1;
    step_pos = 0;
    step_len = (int32_t)sps;
}
