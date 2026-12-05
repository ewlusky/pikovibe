/* PIKOVIBE for the VIBE FM - the kits made in code. No sample ships with the firmware (the SDK's rule and the
 * contest's), so at the start seven kits are played into memory: drums, and the band that plays along with them,
 * each kit at the tempo of the FM-1 edition's kit in the same place (so the sixteen factory scenes fit both), with
 * grooves A to D and a fill that is a transition (the band plays on into it). Every pattern and tune here is this
 * firmware's own. They become a bank in the FM-1's format (pv_bank.h: IMA ADPCM, a mark every 1024 samples, each
 * slice's start, kind and weight), so the FM-1 engine plays them unchanged. An eighth kit, LIVE, is the audio input's:
 * main.c records two bars into it.
 * SPDX-License-Identifier: MIT - Copyright (c) 2026 Evan (ewlusky). */
#include <stdint.h>
#include <stddef.h>
#include "kits.h"

void *memset(void *, int, size_t);
void *memcpy(void *, const void *, size_t);

#define KR 22050                         /* the kits' rate */
#define MAXLEN (KR * 6)                  /* the longest section: two bars at 97 is 4.95 s */
#define TAIL (KR / 2)                    /* what rings past the loop's end is folded onto its start */

/* --------------------------------------------------------------------------------------------------- maths --- */
static float fexp2(float x)              /* 2^x, good to about 1e-4 */
{
    union { float f; int32_t i; } u;
    float fi, f, p;
    int32_t i;
    if (x < -60.0f)
        return 0.0f;
    if (x > 60.0f)
        x = 60.0f;
    i = (int32_t)x;
    if ((float)i > x)
        i--;
    fi = (float)i;
    f = x - fi;
    p = 1.0f + f * (0.6931472f + f * (0.2402265f + f * (0.0555041f + f * (0.0096181f + f * 0.0013334f))));
    u.i = (i + 127) << 23;
    return u.f * p;
}
static float fsin(float t)               /* sin(2 pi t), t in turns */
{
    float x, x2;
    t -= (float)(int32_t)t;
    if (t < 0.0f)
        t += 1.0f;
    x = t < 0.5f ? t : t - 1.0f;             /* -0.5 .. 0.5 */
    x = x > 0.25f ? 0.5f - x : x < -0.25f ? -0.5f - x : x;   /* -0.25 .. 0.25 */
    x *= 6.2831853f;
    x2 = x * x;
    return x * (1.0f - x2 * (1.0f / 6.0f - x2 * (1.0f / 120.0f - x2 * (1.0f / 5040.0f))));
}
static float ftanh(float x)
{
    float x2;
    if (x > 3.0f)
        return 1.0f;
    if (x < -3.0f)
        return -1.0f;
    x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}
static float mtof(float n) { return 440.0f * fexp2((n - 69.0f) * (1.0f / 12.0f)); }
static float decay(float sec) { return sec <= 0.0f ? 0.0f : fexp2(-1.0f / (sec * (float)KR)); }   /* halves in sec */
static uint32_t rs = 0x2545F491u;
static float rnd(void)                    /* -1 .. 1 */
{
    rs ^= rs << 13;
    rs ^= rs >> 17;
    rs ^= rs << 5;
    return (float)(int32_t)rs * (1.0f / 2147483648.0f);
}
typedef struct { float lp, bp; } svf_t;  /* a Chamberlin state variable filter: enough for drums */
static float svf(svf_t *s, float in, float f, float q, int mode)   /* f = 2 sin(pi fc / sr); mode 0 lp 1 bp 2 hp */
{
    float hp;
    s->lp += f * s->bp;
    hp = in - s->lp - q * s->bp;
    s->bp += f * hp;
    return mode == 0 ? s->lp : mode == 1 ? s->bp : hp;
}
static float fcut(float hz) { float x = hz / (float)KR; return 2.0f * fsin(x * 0.5f); }

/* -------------------------------------------------------------------------------------------- the patterns --- */
/* Drums: one character a sixteenth (32 for two bars, 16 for a fill's bar): X accent, x played, g a ghost, . none.
 * Notes: 0..9 a b the semitones 0..11 above the kit's root, A..Z 12..37, - holds the note before, . silence.
 * Chords: two characters a chord, four to the two bars (two to a fill): the root as a note, then its kind:
 * M major, m minor, 7 dominant seventh, j major seventh, n minor seventh, 9 minor ninth, s sus2. */
typedef struct {
    const char *k, *s, *h, *o, *r;       /* kick, snare, closed hat, open hat, rim or shaker */
    const char *bass, *chord, *strum, *lead;   /* strum: when the chord is struck again (x), 0 = at each chord */
} sec_t;

enum { BS_NONE, BS_SUB, BS_REESE, BS_CHIP, BS_PLUCK, BS_UPRIGHT };
enum { CH_NONE, CH_PAD, CH_RHODES, CH_ORGAN, CH_GUITAR, CH_ARP, CH_STAB };
typedef struct {
    const char *name;
    int bpm10;
    float swing;                         /* how late every second sixteenth is, as a share of one */
    float kick_hi, kick_lo, kick_len;    /* the kick's pitch from, to, and its length */
    float sn_tone, sn_noise, sn_snap;    /* the snare's body, its noise's length, how bright */
    float hat_len, room, drive;
    int bass, root;                      /* the bass's voice and the kit's root (a MIDI note, for the bass) */
    int chord, lead;                     /* the chords' voice; lead 1: the chip lead */
    float band;                          /* the band's level against the drums */
    int nsec, nfill;
    sec_t sec[5];                        /* A..D, then the fill */
} kit_t;

