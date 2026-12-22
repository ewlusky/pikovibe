/* PIKOVIBE 2 for the VIBE FM - the FM-1 edition's app and engine (fm1/app: app.c, pv_engine.c, one source for both)
 * on the VIBE: its keys, pads, encoders and buttons become the FM-1's panel, its 480 x 320 display gets pages of its
 * own, and what the FM-1 cannot do is added around it: any kit bank or loop dropped on it, the audio input played
 * into a kit of its own (LIVE), the pads, a touch screen, the stage, the DAW, the rear (the kicks on GATE OUT and
 * CV OUT, a clock on CLK IN), and the FM-1's own screen on an FM-1 under VIBE FM Link.
 *
 * Two flows (VIBE_PARALLEL_AUDIO). Everything the FM-1 does in its interrupts and its main loop happens here in the
 * audio flow, at the start of each block, in the order the controls moved: app.c's panel (pk_input), its hands
 * (app_tick) and the engine (pv_*). So the engine has one caller and app.c runs as it does on the FM-1. The control
 * flow (vibe_on_event, vibe_on_draw) only hands the controls over through one ring, draws what the audio flow left,
 * and does what the audio flow must not: store, read files, make a take into a kit, set lights.
 * SPDX-License-Identifier: MIT - Copyright (c) 2026 Evan (ewlusky). */
#include <stdint.h>
#include <stddef.h>
#include "vibe.h"
#include "vibe_gfx.h"
#include "kits.h"

VIBE_PARALLEL_AUDIO

void *memset(void *, int, size_t);
void *memcpy(void *, const void *, size_t);
int strcmp(const char *, const char *);

/* ============================================================ the FM-1 as app.c sees it (fm1-base's plat.h) === */
enum { B_FX, B_SEL, B_ENV, B_LFO, B_EDIT, B_GLO, B_HOME, B_SAVE, B_ARP, B_SEQ, B_PLAY, B_REC, B_OCTDN, B_OCTUP, NB };
enum { EN_SELECT, EN_ALGO, EN_PRESET, EN_K1, EN_K2, EN_K3, EN_K4, NE };
#define PLAT_WHITE_KEYS {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26}
#define PLAT_BLACK_KEYS {1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25}
#define LED_PLAY_GREEN (1u << NB)
#define PLAT_TICKS_PER_US 24u
#define PLAT_STORE_MAX 3840u
enum { OBJ_SCENES, OBJ_PANEL, OBJ_NOBJ };
#define APP_NAME "PIKOVIBE"
#define APP_BLOCK 128u
#define APP_CANVAS_PX (240u * 64u)
#define RGB(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))
enum { C_BLACK = 0, C_WHITE = 0xFFFF, C_HI = 0x07FF, C_LINE = 0x2104, C_DIM = 0x4208, C_GRAY = 0x8410, C_AMB = 0xFD20 };
typedef struct { int h; } pk_font_t;
static const pk_font_t FONT_B = {16}, FONT_XS = {9}, FONT_T = {7};
#define ANN_NOW 0
static inline int clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

/* the audio flow's own: the panel as the controls left it */
static uint32_t pl_now;                  /* ms, by the audio clock */
static uint32_t pl_btn, pl_keys;         /* FM-1 buttons and keys held */
static uint8_t pl_vel[32];
static int32_t pl_enc[NE];
static uint32_t pl_midi[64], pl_mr, pl_mw;
static int pl_touch = 1, pl_curve;
static volatile uint32_t pl_lit_b, pl_dim_b, pl_mid_b;   /* app.c's lights, for the control flow */
static uint8_t pl_store[PLAT_STORE_MAX];
static volatile uint32_t pl_store_n, pl_store_req;      /* a save asked for: the control flow writes it */
static uint8_t pl_store_in[PLAT_STORE_MAX];
static int pl_store_in_n = -1;           /* the scenes as read at the start */

static uint32_t plat_ms(void) { return pl_now; }
static uint32_t plat_ticks24(void) { return pl_now * 24000u; }
static int plat_store_load(int obj, void *p, uint32_t n)
{
    if (obj != OBJ_SCENES || pl_store_in_n < 0)
        return -1;
    if ((uint32_t)pl_store_in_n < n)
        n = (uint32_t)pl_store_in_n;
    memcpy(p, pl_store_in, n);
    return (int)n;
}
static int plat_store_save(int obj, const void *p, uint32_t n)
{
    if (obj != OBJ_SCENES || n > PLAT_STORE_MAX)
        return -1;
    memcpy(pl_store, p, n);
    pl_store_n = n;
    VIBE_RELEASE();
    pl_store_req = pl_store_req + 1u;
    return 0;
}
static uint32_t plat_lock(void) { return 0; }
static void plat_unlock(uint32_t f) { (void)f; }
static int plat_cpu2_on(void) { return 0; }
static int plat_cpu2_run(void (*f)(uint32_t), uint32_t n) { (void)f; (void)n; return 0; }
static int plat_cpu2_wait(void) { return 0; }
static int plat_cpu2_set(int on) { (void)on; return -1; }
static uint32_t plat_keys(void) { return pl_keys; }
static uint32_t plat_buttons(void) { return pl_btn; }
static int32_t plat_enc(int role)
{
    int32_t e = pl_enc[role];
    pl_enc[role] = 0;
    return e;
}
static void plat_lights(uint32_t b, uint32_t kb, uint32_t bd, uint32_t kd, int x)
{
    (void)kb; (void)kd; (void)x;
    pl_lit_b = b;
    pl_dim_b = bd;
}
static void plat_lights_mid(uint32_t b, uint32_t k) { (void)k; pl_mid_b = b; }
static int plat_midi_in(uint32_t *pkt, int *port)
{
    if (pl_mr == pl_mw)
        return 0;
    *pkt = pl_midi[pl_mr & 63u];
    pl_mr++;
    *port = 0;
    return 1;
}
static uint32_t plat_cpu_pct(void) { return 0; }
static void touch_on(int on) { pl_touch = on; }
static void touch_sens(int s) { (void)s; }
static void touch_curve(int c) { pl_curve = c; }
static void touch_poll(void) {}
static uint32_t touch_keys(void) { return pl_keys; }
static uint32_t touch_vel(uint32_t k) { return pl_vel[k & 31u]; }
static uint32_t touch_pressure(uint32_t k) { (void)k; return 255u; }   /* (no pressure: PV_NOPRESS, the effect as set) */
static int touch_is_on(void) { return pl_touch; }
static int ann_on(void) { return 0; }
static void ann_say(const char *s, int a, int b) { (void)s; (void)a; (void)b; }
static int ann_where(void) { return 0; }
static void ann_tick(uint32_t now) { (void)now; }
static void ann_later(const char *s, int a, uint32_t d, uint32_t now) { (void)s; (void)a; (void)d; (void)now; }
/* app.c draws the FM-1's 240 x 240 screen through these, band by band: a band into the canvas, the canvas onto the
 * screen. On the VIBE its pages are drawn below instead, and the FM-1's screen goes to an FM-1 under VIBE FM Link
 * (link_draw, from the drawing flow only). fm1-base's fonts stay with the FM-1 edition: here a 5 x 7 pixel font
 * stands in for FONT_T and FONT_XS, and the same twice as tall and bold for FONT_B */
#include "link_font.h"
static uint16_t lk_px[240 * 240];        /* the FM-1's screen (static: the host reads it after the draw) */
static uint16_t cv_px[APP_CANVAS_PX];
static int32_t cv_w, cv_h;
static uint8_t lk_dirty;
static void cv_begin(uint32_t w, uint32_t h, uint16_t c)
{
    uint32_t i;
    cv_w = w > 240u ? 240 : (int32_t)w;
    cv_h = (uint32_t)cv_w * h > APP_CANVAS_PX ? (int32_t)(APP_CANVAS_PX / (uint32_t)cv_w) : (int32_t)h;
    for (i = 0; i < (uint32_t)(cv_w * cv_h); i++)
        cv_px[i] = c;
}
static void cv_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    int32_t i, j;
    if (x < 0) {
        w += x;
        x = 0;
    }
    if (y < 0) {
        h += y;
        y = 0;
    }
    if (x + w > cv_w)
        w = cv_w - x;
    if (y + h > cv_h)
        h = cv_h - y;
    for (j = 0; j < h; j++)
        for (i = 0; i < w; i++)
            cv_px[(y + j) * cv_w + x + i] = c;
}
static int32_t lk_adv(const pk_font_t *f) { return f->h >= 16 ? 7 : 6; }   /* a glyph and a pixel between */
static int32_t lk_glyphs(const char *s)  /* (a middle dot, C2 B7, is one; other bytes past ASCII are left out) */
{
    int32_t n = 0;
    for (; *s; s++)
        if ((uint8_t)*s < 0x80u || (uint8_t)*s == 0xC2u)
            n++;
    return n;
}
static int32_t text_w(const pk_font_t *f, const char *s)
{
    int32_t n = lk_glyphs(s);
    return n ? n * lk_adv(f) - 1 : 0;
}
static int32_t cv_text(int32_t x, int32_t y, const pk_font_t *f, const char *s, uint16_t c)
{
    int big = f->h >= 16, a = (int)lk_adv(f), r, b;
    int32_t x0 = x;
    if (f->h > 7)                        /* (the glyph's top: a pixel down in FONT_XS's and FONT_B's lines) */
        y++;
    for (; *s; s++) {
        uint8_t ch = (uint8_t)*s;
        const uint8_t *g;
        if (ch >= 0x80u) {
            if (ch == 0xC2u && (uint8_t)s[1] == 0xB7u) {   /* the middle dot */
                cv_rect(x + 2, y + (big ? 6 : 3), big ? 2 : 1, big ? 2 : 1, c);
                x += a;
                s++;
            }
            continue;
        }
        g = LK_FONT[ch >= 32u && ch < 127u ? ch - 32u : '?' - 32];
        for (r = 0; r < 7; r++)
            for (b = 0; b < 5; b++)
                if (g[r] >> (4 - b) & 1u)
                    cv_rect(x + b, y + (big ? 2 * r : r), big ? 2 : 1, big ? 2 : 1, c);
        x += a;
    }
    return x > x0 ? x - 1 : x;
}
static void cv_blit(uint32_t x, uint32_t y)
{
    int32_t j, i;
    for (j = 0; j < cv_h && (int32_t)y + j < 240; j++)
        for (i = 0; i < cv_w && (int32_t)x + i < 240; i++)
            lk_px[((int32_t)y + j) * 240 + (int32_t)x + i] = cv_px[j * cv_w + i];
    lk_dirty = 1;
}
static void lcd_fill(int x, int y, int w, int h, uint16_t c)
{
    int i, j;
    for (j = y < 0 ? 0 : y; j < y + h && j < 240; j++)
        for (i = x < 0 ? 0 : x; i < x + w && i < 240; i++)
            lk_px[j * 240 + i] = c;
    lk_dirty = 1;
}
/* The FM-1's nine recorded kits, built in: pv_bank_data.c, made from fm1/bank/bank.bin by fm1/tools/bank_c.py before
 * the build (vibe-build does). Built without it, bank_none.c stands in and the kits are made in code (kits.c). */

#define PK_HOST_CLOCK                    /* the host gives its tempo and transport (VIBE_EV_TRANSPORT), not the clock's ticks */
static void vb_scene_say(int n);         /* (a scene picked: its name, below) */
#include "../fm1/app/app.c"

/* ======================================================================================== the VIBE's side === */
static float g_sr = 48000.0f, eng_sr = 48000.0f;
static int up_div = 1;                   /* the host runs above 50 kHz: the engine at a half, a quarter or an eighth of it
                                          * (never above 50 kHz: its delay lines are that long), each sample that many times */

/* the banks: one plays, the other is made (a file dropped, a bank loaded); LIVE is in both, at their end */
#define BANK_CAP (5u << 20)
static uint8_t bank_mem[2][BANK_CAP];
static volatile uint32_t bank_cur;       /* which plays (audio flow writes, after a swap) */
static volatile uint32_t bank_req, bank_ack;
static uint32_t bank_next;
static int live_kit[2], live_brk[2];     /* LIVE's kit and section in each bank */
static char bank_name[2][24];

/* ---- control -> audio: one ring ---- */
enum { Q_BTN, Q_KEY, Q_ENC, Q_MIDI, Q_PAGE, Q_SECT, Q_DICE, Q_STOP, Q_TEMPO, Q_RUN, Q_SYNC, Q_PARAM, Q_RESET, Q_UNDO, Q_CLK, Q_PUSH,
       Q_SCENE, Q_PICK, Q_VARY, Q_AB, Q_HOLD };
typedef struct {
    uint8_t t, id, down, pad;
    int32_t v;
} qev_t;
#define QN 512u
static qev_t qq[QN];
static volatile uint32_t q_w, q_r;
static void put(int t, int id, int down, int32_t v)
{
    uint32_t w = q_w;
    if (w - q_r >= QN)
        return;
    qq[w & (QN - 1u)].t = (uint8_t)t;
    qq[w & (QN - 1u)].id = (uint8_t)id;
    qq[w & (QN - 1u)].down = (uint8_t)down;
    qq[w & (QN - 1u)].v = v;
    VIBE_RELEASE();
    q_w = w + 1u;
}

/* ---- the audio input: THRU, and LIVE (two bars into a kit) ---- */
enum { LV_IDLE, LV_ARMED, LV_REC };
#define CAP_MAX (50000u * 8u + 1024u)    /* two bars at 60 at the engine's rate */
static float cap_buf[CAP_MAX];
static volatile uint32_t cap_state, cap_pos, cap_len, cap_done, cap_done_len, cap_bpm10;
static volatile uint32_t live_arm_req, live_arm_ack, thru_on, in_seen;
static volatile uint32_t live_dub_req, cap_dub;   /* OVERDUB (SHIFT + LIVE): the take goes over the one that plays */
static float live_prev[KITS_LIVE_LEN];   /* the take that plays, as made: what an overdub goes over */
static int live_have, live_new;          /* there is a take; it is not in the store yet (now_save) */
static volatile int32_t lat_frames;      /* the input's and the output's latency, for where a bar begins on the input */
static uint32_t cap_seen, cap_skip, cap_step_was = 99u, cap_armed_t;
static pv_brk_t live_stage;              /* the next take, made by the control flow */
static volatile uint32_t live_req, live_ack;
static uint32_t live_take[2];            /* which of LIVE's two places the take that plays is in, in each bank */
static uint32_t live_base[2];            /* where the two places begin (the control flow's own: the header is the audio flow's) */
static float live_pcm[KITS_LIVE_LEN];
static float in_peak;                    /* (audio) the input's level, for the screen */
static volatile uint32_t in_level;

/* ---- the DAW's parameters (SDK 8): the pages' values by their own names, the kit by its kits' names. The id is for
 * ever (the DAW's automation hangs on it). A change from the DAW is pk_set's, as a knob's; a knob's goes back to the
 * DAW (daw_report) ---- */
static const struct { uint8_t p; const char *id, *grp; } DAW[] = {
    {P_TEMPO, "tempo", "PLAY \xC2\xB7 KIT"}, {P_KIT, "kit", "PLAY \xC2\xB7 KIT"}, {P_SECT, "groove", "PLAY \xC2\xB7 KIT"},
    {P_GHOST, "ghost", "PLAY \xC2\xB7 PLAY"}, {P_FILTER, "dj_filter", "PLAY \xC2\xB7 PLAY"},
    {P_DRIVE, "drive", "PLAY \xC2\xB7 PLAY"}, {P_GATE, "gate", "PLAY \xC2\xB7 PLAY"},
    {P_CUTS, "cuts", "PLAY \xC2\xB7 GHOST"}, {P_ROLLS, "rolls", "PLAY \xC2\xB7 GHOST"},
    {P_WARPS, "warps", "PLAY \xC2\xB7 GHOST"}, {P_COLORS, "colors", "PLAY \xC2\xB7 GHOST"},
    {P_PATTERN, "pattern", "PLAY \xC2\xB7 DICE"}, {P_DRIFT, "drift", "PLAY \xC2\xB7 DICE"},
    {P_PHRASE, "phrase", "PLAY \xC2\xB7 DICE"}, {P_HUMAN, "human", "PLAY \xC2\xB7 DICE"},
    {P_FEVERY, "fill_every", "PLAY \xC2\xB7 FILL"}, {P_FCHANCE, "fill_chance", "PLAY \xC2\xB7 FILL"},
    {P_FSIZE, "fill_size", "PLAY \xC2\xB7 FILL"}, {P_FTHEN, "fill_then", "PLAY \xC2\xB7 FILL"},
    {P_SWING, "swing", "SOUND \xC2\xB7 FEEL"}, {P_AGE, "age", "SOUND \xC2\xB7 FEEL"}, {P_WIDTH, "width", "SOUND \xC2\xB7 FEEL"},
    {P_START, "start", "SOUND \xC2\xB7 SLICE"}, {P_LENGTH, "length", "SOUND \xC2\xB7 SLICE"},
    {P_SNAP, "snap", "SOUND \xC2\xB7 SLICE"}, {P_TIME, "time", "SOUND \xC2\xB7 SLICE"},
    {P_BARS, "tape_bars", "SOUND \xC2\xB7 TAPE"}, {P_TLEVEL, "tape_level", "SOUND \xC2\xB7 TAPE"},
    {P_TSPEED, "tape_speed", "SOUND \xC2\xB7 TAPE"}, {P_TFADE, "tape_fade", "SOUND \xC2\xB7 TAPE"},
};
#define NDAW ((int)(sizeof DAW / sizeof DAW[0]))
enum { ED_PLAY = 1, ED_DICE, ED_KEEP, ED_RESET, ED_UNDO, ED_VARY, ED_AB };
/* (the audio flow's, which reports what a knob changed once a block, as the SDK asks, so the DAW records it with the
 * plugin's window closed too: each one's value as the DAW was last told it or last told us; the host's tempo as it last
 * said it, which following is not a change to record) */
static int16_t daw_seen[NDAW];
static int hc_tempo;

/* ---- what the audio flow leaves for the screen ---- */
static volatile uint32_t aud_ms, aud_blocks;

/* ======================================================================================== audio flow === */
/* UNDO for the dice (SHIFT + F5, SHIFT + the stage's DICE, the Editor's UNDO DICE): every number PLAY or DICE rolled
 * is kept, sixteen back, and UNDO plays the one before again. A number is the whole of the ghost's dice (the engine
 * draws each move from it and where it is), so the dice come back as they were. PATTERN set keeps its own, as for DICE */
#define DH_N 16u
static uint8_t dh[DH_N], dh_n, dh_pat;
static void dice_watch(void)             /* (a new number since the last look: the one before goes on the list) */
{
    static uint8_t ab;
    uint8_t ab_now = pk_ab.on ? (uint8_t)(1u + pk_ab.cur) : 0u;
    uint32_t i;
    if (ab && ab_now && ab_now != ab)    /* (A/B brought the other one back, its dice with it: no new roll) */
        dh_pat = pk_ui.pat;
    ab = ab_now;
    if (pk_ui.pat == dh_pat)
        return;
    if (dh_pat) {
        if (dh_n == DH_N) {
            for (i = 1; i < DH_N; i++)
                dh[i - 1u] = dh[i];
            dh_n--;
        }
        dh[dh_n++] = dh_pat;
    }
    dh_pat = pk_ui.pat;
}
static void dice_undo(void)
{
    dice_watch();
    if (pv_val[P_PATTERN]) {
        pk_say_num("PATTERN", "KEEPS ITS DICE", pv_val[P_PATTERN]);
        return;
    }
    if (!dh_n) {
        app_say("UNDO", "NO DICE BEFORE THESE");
        return;
    }
    dh_pat = dh[--dh_n];
    pk_ui.pat = dh_pat;
    pv_seed(pv_pattern_seed(dh_pat));
    pk_say_num("UNDO: DICE", "", dh_pat);
}

/* The sixteen scenes by name (2.7). The factory's have one each, and a line that says what is in it, for the stage; a
 * scene saved with another kit, groove or tempo than its place had is yours, and goes by its kit. */
static const struct { const char *name, *what; } SCN[PV_SCENES] = {
    {"AMEN", "THE ONE IT OPENS WITH: THE GHOST CUTS IN NOW AND THEN"},
    {"THINK", "A SOUL BREAK, A LITTLE WORN; EVERY FOURTH BAR THE GHOST GOES ALL IN"},
    {"HERO", "A CHIP SONG OVER A LIVE BREAK; IT WALKS THROUGH ITS PARTS BY ITSELF"},
    {"SCORPIO", "THE FUNK BAND, A HAND'S GHOST NOTES, A FILL EVERY FOUR BARS"},
    {"RJPASIN", "GUITARS OVER A ROLLING BREAK, THE CHORDS MOVING ON BY THEMSELVES"},
    {"BUMP", "LATE-NIGHT JAZZ ON VINYL: A SONG THAT GOES ON BY ITSELF"},
    {"RUSH", "JUNGLE: FAST ROLLS, AND A SUB UNDER EVERY KICK"},
    {"WARP", "A GAME TUNE IN WARPS AND COLOURS"},
    {"SWUNG", "THE TRUMPET, SWUNG, WITH ECHOES IN EIGHTHS"},
    {"WIDE", "THE WHOLE BAND, WIDE AND WORN"},
    {"DUB", "A JAZZ GUITAR IN LONG ECHOES OVER ITS BREAK"},
    {"MASH", "TWO SONGS TURN AND TURN ABOUT, THE GHOST NEARLY ALL IN"},
    {"TAPE", "THE BAND IN BENDS, BRAKES AND SCRATCHES"},
    {"GLITCH", "GRAINS AND CRUSHED ROLLS: A SEQUENCE THE DICE WROTE ONCE"},
    {"HALF", "THE FIRST KIT AT HALF SPEED, AN OCTAVE DOWN"},
    {"BLANK", "THE PLAIN BREAK, NO GHOST: YOURS TO SHAPE"},
};
static int16_t scn_of[PV_SCENES][3];     /* the factory's kit, groove and tempo */
static void scn_init(void)               /* (before the scenes are read: it leaves the factory's in their place) */
{
    int i;
    pk_factory();
    for (i = 0; i < PV_SCENES; i++) {
        scn_of[i][0] = pk_s.scn[i][P_KIT];
        scn_of[i][1] = pk_s.scn[i][P_SECT];
        scn_of[i][2] = pk_s.scn[i][P_TEMPO];
    }
}
static int scn_yours(int i)
{
    const int16_t *v = pk_s.scn[i];
    return v[P_KIT] != scn_of[i][0] || v[P_SECT] != scn_of[i][1] || v[P_TEMPO] != scn_of[i][2];
}
static const char *scn_name(int i) { return scn_yours(i) ? pv_kit(pk_s.scn[i][P_KIT])->name : SCN[i].name; }
static uint8_t tried;                    /* what a newcomer has done: 1 held an effect key, 2 picked a scene, 4 turned the ghost */
static void vb_scene_say(int n)          /* "5 RJPASIN", and when it comes */
{
    pk_txt t;
    tried |= 2;
    pk_t0(&t);
    pk_ti(&t, n + 1);
    pk_ts(&t, " ");
    pk_tn(&t, scn_name(n), 12);
    app_say(t.t, pv_scene_pending() ? "NEXT BAR" : "");
}

