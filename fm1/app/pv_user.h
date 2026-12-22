/* PIKOVIBE for the FM-1 - YOURS: a kit of one's own, kept in the flash beside the bank's nine.
 * SPDX-License-Identifier: MIT - Copyright (c) 2026 Evan (ewlusky).
 *
 * Where: fm1-base's second extra window, PLAT_XDATA1 (0xE5000..0xFBFFF, 23 sectors), which no install erases. Its
 * sectors keep bytes 0xF00..0xF07 erased (the update loader's rule for that window: plat.h), so only bytes 0..0xDFF of
 * each are used:
 *   sectors 0 and 1   the directory, two copies (A, B): the whole one with the higher seq counts, so a directory is
 *                     written into the other copy and a power cut meanwhile leaves the one before
 *   sectors 2 to 22   the ring: 7 pieces of 512 bytes a sector (21 x 7 = 147 pieces, 150,528 samples: 6.8 s at
 *                     22,050 Hz, 9.4 s at 16,000), a section's pieces one after another round the ring
 * A directory: pvu_head_t, then a PVB2 bank of one kit (pv_bank.h: pv_bank_hdr_t, its sections' pv_brk_t, the kit's
 * pv_kit_t, then each section's marks, pv_ck_t), as tools/prep_bank.py makes one, but a section's adpcm_off is its first
 * piece's place in the ring times 512 and its ck_off counts from the PVB2 header. The engine reads it in place
 * (pv_user) and a section's pieces through pvu_piece.
 * Filled two ways: from a computer (app.c, SysEx F0 7D 50 56: the image is the directory, 3,584 bytes, then the pieces
 * from the ring's place 0: tools/pvu.py, the kit page), or by RESAMPLE on the FM-1 (GLO held: the tape's loop
 * becomes the next groove of the kit TAPE, the oldest giving way). Read by the app, the bench (fm1/test/pvhost.c) and
 * the tools, which check it the same way: pvu_check. */
#pragma once
#include <stdint.h>
#ifdef PLAT_HOST
#include <string.h>                     /* (on the FM-1: felucca-bsp's chip/libc.c, in the unity build) */
#endif
#include "pv_bank.h"

#define PVU_MAGIC 0x31555650u            /* "PVU1" */
#define PVU_LO 0xE5000u                  /* PLAT_XDATA1_LO */
#define PVU_SECS 23u
#define PVU_RING_SEC 2u                  /* the ring's first sector */
#define PVU_PER 7u                       /* pieces a ring sector holds */
#define PVU_PIECE 512u                   /* bytes: PV_CK samples */
#define PVU_PIECES ((PVU_SECS - PVU_RING_SEC) * PVU_PER)   /* 147 */
#define PVU_USE 0xE00u                   /* bytes of a sector used: a directory's most */
#define PVU_NSEC_MAX 6                   /* sections: four grooves and two fills */
#define PVU_FROM_COMPUTER 0u
#define PVU_FROM_TAPE 1u

typedef struct {
    uint32_t magic;                      /* PVU_MAGIC */
    uint32_t seq;                        /* the newer whole copy counts */
    uint32_t len;                        /* bytes after this head: the PVB2 bank of one kit and its marks */
    uint32_t crc;                        /* CRC-32 (zlib's) of those bytes */
    uint16_t first, used;                /* the ring's pieces in use: used of them from first, round the ring */
    uint8_t  from;                       /* PVU_FROM_COMPUTER, PVU_FROM_TAPE */
    uint8_t  tapes;                      /* resamples taken so far (the next is TAPE tapes + 1) */
    uint8_t  rsv[6];
    uint32_t hcrc;                       /* CRC-32 of the 28 bytes before: written last */
} pvu_head_t;
_Static_assert(sizeof(pvu_head_t) == 32, "the directory's head");

static inline uint32_t pvu_crc(uint32_t c, const uint8_t *p, uint32_t n)   /* zlib's CRC-32, a nibble at a time */
{
    static const uint32_t T[16] = { 0x00000000u, 0x1DB71064u, 0x3B6E20C8u, 0x26D930ACu, 0x76DC4190u, 0x6B6B51F4u,
                                    0x4DB26158u, 0x5005713Cu, 0xEDB88320u, 0xF00F9344u, 0xD6D6A3E8u, 0xCB61B38Cu,
                                    0x9B64C2B0u, 0x86D3D2D4u, 0xA00AE278u, 0xBDBDF21Cu };
    c = ~c;
    while (n--) {
        c ^= *p++;
        c = (c >> 4) ^ T[c & 15u];
        c = (c >> 4) ^ T[c & 15u];
    }
    return ~c;
}

