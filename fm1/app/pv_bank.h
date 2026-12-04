/* PIKOVIBE for the FM-1 - the break bank's layout (fm1/tools/prep_bank.py writes it, fm1/bank/bank.bin).
 * SPDX-License-Identifier: MIT - Copyright (c) 2026 Evan (ewlusky).
 *
 * Every break is two bars cut into 16 slices, mono IMA ADPCM (one nibble a sample, the low nibble first), with the
 * decoder's state kept every PV_CK samples so that any slice is decoded straight from the flash. */
#pragma once
#include <stdint.h>

#define PV_CK_SHIFT 10
#define PV_CK (1u << PV_CK_SHIFT)
#define PV_NSL 16
#define PV_ENV_N 120

typedef struct {
    char     magic[4];                   /* "PVB1" */
    uint16_t nbreaks;
    uint16_t ck_shift;                   /* PV_CK_SHIFT */
    uint32_t size;
    uint32_t reserved;
} pv_bank_hdr_t;

typedef struct {
    char     name[12];
    uint32_t adpcm_off;                  /* from the bank's start */
    uint32_t len;                        /* samples */
    uint32_t ck_off;                     /* pv_ck_t[nck] */
    uint16_t rate;                       /* Hz */
    uint16_t bpm10;                      /* the tempo it was played at, in tenths */
    uint16_t nck;
    uint8_t  beats;
    uint8_t  flags;
    uint32_t hit[PV_NSL];                /* each slice's start, on its drum hit */
    uint8_t  kind[PV_NSL];               /* 0 rest, 1 kick, 2 snare, 3 hat */
    uint8_t  weight[PV_NSL];             /* how loud the slice is, 0..255 */
    uint8_t  env[PV_ENV_N];              /* the outline for the screen */
    uint8_t  pad[8];
} pv_brk_t;

typedef struct {
    int16_t pred;
    uint8_t index;
    uint8_t zero;
} pv_ck_t;

enum { PV_KIND_REST, PV_KIND_KICK, PV_KIND_SNARE, PV_KIND_HAT };

/* the bank the firmware carries (pv_bank_data.c, made from bank.bin by fm1/build.sh) */
extern const uint8_t pv_bank_data[];
extern const uint32_t pv_bank_size;
