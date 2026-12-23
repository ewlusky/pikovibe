/* PIKOVIBE for the FM-1 - YOURS on the FM-1: the kit of one's own (pv_user.h) found at the start, made by RESAMPLE
 * (GLO held: the tape's loop becomes the next groove of the kit TAPE) and written from a computer (SysEx F0 7D 50 56).
 * SPDX-License-Identifier: MIT - Copyright (c) 2026 Evan (ewlusky).
 * Included once by app.c, on the FM-1 alone (not the VIBE's). Main loop only, as the flash calls must be.
 *
 * The flash is changed so that the newest whole directory always holds: a section's pieces are written where no
 * directory in force reads (sectors the newest leaves free, or made free first by a directory without the sections
 * that give way), and a directory goes into the other copy, its head last. What the engine reads is let go of first
 * (pv_user, then pv_user_now) before its sectors are erased.
 *
 * The computer's protocol (as AFTERGLOW's bank writer, tools/bank/send.html, which is proven on the FM-1): numbers in
 * 7-bit groups, low first (5 for 32 bits, 2 for 14); data 7 bytes to 8 (a byte of the seven's top bits first).
 *   01 HELLO               -> 11: 2 (the protocol: 1 until 4.5, which had no READ and no SCENES), writing (1 a kit,
 *                             2 the scenes), pieces (2), used (2), sections, from, the kit's name
 *   02 BEGIN total crc     -> 12 status: the image coming, total bytes (the directory's 3,584 and whole pieces), its
 *                             CRC-32; YOURS goes (both directories erased) until END
 *   03 DATA off n bytes    -> 13 off status: n bytes (512 at most) at off; each sector erased as the data first reaches it
 *                             (after SCENES the bytes are only gathered: nothing is written before END)
 *   04 END                 -> 14 status: the CRC checked over what came, the kit checked (pvu_check), its directory
 *                             written, and YOURS is there: the kit in hand (KIT 10), TEMPO at the tempo it was
 *                             played at (from 4.5). After SCENES: the CRC, then the scenes checked as the
 *                             store's are at power-on (an older version's are grown, every number brought into its
 *                             range), saved, and the FM-1 goes to them as it goes to the factory's (FX and SAVE held)
 *   05 ERASE               -> 15 status: YOURS gone
 *   06 READ what off n     -> 16 what off status [n bytes]: n bytes (256 at most) at off, for a computer to keep.
 *                             what 0: kit 10 as DATA sends one, the directory in force (off under 3,584), then the
 *                             ring's pieces by their place (a read stays inside the directory or one piece). what 1:
 *                             the sixteen scenes as SAVE keeps them. Nothing on the FM-1 changes: it may play
 *   07 SCENES total crc    -> 17 status: the sixteen scenes coming, as READ gave them (DATA, then END), total bytes
 *                             with this CRC-32. STOP first; nothing on the FM-1 changes before END has passed them
 * Statuses: 0 ok, 1 not writing, 2 too big or out of range, 3 the flash refused, 4 a bad frame, 5 the CRC does not
 * match, 6 the kit does not check (or: these are not scenes this version takes), 7 busy (a RESAMPLE under way, the
 * engine has not let go yet, or the last answer is not out yet: ask again), 8 it plays (STOP first), 9 nothing
 * there (READ with no kit 10). */
#include "fastmath.h"                       /* fm1-base's maths: the firmware links no libm */
#include "pv_user.h"

static const uint8_t *yw_win;                    /* the window as the flash maps it (0: none, YOURS never comes) */
static int8_t yw_cur = -1;                       /* the directory copy in force (0, 1), -1: none */
static uint8_t yw_let;                           /* pv_user was told: none (and has to take it before a sector goes) */
static uint32_t yw_dirbuf[PVU_USE / 4u];         /* a directory being made or coming */
typedef char yw_scenes_fit[sizeof(pk_store_t) <= PVU_USE ? 1 : -1];   /* (and the scenes, when a computer puts them back) */
#define yw_dir ((uint8_t *)yw_dirbuf)

static const uint8_t *yw_piece(uint32_t q) { return yw_win + pvu_piece_off(q); }
static const uint8_t *yw_copy(int c) { return yw_win + (uint32_t)c * 0x1000u; }
static const pvu_head_t *yw_head(void) { return yw_cur < 0 ? 0 : (const pvu_head_t *)(const void *)yw_copy(yw_cur); }
static const pv_bank_hdr_t *yw_bank(void) { return (const pv_bank_hdr_t *)(const void *)(yw_copy(yw_cur) + sizeof(pvu_head_t)); }
static const char *yw_name(void)                 /* the kit's name, as its directory has it ("" none) */
{
    const pv_bank_hdr_t *b;
    if (yw_cur < 0)
        return "";
    b = yw_bank();
    return ((const pv_kit_t *)(const void *)((const pv_brk_t *)(const void *)(b + 1) + b->nbreaks))->name;
}

static void yw_attach(void)                      /* the newest whole directory, to the engine */
{
    const pv_bank_hdr_t *b, *best = 0;
    uint32_t bs = 0;
    int c;
    yw_cur = -1;
    for (c = 0; yw_win && c < 2; c++)
        if (!pvu_check(yw_copy(c), &b)) {
            uint32_t sq = pvu_rd32(yw_copy(c) + 4);
            if (!best || (int32_t)(sq - bs) > 0) {
                best = b;
                bs = sq;
                yw_cur = (int8_t)c;
            }
        }
    pv_user((const uint8_t *)best, best ? yw_piece : 0);
    yw_let = best == 0;
}

