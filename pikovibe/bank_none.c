/* PIKOVIBE for the VIBE FM - what stands in when the recorded kits (pv_bank_data.c, which fm1/tools/bank_c.py makes
 * from fm1/bank/bank.bin before the build) are not there: no bank, so main.c makes the kits in code (kits.c).
 * In a file of its own: a compiler that sees a weak constant beside the code that reads it may take its value for
 * the linked bank's (GCC does: a native build of main.c then played the kits made in code, unnoticed).
 * SPDX-License-Identifier: MIT - Copyright (c) 2026 Evan (ewlusky). */
#include "../fm1/app/pv_bank.h"

__attribute__((weak, aligned(4))) const uint8_t pv_bank_data[4] = {0};
__attribute__((weak)) const uint32_t pv_bank_size = 0;