#define N32 "................................"
#define N16 "................"
static const kit_t KITS[] = {
    {"JUNGLE", 1650, 0.06f, 190.0f, 50.0f, 0.30f, 190.0f, 0.18f, 1.0f, 0.05f, 0.16f, 1.4f, BS_SUB, 28, CH_PAD, 0, 0.55f, 3, 1, {
        {"X.........X.....X.X.......X.....", "....X..g.g..X..g....X..g.g..X...", "x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.", N32, N32,
         "0-------....0---3-------....3---", "0m0m8MaM", 0, 0},
        {"X.X.......X.X...X.X.......X..X..", "....X..g.g.gX.g.....X..g.g..X.gg", "x.xgx.x.x.xgx.x.x.xgx.x.x.xgx.x.", "..............X.................", N32,
         "0---0-..3---3-..5---5-..7-5-3-..", "0m3M5m3M", 0, 0},
        {"X.........X.........X........X..", "........X...............X.......", "gxgxgxgxgxgxgxgxgxgxgxgxgxgxgxgx", N32, "...g.......g.......g.......g....",
         "0-------------------3-------5---", "8M8MaMaM", 0, 0},
        {0},
        {"X.........X.....", "....X.gX.XgXXXXX", "x.x.x.x.........", N16, N16, "0-------5---7---", "0m7M", 0, 0}}},
    {"FUNK", 1130, 0.10f, 160.0f, 55.0f, 0.22f, 210.0f, 0.12f, 1.2f, 0.04f, 0.12f, 1.25f, BS_PLUCK, 33, CH_ORGAN, 0, 0.45f, 2, 0, {
        {"X......X..X.....X.....X...X.....", "....X..g...gX..g....X..g...gX...", "x.x.x.x.x.x.x...x.x.x.x.x.x.x...", "..............X...............X.", N32,
         "0..0..a.0.....5.0..0..a.0..3.5..", "07075757", "x.....x...x.....x.....x...x.....", 0},
        {"X.X....X..X...X.X.X....X..X.....", "....X..g.g.gX.g.....X..g.g.gX.gX", "xgxgxgxgxgxgx.xgxgxgxgxgxgxgx.xg", "............X..............X....", N32,
         "0..0..a.0..3.5..0..0..a.0.7.5.3.", "07075757", "x.....x...x.....x.....x...x.x...", 0},
        {0}, {0}, {0}}},
    {"CHIPHERO", 1600, 0.0f, 170.0f, 45.0f, 0.26f, 200.0f, 0.15f, 1.1f, 0.045f, 0.10f, 1.3f, BS_CHIP, 40, CH_ARP, 1, 0.75f, 4, 1, {
        {"X.......X.X.....X.......X.X.....", "....X.......X.......X.......X...", "x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.", N32, N32,
         "0.A.0.A.8.I.8.I.a.K.a.K.0.A.0.A.", "0m8MaM0m", 0, "H---H.F.D.C.A---a---a.C.D---C.A."},
        {"X.....X.X.X.....X.....X.X.X...X.", "....X.......X.......X.......X.XX", "x.x.x.x.x.x.x...x.x.x.x.x.x.x...", "..............X...............X.", N32,
         "5.F.5.F.8.I.8.I.a.K.a.K.b.L.b.L.", "5m8MaMbM", 0, "M---I.F.I---M.P.R---P.M.O---L---"},
        {"X...............X...............", "........X...............X.......", "x...x...x...x...x...x...x...x...", N32, N32,
         "8---8---a---a---0-------0---0---", "8MaM0m0m", 0, "M-------O-------P-------M-------"},
        {"X...X...X...X...X...X...X...X.X.", "....X.......X.......X.....X.X.XX", "gggggggggggggggggggggggggggggggg", N32, N32,
         "0A0A0A0A8I8I8I8IaKaKaKaKbLbLbLbL", "0m8MaMbM", 0, "T---T.R.P.O.M---K---K.O.P---O.L."},
        {"X.......X.X.....", "....X...XXXXXXXX", "x.x.x.x.........", N16, N16, "5.F.5.F.b.L.b.L.", "5mbM", 0, "F.H.I.K.L.M.O.P."}}},
    {"DISCO", 1190, 0.04f, 150.0f, 48.0f, 0.24f, 220.0f, 0.14f, 1.1f, 0.05f, 0.14f, 1.15f, BS_PLUCK, 38, CH_RHODES, 0, 0.6f, 4, 1, {
        {"X...X...X...X...X...X...X...X...", "....X.......X.......X.......X...", "g.g.g.g.g.g.g.g.g.g.g.g.g.g.g.g.", "..X...X...X...X...X...X...X...X.", N32,
         "0.A.0.A.5.F.5.F.0.A.0.A.5.F.5.F.", "0m570m57", "..x...x...x...x...x...x...x...x.", 0},
        {"X...X...X...X...X...X...X...X...", "....X.......X.......X.......X.g.", "gggggggggggggggggggggggggggggggg", "..X...X...X...X...X...X...X...X.", "...x......x....x...x......x....x",
         "3.D.3.D.a.K.a.K.0.A.0.A.0.A.2.3.", "3MaM0m0m", "x..x..x.x..x..x.x..x..x.x..x..x.", 0},
        {"X...X...X...X...X...X...X...X...", N32, "..x...x...x...x...x...x...x...x.", N32, N32,
         "0-------........5-------........", "0m0m5757", "x...............x...............", 0},
        {"X...X...X...X...X...X...X...X...", "....X.......X.......X.......X.XX", "gggggggggggggggggggggggggggggggg", "..X...X...X...X...X...X...X...X.", "x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.",
         "a.K.a.K.3.D.3.D.0.A.0.A.7.H.7.H.", "aM3M0m77", "..x...x...x...x...x...x...x...x.", 0},
        {"X...X...X...X...", "....X...X.X.XXXX", "g.g.g.g.........", "..X...X.........", N16, "a.K.a.K.7.H.7.H.", "aM77", "..x...x.x.x.x.x.", 0}}},
    {"DNBGUITAR", 1700, 0.0f, 180.0f, 52.0f, 0.22f, 230.0f, 0.13f, 1.3f, 0.035f, 0.12f, 1.35f, BS_REESE, 33, CH_GUITAR, 0, 0.6f, 4, 1, {
        {"X.........X.......X.....X.X.....", "....X..g....X..g....X..g....X.g.", "..x...x...x...x...x...x...x...x.", N32, "gggggggggggggggggggggggggggggggg",
         "0-------8-------3-------a-------", "0m8M3MaM", "x.....x.....x...x.....x.....x...", 0},
        {"X.X.......X.......X.X.....X.....", "....X..g.g..X..g....X..g.g..X.gX", "x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.", N32, "gggggggggggggggggggggggggggggggg",
         "5-------0-------8-------a-------", "5m0m8MaM", "x..x..x...x.x...x..x..x...x.x...", 0},
        {"X.........X..X....X........X....", "....X.......X.......X.......X...", "..x...x...x...x...x...x...x...x.", N32, N32,
         "8---------------a---------------", "8M3MaM0m", "x...............x...............", 0},
        {"X.X.....X.X.....X.X.....X.X.....", "....X..g....X.g.....X..g....XgXX", "x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.", "......X...............X.........", "gggggggggggggggggggggggggggggggg",
         "0---0---8---8---3---3---7---7---", "0m8M3M7M", "x.x...x.x.x...x.x.x...x.x.x...x.", 0},
        {"X.........X..X..", "....X..gX.XgXXXX", "x.x.x.x.x.......", N16, "gggggggg........", "5-------7-------", "5m7M", "x.x...x.x.x.x.x.", 0}}},
    {"BUMP", 970, 0.22f, 140.0f, 46.0f, 0.34f, 180.0f, 0.16f, 0.7f, 0.06f, 0.18f, 1.2f, BS_UPRIGHT, 29, CH_RHODES, 0, 0.7f, 4, 1, {
        {"X......X..X.....X.......X.X.....", "....X.......X.......X.......X...", "x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.", N32, N32,
         "0.....0.5.....5.a.....a.3...3.5.", "0n5na93j", "x.....x.........x.....x.........", 0},
        {"X......X..X.....X......X..X..X..", "....X......g.X......X......g.X...", "x.xgx.x.x.xgx.x.x.xgx.x.x.xgx.x.", "..............X.................", "......x.......x.......x.......x.",
         "3...3.5.8...8.7.0...0.3.5...5.7.", "3j8j0n5n", "x.....x.....x...x.....x.....x...", 0},
        {"X.......X.......X.......X.......", "....X.......X.......X.......X...", "..x...x...x...x...x...x...x...x.", N32, N32,
         "5-------a-------0-------0-------", "5na90n0n", "x...............x...............", 0},
        {"X......X..X...X.X......X..X.X...", "....X..g...gX.g.....X..g...gX.gg", "xgxgxgxgxgxgxgxgxgxgxgxgxgxgxgxg", "..............X...............X.", "...x......x.......x......x......",
         "0.....0.5.....5.a.....a.3.5.7.8.", "0n5na93j", "x...x.x.....x.x.x...x.x.....x.x.", 0},
        {"X......X..X.....", "....X......gX.XX", "x.x.x.x.x.x.....", N16, N16, "5.....5.a...a.b.", "5na9", "x.....x.....x...", 0}}},
    {"HYPER", 1930, 0.0f, 200.0f, 55.0f, 0.20f, 240.0f, 0.11f, 1.4f, 0.03f, 0.11f, 1.5f, BS_REESE, 26, CH_STAB, 0, 0.55f, 4, 1, {
        {"X..X..X...X..X..X..X..X...X..X..", "........X...............X.......", "x.xxx.xxx.xxx.xxx.xxx.xxx.xxx.xx", N32, N32,
         "0-------3-------8-------a-------", "0m3M8MaM", "x..x..x...x.....x..x..x...x.....", 0},
        {"X.X.......X.....X.X.......X.....", "....X..X.X..X..X....X..X.X..X.X.", "x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.", N32, N32,
         "0---0---3---3---8---8---a---a---", "0m0m8MaM", "x.......x.......x.......x.x.x.x.", 0},
        {"X...............X...............", N32, "g.g.g.g.g.g.g.g.g.g.g.g.g.g.g.g.", N32, N32,
         "3---------------8---------------", "3M8MaM0m", 0, 0},
        {"X.X..X..X.X..X..X.X..X..X.X..X..", "....X.......X.......X.......X.XX", "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx", N32, N32,
         "0-0-0-0-3-3-3-3-8-8-8-8-7-7-7-7-", "0m3M8M7M", "x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.", 0},
        {"X..X..X..X..X..X", "....X..XX.XXXXXX", "x.x.x.x.x.x.x.x.", N16, N16, "8-------7-------", "8M7M", "x.x.x.x.x.x.x.x.", 0}}},
};
#define NKITS ((int)(sizeof KITS / sizeof KITS[0]))

