/* PIKOVIBE for the VIBE FM - the checks that need the firmware's own C under a host written here (the SDK's C linked
 * in, called as a host calls it; the wasmtest scripts beside this file cannot ask these questions):
 *
 *   rate <Hz> <block>   the same tempo at every sample rate and block size (above 50 kHz the engine runs at a part of
 *                       the host's rate: an odd block must not hurry it)
 *   clock <BPM>         a host that leads (a DAW's transport) at a tempo with a fraction: the steps stay on its
 *                       eighths for two minutes
 *   files               a WAV and a bank dropped on it: the good ones are taken; damaged ones (a chunk length that
 *                       turns the reader round, a rate of billions, a bank's table with wild numbers) are refused,
 *                       without a hang and without a read outside the file
 *   quiet               a bank and then a loop dropped while the audio does not run (a browser before its first
 *                       click): the loop waits for the bank, and lands in the bank that plays
 *   undo                DICE, DICE, then SHIFT + DICE (UNDO) back through them: the numbers come back in turn, sixteen
 *                       at most, and PATTERN set keeps its own
 *   clkin <BPM>         a pulse a sixteenth at CLK IN: TEMPO takes it, the steps stay on the pulses for a minute,
 *                       SYNC off leaves them, a clock that stops leaves TEMPO where it was
 *   clktap              CLK IN pulses a hand gives (the Playground's Pulse button), a beat apart: TEMPO follows
 *                       the taps, PLAY starts on one, the groove runs at their tempo; then a clock of sixteenths again
 *   gate                GATE OUT up for a sixteenth at every kick (and only then), CV OUT its accent, down at STOP
 *   link                the FM-1's screen for VIBE FM Link: drawn, sent, every band there, and a message too long for
 *                       it stays inside the picture
 *   stop                STOP twice before a block stays stopped; STOP when stopped lets every key go (a pad let go
 *                       later brings nothing back); STOP before a clock's next pulse calls off the start waiting for it;
 *                       and with any effect locked on STOP is silence, until a slice is held (2.7.1)
 *   hung                a slice played with the break stopped ends when its key and the effects are let go, whichever of
 *                       them is let go first, and under a lock too (2.7.2: STOP, SCRATCH, STRETCH and HALF held it for good)
 *   taps                a key, a pad, a slice and an effect on the stage, pressed and let go between two blocks as a tap on
 *                       a trackpad does it, over the running groove: down for 100 ms and heard (2.7.3: it was gone before
 *                       a sample of it was made); held longer it ends as it is let go; a slide over the slices plays them
 *                       one at a time
 *   tape <BARS>         the tape: STOP leaves its loop playing alone, STOP again rests it (and ends the echo), REC or PLAY
 *                       brings it back; PLAY pressed to stop and a host's transport stop both at once; the loop is in step
 *                       with the break after PLAY and RESET as it was before, whenever REC was pressed; another bank leaves
 *                       it there
 *   input <Hz> <block>  numbers at IN 1 that are none, or far too big, with THRU and LIVE on, the tape and every effect in
 *                       turn: what comes out is always a sound, and is there after them
 *   daw                 no frame drawn at all (the plugin with its window closed): a knob's change still reaches the
 *                       DAW, the DAW's own move is not sent back, the host's tempo is not recorded as a move, and a LIVE
 *                       take becomes the LIVE kit at the next control
 *   bankkits            banks with more and with fewer kits dropped: the DAW's KIT parameter has their range and names,
 *                       the DAW is told the kit LIVE is in the bigger one, and a kit the next bank does not have gives way
 *                       to the scene's (2.7.1), not to an empty LIVE
 *   xypad               the stage's effect keys as an XY pad: a key only held (a hand that shakes a little) turns
 *                       nothing; dragged, sideways turns its first setting and up its second, as encoders 1 and 2 with
 *                       the key held; with a second key held the drag turns that one's, the last pressed, as the
 *                       encoders do (its own hand turns nothing); let go, the key is let go and the settings stay; the
 *                       stage hidden mid-drag lets everything go
 *   push                encoders 1-4 pushed, as a host sends it (a click on a knob of the web player): the setting as the
 *                       scene has it, pushed again yours; a double click is one push, a step that slips in with it moves
 *                       nothing; a key held: its effect's setting, and 4 its lock, on and off; a key with another effect
 *                       than the scene's: as that effect starts; A, B and a push under the controls' page do nothing; no
 *                       slice is hit
 *   scenes              the stage's row of scenes: a click goes straight to that one (at once when stopped, on the next
 *                       bar while it plays), says its name, and a second click on it changes nothing; held and moved along
 *                       the row it reads them out and goes to the one it is let go on, or nowhere beside the row; the wheel
 *                       leaves them alone; a scene saved with another kit goes by that kit's name; the factory's names
 *                       stand by the factory's kits
 *   arrows              the arrows on the stage's effect keys: the next effect of the library and the one before, all
 *                       forty-two and round, without playing the key; after a click on one the wheel does the same, with
 *                       a notch of any size and with a trackpad's hundredths, and no longer once eight seconds are gone or
 *                       something else was pressed; over a held key it is the lock; between the arrows the key plays
 *   empty               KIT on LIVE with no take in it: the wave says what fills it, on the stage and the display, until two
 *                       bars of the input are in (2.7.3)
 *   ab                  SAVE tapped (F2, the stage's A/B, the Editor's): A kept, what is changed is B, and each tap goes
 *                       to the other one on the bar with all its settings and its dice, which UNDO does not count as
 *                       rolls; held, it saves; K3 held is VARY on every page (the DICE page too) and leaves the page as
 *                       it was; the stage's RESET wants a hold and says so
 *   project             a DAW's project: what stands when the host says it saves (the scene and what was turned since,
 *                       the keys and locks, A and B, SYNC, PLAIN, the pads, THRU, a LIVE take) is there when it is
 *                       opened again; a scene on its way to the bar is the one kept; a kit of a bank that is read after
 *                       the start comes back with it, unless something was turned meanwhile; LIVE's take survives
 *                       another bank; the tape's loop is there, bit for bit, silent until PLAY, in step then, and a
 *                       loop wiped stays wiped (2.7.2); and with damaged files it starts and plays
 *   mouse <free|held>   the mouse pressed on every place of the stage, on every page, with nothing else held or an
 *                       effect key held on the keyboard, and the picture drawn each time; everything is let go at the end
 *   first <where>       (screen or stage) the first screen: PLAY's light breathes, before the first click too, when a
 *                       browser runs no sound yet, and RETURN's stays low; a slice beside the big PLAY plays, the button
 *                       out of its way, and is no PLAY; the big PLAY starts the groove and is gone, stopped too: the same
 *                       place is a slice then; the first PLAY (the big one, the button, the lit PLAY tab) pressed twice
 *                       in a hurry counts once; a DAW's start takes it away as well
 *
 * One case a process (a firmware starts once). Built with the address and undefined sanitizers and run by
 * vibe-test/host_test.sh, which the vibe-build workflow calls.
 * SPDX-License-Identifier: MIT - Copyright (c) 2026 Evan (ewlusky). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include "../pikovibe/main.c"

float *vibe_wasm_io(void);
void vibe_wasm_init(float sr);
void vibe_wasm_event(int type, int id, int down, float value, int midi);
void vibe_wasm_audio(int frames, int has_input);
uint16_t *vibe_wasm_draw(void);
uint16_t *vibe_wasm_stage_draw(void);
uint32_t vibe_wasm_param_changed(int word);
void vibe_wasm_param_set(int i, float v);
void *vibe_wasm_transport(void);
void *vibe_wasm_rear(void);
void *vibe_wasm_leds(void);
void *vibe_wasm_link_screen(void);
int vibe_wasm_extras(void);

/* ---- the host: a store for the case that asks for one (in memory its processes share: a firmware starts once a
 * process); one media source, "usb", whose files are made here ---- */
typedef struct {
    int n;
    struct { char name[32]; int len; uint8_t d[180000]; } f[4];
    int16_t v[P_COUNT], a[P_COUNT];      /* what the firmware had when it was saved: B's settings, A's */
    int pat_a, kit;
    uint8_t take[48000];                 /* LIVE's take, as the bank has it */
    uint8_t loop[PV_TAPE_MAX];           /* the tape's */
    pv_loop_t lh;
    float phase;
} store_t;
static store_t *ST;
static int st_find(const char *name, int nl)
{
    int i;
    for (i = 0; i < ST->n; i++)
        if ((int)strlen(ST->f[i].name) == nl && !memcmp(ST->f[i].name, name, (size_t)nl))
            return i;
    return -1;
}
static int st_op(int op, const char *name, int nl, void *data, int len)   /* 0 read, 1 write */
{
    int i = st_find(name, nl);
    if (op == 0) {
        if (i < 0)
            return -1;
        if (len > ST->f[i].len)
            len = ST->f[i].len;
        memcpy(data, ST->f[i].d, (size_t)len);
        return len;
    }
    if (i < 0) {
        if (ST->n == 4 || nl > 31)
            return -1;
        i = ST->n++;
        memcpy(ST->f[i].name, name, (size_t)nl);
        ST->f[i].name[nl] = 0;
    }
    if (len > (int)sizeof ST->f[i].d)
        return -1;
    memcpy(ST->f[i].d, data, (size_t)len);
    ST->f[i].len = len;
    return 0;
}
typedef struct { const char *name; uint8_t *d; uint32_t n; } hfile;
static hfile HF[8];
static int nhf;
static const char *dropped;
static hfile *hf_find(const char *p, int nl)
{
    int i;
    for (i = 0; i < nhf; i++)
        if (nl == 4 + (int)strlen(HF[i].name) && !memcmp(p, "usb/", 4) && !memcmp(p + 4, HF[i].name, (size_t)nl - 4u))
            return &HF[i];
    return 0;
}
void vibe_host_log(const char *s, int len) { (void)s; (void)len; }
void vibe_host_request(int what) { (void)what; }
int vibe_host_store(int op, const char *name, int nl, void *data, int len)
{
    hfile *f;
    if (ST && (op == 0 || op == 1))
        return st_op(op, name, nl, data, len);
    if (op == 6) {                       /* the sources */
        const char *s = "usb\t\tUSB\n";
        int l = (int)strlen(s);
        if (!nhf || l > len)
            return 0;
        memcpy(data, s, (size_t)l);
        return l;
    }
    if (op == 7)                         /* a folder: empty (the files come by a drop) */
        return 0;
    if (op == 8) {                       /* a file's size */
        uint64_t t[2] = {0, 0};
        if (!(f = hf_find(name, nl)) || len < 16)
            return -1;
        t[0] = f->n;
        memcpy(data, t, 16);
        return 1;
    }
    if (op == 9) {                       /* a read: the offset comes in the data's first eight bytes */
        uint64_t off;
        uint32_t cnt;
        if (!(f = hf_find(name, nl)) || len < 8)
            return -1;
        memcpy(&off, data, 8);
        if (off >= f->n)
            return 0;
        cnt = f->n - (uint32_t)off < (uint32_t)len ? f->n - (uint32_t)off : (uint32_t)len;
        memcpy(data, f->d + off, cnt);
        return (int)cnt;
    }
    if (op == 13) {                      /* a file dropped on the plugin */
        if (!dropped || len < 32)
            return 0;
        memset(data, 0xFF, 12);          /* pad, x, y: none */
        snprintf((char *)data + 12, (size_t)len - 12u, "usb/%s", dropped);
        dropped = 0;
        return 1;
    }
    return -1;
}

static float RATE = 48000.0f;
static int BLOCK = 128, fails;
static struct { int has, playing; double bpm, beat; } TR;
static int IN_ON;                        /* IN 1 has a sound: a click on every eighth at 120, as a mic in a room gives it */
static uint64_t in_n;
static void in_fill(int frames)
{
    float *in = vibe_wasm_io();
    uint64_t per = (uint64_t)(RATE / 4.0f);
    int i;
    for (i = 0; i < frames; i++, in_n++) {
        double t = (double)(in_n % per) / (double)RATE;
        in[i] = (float)(0.5 * exp(-t * 60.0) * sin(2.0 * 3.14159265358979 * 180.0 * t));
    }
}
static void block(void)
{
    vibe_transport_info *t = vibe_wasm_transport();
    if (IN_ON)
        in_fill(BLOCK);
    t->has = TR.has;
    t->playing = TR.playing;
    t->bpm = (float)TR.bpm;
    t->sig_num = t->sig_den = 4;
    t->beat = TR.beat;
    t->bar_start = floor(TR.beat / 4.0) * 4.0;
    vibe_wasm_audio(BLOCK, IN_ON ? 1 : 0);
    if (TR.has && TR.playing)
        TR.beat += (double)BLOCK * TR.bpm / 60.0 / (double)RATE;
}
static void run(double secs)
{
    long n = (long)(secs * (double)RATE / (double)BLOCK + 0.5);
    while (n-- > 0)
        block();
}
static float out_peak(double secs)       /* the loudest sample of so long */
{
    long n = (long)(secs * (double)RATE / (double)BLOCK + 0.5);
    float pk = 0.0f;
    while (n-- > 0) {
        const float *o;
        int i;
        block();
        o = vibe_wasm_io() + VIBE_MAX_BLOCK;     /* (IN 1, OUT L, OUT R, one after the other) */
        for (i = 0; i < 2 * VIBE_MAX_BLOCK; i++)
            if (i % VIBE_MAX_BLOCK < BLOCK && fabsf(o[i]) > pk)
                pk = fabsf(o[i]);
    }
    return pk;
}
#define CHECK(c, ...) do { printf((c) ? "ok   " : "FAIL "); printf(__VA_ARGS__); printf("\n"); if (!(c)) fails++; } while (0)

/* ---- rate: PLAY at the kit's 165, the steps of twenty seconds ---- */
static void case_rate(void)
{
    uint32_t s0;
    double bpm;
    vibe_wasm_init(RATE);
    run(0.3);
    vibe_wasm_event(VIBE_EV_BUTTON, VB_PLAY, 1, 0, 0);
    run(0.05);
    vibe_wasm_event(VIBE_EV_BUTTON, VB_PLAY, 0, 0, 0);
    run(0.05);
    s0 = pv_ui.steps;
    run(20.0);
    bpm = (double)(pv_ui.steps - s0) / 2.0 / 20.0 * 60.0;      /* (a step is an eighth) */
    CHECK(fabs(bpm - (double)pv_val[P_TEMPO]) < 1.6, "at %.0f Hz in blocks of %d: TEMPO %d, %.1f played", (double)RATE, BLOCK, pv_val[P_TEMPO], bpm);
}