/* CLK IN (the VIBE's rear jack): a pulse a sixteenth, as a modular clock gives it (and the SDK's MIDI clock stand-in,
 * 6 ticks a pulse). The tempo from its last eight pulses, finer than TEMPO's whole numbers (a jump in tempo forgets
 * the ones before); PLAY starts on the next pulse, and every sixteenth pulse from there is a bar line the steps are
 * pulled to, as the FM-1 follows a MIDI clock. Pulses slower than a sixteenth at 60 BPM are quarter notes: a hand on
 * a button (the Playground's Pulse), so the tempo follows the taps and no bar is pulled. A host that leads (a DAW)
 * comes first and SYNC off leaves both; a clock that stops for a second leaves TEMPO where it took it */
static uint8_t hc_on;                    /* a host leads (host_clock) */
static uint32_t ci_us[8], ci_n, ci_ms, ci_count, ci_div = 4u;   /* ci_div: pulses a beat, 4 or 1 */
static uint8_t ci_on, ci_run, ci_arm, ci_bars;
static void clk_in(uint32_t us)
{
    uint32_t i, sum = 0;
    if (pk_ui.ck_off || hc_on || us < 15000u || us > 2000000u)   /* (a sixteenth at 1000 BPM .. at 7.5) */
        return;
    if (ci_n && pl_now - ci_ms > 1000u)  /* (a clock again after a gap: its tempo from the start) */
        ci_n = 0;
    if (ci_n) {                          /* a jump in tempo: the pulses before it are forgotten */
        for (i = 0; i < ci_n; i++)
            sum += ci_us[i];
        if ((float)us > (float)sum / (float)ci_n * 1.06f || (float)us * 1.06f < (float)sum / (float)ci_n)
            ci_n = 0;
    }
    if (ci_n == 8u) {
        for (i = 1; i < 8u; i++)
            ci_us[i - 1u] = ci_us[i];
        ci_n = 7u;
    }
    ci_us[ci_n++] = us;
    ci_ms = pl_now;
    for (i = 0, sum = 0; i < ci_n; i++)
        sum += ci_us[i];
    if (ci_n >= 2u) {
        float avg = (float)sum / (float)ci_n, bpm;
        uint32_t div = avg > 270000.0f ? 1u : avg < 230000.0f ? 4u : ci_div;   /* (a little either way: as it was) */
        if (div != ci_div) {             /* sixteenths <-> quarters: which pulse is the bar is not known now */
            ci_div = div;
            ci_bars = 0;
        }
        bpm = 60.0e6f / (avg * (float)ci_div);
        if (bpm >= 30.0f && bpm <= 330.0f) {
            pv_clock(bpm);
            ci_on = 1;
            if ((int)(bpm + 0.5f) != pv_val[P_TEMPO])
                pk_set(P_TEMPO, (int)(bpm + 0.5f));
        }
    }
    if (ci_arm) {                        /* PLAY pressed while the clock runs: now */
        ci_arm = 0;
        if (!pk_ui.run)
            pk_act(A_PLAY, 1, pl_now);
    }
    if (pk_ui.run != ci_run) {           /* PLAY: the pulses counted from the first one after it */
        ci_run = pk_ui.run;
        ci_count = 0;
        ci_bars = ci_div == 4u;          /* (taps keep the tempo, not the bar) */
    }
    if (ci_on && ci_run && ci_bars && ci_count++ && (ci_count - 1u) % 16u == 0u)
        pv_ev_bar();
}
static void clk_watch(void)              /* (each block) */
{
    if (ci_on && (hc_on || pk_ui.ck_off || pl_now - ci_ms > 1000u)) {
        if (!hc_on)
            pv_clock(0.0f);
        ci_on = 0;
        ci_n = 0;
        if (ci_arm) {                    /* (PLAY was waiting for a pulse that did not come: it starts) */
            ci_arm = 0;
            if (!pk_ui.run)
                pk_act(A_PLAY, 1, pl_now);
        }
    }
}

static const int16_t *coming(void)       /* the settings on their way to the next bar (a scene, or A or B back); 0: none are */
{
    return !pv_scene_pending() ? 0 : pk_ab.on ? pk_ab.v[pk_ab.cur] : pk_s.scn[pk_s.cur];
}
static int as_saved(void)                /* are the settings the scene's, as this bank can play it? */
{
    int16_t v[P_COUNT];
    int i;
    memcpy(v, pk_s.scn[pk_s.cur], sizeof v);
    pv_fix(v);
    for (i = 0; i < P_COUNT; i++)
        if (pv_val[i] != v[i])
            return 0;
    return 1;
}
static void kit_here(int16_t *v)         /* a kit this bank does not have, or LIVE with no take in it, would be silence: */
{                                        /* the scene's own kit and groove instead, or the bank's first */
    const int16_t *s = pk_s.scn[pk_s.cur];
    int last = pv_nkits() - 1 - !live_have;
    if (v[P_KIT] <= last)
        return;
    v[P_SECT] = s[P_KIT] <= last ? s[P_SECT] : 0;
    v[P_KIT] = s[P_KIT] <= last ? s[P_KIT] : 0;
}
static int16_t now_v[P_COUNT];           /* the settings a project came back with, KIT too where the bank in hand has fewer: */
static volatile uint32_t now_wait;       /* its own bank may be read after the start. Until something is touched: 1 */
static struct { uint32_t magic; pv_loop_t h; uint8_t d[PV_TAPE_MAX]; } tape_io;   /* the tape's loop on its way: in a
                                          * project's file (no block runs then), or over a bank's change (the audio flow) */
static void vb_restart(uint32_t bk)      /* the engine on bank bk, the settings as they were (a bank swapped: from the top) */
{
    const int16_t *c = coming();
    int16_t v[P_COUNT];
    int i, was = pk_ui.run;
    for (i = 0; i < P_COUNT; i++)
        v[i] = now_wait ? now_v[i] : c ? c[i] : pv_val[i];
    now_wait = 0;
    pv_tape_keep(&tape_io.h, tape_io.d, PV_TAPE_MAX);
    pv_init(bank_mem[bk], eng_sr);
    pv_tape_bring(&tape_io.h, tape_io.d);                  /* (the loop comes over, and in with PLAY) */
    kit_here(v);
    pv_fix(v);
    for (i = 0; i < P_COUNT; i++)
        pv_val[i] = v[i];
    pk_ui.scene_gen = pv_ui.scene_gen;   /* (no scene landed: pk_watch need not look) */
    pk_dirty = (uint8_t)!as_saved();
    pk_ui.run = 0;
    pk_ui.touch = 0;
    pk_k.keys = 0;
    pk_k.pads = 0;
    pk_k.pad = -1;
    pl_keys = 0;
    bank_cur = bk;
    if (was)                             /* it was playing: it plays on, the new kits from the top */
        pk_act(A_PLAY, 1, pl_now);
}

/* 2.6.1: encoders 1-4 pushed (they are buttons on a VIBE; on the web player a click on a knob, on the iPad page a tap).
 * The setting goes back to what the scene has saved (a key that holds another effect than the scene's: to where that
 * effect starts), and pushed again to what you had. With a black key held the fourth is its lock: on, and off again.
 * Here, in the audio flow, as a turn is. Two pushes close together (a double click) are one, and a step that comes with
 * a push is the push's own. (Not taken by the firmware, a host plays pads 1-4 for them, vibe_extras_own: a click on a
 * knob hit a slice.) */
static uint32_t kp_ms[4];                /* when each was last pushed (pl_now + 1; 0: never) */
static int kp_just(int slot, uint32_t ms) { return kp_ms[slot] && pl_now + 1u - kp_ms[slot] < ms; }
static void knob_push(int slot)
{
    static struct { int id, at, v; } had[4] = {{-1, 0, 0}, {-1, 0, 0}, {-1, 0, 0}, {-1, 0, 0}};   /* what a push put back */
    const int16_t *scn = pk_s.scn[pk_s.cur];
    const char *say = "AS SAVED";
    int key = pk_k.pad, id = pk_slot_id(key, slot), to, at;
    pk_txt t;
    if (id < 0 || kp_just(slot, 350u))
        return;
    kp_ms[slot] = pl_now + 1u;
    pk_ui.lit_t[slot] = pl_now | 1u;
    if (id == P_LOCKS) {
        pk_lock(key, pv_lock_get(pv_val, key) == PV_LOCK_ON ? -1 : 1, 1);
        return;
    }
    to = scn[id];
    at = (int)pk_s.cur << 8;             /* (what was put back is this scene's, and this effect's) */
    if (key >= 0) {
        at |= 1 + pk_key_fx(key);
        if (scn[P_KEY(key)] != pv_val[P_KEY(key)]) {
            to = pv_info(id)->def;
            say = "AS IT STARTS";
        }
    }
    to = pv_clamp(id, to);
    if (pv_val[id] != to) {
        had[slot].id = id;
        had[slot].at = at;
        had[slot].v = pv_val[id];
    } else if (had[slot].id == id && had[slot].at == at) {
        to = had[slot].v;
        had[slot].id = -1;
        say = "YOURS AGAIN";
    }
    pk_set(id, to);
    pk_t0(&t);
    pk_ts(&t, pv_info(id)->name);
    pk_ts(&t, " ");
    pk_val_text_add(&t, id);
    app_say(t.t, say);
}

/* 2.7.3: a tap on a laptop's trackpad lets a key go a millisecond or two after it was pressed. Both fell into one block:
 * an effect was never on, and a slice over the running groove was over before it was heard. No finger is that quick: what
 * a hand lets go (Q_KEY, up, v = 1) within 30 ms of pressing it stays until it has been down for 100. It waits here, in
 * the audio flow, so it needs no picture. MIDI (Q_MIDI) ends where it says, and so does a slice the pointer slid off */
#define TAP_QUICK 30u
#define TAP_LEN 100u
static uint32_t tap_t0[32], tap_wait;    /* when each key went down (pl_now), and whose end waits (a bit a key) */
static void tap_end(int k)
{
    tap_wait &= ~(1u << k);
    pl_keys &= ~(1u << k);
    app_tick();
}
static void tap_ends(void)
{
    int k;
    for (k = 0; tap_wait && k < 32; k++)
        if ((tap_wait >> k & 1u) && pl_now - tap_t0[k] >= TAP_LEN)
            tap_end(k);
}

static void q_apply(const qev_t *e)
{
    switch (e->t) {
    case Q_PUSH:
        knob_push(e->id & 3);
        break;
    case Q_BTN: {
        int ran = pk_ui.run;
        if (e->id == B_PLAY && ci_on && !pk_ui.run) {   /* a clock at CLK IN: PLAY starts on its next pulse */
            if (e->down)
                ci_arm = 1;
            break;
        }
        if (e->down)
            pl_btn |= 1u << e->id;
        else
            pl_btn &= ~(1u << e->id);
        pk_buttons(pl_btn, pl_now);
        if (e->id == B_PLAY && ran && !pk_ui.run) {     /* PLAY pressed to stop: the tape's loop with it (STOP leaves it
                                          * playing alone, and the stage has no STOP: a mouse could not end it) */
            if (pv_ui.tape >= PV_TAPE_PLAY)
                app_say("STOP", "THE TAPE TOO");
            pv_ev_rest(0);
        }
        break; }
    case Q_KEY:
        if (!e->down && e->v && pl_now - tap_t0[e->id & 31] < TAP_QUICK) {
            tap_wait |= 1u << e->id;
            break;
        }
        if (tap_wait >> e->id & 1u)      /* (down again before that: the first one ends here) */
            tap_end(e->id);
        if (e->down) {
            tap_t0[e->id & 31] = pl_now;
            pl_keys |= 1u << e->id;
            pl_vel[e->id] = (uint8_t)clamp(e->v, 1, 127);
        } else {
            pl_keys &= ~(1u << e->id);
        }
        app_tick();
        break;
    case Q_ENC:
        if (e->id < NE && !(e->id >= EN_K1 && kp_just(e->id - EN_K1, 150u)))
            pl_enc[e->id] += e->v;
        break;
    case Q_MIDI:
        if (pl_mw - pl_mr < 64u)
            pl_midi[pl_mw++ & 63u] = (uint32_t)e->v;
        break;
    case Q_PAGE:
        if (e->v < 0 || e->v >= PG_COUNT)
            break;
        pk_ui.page = (uint8_t)e->v;
        app_say(pv_page_name[pk_ui.page], "PAGE");
        break;
    case Q_SECT:
        pk_set(P_SECT, e->v);
        pk_say_val(P_SECT);
        break;
    case Q_DICE:                         /* new dice now, as PLAY rolls them (unless PATTERN keeps one) */
        dice_watch();
        if (pv_val[P_PATTERN]) {
            pk_say_num("PATTERN", "KEEPS ITS DICE", pv_val[P_PATTERN]);
        } else {
            pk_ui.pat = (uint8_t)(1u + (pk_dice() >> 8) % 99u);
            pv_seed(pv_pattern_seed(pk_ui.pat));
            pk_say_num("NEW DICE", "", pk_ui.pat);
        }
        break;
    case Q_STOP:                         /* the VIBE's STOP: stopped, and a start waiting for CLK IN called off; pressed
                                          * when stopped: every key and button let go (a panic), the tape's loop, which
                                          * plays on alone after the first, rests, and the echo ends. Decided here, where
                                          * the run is known: two STOPs before a block no longer start it again */
        if (pk_ui.run) {
            pk_act(A_PLAY, 1, pl_now);
            if (pv_ui.tape >= PV_TAPE_PLAY)
                app_say("THE TAPE PLAYS ON", "STOP AGAIN: IT RESTS");
        } else if (ci_arm) {
            ci_arm = 0;
            app_say("STOP", "");
        } else {
            pl_btn = 0;
            pk_buttons(0, pl_now);
            pl_keys = 0;
            app_tick();
            if (pv_ui.tape >= PV_TAPE_PLAY && !pv_ui.tape_rest)
                app_say("THE TAPE RESTS", "PLAY OR REC: BACK");
            pv_ev_rest(1);
        }
        break;
    case Q_SYNC:                         /* SHIFT+ENTER: follow the host's tempo and transport, or not (the FM-1's SEL
                                          * held; on the VIBE a held ENTER is FOCUS) */
        pk_act(A_SYNC, 1, pl_now);
        break;
    case Q_TEMPO:                        /* (unless SYNC is off: the host's tempo and transport are followed) */
        hc_tempo = e->v;
        if (!pk_ui.ck_off)
            pk_set(P_TEMPO, e->v);
        break;
    case Q_PARAM:                        /* the DAW moved one: as a knob would (and it is not told its own move back) */
        if (e->id < NDAW) {
            daw_seen[e->id] = (int16_t)e->v;
            pk_set(DAW[e->id].p, e->v);
        }
        break;
    case Q_RESET:                        /* the Editor's RESET: RETURN held */
        pk_act(A_RESET, 1, pl_now);
        break;
    case Q_UNDO:                         /* SHIFT + DICE: the dice before these */
        dice_undo();
        break;
    case Q_SCENE:                        /* the stage's row of scenes: encoder B, straight to one of them */
        if (e->v == pk_s.cur)
            vb_scene_say(e->v);
        else
            pk_scene(e->v);
        break;
    case Q_PICK:                         /* the arrows on the stage's effect keys: DATA with that key held */
        pk_pick(e->id, e->v);
        break;
    case Q_VARY:                         /* the stage's and the Editor's VARY: K3 held */
        if (pv_scene_pending())
            app_say("VARY", "AFTER THE BAR");
        else
            pk_dice_vary();
        break;
    case Q_AB:                           /* the Editor's A/B: F2 tapped */
        pk_ab_tap();
        break;
    case Q_HOLD:                         /* the stage's RESET let go too soon (its press alone is the PLAY page) */
        app_say("RESET", "HOLD IT");
        break;
    case Q_CLK:                          /* a pulse at CLK IN, so long after the one before (microseconds) */
        clk_in((uint32_t)e->v);
        break;
    case Q_RUN:                          /* the host's transport (the DAW, a MIDI clock): start and stop with it, the tape's
                                          * loop too */
        if (pk_ui.ck_off)
            break;
        if ((e->v != 0) != (pk_ui.run != 0))
            pk_act(A_PLAY, 1, pl_now);
        if (e->v == 0)
            pv_ev_rest(0);
        break;
    default:
        break;
    }
}

static void live_capture(const float *in, int n, int steps_n)
{
    uint32_t st = cap_state, i;
    if (st == LV_IDLE && live_arm_req != live_arm_ack && cap_seen == cap_done) {
        live_arm_ack = live_arm_req;
        st = LV_ARMED;
        cap_armed_t = pl_now;
        cap_dub = live_dub_req && live_have;
        app_say(cap_dub ? "OVERDUB" : "LIVE", pv_ui.run ? "ON THE NEXT BAR" : "PLAY IT NOW");
    }
    if (st == LV_ARMED) {
        uint32_t step = pv_ui.step & 15u;
        int bar = pv_ui.run ? (step != cap_step_was && (step & 7u) == 0u) : 1;
        if (!in && pl_now - cap_armed_t > 10000u) {   /* no input came (not allowed, or none): give up */
            st = LV_IDLE;
            app_say("LIVE", "NO INPUT");
        }
        if (bar && in) {
            float tempo = (float)pv_val[P_TEMPO];
            uint32_t len = (uint32_t)(8.0f * 60.0f / (tempo < 60.0f ? 60.0f : tempo) * eng_sr);
            cap_len = len > CAP_MAX ? CAP_MAX : len;
            cap_bpm10 = (uint32_t)(tempo * 10.0f);
            cap_pos = 0;
            cap_skip = lat_frames > 0 ? (uint32_t)lat_frames / (uint32_t)up_div : 0u;
            st = LV_REC;
            app_say(cap_dub ? "OVERDUB" : "LIVE", cap_dub ? "2 BARS OVER THE TAKE" : "RECORDING 2 BARS");
        }
    }
    cap_step_was = pv_ui.step & 15u;
    (void)steps_n;
    if (st == LV_REC && in) {
        for (i = 0; i < (uint32_t)n && cap_pos < cap_len; i++) {
            if (cap_skip) {
                cap_skip--;
                continue;
            }
            cap_buf[cap_pos++] = in[i];
        }
        if (cap_pos >= cap_len) {
            cap_done_len = cap_len;
            VIBE_RELEASE();
            cap_done = cap_done + 1u;
            st = LV_IDLE;
            app_say(cap_dub ? "OVERDUB" : "LIVE", "MAKING THE KIT");
        }
    }
    cap_state = st;
}

/* MIDI out (SDK 9), from this flow only: every slice that starts as the drum it is, on channel 10 (kick 36, snare 38,
 * hat 42, as loud as the slice); START and STOP; the tempo for the SDK's clock (silent while a host leads). And the
 * VIBE's rear jacks: GATE OUT up for a sixteenth at every kick, CV OUT the kick's accent (0 to 5 V, as loud as it is):
 * a modular kick, a sidechain or an envelope plays with the break */
static int mo_run, mo_note = -1, mo_tempo;
static uint32_t mo_steps;
static int32_t go_left;                  /* the engine's samples GATE OUT stays up */
static void midi_out(int frame, int m)
{
    static const uint8_t GM[4] = {0, 36, 38, 42};
    if (go_left > 0 && (go_left -= m) <= 0)
        vibe_gate_out(0);
    if ((int)pv_ui.run != mo_run) {
        mo_run = pv_ui.run;
        if (mo_note >= 0)
            vibe_midi_send_at(0x89, (uint8_t)mo_note, 0, frame);
        mo_note = -1;
        mo_steps = 0xFFFFFFFFu;
        vibe_transport_out(mo_run);
        if (!mo_run && go_left > 0) {
            go_left = 0;
            vibe_gate_out(0);
        }
    }
    if (mo_run && pv_ui.steps != mo_steps) {
        int sl = pv_ui.slice;
        mo_steps = pv_ui.steps;
        if (sl >= 0 && !(pv_ui.dice & PV_DICE_REST)) {
            const pv_brk_t *b = pv_break(pv_ui.brk);
            int k = b->kind[sl & 15] & 3;
            if (mo_note >= 0)
                vibe_midi_send_at(0x89, (uint8_t)mo_note, 0, frame);
            mo_note = -1;
            if (k) {
                mo_note = GM[k];
                vibe_midi_send_at(0x99, (uint8_t)mo_note, (uint8_t)(30 + (int)b->weight[sl & 15] * 97 / 255), frame);
            }
            if (k == 1) {                /* a kick: the gate, and its accent on CV */
                vibe_cv_out(5.0f * (float)b->weight[sl & 15] / 255.0f);
                vibe_gate_out(1);
                go_left = (int32_t)(eng_sr * 15.0f / (float)(pv_val[P_TEMPO] > 30 ? pv_val[P_TEMPO] : 30));
            }
        }
    }
    if (pv_val[P_TEMPO] != mo_tempo) {
        mo_tempo = pv_val[P_TEMPO];
        vibe_tempo_set((float)mo_tempo);
    }
}

static float eng_l[PV_MAXBLOCK], eng_r[PV_MAXBLOCK], in_eng[PV_MAXBLOCK];
static float up_l, up_r, up_cl, up_cr;   /* above 50 kHz: the engine's sample before, and the one in hand */
static int up_ph;                        /* how many of the host's frames the one in hand has given (0: the next takes a new one) */
static float in_acc;                     /* the input since the engine's last sample: its mean is the engine's next */
static int in_cnt;

/* A host that leads (a DAW that plays; on the VIBE and in the browser a MIDI clock): its tempo as fine as it gives it
 * (TEMPO shows the whole number), and each of its four-quarter lines pulls the steps towards it, as a MIDI clock's bar
 * line does on the FM-1 (pv_clock, pv_ev_bar). So a DAW at 127.5 and the break stay together for as long as it plays. */
static double hc_bar = -1.0;
static void host_clock(void)
{
    const vibe_transport_info *t = vibe_transport();
    if (!pk_ui.ck_off && t->has && t->playing && t->bpm >= 30.0f && t->bpm <= 330.0f) {
        double bar = t->beat >= 0.0 && t->beat < 4.0e9 ? (double)(int64_t)(t->beat * 0.25) : -1.0;
        pv_clock(t->bpm);
        hc_on = 1;
        if (pv_ui.run && hc_bar >= 0.0 && bar == hc_bar + 1.0)
            pv_ev_bar();
        hc_bar = bar;
    } else if (hc_on) {
        pv_clock(0.0f);
        hc_on = 0;
        hc_bar = -1.0;
    }
}

/* what a knob (or the engine: a clock's tempo, a kit's grooves) changed goes to the DAW, which records it. Once a block,
 * here in the audio flow as the SDK asks: the host may never draw (the plugin with its window closed). A DAW's own move
 * comes through the ring (Q_PARAM) and is not echoed: daw_seen already has it */