/* ------------------------------------------------------------------------------------------------- render --- */
static float buf[MAXLEN + TAIL];
static int blen;                         /* the section's length in samples (its two bars, or one) */

static float vel_of(char c) { return c == 'X' ? 1.0f : c == 'x' ? 0.7f : c == 'g' ? 0.3f : 0.0f; }
static int note_of(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c == 'a' || c == 'b')
        return 10 + c - 'a';
    if (c >= 'A' && c <= 'Z')
        return 12 + c - 'A';
    return -1;
}

static void add(int at, float v)
{
    if (at >= 0 && at < blen + TAIL)
        buf[at] += v;
}

enum { D_KICK, D_SNARE, D_HAT, D_OPEN, D_RIM, D_SHAKER };
static int drum_make(const kit_t *k, int kind, float *out, int cap)
{
    svf_t f1 = {0, 0}, f2 = {0, 0};
    float len = kind == D_KICK ? k->kick_len * 2.2f : kind == D_SNARE ? 0.35f : kind == D_OPEN ? 0.45f
              : kind == D_RIM ? 0.08f : kind == D_SHAKER ? 0.07f : k->hat_len * 3.0f;
    int n = (int)(len * (float)KR), i;
    if (n > cap)
        n = cap;
    float ph = 0.0f, ph2 = 0.0f, env = 1.0f, env2 = 1.0f, pe = 1.0f, tune = 1.0f + 0.01f * rnd();
    float de = decay(kind == D_KICK ? k->kick_len * 0.33f : kind == D_SNARE ? 0.045f : 0.02f);
    float dn = decay(kind == D_SNARE ? k->sn_noise * 0.4f : kind == D_OPEN ? 0.12f : kind == D_HAT ? k->hat_len * 0.35f
                     : kind == D_SHAKER ? 0.018f : 0.012f);
    float dp = decay(0.018f), fh = fcut(4500.0f), fb = fcut(kind == D_RIM ? 1800.0f : 1800.0f + 1500.0f * k->sn_snap);
    for (i = 0; i < n; i++) {
        float s = 0.0f;
        switch (kind) {
        case D_KICK: {
            float fq = (k->kick_lo + (k->kick_hi - k->kick_lo) * pe) * tune;
            ph += fq / (float)KR;
            s = fsin(ph) * env * 1.4f + rnd() * env2 * 0.25f;
            s = ftanh(s * 1.3f);
            pe *= dp;
            env *= de;
            env2 *= 0.93f;
            break;
        }
        case D_SNARE: {
            float nz = rnd();
            ph += k->sn_tone * tune / (float)KR;
            ph2 += k->sn_tone * 1.78f * tune / (float)KR;
            s = (fsin(ph) * 0.6f + fsin(ph2) * 0.3f) * env;
            s += (svf(&f1, nz, fb, 0.9f, 1) * 1.6f + svf(&f2, nz, fh, 0.7f, 2) * 0.6f * k->sn_snap) * env2;
            env *= de;
            env2 *= dn;
            break;
        }
        case D_HAT:
        case D_OPEN:
        case D_SHAKER: {
            static const float P[6] = {205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f};
            float m = 0.0f, t = (float)i / (float)KR;
            int j;
            if (kind != D_SHAKER)
                for (j = 0; j < 6; j++) {
                    float p = t * P[j] * 3.17f * tune;
                    p -= (float)(int32_t)p;
                    m += p < 0.5f ? 1.0f : -1.0f;
                }
            s = svf(&f1, m * 0.12f + rnd() * 0.7f, fh, 0.6f, 2) * env2 * (kind == D_SHAKER ? 0.35f : 0.45f);
            env2 *= dn;
            break;
        }
        default: {                       /* the rim: a click and a ring */
            ph += 1700.0f / (float)KR;
            s = (fsin(ph) * 0.5f + svf(&f1, rnd(), fb, 0.4f, 1)) * env2;
            env2 *= dn;
            break;
        }
        }
        out[i] = s;
    }
    return n;
}