static void yw_init(void)
{
    const uint8_t *p = plat_data(PVU_LO);
    yw_win = p && plat_data(PVU_LO + PVU_SECS * 0x1000u - 1u) == p + PVU_SECS * 0x1000u - 1u ? p : 0;
    yw_attach();
}

static int yw_letgo(void)                        /* the engine lets go of YOURS: 1 once it has */
{
    if (!yw_let) {
        pv_user(0, 0);
        yw_let = 1;
    }
    return pv_user_now();
}

/* yw_dir's directory into copy c (its head's magic, len, sums made here; the head written last), then read back */
static int yw_dir_write(int c, uint32_t len)
{
    uint32_t at = PVU_LO + (uint32_t)c * 0x1000u;
    pvu_head_t h;
    memcpy(&h, yw_dir, sizeof h);
    h.magic = PVU_MAGIC;
    h.len = len;
    h.crc = pvu_crc(0, yw_dir + sizeof h, len);
    memcpy(yw_dir, &h, sizeof h);
    h.hcrc = pvu_crc(0, yw_dir, 28);
    memcpy(yw_dir, &h, sizeof h);
    if (plat_data_erase(at) || plat_data_write(at + (uint32_t)sizeof h, yw_dir + sizeof h, len) ||
        plat_data_write(at, yw_dir, (uint32_t)sizeof h))
        return -1;
    return pvu_diff(plat_data(at), yw_dir, sizeof h + len) ? -1 : 0;
}

/* ------------------------------------------------------------------------ RESAMPLE --- */
/* The tape's loop (two bars of it, from a bar's start; one bar if it holds one) becomes a groove: at the tape's rate,
 * or half of it when that would take more than half the ring; brought to the kits' loudness; cut in sixteen slices
 * on the eighth notes (eight for a bar), each marked kick, snare or hat as the bank's are; its pieces coded as the
 * bank's are (IMA ADPCM, a mark every PV_CK samples). It goes after the kit TAPE's grooves, the oldest giving way
 * when there are four or the ring has no room; a kit from a computer is replaced, on a second hold. */
enum { RS_OFF, RS_DROP, RS_CODE, RS_DIR };
static struct {
    uint8_t step, fresh, nkeep, from_old;        /* the job's step; a kit of its own (no grooves kept); kept, from */
    uint32_t arm;                                /* a computer's kit: replaced on a hold before then (ms) */
    pv_tape_t t;
    int32_t k, n, np, at, j;                     /* the tape's samples to one; samples; pieces; the first's place; next */
    int32_t len, bar;                            /* the loop's samples taken, from */
    float g;                                     /* to the kits' loudness */
    int pred, idx;                               /* the coder */
    uint16_t first, used, tapes;                 /* the ring and the count once it is done */
    uint32_t seq, ckat, len_dir;                 /* the new directory: its seq, where the new section's marks go, its bytes */
    pv_brk_t nb;                                 /* the new section */
} yw_rs;
/* a kit on its way from a computer (below). It is here because the two share yw_dir and the ring: a take that starts
 * ends a transfer under way (its DATA and END are then answered 1, not writing), and BEGIN waits for a take to end */
static struct {
    uint8_t writing;
    uint8_t go;                                  /* a kit came whole: KIT and TEMPO go to it once the engine has it */
    uint32_t total, crc;
    uint32_t erased;                             /* the ring's sectors erased since BEGIN, a bit each */
    uint8_t buf[PVU_PIECE];
} yw_up;

static float yw_at(int32_t i)                    /* sample i of the groove, from the tape (0..1 a side) */
{
    const pv_tape_t *t = &yw_rs.t;
    int32_t j, p = yw_rs.bar + i * yw_rs.k, s = 0;
    for (j = 0; j < yw_rs.k; j++) {
        int32_t q = (p + j) % t->len + t->org;
        if (q >= t->size)
            q -= t->size;
        s += t->mu[t->buf[q]];
    }
    return (float)s * (1.0f / 32768.0f) / (float)yw_rs.k;
}

typedef struct {
    float b0, b1, b2, a1, a2, z1, z2;
} yw_bq_t;
static void yw_bq(yw_bq_t *q, int hp, float f, float rate)   /* a biquad (RBJ, Q 0.707): low or high pass at f */
{
    float w = 6.2831853f * (f < 0.45f * rate ? f : 0.45f * rate) / rate, c = fm_cosf(w), al = fm_sinf(w) * 0.70710678f,
          a0 = 1.0f + al;
    q->b0 = (hp ? 1.0f + c : 1.0f - c) * 0.5f / a0;
    q->b1 = (hp ? -2.0f : 2.0f) * q->b0;
    q->b2 = q->b0;
    q->a1 = -2.0f * c / a0;
    q->a2 = (1.0f - al) / a0;
    q->z1 = q->z2 = 0.0f;
}
static inline float yw_run(yw_bq_t *q, float v)
{
    float y = q->b0 * v + q->z1;
    q->z1 = q->b1 * v - q->a1 * y + q->z2;
    q->z2 = q->b2 * v - q->a2 * y;
    return y;
}