/* ---- clock: a host at `bpm` from a bar line; each step against the host's eighths ---- */
static void case_clock(double bpm)
{
    uint32_t last, k = 0;
    double at0 = -1.0, off = 0.0, worst = 0.0;
    long i, n;
    vibe_wasm_init(RATE);
    run(0.5);
    TR.has = 1;
    TR.bpm = bpm;
    vibe_wasm_event(VIBE_EV_TRANSPORT, VIBE_TRANSPORT_TEMPO, 0, (float)bpm, 0);
    run(0.1);
    TR.playing = 1;
    vibe_wasm_event(VIBE_EV_TRANSPORT, VIBE_TRANSPORT_PLAY, 1, 0, 0);
    last = pv_ui.steps;
    n = (long)(120.0 * (double)RATE / (double)BLOCK);
    for (i = 0; i < n; i++) {
        double e8 = TR.beat * 2.0;
        block();
        if (pv_ui.steps != last) {
            if (at0 < 0.0)
                at0 = e8;
            off = (e8 - at0) - (double)k;
            if (fabs(off) > fabs(worst))
                worst = off;
            k += pv_ui.steps - last;
            last = pv_ui.steps;
        }
    }
    CHECK(k > 100u && fabs(worst) < 0.06, "a host at %.1f for two minutes: %u steps, never more than %.3f of an eighth from its eighths (%.1f ms)",
          bpm, k, fabs(worst), fabs(worst) * 30000.0 / bpm);
}

/* ---- files ---- */
static uint8_t *wav16(uint32_t rate, double secs, uint32_t *n)   /* a loop: 16 bits, stereo, clicks on the quarters */
{
    uint32_t fr = (uint32_t)((double)rate * secs), i, bytes = 44u + fr * 4u;
    uint8_t *b = calloc(1, bytes);
    memcpy(b, "RIFF", 4);
    memcpy(b + 8, "WAVEfmt ", 8);
    b[4] = (uint8_t)(bytes - 8u); b[5] = (uint8_t)((bytes - 8u) >> 8); b[6] = (uint8_t)((bytes - 8u) >> 16);
    b[16] = 16; b[20] = 1; b[22] = 2;
    memcpy(b + 24, &rate, 4);
    b[32] = 4; b[34] = 16;
    memcpy(b + 36, "data", 4);
    i = fr * 4u;
    memcpy(b + 40, &i, 4);
    for (i = 0; i < fr; i++) {
        double t = (double)i / (double)rate, ph = fmod(t, 0.5);
        int16_t v = (int16_t)(12000.0 * sin(6.2831853 * 110.0 * t) * exp(-ph * 8.0));
        memcpy(b + 44 + i * 4u, &v, 2);
        memcpy(b + 46 + i * 4u, &v, 2);
    }
    *n = bytes;
    return b;
}
static void add(const char *name, uint8_t *d, uint32_t n)
{
    HF[nhf].name = name;
    HF[nhf].d = d;
    HF[nhf].n = n;
    nhf++;
}
static const char *drop(const char *name)        /* dropped, read, and what PIKOVIBE said */
{
    int i;
    load_msg[0] = 0;
    dropped = name;
    vibe_wasm_event(VIBE_EV_MEDIA, VIBE_MEDIA_EV_DROPPED, 1, 0, 0);
    for (i = 0; i < 400; i++) {
        run(0.01);
        vibe_wasm_draw();
        if (load_msg[0] && strcmp(load_msg, "READING THE FILE") != 0 && !job_on)
            break;
    }
    return load_msg;
}
static void case_files(void)
{
    uint32_t n, big = 0xFFFFFFF8u, rate = 0xF0000000u, wild = 0xFFFFFF00u, i;
    uint8_t *good = wav16(44100, 4.0, &n), *b;
    const char *m;
    alarm(60);                           /* (a reader that goes round for ever is a failure, not a wait) */
    add("loop.wav", good, n);
    b = malloc(n + 8u);                  /* a chunk before the data whose length puts the reader back where it was */
    memcpy(b, good, 36);
    memcpy(b + 36, "junk", 4);
    memcpy(b + 40, &big, 4);
    memcpy(b + 44, good + 36, n - 36u);
    add("round.wav", b, n + 8u);
    b = malloc(n);                       /* a rate of four billion */
    memcpy(b, good, n);
    memcpy(b + 24, &rate, 4);
    add("rate.wav", b, n);
    add("kits.pvb", (uint8_t *)pv_bank_data, pv_bank_size);
    b = malloc(pv_bank_size);      /* the bank, its first section's sound said to lie far outside the file */
    memcpy(b, pv_bank_data, pv_bank_size);
    memcpy(b + 16 + 12, &wild, 4);
    add("wild.pvb", b, pv_bank_size);
    b = malloc(pv_bank_size);      /* the bank, a kit that claims two hundred grooves, a mark with a step past the table */
    memcpy(b, pv_bank_data, pv_bank_size);
    {
        const pv_bank_hdr_t *h = (const pv_bank_hdr_t *)(const void *)pv_bank_data;
        const pv_brk_t *br = (const pv_brk_t *)(const void *)(pv_bank_data + 16);
        b[16u + (uint32_t)h->nbreaks * 256u + 12u] = 200;
        b[br[1].ck_off + 2u] = 200;
    }
    add("claims.pvb", b, pv_bank_size);
    vibe_wasm_init(RATE);
    run(0.3);
    i = (uint32_t)pv_nkits();
    CHECK(i == 10u, "the nine recorded kits and LIVE are built in (%u kits)", i);
    m = drop("loop.wav");
    CHECK(!strcmp(m, "LOOP INTO LIVE"), "a 16-bit loop dropped: \"%s\"", m);
    m = drop("round.wav");
    CHECK(!strcmp(m, "THAT WAV CANNOT BE READ"), "a WAV whose chunk length turns the reader round: \"%s\"", m);
    m = drop("rate.wav");
    CHECK(!strcmp(m, "THAT WAV CANNOT BE READ"), "a WAV at four billion Hz: \"%s\"", m);
    m = drop("wild.pvb");
    CHECK(!strcmp(m, "NOT A PIKOVIBE BANK"), "a bank whose sound lies outside the file: \"%s\"", m);
    m = drop("claims.pvb");
    CHECK(!strcmp(m, "NOT A PIKOVIBE BANK"), "a bank with a kit of 200 grooves and a mark past the table: \"%s\"", m);
    m = drop("kits.pvb");
    CHECK(!strcmp(m, "KITS LOADING"), "the bank itself as a file: \"%s\"", m);
    run(0.5);
    vibe_wasm_event(VIBE_EV_BUTTON, VB_PLAY, 1, 0, 0);
    run(0.05);
    vibe_wasm_event(VIBE_EV_BUTTON, VB_PLAY, 0, 0, 0);
    run(4.0);
    CHECK(pv_ui.run && pv_nkits() == 10, "and it plays on the loaded bank (%d kits)", pv_nkits());
}

/* ---- quiet: the audio flow not yet running ---- */
static void case_quiet(void)
{
    uint32_t n, bk;
    int i;
    const pv_brk_t *lb;
    uint8_t *loop = wav16(44100, 4.0, &n);
    alarm(60);
    add("loop.wav", loop, n);
    add("kits.pvb", (uint8_t *)pv_bank_data, pv_bank_size);
    vibe_wasm_init(RATE);
    dropped = "kits.pvb";
    vibe_wasm_event(VIBE_EV_MEDIA, VIBE_MEDIA_EV_DROPPED, 1, 0, 0);
    for (i = 0; i < 60; i++)
        vibe_wasm_draw();
    CHECK(!job_on && bank_req != bank_ack, "a bank dropped before the audio runs: read, and waiting for it");
    dropped = "loop.wav";
    vibe_wasm_event(VIBE_EV_MEDIA, VIBE_MEDIA_EV_DROPPED, 1, 0, 0);
    for (i = 0; i < 60; i++)
        vibe_wasm_draw();
    CHECK(job_on && live_req == live_ack, "a loop dropped behind it: it waits for the bank");
    for (i = 0; i < 200; i++) {
        run(0.01);
        vibe_wasm_draw();
    }
    bk = bank_cur;
    lb = (const pv_brk_t *)(const void *)(bank_mem[bk] + sizeof(pv_bank_hdr_t)) + live_brk[bk];
    CHECK(bk == 1u && !job_on && live_req == live_ack && live_take[bk] == 1u
          && lb->ck_off == live_base[bk] + kits_live_take() && pv_val[P_KIT] == live_kit[bk],
          "the audio runs: the bank plays, and the loop is LIVE's take in that bank (\"%s\")", load_msg);
    vibe_wasm_event(VIBE_EV_BUTTON, VB_PLAY, 1, 0, 0);
    run(0.05);
    vibe_wasm_event(VIBE_EV_BUTTON, VB_PLAY, 0, 0, 0);
    run(4.0);
    CHECK(pv_ui.run, "and LIVE plays it");
}

/* ---- undo: the dice back, one at a time ---- */
static void press(int b, int sh)
{
    if (sh)
        vibe_wasm_event(VIBE_EV_BUTTON, VB_SHIFT, 1, 0, 0);
    vibe_wasm_event(VIBE_EV_BUTTON, b, 1, 0, 0);
    run(0.02);
    vibe_wasm_event(VIBE_EV_BUTTON, b, 0, 0, 0);
    if (sh)
        vibe_wasm_event(VIBE_EV_BUTTON, VB_SHIFT, 0, 0, 0);
    run(0.1);
}
static void case_undo(void)
{
    int p[20], i, ok = 1;
    vibe_wasm_init(RATE);
    run(0.3);
    press(VB_PLAY, 0);
    run(0.5);
    p[0] = pk_ui.pat;
    for (i = 1; i < 20; i++) {           /* nineteen new dice */
        press(VB_F5, 0);
        p[i] = pk_ui.pat;
    }
    CHECK(p[0] > 0 && p[19] > 0, "PLAY rolled %d, DICE %d nineteen rolls later", p[0], p[19]);
    for (i = 18; i >= 3; i--) {          /* UNDO sixteen times: each the number before */
        press(VB_F5, 1);
        if (pk_ui.pat != p[i])
            ok = 0;
    }
    CHECK(ok, "SHIFT + DICE sixteen times: the sixteen numbers before, in turn (now %d)", pk_ui.pat);
    press(VB_F5, 1);
    CHECK(pk_ui.pat == p[3] && !strcmp(pk_ui.msg[1], "NO DICE BEFORE THESE"), "a seventeenth: none kept that far back (\"%s %s\")",
          pk_ui.msg[0], pk_ui.msg[1]);
    press(VB_F5, 0);
    i = pk_ui.pat;
    press(VB_F5, 1);
    CHECK(pk_ui.pat == p[3], "DICE then UNDO: the ones before again (%d, %d)", i, pk_ui.pat);
    vibe_wasm_event(VIBE_EV_EDITOR, ED_DICE, 1, 0, 0);
    run(0.1);
    vibe_wasm_event(VIBE_EV_EDITOR, ED_UNDO, 1, 0, 0);
    run(0.1);
    CHECK(pk_ui.pat == p[3], "the Editor's NEW DICE and UNDO DICE: the same (%d)", pk_ui.pat);
    {                                    /* the stage's DICE: a click rolls, a SHIFT-click takes it back */
        float at = (float)((SBT_AY(SB_DICE) + 20) * 4096 + SBT_AX(SB_DICE) + 40);
        vibe_wasm_event(VIBE_EV_STAGE, VIBE_STAGE_DOWN, 1, at, 0);
        vibe_wasm_event(VIBE_EV_STAGE, VIBE_STAGE_UP, 0, at, 0);
        run(0.1);
        i = pk_ui.pat;
        vibe_wasm_event(VIBE_EV_STAGE, VIBE_STAGE_DOWN, 1, at, VIBE_STAGE_MOD_SHIFT << 8);
        vibe_wasm_event(VIBE_EV_STAGE, VIBE_STAGE_UP, 0, at, VIBE_STAGE_MOD_SHIFT << 8);
        run(0.1);
        CHECK(i != p[3] && pk_ui.pat == p[3], "the stage's DICE rolls (%d), SHIFT-clicked takes it back (%d)", i, pk_ui.pat);
    }
    pk_set(P_PATTERN, 7);
    press(VB_F5, 1);
    CHECK(pk_ui.pat == p[3] && !strcmp(pk_ui.msg[1], "KEEPS ITS DICE"), "PATTERN set: UNDO leaves its dice (\"%s %s\")", pk_ui.msg[0], pk_ui.msg[1]);
}

/* ---- clkin: a modular clock, a pulse a sixteenth ---- */
static void case_clkin(double bpm)
{
    double per = 60.0 / bpm / 4.0, t = 0.0, next = 0.0, worst = 0.0;
    uint32_t s0 = 0, n = 0, n0 = 0, seen = 0;
    int t0 = -1, armed = 0, at0 = -1, meas = 0;
    vibe_wasm_init(RATE);
    run(0.3);
    t0 = pv_val[P_TEMPO];
    while (t < 75.0) {                   /* (a pulse whenever its time has come: the blocks between) */
        if (t >= next) {
            vibe_wasm_event(VIBE_EV_CLOCK, 0, 1, n ? (float)per : 0.0f, 0);
            n++;
            next += per;
            meas = at0 >= 0 && (n - n0) % 16u == 0u;   /* a bar line since it started: looked at after this block */
            if (n == 9u) {               /* the clock runs: PLAY, between two pulses */
                block();
                t += (double)BLOCK / (double)RATE;
                vibe_wasm_event(VIBE_EV_BUTTON, VB_PLAY, 1, 0, 0);
                vibe_wasm_event(VIBE_EV_BUTTON, VB_PLAY, 0, 0, 0);
                block();
                t += (double)BLOCK / (double)RATE;
                armed = !pk_ui.run && ci_arm;
            }
        }
        block();
        t += (double)BLOCK / (double)RATE;
        if (at0 < 0 && pv_ui.run) {      /* it started: at which pulse */
            at0 = (int)n;
            n0 = n;
            s0 = pv_ui.steps;
        } else if (meas) {
            double off = (double)(pv_ui.steps - s0) - (double)(n - n0) / 2.0;   /* (a step is an eighth: two pulses) */
            seen++;
            meas = 0;
            if (fabs(off) > fabs(worst))
                worst = off;
        }
    }
    CHECK(pv_val[P_TEMPO] == (int)(bpm + 0.5), "CLK IN at %.1f BPM: TEMPO %d (it was %d)", bpm, pv_val[P_TEMPO], t0);
    CHECK(armed && at0 == 10, "PLAY between pulses 9 and 10 waits for the next one, and starts on it (on %d)", at0);
    CHECK(seen > 10u && seen + 1u >= (n - n0) / 16u && fabs(worst) < 0.5,
          "for a minute the steps keep to the pulses: at each of %u bar lines (of %u) the step the pulses say (%.1f off)",
          seen, (n - n0) / 16u, worst);
    run(1.5);                            /* the clock stops: TEMPO stays */
    CHECK(pv_val[P_TEMPO] == (int)(bpm + 0.5) && !ci_on, "the clock stops: TEMPO stays at %d", pv_val[P_TEMPO]);
    vibe_wasm_event(VIBE_EV_BUTTON, VB_SHIFT, 1, 0, 0);   /* SYNC off */
    press(VB_ENTER, 0);
    vibe_wasm_event(VIBE_EV_BUTTON, VB_SHIFT, 0, 0, 0);
    for (n = 0; n < 40u; n++) {
        vibe_wasm_event(VIBE_EV_CLOCK, 0, 1, n ? 0.1f : 0.0f, 0);
        run(0.1);
    }
    CHECK(pv_val[P_TEMPO] == (int)(bpm + 0.5), "SYNC off: a clock at 150 is left alone (TEMPO %d)", pv_val[P_TEMPO]);
}