/* each kit's drums are made once, two of each (a little apart in tune), and every hit is one of them */
#define DC_N (KR * 7 / 10)
static float dcache[6][2][DC_N];
static int dlen[6][2];
static const kit_t *dkit;
static void drum(const kit_t *k, int kind, int at, float vel)
{
    int i, v = rnd() > 0.0f, n;
    const float *d;
    if (dkit != k) {
        int a, b;
        for (a = 0; a < 6; a++)
            for (b = 0; b < 2; b++)
                dlen[a][b] = drum_make(k, a, dcache[a][b], DC_N);
        dkit = k;
    }
    d = dcache[kind][v];
    n = dlen[kind][v];
    for (i = 0; i < n; i++)
        add(at + i, d[i] * vel);
}

/* one note of the bass or the lead, from sample `at` for `n` samples (and its release after) */
static void tone(int voice, int lead, float note, float from, int at, int n, float lvl)
{
    int i, rel = KR / 40, len = n + rel;
    float ph = 0.0f, ph2 = 0.27f, env = 0.0f, cut = 1.0f, pl = 1.0f, hz = mtof(note), dcut = decay(0.05f);
    svf_t f = {0, 0};
    float dpl = decay(voice == BS_UPRIGHT ? 0.25f : 0.12f);
    if (lead)
        len = n + KR / 30;
    for (i = 0; i < len; i++) {
        float t = (float)i / (float)KR, nn = note, s;
        if (lead) {                      /* the chip lead: a slide from the note before, then a late vibrato */
            if (from > 0.0f && t < 0.045f)
                nn = from + (note - from) * (t / 0.045f);
            if (t > 0.16f) {
                float d = t - 0.16f;
                nn += 0.35f * (d < 0.15f ? d / 0.15f : 1.0f) * fsin(t * 6.0f);
            }
        }
        if (lead)
            hz = mtof(nn);
        ph += hz / (float)KR;
        ph -= (float)(int32_t)ph;
        env = i < n ? env + (1.0f - env) * 0.02f : env * 0.996f;
        if (lead) {
            s = (ph < 0.5f ? 0.5f : -0.5f) * env * 0.8f;
        } else {
            switch (voice) {
            case BS_SUB:
                s = (fsin(ph) + 0.15f * fsin(ph * 2.0f)) * env;
                break;
            case BS_REESE:
                ph2 += hz * 1.007f / (float)KR;
                ph2 -= (float)(int32_t)ph2;
                s = svf(&f, (ph - 0.5f) + (ph2 - 0.5f), fcut(320.0f + 220.0f * fsin(t * 0.7f)), 0.6f, 0) * env * 1.6f
                  + fsin(ph) * env * 0.6f;
                break;
            case BS_CHIP:
                s = (ph < 0.25f ? 0.5f : -0.5f) * env * 0.8f;
                break;
            case BS_PLUCK:
                s = svf(&f, (ph - 0.5f) * 1.4f, fcut(180.0f + 2600.0f * cut), 0.5f, 0) * env * 1.4f;
                cut *= dcut;
                break;
            default:                     /* BS_UPRIGHT: a round body, a thumb's attack */
                s = (fsin(ph) + 0.3f * fsin(ph * 2.0f) * pl) * env * pl * 1.1f;
                pl = 0.35f + (pl - 0.35f) * dpl;
                break;
            }
        }
        add(at + i, s * lvl);
    }
}