static inline int pvu_diff(const void *a, const void *b, uint32_t n)   /* memcmp's "not the same", of our own */
{
    const uint8_t *x = (const uint8_t *)a, *y = (const uint8_t *)b;
    while (n--)
        if (*x++ != *y++)
            return 1;
    return 0;
}

static inline int pvu_ends(const char *s, uint32_t n)   /* a name ends (a 0) inside its n bytes (no memchr here) */
{
    while (n--)
        if (!*s++)
            return 1;
    return 0;
}

/* the ring's piece q (taken round), as an offset from the window's start */
static inline uint32_t pvu_piece_off(uint32_t q)
{
    q %= PVU_PIECES;
    return (PVU_RING_SEC + q / PVU_PER) * 0x1000u + (q % PVU_PER) * PVU_PIECE;
}

static inline uint32_t pvu_rd32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }

/* A directory as it lies (d: its sector's bytes) checked whole: 0 = good, and then *bank is its PVB2 bank. Every
 * number the engine reads is held to what it can take: sections, marks and pieces inside what the head says. */
static inline int pvu_check(const uint8_t *d, const pv_bank_hdr_t **bank)
{
    pvu_head_t h;
    const pv_bank_hdr_t *b;
    const pv_brk_t *br;
    const pv_kit_t *k;
    uint32_t i, s, hd;
    memcpy(&h, d, sizeof h);
    if (h.magic != PVU_MAGIC || h.hcrc != pvu_crc(0, d, 28) || h.len < sizeof(pv_bank_hdr_t) ||
        h.len > PVU_USE - sizeof h || h.used > PVU_PIECES || h.first >= PVU_PIECES ||
        h.crc != pvu_crc(0, d + sizeof h, h.len))
        return 1;
    b = (const pv_bank_hdr_t *)(const void *)(d + sizeof h);
    if (pvu_diff(b->magic, "PVB2", 4) || b->ck_shift != PV_CK_SHIFT || b->nkits != 1 || !b->nbreaks ||
        b->nbreaks > PVU_NSEC_MAX)
        return 2;
    hd = (uint32_t)sizeof *b + b->nbreaks * (uint32_t)sizeof *br + (uint32_t)sizeof *k;
    if (hd > h.len)
        return 3;
    br = (const pv_brk_t *)(const void *)(b + 1);
    k = (const pv_kit_t *)(const void *)(br + b->nbreaks);
    if (!k->nsec || k->nsec > PV_KIT_NSEC || k->nfill > PV_KIT_NFILL || k->bpm10 < 300u || k->bpm10 > 3300u ||
        !pvu_ends(k->name, sizeof k->name))
        return 4;
    for (i = 0; i < k->nsec; i++)
        if (k->sec[i] >= b->nbreaks)
            return 4;
    for (i = 0; i < k->nfill; i++)
        if (k->fill[i] >= b->nbreaks)
            return 4;
    for (i = 0; i < b->nbreaks; i++) {
        const pv_brk_t *r = &br[i];
        const pv_ck_t *ck = (const pv_ck_t *)(const void *)((const uint8_t *)b + r->ck_off);
        uint32_t q = r->adpcm_off / PVU_PIECE, from = (q + PVU_PIECES - h.first) % PVU_PIECES, top;
        if (r->len < PV_CK || r->len > PVU_PIECES * PV_CK || r->nck != (r->len + PV_CK - 1u) >> PV_CK_SHIFT ||
            (r->beats != 8 && r->beats != 4) || r->rate < 4000u || r->rate > 48000u || r->bpm10 < 300u ||
            r->bpm10 > 3300u || !pvu_ends(r->name, sizeof r->name) || ((r->flags >> PV_TOP_SHIFT) & 3u) > PV_TOP_FULL)
            return 5;
        if ((r->adpcm_off % PVU_PIECE) || q >= PVU_PIECES || from + r->nck > h.used)   /* its pieces: in use */
            return 6;
        if ((r->ck_off & 3u) || r->ck_off < hd || r->ck_off > h.len ||
            r->nck * (uint32_t)sizeof *ck > h.len - r->ck_off)
            return 7;
        for (s = 0; s < r->nck; s++)
            if (ck[s].index > 88u)
                return 7;
        top = r->beats < 8 ? 2u * r->len : r->len;
        for (s = 0; s < PV_NSL; s++)
            if (r->hit[s] >= top || r->kind[s] > PV_KIND_HAT || (s && r->hit[s] < r->hit[s - 1]))
                return 8;
    }
    *bank = b;
    return 0;
}