static volatile uint32_t daw_bank;       /* the bank (bank_ack) the KIT parameter's range and names are of (daw_kits) */
static void daw_report(void)
{
    int i;
    for (i = 0; i < NDAW; i++) {
        int v = pv_val[DAW[i].p];
        if (DAW[i].p == P_KIT && daw_bank != bank_ack)   /* (another bank: told once KIT has its range, or the host */
            continue;                                    /* would cut the number to the old one's) */
        if (v != daw_seen[i]) {
            daw_seen[i] = (int16_t)v;
            if (!(DAW[i].p == P_TEMPO && v == hc_tempo))
                vibe_param_set(i, (float)v);
        }
    }
}

/* what comes in, and nothing that is not a sound: 4 and up, an infinity or no number at all is 0. By its bits: built with
 * -ffast-math, a compiler may take it for granted that there are no such numbers. (One of them in the effects' memories
 * or on the tape, and PIKOVIBE was silent until it was opened again) */
static inline float in_clean(float v)
{
    union { float f; uint32_t u; } x;
    x.f = v;
    if ((x.u >> 23 & 255u) >= 129u)
        x.u = 0;
    return x.f;
}

void vibe_on_audio(const float *in, float *out_l, float *out_r, int frames)
{
    uint64_t f0 = vibe_frames();
    uint32_t w = q_w;
    int done = 0;
    pl_now = (uint32_t)(f0 * 1000u / (uint64_t)(g_sr > 1.0f ? g_sr : 48000.0f));
    VIBE_ACQUIRE();
    tap_ends();
    while (q_r != w) {                   /* the controls, in the order they moved */
        qev_t e = qq[q_r & (QN - 1u)];
        q_apply(&e);
        q_r = q_r + 1u;
    }
    if (bank_req != bank_ack) {          /* another bank: the engine starts again on it */
        vb_restart(bank_next);
        bank_ack = bank_req;
        app_say("KITS", bank_name[bank_next]);
    }
    if (live_req != live_ack) {          /* a take: into LIVE, which plays it */
        uint32_t bk = bank_cur;
        pv_brk_t *b = (pv_brk_t *)(void *)(bank_mem[bk] + sizeof(pv_bank_hdr_t)) + live_brk[bk];
        VIBE_ACQUIRE();
        memcpy(b, &live_stage, sizeof *b);
        live_ack = live_req;
        pk_set(P_KIT, live_kit[bk]);
        pk_set(P_SECT, 0);
        app_say("LIVE", "TAKE IN: PLAY IT");
    }
    pk_input(pl_now);                    /* the panel, the hands, and what the engine did: as the FM-1's loops */
    app_tick();
    pk_watch(pl_now);
    host_clock();
    clk_watch();
    dice_watch();
    daw_report();
    while (done < frames) {
        int n = frames - done, i, m, j = 0;
        if (n > PV_MAXBLOCK / 2)
            n = PV_MAXBLOCK / 2;
        /* The engine's samples this piece needs: one at each frame where the one in hand is used up. The phase lives
         * across the blocks, so an odd block (a DAW's, at 96 kHz) neither hurries the engine nor drops a sample of it. */
        m = up_div == 1 ? n : n > (up_div - up_ph) % up_div ? (n - (up_div - up_ph) % up_div + up_div - 1) / up_div : 0;
        if (in) {                        /* the input for LIVE, at the engine's rate; its level */
            for (i = 0; i < n; i++) {
                float x = in_clean(in[done + i]), a = x < 0.0f ? -x : x;
                if (a > in_peak)
                    in_peak = a;
                if (up_div == 1) {
                    in_eng[i] = x;
                } else {                 /* (the mean of the frames since the engine's last sample) */
                    in_acc += x;
                    in_cnt++;
                    if ((up_ph + i) % up_div == 0) {
                        in_eng[j++] = in_acc / (float)in_cnt;
                        in_acc = 0.0f;
                        in_cnt = 0;
                    }
                }
            }
            in_seen = 1;
        }
        if (m > 0) {
            live_capture(in ? in_eng : 0, m, 0);
            pv_input(in && thru_on ? in_eng : 0, 0.8f);   /* THRU: the input through the effects and onto the tape */
            pv_begin(m);
            pv_main(m);
            pv_verb(m);
            pv_end(eng_l, eng_r, m);
            midi_out(done, m);
        }
        for (i = 0, j = 0; i < n; i++) {
            float l, r;
            if (up_div > 1) {            /* each of the engine's samples up_div times, on a line from the one before */
                int k;
                if (up_ph == 0) {
                    up_l = up_cl;
                    up_r = up_cr;
                    up_cl = eng_l[j];
                    up_cr = eng_r[j];
                    j++;
                }
                k = up_ph + 1;
                if (k == up_div) {
                    l = up_cl;
                    r = up_cr;
                } else if (2 * k == up_div) {
                    l = 0.5f * (up_l + up_cl);
                    r = 0.5f * (up_r + up_cr);
                } else {
                    float f = (float)k / (float)up_div;
                    l = up_l + (up_cl - up_l) * f;
                    r = up_r + (up_cr - up_r) * f;
                }
                up_ph = k == up_div ? 0 : k;
            } else {
                l = eng_l[i];
                r = eng_r[i];
            }
            l *= 0.99f;
            r *= 0.99f;
            out_l[done + i] = l > 1.0f ? 1.0f : l < -1.0f ? -1.0f : l;
            out_r[done + i] = r > 1.0f ? 1.0f : r < -1.0f ? -1.0f : r;
        }
        done += n;
    }
    in_level = (uint32_t)(in_peak * 1000.0f);
    in_peak *= 0.9f;
    aud_ms = pl_now;
    aud_blocks = aud_blocks + 1u;
}

/* ======================================================================================== control flow === */
/* the controls: what each does is app.c's (pv_map.h); here only which of the VIBE's is which of the FM-1's, the same
 * as VIBE FM Link puts an FM-1 on a Vibe: encoders 1-4 = K1-K4, DATA = SELECT, A = ALGORITHM, B = PRESETS,
 * K1-K6 = EDIT ENV LFO ARP FX SEQ, ENTER = SEL; RETURN is the FM-1's HOME (HOME shows the controls, house rule) */
static int shift, help, pads_fx;
static uint32_t held_vb;                 /* VIBE buttons down */
static int8_t pad_holds[16];             /* what each pad holds: FM-1 key + 1, -(section) - 2 for a section, 0 none */
static int8_t key_holds[25];
static float enc_acc[VE_COUNT];
static const uint8_t PAD_WK[16] = PLAT_WHITE_KEYS, PAD_BK[PV_NKEYS] = PLAT_BLACK_KEYS;
static int fm1_button(int vb)
{
    switch (vb) {
    case VB_K1: return B_EDIT;
    case VB_K2: return B_ENV;
    case VB_K3: return B_LFO;
    case VB_K4: return B_ARP;
    case VB_K5: return B_FX;
    case VB_K6: return B_SEQ;
    case VB_ENTER: return B_SEL;
    case VB_PLAY: return B_PLAY;
    case VB_REC: return B_REC;
    case VB_OCT_DOWN: return B_OCTDN;
    case VB_OCT_UP: return B_OCTUP;
    case VB_RETURN: return B_HOME;
    case VB_F1: return B_GLO;
    case VB_F2: return B_SAVE;
    default: return -1;
    }
}
static int vel127(float v) { int x = (int)(v * 127.0f + 0.5f); return x < 1 ? 1 : x > 127 ? 127 : x; }

static void hold(int8_t *slot, int what, int down, float vel)   /* what: FM-1 key k + 1, or -(section) - 2 */
{
    if (down) {
        if (*slot)                       /* (slid on to the next one: this one ends here) */
            hold(slot, *slot, 0, -1.0f);
        *slot = (int8_t)what;
        if (what > 0)
            put(Q_KEY, what - 1, 1, vel127(vel));
        else if (what == -6)             /* FILL */
            put(Q_BTN, B_ARP, 1, 0);
        else
            put(Q_SECT, 0, 1, -what - 2);
    } else if (*slot) {
        if (*slot > 0)
            put(Q_KEY, *slot - 1, 0, vel >= 0.0f);       /* (1: a hand let go; TAP_QUICK) */
        else if (*slot == -6)
            put(Q_BTN, B_ARP, 0, 0);
        *slot = 0;
    }
}

/* a pad: a slice; with SHIFT (or PADS on FX) an effect key, 12 FILL, 13-16 the sections */
static int pad_what(int p)
{
    if (!(shift || pads_fx))
        return PAD_WK[p] + 1;
    if (p < PV_NKEYS)
        return PAD_BK[p] + 1;
    return p == 11 ? -6 : -(p - 12) - 2;
}
/* the 25 keys: the white ones the slices (left to right), the black ones the effect keys */
static int key_what(int k)
{
    static const int8_t W[12] = {0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6}, Bk[12] = {-1, 0, -1, 1, -1, -1, 2, -1, 3, -1, 4, -1};
    int oct = k / 12, n = k % 12;
    if (W[n] >= 0)
        return PAD_WK[(oct * 7 + W[n]) & 15] + 1;
    return PAD_BK[(oct * 5 + Bk[n]) % PV_NKEYS] + 1;
}

/* ---- the screen's places: drawn and touched from these ---- */
#define HEAD_H 36
#define TAB_Y 40
#define TAB_H 28
#define WAVE_Y 72
#define WAVE_H 100
#define STEP_Y 176
#define FX_Y 192
#define FX_H 36
#define VAL_Y 232
#define VAL_H 48
#define CAP_Y 284
static const uint8_t TAB_PG[7] = {PG_PLAY, PG_GHOST, PG_DICE, PG_FEEL, PG_SLICE, PG_TAPE, PG_FILL};
static const uint32_t PG_COL[PG_COUNT] = {0xFF5A1F, 0xFF5A1F, 0xFF3D7F, 0x2EC4B6, 0xFFD23F, 0x5CC8FF, 0xFFB846, 0x8C7CFF, 0x4FD06B};
/* ---- the first PLAY (2.6.2) ----
 * Until the groove has run for the first time a big button on the wave says how it starts, on the display and on the
 * stage; PLAY's light breathes, and the page's own light (RETURN's, white, the brightest on the panel) waits. The button
 * makes room while a slice sounds and while LIVE takes the input */
#define OF_W 236                         /* on the display */
#define OF_H 44
#define OF_X (240 - OF_W / 2)
#define OF_Y (WAVE_Y + (WAVE_H - OF_H) / 2 + 4)
static int played;                       /* the groove has run since PIKOVIBE was opened */
static uint32_t br_ms, br_seen;          /* the breathing's clock: the sound's own, and while that waits (a browser holds the
                                          * sound back until the first click) the pictures'; the sound's at the last picture */
static int first_play(void) { return !played && !pv_ui.run; }
static int offer(void) { return first_play() && pv_ui.slice < 0 && cap_state == LV_IDLE; }
static void breath_tick(uint32_t ms)     /* once a picture */
{
    static int still;
    still = ms == br_seen ? still + 1 : 0;
    br_ms += still > 6 ? 33u : ms - br_seen;
    br_seen = ms;
}
static uint32_t br_now(void) { return br_ms + (aud_ms - br_seen); }   /* (it goes on with no picture drawn: a closed window) */
static float breath(void)                /* 0 to 1 and back, in 1.6 seconds */
{
    uint32_t t = br_ms % 1600u;
    return (float)(t < 800u ? t : 1600u - t) * (1.0f / 800.0f);
}
static int in_box(int x, int y, int bx, int by, int bw, int bh) { return x >= bx && x < bx + bw && y >= by && y < by + bh; }
/* PLAY. The first one since PIKOVIBE was opened counts once however it is pressed: many a hand clicks twice, and the
 * second click stopped the break before it had played a bar. For 0.6 s it is nothing, on PLAY, on the PLAY tab and on the
 * big PLAY's place (where it hit the slice under it) */
static uint32_t first_at;                /* when it was pressed (br_now + 1; 0: not yet) */
static int first_just(void) { return first_at && br_now() + 1u - first_at < 600u; }
static void play_btn(int down)
{
    static int skip;
    if (down && first_just())
        skip = 1;
    else if (!down && skip)
        skip = 0;
    else {
        if (down && first_play())
            first_at = br_now() + 1u;
        put(Q_BTN, B_PLAY, down, 0);
    }
}
static int big_play(int x, int y, int bx, int by, int bw, int bh)     /* a press there is the big PLAY's */
{
    if (!in_box(x, y, bx, by, bw, bh) || (!offer() && !first_just()))
        return 0;
    play_btn(1);
    play_btn(0);
    return 1;
}
static void page_tab(int pg)             /* a tab; on the first screen the one that is open says PLAY, and there it plays */
{
    if (pg == PG_FILL)
        put(Q_BTN, B_ARP, 1, 0), put(Q_BTN, B_ARP, 0, 0);
    else if (pg == PG_PLAY && pk_ui.page == PG_PLAY && (first_play() || first_just()))
        play_btn(1), play_btn(0);
    else
        put(Q_PAGE, 0, 1, pg);
}

static int touch_kind, touch_on_what;    /* 1 a slice, 2 an effect, 3 a knob drag */
static int8_t touch_hold;
static float touch_y0;

static void touch_at(int x, int y, int down)
{
    x = clamp(x, 0, 479);                /* (a host's value past the display's 480: the last column, never a tab or knob too far) */
    if (!down) {
        if (touch_kind == 1 || touch_kind == 2)
            hold(&touch_hold, 0, 0, 0.0f);
        touch_kind = 0;
        return;
    }
    if (touch_kind == 0) {               /* where it went down says what it is */
        if (y >= TAB_Y && y < TAB_Y + TAB_H) {
            page_tab(TAB_PG[x * 7 / 480]);
            touch_kind = 9;
            return;
        }
        if (big_play(x, y, OF_X, OF_Y, OF_W, OF_H)) {
            touch_kind = 9;
            return;
        }
        if (y >= WAVE_Y && y < WAVE_Y + WAVE_H)
            touch_kind = 1;
        else if (y >= FX_Y && y < FX_Y + FX_H)
            touch_kind = 2;
        else if (y >= VAL_Y && y < VAL_Y + VAL_H) {
            touch_kind = 3;
            touch_on_what = x / 120;
            touch_y0 = (float)y;
            return;
        } else {
            touch_kind = 9;
            return;
        }
    }
    if (touch_kind == 1) {               /* a slice; a drag across plays the ones it crosses */
        int s = clamp(x * 16 / 480, 0, 15);
        if (touch_hold != PAD_WK[s] + 1)
            hold(&touch_hold, PAD_WK[s] + 1, 1, 0.8f);
    } else if (touch_kind == 2) {
        int p = clamp(x * PV_NKEYS / 480, 0, PV_NKEYS - 1);
        if (touch_hold != PAD_BK[p] + 1)
            hold(&touch_hold, PAD_BK[p] + 1, 1, 0.8f);
    } else if (touch_kind == 3) {        /* up turns the knob up: a step each 6 pixels */
        float d = (touch_y0 - (float)y) / 6.0f;
        int st = (int)d;
        if (st) {
            put(Q_ENC, EN_K1 + touch_on_what, 0, st);
            touch_y0 -= (float)st * 6.0f;
        }
    }
}

/* ---- files: a bank (.pvb, or bank.bin) or a loop (.wav) dropped on it or put in its store ---- */
#define FILE_CAP (6u << 20)
static uint8_t file_buf[FILE_CAP];
static char seen_names[1024];
static uint32_t poll_t;
static char job_name[VIBE_MEDIA_PATH];
static int job_media, job_size, job_got, job_on;
static char load_msg[40];
static uint32_t load_msg_t;

static void say_ui(const char *s)
{
    int i;
    for (i = 0; i < 39 && s[i]; i++)
        load_msg[i] = s[i];
    load_msg[i] = 0;
    load_msg_t = aud_ms + 2500u;
}
static int ends(const char *s, const char *e)
{
    int n = 0, m = 0, i;
    while (s[n])
        n++;
    while (e[m])
        m++;
    if (n < m)
        return 0;
    for (i = 0; i < m; i++) {
        char c = s[n - m + i];
        if (c >= 'A' && c <= 'Z')
            c = (char)(c + 32);
        if (c != e[i])
            return 0;
    }
    return 1;
}
static uint32_t rd16(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }
static uint32_t rd32(const uint8_t *p) { return rd16(p) | rd16(p + 2) << 16; }

/* a bank (PVB2, n bytes at src) into bank `to`, with LIVE after it; 0 = not a bank, or no room */
static int bank_put(uint32_t to, const uint8_t *src, uint32_t n, const char *name)
{
    const pv_bank_hdr_t *h = (const pv_bank_hdr_t *)(const void *)src;
    uint32_t nb, nk, head, off, i, shift_by;
    uint8_t *m = bank_mem[to];
    pv_brk_t *br;
    pv_kit_t *kt;
    if (n < 16u || src[0] != 'P' || src[1] != 'V' || src[2] != 'B' || src[3] != '2')
        return 0;
    nb = h->nbreaks;
    nk = h->nkits;
    if (!nb || !nk || nb > 250u || nk > 31u || h->ck_shift != PV_CK_SHIFT)
        return 0;
    head = 16u + nb * 256u + nk * 24u;
    if (head > n || n + 256u + 24u + 2u * kits_live_take() + 64u > BANK_CAP)
        return 0;
    /* the new table: nb + 1 sections, nk + 1 kits; every offset moves by one section's and one kit's entry */
    shift_by = 256u + 24u;
    memset(m, 0, 16u + (nb + 1u) * 256u + (nk + 1u) * 24u);
    memcpy(m, src, 16u);
    br = (pv_brk_t *)(void *)(m + 16);
    kt = (pv_kit_t *)(void *)(br + nb + 1u);
    memcpy(br, src + 16, nb * 256u);
    memcpy(kt, src + 16u + nb * 256u, nk * 24u);
    for (i = 0; i < nb; i++) {           /* (a file's numbers: none trusted, none added before it is known to fit) */
        const pv_brk_t *b = &br[i];
        uint32_t marks = (b->len + PV_CK - 1u) >> PV_CK_SHIFT, k;
        if (b->len < 64u || b->len > (16u << 20) || b->rate < 4000u
            || b->adpcm_off < head || b->adpcm_off > n || (b->len + 1u) / 2u > n - b->adpcm_off
            || b->ck_off < head || b->ck_off > n || b->nck < marks || (uint32_t)b->nck * 4u > n - b->ck_off)
            return 0;
        for (k = 0; k < marks; k++)      /* each mark's step is one of the table's 89 */
            if (src[b->ck_off + k * 4u + 2u] > 88u)
                return 0;
        for (k = 0; k < PV_NSL; k++)     /* a slice starts inside the break (one bar: its second eight a break further on) */
            if (b->hit[k] > 2u * b->len)
                return 0;
        br[i].name[11] = 0;
        br[i].adpcm_off += shift_by;
        br[i].ck_off += shift_by;
    }
    for (i = 0; i < nk; i++) {
        uint32_t s;
        kt[i].name[11] = 0;
        if (!kt[i].nsec || kt[i].nsec > PV_KIT_NSEC || kt[i].nfill > PV_KIT_NFILL)
            return 0;
        for (s = 0; s < PV_KIT_NSEC; s++)
            if (kt[i].sec[s] >= nb)
                kt[i].sec[s] = 0;
        for (s = 0; s < PV_KIT_NFILL; s++)
            if (kt[i].fill[s] >= nb)
                kt[i].fill[s] = 0;
    }
    memcpy(m + head + shift_by, src + head, n - head);
    off = (n + shift_by + 3u) & ~3u;
    off = kits_live(m, off, BANK_CAP, &br[nb], &kt[nk], (uint8_t)nb);
    if (!off)
        return 0;
    ((pv_bank_hdr_t *)(void *)m)->nbreaks = (uint16_t)(nb + 1u);
    ((pv_bank_hdr_t *)(void *)m)->nkits = (uint16_t)(nk + 1u);
    ((pv_bank_hdr_t *)(void *)m)->size = off;
    live_kit[to] = (int)nk;
    live_take[to] = 0;
    live_brk[to] = (int)nb;
    live_base[to] = br[nb].ck_off;
    for (i = 0; i < 23u && name[i]; i++)
        bank_name[to][i] = name[i] >= 'a' && name[i] <= 'z' ? (char)(name[i] - 32) : name[i];
    bank_name[to][i] = 0;
    return 1;
}

/* the bank in file_buf (n bytes) into the bank that does not play, and played; 0 = not a bank */
static void live_carry(uint32_t bk);
static int bank_from_file(uint32_t n, const char *name)
{
    uint32_t to;
    if (bank_req != bank_ack)            /* (the last one not yet the audio flow's: which bank plays is not yet known) */
        return 0;
    to = bank_cur ^ 1u;
    if (!bank_put(to, file_buf, n, name))
        return 0;
    live_carry(to);
    bank_next = to;
    VIBE_RELEASE();
    bank_req = bank_req + 1u;
    return 1;
}

/* a loop (any WAV: 16 or 24 bits, float, mono or stereo) into LIVE: two bars of it, at the tempo its length says */
static void take_to_live(const float *pcm, uint32_t n, float bpm);
static float wav_tmp[CAP_MAX];
static int wav_to_live(uint32_t n)
{
    uint32_t p = 12, fmt = 0, ch = 0, bits = 0, rate = 0, data = 0, dlen = 0, i, frames, step, got;
    float bpm, dur;
    if (n < 44u || rd32(file_buf) != 0x46464952u || rd32(file_buf + 8) != 0x45564157u)
        return 0;
    while (p + 8u <= n) {
        uint32_t id = rd32(file_buf + p), len = rd32(file_buf + p + 4);
        if (id == 0x20746D66u && len >= 16u && len <= n - p - 8u) {
            fmt = rd16(file_buf + p + 8);
            ch = rd16(file_buf + p + 10);
            rate = rd32(file_buf + p + 12);
            bits = rd16(file_buf + p + 22);
            if (fmt == 0xFFFEu && len >= 26u)
                fmt = rd16(file_buf + p + 32);
        } else if (id == 0x61746164u) {
            data = p + 8u;
            dlen = len > n - data ? n - data : len;
            break;
        }
        if (len > n - p - 8u)            /* a length past the file's end: no more chunks (and never round and round) */
            break;
        p += 8u + len + (len & 1u);
    }
    if (!data || !ch || rate < 1000u || rate > 768000u
        || (!(fmt == 1u && (bits == 16u || bits == 24u)) && !(fmt == 3u && bits == 32u)))
        return 0;
    frames = dlen / (ch * bits / 8u);
    if (frames < 2000u)
        return 0;
    dur = (float)frames / (float)rate;
    bpm = 8.0f * 60.0f / dur;            /* two bars long: that tempo; a longer loop is four bars, eight ... */
    while (bpm < 75.0f)
        bpm *= 2.0f;
    while (bpm > 190.0f)
        bpm *= 0.5f;
    if (bpm < 60.0f)
        bpm = 60.0f;
    /* two bars of it (from the start), at 22,050: what LIVE takes */
    step = 1;
    got = (uint32_t)((float)rate * 8.0f * 60.0f / bpm);
    if (got > frames)
        got = frames;
    {
        uint32_t m = got, keep = 0;
        float ratio = (float)rate / 22050.0f;
        uint32_t out_n = (uint32_t)((float)m / ratio);
        if (out_n > CAP_MAX)
            out_n = CAP_MAX;
        for (i = 0; i < out_n; i++) {
            float pos = (float)i * ratio, fr;
            uint32_t a = (uint32_t)pos, c, k;
            float s = 0.0f, s2 = 0.0f;
            fr = pos - (float)a;
            for (k = 0; k < 2u; k++) {
                uint32_t at = a + k < m ? a + k : m - 1u;
                float v = 0.0f;
                for (c = 0; c < ch && c < 2u; c++) {
                    const uint8_t *q = file_buf + data + (at * ch + c) * (bits / 8u);
                    if (bits == 16u)
                        v += (float)(int16_t)rd16(q) * (1.0f / 32768.0f);
                    else if (bits == 24u)
                        v += (float)((int32_t)(rd32(q - 1) & 0xFFFFFF00u)) * (1.0f / 2147483648.0f);
                    else {
                        union { uint32_t u; float f; } cv;
                        cv.u = rd32(q);
                        v += cv.f;
                    }
                }
                v /= (float)(ch < 2u ? ch : 2u);
                if (k == 0)
                    s = v;
                else
                    s2 = v;
            }
            wav_tmp[i] = s + (s2 - s) * fr;
            keep = i + 1u;
        }
        (void)step;
        if (keep < 2u)
            return 0;
        take_to_live(wav_tmp, keep, bpm);
        put(Q_TEMPO, 0, 1, (int32_t)(bpm + 0.5f));
    }
    return 1;
}