/* a chord of three or four notes, from `at`, for `n` samples */
static const int8_t CH_ST[][4] = {{0, 4, 7, -1}, {0, 3, 7, -1}, {0, 4, 7, 10}, {0, 4, 7, 11}, {0, 3, 7, 10}, {0, 3, 10, 14}, {0, 2, 7, -1}};
static int chord_kind(char c) { return c == 'M' ? 0 : c == 'm' ? 1 : c == '7' ? 2 : c == 'j' ? 3 : c == 'n' ? 4 : c == '9' ? 5 : c == 's' ? 6 : 0; }
static float ks[2048];                   /* a string for the guitar */
static void chord(int voice, int root, int kind, int at, int n, float lvl, float step)
{
    int v, i, nv = CH_ST[kind][3] < 0 ? 3 : 4;
    for (v = 0; v < nv; v++) {
        float note = (float)(root + CH_ST[kind][v]);
        float hz = mtof(note), ph = 0.17f * (float)v, ph2 = 0.0f, env = 0.0f, mod = 1.0f;
        int len = voice == CH_PAD ? n + KR / 4 : voice == CH_GUITAR ? n + KR / 8 : n + KR / 12, at2 = at;
        svf_t f = {0, 0};
        if (voice == CH_ARP)
            hz = mtof(note + 12.0f);
        if (voice == CH_GUITAR) {        /* a strum: each string a little later; Karplus-Strong */
            int p = (int)((float)KR / hz), w = 0;
            float last = 0.0f;
            if (p > 2047)
                p = 2047;
            for (i = 0; i < p; i++)
                ks[i] = rnd() * 0.8f;
            at2 = at + v * (KR / 160);
            for (i = 0; i < len; i++) {
                float x = ks[w], y = 0.5f * (x + last) * 0.996f;
                last = x;
                ks[w] = y;
                if (++w >= p)
                    w = 0;
                env = i < n ? 1.0f : env * 0.997f;
                add(at2 + i, x * env * lvl * 0.55f);
            }
            continue;
        }
        for (i = 0; i < len; i++) {
            float s;
            ph += hz / (float)KR;
            ph -= (float)(int32_t)ph;
            switch (voice) {
            case CH_PAD:
                env = i < n ? env + (1.0f - env) * 0.0006f : env * 0.9997f;
                ph2 += hz * 1.006f / (float)KR;
                ph2 -= (float)(int32_t)ph2;
                s = svf(&f, (ph - 0.5f) + (ph2 - 0.5f), fcut(900.0f), 0.8f, 0) * env * 0.45f;
                break;
            case CH_RHODES:              /* a tine: a sine bent by a sine that fades */
                env = i < n ? (i < 40 ? (float)i / 40.0f : env * 0.99993f) : env * 0.9985f;
                s = fsin(ph + 0.35f * mod * fsin(ph * 14.0f)) * env * 0.5f;
                mod *= 0.9993f;
                break;
            case CH_ORGAN:
                env = i < n ? env + (1.0f - env) * 0.05f : env * 0.996f;
                s = (fsin(ph) + 0.5f * fsin(ph * 2.0f) + 0.3f * fsin(ph * 3.0f)) * env * 0.3f;
                break;
            case CH_ARP: {               /* the chip's chord: one note at a time, a 32nd each */
                int slot = (int)((float)i / (step * 0.5f)) % nv;
                env = i < n ? 1.0f : env * 0.995f;
                s = slot == v ? (ph < 0.5f ? 0.4f : -0.4f) * env * (float)nv * 0.5f : 0.0f;
                break;
            }
            default:                     /* CH_STAB */
                env = i < n ? (i < 30 ? (float)i / 30.0f : env * 0.9996f) : env * 0.996f;
                s = svf(&f, ph - 0.5f, fcut(2400.0f * env + 300.0f), 0.5f, 0) * env * 0.5f;
                break;
            }
            add(at2 + i, s * lvl);
        }
    }
}