/* the slices on the eighth notes (the tape is in time with them), each one's kind and weight as tools/prep_bank.py's
 * classify() gives the bank's (and the kit page's): 60 ms from its start, its low (under 150 Hz), middle (180 to
 * 2,500) and top (over 4 kHz), each read against the loudest it gets in this loop; the outline; the level.
 * -> the loop's peak, as it is on the tape */
static float yw_mark(pv_brk_t *b)
{
    int32_t n = yw_rs.n, ns = b->beats == 8 ? 16 : 8, s, i, wl = (int32_t)((float)b->rate * 0.06f);
    float f[16][4], mx = 1e-12f, lmx = 1e-12f, mmx = 1e-12f, pk = 1e-9f, sum = 0.0f;
    for (s = 0; s < ns; s++)
        b->hit[s] = (uint32_t)((int64_t)n * s / ns);
    for (s = ns; s < 16; s++)
        b->hit[s] = b->hit[s - ns] + (uint32_t)n;
    for (i = 0; i < n; i++) {
        float x = yw_at(i);
        sum += x * x;
        if ((x < 0.0f ? -x : x) > pk)
            pk = x < 0.0f ? -x : x;
    }
    for (s = 0; s < ns; s++) {
        yw_bq_t fl, fa, fb, fh;
        float tot = 1e-12f, lo = 0.0f, mid = 0.0f, hi = 0.0f;
        yw_bq(&fl, 0, 150.0f, (float)b->rate);
        yw_bq(&fa, 1, 180.0f, (float)b->rate);
        yw_bq(&fb, 0, 2500.0f, (float)b->rate);
        yw_bq(&fh, 1, 4000.0f, (float)b->rate);
        for (i = 0; i < wl; i++) {
            float v = yw_at(((int32_t)b->hit[s] + i) % n) * (0.5f - 0.5f * fm_cosf(6.2831853f * (float)i / (float)(wl - 1)));
            float l = yw_run(&fl, v), m = yw_run(&fb, yw_run(&fa, v)), h = yw_run(&fh, v);
            tot += v * v;
            lo += l * l;
            mid += m * m;
            hi += h * h;
        }
        f[s][0] = tot;
        f[s][1] = lo;
        f[s][2] = mid;
        f[s][3] = hi;
        mx = tot > mx ? tot : mx;
        lmx = lo > lmx ? lo : lmx;
        mmx = mid > mmx ? mid : mmx;
    }
    for (s = 0; s < ns; s++) {
        float tot = f[s][0], lo = f[s][1], mid = f[s][2], hi = f[s][3], rel = fm_sqrtf(tot / mx);
        b->weight[s] = (uint8_t)(rel >= 1.0f ? 255.0f : 255.0f * rel + 0.5f);
        b->kind[s] = (uint8_t)(rel < 0.16f                 ? PV_KIND_REST
                               : fm_sqrtf(lo / lmx) >= 0.6f  ? PV_KIND_KICK
                               : fm_sqrtf(mid / mmx) >= 0.5f ? PV_KIND_SNARE
                               : lo / tot > 0.25f && lo > hi ? PV_KIND_KICK
                               : mid / tot >= 0.45f       ? PV_KIND_SNARE
                               : hi / tot > 0.30f         ? PV_KIND_HAT
                                                          : PV_KIND_SNARE);
    }
    for (s = ns; s < 16; s++) {
        b->kind[s] = b->kind[s - ns];
        b->weight[s] = b->weight[s - ns];
    }
    sum = fm_sqrtf(sum / (float)n);                 /* a groove's level: -13 dB, its peaks under -1 dB */
    yw_rs.g = 0.224f / (sum > 1e-6f ? sum : 1e-6f);
    if (yw_rs.g * pk > 0.89f)
        yw_rs.g = 0.89f / pk;
    for (i = 0; i < PV_ENV_N; i++) {
        int32_t a = (int32_t)((int64_t)n * i / PV_ENV_N), e = (int32_t)((int64_t)n * (i + 1) / PV_ENV_N), j;
        float m = 0.0f;
        for (j = a; j < e; j += 4) {
            float x = yw_at(j);
            if (x < 0.0f)
                x = -x;
            if (x > m)
                m = x;
        }
        m *= yw_rs.g * 255.0f;
        b->env[i] = (uint8_t)(m > 255.0f ? 255.0f : m);
    }
    return pk;
}

static int yw_ima(int x)                         /* a sample's code, the coder moved as dec_chunk moves */
{
    static const int8_t IX[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };
    int step = pv_ima_step[yw_rs.idx], diff = x - yw_rs.pred, code = 0, d;   /* (the engine's table: one in the flash) */
    if (diff < 0) {
        code = 8;
        diff = -diff;
    }
    if (diff >= step) {
        code |= 4;
        diff -= step;
    }
    if (diff >= step >> 1) {
        code |= 2;
        diff -= step >> 1;
    }
    if (diff >= step >> 2)
        code |= 1;
    d = step >> 3;
    if (code & 4)
        d += step;
    if (code & 2)
        d += step >> 1;
    if (code & 1)
        d += step >> 2;
    yw_rs.pred += (code & 8) ? -d : d;
    yw_rs.pred = yw_rs.pred > 32767 ? 32767 : yw_rs.pred < -32768 ? -32768 : yw_rs.pred;
    yw_rs.idx += IX[code & 7];
    yw_rs.idx = yw_rs.idx < 0 ? 0 : yw_rs.idx > 88 ? 88 : yw_rs.idx;
    return code;
}

