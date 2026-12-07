/* kits_render: the VIBE edition's kits made in code (pikovibe/kits.c), section by section, as WAV files that
 * fm1/tools/prep_bank.py takes, so the FM-1 edition can carry the same kits:
 *     cc -O2 -o kits_render tools/kits_render.c -lm && ./kits_render OUTDIR
 * writes OUTDIR/<KIT>_bpm<BPM>/A_beats8.wav .. D_beats8.wav and FILL1_beats4.wav (mono, 16-bit, 22,050 Hz), in the
 * order kits_build() renders them, so they are the very sounds the VIBE edition plays.
 * SPDX-License-Identifier: MIT - Copyright (c) 2026 Evan (ewlusky). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "../pikovibe/kits.c"

static void put16(FILE *f, unsigned v) { fputc(v & 255, f); fputc((v >> 8) & 255, f); }
static void put32(FILE *f, unsigned v) { put16(f, v & 0xFFFF); put16(f, v >> 16); }

static int wav(const char *path, const float *x, int n)
{
    FILE *f = fopen(path, "wb");
    int i;
    if (!f)
        return -1;
    fwrite("RIFF", 1, 4, f); put32(f, 36u + 2u * (unsigned)n); fwrite("WAVEfmt ", 1, 8, f);
    put32(f, 16); put16(f, 1); put16(f, 1); put32(f, KR); put32(f, KR * 2); put16(f, 2); put16(f, 16);
    fwrite("data", 1, 4, f); put32(f, 2u * (unsigned)n);
    for (i = 0; i < n; i++) {
        float v = x[i] * 32767.0f;
        int s = v > 32767.0f ? 32767 : v < -32768.0f ? -32768 : (int)(v < 0 ? v - 0.5f : v + 0.5f);
        put16(f, (unsigned)(s & 0xFFFF));
    }
    return fclose(f);
}

int main(int argc, char **argv)
{
    const char *out = argc > 1 ? argv[1] : "kits_out";
    char dir[512], path[600];
    int ki, si;
    mkdir(out, 0755);
    for (ki = 0; ki < NKITS; ki++) {
        const kit_t *k = &KITS[ki];
        snprintf(dir, sizeof dir, "%s/%s_bpm%d", out, k->name, k->bpm10 / 10);
        mkdir(dir, 0755);
        for (si = 0; si < k->nsec + k->nfill; si++) {
            int fill = si >= k->nsec;
            render(k, &k->sec[fill ? 4 : si], fill ? 16 : 32);
            if (fill)
                snprintf(path, sizeof path, "%s/FILL1_beats4.wav", dir);
            else
                snprintf(path, sizeof path, "%s/%c_beats8.wav", dir, 'A' + si);
            if (wav(path, buf, blen)) {
                fprintf(stderr, "%s: cannot write\n", path);
                return 1;
            }
            printf("%s %d samples (%.3f s) at %d bpm %.1f\n", path, blen, (double)blen / KR, KR, k->bpm10 * 0.1);
        }
    }
    return 0;
}