static void notes(const kit_t *k, const char *lane, int lead, int steps, const float *t16, float lvl)
{
    int i, from = -1;
    if (!lane)
        return;
    for (i = 0; i < steps; i++) {
        int nt = note_of(lane[i]), j;
        if (nt < 0)
            continue;
        for (j = i + 1; j < steps && lane[j] == '-'; j++)
            ;
        tone(k->bass, lead, (float)((lead ? 52 : k->root) + nt), from >= 0 ? (float)((lead ? 52 : k->root) + from) : 0.0f,
             (int)t16[i], (int)(t16[j] - t16[i]) - KR / 200, lvl);
        from = (j < steps && lane[j] == '.') ? -1 : nt;
        i = j - 1;
    }
}

/* the section: drums, band, the room and the tape; returns its length */
static void render(const kit_t *k, const sec_t *s, int steps)
{
    float six = 60.0f / ((float)k->bpm10 * 0.1f) / 4.0f * (float)KR, t16[33], peak = 0.0f, g, room = k->room;
    int i, nch = steps / 8;
    static float c1[1709], c2[2003], c3[2311], ap[389];
    int i1 = 0, i2 = 0, i3 = 0, ia = 0;
    float lpz = 0.0f, hpz = 0.0f, tn = ftanh(k->drive);
    blen = (int)(six * (float)steps + 0.5f);
    memset(buf, 0, sizeof buf);
    for (i = 0; i <= steps; i++)
        t16[i] = (float)i * six + ((i & 1) && i < steps ? k->swing * six : 0.0f);
    for (i = 0; i < steps; i++) {        /* the drums: played, not programmed (a few ms either way) */
        const char *L[5] = {s->k, s->s, s->h, s->o, s->r};
        int d;
        for (d = 0; d < 5; d++) {
            float v = L[d] ? vel_of(L[d][i]) : 0.0f;
            int kind = d == 4 ? (k->bpm10 >= 1600 ? D_SHAKER : D_RIM) : d;
            if (v <= 0.0f || (d == 2 && s->o && s->o[i] != '.'))
                continue;
            drum(k, kind, (int)(t16[i] + (float)KR * 0.002f * (rnd() + 1.0f)), v * (0.92f + 0.08f * rnd()));
        }
    }
    notes(k, s->bass, 0, steps, t16, k->band * 0.55f);
    if (k->lead)
        notes(k, s->lead, 1, steps, t16, k->band * 0.32f);
    if (k->chord && s->chord)
        for (i = 0; i < nch; i++) {      /* each chord for its two beats; struck again where the strum says */
            int root = note_of(s->chord[2 * i]), kind = chord_kind(s->chord[2 * i + 1]), a = i * 8, j;
            int base = (k->chord == CH_PAD ? 48 : k->chord == CH_ARP ? 64 : 57) + (root < 0 ? 0 : root) + (k->root % 12);
            if (root < 0)
                continue;
            if (base > 66)
                base -= 12;
            if (!s->strum) {
                chord(k->chord, base, kind, (int)t16[a], (int)(t16[a + 8] - t16[a]), k->band * 0.4f, six);
                continue;
            }
            for (j = a; j < a + 8; j++)
                if (s->strum[j] == 'x') {
                    int e = j + 1;
                    while (e < a + 8 && s->strum[e] != 'x')
                        e++;
                    chord(k->chord, base, kind, (int)t16[j], (int)((t16[e] - t16[j]) * 0.85f), k->band * 0.4f, six);
                }
        }
    for (i = 0; i < TAIL; i++)          /* what rang past the end: onto the start, so the loop joins */
        buf[i] += buf[blen + i];
    memset(c1, 0, sizeof c1);
    memset(c2, 0, sizeof c2);
    memset(c3, 0, sizeof c3);
    memset(ap, 0, sizeof ap);
    for (i = 0; i < blen; i++) {         /* the room is filled first, then the loop goes round once for real */
        float a = buf[i] < 0.0f ? -buf[i] : buf[i];
        if (a > peak)
            peak = a;
    }
    g = peak > 0.0f ? 1.0f / peak : 1.0f;
    {
        int pass;
        for (pass = 0; pass < 2; pass++)
            for (i = 0; i < blen; i++) {
                float x = buf[i] * g, y1 = c1[i1], y2 = c2[i2], y3 = c3[i3], rv, a, wet, y;
                c1[i1] = x + y1 * 0.6f;
                c2[i2] = x + y2 * 0.58f;
                c3[i3] = x + y3 * 0.56f;
                if (++i1 >= 1709) i1 = 0;
                if (++i2 >= 2003) i2 = 0;
                if (++i3 >= 2311) i3 = 0;
                rv = (y1 + y2 + y3) * 0.33f;
                a = ap[ia];
                ap[ia] = rv + a * 0.5f;
                rv = a - rv * 0.5f;
                if (++ia >= 389) ia = 0;
                wet = x + rv * room;
                lpz += (wet - lpz) * 0.62f;
                hpz += (lpz - hpz) * 0.004f;
                y = ftanh((lpz - hpz) * k->drive) / tn + rnd() * 0.0015f;
                if (pass == 1)
                    buf[i] = y;                  /* (the second time round: the room has its tail) */
            }
    }
    peak = 0.0f;
    for (i = 0; i < blen; i++) {
        float a = buf[i] < 0.0f ? -buf[i] : buf[i];
        if (a > peak)
            peak = a;
    }
    g = peak > 0.0f ? 0.70f / peak : 0.0f;   /* -3 dB, as the FM-1's bank is made */
    for (i = 0; i < blen; i++)
        buf[i] *= g;
}