/* the directory: the grooves kept (the old directory's from nkeep's first), the new one after them, the kit TAPE, the
 * marks; with or without the new one (a directory that lets the old ones go first). Its bytes, 0: none to write */
static uint32_t yw_rs_dir(int with_new)
{
    const pv_bank_hdr_t *ob = yw_rs.fresh ? 0 : yw_bank();
    const pv_brk_t *obr = ob ? (const pv_brk_t *)(const void *)(ob + 1) : 0;
    uint32_t nb = yw_rs.nkeep + (with_new ? 1u : 0u), i, hd, at;
    pvu_head_t h;
    pv_bank_hdr_t *b = (pv_bank_hdr_t *)(void *)(yw_dir + sizeof h);
    pv_brk_t *br = (pv_brk_t *)(void *)(b + 1);
    pv_kit_t *k = (pv_kit_t *)(void *)(br + nb);
    if (!nb)
        return 0;
    hd = (uint32_t)sizeof *b + nb * (uint32_t)sizeof *br + (uint32_t)sizeof *k;
    at = hd;
    for (i = 0; i < yw_rs.nkeep; i++) {          /* the kept ones and their marks, as they were */
        const pv_brk_t *o = &obr[ob->nbreaks - yw_rs.nkeep + i];
        br[i] = *o;
        br[i].ck_off = at;
        memcpy((uint8_t *)b + at, (const uint8_t *)ob + o->ck_off, o->nck * sizeof(pv_ck_t));
        at += o->nck * (uint32_t)sizeof(pv_ck_t);
    }
    if (with_new) {
        br[i] = yw_rs.nb;
        br[i].ck_off = at;                       /* (the marks were written there as the pieces were coded) */
        at += (uint32_t)yw_rs.np * (uint32_t)sizeof(pv_ck_t);
    }
    memset(k, 0, sizeof *k);
    memcpy(k->name, "TAPE", 5);
    k->nsec = (uint8_t)nb;
    for (i = 0; i < nb; i++)
        k->sec[i] = (uint8_t)i;
    k->bpm10 = br[nb - 1].bpm10;
    memcpy(b->magic, "PVB2", 4);
    b->nbreaks = (uint16_t)nb;
    b->ck_shift = PV_CK_SHIFT;
    b->size = at;
    b->nkits = 1;
    b->reserved = 0;
    memset(&h, 0, sizeof h);
    h.seq = ++yw_rs.seq;
    h.first = yw_rs.first;
    h.used = (uint16_t)(yw_rs.used - (with_new ? 0 : ((yw_rs.np + PVU_PER - 1u) / PVU_PER) * PVU_PER));
    h.from = PVU_FROM_TAPE;
    h.tapes = (uint8_t)yw_rs.tapes;
    memcpy(yw_dir, &h, sizeof h);
    return at;
}