/* pcm (two bars at LIVE's rate) into one of the two places bank bk has for a take, and into e what LIVE's section says */
static void live_code(uint32_t bk, uint32_t take, const float *pcm, pv_brk_t *e)
{
    uint32_t i;
    kits_encode(bank_mem[bk], live_base[bk] + take * kits_live_take(), pcm, KITS_LIVE_LEN, e);
    for (i = 0; i < 16u; i++)
        e->hit[i] = KITS_LIVE_LEN * i / 16u;
    kits_marks(pcm, KITS_LIVE_LEN, e);
}
/* the take there is (live_prev) into bank bk, which does not play yet: another bank keeps it, and a project brings it */
static void live_carry(uint32_t bk)
{
    if (live_have)
        live_code(bk, live_take[bk], live_prev, (pv_brk_t *)(void *)(bank_mem[bk] + sizeof(pv_bank_hdr_t)) + live_brk[bk]);
}

/* a take (pcm at 22,050 or the engine's rate, n samples of two bars at bpm) fitted to LIVE's two bars at 120 */
static void take_to_live(const float *pcm, uint32_t n, float bpm)
{
    uint32_t bk = bank_cur, i, take = live_take[bank_cur] ^ 1u;
    pv_brk_t *cur = (pv_brk_t *)(void *)(bank_mem[bk] + sizeof(pv_bank_hdr_t)) + live_brk[bk];
    pv_brk_t e;
    float peak = 0.0f, ms = 0.0f, g, ratio = (float)n / (float)KITS_LIVE_LEN;
    (void)bpm;
    if (n < 2u)
        return;
    for (i = 0; i < KITS_LIVE_LEN; i++) {   /* stretched or squeezed to two bars at 120: LIVE plays it at the tempo */
        float pos = (float)i * ratio, fr;
        uint32_t a = (uint32_t)pos, b2;
        fr = pos - (float)a;
        if (a >= n)
            a = n - 1u;
        if (ratio > 1.2f) {              /* squeezed: the mean of what falls into the sample, so nothing folds back */
            uint32_t e2 = (uint32_t)((float)(i + 1u) * ratio), j;
            float sum = 0.0f;
            if (e2 > n)
                e2 = n;
            for (j = a; j < e2; j++)
                sum += pcm[j];
            live_pcm[i] = e2 > a ? sum / (float)(e2 - a) : pcm[a];
        } else {
            b2 = a + 1u < n ? a + 1u : 0u;
            live_pcm[i] = pcm[a] + (pcm[b2] - pcm[a]) * fr;
        }
        if (live_pcm[i] > peak)
            peak = live_pcm[i];
        else if (-live_pcm[i] > peak)
            peak = -live_pcm[i];
        ms += live_pcm[i] * live_pcm[i];
    }
    if (peak < 0.001f) {                /* only silence came in (the input not allowed yet, nothing plugged in): keep the kit */
        say_ui("LIVE: ONLY SILENCE CAME IN");
        return;
    }
    g = 0.70f / peak;                   /* the peak at 0.70, but no louder than the kits (RMS about -16 dB) */
    ms /= (float)KITS_LIVE_LEN;
    if (g * g * ms > 0.0256f) {
        float r = ms > 1.0f ? ms : 1.0f;    /* the square root of ms (Newton), then 0.16 / it */
        for (i = 0; i < 24u; i++)
            r = 0.5f * (r + ms / r);
        g = 0.16f / r;
    }
    if (g > 30.0f)
        g = 30.0f;
    for (i = 0; i < 400u; i++) {         /* a short fade at each end: the loop joins without a click */
        float f = (float)i / 400.0f;
        live_pcm[i] *= f;
        live_pcm[KITS_LIVE_LEN - 1u - i] *= f;
    }
    for (i = 0; i < KITS_LIVE_LEN; i++)
        live_pcm[i] *= g;
    if (cap_dub && live_have) {          /* OVERDUB: over the take that plays, the two a little softer, the peak kept down */
        float pk2 = 0.0f;
        for (i = 0; i < KITS_LIVE_LEN; i++) {
            float v = (live_prev[i] + live_pcm[i]) * 0.8f, a = v < 0.0f ? -v : v;
            live_pcm[i] = v;
            if (a > pk2)
                pk2 = a;
        }
        if (pk2 > 0.85f)
            for (i = 0; i < KITS_LIVE_LEN; i++)
                live_pcm[i] *= 0.85f / pk2;
    }
    memcpy(live_prev, live_pcm, sizeof live_prev);
    live_have = live_new = 1;
    memcpy(&e, cur, sizeof e);
    live_code(bk, take, live_pcm, &e);   /* (its place by live_base: the audio flow may not have taken the last take yet) */
    memcpy(&live_stage, &e, sizeof e);
    live_take[bk] = take;
    VIBE_RELEASE();
    live_req = live_req + 1u;
}

/* a bank inside a WAV (pikovibe-kits.pvb.wav: a browser takes a WAV as a drop, not a .pvb): its "pvb2" chunk to the
 * front of file_buf; the bytes, or 0 = an ordinary WAV */
static int is4(const uint8_t *p, const char *s) { return p[0] == s[0] && p[1] == s[1] && p[2] == s[2] && p[3] == s[3]; }
static uint32_t wav_bank(uint32_t n)
{
    uint32_t p = 12u, sz, i;
    if (n < 20u || !is4(file_buf, "RIFF") || !is4(file_buf + 8, "WAVE"))
        return 0;
    while (p + 8u <= n) {
        sz = rd32(file_buf + p + 4u);
        if (is4(file_buf + p, "pvb2")) {
            if (sz > n - p - 8u)
                return 0;
            for (i = 0; i < sz; i++)     /* to the front (forwards: the source lies behind) */
                file_buf[i] = file_buf[p + 8u + i];
            return sz;
        }
        if (sz > n - p - 8u)
            break;
        p += 8u + sz + (sz & 1u);
    }
    return 0;
}

static void file_done(const char *name, uint32_t n)
{
    const char *base = name;
    uint32_t k;
    for (k = 0; name[k]; k++)
        if (name[k] == '/')
            base = name + k + 1u;
    if (ends(name, ".wav") && (k = wav_bank(n)) != 0u) {
        if (bank_from_file(k, base))
            say_ui("KITS LOADING");
        else
            say_ui("THAT BANK CANNOT BE READ");
    } else if (ends(name, ".wav")) {
        if (wav_to_live(n))
            say_ui("LOOP INTO LIVE");
        else
            say_ui("THAT WAV CANNOT BE READ");
    } else if (bank_from_file(n, base)) {
        say_ui("KITS LOADING");
    } else {
        say_ui("NOT A PIKOVIBE BANK");
    }
}

/* one piece of the file a frame: a few MB never holds the screen up long */
static void file_job(void)
{
    int r, want;
    if (!job_on)
        return;
    if (bank_req != bank_ack || live_req != live_ack)   /* the last bank or take is not yet the audio flow's (a browser
                                                          * before its first click): this file waits for it */
        return;
    want = job_size - job_got;
    if (want > 512 * 1024)
        want = 512 * 1024;
    if (job_media)
        r = vibe_media_read(job_name, (uint64_t)job_got, file_buf + job_got, want);
    else if (want < 4) {                 /* (the store's read carries its offset in the buffer's first four bytes) */
        uint8_t t4[4];
        int k;
        r = vibe_store_read_at(job_name, job_got, t4, 4);
        if (r > want)
            r = want;
        for (k = 0; k < r; k++)
            file_buf[job_got + k] = t4[k];
    } else
        r = vibe_store_read_at(job_name, job_got, file_buf + job_got, want);
    if (r == VIBE_MEDIA_PENDING && job_media)
        return;
    if (r <= 0) {
        if (job_got >= 16)
            file_done(job_name, (uint32_t)job_got);
        else
            say_ui("THE FILE CANNOT BE READ");
        job_on = 0;
        return;
    }
    job_got += r;
    if (job_got >= job_size) {
        job_on = 0;
        file_done(job_name, (uint32_t)job_got);
    }
}
static void file_start(const char *name, int media, int size)
{
    int i;
    if (job_on)
        return;
    if (size < 16) {
        say_ui("THE FILE CANNOT BE READ");
        return;
    }
    if (size > (int)FILE_CAP) {
        say_ui("TOO BIG: 6 MB AT MOST");
        return;
    }
    for (i = 0; i < VIBE_MEDIA_PATH - 1 && name[i]; i++)
        job_name[i] = name[i];
    job_name[i] = 0;
    job_media = media;
    job_size = size;
    job_got = 0;
    job_on = 1;
    say_ui("READING THE FILE");
}
static int name_seen(const char *nm)     /* (the store's files already taken: by name, once) */
{
    int n = 0, i = 0, j;
    while (seen_names[n])
        n++;
    while (i < n) {
        for (j = 0; nm[j] && seen_names[i + j] == nm[j]; j++)
            ;
        if (!nm[j] && seen_names[i + j] == '\n')
            return 1;
        while (i < n && seen_names[i] != '\n')
            i++;
        i++;
    }
    for (j = 0; nm[j]; j++)
        ;
    if (n + j + 2 > (int)sizeof seen_names)
        return 1;                        /* the list is full: no more files (rather than the same one again and again) */
    for (j = 0; nm[j]; j++)
        seen_names[n + j] = nm[j];
    seen_names[n + j] = '\n';
    seen_names[n + j + 1] = 0;
    return 0;
}
static void files_poll(void)
{
    static char names[2048];
    char path[VIBE_MEDIA_PATH];
    int pad, x, y, r, i = 0;
    if (job_on)
        return;
    if (vibe_media_dropped(path, sizeof path, &pad, &x, &y) == 1) {   /* the plugin: a file dropped on it */
        uint64_t bytes = 0;
        int64_t mt = 0;
        int st = vibe_media_stat(path, &bytes, &mt);
        if (st == 1)
            file_start(path, 1, bytes > (uint64_t)FILE_CAP ? (int)FILE_CAP + 1 : (int)bytes);
        return;
    }
    if (aud_ms - poll_t < 1500u)
        return;
    poll_t = aud_ms;
    r = vibe_store_list(names, (int)sizeof names - 1);   /* the browser: a file dropped goes into the store */
    if (r <= 0)
        return;
    names[r] = 0;
    while (i < r) {
        char nm[64];
        int j = 0;
        while (i < r && names[i] != '\n' && j < 63)
            nm[j++] = names[i++];
        nm[j] = 0;
        while (i < r && names[i] != '\n')
            i++;
        i++;
        if ((ends(nm, ".pvb") || ends(nm, ".wav") || strcmp(nm, "bank.bin") == 0) && !name_seen(nm)) {
            int sz = vibe_store_size(nm);
            if (sz > 0) {
                file_start(nm, 0, sz);
                return;
            }
        }
    }
}

/* ---- the media (SDK 13): the VIBE's card or stick, the plugin's media folder, the browser's Media folder ----
 * In each source's top folder and its "pikovibe" folder: the first bank (*.pvb, or *.pvb.wav) is loaded, once; again
 * when a source comes (a stick put in). A WAV loop there is not taken: loops come by a drop or by LIVE. */
static char med_src[8][64], med_buf[4096];
static int med_nsrc, med_si, med_sub, med_skip, med_state = 0;   /* 0 ask the sources, 1 look in them, 2 rest */
static void media_scan(void)
{
    char folder[96];
    int r, i, j, k;
    if (med_state == 2 || job_on)
        return;
    if (med_state == 0) {
        r = vibe_media_sources(med_buf, (int)sizeof med_buf - 1);
        if (r <= 0) {                    /* -1 no media here; 0 none yet (VIBE_EV_MEDIA says when one comes) */
            med_state = 2;
            return;
        }
        med_nsrc = 0;
        for (i = 0; i < r && med_nsrc < 8;) {
            for (j = 0; i < r && med_buf[i] != '\t' && med_buf[i] != '\n'; i++)
                if (j < 63)
                    med_src[med_nsrc][j++] = med_buf[i];
            med_src[med_nsrc][j] = 0;
            if (j)
                med_nsrc++;
            while (i < r && med_buf[i] != '\n')
                i++;
            i++;
        }
        med_si = med_sub = med_skip = 0;
        med_state = 1;
    }
    if (med_si >= med_nsrc) {
        med_state = 2;
        return;
    }
    for (i = 0; i < 63 && med_src[med_si][i]; i++)
        folder[i] = med_src[med_si][i];
    if (med_sub)
        for (j = 0; "/pikovibe"[j]; j++)
            folder[i++] = "/pikovibe"[j];
    folder[i] = 0;
    r = vibe_media_list(folder, med_skip, med_buf, (int)sizeof med_buf - 1);
    if (r == VIBE_MEDIA_PENDING)
        return;
    if (r <= 0) {                        /* no such folder, or no more in it: the next folder, the next source */
        med_skip = 0;
        if (++med_sub > 1) {
            med_sub = 0;
            med_si++;
        }
        return;
    }
    for (i = 0; i < r;) {                /* "d\t\t<name>" or "f\t<bytes>\t<name>", one a line */
        int st = i, bytes = 0, f = med_buf[i] == 'f';
        char path[96 + 64];
        while (i < r && med_buf[i] != '\n')
            i++;
        med_buf[i < (int)sizeof med_buf ? i : (int)sizeof med_buf - 1] = 0;
        i++;
        med_skip++;
        if (!f || st + 2 >= r)
            continue;
        for (j = st + 2; med_buf[j] >= '0' && med_buf[j] <= '9'; j++)
            bytes = bytes * 10 + (med_buf[j] - '0');
        if (med_buf[j] != '\t')
            continue;
        j++;
        if (!(ends(med_buf + j, ".pvb") || ends(med_buf + j, ".pvb.wav")))
            continue;
        for (k = 0; folder[k]; k++)
            path[k] = folder[k];
        path[k++] = '/';
        for (; med_buf[j] && k < (int)sizeof path - 1; j++)
            path[k++] = med_buf[j];
        path[k] = 0;
        if (!name_seen(path)) {
            file_start(path, 1, bytes);
            med_state = 2;               /* one bank is enough */
            return;
        }
    }
}

/* a take finished: made into LIVE here (not in the audio) */
static void live_job(void)
{
    if (cap_seen == cap_done)
        return;
    if (bank_req != bank_ack || live_req != live_ack)   /* (as a file does: after the bank or take before it) */
        return;
    VIBE_ACQUIRE();
    take_to_live(cap_buf, cap_done_len, (float)cap_bpm10 * 0.1f);
    cap_seen = cap_done;
}

/* ---- the scenes in the store ---- */
static uint32_t store_done;
static void store_job(void)
{
    if (store_done == pl_store_req)
        return;
    store_done = pl_store_req;
    VIBE_ACQUIRE();
    if (vibe_store_write("scenes.bin", pl_store, (int)pl_store_n) != 0)
        say_ui("SAVE FAILED");
}

/* ---- 2.7.1: a project ----
 * A host that keeps our state (a DAW's project or preset) says so right before it does (VIBE_EV_SAVE; no block runs
 * meanwhile). Then everything as it stands goes into the store: the scene and what was turned since it was saved, the
 * keys and their locks, A and B, what the buttons have set, the LIVE take and the tape's loop (2.7.2: at rest until PLAY
 * or REC). The project opened again starts there.
 * (The host brings its thirty parameters back by itself; the scene they belong to and the rest it does not know.) A
 * browser never asks, so there PIKOVIBE starts as it always did. */
#define NOW_MAGIC (0x504E3100u + (uint32_t)P_COUNT)   /* (another count of settings is another version's: not read) */
typedef struct {
    uint32_t magic;
    uint8_t cur;                         /* the scene */
    uint8_t ab, ab_cur, ab_pat[2];       /* A/B, as pk_ab has it */
    uint8_t pat, pat_kept;               /* the pattern PLAY rolled last; the next PLAY plays the dice d */
    uint8_t ck_off, plain, pads_fx, thru, rsv;
    pv_dice_t d, ab_d[2];
    int16_t v[P_COUNT], ab_v[2][P_COUNT];
} now_t;
#define TAKE_MAGIC 0x314C5650u           /* "PVL1" */
#define TAPE_MAGIC 0x31545650u           /* "PVT1" */
#define TAPE_HEAD ((int)sizeof tape_io - PV_TAPE_MAX)
static int tape_kept;                    /* the store has a loop: one wiped since is wiped there too */
static struct { uint32_t magic, len; int16_t s[KITS_LIVE_LEN]; } take_io;
static now_t now_io;
static void now_save(void)
{
    const int16_t *c = coming();
    uint32_t i;
    int p, bad;
    memset(&now_io, 0, sizeof now_io);
    now_io.magic = NOW_MAGIC;
    now_io.cur = pk_s.cur;
    for (i = 0; i < P_COUNT; i++)
        now_io.v[i] = c ? c[i] : pv_val[i];
    p = pv_dice_next(&now_io.d);
    if (p >= 0)                          /* (dice on their way that PATTERN names) */
        now_io.v[P_PATTERN] = (int16_t)p;
    now_io.pat = pk_ui.pat;
    now_io.pat_kept = pk_ui.pat_kept;
    if (pk_ab.on) {
        now_io.ab = 1;
        now_io.ab_cur = pk_ab.cur;
        memcpy(now_io.ab_pat, pk_ab.pat, sizeof now_io.ab_pat);
        memcpy(now_io.ab_d, pk_ab.d, sizeof now_io.ab_d);
        memcpy(now_io.ab_v, pk_ab.v, sizeof now_io.ab_v);
    }
    now_io.ck_off = pk_ui.ck_off;
    now_io.plain = pk_ui.plain;
    now_io.pads_fx = (uint8_t)(pads_fx != 0);
    now_io.thru = (uint8_t)(thru_on != 0u);
    bad = vibe_store_write("now.bin", &now_io, (int)sizeof now_io);
    if (live_have && live_new) {
        take_io.magic = TAKE_MAGIC;
        take_io.len = KITS_LIVE_LEN;
        for (i = 0; i < KITS_LIVE_LEN; i++) {   /* (the whole numbers kits_encode takes them as) */
            int x = (int)(live_prev[i] * 32767.0f);
            take_io.s[i] = (int16_t)clamp(x, -32767, 32767);
        }
        if (vibe_store_write("live.bin", &take_io, (int)sizeof take_io) != 0)
            bad = 1;
        else
            live_new = 0;
    }
    {
        int n = pv_tape_keep(&tape_io.h, tape_io.d, PV_TAPE_MAX);
        tape_io.magic = TAPE_MAGIC;
        if (n || tape_kept) {
            if (vibe_store_write("tape.bin", &tape_io, TAPE_HEAD + n) != 0)
                bad = 1;
            else
                tape_kept = n != 0;
        }
    }
    if (bad)
        say_ui("SAVE FAILED");
}
static void now_load(void)               /* at the start, after pk_load: no block has run */
{
    uint32_t i, j;
    int n = vibe_store_read("tape.bin", &tape_io, (int)sizeof tape_io);
    if (n > TAPE_HEAD && tape_io.magic == TAPE_MAGIC && tape_io.h.len == n - TAPE_HEAD)
        tape_kept = pv_tape_bring(&tape_io.h, tape_io.d) == 0;
    if (vibe_store_read("live.bin", &take_io, (int)sizeof take_io) == (int)sizeof take_io
        && take_io.magic == TAKE_MAGIC && take_io.len == KITS_LIVE_LEN) {
        for (i = 0; i < KITS_LIVE_LEN; i++) {   /* (half a step out, so that kits_encode finds the same whole number: */
            int x = take_io.s[i];               /* the take is the one that was saved, bit for bit) */
            live_prev[i] = ((float)x + (x > 0 ? 0.5f : x < 0 ? -0.5f : 0.0f)) * (1.0f / 32767.0f);
        }
        live_have = 1;
        live_carry(0);
    }
    if (vibe_store_read("now.bin", &now_io, (int)sizeof now_io) != (int)sizeof now_io
        || now_io.magic != NOW_MAGIC || now_io.cur >= PV_SCENES)
        return;
    pk_s.cur = now_io.cur;
    memcpy(now_v, now_io.v, sizeof now_v);
    now_wait = 1;
    kit_here(now_io.v);                  /* (its bank may be read later, or be gone) */
    pv_fix(now_io.v);                    /* (a file's numbers: none trusted) */
    for (i = 0; i < P_COUNT; i++)
        pv_val[i] = now_io.v[i];
    pk_dirty = (uint8_t)!as_saved();
    pk_ui.pat = now_io.pat > 99u ? 0 : now_io.pat;
    if (now_io.pat_kept && pk_ui.pat) {
        pk_ui.pat_kept = 1;
        pv_ev_dice(&now_io.d, -1);
    }
    if (now_io.ab) {
        pk_ab.on = 1;
        pk_ab.cur = now_io.ab_cur & 1u;
        for (j = 0; j < 2u; j++) {
            pv_fix(now_io.ab_v[j]);
            memcpy(pk_ab.v[j], now_io.ab_v[j], sizeof pk_ab.v[j]);
            pk_ab.pat[j] = now_io.ab_pat[j] > 99u ? 0 : now_io.ab_pat[j];
            pk_ab.d[j] = now_io.ab_d[j];
        }
    }
    pk_ui.ck_off = now_io.ck_off != 0u;
    if (now_io.plain) {
        pk_ui.plain = 1;
        pv_ev_plain(1);
    }
    pads_fx = now_io.pads_fx != 0u;
    if (now_io.thru) {
        vibe_request(VIBE_REQ_AUDIO_INPUT);
        thru_on = 1;
    }
}