/* ---- clktap: pulses a beat apart, as a hand taps them (a little off each time): quarter notes ---- */
static void case_clktap(void)
{
    static const double JIT[8] = {0.0, 0.008, -0.006, 0.003, -0.009, 0.005, 0.0, -0.004};
    double t = 0.0, next = 0.0, prev = 0.0;
    uint32_t n = 0, s0 = 0, s1 = 0, n0 = 0;
    int t0, armed = 0, at0 = -1, tempo4 = 0;
    vibe_wasm_init(RATE);
    run(0.3);
    t0 = pv_val[P_TEMPO];
    while (t < 10.0) {                   /* a tap at 120 BPM, every half second give or take 9 ms */
        if (t >= next) {
            vibe_wasm_event(VIBE_EV_CLOCK, 0, 1, n ? (float)(next - prev) : 0.0f, 0);
            prev = next;
            n++;
            next = 0.5 * (double)n + JIT[n & 7u];
            if (n == 4u)
                tempo4 = pv_val[P_TEMPO];
            if (n == 5u) {               /* PLAY between two taps: it waits for the next */
                block();
                t += (double)BLOCK / (double)RATE;
                vibe_wasm_event(VIBE_EV_BUTTON, VB_PLAY, 1, 0, 0);
                vibe_wasm_event(VIBE_EV_BUTTON, VB_PLAY, 0, 0, 0);
                block();
                t += (double)BLOCK / (double)RATE;
                armed = !pk_ui.run && ci_arm;
            }
        }
        block();
        t += (double)BLOCK / (double)RATE;
        if (at0 < 0 && pv_ui.run) {
            at0 = (int)n;
            n0 = n;
            s0 = pv_ui.steps;
        }
    }
    s1 = pv_ui.steps;
    CHECK(abs(tempo4 - 120) <= 2 && abs(pv_val[P_TEMPO] - 120) <= 2 && ci_div == 1u,
          "taps a beat apart: TEMPO %d after four, %d after %u (it was %d), taken as quarter notes", tempo4, pv_val[P_TEMPO], n, t0);
    CHECK(armed && at0 == 6, "PLAY between taps 5 and 6 starts on the next tap (on %d)", at0);
    CHECK(n > n0 && abs((int)(s1 - s0) - (int)(2u * (n - n0))) <= 2,
          "the groove at the taps' tempo: %u steps over %u taps (two a tap)", s1 - s0, n - n0);
    run(1.5);                            /* the taps stop: TEMPO stays */
    CHECK(abs(pv_val[P_TEMPO] - 120) <= 2 && !ci_on, "the taps stop: TEMPO stays at %d", pv_val[P_TEMPO]);
    for (n = 0; n < 40u; n++) {          /* then a clock of sixteenths at 100 */
        vibe_wasm_event(VIBE_EV_CLOCK, 0, 1, n ? 0.15f : 0.0f, 0);
        run(0.15);
    }
    CHECK(pv_val[P_TEMPO] == 100 && ci_div == 4u, "a clock of sixteenths after the taps: TEMPO %d", pv_val[P_TEMPO]);
}

/* ---- gate: GATE OUT and CV OUT with the kicks ---- */
static void case_gate(void)
{
    const float *rear = (const float *)vibe_wasm_rear();
    uint32_t last = 0;
    int kicks = 0, ons = 0, wrong = 0, was = 0, i, n, up = 0, longest = 0, shortest = 1 << 30;
    vibe_wasm_init(RATE);
    run(0.3);
    press(VB_PLAY, 0);
    last = pv_ui.steps;
    n = (int)(10.0 * RATE / (float)BLOCK);
    for (i = 0; i < n; i++) {
        int g;
        block();
        g = rear[1] > 2.5f;
        if (pv_ui.steps != last) {
            int sl = pv_ui.slice, k = sl >= 0 && !(pv_ui.dice & PV_DICE_REST) ? pv_break(pv_ui.brk)->kind[sl & 15] & 3 : 0;
            last = pv_ui.steps;
            if (k == 1) {
                kicks++;
                if (!g || rear[0] < 0.0f || rear[0] > 5.0f)
                    wrong++;
            }
        }
        if (g && !was) {
            ons++;
            up = 0;
        }
        if (g)
            up++;
        if (!g && was) {
            if (up > longest)
                longest = up;
            if (up < shortest)
                shortest = up;
        }
        was = g;
    }
    {
        double want = 15.0 / (double)pv_val[P_TEMPO], lo = (double)shortest * BLOCK / RATE, hi = (double)longest * BLOCK / RATE;
        CHECK(kicks > 4 && ons == kicks && !wrong, "ten seconds: %d kicks, the gate up %d times, at each kick with CV 0-5 V", kicks, ons);
        CHECK(lo > want - 0.01 && hi < want + 0.01, "each a sixteenth at %d BPM (%.0f ms): %.0f to %.0f ms", pv_val[P_TEMPO], want * 1000.0,
              lo * 1000.0, hi * 1000.0);
    }
    for (i = 0; i < 200 && !(rear[1] > 2.5f); i++)
        block();
    press(VB_PLAY, 0);                   /* STOP while it is up */
    CHECK(!pv_ui.run && rear[1] < 2.5f, "STOP: the gate goes down");
}

/* ---- link: the FM-1's screen ---- */
static void case_link(void)
{
    const uint32_t *ls = (const uint32_t *)vibe_wasm_link_screen();
    uint32_t s0, lit = 0, band[8] = {0};
    static const int BY[9] = {0, 28, 92, 106, 134, 150, 182, 204, 240};
    int i, j;
    vibe_wasm_init(RATE);
    run(0.3);
    press(VB_PLAY, 0);
    for (i = 0; i < 60; i++) {
        run(0.032);
        vibe_wasm_draw();
    }
    s0 = ls[0];
    for (i = 0; i < 240 * 240; i++)
        if (lk_px[i]) {
            lit++;
            for (j = 0; j < 8; j++)
                if (i / 240 >= BY[j] && i / 240 < BY[j + 1])
                    band[j]++;
        }
    CHECK(s0 > 0u && lit > 10000u, "drawn and sent (%u times so far): %u pixels lit", s0, lit);
    for (i = 0, j = 1; i < 8; i++)
        if (band[i] < 60u)
            j = 0;
    CHECK(j, "every band has something in it: head %u, wave %u, steps %u, keys %u, tabs %u, values %u, tape %u, status %u",
          band[0], band[1], band[2], band[3], band[4], band[5], band[6], band[7]);
    app_say("PATTERN KEEPS ITS DICE 99 AND MORE", "AND A SECOND PART THAT IS FAR TOO LONG");
    for (i = 0; i < 4; i++) {
        run(0.032);
        vibe_wasm_draw();
    }
    CHECK(ls[0] > s0, "a message far too long for the screen: drawn inside it (sent again: %u)", ls[0]);
}

/* ---- stop: the VIBE's STOP, decided by the audio flow (q_apply's Q_STOP) ---- */
static void case_stop(void)
{
    double per = 0.125;
    int i, held, armed, loud, quiet_n;
    vibe_wasm_init(RATE);
    run(0.3);
    press(VB_PLAY, 0);
    run(1.0);
    CHECK(pv_ui.run, "PLAY: it plays");
    for (i = 0; i < 2; i++) {            /* (twice with no block between: a double click faster than a block) */
        vibe_wasm_event(VIBE_EV_BUTTON, VB_STOP, 1, 0, 0);
        vibe_wasm_event(VIBE_EV_BUTTON, VB_STOP, 0, 0, 0);
    }
    run(0.5);
    CHECK(!pv_ui.run && !pk_ui.run, "STOP twice before a block: stopped, and not started again");
    vibe_wasm_event(VIBE_EV_PAD, 0, 1, 0.9f, 0);     /* a pad and a key held */
    vibe_wasm_event(VIBE_EV_KEY, 1, 1, 0.9f, 0);
    run(0.1);
    held = pl_keys != 0u;
    press(VB_STOP, 0);
    CHECK(held && pl_keys == 0u, "STOP when stopped: every key let go (held before it: %d)", held);
    vibe_wasm_event(VIBE_EV_PAD, 0, 0, 0.0f, 0);     /* (let go after: nothing comes back) */
    vibe_wasm_event(VIBE_EV_KEY, 1, 0, 0.0f, 0);
    run(0.1);
    CHECK(pl_keys == 0u && !pv_ui.run, "the pad and the key let go after it: nothing held, still stopped");
    for (i = 0; i < 12; i++) {           /* a clock at CLK IN: sixteenths at 120 */
        vibe_wasm_event(VIBE_EV_CLOCK, 0, 1, i ? (float)per : 0.0f, 0);
        run(per);
    }
    vibe_wasm_event(VIBE_EV_BUTTON, VB_PLAY, 1, 0, 0);   /* PLAY between two pulses: it waits for the next */
    vibe_wasm_event(VIBE_EV_BUTTON, VB_PLAY, 0, 0, 0);
    block();
    armed = ci_arm && !pk_ui.run;
    vibe_wasm_event(VIBE_EV_BUTTON, VB_STOP, 1, 0, 0);   /* STOP before it comes */
    vibe_wasm_event(VIBE_EV_BUTTON, VB_STOP, 0, 0, 0);
    block();
    for (i = 0; i < 16; i++) {
        vibe_wasm_event(VIBE_EV_CLOCK, 0, 1, (float)per, 0);
        run(per);
    }
    CHECK(armed && ci_on && !pv_ui.run, "a clock at CLK IN: PLAY waits for its pulse (%d), STOP before it calls the start off", armed);
    /* 2.7.1: every effect locked on in turn; stopped, a locked roll went on for ever */
    loud = 0;
    quiet_n = 0;
    for (i = 0; i < FX_COUNT; i++) {
        float a, b;
        pk_pick(0, 1);
        pk_lock(0, 1, 1);
        press(VB_PLAY, 0);
        run(0.8);
        press(VB_STOP, 0);
        run(5.0);                        /* (tails, ECHO's the longest) */
        a = out_peak(0.5);
        if (a > 0.02f)
            printf("FAIL %s locked on: STOP leaves %.3f\n", pv_fx[pk_key_fx(0)].name, a), loud++;
        vibe_wasm_event(VIBE_EV_PAD, 0, 1, 0.9f, 0);
        b = out_peak(0.6);
        vibe_wasm_event(VIBE_EV_PAD, 0, 0, 0.0f, 0);
        run(0.1);
        if (b < 0.02f)
            printf("     %s locked on: a slice held is silent\n", pv_fx[pk_key_fx(0)].name), quiet_n++;
        pk_lock(0, -1, 1);
    }
    CHECK(!loud && quiet_n == 1, "each of the %d effects locked on: STOP is silence (%d go on), and a slice held plays through all but one (%d: KILL)",
          FX_COUNT, loud, quiet_n);
}

static uint8_t *bank_more(uint32_t *n);
/* ---- hung: nothing goes on by itself with the break stopped ---- */
static void fx_on_key(int fx)            /* effect fx on the first black key, with its own settings */
{
    int k;
    for (k = 0; k < FX_COUNT && pk_key_fx(0) != fx; k++)
        pk_pick(0, 1);
}
static void case_hung(void)
{
    static const int KEY_LAST[3] = {0, 1, 2};    /* the slice's key let go first, the effect's first, or a tap under a lock */
    int fx, o, hung = 0, silent = 0, wah = 0;
    vibe_wasm_init(RATE);
    run(0.3);
    for (fx = 0; fx < FX_COUNT; fx++) {
        fx_on_key(fx);
        for (o = 0; o < 3; o++) {
            float a = 0.0f, b;
            if (KEY_LAST[o] == 2)
                pk_lock(0, 1, 1);
            else
                vibe_wasm_event(VIBE_EV_KEY, 1, 1, 0.9f, 0);         /* the effect */
            vibe_wasm_event(VIBE_EV_PAD, 4, 1, 0.9f, 0);             /* the slice */
            a = out_peak(0.5);
            vibe_wasm_event(o == 1 ? VIBE_EV_KEY : VIBE_EV_PAD, o == 1 ? 1 : 4, 0, 0.0f, 0);
            run(0.3);
            if (o < 2)
                vibe_wasm_event(o == 1 ? VIBE_EV_PAD : VIBE_EV_KEY, o == 1 ? 4 : 1, 0, 0.0f, 0);
            run(fx == FX_ECHO || fx == FX_VERB || fx == FX_ACCENT || fx == FX_COMB ? 6.0 : 0.7);
            b = out_peak(0.3);
            if (b > 0.004f)
                printf("FAIL %s, %s: %.3f goes on\n", pv_fx[fx].name, o == 0 ? "the slice let go first" : o == 1 ? "the effect let go first" : "locked", b), hung++;
            silent += a < 0.02f;
            wah++;
            if (KEY_LAST[o] == 2)
                pk_lock(0, -1, 1);
        }
    }
    CHECK(!hung && wah == 3 * FX_COUNT, "a slice played stopped, under each of the %d effects, held or locked: it ends (%d go on)", FX_COUNT, hung);
    CHECK(silent <= 6, "and while it is held it sounds (%d of %d do not)", silent, wah);
}

