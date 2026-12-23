/* PIKOVIBE for the FM-1 - the engine on the bench: plays a script through pv_engine.c and writes what came out.
 * SPDX-License-Identifier: MIT - Copyright (c) 2026 Evan (ewlusky).
 *
 *   pvhost BANK SCRIPT [-o out.wav] [-t trace.csv] [-b BLOCK] [-r RATE] [-q]
 *
 * A script is one command a line ('#' starts a comment):
 *   seed N                  the ghost's dice
 *   pseed N                 ... as the firmware's PLAY rolls them: the dice of pattern N (what PATTERN N asks for)
 *   dice N                  NEW: the dice of pattern N from the next bar, from their first roll
 *   vary                    VARY: the two bars in play and the part locks rolled again, from the next bar
 *   dkeep | dback           the dice as they stand kept (as A/B keeps A), and back from the next bar
 *   set NAME VALUE          a panel setting by its name in pv_map.h without the P_ (GHOST, KIT, SECT ...), in display units
 *   fx KEY EFFECT           black key KEY takes the effect (ROLL, WAH ...), with the effect's own defaults
 *   kset KEY NAME VALUE     a setting of the effect on the key, by its name on the screen (RATE, DEPTH ...)
 *   kraw KEY 1|2|3 VALUE    the key's first, second or third setting as a scene holds it: any number, as it is
 *   lock KEY [1|2|3] | unlock KEY | unlock      the key's lock on (or a part lock: a quarter, a half, three quarters
 *                           of the beats), off; every lock off
 *                           KEY is 1..11 from the left, or an effect's name: the first key that holds it
 *   beats KEY TEXT          a line in the trace: "# FRAME TEXT MASK BEAT", the key's part lock as pv_lock_beats has it
 *   grow FROM               pv_scenes_grow on sixteen made-up scenes of FROM numbers (68: 3.1's, 70: 3.2's and 3.3's);
 *                           the script ends there if it is wrong
 *   store                   the settings as they are become the scene (what reset and scene go back to)
 *   scene                   the stored scene, on the next bar          scene now: at once
 *   reset                   RESET to the stored scene
 *   play | stop
 *   key N down [VEL] | key N up        a white key, 1..16
 *   pad KEY down [PRESSURE] | pad KEY up | press KEY PRESSURE     a black key; pressure 0..127
 *   keep | fill on | fill off | tape | wipe
 *   clock BPM               a MIDI clock's tempo, as the firmware hands it to the engine at every beat of the clock
 *                           (pv_clock; 0: no clock, TEMPO rules). wait's beats stay TEMPO's
 *   hands [on|off]          keys go by the hands' queue (pv_hand_*) from here on, as the firmware sends its own
 *   wait X                  let time pass: 2.5s seconds, 4b beats at the tempo now, 16e eighth notes, 10k blocks
 *   user FILE [AT] | user none    YOURS: a computer's image of the kit (tools/pvu.py), its pieces from the ring's
 *                           place AT (to try the way round the ring), checked as the FM-1 checks it; none: gone
 *   mark TEXT               a line in the trace
 * The trace has one row a block: what pv_ui said after it. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>
#include "../app/pv_engine.h"
#include "../app/pv_user.h"

static const char *const PNAME[P_NGLOBAL] = {
#define X(id, page, slot, name, kind, lo, hi, def, list, help) #id,
    PV_PARAMS(X)
#undef X
};
static int16_t scene[P_COUNT];
/* YOURS (user FILE [AT]): the flash window as the FM-1 keeps it, made here from a computer's image */
static uint8_t uwin[PVU_SECS * 0x1000u];
static const uint8_t *upiece(uint32_t q) { return uwin + pvu_piece_off(q); }
static int user_load(const char *path, uint32_t at)
{
    static uint8_t img[PVU_USE + PVU_PIECES * PVU_PIECE];
    FILE *f = fopen(path, "rb");
    size_t n;
    uint32_t i, np;
    pvu_head_t h;
    const pv_bank_hdr_t *b;
    if (!f)
        return -1;
    n = fread(img, 1, sizeof img, f);
    fclose(f);
    if (n < PVU_USE || (n - PVU_USE) % PVU_PIECE)
        return -2;
    np = (uint32_t)(n - PVU_USE) / PVU_PIECE;
    memset(uwin, 0xFF, sizeof uwin);
    memcpy(uwin, img, PVU_USE);
    for (i = 0; i < np; i++)                               /* its pieces from the ring's place at, round it */
        memcpy(uwin + pvu_piece_off(i + at), img + PVU_USE + i * PVU_PIECE, PVU_PIECE);
    memcpy(&h, uwin, sizeof h);
    if (at && h.magic == PVU_MAGIC) {                      /* the directory moved with them */
        uint8_t *d = uwin + sizeof h;
        uint16_t nb;
        memcpy(&nb, d + 4, 2);
        for (i = 0; i < nb && i < PVU_NSEC_MAX; i++) {
            uint8_t *r = d + sizeof(pv_bank_hdr_t) + i * sizeof(pv_brk_t) + 12;
            uint32_t off = pvu_rd32(r);
            off = (off / PVU_PIECE + at) % PVU_PIECES * PVU_PIECE;
            memcpy(r, &off, 4);
        }
        h.first = (uint16_t)((h.first + at) % PVU_PIECES);
        h.crc = pvu_crc(0, d, h.len);
        memcpy(uwin, &h, sizeof h);
        h.hcrc = pvu_crc(0, uwin, 28);
        memcpy(uwin, &h, sizeof h);
    }
    if (pvu_check(uwin, &b))
        return -3;
    pv_user((const uint8_t *)b, upiece);
    return 0;
}
static pv_dice_t dkept;                                    /* dkeep's */
static FILE *wav, *trace;
static uint32_t frames;
static int block = 256, quiet, hands;
static float rate = 44117.647f;
static double spent;
static uint32_t blocks;