/* the DAW's parameters and the Editor's cards (SDK 8, 9, 15) */
static vibe_param daw_p[NDAW];
static const char *daw_grp[NDAW];
static char daw_txt[NDAW][64], kit_txt[32][13];
static const char *daw_ch[NDAW][32];
static int daw_ki;                       /* which of them is KIT */
static const vibe_card DAW_CARDS[] = {
    {"KIT", 3, 0}, {"PLAY", 3, 0}, {"GHOST", 3, "how often the ghost reaches for what"}, {"DICE", 3, "the pattern the dice make"},
    {"FILL", 3, "a fill by itself"}, {"FEEL", 3, 0}, {"SLICE", 3, 0}, {"TAPE", 3, "REC grabs the last bars"},
};
static void daw_init(void)
{
    int i, j, n;
    for (i = 0; i < NDAW; i++) {
        const pv_pinfo_t *pi = pv_info(DAW[i].p);
        vibe_param *q = &daw_p[i];
        q->id = DAW[i].id;
        q->name = pi->name;
        q->min = (float)pi->lo;
        q->max = (float)pi->hi;
        q->def = (float)pi->def;
        q->unit = pi->kind == PK_PCT ? "%" : pi->kind == PK_BPM ? "BPM" : "";
        q->steps = pi->hi - pi->lo + 1;
        q->choices = 0;
        daw_grp[i] = DAW[i].grp;
        daw_seen[i] = -32768;            /* (the first block tells the DAW every value) */
        if (DAW[i].p == P_KIT) {         /* the kits by name: as many as the bank has */
            const pv_bank_hdr_t *h = (const pv_bank_hdr_t *)(const void *)bank_mem[0];
            daw_ki = i;
            n = h->nkits > 32u ? 32 : (int)h->nkits;
            for (j = 0; j < n; j++) {
                memcpy(kit_txt[j], pv_kit(j)->name, 12);
                kit_txt[j][12] = 0;
                daw_ch[i][j] = kit_txt[j];
            }
            q->max = (float)(n - 1);
            q->steps = n;
            q->choices = daw_ch[i];
        } else if (pi->list && pi->list[0]) {   /* a list: its names ("A|B|C|D") */
            const char *l = pi->list;
            int k = 0, c = 0;
            daw_ch[i][c++] = daw_txt[i];
            while (*l && k < 63 && c < 32) {
                if (*l == '|') {
                    daw_txt[i][k++] = 0;
                    daw_ch[i][c++] = daw_txt[i] + k;
                } else {
                    daw_txt[i][k++] = *l;
                }
                l++;
            }
            daw_txt[i][k] = 0;
            if (c == q->steps)
                q->choices = daw_ch[i];
        }
    }
    vibe_params(daw_p, NDAW);
    vibe_param_groups(daw_grp);
    vibe_editor_cards(DAW_CARDS, (int)(sizeof DAW_CARDS / sizeof DAW_CARDS[0]));
    vibe_editor_accent(0xFF5A1F);
    vibe_editor_tab_color("PLAY", 0xFF5A1F);
    vibe_editor_tab_color("SOUND", 0x5CC8FF);
    for (i = 0; i < NDAW; i++) {
        const pv_pinfo_t *pi = pv_info(DAW[i].p);
        if (daw_p[i].choices)
            vibe_editor_control(i, VIBE_CTL_MENU);
        else if (pi->kind == PK_BI)
            vibe_editor_control(i, VIBE_CTL_BIPOLAR);
    }
    vibe_editor_button("KIT", "PLAY / STOP", ED_PLAY);
    vibe_editor_button("DICE", "NEW DICE", ED_DICE);
    vibe_editor_button("DICE", "UNDO DICE", ED_UNDO);
    vibe_editor_button("DICE", "VARY", ED_VARY);
    vibe_editor_button("GHOST", "KEEP", ED_KEEP);
    vibe_editor_button("PLAY", "RESET", ED_RESET);
    vibe_editor_button("PLAY", "A / B", ED_AB);
}
/* a bank came (a file dropped on it): the KIT parameter's range and names become its kits'. vibe_params is not
 * called again (it would put every value back to its default): the list is ours and the host reads it where it is, so
 * the value the DAW is told is clamped to the new range, and a host that reads the names again shows the new ones */
static void daw_kits(void)
{
    uint32_t a = bank_ack;
    const uint8_t *m;
    const pv_bank_hdr_t *h;
    const pv_kit_t *kt;
    int n, j;
    if (a == daw_bank || a != bank_req)  /* (none since; or another still on its way) */
        return;
    VIBE_ACQUIRE();
    daw_bank = a;
    m = bank_mem[bank_cur];
    h = (const pv_bank_hdr_t *)(const void *)m;
    kt = (const pv_kit_t *)(const void *)((const pv_brk_t *)(const void *)(m + sizeof(pv_bank_hdr_t)) + h->nbreaks);
    n = h->nkits > 32u ? 32 : (int)h->nkits;
    if (n < 1)
        return;
    for (j = 0; j < n; j++) {
        memcpy(kit_txt[j], kt[j].name, 12);
        kit_txt[j][12] = 0;
        daw_ch[daw_ki][j] = kit_txt[j];
    }
    daw_p[daw_ki].max = (float)(n - 1);
    daw_p[daw_ki].steps = n;
}

/* what the control flow does for the audio flow: the scenes into the store, a take into LIVE, the KIT parameter after a
 * bank. From every event as well as every frame drawn: the plugin with its window closed draws none, and still sends
 * the events (its controls, Link's FM-1, MIDI, the DAW) */
static void ctl_jobs(void)
{
    store_job();
    live_job();
    daw_kits();
}

/* the stage's picture (SDK 23; drawn at the end of this file) */
#define STG_W 960
#define STG_H 540
static uint16_t stage_fb[STG_W * STG_H];

/* ======================================================================================== init and events === */
void vibe_on_init(float sample_rate)
{
    uint32_t n;
    int i;
    g_sr = sample_rate > 1000.0f ? sample_rate : 48000.0f;
    for (up_div = 1; g_sr / (float)up_div > 50000.0f && up_div < 8; up_div *= 2)
        ;
    eng_sr = g_sr / (float)up_div;
    if (!bank_put(0, pv_bank_data, pv_bank_size, "PIKOVIBE")) {   /* the nine recorded kits, or (built without them) */
        const char *nm = "MADE IN CODE";                            /* the seven made in code */
        n = kits_build(bank_mem[0], BANK_CAP);
        live_kit[0] = ((const pv_bank_hdr_t *)(const void *)bank_mem[0])->nkits - 1;
        live_brk[0] = ((const pv_bank_hdr_t *)(const void *)bank_mem[0])->nbreaks - 1;
        live_base[0] = ((const pv_brk_t *)(const void *)(bank_mem[0] + sizeof(pv_bank_hdr_t)))[live_brk[0]].ck_off;
        for (i = 0; nm[i]; i++)
            bank_name[0][i] = nm[i];
        (void)n;
    }
    pl_store_in_n = vibe_store_read("scenes.bin", pl_store_in, (int)sizeof pl_store_in);
    pv_init(bank_mem[0], eng_sr);        /* what app_init does, at the host's rate and on this bank */
    scn_init();
    pk_load();
    for (i = 0; i < P_COUNT; i++)
        pv_val[i] = pk_s.scn[pk_s.cur][i];
    now_load();
    pk_k.pad = -1;
    pk_ui.page = PG_PLAY;
    pk_quiet = 0;
    app_ui_init();
    bank_cur = 0;
    vf_mode(VF_ON_HOLD);
    vf_clicks(0);
    vibe_stage(stage_fb, STG_W, STG_H, 0x0B0B0E, VIBE_STAGE_REPLACES);   /* (the stage: a picture and a shortcut, never the only way) */
    daw_init();
    vibe_clock_out(1);                   /* (the SDK's clock at TEMPO; silent while a host leads) */
    {
        static char p[VIBE_MEDIA_PATH];
        int a, b, c;
        if (vibe_media_dropped(p, (int)sizeof p, &a, &b, &c) == 1) {   /* (asks for drops; one waiting: taken) */
            uint64_t bytes = 0;
            int64_t mt = 0;
            if (vibe_media_stat(p, &bytes, &mt) == 1)
                file_start(p, 1, bytes > (uint64_t)FILE_CAP ? (int)FILE_CAP + 1 : (int)bytes);
        }
    }
    vibe_play_keys(0);
    vibe_extras_own(1);                  /* the encoders' pushes come here (knob_push), not as pads 1-4 */
    vibe_label(VB_K1, "SLICE");
    vibe_label(VB_K2, "FEEL");
    vibe_label(VB_K3, "GHOST");
    vibe_label(VB_K4, "FILL");
    vibe_label(VB_K5, "UNLOCK");
    vibe_label(VB_K6, "KEEP");
}

/* a VIBE button, down or up: what the button does (also the stage's buttons, which are these) */
static void vb_button(int b, int down)
{
    int fid;
    if (b >= VB_X1) {                    /* the encoders' pushes: 1-4 (A's and B's have no job) */
        if (down && !help && b < VB_X1 + 4)
            put(Q_PUSH, b - VB_X1, 1, 0);
        return;
    }
    if (down)
        held_vb |= 1u << (b & 31);
    else
        held_vb &= ~(1u << (b & 31));
    if (b == VB_SHIFT) {
        shift = down;
        return;
    }
    if (b == VB_PLAY) {
        play_btn(down);
        return;
    }
    if (b == VB_HOME) {
        if (down)
            help = !help;
        return;
    }
    if (b == VB_STOP) {              /* STOP: stopped; again: every key let go (q_apply's Q_STOP: the audio flow
                                      * knows whether it runs; a pad still held later sends its key up again, which
                                      * does nothing) */
        if (down)
            put(Q_STOP, 0, 1, 0);
        return;
    }
    if (b == VB_F3) {                /* LIVE: the next two bars of the input become the LIVE kit; with SHIFT (OVERDUB)
                                      * they go over the take that plays */
        if (down) {
            vibe_request(VIBE_REQ_AUDIO_INPUT);
            lat_frames = vibe_latency_in() + vibe_latency_out();
            live_dub_req = (uint32_t)(shift != 0);
            live_arm_req = live_arm_req + 1u;
        }
        return;
    }
    if (b == VB_F4) {
        if (down)
            pads_fx = !pads_fx;
        return;
    }
    if (b == VB_F5) {                /* DICE: new dice; with SHIFT (UNDO) the ones before */
        if (down)
            put(shift ? Q_UNDO : Q_DICE, 0, 1, 0);
        return;
    }
    if (b == VB_F6) {                /* THRU: hear the input */
        if (down) {
            vibe_request(VIBE_REQ_AUDIO_INPUT);
            thru_on = !thru_on;
        }
        return;
    }
    if (b == VB_ENTER && shift) {    /* SYNC */
        if (down)
            put(Q_SYNC, 0, 1, 0);
        return;
    }
    if (b == VB_LEFT || b == VB_RIGHT) {   /* the pages, round */
        if (down) {
            int i, at = 0, pg = pk_ui.page;
            for (i = 0; i < 6; i++)
                if (TAB_PG[i] == pg)
                    at = i;
            at = (at + (b == VB_LEFT ? 5 : 1)) % 6;
            put(Q_PAGE, 0, 1, TAB_PG[at]);
        }
        return;
    }
    fid = fm1_button(b);
    if (fid >= 0)
        put(Q_BTN, fid, down, 0);
}

static void stage_ev(const vibe_event *e);

void vibe_on_event(const vibe_event *e)
{
    int fid = -1;
    if (pv_ui.run)
        played = 1;                      /* (here too: no picture is drawn in a closed window) */
    ctl_jobs();
    if (e->type == VIBE_EV_MEDIA) {      /* a source came: look again; something is ready: read on (no draw needed) */
        if (e->id == VIBE_MEDIA_EV_SOURCES && e->down)
            med_state = 0;
        if (e->id == VIBE_MEDIA_EV_DROPPED)
            files_poll();
        media_scan();
        file_job();
        return;
    }
    if (e->type == VIBE_EV_SAVE) {       /* the host keeps our state now: the scenes as saved, and all as it stands */
        store_job();
        now_save();
        return;
    }
    if ((e->type >= VIBE_EV_PAD && e->type <= VIBE_EV_ENCODER) || e->type == VIBE_EV_TOUCH || e->type == VIBE_EV_EDITOR
        || (e->type == VIBE_EV_STAGE && (e->id == VIBE_STAGE_DOWN || e->id == VIBE_STAGE_WHEEL)))
        now_wait = 0;                    /* (a hand on it: what it sets is meant for the bank that plays) */
    if (help && e->type == VIBE_EV_BUTTON && e->down && (e->id == VB_HOME || e->id == VB_RETURN)) {
        help = 0;
        return;
    }
    {
        int r = vf_event(e, &fid);
        if (r == VF_PRESS && fid >= 100 && fid < 107)     /* a tab, by FOCUS */
            page_tab(TAB_PG[fid - 100]);
        if (r != VF_NO)
            return;
    }
    switch (e->type) {
    case VIBE_EV_BUTTON:
        vb_button(e->id, e->down);
        return;
    case VIBE_EV_ENCODER: {
        static const int8_t ROLE[VE_COUNT] = {EN_K1, EN_K2, EN_K3, EN_K4, EN_ALGO, EN_PRESET, EN_SELECT};
        int st;
        if (e->id >= VE_COUNT)
            return;
        enc_acc[e->id] += e->value;
        st = (int)enc_acc[e->id];
        if (st) {
            enc_acc[e->id] -= (float)st;
            put(Q_ENC, ROLE[e->id], 0, st);
        }
        return;
    }
    case VIBE_EV_PAD:
        if (e->id < 16)
            hold(&pad_holds[e->id], pad_what(e->id), e->down, e->value);
        return;
    case VIBE_EV_KEY:
        if (e->id < 25)
            hold(&key_holds[e->id], key_what(e->id), e->down, e->value);
        return;
    case VIBE_EV_MIDI:                   /* as the FM-1 takes it: notes 36-51 the slices, 60-70 the effect keys */
        put(Q_MIDI, 0, 0, (int32_t)((uint32_t)(e->midi[0] >> 4) | (uint32_t)e->midi[0] << 8 | (uint32_t)e->midi[1] << 16
                                    | (uint32_t)e->midi[2] << 24));
        return;
    case VIBE_EV_TRANSPORT:              /* the DAW or a MIDI clock: its tempo, its start and stop */
        if (e->id == VIBE_TRANSPORT_TEMPO && e->value >= 60.0f && e->value <= 300.0f)
            put(Q_TEMPO, 0, 1, (int32_t)(e->value + 0.5f));
        else if (e->id == VIBE_TRANSPORT_PLAY)
            put(Q_RUN, 0, 1, e->down ? 1 : 0);
        return;
    case VIBE_EV_CLOCK:                  /* CLK IN: a pulse; the time since the one before (0: the first) */
        if (e->value > 0.0f && e->value < 4.0f)
            put(Q_CLK, 0, 1, (int32_t)(e->value * 1.0e6f + 0.5f));
        return;
    case VIBE_EV_PEDAL:                  /* the foot: FILL while it is down */
        if (e->id == VIBE_PEDAL_SWITCH)
            put(Q_BTN, B_ARP, e->down, 0);
        return;
    case VIBE_EV_TOUCH:
        if (help && e->id != VIBE_TOUCH_UP) {   /* 2.6.1: a tap closes the controls (it played what lies under them) */
            if (e->id == VIBE_TOUCH_DOWN)
                help = 0, touch_kind = 9;
            return;
        }
        touch_at(VIBE_TOUCH_X(e), VIBE_TOUCH_Y(e), e->id != VIBE_TOUCH_UP);
        return;
    case VIBE_EV_STAGE:
        stage_ev(e);
        return;
    case VIBE_EV_PARAM:                  /* the DAW moved one (the value is the host's already) */
        if (e->id < NDAW)
            put(Q_PARAM, e->id, 1, (int32_t)(e->value + (e->value < 0.0f ? -0.5f : 0.5f)));
        return;
    case VIBE_EV_EDITOR:                 /* a button on an Editor card: what that control does */
        if (e->id == ED_PLAY)
            put(Q_BTN, B_PLAY, 1, 0), put(Q_BTN, B_PLAY, 0, 0);
        else if (e->id == ED_DICE)
            put(Q_DICE, 0, 1, 0);
        else if (e->id == ED_KEEP)
            put(Q_BTN, B_SEQ, 1, 0), put(Q_BTN, B_SEQ, 0, 0);
        else if (e->id == ED_RESET)
            put(Q_RESET, 0, 1, 0);
        else if (e->id == ED_UNDO)
            put(Q_UNDO, 0, 1, 0);
        else if (e->id == ED_VARY)
            put(Q_VARY, 0, 1, 0);
        else if (e->id == ED_AB)
            put(Q_AB, 0, 1, 0);
        return;
    case VIBE_EV_MEDIA:
        return;
    default:
        return;
    }
}

/* ======================================================================================== the pages === */
#define BG 0x0B0B0E
#define CELL 0x17171C
#define LINE 0x2A2A33
#define DIM 0x6E6E7A
#define TEXT 0xECECEF
#define PINK 0xFF3D7F
#define AMBER 0xFFB846
#define CYAN 0x3FD0E8
#define WAVEC 0x22688C
#define GREEN 0x4FD06B
#define RED 0xFF5046
#define ORANGE 0xFF5A1F

static void txt_val(char *o, int id, int v)
{
    pk_txt t;
    int i;
    pk_val_text(&t, id, v);
    for (i = 0; i < 23 && t.t[i]; i++)
        o[i] = t.t[i];
    o[i] = 0;
}

static void draw_head(uint32_t now, int pg)
{
    char b[48];
    int kit = pv_val[P_KIT], sect = pv_val[P_SECT], nsec = pv_kit(kit)->nsec, i, x;
    int msg = pk_ui.msg_until && (int32_t)(now - pk_ui.msg_until) < 0, beat = pv_ui.run && pv_ui.beat;
    vg_rect(0, 0, 480, HEAD_H, BG);
    vg_rect(0, HEAD_H - 3, 480, 3, PG_COL[pg]);
    if (msg) {
        x = 10 + vg_text(pk_ui.msg[0], 10, 7, VG_BIG, TEXT, VG_LEFT);
        vg_text(pk_ui.msg[1], x + 8, 11, VG_MED, PG_COL[pg], VG_LEFT);
    } else if (load_msg[0] && (int32_t)(now - load_msg_t) < 0) {
        vg_text(load_msg, 10, 9, VG_MED, AMBER, VG_LEFT);
    } else {
        vg_text("PIKOVIBE", 10, 7, VG_BIG, ORANGE, VG_LEFT);
        vg_itoa(kit + 1, b);
        x = 128 + vg_text(b, 128, 11, VG_MED, DIM, VG_LEFT);
        x += 6 + vg_text(pv_kit(kit)->name, x + 6, 11, VG_MED, TEXT, VG_LEFT);
        for (i = 0; i < nsec && i < 4; i++) {
            char l[2] = {(char)('A' + i), 0};
            int on = i == sect && !pv_ui.fill;
            if (on)
                vg_round(x + 10 + i * 18, 8, 16, 20, 4, PG_COL[pg]);
            vg_text(l, x + 18 + i * 18, 11, VG_BOLD, on ? 0x000000 : DIM, VG_CENTER);
        }
        if (pv_ui.fill)
            vg_text("FILL", x + 14 + i * 18, 11, VG_BOLD, PINK, VG_LEFT);
    }
    vg_itoa(pv_val[P_TEMPO], b);
    vg_text(b, 404, 6, VG_BIG, TEXT, VG_RIGHT);
    vg_text("BPM", 408, 13, VG_SMALL, DIM, VG_LEFT);
    vg_circle(440, 17, 5, beat ? GREEN : pv_ui.run ? 0x1E5430 : LINE);
    b[0] = 'S';
    vg_itoa(pk_s.cur + 1, b + 1);
    if (pk_dirty) {
        int n = 0;
        while (b[n])
            n++;
        b[n] = '*';
        b[n + 1] = 0;
    }
    vg_text(b, 472, 11, VG_BOLD, pk_dirty ? TEXT : DIM, VG_RIGHT);
}

static void draw_tabs(int pg, int key)
{
    int i, w = 480 / 7;
    vg_rect(0, TAB_Y - 4, 480, TAB_H + 4, BG);
    if (key >= 0) {                      /* a black key held: its effect, and what it does */
        int fx = pk_key_fx(key);
        int x = 10 + vg_text(pv_fx[fx].name, 10, TAB_Y + 4, VG_BIG, AMBER, VG_LEFT);
        vg_text(pv_fx[fx].what, x + 10, TAB_Y + 9, VG_SMALL, DIM, VG_LEFT);
        return;
    }
    for (i = 0; i < 7; i++) {
        int at = TAB_PG[i] == pg, x = i * w;
        vg_round(x + 3, TAB_Y + 1, w - 6, TAB_H - 2, 5, at ? PG_COL[TAB_PG[i]] : CELL);
        vg_text(pv_page_name[TAB_PG[i]], x + w / 2, TAB_Y + 7, VG_BOLD, at ? 0x000000 : DIM, VG_CENTER);
        vf_button(100 + i, x + 3, TAB_Y + 1, w - 6, TAB_H - 2);
    }
}

/* (2.7.3) KIT stands on LIVE and there is no take: a flat line and silence, so the wave says what fills it */
static int live_empty(void) { return !live_have && cap_state == LV_IDLE && pv_val[P_KIT] == live_kit[bank_cur & 1u] && !offer(); }
static void draw_wave(void)
{
    const pv_brk_t *b = pv_break(pv_ui.brk);
    int sl = pv_ui.slice, head = sl >= 0 ? (int)((uint32_t)pv_ui.head * 480u >> 16) : -1;
    int base = pv_ui.run ? (int)((uint32_t)pv_ui.base * 480u >> 16) : -1;
    int start = clamp(pv_val[P_START], 1, 16) - 1, len = clamp(pv_val[P_LENGTH], 1, 16);
    int key = pv_ui.key_slice, gh = pv_ui.ghost_slice, s, x, mid = WAVE_Y + WAVE_H / 2;
    vg_rect(0, WAVE_Y, 480, WAVE_H, BG);
    for (s = 0; s < 16; s++) {
        int x0 = s * 30, in = ((s + 16 - start) & 15) < len, kind = s != sl ? 0 : key == s ? 3 : gh == s ? 2 : 1;
        uint32_t col = !in ? LINE : kind == 3 ? TEXT : kind == 2 ? PINK : kind == 1 ? CYAN : WAVEC;
        char nb[4];
        if (kind)
            vg_rect(x0, WAVE_Y, 30, WAVE_H, kind == 3 ? 0x2A2A30 : kind == 2 ? 0x30121E : 0x0E2A30);
        for (x = 0; x < 30; x += 2) {
            int c = (x0 + x) / 4, hh;
            if (b->beats == 4)
                c = c * 2 % PV_ENV_N;
            hh = 1 + ((int)b->env[c < PV_ENV_N ? c : PV_ENV_N - 1] * 44 >> 8);
            vg_rect(x0 + x, mid - hh, 2, 2 * hh, col);
        }
        vg_rect(x0, WAVE_Y, 1, 6, LINE);
        vg_rect(x0, WAVE_Y + WAVE_H - 6, 1, 6, LINE);
        vg_itoa(s + 1, nb);
        vg_text(nb, x0 + 15, WAVE_Y + 2, VG_SMALL, kind ? TEXT : 0x44444E, VG_CENTER);
    }
    if (base >= 0)
        vg_rect(base, WAVE_Y, 1, WAVE_H, 0x8A8A96);
    if (head >= 0) {
        vg_rect(head - 1, WAVE_Y, 4, WAVE_H, 0x000000);
        vg_rect(head, WAVE_Y, 2, WAVE_H, 0xFFFFFF);
    }
    if (live_empty()) {
        vg_rect_a(60, mid - 26, 360, 52, 0x000000, 0.8f);
        vg_text("NOTHING IN IT YET", 240, mid - 23, VG_MED, TEXT, VG_CENTER);
        vg_text("F3 RECORDS TWO BARS OF IN 1", 240, mid + 2, VG_MED, AMBER, VG_CENTER);
    }
}