/* ----------------------------------------------------------------------------------------- the bank's bytes --- */
static const int16_t STEPT[89] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107,
    118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963,
    1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894,
    6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794,
    32767};
static const int8_t IDXT[8] = {-1, -1, -1, -1, 2, 4, 6, 8};

static int adpcm_code(int x, int *pred, int *idx)
{
    int step = STEPT[*idx], diff = x - *pred, code = 0, d = step >> 3;
    if (diff < 0) {
        code = 8;
        diff = -diff;
    }
    if (diff >= step) { code |= 4; diff -= step; d += step; }
    if (diff >= step >> 1) { code |= 2; diff -= step >> 1; d += step >> 1; }
    if (diff >= step >> 2) { code |= 1; d += step >> 2; }
    *pred += (code & 8) ? -d : d;
    if (*pred > 32767) *pred = 32767;
    if (*pred < -32768) *pred = -32768;
    *idx += IDXT[code & 7];
    if (*idx < 0) *idx = 0;
    if (*idx > 88) *idx = 88;
    return code;
}

/* pcm (float -1..1, n samples) into ADPCM at mem + *off, its marks first; fills b's offsets */
uint32_t kits_encode(uint8_t *mem, uint32_t off, const float *pcm, uint32_t n, pv_brk_t *b)
{
    uint32_t nck = (n + PV_CK - 1) >> PV_CK_SHIFT, i, warm = n < 2048 ? n : 2048;
    pv_ck_t *ck = (pv_ck_t *)(void *)(mem + off);
    uint8_t *d;
    int pred = 0, idx = 20;
    for (i = n - warm; i < n; i++)       /* the state warmed over the loop's end, so the seam joins */
        adpcm_code((int)(pcm[i] * 32767.0f), &pred, &idx);
    b->ck_off = off;
    b->nck = (uint16_t)nck;
    off += nck * 4u;
    b->adpcm_off = off;
    d = mem + off;
    for (i = 0; i < n; i++) {
        int x = (int)(pcm[i] * 32767.0f), c;
        if ((i & (PV_CK - 1)) == 0) {
            ck[i >> PV_CK_SHIFT].pred = (int16_t)pred;
            ck[i >> PV_CK_SHIFT].index = (uint8_t)idx;
            ck[i >> PV_CK_SHIFT].zero = 0;
        }
        c = adpcm_code(x < -32768 ? -32768 : x > 32767 ? 32767 : x, &pred, &idx);
        if (i & 1u)
            d[i >> 1] |= (uint8_t)(c << 4);
        else
            d[i >> 1] = (uint8_t)c;
    }
    off += (n + 1u) >> 1;
    return (off + 3u) & ~3u;
}

/* the outline for the screen, and each slice's kind and weight from the sound (a recorded loop: main.c) */
void kits_marks(const float *pcm, uint32_t n, pv_brk_t *b)
{
    uint32_t i, c, nsl = b->beats == 4 ? 8u : 16u;
    float mx = 1e-9f, lo_mx = 1e-9f, hi_mx = 1e-9f, tot[16], lo[16], hi[16];
    for (c = 0; c < PV_ENV_N; c++) {
        uint32_t a = c * n / PV_ENV_N, e = (c + 1) * n / PV_ENV_N;
        float m = 0.0f, s;
        for (i = a; i < e; i++)
            m = m > (pcm[i] < 0 ? -pcm[i] : pcm[i]) ? m : (pcm[i] < 0 ? -pcm[i] : pcm[i]);
        s = m;                           /* sqrt, by two Newton steps from a fair guess */
        if (s > 0.0f) {
            float r = 0.5f * (1.0f + s);
            r = 0.5f * (r + s / r);
            r = 0.5f * (r + s / r);
            s = 0.5f * (r + s / r);
        }
        b->env[c] = (uint8_t)(s * 255.0f > 255.0f ? 255.0f : s * 255.0f);
    }
    for (i = 0; i < nsl; i++) {          /* 60 ms from each hit: all, the low end, the top */
        uint32_t a = b->hit[i], j, w = KR * 6 / 100;
        svf_t f1 = {0, 0}, f2 = {0, 0};
        float t = 0.0f, l = 0.0f, h = 0.0f, fl = fcut(150.0f), fh = fcut(3500.0f);
        for (j = 0; j < w; j++) {
            float x = pcm[(a + j) % n], xl = svf(&f1, x, fl, 1.0f, 0), xh = svf(&f2, x, fh, 0.7f, 2);
            t += x * x;
            l += xl * xl;
            h += xh * xh;
        }
        tot[i] = t;
        lo[i] = l;
        hi[i] = h;
        mx = t > mx ? t : mx;
        lo_mx = l > lo_mx ? l : lo_mx;
        hi_mx = h > hi_mx ? h : hi_mx;
    }
    for (i = 0; i < nsl; i++) {
        float rel = tot[i] / mx;
        b->weight[i] = (uint8_t)(rel >= 1.0f ? 255 : 255.0f * (rel > 0.0f ? rel : 0.0f));
        b->kind[i] = rel < 0.03f ? PV_KIND_REST : lo[i] / lo_mx >= 0.36f ? PV_KIND_KICK
                   : hi[i] > 0.3f * tot[i] ? PV_KIND_HAT : PV_KIND_SNARE;
    }
    if (nsl == 8)
        for (i = 0; i < 8; i++) {
            b->kind[8 + i] = b->kind[i];
            b->weight[8 + i] = b->weight[i];
        }
}