static int param(const char *s)
{
    for (int i = 0; i < P_NGLOBAL; i++)
        if (!strcmp(PNAME[i] + 2, s))
            return i;
    fprintf(stderr, "pvhost: no setting %s\n", s);
    exit(2);
}
static int effect(const char *s)
{
    for (int i = 0; i < FX_COUNT; i++)
        if (!strcmp(pv_fx[i].name, s))
            return i;
    return -1;
}
static int pad(const char *s)                              /* a black key: its number from 1, or the effect it holds */
{
    int fx = effect(s), k = atoi(s) - 1;
    if (fx >= 0) {
        for (int i = 0; i < PV_NKEYS; i++)
            if (pv_val[P_KEY(i)] == fx)
                return i;
        fprintf(stderr, "pvhost: no key holds %s\n", s);
        exit(2);
    }
    if (k < 0 || k >= PV_NKEYS) {
        fprintf(stderr, "pvhost: no key %s\n", s);
        exit(2);
    }
    return k;
}
static void lock_set(int key, int level)                   /* a key's lock, or every key's (key < 0), to level */
{
    int16_t v[P_COUNT];
    for (int i = 0; i < P_COUNT; i++)
        v[i] = pv_val[i];
    for (int k = 0; k < PV_NKEYS; k++)
        if (key < 0 || k == key)
            pv_lock_put(v, k, level);
    pv_val[P_LOCKS] = v[P_LOCKS];
    pv_val[P_ODDS] = v[P_ODDS];
    pv_val[P_ODDS + 1] = v[P_ODDS + 1];
}
static int grow_ok(int from)                               /* sixteen rows of `from` numbers, grown in place */
{
    static int16_t rows[16 * P_COUNT], def[P_COUNT];
    if (from < PV_NGLOBAL_33 || from > PV_COUNT_33)
        return 0;
    pv_defaults(def);
    for (int i = 0; i < 16 * from; i++)
        rows[i] = (int16_t)(1000 + i);
    for (int i = 16 * from; i < 16 * P_COUNT; i++)
        rows[i] = -1;
    pv_scenes_grow(rows, 16, from);
    for (int i = 0; i < 16; i++)
        for (int j = 0; j < P_COUNT; j++) {                /* the old settings, the new ones' defaults, the keys and locks */
            int o = j < PV_NGLOBAL_33 ? j : j - (P_NGLOBAL - PV_NGLOBAL_33);
            int want = j >= PV_NGLOBAL_33 && j < P_NGLOBAL ? def[j] : o < from ? 1000 + i * from + o : 0;
            if (rows[i * P_COUNT + j] != want)
                return 0;
        }
    return 1;
}
static void put16(FILE *f, int v) { fputc(v & 255, f); fputc((v >> 8) & 255, f); }
static void put32(FILE *f, uint32_t v) { put16(f, (int)(v & 65535u)); put16(f, (int)(v >> 16)); }
static void wav_head(FILE *f, uint32_t n)
{
    fseek(f, 0, SEEK_SET);
    fwrite("RIFF", 1, 4, f); put32(f, 36 + n * 4); fwrite("WAVEfmt ", 1, 8, f);
    put32(f, 16); put16(f, 1); put16(f, 2); put32(f, (uint32_t)(rate + 0.5f)); put32(f, (uint32_t)(rate + 0.5f) * 4); put16(f, 4); put16(f, 16);
    fwrite("data", 1, 4, f); put32(f, n * 4);
}
static void run_blocks(long nb)
{
    static float l[PV_MAXBLOCK], r[PV_MAXBLOCK];
    while (nb-- > 0) {
        struct timespec a, b;
        clock_gettime(CLOCK_MONOTONIC, &a);
        pv_begin(block);
        pv_main(block);
        pv_verb(block);
        pv_end(l, r, block);
        clock_gettime(CLOCK_MONOTONIC, &b);
        spent += (double)(b.tv_sec - a.tv_sec) + (double)(b.tv_nsec - a.tv_nsec) * 1e-9;
        blocks++;
        if (wav)
            for (int i = 0; i < block; i++) {
                float x = l[i] * 32767.0f, y = r[i] * 32767.0f;
                put16(wav, (int)(x < -32768.0f ? -32768.0f : x > 32767.0f ? 32767.0f : x));
                put16(wav, (int)(y < -32768.0f ? -32768.0f : y > 32767.0f ? 32767.0f : y));
            }
        frames += (uint32_t)block;
        if (trace) {
            pv_ui_t u = pv_ui;
            fprintf(trace, "%u,%u,%u,%u,%u,%d,%d,%d,%d,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n", frames, u.run, u.step, u.steps, u.brk,
                    u.slice, u.base_slice, u.ghost_slice, u.key_slice, u.head, u.base, u.pads_on, u.pads_ghost,
                    (unsigned)pv_val[P_LOCKS], u.keep, u.fill, u.tape, u.tape_pos, u.peak, u.decodes, u.scene_gen, u.head_fine,
                    u.kit, u.sect, u.dice, u.rat);
        }
    }
}