static void yw_resample(uint32_t now)            /* GLO held */
{
    const pvu_head_t *oh = yw_head();
    const pv_bank_hdr_t *ob;
    const pv_brk_t *obr;
    int32_t beats, sec, free_, nold, i, ck_need;
    float rate;
    if (yw_rs.step != RS_OFF) {
        app_say("RESAMPLE", "STILL TAKING ONE");
        return;
    }
    if (!yw_win) {
        app_say("RESAMPLE", "NO ROOM HERE");
        return;
    }
    if (pv_ui.tape == PV_TAPE_ADD) {             /* (the loop is read as it is coded, over a second or two: a layer */
        app_say("RESAMPLE", "AFTER THE LAYER");  /* still going on would be in part of the groove only) */
        return;
    }
    if (pv_tape_get(&yw_rs.t)) {
        app_say("RESAMPLE", "REC A LOOP FIRST");
        return;
    }
    if (oh && oh->from != PVU_FROM_TAPE && (int32_t)(now - yw_rs.arm) > 0) {
        pk_txt t;                                /* (a kit from the computer goes only on a second hold) */
        pk_t0(&t);
        pk_tn(&t, yw_name(), 11);
        pk_ts(&t, " GOES");
        app_say("HOLD AGAIN:", t.t);             /* (short: the name and GOES have to fit beside it) */
        yw_rs.arm = now + 4000u;
        return;
    }
    yw_rs.arm = now;
    beats = yw_rs.t.beats >= 8 ? 8 : 4;
    yw_rs.len = (int32_t)((int64_t)yw_rs.t.len * beats / yw_rs.t.beats);
    yw_rs.bar = yw_rs.t.bar0;
    yw_rs.k = 1;                                 /* a long loop at half the rate (room for more than one), if that is
                                                  * 8 kHz or more */
    if ((yw_rs.len + (int32_t)PV_CK - 1) / (int32_t)PV_CK > (int32_t)PVU_PIECES / 2 && yw_rs.t.rate >= 16000.0f)
        yw_rs.k = 2;
    yw_rs.n = yw_rs.len / yw_rs.k;
    yw_rs.np = (yw_rs.n + (int32_t)PV_CK - 1) >> PV_CK_SHIFT;
    rate = yw_rs.t.rate / (float)yw_rs.k;
    memset(&yw_rs.nb, 0, sizeof yw_rs.nb);
    yw_rs.nb.len = (uint32_t)yw_rs.n;
    yw_rs.nb.rate = (uint16_t)(rate + 0.5f);
    yw_rs.nb.bpm10 = (uint16_t)(600.0f * yw_rs.t.rate * (float)yw_rs.t.beats / (float)yw_rs.t.len + 0.5f);
    yw_rs.nb.nck = (uint16_t)yw_rs.np;
    yw_rs.nb.beats = (uint8_t)beats;
    if (yw_rs.np > (int32_t)PVU_PIECES) {
        app_say("RESAMPLE", "TOO LONG: FEWER BARS");
        return;
    }
    if (yw_rs.nb.bpm10 < 300u || yw_rs.nb.bpm10 > 3300u || yw_rs.n < (int32_t)PV_CK || rate < 4000.0f) {
        app_say("RESAMPLE", "NOT THIS LOOP");
        return;
    }
    /* what gives way: the oldest grooves (the ring's first), while there are four or no room */
    yw_rs.fresh = (uint8_t)(!oh || oh->from != PVU_FROM_TAPE);
    sec = (yw_rs.np + (int32_t)PVU_PER - 1) / (int32_t)PVU_PER;
    nold = 0;
    yw_rs.first = 0;
    yw_rs.used = 0;
    yw_rs.tapes = 0;
    yw_rs.seq = oh ? oh->seq : 0u;
    if (!yw_rs.fresh) {
        ob = yw_bank();
        obr = (const pv_brk_t *)(const void *)(ob + 1);
        nold = ob->nbreaks;
        yw_rs.first = oh->first;
        yw_rs.used = oh->used;
        yw_rs.tapes = oh->tapes;
        ck_need = yw_rs.np;
        for (i = 0; i < nold; i++)
            ck_need += obr[i].nck;
        for (i = 0; i < nold; i++) {
            free_ = (int32_t)PVU_PIECES - (int32_t)yw_rs.used;
            if (nold - i < 4 && free_ >= sec * (int32_t)PVU_PER &&
                (uint32_t)(nold - i + 1) * sizeof(pv_brk_t) + (uint32_t)ck_need * 4u + 64u < PVU_USE - 32u)
                break;
            {                                    /* the oldest goes: its sectors back to the ring */
                uint32_t s = ((uint32_t)obr[i].nck + PVU_PER - 1u) / PVU_PER * PVU_PER;
                yw_rs.first = (uint16_t)((yw_rs.first + s) % PVU_PIECES);
                yw_rs.used = (uint16_t)(yw_rs.used - s);
                ck_need -= obr[i].nck;
            }
        }
        yw_rs.nkeep = (uint8_t)(nold - i);
        if (!yw_rs.nkeep)
            yw_rs.fresh = 1;
    }
    if (yw_rs.fresh) {
        yw_rs.nkeep = 0;
        yw_rs.first = 0;
        yw_rs.used = 0;
    }
    yw_rs.at = (int32_t)((yw_rs.first + yw_rs.used) % PVU_PIECES);
    yw_rs.used = (uint16_t)(yw_rs.used + sec * (int32_t)PVU_PER);
    yw_rs.tapes = (uint16_t)(yw_rs.tapes % 99u + 1u);
    yw_rs.nb.adpcm_off = (uint32_t)yw_rs.at * PVU_PIECE;
    memcpy(yw_rs.nb.name, "TAPE ", 5);
    yw_rs.nb.name[5] = (char)('0' + yw_rs.tapes / 10u);
    yw_rs.nb.name[6] = (char)('0' + yw_rs.tapes % 10u);
    if (yw_rs.tapes < 10u) {
        yw_rs.nb.name[5] = yw_rs.nb.name[6];
        yw_rs.nb.name[6] = 0;
    }
    if (yw_mark(&yw_rs.nb) < 0.001f) {           /* (REC with nothing playing: silence kept for good, brought up to the */
        app_say("RESAMPLE", "THE LOOP IS SILENT"); /* kits' loudness, and the oldest groove gone for it) */
        return;
    }
    yw_rs.pred = 0;
    yw_rs.idx = 0;
    yw_rs.j = 0;
    yw_rs.from_old = (uint8_t)(nold - yw_rs.nkeep);
    /* where its marks go in the directory to come: after the kept ones' */
    yw_rs.ckat = (uint32_t)sizeof(pvu_head_t) + (uint32_t)sizeof(pv_bank_hdr_t) +
                 (uint32_t)(yw_rs.nkeep + 1) * (uint32_t)sizeof(pv_brk_t) + (uint32_t)sizeof(pv_kit_t);
    if (!yw_rs.fresh) {
        ob = yw_bank();
        obr = (const pv_brk_t *)(const void *)(ob + 1);
        for (i = nold - yw_rs.nkeep; i < nold; i++)
            yw_rs.ckat += obr[i].nck * (uint32_t)sizeof(pv_ck_t);
    }
    yw_up.writing = 0;                           /* (a kit that was coming from the computer: no more of it) */
    yw_rs.step = yw_rs.from_old || yw_rs.fresh ? RS_DROP : RS_CODE;
    app_say("RESAMPLE", "TAKING THE LOOP");
}