static void put_name(char *d, const char *s, int max)
{
    int i;
    for (i = 0; i < max - 1 && s[i]; i++)
        d[i] = s[i];
    for (; i < max; i++)
        d[i] = 0;
}

/* the whole bank: the seven kits and LIVE at the end. Returns its size (0: no room) */
uint32_t kits_build(uint8_t *mem, uint32_t cap)
{
    pv_bank_hdr_t *hd = (pv_bank_hdr_t *)(void *)mem;
    int nb = 1, nk = NKITS + 1, ki, si, b = 0;
    uint32_t off;
    pv_brk_t *br;
    pv_kit_t *kt;
    for (ki = 0; ki < NKITS; ki++)
        nb += KITS[ki].nsec + KITS[ki].nfill;
    off = (uint32_t)(sizeof *hd + (size_t)nb * sizeof(pv_brk_t) + (size_t)nk * sizeof(pv_kit_t));
    if (off > cap)
        return 0;
    memset(mem, 0, off);
    br = (pv_brk_t *)(void *)(mem + sizeof *hd);
    kt = (pv_kit_t *)(void *)(br + nb);
    for (ki = 0; ki < NKITS; ki++) {
        const kit_t *k = &KITS[ki];
        put_name(kt[ki].name, k->name, 12);
        kt[ki].nsec = (uint8_t)k->nsec;
        kt[ki].nfill = (uint8_t)k->nfill;
        kt[ki].bpm10 = (uint16_t)k->bpm10;
        for (si = 0; si < k->nsec + k->nfill; si++) {
            const sec_t *s = &k->sec[si < k->nsec ? si : 4];
            int fill = si >= k->nsec, steps = fill ? 16 : 32, i, nsl = fill ? 8 : 16;
            pv_brk_t *e = &br[b];
            char nm[12] = {0};
            put_name(nm, k->name, 9);
            for (i = 0; nm[i]; i++)
                ;
            nm[i] = '_';
            nm[i + 1] = fill ? 'F' : (char)('A' + si);
            memcpy(e->name, nm, 12);
            render(k, s, steps);
            if (off + (uint32_t)blen + 4096u > cap)
                return 0;
            e->len = (uint32_t)blen;
            e->rate = KR;
            e->bpm10 = (uint16_t)k->bpm10;
            e->beats = (uint8_t)(fill ? 4 : 8);
            e->flags = (uint8_t)(fill ? PV_BRK_FILL : 0);
            for (i = 0; i < nsl; i++)    /* the slices are the eighth notes: the patterns are made on them */
                e->hit[i] = (uint32_t)((uint64_t)(uint32_t)blen * (uint32_t)i / (uint32_t)nsl);
            for (i = nsl; i < 16; i++)
                e->hit[i] = e->hit[i - 8] + (uint32_t)blen;
            kits_marks(buf, (uint32_t)blen, e);
            for (i = 0; i < nsl; i++) {  /* the kinds as the pattern has them, where it says (the band can blur the sound's) */
                char kk = s->k[2 * i], ss = s->s[2 * i];
                int kind = vel_of(kk) >= 0.7f ? PV_KIND_KICK : vel_of(ss) >= 0.7f ? PV_KIND_SNARE : e->kind[i];
                e->kind[i] = (uint8_t)kind;
                if (nsl == 8)
                    e->kind[8 + i] = (uint8_t)kind;
            }
            off = kits_encode(mem, off, buf, (uint32_t)blen, e);
            if (fill)
                kt[ki].fill[si - k->nsec] = (uint8_t)b;
            else
                kt[ki].sec[si] = (uint8_t)b;
            b++;
        }
    }
    off = kits_live(mem, off, cap, &br[b], &kt[NKITS], (uint8_t)b);
    if (!off)
        return 0;
    memcpy(hd->magic, "PVB2", 4);
    hd->nbreaks = (uint16_t)nb;
    hd->ck_shift = PV_CK_SHIFT;
    hd->nkits = (uint16_t)nk;
    hd->size = off;
    return off;
}

/* LIVE: one groove of two bars at 120 (whatever the tempo it was played at: main.c fits the take to it), silent,
 * with room behind it for two takes (the one that plays and the next). Returns the end, 0: no room */
uint32_t kits_live_take(void) { return ((KITS_LIVE_LEN + PV_CK - 1) / PV_CK * 4u + KITS_LIVE_LEN / 2u + 3u) & ~3u; }
uint32_t kits_live(uint8_t *mem, uint32_t off, uint32_t cap, pv_brk_t *e, pv_kit_t *k, uint8_t place)
{
    uint32_t i, need = 2u * kits_live_take();
    if (off + need > cap)
        return 0;
    memset(e, 0, sizeof *e);
    memset(k, 0, sizeof *k);
    put_name(e->name, "LIVE_A", 12);
    put_name(k->name, "LIVE IN", 12);
    k->nsec = 1;
    k->sec[0] = place;
    k->bpm10 = 1200;
    e->len = KITS_LIVE_LEN;
    e->rate = KR;
    e->bpm10 = 1200;
    e->beats = 8;
    for (i = 0; i < 16; i++) {
        e->hit[i] = KITS_LIVE_LEN * i / 16u;
        e->kind[i] = PV_KIND_REST;
    }
    e->nck = (uint16_t)((KITS_LIVE_LEN + PV_CK - 1) / PV_CK);
    e->ck_off = off;
    memset(mem + off, 0, need);          /* silence: every mark 0, 0 and every code 0 */
    e->adpcm_off = off + (uint32_t)e->nck * 4u;
    return off + need;
}

int kits_rate(void) { return KR; }