int main(int argc, char **argv)
{
    const char *out = 0, *tr = 0;
    FILE *f;
    long n;
    uint8_t *bank;
    char line[512];
    int ln = 0;
    if (argc < 3) {
        fprintf(stderr, "usage: pvhost BANK SCRIPT [-o out.wav] [-t trace.csv] [-b BLOCK] [-r RATE] [-q]\n");
        return 2;
    }
    for (int i = 3; i < argc; i++) {
        if (!strcmp(argv[i], "-o") && i + 1 < argc)
            out = argv[++i];
        else if (!strcmp(argv[i], "-t") && i + 1 < argc)
            tr = argv[++i];
        else if (!strcmp(argv[i], "-b") && i + 1 < argc)
            block = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-r") && i + 1 < argc)
            rate = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "-q"))
            quiet = 1;
    }
    if (block < 8 || block > PV_MAXBLOCK)
        block = 256;
    f = fopen(argv[1], "rb");
    if (!f) {
        perror(argv[1]);
        return 2;
    }
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    bank = malloc((size_t)n);
    if (fread(bank, 1, (size_t)n, f) != (size_t)n)
        return 2;
    fclose(f);
    pv_init(bank, rate);
    pv_defaults(scene);
    if (out) {
        wav = fopen(out, "wb");
        wav_head(wav, 0);
    }
    if (tr) {
        trace = fopen(tr, "w");
        fprintf(trace, "frame,run,step,steps,brk,slice,base_slice,ghost_slice,key_slice,head,base,pads_on,pads_ghost,"
                       "locks,keep,fill,tape,tape_pos,peak,decodes,scene_gen,head_fine,kit,sect,dice,rat\n");
    }
    f = strcmp(argv[2], "-") ? fopen(argv[2], "r") : stdin;
    if (!f) {
        perror(argv[2]);
        return 2;
    }
    while (fgets(line, sizeof line, f)) {
        char *w[6] = { 0 }, *p = strchr(line, '#');
        int nw = 0;
        ln++;
        if (p)
            *p = 0;
        for (p = strtok(line, " \t\r\n"); p && nw < 6; p = strtok(0, " \t\r\n"))
            w[nw++] = p;
        if (!nw)
            continue;
        if (!strcmp(w[0], "seed") && nw > 1)
            pv_seed((uint32_t)strtoul(w[1], 0, 0));
        else if (!strcmp(w[0], "pseed") && nw > 1)           /* as PLAY rolls them: the dice of pattern N */
            pv_seed(pv_pattern_seed(atoi(w[1])));
        else if (!strcmp(w[0], "dice") && nw > 1) {          /* NEW */
            pv_dice_t d;
            memset(&d, 0, sizeof d);
            d.rolled = pv_pattern_seed(atoi(w[1]));
            pv_ev_dice(&d, -1);
        } else if (!strcmp(w[0], "vary"))
            pv_ev_vary();
        else if (!strcmp(w[0], "dkeep"))
            pv_dice_get(&dkept);
        else if (!strcmp(w[0], "dback"))
            pv_ev_dice(&dkept, -1);
        else if (!strcmp(w[0], "set") && nw > 2) {
            int id = param(w[1]);
            pv_val[id] = (int16_t)pv_clamp(id, atoi(w[2]));
        } else if (!strcmp(w[0], "fx") && nw > 2) {
            int16_t v[P_COUNT];
            int k = pad(w[1]), fx = effect(w[2]);
            if (fx < 0) {
                fprintf(stderr, "pvhost: no effect %s\n", w[2]);
                return 2;
            }
            for (int i = 0; i < P_COUNT; i++)
                v[i] = pv_val[i];
            pv_key_set(v, k, fx);
            for (int i = 0; i < 4; i++)
                pv_val[P_KEY(k) + i] = v[P_KEY(k) + i];
        } else if (!strcmp(w[0], "kset") && nw > 3) {
            int k = pad(w[1]), fx = pv_val[P_KEY(k)], i;
            for (i = 0; i < 3; i++)
                if (pv_fxp[fx][i].name && !strcmp(pv_fxp[fx][i].name, w[2]))
                    break;
            if (i == 3) {
                fprintf(stderr, "pvhost: %s has no setting %s\n", pv_fx[fx].name, w[2]);
                return 2;
            }
            pv_val[P_KEYP(k, i)] = (int16_t)pv_clamp(P_KEYP(k, i), atoi(w[3]));
        } else if (!strcmp(w[0], "kraw") && nw > 3) {        /* as a scene of another version may hold it */
            int i = atoi(w[2]);
            if (i < 1 || i > 3) {
                fprintf(stderr, "pvhost: a key has settings 1 to 3, not %s\n", w[2]);
                return 2;
            }
            pv_val[P_KEYP(pad(w[1]), i - 1)] = (int16_t)atoi(w[3]);
        } else if (!strcmp(w[0], "lock") && nw > 1)
            lock_set(pad(w[1]), nw > 2 ? atoi(w[2]) : PV_LOCK_ON);
        else if (!strcmp(w[0], "unlock"))
            lock_set(nw > 1 ? pad(w[1]) : -1, 0);
        else if (!strcmp(w[0], "beats") && nw > 2) {
            int beat = 0, m = pv_lock_beats(pad(w[1]), &beat);
            if (trace)
                fprintf(trace, "# %u %s %d %d\n", frames, w[2], m, beat);
        } else if (!strcmp(w[0], "grow") && nw > 1) {
            if (!grow_ok(atoi(w[1]))) {
                fprintf(stderr, "pvhost: pv_scenes_grow from %s numbers a scene went wrong\n", w[1]);
                return 2;
            }
        } else if (!strcmp(w[0], "store")) {
            for (int i = 0; i < P_COUNT; i++)
                scene[i] = pv_val[i];
        } else if (!strcmp(w[0], "scene"))
            pv_ev_scene(scene, nw > 1 && !strcmp(w[1], "now"));
        else if (!strcmp(w[0], "reset"))
            pv_ev_reset(scene);
        else if (!strcmp(w[0], "play"))
            pv_ev_play(1);
        else if (!strcmp(w[0], "stop"))
            pv_ev_play(0);
        else if (!strcmp(w[0], "hands"))                 /* keys from here on by the hands' queue */
            hands = nw < 2 || !strcmp(w[1], "on");
        else if (!strcmp(w[0], "key") && nw > 2) {
            int down = !strcmp(w[2], "down");
            (hands ? pv_hand_key : pv_ev_key)(atoi(w[1]) - 1, down, nw > 3 ? atoi(w[3]) : 100);
        } else if (!strcmp(w[0], "pad") && nw > 2) {
            int id = pad(w[1]), down = !strcmp(w[2], "down");
            pv_press[id] = (uint8_t)(down && nw > 3 ? atoi(w[3]) : PV_NOPRESS);
            (hands ? pv_hand_pad : pv_ev_pad)(id, down);
        } else if (!strcmp(w[0], "press") && nw > 2)
            pv_press[pad(w[1])] = (uint8_t)atoi(w[2]);
        else if (!strcmp(w[0], "keep"))
            pv_ev_keep();
        else if (!strcmp(w[0], "fill") && nw > 1)
            pv_ev_fill(!strcmp(w[1], "on"));
        else if (!strcmp(w[0], "tape"))
            pv_ev_tape();
        else if (!strcmp(w[0], "wipe"))
            pv_ev_wipe();
        else if (!strcmp(w[0], "clock") && nw > 1)       /* a MIDI clock's tempo, as the firmware hands it over */
            pv_clock((float)atof(w[1]));
        else if (!strcmp(w[0], "user") && nw > 1) {      /* YOURS from a computer's image (none: gone) */
            int e = strcmp(w[1], "none") ? user_load(w[1], nw > 2 ? (uint32_t)atoi(w[2]) : 0u) : (pv_user(0, 0), 0);
            if (e) {
                fprintf(stderr, "pvhost: line %d: user %s refused (%d)\n", ln, w[1], e);
                return 1;
            }
        } else if (!strcmp(w[0], "mark")) {
            if (trace)
                fprintf(trace, "# %u %s\n", frames, nw > 1 ? w[1] : "");
        } else if (!strcmp(w[0], "wait") && nw > 1) {
            char *e;
            double x = strtod(w[1], &e), spb = (double)rate * 60.0 / (double)pv_val[P_TEMPO], fr;
            fr = *e == 's' ? x * (double)rate : *e == 'b' ? x * spb : *e == 'e' ? x * spb * 0.5 : x * block;
            run_blocks((long)(fr / block + 0.5));
        } else {
            fprintf(stderr, "pvhost: %s line %d: what is '%s'?\n", argv[2], ln, w[0]);
            return 2;
        }
    }
    if (wav) {
        wav_head(wav, frames);
        fclose(wav);
    }
    if (trace)
        fclose(trace);
    if (!quiet && blocks)
        fprintf(stderr, "pvhost: %u frames (%.1f s), %.2f us a block here, %u pieces decoded\n", frames,
                (double)frames / (double)rate, spent / blocks * 1e6, pv_ui.decodes);
    return 0;
}