/* the first screen's PLAY, on the wave (offer) */
static void draw_offer(int x, int y, int w, int h, int big)
{
    int f = big ? VG_BIG | VG_X2 : VG_BIG, fh = vg_font_height(f), t = fh * 5 / 14, x0, y0;
    float cy;
    x0 = x + (w - vg_text_width("PLAY THE BREAK", f) - 3 * t) / 2;
    y0 = big ? y + 8 : y + (h - fh) / 2;
    cy = (float)y0 + (float)fh * 0.5f;
    vg_round(x - 3, y - 3, w + 6, h + 6, big ? 15 : 11, BG);
    vg_round(x, y, w, h, big ? 12 : 8, vg_mix(0x1F8F45, GREEN, breath()));
    vg_tri((float)x0, cy - (float)t, (float)x0, cy + (float)t, (float)x0 + (float)t * 1.7f, cy, 0x000000);
    vg_text("PLAY THE BREAK", x0 + 3 * t, y0, f, 0x000000, VG_LEFT);
    if (big)
        vg_text("click, or press SPACE", x + w / 2, y + h - vg_font_height(VG_BIG) - 8, VG_BIG, 0x000000, VG_CENTER);
}

static void draw_steps(void)
{
    int cur = pv_ui.run ? (int)(pv_ui.step & 15u) : -1, lock = pv_ui.keep, i;
    vg_rect(0, STEP_Y, 480, 14, BG);
    for (i = 0; i < 16; i++) {
        int k = pk_ui.st_kind[i], on = i == cur, x = i * 30, y = on ? STEP_Y + 1 : STEP_Y + 3, hh = on ? 11 : 7, r = k >> 6, j;
        uint32_t col = (k & 2) ? (on ? TEXT : 0x8A8A96) : (k & 1) ? (on ? PINK : 0x78304A)
                     : on ? (lock ? GREEN : CYAN) : lock ? 0x1E5430 : LINE;
        if (k & 32)
            vg_rect(x + 2, STEP_Y + 6, 26, 1, col);
        else
            vg_rect(x + 2, y, 26, hh, col);
        for (j = 1; j <= r; j++)
            vg_rect(x + 2 + 26 * j / (r + 1), y, 1, hh, 0x000000);
        if (k & 16)
            vg_rect(x + 13, STEP_Y + 4, 4, 4, AMBER);
        if (k & 12)
            vg_rect(x + 2, STEP_Y + 12, 26, 2, (k & 8) ? TEXT : PINK);
    }
}

/* app.c's picture of an effect, on a key whose effect sounds: dark ink on the key's light */
static uint32_t ic_fill;
static int32_t ic_top;                   /* (nothing above it: the key's name is there) */
static int ic_clip(int32_t *y, int32_t *h)
{
    if (*y < ic_top) {
        *h -= ic_top - *y;
        *y = ic_top;
    }
    return *h > 0;
}
static void ic_bright(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)   /* ... or its own colours, unlit */
{
    if (!ic_clip(&y, &h))
        return;
    vg_rect(x, y, w, h, c == C_BLACK ? ic_fill : ((uint32_t)(c >> 11) * 255u / 31u) << 16 | ((uint32_t)(c >> 5 & 63u) * 255u / 63u) << 8 |
            (uint32_t)(c & 31u) * 255u / 31u);
}
static void ic_ink(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    uint32_t lum = (uint32_t)(c >> 11) * 2u + (uint32_t)(c >> 5 & 63u) + (uint32_t)(c & 31u);
    if (!ic_clip(&y, &h))
        return;
    vg_rect(x, y, w, h, c == C_BLACK ? ic_fill : lum > 70u ? 0x000000u : 0x6A6A6Au);
}

static void draw_fx(void)
{
    uint32_t on = pv_ui.pads_on, gh = pv_ui.pads_ghost, la = pk_locked(), pa = pk_parted(), mine = (uint32_t)pk_k.pads | pk_ui.pads_midi;
    int p;
    vg_rect(0, FX_Y, 480, FX_H, BG);
    for (p = 0; p < PV_NKEYS; p++) {
        int fx = pk_key_fx(p), x = p * 480 / PV_NKEYS, w = 480 / PV_NKEYS - 3;
        int m = (int)(mine >> p & 1u), g = (int)(gh >> p & 1u), l = (int)(la >> p & 1u), part = (int)(pa >> p & 1u), lit;
        const char *nm = pv_fx[fx].name;
        uint32_t fill = m ? TEXT : g ? PINK : AMBER;
        if (part && (on >> p & 1u))
            l = 1;
        lit = m || g || l;
        vg_round(x + 1, FX_Y, w, FX_H, 4, lit ? fill : CELL);
        if (!lit && part)
            vg_frame(x + 1, FX_Y, w, FX_H, 1, AMBER);
        if (vg_text_width(nm, VG_SMALL) > w - 2)
            nm = pv_fx[fx].tag;
        vg_text(nm, x + 1 + w / 2, FX_Y + 4, VG_SMALL, lit ? 0x000000 : part ? AMBER : TEXT, VG_CENTER);
        if (on >> p & 1u) {                      /* it sounds: its picture, moving with the music */
            uint32_t bt = pk_beat8(pl_now);
            ic_fill = lit ? fill : CELL;
            ic_top = FX_Y + 16;
            pk_icon(lit ? ic_ink : ic_bright, x + 3, FX_Y + 13, 1, fx, (int)(bt >> 8 & 255u), bt >> 16, pv_ui.head, pl_now / 40u);
        } else {
            vg_text(pv_fx[fx].group, x + 1 + w / 2, FX_Y + 19, VG_SMALL, lit ? 0x303030 : DIM, VG_CENTER);
        }
        if ((l || part) && (m || g))
            vg_rect(x + 1, FX_Y + FX_H - 3, w, 3, AMBER);
    }
}

static void draw_vals(uint32_t now, int pg, int key)
{
    int lock = pg == PG_KEY ? pv_lock_get(pv_val, key) : 0, i, beat = 0;
    int beats = pg == PG_KEY ? pv_lock_beats(key, &beat) : 0;
    vg_rect(0, VAL_Y, 480, VAL_H, BG);
    for (i = 0; i < 4; i++) {
        int id = pk_slot_id(pg == PG_KEY ? key : -1, i), x = i * 120, lit = pk_ui.lit_t[i] && now - pk_ui.lit_t[i] < 700u;
        char t[24];
        const pv_pinfo_t *p;
        int v;
        vg_round(x + 3, VAL_Y, 114, VAL_H, 5, CELL);
        if (id < 0)
            continue;
        if (id == P_LOCKS) {
            static const char *const LV[] = {"OFF", "25%", "50%", "75%", "ON"};
            vg_text("LOCK", x + 10, VAL_Y + 3, VG_SMALL, DIM, VG_LEFT);
            vg_text(LV[clamp(lock, 0, 4)], x + 10, VAL_Y + 17, VG_BIG, lock ? AMBER : lit ? TEXT : CYAN, VG_LEFT);
            if (lock > 0 && lock < PV_LOCK_ON) {
                int bb;
                for (bb = 0; bb < PV_LOCK_BEATS; bb++) {
                    int in = beats >> bb & 1, at = bb == beat;
                    vg_rect(x + 10 + bb * 96 / PV_LOCK_BEATS, at ? VAL_Y + 40 : VAL_Y + 42, 96 / PV_LOCK_BEATS - 2, at ? 5 : 3,
                            in ? AMBER : at ? 0x8A8A96 : LINE);
                }
            } else {
                vg_rect(x + 10, VAL_Y + 42, 96, 2, lock ? AMBER : LINE);
            }
            vibe_led_ring(VE_1 + i, (float)lock / (float)PV_LOCK_ON, 0);
            vibe_link_encoder(VE_1 + i, "LOCK", LV[clamp(lock, 0, 4)]);
            vf_encoder(VE_1 + i, x + 3, VAL_Y, 114, VAL_H);
            continue;
        }
        p = pv_info(id);
        v = pv_val[id];
        txt_val(t, id, v);
        vg_text(p->name, x + 10, VAL_Y + 3, VG_SMALL, DIM, VG_LEFT);
        vg_text(t, x + 10, VAL_Y + 17, vg_text_width(t, VG_BIG) > 100 ? VG_MED : VG_BIG, lit ? TEXT : CYAN, VG_LEFT);
        vg_rect(x + 10, VAL_Y + 42, 96, 2, LINE);
        if (p->kind == PK_BI || p->kind == PK_ST) {
            int w = v * 48 / (p->hi > 0 ? p->hi : 1);
            vg_rect(w < 0 ? x + 58 + w : x + 58, VAL_Y + 41, w < 0 ? -w : w, 4, AMBER);
            vg_rect(x + 58, VAL_Y + 39, 1, 7, 0x8A8A96);
            vibe_led_ring(VE_1 + i, (float)(v - p->lo) / (float)(p->hi - p->lo), 1);
        } else if (p->hi > p->lo) {
            vg_rect(x + 10, VAL_Y + 41, (v - p->lo) * 96 / (p->hi - p->lo), 4, AMBER);
            vibe_led_ring(VE_1 + i, (float)(v - p->lo) / (float)(p->hi - p->lo), 0);
        }
        vibe_link_encoder(VE_1 + i, p->name, t);
        vf_encoder(VE_1 + i, x + 3, VAL_Y, 114, VAL_H);
    }
}

static void draw_caps(void)
{
    static const char *const CAP[6] = {"TAPE", "A/B SAVE", "LIVE", "PADS", "DICE", "THRU"};
    char sub[6][16] = {{0}};
    uint32_t lit = 0;
    int i, st = (int)cap_state;
    int tape = pv_ui.tape;
    /* what each soft key says under its name */
    {
        const char *t = tape == PV_TAPE_EMPTY ? "PAGE" : tape == PV_TAPE_WAIT ? "ARMED" : tape == PV_TAPE_ADD ? "LAYER"
                      : pv_ui.tape_rest ? "AT REST" : "LOOP";
        for (i = 0; t[i]; i++) sub[0][i] = t[i];
    }
    {
        const char *t = !pk_ab.on ? "TAP  HOLD" : pk_ab.cur ? "B PLAYS" : "A PLAYS";   /* (each word under its own half) */
        for (i = 0; t[i]; i++) sub[1][i] = t[i];
    }
    {
        const char *t = st == LV_ARMED ? "ARMED" : st == LV_REC ? "REC" : cap_seen != cap_done ? "..." : "2 BARS IN";
        for (i = 0; t[i]; i++) sub[2][i] = t[i];
    }
    {
        const char *t = pads_fx ? "EFFECTS" : "SLICES";
        for (i = 0; t[i]; i++) sub[3][i] = t[i];
    }
    {
        const char *t = pv_val[P_PATTERN] ? "KEPT" : shift ? "UNDO" : "ROLL";
        for (i = 0; t[i]; i++) sub[4][i] = t[i];
    }
    {
        const char *t = thru_on ? "ON" : "OFF";
        for (i = 0; t[i]; i++) sub[5][i] = t[i];
    }
    if (pk_ui.page == PG_TAPE || tape != PV_TAPE_EMPTY) lit |= 1;
    if (pk_dirty) lit |= 2;
    if (st != LV_IDLE) lit |= 4;
    if (pads_fx) lit |= 8;
    if (thru_on) lit |= 32;
    vg_rect(0, CAP_Y - 2, 480, 320 - CAP_Y + 2, BG);
    for (i = 0; i < 6; i++) {
        int x = i * 80, on = (int)(lit >> i & 1u);
        uint32_t c = i == 2 && st == LV_REC ? RED : i == 2 && on ? AMBER : on ? TEXT : CELL;
        vg_round(x + 3, CAP_Y, 74, 34, 5, c);
        vg_text(CAP[i], x + 40, CAP_Y + 2, VG_BOLD, on ? 0x000000 : TEXT, VG_CENTER);
        vg_text(sub[i], x + 40, CAP_Y + 17, VG_SMALL, on ? 0x202020 : DIM, VG_CENTER);
        vibe_label(VB_F1 + i, CAP[i]);
        vf_key(VB_F1 + i, x + 3, CAP_Y, 74, 34);
    }
    if (st == LV_REC && cap_len) {       /* how far the take is */
        int w = (int)((uint64_t)cap_pos * 74u / cap_len);
        vg_rect(163, CAP_Y + 30, w, 3, 0xFFFFFF);
    }
    if (in_seen) {                       /* the input's level, beside LIVE and THRU */
        int lv = (int)(in_level > 1000u ? 1000u : in_level) * 30 / 1000;
        vg_rect(237 - 2, CAP_Y + 32 - lv, 2, lv, in_level > 900u ? RED : GREEN);
    }
}

#define TAPE_DIM 0x8A7430               /* the tape's yellow, at rest */
static void draw_tape_line(void)
{
    int st = pv_ui.tape;
    if (st >= PV_TAPE_PLAY) {
        int pos = (int)((uint32_t)pv_ui.tape_pos * 480u >> 16);
        vg_rect(0, HEAD_H - 3, pos, 3, st == PV_TAPE_ADD ? RED : pv_ui.tape_rest ? TAPE_DIM : 0xFFD23F);
    }
}

static void lights(void)
{
    static const uint8_t VB_OF[NB] = {VB_K5, VB_ENTER, VB_K2, VB_K3, VB_K1, VB_F1, VB_RETURN, VB_F2, VB_K4, VB_K6, VB_PLAY, VB_REC, VB_OCT_DOWN, VB_OCT_UP};
    uint32_t lit = pl_lit_b, mid = pl_mid_b, i;
    int sl = pv_ui.slice, bs = pv_ui.base_slice, start = clamp(pv_val[P_START], 1, 16) - 1, len = clamp(pv_val[P_LENGTH], 1, 16);
    for (i = 0; i < NB; i++) {
        uint32_t c = i == B_PLAY ? GREEN : i == B_REC ? RED : i == B_ARP ? PINK : i == B_SEQ ? GREEN : i == B_FX ? AMBER
                   : i == B_EDIT ? PG_COL[PG_SLICE] : i == B_ENV ? PG_COL[PG_FEEL] : i == B_LFO ? PG_COL[PG_GHOST]
                   : i == B_GLO ? PG_COL[PG_TAPE] : i == B_SAVE ? AMBER : 0xFFFFFF;   /* coloured: a lit white key hides its caption */
        float lv = (lit >> i & 1u) ? 1.0f : (mid >> i & 1u) ? 0.5f : 0.08f;
        if (i == B_PLAY && pv_ui.run)
            lv = pv_ui.beat ? 1.0f : 0.45f;
        else if (first_play())           /* (before the first PLAY only PLAY calls: the page's light waits) */
            lv = i == B_PLAY ? 0.25f + 0.75f * breath() : i == B_HOME ? 0.08f : lv;
        vibe_led_button(VB_OF[i], c, lv);
    }
    vibe_led_button(VB_F3, cap_state == LV_REC ? RED : AMBER, cap_state != LV_IDLE ? 1.0f : 0.08f);
    vibe_led_button(VB_F6, GREEN, thru_on ? 1.0f : 0.08f);
    if (shift || pads_fx) {              /* the effect keys, FILL, the sections */
        uint32_t on = pv_ui.pads_on, gh = pv_ui.pads_ghost, la = pk_locked() | pk_parted(), mine = (uint32_t)pk_k.pads | pk_ui.pads_midi;
        for (i = 0; i < 16u; i++) {
            if (i < PV_NKEYS) {
                int o = (int)(on >> i & 1u);
                vibe_led_pad((int)i, (mine >> i & 1u) ? 0xFFFFFF : (gh >> i & 1u) ? PINK : (la >> i & 1u) ? AMBER : 0xFF7A3F,
                             o ? 1.0f : 0.12f);
            } else if (i == 11) {
                vibe_led_pad(11, PINK, pv_ui.fill ? 1.0f : 0.15f);
            } else {
                int s = (int)i - 12, n = pv_kit(pv_val[P_KIT])->nsec;
                vibe_led_pad((int)i, CYAN, s >= n ? 0.0f : s == pv_val[P_SECT] ? 1.0f : 0.15f);
            }
        }
    } else {                             /* the slices: the one that sounds, the break under it, the loop */
        for (i = 0; i < 16u; i++) {
            int in = ((int)(i + 16u - (uint32_t)start) & 15) < len;
            uint32_t c = CYAN;
            float lv = in ? 0.1f : 0.0f;
            if ((int)i == sl) {
                c = pv_ui.key_slice == sl ? 0xFFFFFF : pv_ui.ghost_slice == sl ? PINK : CYAN;
                lv = 1.0f;
            } else if (pv_ui.run && (int)i == bs) {
                c = AMBER;
                lv = 0.4f;
            }
            vibe_led_pad((int)i, c, lv);
        }
    }
}

/* ---- the FM-1's own screen, for an FM-1 under VIBE FM Link 0.4 (SDK 25): app.c's bands, drawn as the FM-1 draws
 * them from what the audio flow left, each only when it changed. The head is drawn here as app.c draws it, but
 * without clearing the message's time, which the audio flow writes ---- */
static uint32_t lk_hhead;
static uint8_t lk_all = 1;
static void lk_head(uint32_t now, int all)
{
    int msg = pk_ui.msg_until && (int32_t)(now - pk_ui.msg_until) < 0, beat = pv_ui.run && pv_ui.beat;
    int fx = msg ? -2 : pk_head_fx();
    uint32_t h = PK_H0, bt = pk_beat8(now), f = now / 40u;
    pk_txt t;
    h = pk_h(h, (uint32_t)msg);
    h = pk_h(h, (uint32_t)(fx + 2));
    if (fx > -2)                         /* a picture that moves: a frame at a time */
        h = pk_h(pk_h(pk_h(h, f), bt >> 11 & 31u), (uint32_t)pv_ui.head >> 9);
    h = pk_h(h, pv_ui.plain);
    if (msg)
        h = pk_hs(pk_hs(h, pk_ui.msg[0]), pk_ui.msg[1]);
    h = pk_h(h, (uint32_t)pv_val[P_TEMPO]);
    h = pk_h(h, (uint32_t)(pv_ui.run + 2 * beat));
    if (!all && h == lk_hhead)
        return;
    lk_hhead = h;
    cv_begin(240, 28, C_BLACK);
    if (msg) {
        int32_t x = cv_text(6, 5, &FONT_B, pk_ui.msg[0], C_WHITE);
        cv_text(x + 7, 5, &FONT_B, pk_ui.msg[1], C_HI);
    } else {
        if (fx > -2) {
            pk_icon(cv_rect, 4, 3, 1, fx, (int)(bt >> 8 & 255u), bt >> 16, pv_ui.head, f);
            cv_text(46, 5, &FONT_B, fx < 0 ? "FILL" : pv_fx[fx].name, fx < 0 ? PK_PINK : C_WHITE);
        } else {
            cv_text(6, 5, &FONT_B, pv_ui.plain ? "PLAIN" : APP_NAME, pv_ui.plain ? C_GRAY : C_WHITE);
        }
        pk_t0(&t);
        pk_ti(&t, pv_val[P_TEMPO]);
        pk_ts(&t, " BPM");
        cv_text(222 - text_w(&FONT_B, t.t), 5, &FONT_B, t.t, C_HI);
    }
    cv_rect(228, 9, 8, 8, beat ? PK_GREEN : pv_ui.run ? PK_GREEN_DIM : C_LINE);   /* the beat */
    cv_rect(0, 27, 240, 1, C_LINE);
    cv_blit(0, 0);
}
static void link_draw(uint32_t now)
{
    int all = lk_all;
    lk_all = 0;
    if (all)
        lcd_fill(0, 0, 240, 240, C_BLACK);
    pk_draw_wave(now, all);
    pk_draw_steps(all);
    pk_draw_pads(all);
    lk_head(now, all);
    pk_draw_tabs(all);
    pk_draw_knobs(now, all);
    pk_draw_tape(all);
    pk_draw_status(now, all);
    if (lk_dirty) {                      /* (the host sends the rows that changed) */
        lk_dirty = 0;
        vibe_link_screen(lk_px);
    }
}

static const char *const HELP_ROWS[] = {   /* two columns of 11 (vg_controls shows 22 rows, no more): a "what" of up to
                                            * 119 pixels fits (about 20 characters) */
    "PADS", "play slices 1-16",
    "SHIFT+PADS", "fx 1-11, FILL, A-D",
    "KEYS", "white slice, black fx",
    "SCREEN", "tap slices, fx, tabs",
    "ENC 1-4", "values; push: reset",
    "fx + ENC", "its settings, 4 LOCK",
    "DATA", "tempo; fx held: pick",
    "A / B", "kit / scene",
    "OCT - / +", "groove A-D",
    "K1 K2 K3 F1", "slice feel ghost tape",
    "K4", "FILL while held",
    "K5 / K6", "unlock all / KEEP",
    "K3 K5 K6 held", "VARY PLAIN 4-8-2",
    "ENTER", "tap; SHIFT: SYNC",
    "PLAY / STOP", "start / stop, let go",
    "REC", "tape; hold: wipe",
    "RETURN", "PLAY; hold: reset",
    "F2", "A/B; hold: save",
    "F3 / SHIFT+F3", "LIVE kit / overdub",
    "F4 / F6", "pads mode / THRU in",
    "F5 / SHIFT+F5", "dice / UNDO dice",
    "DROP", ".pvb bank, WAV loop",
};