/* RESAMPLE's next piece: coded, its sector erased first if it begins one, written, read back. 1: no more this pass */
static int yw_rs_piece(void)
{
    static uint8_t piece[PVU_PIECE];             /* (static: off the main loop's stack) */
    uint32_t q = ((uint32_t)yw_rs.at + (uint32_t)yw_rs.j) % PVU_PIECES, off = PVU_LO + pvu_piece_off(q);
    int32_t i, base = yw_rs.j * (int32_t)PV_CK;
    pv_ck_t ck;
    if (!pv_user_now())                          /* (what gave way: let go of before its sectors are erased) */
        return 1;
    ck.pred = (int16_t)yw_rs.pred;
    ck.index = (uint8_t)yw_rs.idx;
    ck.zero = 0;
    memcpy(yw_dir + yw_rs.ckat + (uint32_t)yw_rs.j * sizeof ck, &ck, sizeof ck);
    for (i = 0; i < (int32_t)PV_CK; i += 2) {
        int a = 0, b = 0;
        float x;
        if (base + i < yw_rs.n) {
            x = yw_at(base + i) * yw_rs.g * 32767.0f;
            a = yw_ima((int)(x > 32767.0f ? 32767.0f : x < -32768.0f ? -32768.0f : x));
        }
        if (base + i + 1 < yw_rs.n) {
            x = yw_at(base + i + 1) * yw_rs.g * 32767.0f;
            b = yw_ima((int)(x > 32767.0f ? 32767.0f : x < -32768.0f ? -32768.0f : x));
        }
        piece[i >> 1] = (uint8_t)(a | b << 4);
    }
    if ((q % PVU_PER == 0u && plat_data_erase(off)) || plat_data_write(off, piece, PVU_PIECE) ||
        pvu_diff(plat_data(off), piece, PVU_PIECE)) {
        app_say("RESAMPLE", "FAILED");
        yw_rs.step = RS_OFF;
        yw_attach();
        return 1;
    }
    if (++yw_rs.j >= yw_rs.np)
        yw_rs.step = RS_DIR;
    return q % PVU_PER == 0u;
}

static void yw_rs_tick(void)                     /* the job, a piece a pass */
{
    if (yw_up.go && pv_user_now()) {             /* a kit from the computer is the kit in hand, at its own tempo */
        yw_up.go = 0;
        if (pv_nkits() > pv_nkits_bank()) {
            pk_set(P_KIT, pv_nkits() - 1);
            pk_set(P_TEMPO, (pv_kit(pv_nkits() - 1)->bpm10 + 5) / 10);
        }
    }
    switch (yw_rs.step) {
    case RS_DROP:                                /* the grooves that give way let go, and their sectors with them */
        if (yw_rs.fresh || !yw_rs.nkeep) {       /* nothing kept: no directory at all until the new one */
            if (!yw_letgo())
                return;
            if ((yw_cur >= 0 && plat_data_erase(PVU_LO)) || (yw_cur >= 0 && plat_data_erase(PVU_LO + 0x1000u))) {
                app_say("RESAMPLE", "FAILED");
                yw_rs.step = RS_OFF;
                yw_attach();
                return;
            }
            yw_cur = -1;
            yw_rs.step = RS_CODE;
            return;
        }
        {                                        /* some kept: a directory of them alone, in the other copy (which the
                                                  * engine does not read), then to the engine: TAPE stays a kit, and
                                                  * RS_CODE erases nothing before the engine has let the old one go */
            uint32_t ln = yw_rs_dir(0);
            if (!ln || yw_dir_write(yw_cur ^ 1, ln)) {
                app_say("RESAMPLE", "FAILED");
                yw_rs.step = RS_OFF;
                yw_attach();
                return;
            }
            yw_attach();
            yw_rs.from_old = 0;
            yw_rs.step = RS_CODE;
        }
        return;
    case RS_CODE: {                              /* up to four pieces a pass, an erase ending it */
        int k;
        for (k = 0; k < 4 && yw_rs.step == RS_CODE; k++)
            if (yw_rs_piece())
                break;
        return;
    }
    case RS_DIR: {                               /* the directory with the new groove, in the other copy */
        static uint8_t keep[PVU_PIECES * sizeof(pv_ck_t)];
        uint32_t ln, nck = (uint32_t)yw_rs.np * (uint32_t)sizeof(pv_ck_t);
        int c = yw_cur < 0 ? 0 : yw_cur ^ 1;
        memcpy(keep, yw_dir + yw_rs.ckat, nck);  /* (the new marks, kept while the kept ones' are copied in) */
        ln = yw_rs_dir(1);
        memcpy(yw_dir + yw_rs.ckat, keep, nck);
        if (yw_dir_write(c, ln)) {
            app_say("RESAMPLE", "FAILED");
            yw_rs.step = RS_OFF;
            yw_attach();
            return;
        }
        yw_attach();
        yw_rs.step = RS_OFF;
        {                                        /* "TAPE 3" / "KIT 10, GROOVE C" */
            pk_txt t;
            char g[2];
            g[0] = (char)(yw_cur >= 0 ? 'A' + yw_bank()->nbreaks - 1 : '?');
            g[1] = 0;
            pk_t0(&t);
            pk_ts(&t, "KIT ");
            pk_ti(&t, pv_nkits_bank() + 1);
            pk_ts(&t, ", GROOVE ");
            pk_ts(&t, g);
            app_say(yw_rs.nb.name, t.t);
        }
        return;
    }
    default:
        return;
    }
}