/* ---- taps ---- */
static void at_stage(int what, int x, int y) { vibe_wasm_event(VIBE_EV_STAGE, what, what != VIBE_STAGE_UP, (float)(y * 4096 + x), 0); }
static double keys_ms(double secs, int *most)      /* how long a key is down in so long, and how many at once */
{
    long n = (long)(secs * (double)RATE / (double)BLOCK + 0.5), k = 0;
    while (n-- > 0) {
        int c = __builtin_popcount(pl_keys);
        block();
        c = __builtin_popcount(pl_keys);
        k += c > 0;
        if (most && c > *most)
            *most = c;
    }
    return 1000.0 * (double)k * (double)BLOCK / (double)RATE;
}
static void tap_at(int type, int id, int d)
{
    if (type != VIBE_EV_STAGE)
        vibe_wasm_event(type, id, d, d ? 0.8f : 0.0f, 0);
    else                                 /* (0..15 a slice, 16 and on an effect's key: its middle) */
        at_stage(d ? VIBE_STAGE_DOWN : VIBE_STAGE_UP, S_X0 + (id < 16 ? S_W * (2 * id + 1) / 32 : S_W * (2 * (id - 16) + 1) / (2 * PV_NKEYS)),
                 id < 16 ? SW_Y + SW_H / 2 : SX_Y + (SX_H - SP_H) / 2);
}
static void case_taps(void)
{
    static const struct { const char *name; int type, n; } W[3] = {{"the 25 keys", VIBE_EV_KEY, 25}, {"the 16 pads", VIBE_EV_PAD, 16}, {"the stage's slices and effects", VIBE_EV_STAGE, 16 + PV_NKEYS}};
    const int len = (int)(0.4f * RATE) / BLOCK;
    float *S = mmap(0, (size_t)(2 * len * BLOCK) * sizeof *S, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    int w, i, t, k, most = 0;
    double ms;
    vibe_wasm_init(RATE);
    run(0.3);
    press(VB_PLAY, 0);
    run(2.1);
    for (w = 0; w < 3; w++) {
        int bad = 0, deaf = 0;
        double lo = 1e9, hi = 0.0, faint = 1e9;
        for (i = 0; i < W[w].n; i++) {
            double e = 0.0;
            for (t = 0; t < 2; t++) {    /* the same moment of the groove without the tap and with it */
                fflush(stdout);
                if (!fork()) {
                    if (t) {
                        tap_at(W[w].type, i, 1);
                        tap_at(W[w].type, i, 0);
                    }
                    for (k = 0; k < len; k++) {
                        block();
                        memcpy(S + (t * len + k) * BLOCK, vibe_wasm_io() + VIBE_MAX_BLOCK, (size_t)BLOCK * sizeof *S);
                    }
                    _exit(0);
                }
                wait(0);
            }
            for (k = 0; k < len * BLOCK; k++)
                e += (double)(S[k] - S[len * BLOCK + k]) * (S[k] - S[len * BLOCK + k]);
            e = 10.0 * log10(e / (len * BLOCK) + 1e-20);
            faint = e < faint ? e : faint;
            deaf += e < -40.0;
            tap_at(W[w].type, i, 1);
            tap_at(W[w].type, i, 0);
            ms = keys_ms(0.3, 0);
            lo = ms < lo ? ms : lo;
            hi = ms > hi ? ms : hi;
            bad += pl_keys != 0;
            run(0.11);
        }
        CHECK(!bad && !deaf && lo > 90.0 && hi < 110.0, "%s tapped over the groove: down for %.0f to %.0f ms, and heard (the faintest changes it by %.1f dB)", W[w].name, lo, hi, faint);
    }
    tap_at(VIBE_EV_KEY, 1, 1);
    run(0.05);
    tap_at(VIBE_EV_KEY, 1, 0);
    ms = keys_ms(0.3, 0);
    CHECK(ms < 3.0, "a key held for 50 ms ends as it is let go (%.1f ms later)", ms);
    tap_at(VIBE_EV_KEY, 1, 1);
    tap_at(VIBE_EV_KEY, 1, 0);
    run(0.04);
    tap_at(VIBE_EV_KEY, 1, 1);
    tap_at(VIBE_EV_KEY, 1, 0);
    ms = keys_ms(0.3, 0);
    CHECK(ms > 90.0 && ms < 110.0, "tapped twice in 40 ms: the second has its own time (%.0f ms)", ms);
    tap_at(VIBE_EV_STAGE, 0, 1);
    for (i = 1; i < 16; i++) {
        keys_ms(0.008, &most);
        at_stage(VIBE_STAGE_MOVE, S_X0 + S_W * (2 * i + 1) / 32, SW_Y + SW_H / 2);
    }
    tap_at(VIBE_EV_STAGE, 15, 0);
    ms = keys_ms(0.3, &most);
    CHECK(most == 1 && ms > 90.0 && ms < 110.0, "a slide over the slices: %d at a time, and the last one has its time (%.0f ms)", most, ms);
    vibe_wasm_event(VIBE_EV_MIDI, 0, 0, 0, 0x99 | 38 << 8 | 100 << 16);
    vibe_wasm_event(VIBE_EV_MIDI, 0, 0, 0, 0x89 | 38 << 8);
    block();
    CHECK(!tap_wait && !pl_keys, "MIDI ends where it says");
}

/* ---- tape ---- */
static float tape_phase(int bars)        /* how many beats the loop is ahead of the break, of its own length or two bars */
{
    float len = (float)(bars * 4), m = len < 8.0f ? len : 8.0f;
    float d = (float)pv_ui.tape_pos / 65536.0f * len - (float)pv_ui.base / 65536.0f * 8.0f;
    d = fmodf(d, m);
    return d < 0.0f ? d + m : d;
}
static float apart_by(float a, float b, float m)   /* two places on a circle m round */
{
    float d = fmodf(fabsf(a - b), m);
    return d > m * 0.5f ? m - d : d;
}
static void stop_btn(void) { press(VB_STOP, 0); }
static void case_tape(int bars)
{
    int k, z = bars == 4 ? 2 : bars == 2 ? 1 : 0;
    float a, b, c, worst = 0.0f, worst_r = 0.0f, m = bars == 1 ? 4.0f : 8.0f;
    uint32_t n;
    uint8_t *more = bank_more(&n);
    add("more.pvb", more, n);
    vibe_wasm_init(RATE);
    run(0.3);
    pk_set(P_GHOST, 0);
    pk_set(P_BARS, z);
    pk_set(P_TLEVEL, 100);
    press(VB_PLAY, 0);
    run(bars * 2.0 + 1.0);
    for (k = 0; k < 6; k++) {            /* REC at six places in the bars, none of them on a line */
        press(VB_PLAY, 0);
        press(VB_PLAY, 0);
        run(bars * 2.0 + 0.33 + 0.41 * k);
        press(VB_REC, 0);
        run(1.0);
        a = tape_phase(bars);
        press(k & 1 ? VB_STOP : VB_PLAY, 0);   /* (the loop plays on alone, or rests) */
        run(0.7);
        if (pk_ui.run || pv_ui.tape_rest == (k & 1))
            CHECK(0, "%s: the loop %s", k & 1 ? "STOP" : "PLAY", k & 1 ? "rests" : "plays on");
        press(VB_PLAY, 0);
        run(2.0);
        b = tape_phase(bars);
        if (apart_by(a, b, m) > worst)
            worst = apart_by(a, b, m);
        pk_act(A_RESET, 1, pl_now);
        run(2.0);
        c = tape_phase(bars);
        if (apart_by(a, c, m) > worst_r)
            worst_r = apart_by(a, c, m);
        if (pv_ui.tape != PV_TAPE_PLAY)
            CHECK(0, "REC %d: no loop (%d)", k, pv_ui.tape);
        pk_act(A_WIPE, 1, pl_now);
        run(0.05);
        pk_set(P_BARS, z);               /* (RESET: the scene's own again) */
        pk_set(P_GHOST, 0);
        pk_set(P_TLEVEL, 100);
    }
    CHECK(worst < 0.03f && worst_r < 0.03f, "%d bar%s grabbed at six odd moments: after PLAY the loop is with the break as it was (%.3f of a beat off, after RESET %.3f)",
          bars, bars > 1 ? "s" : "", worst, worst_r);
    run(bars * 2.0 + 1.0);
    press(VB_REC, 0);
    run(0.5);
    stop_btn();
    run(0.5);
    a = out_peak(2.0);
    CHECK(!pv_ui.run && pv_ui.tape == PV_TAPE_PLAY && a > 0.05f, "STOP: the loop plays on alone (%.2f), and the screen says so (%s)", a, pk_ui.msg[0]);
    stop_btn();
    run(0.2);
    a = out_peak(3.0);
    CHECK(a < 0.0005f && pv_ui.tape == PV_TAPE_PLAY && pv_ui.tape_rest, "STOP again: it rests (%.4f)", a);
    k = pv_ui.tape_pos;
    run(1.0);
    CHECK(k == pv_ui.tape_pos, "and stands");
    press(VB_REC, 0);
    a = out_peak(2.0);
    CHECK(a > 0.05f && !pv_ui.tape_rest && pv_ui.tape == PV_TAPE_PLAY, "REC: it plays again (%.2f), and takes no layer yet", a);
    stop_btn();
    press(VB_PLAY, 0);
    run(1.0);
    CHECK(pv_ui.run && !pv_ui.tape_rest, "PLAY after a rest: both");
    press(VB_PLAY, 0);
    run(0.3);
    a = out_peak(2.0);
    CHECK(!pv_ui.run && pv_ui.tape_rest && pv_ui.tape == PV_TAPE_PLAY && a < 0.0005f, "PLAY pressed to stop: both at once (%.4f; %s, %s)", a, pk_ui.msg[0], pk_ui.msg[1]);
    press(VB_PLAY, 0);
    run(1.0);
    CHECK(pv_ui.run && !pv_ui.tape_rest, "and again: both");
    drop("more.pvb");
    run(1.0);
    CHECK(pv_nkits() == 13 && pv_ui.run && pv_ui.tape == PV_TAPE_PLAY && !pv_ui.tape_rest, "another bank while it plays: the loop is still there");
    TR.has = TR.playing = 1;
    TR.bpm = 120.0;
    vibe_wasm_event(VIBE_EV_TRANSPORT, VIBE_TRANSPORT_PLAY, 1, 0.0f, 0);
    run(2.0);
    TR.playing = 0;
    vibe_wasm_event(VIBE_EV_TRANSPORT, VIBE_TRANSPORT_PLAY, 0, 0.0f, 0);
    run(0.3);
    a = out_peak(2.0);
    CHECK(!pv_ui.run && pv_ui.tape_rest && a < 0.0005f, "the host stops: the break and the loop (%.4f)", a);
    vibe_wasm_event(VIBE_EV_TRANSPORT, VIBE_TRANSPORT_PLAY, 1, 0.0f, 0);
    TR.playing = 1;
    run(1.0);
    CHECK(pv_ui.run && !pv_ui.tape_rest, "and starts: both");
    TR.playing = 0;
    vibe_wasm_event(VIBE_EV_TRANSPORT, VIBE_TRANSPORT_PLAY, 0, 0.0f, 0);
    run(0.1);
    pk_act(A_WIPE, 1, pl_now);
    run(0.1);
    CHECK(pv_ui.tape == PV_TAPE_EMPTY && !pv_ui.tape_rest, "REC held: wiped");
    TR.has = 0;
    fx_on_key(FX_ECHO);                  /* the echo at its longest */
    pk_set(P_KEYP(0, 1), 100);
    pk_lock(0, 1, 1);
    press(VB_PLAY, 0);
    run(3.0);
    stop_btn();
    run(3.0);
    a = out_peak(0.5);
    stop_btn();
    run(0.1);
    b = out_peak(0.5);
    CHECK(a > 0.01f && b < 0.0005f, "ECHO's REPEATS at 100: it rings on after STOP (%.2f), and STOP again ends it (%.4f)", a, b);
    run(0.2);
    press(VB_PLAY, 0);
    run(2.0);
    stop_btn();
    run(0.6);
    a = out_peak(0.5);
    CHECK(a > 0.01f, "and it is there the next time (%.2f)", a);
}

/* ---- input ---- */
static int bad_bits(float v) { union { float f; uint32_t u; } x; x.f = v; return (x.u >> 23 & 255u) == 255u; }
static void case_input(void)
{
    static const uint32_t BAD[8] = {0x7FC00000u, 0x7F800000u, 0xFF800000u, 0x7F800001u, 0x7F7FFFFFu, 0xFF7FFFFFu, 0x60000000u, 0x41200000u};
    int fx, i, n = 0, blocks = 0;
    float pk = 0.0f, after;
    vibe_wasm_init(RATE);
    run(0.3);
    press(VB_F6, 0);                     /* THRU */
    press(VB_PLAY, 0);
    press(VB_F3, 0);                     /* LIVE waits for the bar */
    for (fx = 0; fx < 2 * FX_COUNT; fx++) {
        fx_on_key(fx % FX_COUNT);
        pk_lock(0, 1, 1);
        if (fx == 5 || fx == 40)
            press(VB_REC, 0);            /* and the tape, a layer later */
        for (i = 0; i < (int)(0.12f * RATE / (float)BLOCK); i++) {
            float *io = vibe_wasm_io();
            int j;
            IN_ON = 1;
            in_fill(BLOCK);
            for (j = 0; j < BLOCK; j += 1 + (i * 7 + fx) % 41) {
                union { uint32_t u; float f; } x;
                x.u = BAD[(j + i + fx) & 7];
                io[j] = x.f;
            }
            vibe_wasm_audio(BLOCK, 1);
            blocks++;
            for (j = 0; j < 2 * VIBE_MAX_BLOCK; j++)
                if (j % VIBE_MAX_BLOCK < BLOCK) {
                    float o = io[VIBE_MAX_BLOCK + j];
                    n += bad_bits(o);
                    if (!bad_bits(o) && fabsf(o) > pk)
                        pk = fabsf(o);
                }
        }
        pk_lock(0, -1, 1);
    }
    CHECK(!n && pk <= 1.0f && pk > 0.05f, "%d blocks with no numbers at IN 1, under every effect: a sound came out each time (%d samples were none, the loudest %.2f)", blocks, n, pk);
    CHECK(!bad_bits(in_peak) && in_level <= 1000000u, "and the meter stands (%u)", in_level);
    run(0.5);
    after = out_peak(1.0);
    CHECK(after > 0.05f && pv_ui.tape >= PV_TAPE_PLAY, "after them it plays on, with its loop (%.2f)", after);
    IN_ON = 0;
}

/* ---- daw: never a frame drawn ---- */
static int daw_index(const char *id)
{
    int i;
    for (i = 0; i < NDAW; i++)
        if (!strcmp(DAW[i].id, id))
            return i;
    return -1;
}
static void case_daw(void)
{
    int g = daw_index("gate"), t = daw_index("tempo"), id = pv_param_at(PG_PLAY, 0), j, v0, k, made;
    uint32_t ch;
    float was;
    alarm(60);
    vibe_wasm_init(RATE);
    run(0.3);
    ch = vibe_wasm_param_changed(0);
    CHECK(ch != 0u, "the first blocks tell the DAW every value (0x%08x)", ch);
    for (j = 0; j < NDAW && DAW[j].p != id; j++)
        ;
    v0 = pv_val[id];
    vibe_wasm_event(VIBE_EV_ENCODER, VE_1, 0, 3.0f, 0);  /* encoder 1 on the PLAY page */
    run(0.1);
    ch = vibe_wasm_param_changed(0);
    CHECK(j < NDAW && pv_val[id] != v0 && (int)vibe_param_get(j) == pv_val[id] && (ch >> j & 1u),
          "no frame drawn: encoder 1 turns %s %d -> %d and the DAW is told (%g)", j < NDAW ? DAW[j].id : "?", v0, pv_val[id],
          j < NDAW ? vibe_param_get(j) : -1.0f);
    vibe_wasm_param_set(g, 70.0f);       /* the DAW moves GATE */
    run(0.1);
    ch = vibe_wasm_param_changed(0);
    CHECK(pv_val[P_GATE] == 70 && !(ch >> g & 1u) && vibe_param_get(g) == 70.0f,
          "the DAW moves gate to 70: taken (%d), and not sent back (0x%08x)", pv_val[P_GATE], ch);
    was = vibe_param_get(t);
    vibe_wasm_event(VIBE_EV_TRANSPORT, VIBE_TRANSPORT_TEMPO, 0, 133.0f, 0);
    run(0.1);
    ch = vibe_wasm_param_changed(0);
    CHECK(pv_val[P_TEMPO] == 133 && !(ch >> t & 1u) && vibe_param_get(t) == was,
          "the host's tempo is followed (%d) and not recorded as a move (the DAW's tempo parameter stays %g)", pv_val[P_TEMPO], was);
    IN_ON = 1;                           /* LIVE: the next two bars of IN 1 */
    press(VB_F3, 0);
    for (k = 0; k < 150 && cap_done == cap_seen; k++)
        run(0.1);
    run(0.2);
    made = live_req != live_ack || live_req != 0u;     /* (made into the kit already: only a frame drawn could have) */
    vibe_wasm_event(VIBE_EV_PAD, 0, 1, 0.9f, 0);       /* the next control */
    run(0.1);
    vibe_wasm_event(VIBE_EV_PAD, 0, 0, 0.0f, 0);
    run(0.1);
    IN_ON = 0;
    CHECK(cap_done != 0u && !made && cap_seen == cap_done && live_req != 0u && live_ack == live_req
          && pv_val[P_KIT] == live_kit[bank_cur],
          "no frame drawn: a LIVE take (recorded: %u) becomes the LIVE kit at the next control (kit %d)", cap_done, pv_val[P_KIT]);
}

/* ---- bankkits: the KIT parameter follows the bank ---- */
static uint8_t *bank_more(uint32_t *n)   /* the bank with its first three kits twice: twelve kits, and LIVE */
{
    const pv_bank_hdr_t *h = (const pv_bank_hdr_t *)(const void *)pv_bank_data;
    uint32_t nb = h->nbreaks, nk = h->nkits, head = 16u + nb * 256u + nk * 24u, more = 3u * 24u, i;
    uint8_t *b = malloc(pv_bank_size + more);
    pv_brk_t *br;
    memcpy(b, pv_bank_data, head);
    memcpy(b + head, pv_bank_data + 16u + nb * 256u, more);
    memcpy(b + head + more, pv_bank_data + head, pv_bank_size - head);
    ((pv_bank_hdr_t *)(void *)b)->nkits = (uint16_t)(nk + 3u);
    br = (pv_brk_t *)(void *)(b + 16);
    for (i = 0; i < nb; i++) {
        br[i].adpcm_off += more;
        br[i].ck_off += more;
    }
    *n = pv_bank_size + more;
    return b;
}
static void case_bankkits(void)
{
    uint32_t n;
    uint8_t *more = bank_more(&n), *five = malloc(pv_bank_size);
    const char *m;
    int i;
    alarm(60);
    memcpy(five, pv_bank_data, pv_bank_size);
    ((pv_bank_hdr_t *)(void *)five)->nkits = 5;          /* the first five of the nine */
    add("more.pvb", more, n);
    add("five.pvb", five, pv_bank_size);
    vibe_wasm_init(RATE);
    run(0.3);
    CHECK(daw_p[daw_ki].max == 9.0f && daw_p[daw_ki].steps == 10 && !strcmp(daw_p[daw_ki].choices[9], "LIVE IN"),
          "nine kits and LIVE: KIT 0..%g, the last \"%s\"", daw_p[daw_ki].max, daw_p[daw_ki].choices[9]);
    m = drop("more.pvb");
    run(0.3);
    vibe_wasm_event(VIBE_EV_PAD, 0, 1, 0.9f, 0);         /* (any control: the jobs run) */
    vibe_wasm_event(VIBE_EV_PAD, 0, 0, 0.0f, 0);
    run(0.1);
    CHECK(!strcmp(m, "KITS LOADING") && pv_nkits() == 13 && daw_p[daw_ki].max == 12.0f && daw_p[daw_ki].steps == 13
          && !strcmp(daw_p[daw_ki].choices[12], "LIVE IN"),
          "a bank of twelve kits dropped: KIT 0..%g, the last \"%s\"", daw_p[daw_ki].max, daw_p[daw_ki].choices[12]);
    for (i = 0; i < 4; i++) {            /* encoder A to the end: LIVE */
        vibe_wasm_event(VIBE_EV_ENCODER, VE_A, 0, 4.0f, 0);
        run(0.1);
    }
    CHECK(pv_val[P_KIT] == 12 && vibe_param_get(daw_ki) == 12.0f, "encoder A to LIVE, kit 13 of 13: the DAW is told %g",
          vibe_param_get(daw_ki));
    vibe_wasm_param_set(daw_ki, 10.0f);  /* the DAW picks the eleventh */
    run(0.1);
    CHECK(pv_val[P_KIT] == 10, "the DAW picks kit 11: it plays it (%d)", pv_val[P_KIT]);
    m = drop("five.pvb");
    run(0.3);
    vibe_wasm_draw();                    /* (or a frame drawn) */
    run(0.1);
    CHECK(!strcmp(m, "KITS LOADING") && pv_nkits() == 6 && daw_p[daw_ki].max == 5.0f && daw_p[daw_ki].steps == 6
          && !strcmp(daw_p[daw_ki].choices[5], "LIVE IN") && pv_val[P_KIT] == 0 && vibe_param_get(daw_ki) == 0.0f,
          "a bank of five, which has no kit 11: KIT 0..%g, the scene's own (%d) and not LIVE, which is empty; the DAW is told %g",
          daw_p[daw_ki].max, pv_val[P_KIT] + 1, vibe_param_get(daw_ki));
}

/* ---- xypad: the effect keys dragged ---- */
static void stage(int id, int x, int y, int ptr)
{
    vibe_wasm_event(VIBE_EV_STAGE, id, id == VIBE_STAGE_UP ? 0 : 1, (float)(y * 4096 + x), ptr);
}
static void case_xypad(void)
{
    int k = 4, k2 = 8, x0 = S_X0 + k * (S_W / PV_NKEYS) + 40, y0 = SX_Y + 45, x2 = S_X0 + k2 * (S_W / PV_NKEYS) + 40, i;
    int a0, b0, a1, b1, c0, c1, held, fx;
    vibe_wasm_init(RATE);
    vibe_wasm_event(VIBE_EV_STAGE, VIBE_STAGE_SHOWN, 1, 0, 0);
    run(0.3);
    press(VB_PLAY, 0);
    run(0.5);
    fx = pk_key_fx(k);
    a0 = pv_val[P_KEYP(k, 0)];
    b0 = pv_val[P_KEYP(k, 1)];
    stage(VIBE_STAGE_DOWN, x0, y0, 0);   /* held, and a hand that shakes by up to 6 pixels */
    for (i = 0; i < 30; i++) {
        stage(VIBE_STAGE_MOVE, x0 + (i % 3 - 1) * 6, y0 + (i % 2) * 5, 0);
        run(0.02);
    }
    held = pk_k.pad == k && (pl_keys >> PAD_BK[k] & 1u);
    CHECK(held && pv_val[P_KEYP(k, 0)] == a0 && pv_val[P_KEYP(k, 1)] == b0 && xy_p < 0,
          "%s held on the stage, the hand shaking a little: the key held, nothing turned (%d, %d)", pv_fx[fx].name,
          pv_val[P_KEYP(k, 0)], pv_val[P_KEYP(k, 1)]);
    for (i = 1; i <= 40; i++) {          /* dragged 120 pixels right and 120 up */
        stage(VIBE_STAGE_MOVE, x0 + i * 3, y0 - i * 3, 0);
        run(0.02);
    }
    a1 = pv_val[P_KEYP(k, 0)];
    b1 = pv_val[P_KEYP(k, 1)];
    CHECK(xy_p == 0 && a1 > a0 && (pv_fxp[fx][1].name ? b1 > b0 : b1 == b0) && pk_k.pad == k,
          "dragged right and up: %s %d -> %d, %s %d -> %d (encoders 1 and 2 with the key held)", pv_fxp[fx][0].name, a0, a1,
          pv_fxp[fx][1].name ? pv_fxp[fx][1].name : "-", b0, b1);
    stage(VIBE_STAGE_DOWN, x2, y0, 1);   /* a second hand holds ECHO's key, shaking more than the first did */
    c0 = pv_val[P_KEYP(k2, 0)];
    for (i = 1; i <= 20; i++) {          /* and the first drags on to the right */
        stage(VIBE_STAGE_MOVE, x0 + 120 + i * 3, y0 - 120, 0);
        stage(VIBE_STAGE_MOVE, x2 + (i % 2) * 14, y0 - (i % 2) * 14, 1);
        run(0.02);
    }
    c1 = pv_val[P_KEYP(k2, 0)];
    CHECK(xy_p == 0 && pk_k.pad == k2 && c1 > c0 && pv_val[P_KEYP(k, 0)] == a1,
          "a second key held: the drag turns %s's %s (%d -> %d) as encoder 1 would, the last key pressed; its own hand turns nothing",
          pv_fx[pk_key_fx(k2)].name, pv_fxp[pk_key_fx(k2)][0].name, c0, c1);
    stage(VIBE_STAGE_UP, x2, y0, 1);
    run(0.05);
    for (i = 1; i <= 20; i++) {          /* that hand gone: back left and down */
        stage(VIBE_STAGE_MOVE, x0 + 180 - i * 3, y0 - 120 + i * 3, 0);
        run(0.02);
    }
    CHECK(pk_k.pad == k && pv_val[P_KEYP(k, 0)] < a1 && (pv_fxp[fx][1].name ? pv_val[P_KEYP(k, 1)] < b1 : 1)
          && pv_val[P_KEYP(k2, 0)] == c1,
          "that key let go: %s's again, back left and down (%d, %d)", pv_fx[fx].name, pv_val[P_KEYP(k, 0)],
          pv_val[P_KEYP(k, 1)]);
    a1 = pv_val[P_KEYP(k, 0)];
    b1 = pv_val[P_KEYP(k, 1)];
    stage(VIBE_STAGE_UP, x0 + 120, y0 - 60, 0);
    run(0.1);
    CHECK(xy_p < 0 && !(pl_keys >> PAD_BK[k] & 1u) && pv_val[P_KEYP(k, 0)] == a1 && pv_val[P_KEYP(k, 1)] == b1,
          "let go: the key let go, the settings stay (%d, %d)", a1, b1);
    stage(VIBE_STAGE_DOWN, x0, y0, 0);   /* held and dragged again, and the stage hidden halfway */
    for (i = 1; i <= 10; i++) {
        stage(VIBE_STAGE_MOVE, x0 + i * 4, y0, 0);
        run(0.02);
        vibe_wasm_draw();                /* (the picture with the pad on it drawn: a frame at each step) */
        vibe_wasm_stage_draw();
    }
    vibe_wasm_event(VIBE_EV_STAGE, VIBE_STAGE_HIDDEN, 0, 0, 0);
    run(0.1);
    CHECK(xy_p < 0 && pl_keys == 0u, "the stage hidden mid-drag: everything let go");
}

/* ---- 2.7: the scenes by name, the arrows, A/B and VARY, the line under the mouse ---- */
static void click(int x, int y, int mod)
{
    vibe_wasm_event(VIBE_EV_STAGE, VIBE_STAGE_DOWN, 1, (float)(y * 4096 + x), mod << 8);
    run(0.03);
    vibe_wasm_event(VIBE_EV_STAGE, VIBE_STAGE_UP, 0, (float)(y * 4096 + x), mod << 8);
    run(0.03);
}
static void wheel(float n)               /* (as the hosts send it: with no place) */
{
    vibe_wasm_event(VIBE_EV_STAGE, VIBE_STAGE_WHEEL, 0, n, 0);
    run(0.03);
}
static int said(const char *a, const char *b) { return !strcmp(pk_ui.msg[0], a) && !strcmp(pk_ui.msg[1], b); }
#define SCN_X(n) (S_X0 + (n) * SC_W + 20)    /* scene n + 1's place */
static void case_scenes(void)
{
    static const char *const KIT_OF[PV_SCENES] = {"AMEN", "THINK", "HERO", "SCORPIO", "RJPASIN", "BUMP", "AMEN", "FATED", "BUMP",
                                                  "SCORPIO", "KENSHIN", "HERO", "SCORPIO", "AMEN", "AMEN", "AMEN"};
    int i, ok = 1, y = SC_Y + 10, was;
    vibe_wasm_init(RATE);
    vibe_wasm_event(VIBE_EV_STAGE, VIBE_STAGE_SHOWN, 1, 0, 0);
    run(0.3);
    for (i = 0; i < PV_SCENES; i++)
        if (scn_yours(i) || strcmp(scn_name(i), SCN[i].name) || strcmp(pv_kit(pk_s.scn[i][P_KIT])->name, KIT_OF[i]))
            ok = 0;
    CHECK(ok, "the sixteen as they come: each by its own name, on the kit it is about");
    click(SCN_X(4), y, 0);
    CHECK(pk_s.cur == 4 && pv_val[P_TEMPO] == 170 && said("5 RJPASIN", ""), "stopped, a click on RJPASIN: there at once (scene %d, %d BPM, \"%s\")",
          pk_s.cur + 1, pv_val[P_TEMPO], pk_ui.msg[0]);
    click(SCN_X(0), y, 0);
    press(VB_PLAY, 0);
    run(0.6);
    click(SCN_X(6), y, 0);
    ok = pk_s.cur == 6 && pv_scene_pending() && pv_val[P_TEMPO] == 165 && said("7 RUSH", "NEXT BAR");
    run(3.0);
    CHECK(ok && !pv_scene_pending() && pv_val[P_TEMPO] == 174 && pv_ui.run && pv_lock_get(pv_val, 6) == PV_LOCK_ON,
          "playing, RUSH waits for the bar (\"%s %s\") and lands: %d BPM, its sub locked on", "7 RUSH", "NEXT BAR", pv_val[P_TEMPO]);
    pk_set(P_GHOST, 77);
    click(SCN_X(6), y, 0);
    CHECK(pv_val[P_GHOST] == 77 && !pv_scene_pending() && said("7 RUSH", ""), "clicked again it says its name, and what you turned stays (GHOST %d)", pv_val[P_GHOST]);
    was = pk_s.cur;
    wheel(3.0f);
    wheel(-1.0f);
    CHECK(pk_s.cur == was && pv_val[P_GHOST] == 77 && !pv_scene_pending(), "the wheel leaves the scenes alone (%d)", pk_s.cur + 1);
    stage(VIBE_STAGE_DOWN, SCN_X(6), y, 0);          /* held and moved along the row: each read out, none taken */
    ok = 1;
    for (i = 6; i <= 10; i++) {
        stage(VIBE_STAGE_MOVE, SCN_X(i), y + i - 8, 0);
        run(0.1);
        vibe_wasm_stage_draw();
        if (sc_at != i || pk_s.cur != was || pv_scene_pending())
            ok = 0;
    }
    stage(VIBE_STAGE_MOVE, SCN_X(10), SW_Y + 60, 0);
    stage(VIBE_STAGE_UP, SCN_X(10), SW_Y + 60, 0);
    run(0.1);
    CHECK(ok && pk_s.cur == was && !pv_scene_pending() && pv_val[P_GHOST] == 77 && pl_keys == 0u,
          "held and moved along the names: none taken on the way, and let go beside the row nothing happens");
    stage(VIBE_STAGE_DOWN, SCN_X(6), y, 0);
    stage(VIBE_STAGE_MOVE, SCN_X(10), y, 0);
    stage(VIBE_STAGE_UP, SCN_X(10), y, 0);
    run(0.05);
    ok = pk_s.cur == 10 && pv_scene_pending() && said("11 DUB", "NEXT BAR");
    run(3.0);
    CHECK(ok && pv_val[P_TEMPO] == 125, "let go on DUB: DUB, on the bar (\"%s\", %d BPM)", pk_ui.msg[0], pv_val[P_TEMPO]);
    click(SCN_X(6), y, 0);
    run(3.0);
    pk_set(P_KIT, 5);
    pk_set(P_TEMPO, 101);
    pk_save();
    vibe_wasm_stage_draw();
    CHECK(scn_yours(6) && !strcmp(scn_name(6), "BUMP") && !scn_yours(5) && !strcmp(scn_name(5), "BUMP"),
          "RUSH saved with BUMP at 101: it goes by \"%s\", yours; the factory's BUMP is still the factory's", scn_name(6));
    vibe_wasm_event(VIBE_EV_ENCODER, VE_B, 0, 1.0f, 0);
    run(0.05);
    CHECK(said("8 WARP", "NEXT BAR"), "encoder B says the name too (\"%s %s\")", pk_ui.msg[0], pk_ui.msg[1]);
}
/* KIT stood on LIVE with no take in it: silence, a flat line, and not a word (2.7.3) */
static int amber(const uint16_t *d, int w, int y0, int y1)
{
    const uint16_t c = (uint16_t)((AMBER >> 19 & 31) << 11 | (AMBER >> 10 & 63) << 5 | (AMBER >> 3 & 31));
    int i, n = 0;
    for (i = y0 * w; i < y1 * w; i++)
        n += d[i] == c;
    return n;
}
static void case_empty(void)
{
    int k, i, on_stage, on_display;
    vibe_wasm_init(RATE);
    vibe_wasm_event(VIBE_EV_STAGE, VIBE_STAGE_SHOWN, 1, 0, 0);
    run(0.3);
    for (k = 0; k < 20 && pv_val[P_KIT] != live_kit[bank_cur & 1u]; k++) {
        vibe_wasm_event(VIBE_EV_ENCODER, VE_A, 0, 1.0f, 0);
        run(0.02);
    }
    run(3.0);
    i = live_empty();                    /* (the big PLAY stands there until the first PLAY) */
    press(VB_PLAY, 0);
    run(3.0);
    on_stage = amber(vibe_wasm_stage_draw(), 960, SW_Y, SW_Y + SW_H);
    on_display = amber(vibe_wasm_draw(), 480, WAVE_Y, WAVE_Y + WAVE_H);
    CHECK(!i && live_empty() && on_stage > 300 && on_display > 300,
          "KIT on LIVE and no take: the wave says what fills it, on the stage and the display (%d and %d amber dots)", on_stage, on_display);
    IN_ON = 1;
    press(VB_F3, 0);
    run(12.0);
    IN_ON = 0;
    vibe_wasm_draw();                    /* (a picture makes the kit of it) */
    run(3.0);
    on_stage = amber(vibe_wasm_stage_draw(), 960, SW_Y, SW_Y + SW_H);
    on_display = amber(vibe_wasm_draw(), 480, WAVE_Y, WAVE_Y + WAVE_H);
    CHECK(live_have && pv_val[P_KIT] == live_kit[bank_cur & 1u] && !on_stage && !on_display,
          "two bars recorded: there is a take, and the words are gone (%d and %d)", on_stage, on_display);
}
static void case_arrows(void)
{
    int k = 4, i, kw = S_W / PV_NKEYS, y = SX_Y + SX_H - 8, x0 = S_X0 + k * kw, ok = 1, held = 0, fx0, d0;
    vibe_wasm_init(RATE);
    vibe_wasm_event(VIBE_EV_STAGE, VIBE_STAGE_SHOWN, 1, 0, 0);
    run(0.3);
    press(VB_PLAY, 0);
    run(0.3);
    fx0 = pk_key_fx(k);
    d0 = pv_val[P_KEYP(k, 0)];
    for (i = 1; i <= FX_COUNT; i++) {    /* the right one: through all of them and round */
        vibe_wasm_event(VIBE_EV_STAGE, VIBE_STAGE_DOWN, 1, (float)(y * 4096 + x0 + kw - 12), 0);
        run(0.02);
        held |= pk_k.pads != 0 || pl_keys != 0u;
        vibe_wasm_event(VIBE_EV_STAGE, VIBE_STAGE_UP, 0, (float)(y * 4096 + x0 + kw - 12), 0);
        run(0.02);
        vibe_wasm_stage_draw();
        if (pk_key_fx(k) != (fx0 + i) % FX_COUNT || strcmp(pk_ui.msg[1], pv_fx[(fx0 + i) % FX_COUNT].name))
            ok = 0;
    }
    CHECK(ok && !held, "the right arrow of %s's key: all %d effects and round to it, each by name, the key never played", pv_fx[fx0].name, FX_COUNT);
    CHECK(pv_val[P_KEYP(k, 0)] == d0, "and it is back with its setting (%d)", d0);
    click(x0 + 8, y, 0);
    CHECK(pk_key_fx(k) == (fx0 + FX_COUNT - 1) % FX_COUNT, "the left arrow: the one before (%s)", pv_fx[pk_key_fx(k)].name);
    wheel(0.8f);                         /* (a notch on a screen at 125 %) */
    ok = pk_key_fx(k) == fx0;
    wheel(-1.0f);
    ok = ok && pk_key_fx(k) == (fx0 + FX_COUNT - 1) % FX_COUNT;
    for (i = 0; i < 10; i++)             /* (a trackpad: twelve hundredths at a time, one step in ten of them) */
        wheel(0.12f);
    CHECK(ok && pk_key_fx(k) == fx0, "the wheel after it, a notch or a trackpad's swipe: on and back (%s)", pv_fx[pk_key_fx(k)].name);
    run(8.2);
    wheel(1.0f);
    ok = pk_key_fx(k) == fx0;
    click(x0 + 8, y, 0);
    click(x0 + kw + kw / 2, SX_Y + 30, 0);
    wheel(1.0f);
    CHECK(ok && pk_key_fx(k) == (fx0 + FX_COUNT - 1) % FX_COUNT && pk_key_fx(k + 1) == FX_SWEEP,
          "eight seconds later, and after a key was played, it moves nothing (%s, %s)", pv_fx[pk_key_fx(k)].name, pv_fx[pk_key_fx(k + 1)].name);
    click(x0 + kw - 12, y, 0);
    stage(VIBE_STAGE_DOWN, x0 + kw / 2, y, 0);
    run(0.05);
    ok = pk_k.pad == k;
    vibe_wasm_event(VIBE_EV_STAGE, VIBE_STAGE_WHEEL, 0, 4.0f, 0);
    run(0.05);
    CHECK(ok && pk_key_fx(k) == fx0 && pv_lock_get(pv_val, k) == PV_LOCK_ON, "between the arrows the key plays, and the wheel then locks it (%d)",
          pv_lock_get(pv_val, k));
    stage(VIBE_STAGE_UP, x0 + kw / 2, y, 0);
    run(0.05);
    CHECK(pl_keys == 0u, "let go, it is let go");
}
static int same(const int16_t *v)        /* the settings in force are v's */
{
    int i;
    for (i = 0; i < P_COUNT; i++)
        if (pv_val[i] != v[i])
            return 0;
    return 1;
}
static void case_ab(void)
{
    int16_t va[P_COUNT], vb[P_COUNT];
    int i, pa, pb, ok;
    pv_dice_t d;
    vibe_wasm_init(RATE);
    vibe_wasm_event(VIBE_EV_STAGE, VIBE_STAGE_SHOWN, 1, 0, 0);
    run(0.3);
    press(VB_PLAY, 0);
    run(0.5);
    press(VB_F2, 0);
    CHECK(pk_ab.on && pk_ab.cur == 1 && said("A KEPT", "F2: BACK TO A"), "F2 tapped: A kept, B plays (\"%s %s\")", pk_ui.msg[0], pk_ui.msg[1]);
    for (i = 0; i < P_COUNT; i++)
        va[i] = pv_val[i];
    pa = pk_ui.pat;
    pk_set(P_GHOST, 90);
    pk_set(P_KIT, 3);
    pk_pick(2, 5);
    press(VB_F5, 0);                     /* new dice are B's */
    pb = pk_ui.pat;
    for (i = 0; i < P_COUNT; i++)
        vb[i] = pv_val[i];
    click(SBT_AX(SB_AB) + 40, SBT_AY(SB_AB) + 20, 0);
    ok = pv_scene_pending() && !same(va);
    run(3.2);
    CHECK(ok && same(va) && pk_ui.pat == pa && pk_ab.cur == 0, "the stage's A/B: A back on the bar, every setting, the keys and its dice (%d)", pk_ui.pat);
    vibe_wasm_event(VIBE_EV_EDITOR, ED_AB, 1, 0, 0);
    run(3.2);
    CHECK(same(vb) && pk_ui.pat == pb && pk_ab.cur == 1, "the Editor's: B as it was left, with its dice (%d)", pk_ui.pat);
    press(VB_F5, 1);
    CHECK(pk_ui.pat == pa, "UNDO goes back to the dice before DICE (%d), not to A/B's comings and goings", pk_ui.pat);
    press(VB_F5, 1);
    CHECK(said("UNDO", "NO DICE BEFORE THESE"), "and there are none before them (\"%s %s\")", pk_ui.msg[0], pk_ui.msg[1]);
    vibe_wasm_event(VIBE_EV_BUTTON, VB_F2, 1, 0, 0);
    run(0.8);
    vibe_wasm_event(VIBE_EV_BUTTON, VB_F2, 0, 0, 0);
    run(0.05);
    CHECK(pk_s.scn[0][P_KIT] == 3 && !pk_dirty && pk_ab.cur == 1, "F2 held: the scene saved (\"%s %s\"), and no tap with it", pk_ui.msg[0], pk_ui.msg[1]);
    /* VARY */
    for (i = 0; i < 3; i++) {
        static const uint8_t PGS[3] = {PG_PLAY, PG_GHOST, PG_DICE};
        int n = 0, m = 0, j;
        put(Q_PAGE, 0, 1, PGS[i]);
        run(0.05);
        pv_dice_get(&d);
        for (j = 0; j < 8; j++)
            n += d.dv[j];
        vibe_wasm_event(VIBE_EV_BUTTON, VB_K3, 1, 0, 0);
        run(0.8);
        vibe_wasm_event(VIBE_EV_BUTTON, VB_K3, 0, 0, 0);
        run(3.2);
        pv_dice_get(&d);
        for (j = 0; j < 8; j++)
            m += d.dv[j];
        CHECK(m >= n + 1 && pk_ui.page == PGS[i] && pk_ui.pat == pa, "K3 held on the %s page: VARY, two bars rolled again on the bar (%d -> %d), the page as it was, the same pattern",
              pv_page_name[PGS[i]], n, m);
    }
    click(SBT_AX(SB_VARY) + 40, SBT_AY(SB_VARY) + 20, 0);
    CHECK(pv_vary_pending() && said("VARY", "NEXT BAR"), "the stage's VARY: one click (\"%s %s\")", pk_ui.msg[0], pk_ui.msg[1]);
    run(3.2);
    /* RESET wants a hold */
    pk_set(P_GHOST, 12);
    click(SBT_AX(SB_RESET) + 40, SBT_AY(SB_RESET) + 20, 0);
    CHECK(pv_val[P_GHOST] == 12 && said("RESET", "HOLD IT"), "the stage's RESET clicked: nothing lost (\"%s %s\")", pk_ui.msg[0], pk_ui.msg[1]);
    stage(VIBE_STAGE_DOWN, SBT_AX(SB_RESET) + 40, SBT_AY(SB_RESET) + 20, 0);
    run(0.8);
    stage(VIBE_STAGE_UP, SBT_AX(SB_RESET) + 40, SBT_AY(SB_RESET) + 20, 0);
    run(0.1);
    CHECK(pv_val[P_GHOST] == 90 && !pk_ab.on && !strcmp(pk_ui.msg[0], "RESET: SCENE 1"), "held: the scene as saved (GHOST %d, \"%s\"), A and B forgotten",
          pv_val[P_GHOST], pk_ui.msg[0]);
}
static void case_mouse(int k)            /* k: a key held from the keyboard, the effects on it in turn */
{
    int pg, x, y, n = 0;
    vibe_wasm_init(RATE);
    vibe_wasm_event(VIBE_EV_STAGE, VIBE_STAGE_SHOWN, 1, 0, 0);
    run(0.3);
    press(VB_PLAY, 0);
    run(0.3);
    for (pg = 0; pg < 7; pg++) {
        put(Q_PAGE, 0, 1, TAB_PG[pg]);
        if (k)
            vibe_wasm_event(VIBE_EV_KEY, 1, 1, 0.8f, 0);
        for (y = 2; y < STG_H; y += 13)
            for (x = 3 + y % 5; x < STG_W; x += 37) {
                stage(VIBE_STAGE_DOWN, x, y, 0);
                if (n % 7 == 0)
                    block();
                if (k && n % 11 == 0)
                    put(Q_PICK, 0, 1, 1);
                vibe_wasm_stage_draw();
                if (n % 5 == 0)
                    wheel(n % 2 ? 1.0f : -1.0f);
                stage(VIBE_STAGE_UP, x, y, 0);
                if (n % 7 == 3)
                    block();
                n++;
            }
        if (k)
            vibe_wasm_event(VIBE_EV_KEY, 1, 0, 0, 0);
        run(0.05);
    }
    run(0.3);
    CHECK(pl_keys == 0u && pk_k.pads == 0, "%d places of the stage pressed, on seven pages%s: each picture drawn, all let go", n, k ? ", a key held" : "");
}

/* ---- push: encoders 1-4 as buttons ---- */
static void push(int k)                  /* as the hosts send it: down and up at once; not taken by the firmware
                                          * (vibe_extras_own), 1-4 are pads 1-4 and A and B nothing */
{
    int down;
    for (down = 1; down >= 0; down--) {
        if (vibe_wasm_extras())
            vibe_wasm_event(VIBE_EV_BUTTON, VB_X1 + k, down, 0, 0);
        else if (k < 4)
            vibe_wasm_event(VIBE_EV_PAD, k, down, down ? 0.9f : 0.0f, 0);
    }
    run(0.03);
}
static void turn(int enc, int n)         /* n steps, one at a time */
{
    int i;
    for (i = 0; i < (n < 0 ? -n : n); i++) {
        vibe_wasm_event(VIBE_EV_ENCODER, enc, 0, n < 0 ? -1.0f : 1.0f, 0);
        run(0.08);
    }
}
static float loudest;
static void hush(double secs)            /* run, and how loud it got */
{
    long n = (long)(secs * (double)RATE / (double)BLOCK + 0.5), i;
    while (n-- > 0) {
        const float *o = vibe_wasm_io();
        block();
        for (i = 0; i < BLOCK; i++)
            if (fabsf(o[256 + i]) > loudest)
                loudest = fabsf(o[256 + i]);
    }
}
static void case_push(void)
{
    int k = 4, id, a, b, c, d, fx, kit, scn, i;
    vibe_wasm_init(RATE);
    run(0.6);
    loudest = 0.0f;
    for (i = 0; i < 6; i++) {            /* stopped: six pushes, not a sound */
        push(i);
        hush(0.5);
    }
    CHECK(loudest < 1e-4f && pv_ui.slice < 0, "every encoder pushed while stopped: no slice is hit (peak %.4f)", (double)loudest);
    id = pk_slot_id(-1, 0);              /* PLAY, encoder 1 */
    a = pv_val[id];
    turn(VE_1, 7);
    b = pv_val[id];
    push(0);
    c = pv_val[id];
    run(0.5);
    push(0);
    CHECK(b == a + 7 && c == a && pv_val[id] == b, "%s %d, turned to %d: pushed %d, pushed again %d", pv_info(id)->name, a, b, c,
          pv_val[id]);
    run(0.5);
    push(0);
    run(0.1);
    push(0);
    c = pv_val[id];
    run(0.5);
    push(0);
    CHECK(c == a && pv_val[id] == b, "a double click is one push (%d), the next brings yours (%d)", c, pv_val[id]);
    run(0.5);
    push(0);
    vibe_wasm_event(VIBE_EV_ENCODER, VE_1, 0, 1.0f, 0);
    run(0.3);
    c = pv_val[id];
    turn(VE_1, 3);
    CHECK(c == a && pv_val[id] == a + 3, "a step that slips in with the push moves nothing (%d), later ones do (%d)", c, pv_val[id]);
    /* a black key held on the pads' second half (F4), or by SHIFT + a pad: its effect's settings and its lock */
    vibe_wasm_event(VIBE_EV_KEY, PAD_BK[k], 1, 0.8f, 0);
    run(0.1);
    fx = pk_key_fx(k);
    id = P_KEYP(k, 0);
    a = pv_val[id];
    turn(VE_1, 9);
    b = pv_val[id];
    push(0);
    c = pv_val[id];
    run(0.5);
    push(0);
    CHECK(pk_k.pad == k && b != a && c == a && pv_val[id] == b, "%s held: %s %d, turned to %d: pushed %d, pushed again %d",
          pv_fx[fx].name, pv_info(id)->name, a, b, c, pv_val[id]);
    a = pv_lock_get(pv_val, k);
    push(3);
    b = pv_lock_get(pv_val, k);
    run(0.5);
    push(3);
    CHECK(a == 0 && b == PV_LOCK_ON && pv_lock_get(pv_val, k) == 0, "encoder 4 with the key held: locked on, and off again");
    turn(VE_DATA, 1);                    /* another effect on the key than the scene's */
    d = pv_fxp[pk_key_fx(k)][0].def;
    turn(VE_1, pv_info(id)->hi > d + 2 ? 3 : -3);
    b = pv_val[id];
    push(0);
    CHECK(pk_key_fx(k) != fx && b != d && pv_val[id] == d, "%s put on it: %s turned to %d, pushed: where it starts, %d",
          pv_fx[pk_key_fx(k)].name, pv_info(id)->name, b, pv_val[id]);
    vibe_wasm_event(VIBE_EV_KEY, PAD_BK[k], 0, 0, 0);
    run(0.5);
    kit = pv_val[P_KIT];
    scn = pk_s.cur;
    push(4);
    push(5);
    id = pk_slot_id(-1, 1);
    turn(VE_2, 5);
    a = pv_val[id];
    press(VB_HOME, 0);
    push(1);
    press(VB_HOME, 0);
    CHECK(pv_val[P_KIT] == kit && pk_s.cur == scn && pv_val[id] == a, "A and B pushed: the kit and the scene stay; under the controls' page: nothing");
    press(VB_HOME, 0);                   /* a tap on the controls' page closes it, and plays nothing that lies under it */
    run(0.1);
    loudest = 0.0f;
    b = pk_ui.page;
    for (i = 0; i < 4; i++) {            /* (down on a slice, dragged on over the slices, the effects and a value) */
        static const int16_t AT[4][2] = {{250, 140}, {340, 140}, {340, 220}, {340, 262}};
        vibe_wasm_event(VIBE_EV_TOUCH, i ? VIBE_TOUCH_MOVE : VIBE_TOUCH_DOWN, 1, (float)(AT[i][1] * 512 + AT[i][0]), 0);
        hush(0.15);
    }
    vibe_wasm_event(VIBE_EV_TOUCH, VIBE_TOUCH_UP, 0, (float)(262 * 512 + 340), 0);
    hush(0.2);
    c = loudest < 1e-4f && pk_ui.page == b && pv_val[id] == a;
    vibe_wasm_event(VIBE_EV_TOUCH, VIBE_TOUCH_DOWN, 1, (float)(140 * 512 + 60), 0);     /* (beside the first PLAY) */
    hush(0.3);
    vibe_wasm_event(VIBE_EV_TOUCH, VIBE_TOUCH_UP, 0, (float)(140 * 512 + 60), 0);
    CHECK(c && loudest > 0.01f && !pv_ui.run, "a tap on the controls' page closes it and plays nothing under it; the next tap plays (peak %.2f)", (double)loudest);
    vibe_wasm_draw();
}

/* ---- first: the first screen, on the display or on the stage ---- */
typedef struct {                         /* the lights as the SDK keeps them (vibe_sdk.c vibe_leds) */
    uint32_t pad_rgb[VIBE_PADS];
    float pad_lvl[VIBE_PADS];
    uint32_t btn_rgb[VB_COUNT];
    float btn_lvl[VB_COUNT];
} leds;
static int first_stage;
static float light(int b) { return ((const leds *)vibe_wasm_leds())->btn_lvl[b]; }
static void picture(void)
{
    vibe_wasm_draw();
    if (first_stage)
        vibe_wasm_stage_draw();
}
static void touched(int down, int s)     /* a click in the middle of the groove's height, slice s of 16 (from 0) */
{
    if (first_stage)
        vibe_wasm_event(VIBE_EV_STAGE, down ? VIBE_STAGE_DOWN : VIBE_STAGE_UP, down,
                        (float)((SW_Y + SW_H / 2) * 4096 + S_X0 + s * (S_W / 16) + 20), 0);
    else
        vibe_wasm_event(VIBE_EV_TOUCH, down ? VIBE_TOUCH_DOWN : VIBE_TOUCH_UP, down,
                        (float)((WAVE_Y + WAVE_H / 2) * 512 + s * 30 + 10), 0);
}
static void breathes(const char *when, double each)     /* four seconds of pictures, and the lights in them */
{
    float lo = 9.0f, hi = -1.0f, back = 0.0f;
    int i;
    for (i = 0; i < 120; i++) {
        float v;
        run(each);
        picture();
        v = light(VB_PLAY);
        lo = v < lo ? v : lo;
        hi = v > hi ? v : hi;
        back = light(VB_RETURN) > back ? light(VB_RETURN) : back;
    }
    CHECK(lo < 0.35f && hi > 0.9f && back < 0.1f && offer(), "%s: PLAY's light goes %.2f to %.2f and RETURN's stays low (%.2f)",
          when, (double)lo, (double)hi, (double)back);
}
static void case_first(void)
{
    const char *w = first_stage ? "stage" : "screen";
    int a, b;
    vibe_wasm_init(RATE);
    if (first_stage)
        vibe_wasm_event(VIBE_EV_STAGE, VIBE_STAGE_SHOWN, 1, 0, 0);
    breathes("no sound yet", 0.0);
    breathes("the sound running", 1.0 / 30.0);
    touched(1, 2);                       /* a slice beside the button */
    run(0.1);
    picture();
    a = pv_ui.key_slice == 2 && !pv_ui.run && !offer();
    touched(0, 2);
    run(2.0);
    picture();
    CHECK(a && !pv_ui.run && offer(), "%s: slice 3 plays, the big PLAY out of its way and back after it", w);
    touched(1, 8);                       /* the button */
    run(0.1);
    a = pv_ui.run && pv_ui.key_slice < 0 && !offer();
    touched(0, 8);
    run(0.1);
    touched(1, 8);                       /* a double click is one */
    run(0.1);
    a = a && pv_ui.run && pv_ui.key_slice < 0;
    touched(0, 8);
    press(VB_PLAY, 0);
    run(1.0);
    picture();
    b = light(VB_PLAY) > 0.4f && light(VB_RETURN) > 0.9f;
    CHECK(a && pv_ui.run && b, "%s: the big PLAY, clicked twice in a hurry, starts the groove, hits no slice, and is gone (the lights as ever)", w);
    press(VB_STOP, 0);
    run(1.0);
    picture();
    a = !pv_ui.run && !offer() && light(VB_PLAY) < 0.1f;
    touched(1, 8);
    run(0.1);
    b = pv_ui.key_slice == 8 && !pv_ui.run;
    touched(0, 8);
    CHECK(a && b, "%s: stopped it stays away: the same place is slice 9 now", w);
    played = 0;                          /* (as if opened again) PLAY itself, twice in a hurry; the PLAY tab, which is open */
    first_at = 0;
    press(VB_PLAY, 0);
    press(VB_PLAY, 0);
    run(1.0);
    picture();
    a = pv_ui.run && played;
    press(VB_PLAY, 0);
    run(0.3);
    a = a && !pv_ui.run;
    press(VB_PLAY, 0);
    press(VB_PLAY, 0);
    run(0.3);
    CHECK(a && !pv_ui.run, "%s: the first PLAY pressed twice in a hurry plays; after that PLAY stops and starts as ever", w);
    played = 0;
    first_at = 0;
    for (b = 0; b < 2; b++) {
        if (first_stage) {
            stage(VIBE_STAGE_DOWN, S_X0 + 20, SB_Y + 10, 0);
            stage(VIBE_STAGE_UP, S_X0 + 20, SB_Y + 10, 0);
        } else {
            vibe_wasm_event(VIBE_EV_TOUCH, VIBE_TOUCH_DOWN, 1, (float)((TAB_Y + 10) * 512 + 20), 0);
            vibe_wasm_event(VIBE_EV_TOUCH, VIBE_TOUCH_UP, 0, (float)((TAB_Y + 10) * 512 + 20), 0);
        }
        run(0.1);
    }
    run(1.0);
    picture();
    a = pv_ui.run && pk_ui.page == PG_PLAY;
    if (first_stage) {
        stage(VIBE_STAGE_DOWN, S_X0 + 20, SB_Y + 10, 0);
        stage(VIBE_STAGE_UP, S_X0 + 20, SB_Y + 10, 0);
    } else {
        vibe_wasm_event(VIBE_EV_TOUCH, VIBE_TOUCH_DOWN, 1, (float)((TAB_Y + 10) * 512 + 20), 0);
        vibe_wasm_event(VIBE_EV_TOUCH, VIBE_TOUCH_UP, 0, (float)((TAB_Y + 10) * 512 + 20), 0);
    }
    run(0.3);
    CHECK(a && pv_ui.run, "%s: the lit PLAY tab plays on the first screen, clicked twice too; after that it is only the page", w);
    press(VB_STOP, 0);
    played = 0;                          /* a DAW that starts */
    run(1.0);
    a = offer();
    TR.has = TR.playing = 1;
    TR.bpm = 120.0;
    vibe_wasm_event(VIBE_EV_TRANSPORT, VIBE_TRANSPORT_PLAY, 1, 1.0f, 0);
    run(0.5);
    picture();
    b = pv_ui.run && !offer() && played;
    TR.playing = 0;
    vibe_wasm_event(VIBE_EV_TRANSPORT, VIBE_TRANSPORT_PLAY, 0, 0.0f, 0);
    run(0.5);
    picture();
    CHECK(a && b && !pv_ui.run && !offer(), "%s: a DAW's start takes it away too", w);
}

/* ---- project: saved by one process, opened by the next ---- */
static void apart(void (*f)(void))
{
    int st = 0;
    pid_t p;
    fflush(stdout);
    p = fork();
    if (p == 0) {
        alarm(60);
        fails = 0;
        f();
        fflush(stdout);
        _exit(fails ? 1 : 0);
    }
    if (p < 0 || waitpid(p, &st, 0) != p || !WIFEXITED(st) || WEXITSTATUS(st))
        fails++;
}
static const pv_brk_t *live_sec(void)    /* LIVE's section in the bank that plays */
{
    return (const pv_brk_t *)(const void *)(bank_mem[bank_cur] + sizeof(pv_bank_hdr_t)) + live_brk[bank_cur];
}
static void take_in(void)                /* two bars of IN 1 into LIVE */
{
    int k;
    IN_ON = 1;
    press(VB_F3, 0);
    for (k = 0; k < 150 && cap_done == cap_seen; k++)
        run(0.1);
    vibe_wasm_draw();
    run(0.1);
    IN_ON = 0;
}
static void hold_btn(int b)
{
    vibe_wasm_event(VIBE_EV_BUTTON, b, 1, 0, 0);
    run(0.8);
    vibe_wasm_event(VIBE_EV_BUTTON, b, 0, 0, 0);
    run(0.1);
}
static void begin(void)
{
    vibe_wasm_init(RATE);
    vibe_wasm_event(VIBE_EV_STAGE, VIBE_STAGE_SHOWN, 1, 0, 0);
}
static void pj_save(void)
{
    begin();
    run(0.3);
    click(SCN_X(6), SC_Y + 10, 0);       /* RUSH, its ghost at 40, saved by hand */
    pk_set(P_GHOST, 40);
    hold_btn(VB_F2);
    vibe_wasm_draw();
    CHECK(ST->n == 1 && !strcmp(ST->f[0].name, "scenes.bin") && !pk_dirty, "a scene saved by hand: scenes.bin and nothing else (%d file)", ST->n);
    pk_set(P_TEMPO, 120);
    take_in();
    pk_ui.pat = 37;
    press(VB_F2, 0);                     /* A kept; the rest is B's */
    ST->pat_a = pk_ab.pat[0];
    memcpy(ST->a, pk_ab.v[0], sizeof ST->a);
    pk_set(P_GHOST, 77);
    pk_set(P_KIT, 3);
    pk_set(P_SECT, 2);
    pk_set(P_TEMPO, 101);
    pk_pick(2, 5);
    pk_set(P_KEYP(2, 1), 33);
    pk_lock(0, 1, 1);
    pk_lock(3, 1, 0);
    press(VB_ENTER, 1);                  /* SYNC off */
    hold_btn(VB_K5);                     /* PLAIN */
    press(VB_F4, 0);                     /* the pads on the effects */
    press(VB_F6, 0);                     /* THRU */
    CHECK(pk_ui.ck_off && pk_ui.plain && pads_fx && thru_on && live_have && pv_val[P_LOCKS] && pv_val[P_ODDS],
          "RUSH changed: B plays, a LIVE take, SYNC off, PLAIN, the pads on FX, THRU, locks %d %d %d", pv_val[P_LOCKS], pv_val[P_ODDS], pv_val[P_ODDS + 1]);
    vibe_wasm_event(VIBE_EV_SAVE, 0, 0, 0, 0);
    memcpy(ST->v, (const int16_t *)pv_val, sizeof ST->v);
    memcpy(ST->take, bank_mem[bank_cur] + live_sec()->ck_off, kits_live_take());
    CHECK(ST->n == 3, "the host saves: %d files, %d bytes (no loop on the tape, no file of it)", ST->n, ST->f[0].len + ST->f[1].len + ST->f[2].len);
    ST->f[2].len--;                      /* (a second save with no new take does not write the take again) */
    vibe_wasm_event(VIBE_EV_SAVE, 0, 0, 0, 0);
    CHECK(ST->f[2].len == (int)sizeof take_io - 1, "saved again: the take, which is there, is not written again");
    ST->f[2].len++;
}
static void pj_open(void)
{
    uint32_t i, off = 0, s0;
    float pk;
    int ok;
    begin();
    ok = same(ST->v);
    pk = out_peak(1.0);
    CHECK(pk < 0.001f, "opened: not a sound before it is played, a roll and SUB locked on (%.3f)", pk);
    CHECK(ok && same(ST->v) && pk_s.cur == 6 && pk_dirty, "opened: RUSH (%d) as it stood, every setting, the keys and the locks, its changes marked unsaved", pk_s.cur + 1);
    CHECK((int)vibe_param_get(daw_index("tempo")) == 101 && (int)vibe_param_get(daw_ki) == 3, "and the DAW is told (tempo %g, kit %g)",
          vibe_param_get(daw_index("tempo")), vibe_param_get(daw_ki));
    CHECK(pk_ui.ck_off && pk_ui.plain && pv_ui.plain && pads_fx && thru_on && pk_ui.pat == 37, "SYNC off, PLAIN, the pads on FX, THRU, the dice's number (%d)", pk_ui.pat);
    for (i = 0; i < kits_live_take(); i++)
        off += bank_mem[bank_cur][live_sec()->ck_off + i] != ST->take[i];
    CHECK(live_have && !off && live_sec()->ck_off == live_base[0], "the LIVE take, bit for bit (%u of %u bytes not the same)", off, kits_live_take());
    press(VB_F2, 0);
    CHECK(pk_ab.cur == 0 && same(ST->a) && pk_ui.pat == ST->pat_a && pv_val[P_KIT] == live_kit[0], "F2: A back, on LIVE, with its dice (%d)", pk_ui.pat);
    press(VB_F2, 0);
    CHECK(pk_ab.cur == 1 && same(ST->v), "and B again");
    s0 = pv_ui.steps;
    press(VB_PLAY, 0);
    run(4.0);
    CHECK(pv_ui.run && pv_ui.steps - s0 >= 12u && pv_ui.peak > 0u, "PLAY: it plays (%u steps)", pv_ui.steps - s0);
    hold_btn(VB_RETURN);
    run(0.1);
    CHECK(pv_val[P_GHOST] == 40 && !pk_dirty, "RESET: RUSH as it was saved by hand (GHOST %d)", pv_val[P_GHOST]);
}
static void pj_save_tape(void)
{
    begin();
    run(0.3);
    pk_set(P_GHOST, 0);
    press(VB_PLAY, 0);
    run(5.0);
    press(VB_REC, 0);
    run(1.5);
    press(VB_REC, 0);                    /* a layer on its way as the host saves */
    run(0.3);
    ST->phase = tape_phase(2);
    vibe_wasm_event(VIBE_EV_SAVE, 0, 0, 0, 0);
    CHECK(pv_ui.tape == PV_TAPE_ADD && pv_tape_keep(&ST->lh, ST->loop, PV_TAPE_MAX) > 4096 && st_find("tape.bin", 8) >= 0, "a loop on the tape, saved as a layer goes on it (%d bytes)", ST->lh.len);
}
static void pj_open_tape(void)
{
    static uint8_t d[PV_TAPE_MAX];
    pv_loop_t h;
    float pk, a;
    int k;
    begin();
    pk = out_peak(2.0);
    CHECK(pk < 0.0005f && pv_ui.tape == PV_TAPE_PLAY && pv_ui.tape_rest, "opened at %.0f Hz: the loop is there, at rest, and not a sound (%.4f)", RATE, pk);
    k = pv_tape_keep(&h, d, PV_TAPE_MAX);
    CHECK(k == ST->lh.len && !memcmp(&h, &ST->lh, sizeof h) && !memcmp(d, ST->loop, (size_t)k), "bit for bit (%d bytes)", k);
    press(VB_PLAY, 0);
    run(3.0);
    a = tape_phase(2);
    CHECK(pv_ui.run && !pv_ui.tape_rest && apart_by(a, ST->phase, 8.0f) < 0.03f, "PLAY: both, in step as they were (%.3f and %.3f beats)", a, ST->phase);
    if (RATE == 48000.0f) {
        pk_act(A_WIPE, 1, pl_now);
        run(0.1);
        vibe_wasm_event(VIBE_EV_SAVE, 0, 0, 0, 0);
    }
}
static void pj_open_wiped(void)
{
    begin();
    run(0.5);
    CHECK(pv_ui.tape == PV_TAPE_EMPTY && !pv_ui.tape_rest, "wiped, saved and opened again: no loop");
}
static void pj_save_coming(void)
{
    begin();
    run(0.3);
    press(VB_PLAY, 0);
    run(0.6);
    pk_set(P_GHOST, 91);
    click(SCN_X(10), SC_Y + 10, 0);
    CHECK(pv_scene_pending() && pv_val[P_GHOST] == 91, "saved while DUB waits for the bar");
    vibe_wasm_event(VIBE_EV_SAVE, 0, 0, 0, 0);
}
static void pj_open_coming(void)
{
    begin();
    run(0.1);
    CHECK(pk_s.cur == 10 && pv_val[P_TEMPO] == 125 && !pk_dirty && !pk_ui.run && !pk_ab.on, "opened: DUB, as it is, stopped (scene %d, %d BPM)", pk_s.cur + 1, pv_val[P_TEMPO]);
}
static uint32_t live_loud(void)          /* how many of LIVE's codes are not silence */
{
    uint32_t i, n = 0;
    for (i = 0; i < KITS_LIVE_LEN / 2u; i++)
        n += (bank_mem[bank_cur][live_sec()->adpcm_off + i] & 0x77) != 0;
    return n;
}
static void pj_save_bank(void)
{
    begin();
    run(0.3);
    take_in();
    pk_set(P_KIT, 1);
    pk_set(P_GHOST, 66);
    drop("more.pvb");
    run(0.3);
    CHECK(pv_nkits() == 13 && pv_val[P_KIT] == 1 && pv_val[P_GHOST] == 66 && pk_dirty && live_loud() > 10000u,
          "another bank, twelve kits: what was turned stays (KIT %d, GHOST %d), and so does LIVE's take (%u bytes of sound)",
          pv_val[P_KIT], pv_val[P_GHOST], live_loud());
    pk_set(P_KIT, 10);
    vibe_wasm_event(VIBE_EV_SAVE, 0, 0, 0, 0);
}
static void pj_open_bank(void)
{
    int k;
    begin();
    run(0.3);
    k = pv_val[P_KIT];
    drop("more.pvb");                    /* (its folder is read after the start) */
    run(0.3);
    vibe_wasm_draw();
    run(0.1);
    CHECK(k == 0 && pv_val[P_KIT] == 10 && pv_val[P_GHOST] == 66 && vibe_param_get(daw_ki) == 10.0f && live_loud() > 10000u,
          "opened: the scene's kit (%d) until the bank is read, then kit 11 of it (%d; the DAW is told %g)", k + 1, pv_val[P_KIT] + 1, vibe_param_get(daw_ki));
}
static void pj_open_bank_late(void)
{
    begin();
    run(0.3);
    vibe_wasm_event(VIBE_EV_ENCODER, VE_A, 0, 2.0f, 0);
    run(0.1);
    drop("more.pvb");
    run(0.3);
    CHECK(pv_val[P_KIT] == 2 && pv_val[P_GHOST] == 66, "a kit turned before the bank is read: it stays (%d)", pv_val[P_KIT] + 1);
}
static void pj_add_tape(void)            /* (the damaged files: a loop among them) */
{
    begin();
    press(VB_PLAY, 0);
    run(8.0);
    press(VB_REC, 0);
    run(0.5);
    vibe_wasm_event(VIBE_EV_SAVE, 0, 0, 0, 0);
    CHECK(ST->n == 4, "a loop added to it: %d files", ST->n);
}
static uint32_t wild_at;
static void pj_open_wild(void)
{
    uint32_t r = wild_at * 2654435761u + 1u, i, ok = 1;
    int16_t v[P_COUNT];
    for (i = 0; i < (uint32_t)ST->n; i++) {
        uint32_t k, from = !strcmp(ST->f[i].name, "tape.bin") ? wild_at < 9u ? 8u : 24u : strcmp(ST->f[i].name, "live.bin") ? 4u : 8u;
        if (wild_at < 4u) {              /* cut short, empty, too long */
            ST->f[i].len = wild_at == 0u ? 0 : wild_at == 1u ? 3 : wild_at == 2u ? ST->f[i].len - 2 : ST->f[i].len + 2;
            continue;
        }
        for (k = from; k < (uint32_t)ST->f[i].len; k++) {   /* any numbers after the mark that says whose they are */
            r = r * 1664525u + 1013904223u;
            if (wild_at < 12u || (r >> 24) < 16u)
                ST->f[i].d[k] = wild_at == 4u ? 0xFF : wild_at == 5u ? 0x7F : wild_at == 6u ? 0x80 : (uint8_t)(r >> 13);
        }
    }
    begin();
    memcpy(v, (const int16_t *)pv_val, sizeof v);
    pv_fix(v);
    ok = (uint32_t)(same(v) && pk_s.cur < PV_SCENES);
    run(0.1);
    press(VB_F2, 0);
    press(VB_F2, 0);
    press(VB_PLAY, 0);
    run(2.0);
    vibe_wasm_draw();
    vibe_wasm_stage_draw();
    if (!ok || !pv_ui.run || !(pv_ui.steps > 0u))
        CHECK(0, "damaged files %u: scene %d, run %d, %u steps", wild_at, pk_s.cur + 1, pv_ui.run, pv_ui.steps);
}
static void case_project(void)
{
    static store_t keep;
    uint32_t n;
    uint8_t *more = bank_more(&n);
    int was;
    add("more.pvb", more, n);
    ST = mmap(0, sizeof *ST, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (ST == MAP_FAILED) {
        ST = 0;
        CHECK(0, "no memory to share");
        return;
    }
    apart(pj_save_tape);
    for (RATE = 44100.0f; RATE < 96001.0f; RATE += RATE == 48000.0f ? 48000.0f : 51900.0f) {
        if (RATE > 95000.0f)
            RATE = 96000.0f;
        apart(pj_open_tape);
    }
    RATE = 48000.0f;
    apart(pj_open_tape);
    apart(pj_open_wiped);
    memset(ST, 0, sizeof *ST);
    apart(pj_save);
    apart(pj_open);
    apart(pj_add_tape);
    keep = *ST;
    was = fails;
    for (wild_at = 0; wild_at < 24u; wild_at++) {
        *ST = keep;
        apart(pj_open_wild);
    }
    CHECK(fails == was, "twenty-four times damaged files (cut, too long, any numbers): it starts, plays, and every setting is in its range");
    memset(ST, 0, sizeof *ST);
    apart(pj_save_coming);
    apart(pj_open_coming);
    memset(ST, 0, sizeof *ST);
    apart(pj_save_bank);
    keep = *ST;
    apart(pj_open_bank);
    *ST = keep;
    apart(pj_open_bank_late);
}

int main(int argc, char **argv)
{
    const char *c = argc > 1 ? argv[1] : "";
    if (!strcmp(c, "rate") && argc > 3) {
        RATE = (float)atof(argv[2]);
        BLOCK = atoi(argv[3]);
        case_rate();
    } else if (!strcmp(c, "clock") && argc > 2) {
        if (argc > 4) {
            RATE = (float)atof(argv[3]);
            BLOCK = atoi(argv[4]);
        }
        case_clock(atof(argv[2]));
    } else if (!strcmp(c, "files")) {
        case_files();
    } else if (!strcmp(c, "quiet")) {
        case_quiet();
    } else if (!strcmp(c, "undo")) {
        case_undo();
    } else if (!strcmp(c, "clkin") && argc > 2) {
        case_clkin(atof(argv[2]));
    } else if (!strcmp(c, "clktap")) {
        case_clktap();
    } else if (!strcmp(c, "gate")) {
        case_gate();
    } else if (!strcmp(c, "link")) {
        case_link();
    } else if (!strcmp(c, "stop")) {
        case_stop();
    } else if (!strcmp(c, "hung")) {
        case_hung();
    } else if (!strcmp(c, "taps")) {
        case_taps();
    } else if (!strcmp(c, "tape") && argc > 2) {
        case_tape(atoi(argv[2]));
    } else if (!strcmp(c, "input") && argc > 3) {
        RATE = (float)atof(argv[2]);
        BLOCK = atoi(argv[3]);
        case_input();
    } else if (!strcmp(c, "daw")) {
        case_daw();
    } else if (!strcmp(c, "bankkits")) {
        case_bankkits();
    } else if (!strcmp(c, "xypad")) {
        case_xypad();
    } else if (!strcmp(c, "push")) {
        case_push();
    } else if (!strcmp(c, "scenes")) {
        case_scenes();
    } else if (!strcmp(c, "arrows")) {
        case_arrows();
    } else if (!strcmp(c, "empty")) {
        case_empty();
    } else if (!strcmp(c, "ab")) {
        case_ab();
    } else if (!strcmp(c, "project")) {
        case_project();
    } else if (!strcmp(c, "mouse") && argc > 2) {
        case_mouse(!strcmp(argv[2], "held"));
    } else if (!strcmp(c, "first") && argc > 2) {
        first_stage = !strcmp(argv[2], "stage");
        case_first();
    } else {
        fprintf(stderr, "usage: host_test rate <Hz> <block> | clock <BPM> [<Hz> <block>] | files | quiet | undo | clkin <BPM> | clktap | gate | taps | link | stop | hung | tape <bars> | input <Hz> <block> | daw | bankkits | xypad | push | scenes | arrows | empty | ab | project | mouse <free or held> | first <screen or stage>\n");
        return 2;
    }
    return fails != 0;
}
