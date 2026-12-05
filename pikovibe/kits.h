/* PIKOVIBE for the VIBE FM - the kits made in code (kits.c), in the FM-1 bank's format (pv_bank.h).
 * SPDX-License-Identifier: MIT - Copyright (c) 2026 Evan (ewlusky). */
#pragma once
#include <stdint.h>
#include "../fm1/app/pv_bank.h"

#define KITS_LIVE_LEN 88200u             /* LIVE's groove: two bars at 120 at the kits' rate (22,050 Hz) */

uint32_t kits_build(uint8_t *mem, uint32_t cap);   /* the seven kits and LIVE as a bank: its size, 0 no room */
/* LIVE after the sections at off: its section e, its kit k (e is section number `place`); room for two takes.
 * Returns the end, 0 no room. A bank loaded from a file gets one too (main.c). */
uint32_t kits_live(uint8_t *mem, uint32_t off, uint32_t cap, pv_brk_t *e, pv_kit_t *k, uint8_t place);
uint32_t kits_live_take(void);           /* the bytes of one take (marks and sound), from e->ck_off: take 0, then 1 */
/* pcm (-1..1) into ADPCM at mem + off, marks first; sets b's ck_off, nck, adpcm_off. Returns the end */
uint32_t kits_encode(uint8_t *mem, uint32_t off, const float *pcm, uint32_t n, pv_brk_t *b);
void kits_marks(const float *pcm, uint32_t n, pv_brk_t *b);   /* env, and the slices' kinds and weights (b->hit set) */
int kits_rate(void);