/* ------------------------------------------------------------- from a computer --- */
static uint32_t yw_g32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 7 | (uint32_t)p[2] << 14 | (uint32_t)p[3] << 21 | (uint32_t)p[4] << 28;
}
static uint32_t yw_p32(uint8_t *o, uint32_t v)
{
    o[0] = (uint8_t)(v & 127u);
    o[1] = (uint8_t)((v >> 7) & 127u);
    o[2] = (uint8_t)((v >> 14) & 127u);
    o[3] = (uint8_t)((v >> 21) & 127u);
    o[4] = (uint8_t)((v >> 28) & 15u);
    return 5;
}
static void yw_answer(uint8_t cmd, const uint8_t *b, uint32_t n)
{
    uint8_t f[48];
    uint32_t i;
    f[0] = 0xF0;
    f[1] = 0x7D;
    f[2] = 0x50;
    f[3] = 0x56;
    f[4] = cmd;
    for (i = 0; i < n && i < 40u; i++)
        f[5 + i] = b[i] & 0x7Fu;
    f[5 + i] = 0xF7;
    (void)plat_sysex_send(f, 6u + i);
}
static void yw_status(uint8_t cmd, uint8_t st) { yw_answer(cmd, &st, 1); }

static uint8_t yw_put(uint32_t off, const uint8_t *src, uint32_t n)   /* the image's bytes: a status */
{
    while (n) {
        uint32_t k;
        if (off < PVU_USE) {                     /* the directory: kept for END */
            k = PVU_USE - off < n ? PVU_USE - off : n;
            memcpy(yw_dir + off, src, k);
        } else {
            uint32_t p = off - PVU_USE, q = p / PVU_PIECE, in = p % PVU_PIECE, at = PVU_LO + pvu_piece_off(q) + in,
                     sct = q / PVU_PER;
            k = PVU_PIECE - in < n ? PVU_PIECE - in : n;
            if (q >= PVU_PIECES)
                return 2;
            if (!(yw_up.erased & 1u << sct)) {
                if (plat_data_erase(at & ~0xFFFu))
                    return 3;
                yw_up.erased |= 1u << sct;
            }
            if (plat_data_write(at, src, k) || pvu_diff(plat_data(at), src, k))
                return 3;
        }
        off += k;
        src += k;
        n -= k;
    }
    return 0;
}