void vibe_on_draw(uint16_t *fb)
{
    uint32_t now = aud_ms;
    int key = pk_k.pad, pg = pk_page_for(key);
    ctl_jobs();
    files_poll();
    media_scan();
    file_job();
    link_draw(now);
    if (pv_ui.run)
        played = 1;
    breath_tick(now);
    vg_begin(fb);
    lights();
    if (help) {
        vg_controls("PIKOVIBE", HELP_ROWS, (int)(sizeof HELP_ROWS / sizeof HELP_ROWS[0] / 2));
        return;
    }
    vg_clear(BG);
    vf_begin();
    draw_head(now, pg);
    draw_tape_line();
    draw_tabs(pg, key);
    draw_wave();
    if (offer())
        draw_offer(OF_X, OF_Y, OF_W, OF_H, 0);
    draw_steps();
    draw_fx();
    draw_vals(now, pg, key);
    draw_caps();
    vf_end(0xFFFFFF);
    vibe_link_page(pv_page_name[pg]);
}

/* ======================================================================================== the stage === */
/* SDK 23: a second, bigger picture (960 x 540) for the Playground and the plugin, in the device's place
 * (VIBE_STAGE_REPLACES): the sixteen scenes by name (2.7), the groove in full width, the eleven effect keys with their
 * pictures, the kit, the grooves, the values and the buttons, to click, drag, scroll and touch. Every element on it is one of the VIBE's own controls and says
 * which; what it sends is what that control sends (vb_button, hold, the encoders), and the display and the controls do
 * everything without it. Drawn in the drawing flow, from what the screen reads. */
#define S_X0 16
#define S_W 928
#define SH_Y 6                           /* the header: the kit, the grooves, FILL, the tempo */
#define SK_X 230
#define SK_W 296
#define SG_X 546
#define SG_W 44
#define SF_X (SG_X + 4 * (SG_W + 6))
#define SF_W 78
#define ST_X 836
#define SC_Y 70                          /* the scenes */
#define SC_H 28
#define SC_W (S_W / PV_SCENES)
#define SW_Y 118                         /* the groove */
#define SW_H 172
#define SS_Y 296                         /* the steps */
#define SX_Y 322                         /* the effect keys */
#define SX_H 90
#define SP_W 26                          /* ... and in their lower corners the arrows to the next effect and the one before */
#define SP_H 22
#define SB_Y 432                         /* the tabs, the values; the buttons */
#define SB_H 36
#define SB_W 79
#define SV_Y 474
#define SV_H 62
#define SV_W 119
#define SO_W 400                         /* the first PLAY, on the groove */
#define SO_H 104
#define SO_X (STG_W / 2 - SO_W / 2)
#define SO_Y (SW_Y + SW_H / 2 - SO_H / 2)
#define SBT_N 10
#define SBT_X 504
#define SBT_W 84
#define SBT_H 50
#define SBT_AX(i) (SBT_X + (i) % 5 * (SBT_W + 5))
#define SBT_AY(i) (SB_Y + (i) / 5 * (SBT_H + 4))
static int8_t sp_kind[10], sp_hold[10], sp_role[10], sp_btn[10];   /* each pointer: 1 a slice, 2 a key held, 3 a drag, 4 a button,
                                                                    * 5 the row of scenes */
static float sp_y0[10];
/* The host says where a press is and where it goes while it is held, nothing of a mouse that only points, and its wheel
 * comes without a place. So the line under the effect keys is about what was pressed last, and the wheel turns that:
 * both for eight seconds, so a wheel turned later over something else moves nothing */
#define S_LINE_MS 8000
static int s_hx, s_hy;                   /* where the last press went down */
static uint32_t s_ht;                    /* when, or when the wheel turned it last (aud_ms) */
static uint8_t s_any, s_down;            /* there was a press at all; pointer 0 is down */
static int sc_at = -1;                   /* a press on the row of scenes: the one under it now (it goes there when let go), -1 none */
static int s_fresh(void) { return s_any && (s_down || (int32_t)(aud_ms - s_ht) < S_LINE_MS); }

static float sw_acc;                     /* parts of a step, and when the last came */
static uint32_t sw_t;
static int wheel_steps(float v)          /* whole steps: a mouse's notch is one, whatever the screen's scale makes of it (the
                                          * host divides pixels by 100: 0.8 at 125 %); a trackpad's hundredths add up */
{
    int n;
    if (!(v > -32.0f && v < 32.0f))
        return 0;
    if (v >= 0.5f || v <= -0.5f) {
        sw_acc = 0.0f;
        return (int)(v < 0.0f ? v - 0.5f : v + 0.5f);
    }
    if (aud_ms - sw_t > 400u || v * sw_acc < 0.0f)
        sw_acc = 0.0f;
    sw_t = aud_ms;
    sw_acc += v;
    n = (int)sw_acc;
    sw_acc -= (float)n;
    return n;
}
/* The effect keys are an XY pad too: a key held and dragged turns its effect's first two settings, sideways encoder 1
 * (to the right: up), up and down encoder 2 (up: up), a step each 6 pixels once the hand is 10 from where it went down
 * (a key only held turns nothing). These are the very turns encoders 1 and 2 give with that key held, so the display,
 * the FM-1's screen under Link and the scene show them, and they stay when it is let go, as on the device. One hand
 * plays the pad at a time; the others hold their keys */
static int8_t sp_k[10], sp_xy[10];       /* each pointer: the effect key it holds; 1 not moved yet, 2 the pad */
static float sp_x0[10];
static int16_t sp_px[10];                /* where it is now (the pad is drawn over the groove, above it) */
static int xy_p = -1;                    /* the pointer that plays the pad, -1 none */
enum { SB_PLAY, SB_TAPE, SB_KEEP, SB_DICE, SB_VARY, SB_RESET, SB_UNLOCK, SB_AB, SB_LIVE, SB_THRU };
static const uint8_t SBT_VB[SBT_N] = {VB_PLAY, VB_REC, VB_K6, VB_F5, VB_K3, VB_RETURN, VB_K5, VB_F2, VB_F3, VB_F6};
static const char *const SBT_NAME[SBT_N] = {"PLAY", "TAPE", "KEEP", "DICE", "VARY", "RESET", "UNLOCK", "A/B", "LIVE", "THRU"};
static uint32_t sb_t;                    /* when RESET went down (aud_ms) */

static int stage_enc_at(int x, int y)    /* the encoder a wheel or a drag turns there, -1 none */
{
    if (in_box(x, y, SK_X, SH_Y, SK_W, 56))
        return EN_ALGO;                  /* the kit: encoder A */
    if (in_box(x, y, ST_X, SH_Y, STG_W - 16 - ST_X, 56))
        return EN_SELECT;                /* the tempo: DATA */
    if (in_box(x, y, S_X0, SV_Y, 4 * SV_W, SV_H))
        return EN_K1 + (x - S_X0) / SV_W;   /* the values: encoders 1-4 */
    return -1;
}

static int stage_key_at(int x, int y, int *arrow)   /* the effect key there (-1 none); arrow: -1, 1 on one of its arrows */
{
    int k, at;
    *arrow = 0;
    if (!in_box(x, y, S_X0, SX_Y, S_W, SX_H))
        return -1;
    k = clamp((x - S_X0) * PV_NKEYS / S_W, 0, PV_NKEYS - 1);
    at = x - S_X0 - k * (S_W / PV_NKEYS);
    if (y >= SX_Y + SX_H - SP_H)
        *arrow = at < SP_W ? -1 : at >= S_W / PV_NKEYS - SP_W ? 1 : 0;
    return k;
}

static void stage_up(int p)
{
    if (sp_kind[p] == 1 || sp_kind[p] == 2)
        hold(&sp_hold[p], 0, 0, 0.0f);
    else if (sp_kind[p] == 4) {
        if (sp_btn[p] == SB_RESET && aud_ms - sb_t < PV_HOLD_MS)
            put(Q_HOLD, 0, 1, 0);        /* (RESET clicked: it says that it wants a hold) */
        vb_button(SBT_VB[(int)sp_btn[p]], 0);
    } else if (sp_kind[p] == 5)
        sc_at = -1;
    sp_kind[p] = 0;
    sp_xy[p] = 0;
    if (xy_p == p)
        xy_p = -1;
}

static void stage_pad_move(int p, int x, int y)   /* an effect key held, dragged: encoders 1 and 2 */
{
    float dx = (float)x - sp_x0[p], dy = sp_y0[p] - (float)y;
    int st;
    sp_px[p] = (int16_t)x;
    if (sp_xy[p] == 1) {                 /* (not yet: only held, or another hand has the pad) */
        if ((dx < 10.0f && dx > -10.0f && dy < 10.0f && dy > -10.0f) || xy_p >= 0)
            return;
        sp_xy[p] = 2;
        xy_p = p;
        sp_x0[p] = (float)x;
        sp_y0[p] = (float)y;
        return;
    }
    st = (int)(dx / 6.0f);
    if (st) {
        put(Q_ENC, EN_K1, 0, st);
        sp_x0[p] += (float)st * 6.0f;
    }
    st = (int)(dy / 6.0f);
    if (st) {
        put(Q_ENC, EN_K2, 0, st);
        sp_y0[p] -= (float)st * 6.0f;
    }
}

static void stage_drag(int p, int y)     /* up turns it up: a step each 6 pixels */
{
    float d = (sp_y0[p] - (float)y) / 6.0f;
    int st = (int)d;
    if (st) {
        put(Q_ENC, sp_role[p], 0, st);
        sp_y0[p] -= (float)st * 6.0f;
    }
}

static void stage_ev(const vibe_event *e)
{
    int p = e->midi[0] < 10 ? e->midi[0] : 0, x = VIBE_STAGE_X(e), y = VIBE_STAGE_Y(e), i, k, arrow;
    if (e->id == VIBE_STAGE_HIDDEN) {    /* (nothing stays held behind a stage no one sees) */
        for (i = 0; i < 10; i++)
            stage_up(i);
        s_down = 0;
        return;
    }
    if (e->id == VIBE_STAGE_WHEEL) {     /* a key held: its LOCK (encoder 4, as on the device); else what was pressed last */
        int st = wheel_steps(e->value), role = s_fresh() ? stage_enc_at(s_hx, s_hy) : -1;
        k = s_fresh() ? stage_key_at(s_hx, s_hy, &arrow) : -1;
        for (i = 0; i < 10; i++)
            if (sp_kind[i] == 2 && sp_hold[i] > 0)
                role = EN_K4;
        if (!st)
            return;
        if (role >= 0)
            put(Q_ENC, role, 0, st);
        else if (k >= 0 && arrow)        /* one of a key's arrows: the effects one by one (DATA with the key held) */
            put(Q_PICK, k, 1, st < 0 ? -1 : 1);
        else
            return;
        s_ht = aud_ms;
        return;
    }
    if (e->id == VIBE_STAGE_DOWN && p == 0) {
        s_hx = x;
        s_hy = y;
        s_any = s_down = 1;
    }
    if (p == 0)
        s_ht = aud_ms;
    if (sp_kind[p] == 5 && (e->id == VIBE_STAGE_MOVE || e->id == VIBE_STAGE_UP))
        sc_at = in_box(x, y, S_X0, SC_Y - 4, S_W, SC_H + 8) ? clamp((x - S_X0) / SC_W, 0, PV_SCENES - 1) : -1;
    if (e->id == VIBE_STAGE_MOVE) {
        if (sp_kind[p] == 1) {           /* a drag across the groove plays the slices it crosses */
            int s = clamp((x - S_X0) * 16 / S_W, 0, 15);
            if (sp_hold[p] != PAD_WK[s] + 1)
                hold(&sp_hold[p], PAD_WK[s] + 1, 1, 0.8f);
        } else if (sp_kind[p] == 3) {
            stage_drag(p, y);
        } else if (sp_kind[p] == 2 && sp_xy[p]) {
            stage_pad_move(p, x, y);
        }
        return;
    }
    if (e->id == VIBE_STAGE_UP) {
        if (sp_kind[p] == 5 && sc_at >= 0)             /* a scene: encoder B, straight to it */
            put(Q_SCENE, 0, 1, sc_at);
        stage_up(p);
        if (p == 0)
            s_down = 0;
        return;
    }
    if (e->id != VIBE_STAGE_DOWN)
        return;
    stage_up(p);
    if (in_box(x, y, SK_X, SH_Y, 40, 44)) {          /* the kit, a click at a time: encoder A */
        put(Q_ENC, EN_ALGO, 0, -1);
        return;
    }
    if (in_box(x, y, SK_X + SK_W - 40, SH_Y, 40, 44)) {
        put(Q_ENC, EN_ALGO, 0, 1);
        return;
    }
    for (i = 0; i < 4; i++)              /* the grooves: SHIFT + pads 13-16 */
        if (in_box(x, y, SG_X + i * (SG_W + 6), SH_Y, SG_W, 44)) {
            if (i < pv_kit(pv_val[P_KIT])->nsec)
                put(Q_SECT, 0, 1, i);
            return;
        }
    if (in_box(x, y, SF_X, SH_Y, SF_W, 44)) {          /* FILL while held: K4 */
        sp_kind[p] = 2;
        hold(&sp_hold[p], -6, 1, 0.0f);
        return;
    }
    if (in_box(x, y, S_X0, SC_Y, S_W, SC_H)) {         /* the scenes: held and moved along, the line says what is in each; let
                                                        * go on one, it goes there */
        sp_kind[p] = 5;
        sc_at = clamp((x - S_X0) / SC_W, 0, PV_SCENES - 1);
        return;
    }
    if (big_play(x, y, SO_X, SO_Y, SO_W, SO_H))        /* the first PLAY */
        return;
    if (in_box(x, y, S_X0, SW_Y, S_W, SW_H)) {         /* a slice: the pads, the white keys */
        int s = clamp((x - S_X0) * 16 / S_W, 0, 15);
        sp_kind[p] = 1;
        hold(&sp_hold[p], PAD_WK[s] + 1, 1, 0.8f);
        return;
    }
    k = stage_key_at(x, y, &arrow);
    if (k >= 0 && arrow) {               /* an arrow: another effect on that key */
        put(Q_PICK, k, 1, arrow);
        return;
    }
    if (k >= 0) {                        /* an effect key: the black keys, SHIFT + pads 1-11; dragged, encoders 1 and 2
                                          * (the XY pad) */
        sp_kind[p] = 2;
        sp_k[p] = (int8_t)k;
        sp_xy[p] = 1;
        sp_x0[p] = (float)x;
        sp_y0[p] = (float)y;
        sp_px[p] = (int16_t)x;
        hold(&sp_hold[p], PAD_BK[k] + 1, 1, 0.8f);
        return;
    }
    if (in_box(x, y, S_X0, SB_Y, 6 * SB_W, SB_H)) {    /* the pages: MENU < > */
        page_tab(TAB_PG[clamp((x - S_X0) / SB_W, 0, 5)]);
        return;
    }
    for (i = 0; i < SBT_N; i++)          /* the buttons: each the VIBE's, held as long as it is */
        if (in_box(x, y, SBT_AX(i), SBT_AY(i), SBT_W, SBT_H)) {
            int sh = shift;
            if (i == SB_VARY) {          /* (K3 held: here a click does it) */
                put(Q_VARY, 0, 1, 0);
                return;
            }
            if (i == SB_RESET)
                sb_t = aud_ms;
            sp_kind[p] = 4;
            sp_btn[p] = (int8_t)i;
            shift = (e->midi[1] & VIBE_STAGE_MOD_SHIFT) != 0 || sh;   /* (SHIFT + LIVE: OVERDUB) */
            vb_button(SBT_VB[i], 1);
            shift = sh;
            return;
        }
    i = stage_enc_at(x, y);              /* the kit's name, the tempo, the values: drag up or down */
    if (i >= 0) {
        sp_kind[p] = 3;
        sp_role[p] = (int8_t)i;
        sp_y0[p] = (float)y;
    }
}

static void s_cap(const char *t, int x, int y, int align) { vg_text(t, x, y, VG_SMALL, 0x5A5A66, align); }

static void stage_head(uint32_t now)
{
    char b[16];
    int kit = pv_val[P_KIT], sect = pv_val[P_SECT], nsec = pv_kit(kit)->nsec, i, x;
    int beat = pv_ui.run && pv_ui.beat;
    vg_text("PIKOVIBE", S_X0, SH_Y - 2, VG_BIG | VG_X2, ORANGE, VG_LEFT);
    s_cap("A BREAK MACHINE YOU PLAY WITH A GHOST", S_X0 + 2, SH_Y + 44, VG_LEFT);
    /* the kit */
    vg_round(SK_X, SH_Y, SK_W, 44, 8, CELL);
    vg_tri(SK_X + 26, SH_Y + 10, SK_X + 26, SH_Y + 34, SK_X + 12, SH_Y + 22, TEXT);
    vg_tri(SK_X + SK_W - 26, SH_Y + 10, SK_X + SK_W - 26, SH_Y + 34, SK_X + SK_W - 12, SH_Y + 22, TEXT);
    vg_itoa(kit + 1, b);
    {
        int f = VG_MED | VG_X2, y = SH_Y + 6;
        x = vg_text_width(b, f) + 10 + vg_text_width(pv_kit(kit)->name, f);
        if (x > SK_W - 84) {             /* (a long name: a size smaller) */
            f = VG_BIG;
            y = SH_Y + 10;
            x = vg_text_width(b, f) + 10 + vg_text_width(pv_kit(kit)->name, f);
        }
        x = SK_X + SK_W / 2 - x / 2;
        x += 10 + vg_text(b, x, y, f, DIM, VG_LEFT);
        vg_text(pv_kit(kit)->name, x, y, f, TEXT, VG_LEFT);
    }
    s_cap("KIT - ENCODER A", SK_X + SK_W / 2, SH_Y + 46, VG_CENTER);
    /* the grooves and the fill */
    for (i = 0; i < 4; i++) {
        char l[2] = {(char)('A' + i), 0};
        int gx = SG_X + i * (SG_W + 6), on = i == sect && !pv_ui.fill, have = i < nsec;
        vg_round(gx, SH_Y, SG_W, 44, 8, on ? CYAN : CELL);
        vg_text(l, gx + SG_W / 2, SH_Y + 6, VG_MED | VG_X2, on ? 0x000000 : have ? TEXT : LINE, VG_CENTER);
    }
    s_cap("GROOVES - SHIFT + PADS 13-16", SG_X + 2 * (SG_W + 6) - 3, SH_Y + 46, VG_CENTER);
    vg_round(SF_X, SH_Y, SF_W, 44, 8, pv_ui.fill ? PINK : CELL);
    vg_text("FILL", SF_X + SF_W / 2, SH_Y + 6, VG_MED | VG_X2, pv_ui.fill ? 0x000000 : PINK, VG_CENTER);
    s_cap("K4, HELD", SF_X + SF_W / 2, SH_Y + 46, VG_CENTER);
    /* the tempo */
    vg_itoa(pv_val[P_TEMPO], b);
    vg_text(b, STG_W - 60, SH_Y - 2, VG_BIG | VG_X2, TEXT, VG_RIGHT);
    vg_text("BPM", STG_W - 56, SH_Y + 6, VG_SMALL, DIM, VG_LEFT);
    vg_circle(STG_W - 40, SH_Y + 32, 7, beat ? GREEN : pv_ui.run ? 0x1E5430 : LINE);
    s_cap("TEMPO - DATA", STG_W - 16, SH_Y + 46, VG_RIGHT);
    (void)now;
}

/* the scenes: a name each, the one that plays lit (breathing until it lands on the bar), one of your own in amber; under
 * them what is in the one a press is on, or in the one that plays */
static void stage_scenes(void)
{
    int i, cur = pk_s.cur, at = sc_at, over = at >= 0 ? at : cur, x;
    char b[8];
    for (i = 0; i < PV_SCENES; i++) {
        int on = i == cur, mine = scn_yours(i), w = SC_W - 4, f = VG_BOLD;
        const char *nm = scn_name(i);
        uint32_t ink = on ? 0x000000 : mine ? AMBER : TEXT;
        x = S_X0 + 2 + i * SC_W;
        vg_round(x, SC_Y, w, SC_H, 6, !on ? CELL : pv_scene_pending() ? vg_mix(CELL, ORANGE, 0.35f + 0.5f * breath()) : ORANGE);
        if (i == over && !on)
            vg_frame(x, SC_Y, w, SC_H, 2, TEXT);
        if (vg_text_width(nm, f) > w - 4)
            f = VG_SMALL;
        vg_text(nm, x + w / 2, SC_Y + 6, f, ink, VG_CENTER);
        if (on && pk_dirty)              /* (changed since it was saved: the display's star) */
            vg_circle((float)(x + w - 6), (float)(SC_Y + 6), 2.5f, 0x000000);
    }
    x = S_X0 + 2;
    x += vg_text("SCENES - ENCODER B", x, SC_Y + SC_H + 3, VG_SMALL, 0x5A5A66, VG_LEFT) + 14;
    vg_itoa(over + 1, b);
    x += vg_text(b, x, SC_Y + SC_H + 3, VG_SMALL, DIM, VG_LEFT) + 5;
    x += vg_text(scn_name(over), x, SC_Y + SC_H + 3, VG_SMALL, over == cur ? ORANGE : TEXT, VG_LEFT) + 8;
    vg_text(scn_yours(over) ? "YOURS, AS YOU SAVED IT" : SCN[over].what, x, SC_Y + SC_H + 3, VG_SMALL, DIM, VG_LEFT);
    if (at >= 0 && at != cur)
        vg_text(pv_ui.run ? "LET GO: ON THE NEXT BAR" : "LET GO: IT IS THERE", S_X0 + S_W - 2, SC_Y + SC_H + 3, VG_SMALL, ORANGE, VG_RIGHT);
    else if (pk_ab.on)                   /* A/B: which of the two plays */
        vg_text(pk_ab.cur ? "B PLAYS, A IS KEPT" : "A PLAYS, B IS KEPT", S_X0 + S_W - 2, SC_Y + SC_H + 3, VG_SMALL, AMBER, VG_RIGHT);
}