static int yw_sysex(const uint8_t *p, uint32_t n)
{
    uint8_t a[40];
    uint32_t k = 0;
    if (n < 4u || p[0] != 0x7Du || p[1] != 0x50u || p[2] != 0x56u)
        return 0;
    switch (p[3]) {
    case 0x01: {                                 /* HELLO */
        const pvu_head_t *h = yw_head();
        const char *nm = yw_name();
        a[k++] = 2;
        a[k++] = yw_up.writing;
        a[k++] = (uint8_t)(PVU_PIECES & 127u);
        a[k++] = (uint8_t)(PVU_PIECES >> 7);
        a[k++] = (uint8_t)(h ? h->used & 127u : 0u);
        a[k++] = (uint8_t)(h ? h->used >> 7 : 0u);
        a[k++] = (uint8_t)(h ? yw_bank()->nbreaks : 0u);
        a[k++] = (uint8_t)(h ? h->from : 0u);
        while (k < sizeof a && *nm)
            a[k++] = (uint8_t)*nm++;
        yw_answer(0x11, a, k);
        break;
    }
    case 0x02: {                                 /* BEGIN total crc */
        uint32_t total;
        if (n != 14u) {
            yw_status(0x12, 4);
            break;
        }
        total = yw_g32(p + 4);
        if (!yw_win || total <= PVU_USE || total > PVU_USE + PVU_PIECES * PVU_PIECE || (total - PVU_USE) % PVU_PIECE) {
            yw_status(0x12, 2);
            break;
        }
        if (pk_ui.run || yw_rs.step != RS_OFF || !yw_letgo()) {
            yw_status(0x12, pk_ui.run ? 8 : 7);
            break;
        }
        yw_up.writing = 0;
        if (plat_data_erase(PVU_LO) || plat_data_erase(PVU_LO + 0x1000u)) {   /* YOURS goes from here */
            yw_attach();                         /* (refused: what the flash still holds, if anything whole) */
            yw_status(0x12, 3);
            break;
        }
        yw_cur = -1;
        yw_up.total = total;
        yw_up.crc = yw_g32(p + 9);
        yw_up.erased = 0;
        yw_up.writing = 1;
        memset(yw_dir, 0, PVU_USE);
        app_say("YOURS", "FROM THE COMPUTER");
        yw_status(0x12, 0);
        break;
    }
    case 0x03: {                                 /* DATA off n bytes */
        uint32_t off, cnt, o = 0, i = 11, st;
        if (n < 11u) {
            yw_status(0x13, 4);
            break;
        }
        off = yw_g32(p + 4);
        cnt = (uint32_t)p[9] | (uint32_t)p[10] << 7;
        k = yw_p32(a, off);
        while (i < n) {                          /* 8 bytes to 7 */
            uint32_t hi = p[i++], j;
            for (j = 0; j < 7u && i < n && o < PVU_PIECE; j++)
                yw_up.buf[o++] = (uint8_t)(p[i++] | ((hi >> j) & 1u) << 7);
            if (j < 7u && i < n)
                break;
        }
        if (!yw_up.writing)
            st = 1;
        else if (!cnt || cnt > PVU_PIECE || o != cnt || i != n)
            st = 4;
        else if (off > yw_up.total || cnt > yw_up.total - off)
            st = 2;
        else
            st = yw_put(off, yw_up.buf, cnt);
        a[k++] = (uint8_t)st;
        yw_answer(0x13, a, k);
        break;
    }
    case 0x04: {                                 /* END */
        const pv_bank_hdr_t *b;
        uint32_t c, q, np;
        pvu_head_t h;
        if (!yw_up.writing) {
            yw_status(0x14, 1);
            break;
        }
        if (yw_up.writing == 2u) {               /* the scenes: checked where they came in, and only then the scenes */
            pk_store_t *sc = (pk_store_t *)(void *)yw_dirbuf;
            yw_up.writing = 0;
            yw_status(0x14, (uint8_t)(pk_ui.run ? 8 : pvu_crc(0, yw_dir, yw_up.total) != yw_up.crc ? 5
                                      : !pk_form(sc, (int)yw_up.total) ? 6 : pk_all(sc)));
            break;
        }
        yw_up.writing = 0;
        np = (yw_up.total - PVU_USE) / PVU_PIECE;
        c = pvu_crc(0, yw_dir, PVU_USE);
        for (q = 0; q < np; q++)
            c = pvu_crc(c, yw_piece(q), PVU_PIECE);
        if (c != yw_up.crc) {
            yw_status(0x14, 5);
            app_say("YOURS", "DID NOT COME WHOLE");
            break;
        }
        memcpy(&h, yw_dir, sizeof h);            /* (its own count of pieces, from the ring's start) */
        if (pvu_check(yw_dir, &b) || h.first != 0 || h.used > np) {
            yw_status(0x14, 6);
            app_say("YOURS", "NOT A KIT");
            break;
        }
        h.seq = 1;
        h.from = PVU_FROM_COMPUTER;
        memcpy(yw_dir, &h, sizeof h);
        if (yw_dir_write(0, h.len)) {
            yw_status(0x14, 3);
            app_say("YOURS", "FAILED");
            break;
        }
        yw_attach();
        yw_up.go = 1;
        yw_status(0x14, 0);
        app_say("YOURS", yw_cur >= 0 ? yw_name() : "?");
        break;
    }
    case 0x05:                                   /* ERASE */
        if (pk_ui.run || yw_rs.step != RS_OFF || !yw_letgo()) {
            yw_status(0x15, pk_ui.run ? 8 : 7);
            break;
        }
        yw_up.writing = 0;
        if (plat_data_erase(PVU_LO) || plat_data_erase(PVU_LO + 0x1000u)) {
            yw_attach();
            yw_status(0x15, 3);
            break;
        }
        yw_cur = -1;
        yw_status(0x15, 0);
        app_say("YOURS", "GONE");
        break;
    case 0x06: {                                 /* READ what off n: kit 10 as it lies (0), the scenes as kept (1) */
        const uint8_t *src = (const uint8_t *)&pk_s;
        uint32_t off, cnt, room = sizeof pk_s, i, j, o = 12;
        uint8_t *f = yw_up.buf, st = 0;          /* (DATA's buffer, free between frames: the longest answer is 308) */
        if (n != 12u) {
            yw_status(0x16, 4);
            break;
        }
        off = yw_g32(p + 5);
        cnt = (uint32_t)p[10] | (uint32_t)p[11] << 7;
        if (!p[4]) {                             /* the directory in force, then the ring's pieces by their place */
            uint32_t q = off < PVU_USE ? 0u : (off - PVU_USE) / PVU_PIECE;
            if (yw_rs.step != RS_OFF) {
                st = 7;                          /* (a take is writing there: ask again) */
            } else if (yw_cur < 0) {
                st = 9;
            } else if (off < PVU_USE) {
                src = yw_copy(yw_cur);
                room = PVU_USE;
            } else if (q < PVU_PIECES) {
                src = yw_piece(q);
                off -= PVU_USE + q * PVU_PIECE;
                room = PVU_PIECE;
            } else {
                room = 0;
            }
        }
        if (!st && (p[4] > 1u || !cnt || cnt > 256u || off > room || cnt > room - off))
            st = 2;
        if (!st && plat_sysex_room() < 308u)     /* (the answer is queued whole or not at all: the main loop never */
            st = 7;                              /* waits on the computer for it) */
        memcpy(f, "\xF0\x7D\x50\x56\x16", 5);
        memcpy(f + 5, p + 4, 6);                 /* what and off, as they came */
        f[11] = st;
        if (!st) {
            f[12] = p[10];
            f[13] = p[11];
            for (i = 0, o = 14; i < cnt; i += 7u) {   /* 7 bytes to 8 */
                uint8_t *hi = &f[o++];
                *hi = 0;
                for (j = 0; j < 7u && i + j < cnt; j++) {
                    *hi = (uint8_t)(*hi | src[off + i + j] >> 7 << j);
                    f[o++] = src[off + i + j] & 0x7Fu;
                }
            }
        }
        f[o++] = 0xF7;
        (void)plat_sysex_send(f, o);
        break;
    }
    case 0x07: {                                 /* SCENES total crc: the sixteen scenes coming (DATA, END) */
        uint32_t total = n == 14u ? yw_g32(p + 4) : 0u;
        uint8_t st = (uint8_t)(n != 14u ? 4 : total < 8u || total > sizeof pk_s ? 2 : pk_ui.run ? 8 : yw_rs.step != RS_OFF ? 7 : 0);
        if (!st) {                               /* (a kit that was coming: no more of it, kit 10 stays empty) */
            yw_up.total = total;
            yw_up.crc = yw_g32(p + 9);
            yw_up.writing = 2;
        }
        yw_status(0x17, st);
        break;
    }
    default:
        return 0;
    }
    return 1;
}