static void stage_wave(uint32_t now)
{
    const pv_brk_t *b = pv_break(pv_ui.brk);
    int sl = pv_ui.slice, head = sl >= 0 ? (int)((uint32_t)pv_ui.head * (uint32_t)S_W >> 16) : -1;
    int base = pv_ui.run ? (int)((uint32_t)pv_ui.base * (uint32_t)S_W >> 16) : -1;
    int start = clamp(pv_val[P_START], 1, 16) - 1, len = clamp(pv_val[P_LENGTH], 1, 16);
    int key = pv_ui.key_slice, gh = pv_ui.ghost_slice, s, x, mid = SW_Y + SW_H / 2, w = S_W / 16;
    int msg = pk_ui.msg_until && (int32_t)(now - pk_ui.msg_until) < 0;
    vg_round(S_X0 - 4, SW_Y - 4, S_W + 8, SW_H + 8, 10, 0x101014);
    for (s = 0; s < 16; s++) {
        int x0 = S_X0 + s * w, in = ((s + 16 - start) & 15) < len, kind = s != sl ? 0 : key == s ? 3 : gh == s ? 2 : 1;
        uint32_t col = !in ? LINE : kind == 3 ? TEXT : kind == 2 ? PINK : kind == 1 ? CYAN : WAVEC;
        char nb[4];
        if (kind)
            vg_rect(x0, SW_Y, w, SW_H, kind == 3 ? 0x2A2A30 : kind == 2 ? 0x30121E : 0x0E2A30);
        for (x = 0; x < w; x += 2) {
            int c = (s * w + x) * PV_ENV_N / S_W, hh;
            if (b->beats == 4)
                c = c * 2 % PV_ENV_N;
            hh = 1 + ((int)b->env[c < PV_ENV_N ? c : PV_ENV_N - 1] * (SW_H * 2 / 5) >> 8);
            vg_rect(x0 + x, mid - hh, 2, 2 * hh, col);
        }
        vg_rect(x0, SW_Y, 1, 10, LINE);
        vg_rect(x0, SW_Y + SW_H - 10, 1, 10, LINE);
        vg_itoa(s + 1, nb);
        vg_text(nb, x0 + w / 2, SW_Y + 4, VG_BOLD, kind ? TEXT : 0x55555F, VG_CENTER);
    }
    if (base >= 0)
        vg_rect(S_X0 + base, SW_Y, 2, SW_H, 0x8A8A96);
    if (head >= 0) {
        vg_rect(S_X0 + head - 2, SW_Y, 7, SW_H, 0x000000);
        vg_rect(S_X0 + head, SW_Y, 3, SW_H, 0xFFFFFF);
    }
    s_cap("SLICES - PADS 1-16, THE WHITE KEYS: CLICK, HOLD OR DRAG ACROSS", S_X0 + 8, SW_Y + SW_H - 18, VG_LEFT);
    if (offer())
        draw_offer(SO_X, SO_Y, SO_W, SO_H, 1);
    if (live_empty()) {
        vg_rect_a(S_X0 + S_W / 2 - 260, mid - 12, 520, 72, 0x000000, 0.8f);
        vg_text("NOTHING IN IT YET", S_X0 + S_W / 2, mid - 8, VG_MED | VG_X2, TEXT, VG_CENTER);
        vg_text("LIVE (F3) RECORDS TWO BARS OF IN 1. OR DROP A LOOP HERE", S_X0 + S_W / 2, mid + 32, VG_MED, AMBER, VG_CENTER);
    }
    if (msg) {                           /* what the last press did, as the display says it */
        int tw = vg_text_width(pk_ui.msg[0], VG_MED | VG_X2) + 24 + vg_text_width(pk_ui.msg[1], VG_MED | VG_X2) + 24;
        vg_rect_a(S_X0 + 12, SW_Y + 24, tw, 48, 0x000000, 0.8f);
        x = S_X0 + 24 + vg_text(pk_ui.msg[0], S_X0 + 24, SW_Y + 32, VG_MED | VG_X2, TEXT, VG_LEFT);
        vg_text(pk_ui.msg[1], x + 12, SW_Y + 32, VG_MED | VG_X2, AMBER, VG_LEFT);
    }
    if (pv_ui.tape >= PV_TAPE_PLAY)      /* the tape's loop, under the groove */
        vg_rect(S_X0, SW_Y + SW_H + 1, (int)((uint32_t)pv_ui.tape_pos * (uint32_t)S_W >> 16), 3,
                pv_ui.tape == PV_TAPE_ADD ? RED : pv_ui.tape_rest ? TAPE_DIM : 0xFFD23F);
}

static void stage_steps(void)
{
    int cur = pv_ui.run ? (int)(pv_ui.step & 15u) : -1, lock = pv_ui.keep, i, w = S_W / 16;
    for (i = 0; i < 16; i++) {
        int k = pk_ui.st_kind[i], on = i == cur, x = S_X0 + i * w, hh = on ? 14 : 8, y = SS_Y + (on ? 0 : 3), r = k >> 6, j;
        uint32_t col = (k & 2) ? (on ? TEXT : 0x8A8A96) : (k & 1) ? (on ? PINK : 0x78304A)
                     : on ? (lock ? GREEN : CYAN) : lock ? 0x1E5430 : LINE;
        if (k & 32)
            vg_rect(x + 3, SS_Y + 6, w - 6, 2, col);
        else
            vg_round(x + 3, y, w - 6, hh, 3, col);
        for (j = 1; j <= r; j++)
            vg_rect(x + 3 + (w - 6) * j / (r + 1), y, 2, hh, 0x000000);
        if (k & 16)
            vg_rect(x + w / 2 - 3, SS_Y + 4, 6, 6, AMBER);
    }
}

static void stage_fx(void)
{
    uint32_t on = pv_ui.pads_on, gh = pv_ui.pads_ghost, la = pk_locked(), pa = pk_parted(), mine = (uint32_t)pk_k.pads | pk_ui.pads_midi;
    uint32_t bt = pk_beat8(pl_now);
    int p, kw = S_W / PV_NKEYS;
    for (p = 0; p < PV_NKEYS; p++) {
        int fx = pk_key_fx(p), x = S_X0 + p * kw + 2, w = kw - 6;
        int m = (int)(mine >> p & 1u), g = (int)(gh >> p & 1u), l = (int)(la >> p & 1u), part = (int)(pa >> p & 1u), lit;
        const char *nm = pv_fx[fx].name;
        uint32_t fill = m ? TEXT : g ? PINK : AMBER;
        if (part && (on >> p & 1u))
            l = 1;
        lit = m || g || l;
        vg_round(x, SX_Y, w, SX_H, 8, lit ? fill : CELL);
        if (!lit && part)
            vg_frame(x, SX_Y, w, SX_H, 2, AMBER);
        if (vg_text_width(nm, VG_MED) > w - 6)
            nm = pv_fx[fx].tag;
        vg_text(nm, x + w / 2, SX_Y + 5, VG_MED, lit ? 0x000000 : part ? AMBER : TEXT, VG_CENTER);
        if (on >> p & 1u) {              /* it sounds: its picture, twice the display's, moving with the music */
            ic_fill = lit ? fill : CELL;
            ic_top = SX_Y + 26;
            pk_icon(lit ? ic_ink : ic_bright, x + (w - 72) / 2, SX_Y + 32, 2, fx, (int)(bt >> 8 & 255u), bt >> 16, pv_ui.head,
                    pl_now / 40u);
        } else {
            vg_text(pv_fx[fx].group, x + w / 2, SX_Y + 46, VG_SMALL, lit ? 0x303030 : DIM, VG_CENTER);
        }
        if ((l || part) && (m || g))
            vg_rect(x, SX_Y + SX_H - 5, w, 5, AMBER);
        if (!(on >> p & 1u)) {           /* the arrows: another of the library's effects on this key */
            int y = SX_Y + SX_H - 13, arrow = 0, at = s_fresh() ? stage_key_at(s_hx, s_hy, &arrow) : -1;
            vg_tri(x + 14, y - 5, x + 14, y + 5, x + 7, y, at == p && arrow < 0 ? TEXT : lit ? 0x303030 : DIM);
            vg_tri(x + w - 14, y - 5, x + w - 14, y + 5, x + w - 7, y, at == p && arrow > 0 ? TEXT : lit ? 0x303030 : DIM);
        }
    }
}

/* one line, between the keys and the pages, about what was pressed last: an effect, a page, a value, a button and what
 * its hold does. Else, after the first PLAY, what a newcomer has not tried yet; and then what the effect keys do */
static int s_word(int x, const char *t, uint32_t c) { return x + vg_text(t, x, SX_Y + SX_H + 4, VG_SMALL, c, VG_LEFT); }
static void stage_line(int pg, int key)
{
    static const char *const BT[SBT_N][2] = {
        {"PLAY", "starts, with new dice for the ghost, and stops"},
        {"TAPE (REC)", "takes the last bars as a loop; again: a layer over it. Hold: wipe it"},
        {"KEEP (K6)", "the last two bars of cuts and keys go round and round. Hold: four bars, eight, two"},
        {"DICE (F5)", "another ghost, at once. SHIFT: UNDO, the one before"},
        {"VARY (K3, held)", "the two bars that play are rolled again, from the next bar. A/B takes it back"},
        {"RESET (RETURN, held)", "hold it, and everything is as the scene was saved"},
        {"UNLOCK (K5)", "every locked key lets go. Hold: PLAIN, the ghost rests"},
        {"A/B (F2)", "keeps what plays as A, and you go on with B; each click goes to the other one. Hold: save the scene"},
        {"LIVE (F3)", "the next two bars of the input become a kit of their own. SHIFT: two more bars over it"},
        {"THRU (F6)", "the input plays through the effects and onto the tape"},
    };
    static const struct { int16_t x, y, w, h; const char *name, *what; } AT[] = {
        {SK_X, SH_Y, SK_W, 56, "KIT (encoder A)", "the arrows, or drag its name up or down, or scroll. It changes on the beat"},
        {SG_X, SH_Y, 4 * (SG_W + 6), 56, "GROOVES (SHIFT + pads 13-16)", "other bars of the same kit; OCT - and OCT + step through them"},
        {SF_X, SH_Y, SF_W, 56, "FILL (K4)", "a fill as long as you hold it"},
        {ST_X, SH_Y, STG_W - ST_X, 56, "TEMPO (DATA)", "drag it up or down, or scroll. ENTER, in time: tap it"},
        {S_X0, SC_Y, S_W, SC_H, "SCENES (encoder B)", "each a kit, a tempo, a ghost and eleven effects. Hold and slide along the names to read about them"},
        {S_X0, SW_Y, S_W, SW_H, "SLICES (pads 1-16, the white keys)", "hold one and it plays in the groove's place, or drag across them"},
    };
    static const char *const TK[6] = {" page (RETURN)", " page (K3)", " page (K3 twice)", " page (K2)", " page (K1)", " page (F1)"};
    static const char *const NEXT[3] = {"HOLD AN EFFECT KEY", "CLICK A SCENE'S NAME", "DRAG GHOST UP"};
    int i, k, arrow, x = S_X0 + 2, new_one;
    if (pk_k.pads)
        tried |= 1;
    if (pv_val[P_GHOST] != pk_s.scn[pk_s.cur][P_GHOST] && !pv_scene_pending())
        tried |= 4;
    if (!s_fresh()) {
        new_one = played && tried != 7;
        if (new_one) {
            x = s_word(x, "NOW TRY:", AMBER) + 8;
            for (i = 0; i < 3; i++)
                if (!(tried >> i & 1))
                    x = s_word(x, NEXT[i], TEXT) + 16;
        } else {
            char t[48];
            s_word(x, "EFFECT KEYS - BLACK KEYS, SHIFT + PADS 1-11: HOLD; DRAG: ENC 1, 2; HELD, SCROLL: LOCK (ENC 4)", 0x5A5A66);
            vg_itoa(FX_COUNT, t);
            for (i = 0; t[i]; i++)
                ;
            memcpy(t + i, " EFFECTS: THE ARROWS (DATA)", 28);
            s_cap(t, STG_W - 16, SX_Y + SX_H + 4, VG_RIGHT);
        }
        return;
    }
    k = stage_key_at(s_hx, s_hy, &arrow);
    if (k >= 0) {
        int fx = pk_key_fx(k);
        x = s_word(x, pv_fx[fx].name, TEXT) + 6;
        x = s_word(x, pv_fx[fx].what, DIM) + 12;
        if (arrow) {
            s_word(x, "The arrows, or scroll: another of the forty-two (DATA with the key held)", 0x5A5A66);
        } else {
            x = s_word(x, "Drag:", 0x5A5A66) + 4;
            for (i = 0; i < 2; i++)
                if (pv_fxp[fx][i].name) {
                    x = s_word(x, pv_fxp[fx][i].name, 0x5A5A66) + 4;
                    if (!i)
                        x = s_word(x, "and", 0x5A5A66) + 4;
                }
            s_word(x, "(encoders 1 and 2). Held, scroll: lock (encoder 4)", 0x5A5A66);
        }
        return;
    }
    for (i = 0; i < SBT_N; i++)
        if (in_box(s_hx, s_hy, SBT_AX(i), SBT_AY(i), SBT_W, SBT_H)) {
            x = s_word(x, BT[i][0], TEXT) + 6;
            s_word(x, BT[i][1], DIM);
            return;
        }
    if (in_box(s_hx, s_hy, S_X0, SB_Y, 6 * SB_W, SB_H)) {
        i = clamp((s_hx - S_X0) / SB_W, 0, 5);
        x = s_word(x, pv_page_name[TAB_PG[i]], TEXT);
        x = s_word(x, TK[i], DIM) + 8;
        for (k = 0; k < 4; k++)
            if (pv_param_at(TAB_PG[i], k) >= 0)
                x = s_word(x, pv_info(pv_param_at(TAB_PG[i], k))->name, DIM) + 10;
        return;
    }
    if (in_box(s_hx, s_hy, S_X0, SV_Y, 4 * SV_W, SV_H)) {
        i = clamp((s_hx - S_X0) / SV_W, 0, 3);
        k = pk_slot_id(pg == PG_KEY ? key : -1, i);
        if (k >= 0) {
            char t[] = "(encoder 1): drag it up or down, or scroll";
            t[9] = (char)('1' + i);
            x = s_word(x, k == P_LOCKS ? "LOCK" : pv_info(k)->name, TEXT) + 6;
            s_word(x, t, DIM);
            return;
        }
    }
    for (i = 0; i < (int)(sizeof AT / sizeof AT[0]); i++)
        if (in_box(s_hx, s_hy, AT[i].x, AT[i].y, AT[i].w, AT[i].h)) {
            x = s_word(x, AT[i].name, TEXT) + 6;
            s_word(x, AT[i].what, DIM);
            return;
        }
}

static void stage_vals(uint32_t now, int pg, int key)
{
    int i, tw = SB_W, cw = SV_W - 6;
    for (i = 0; i < 6; i++) {            /* the pages */
        int at = TAB_PG[i] == pg, x = S_X0 + i * tw;
        vg_round(x, SB_Y, tw - 6, SB_H, 6, at ? PG_COL[TAB_PG[i]] : CELL);
        vg_text(pv_page_name[TAB_PG[i]], x + (tw - 6) / 2, SB_Y + 9, VG_BOLD, at ? 0x000000 : DIM, VG_CENTER);
    }
    if (key >= 0) {                      /* a key held: its effect over the pages */
        int fx = pk_key_fx(key);
        vg_round(S_X0, SB_Y, 6 * tw - 6, SB_H, 6, 0x2A2010);
        i = vg_text(pv_fx[fx].name, S_X0 + 12, SB_Y + 4, VG_MED | VG_X2, AMBER, VG_LEFT);
        vg_text(pv_fx[fx].what, S_X0 + 24 + i, SB_Y + 12, VG_SMALL, TEXT, VG_LEFT);
    }
    for (i = 0; i < 4; i++) {            /* the four values: encoders 1-4 */
        int id = pk_slot_id(pg == PG_KEY ? key : -1, i), x = S_X0 + i * SV_W, lit = pk_ui.lit_t[i] && now - pk_ui.lit_t[i] < 700u;
        char t[24], en[8] = "ENC 1";
        const pv_pinfo_t *pi;
        int v;
        en[4] = (char)('1' + i);
        vg_round(x, SV_Y, cw, SV_H, 8, CELL);
        vg_text(en, x + cw - 7, SV_Y + 4, VG_SMALL, 0x5A5A66, VG_RIGHT);
        if (id < 0)
            continue;
        if (id == P_LOCKS) {
            static const char *const LV[] = {"OFF", "25%", "50%", "75%", "ON"};
            int lock = pv_lock_get(pv_val, key);
            vg_text("LOCK", x + 9, SV_Y + 4, VG_SMALL, DIM, VG_LEFT);
            vg_text(LV[clamp(lock, 0, 4)], x + 9, SV_Y + 18, VG_MED | VG_X2, lock ? AMBER : CYAN, VG_LEFT);
            vg_rect(x + 9, SV_Y + SV_H - 8, (cw - 18) * clamp(lock, 0, 4) / 4, 4, AMBER);
            continue;
        }
        pi = pv_info(id);
        v = pv_val[id];
        txt_val(t, id, v);
        vg_text(pi->name, x + 9, SV_Y + 4, VG_SMALL, DIM, VG_LEFT);
        vg_text(t, x + 9, SV_Y + 18, vg_text_width(t, VG_MED | VG_X2) > cw - 14 ? VG_BIG : VG_MED | VG_X2, lit ? TEXT : CYAN, VG_LEFT);
        vg_rect(x + 9, SV_Y + SV_H - 7, cw - 18, 2, LINE);
        if (pi->kind == PK_BI || pi->kind == PK_ST) {
            int bw = v * ((cw - 18) / 2) / (pi->hi > 0 ? pi->hi : 1), m = x + cw / 2;
            vg_rect(bw < 0 ? m + bw : m, SV_Y + SV_H - 8, bw < 0 ? -bw : bw, 4, AMBER);
            vg_rect(m, SV_Y + SV_H - 11, 1, 9, 0x8A8A96);
        } else if (pi->hi > pi->lo) {
            vg_rect(x + 9, SV_Y + SV_H - 8, (v - pi->lo) * (cw - 18) / (pi->hi - pi->lo), 4, AMBER);
        }
    }
}

static void stage_buttons(void)
{
    static const char *const CAPN[SBT_N] = {"PLAY", "REC", "K6", "F5", "K3 HELD", "RETURN HELD", "K5", "F2", "F3", "F6"};
    int i, st = (int)cap_state;
    for (i = 0; i < SBT_N; i++) {
        int x = SBT_AX(i), y = SBT_AY(i), on = 0, f;
        uint32_t c = TEXT, ink;
        const char *cap = CAPN[i], *nm = SBT_NAME[i];
        switch (i) {
        case SB_PLAY: on = pv_ui.run; c = GREEN; if (on && !pv_ui.beat) c = 0x2E8A44; break;
        case SB_TAPE: on = pv_ui.tape != PV_TAPE_EMPTY; c = pv_ui.tape == PV_TAPE_ADD ? RED : pv_ui.tape_rest ? TAPE_DIM : 0xFFD23F;
            if (pv_ui.tape_rest) cap = "REC: AT REST";
            break;
        case SB_KEEP: on = pv_ui.keep; c = GREEN; break;
        case SB_DICE: on = pv_val[P_PATTERN] != 0; if (on) cap = "F5: KEPT"; break;
        case SB_VARY: on = pv_vary_pending(); c = PINK; break;       /* (it waits for the bar, or for KEEP to let go) */
        case SB_UNLOCK: on = pv_ui.plain; c = AMBER; if (on) nm = "PLAIN"; break;
        case SB_AB: on = pk_ab.on; c = AMBER; if (on) nm = pk_ab.cur ? "B" : "A"; break;
        case SB_LIVE: on = st != LV_IDLE; c = st == LV_REC ? RED : AMBER; break;
        case SB_THRU: on = thru_on != 0; c = GREEN; break;
        default: break;
        }
        vg_round(x, y, SBT_W, SBT_H, 8, on ? c : i == SB_PLAY && first_play() ? vg_mix(CELL, GREEN, breath()) : CELL);
        if (i == SB_PLAY && first_play())
            vg_round(x + 2, y + 2, SBT_W - 4, SBT_H - 4, 6, CELL);
        ink = on ? 0x000000 : i == SB_PLAY ? GREEN : i == SB_TAPE ? RED : TEXT;
        f = vg_text_width(nm, VG_BOLD | VG_X2) > SBT_W - 8 ? VG_BIG : VG_BOLD | VG_X2;   /* (a long name: a size smaller) */
        vg_text(nm, x + SBT_W / 2, f == VG_BIG ? y + 6 : y + 2, f, ink, VG_CENTER);
        if (i == SB_AB && pk_dirty)
            cap = "HOLD: SAVE";
        vg_text(cap, x + SBT_W / 2, y + 33, VG_SMALL, on ? 0x202020 : i == SB_AB && pk_dirty ? AMBER : 0x5A5A66, VG_CENTER);
    }
}

/* the XY pad while a hand plays it: over the groove above the hand, the first two settings of the effect encoders 1
 * and 2 turn as a point in a square (sideways the first, up the second), their names and values, and which encoders */
static void stage_pad(void)
{
    static const char *const AX[2] = {"SIDEWAYS - ENC 1", "UP AND DOWN - ENC 2"};
    int p = xy_p, k, fx, i, x, y, px, py, s = 134, n[2] = {-1, -1}, cx, cy;
    if (p < 0 || p >= 10 || sp_xy[p] != 2)
        return;
    k = pk_k.pad;                        /* the key encoders 1 and 2 turn: the one dragged, or with two held the last
                                          * pressed, as on the device */
    if (k < 0 || k >= PV_NKEYS)
        k = sp_k[p];
    if (k < 0 || k >= PV_NKEYS)
        return;
    fx = pk_key_fx(k);
    x = clamp(sp_px[p] - 170, S_X0 + 8, S_X0 + S_W - 8 - 340);
    y = SW_Y - 2;
    vg_rect_a(x, y, 340, SW_H + 4, 0x000000, 0.86f);
    vg_frame(x, y, 340, SW_H + 4, 2, AMBER);
    vg_text(pv_fx[fx].name, x + 14, y + 6, VG_MED, AMBER, VG_LEFT);
    vg_text("LET GO: IT ENDS", x + 326, y + 8, VG_SMALL, DIM, VG_RIGHT);
    px = x + 14;
    py = y + 30;
    vg_rect(px, py, s, s, 0x1A1408);
    vg_rect(px + s / 2, py, 1, s, LINE);
    vg_rect(px, py + s / 2, s, 1, LINE);
    for (i = 0; i < 2; i++) {
        int id = pv_fxp[fx][i].name ? P_KEYP(k, i) : -1, tx = px + s + 16, ty = py + i * 70, f;
        char t[24];
        const pv_pinfo_t *pi;
        vg_text(AX[i], tx, ty, VG_SMALL, DIM, VG_LEFT);
        if (id < 0) {
            vg_text("-", tx, ty + 18, VG_MED | VG_X2, LINE, VG_LEFT);
            continue;
        }
        pi = pv_info(id);
        n[i] = pi->hi > pi->lo ? (pv_val[id] - pi->lo) * s / (pi->hi - pi->lo) : s / 2;
        txt_val(t, id, pv_val[id]);
        f = vg_text_width(t, VG_MED | VG_X2) > 162 ? VG_BIG : VG_MED | VG_X2;
        vg_text(pi->name, tx, ty + 14, VG_SMALL, TEXT, VG_LEFT);
        vg_text(t, tx, ty + 30, f, CYAN, VG_LEFT);
    }
    cx = px + (n[0] < 0 ? s / 2 : clamp(n[0], 0, s));
    cy = py + s - (n[1] < 0 ? s / 2 : clamp(n[1], 0, s));
    vg_rect(cx, py, 1, s, 0x7A5A20);
    vg_rect(px, cy, s, 1, 0x7A5A20);
    vg_circle((float)cx, (float)cy, 8.0f, AMBER);
}

void vibe_on_stage(uint16_t *fb, int w, int h)
{
    uint32_t now = aud_ms;
    int key = pk_k.pad, pg = pk_page_for(key);
    (void)fb;
    (void)w;
    (void)h;
    vg_clear(BG);
    stage_head(now);
    stage_scenes();
    stage_wave(now);
    stage_steps();
    stage_fx();
    stage_line(pg, key);
    stage_vals(now, pg, key);
    stage_buttons();
    stage_pad();
}
