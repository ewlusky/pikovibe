/* PIKOVIBE – the stage (SDK 23): the firmware's face on a big screen – the Playground in a browser, the plugin's window.
 * SPDX-License-Identifier: MIT – Copyright (c) 2026 Evan (ewlusky).
 *
 * A part of main.c (included there, once: it uses main.c's values and helpers). The stage is a view and a shortcut, never
 * the only way: every element is one control of the device, does exactly what that control does, and says which in the
 * line at the bottom when it is pressed. The VIBE itself shows no stage and misses nothing.
 *
 *   the waveform, the row under it   hold = that slice (pads 1-16); two fingers: retrigger
 *   the sixteen tiles                hold = that effect (K5 FX: the pads); right-click or SHIFT-click: it stays on
 *   the ring                         the tape loop: a click = REC (SHIFT-click: until clicked again); under it F1-F6 of K4
 *   IN and GRAB beside the ring      the input (INPUT, encoder 1) · keep the bars just played (ENTER / DATA push on K4)
 *   the dial                         BREAK (encoder B); beside it the five chances it moves (K3 CHAOS), each one settable
 *   the six tabs, the four rows      K1-K6 and encoders 1-4, as on the display
 *   the header                       sample (A) · PLAY · STOP · HALF (F1) · REV (F5) · LATCH (F3 on FX) · tempo (DATA)
 *   the wheel                        turns what was touched last */

#define SWV_X  32                       /* the waveform */
#define SWV_Y  70
#define SWV_W  896
#define SWV_H  144
#define SROW_Y 222                      /* the sixteen slices */
#define SROW_H 26
#define SLAB_Y 250                      /* a line of names */
#define SFX_X  32                       /* the effect tiles: 4 x 4 */
#define SFX_Y  272
#define SFX_W  114
#define SFX_H  57
#define RG_CX  628                      /* the tape's ring */
#define RG_CY  354
#define RG_R   80
#define RG_IN  44
#define RG_S   172                      /* the square it is drawn in */
#define SGB_X  692                      /* GRAB, beside the ring (the input's switch is on its other side) */
#define SGB_W  44
#define STB_X  508                      /* the tape's six keys: 3 x 2 */
#define STB_Y  444
#define STB_W  70
#define STB_H  29
#define SDL_CX 786                      /* the BREAK dial */
#define SDL_CY 326
#define SDL_R  40
#define SCH_X  852                      /* the five chances */
#define SCH_Y  282
#define SCH_H  74
#define STAB_X 736                      /* the six pages: 3 x 2 */
#define STAB_Y 384
#define STAB_W 64
#define STAB_H 21
#define SKN_Y  430                      /* the four values of the page */
#define SKN_H  18

enum { SK_NONE, SK_SLICE, SK_FX, SK_DIAL, SK_TEMPO, SK_CHAOS, SK_KNOB };
static struct { uint8_t kind, id; int16_t x, y; float acc; } sp[10];   /* what each pointer holds */
static int st_wk = SK_DIAL, st_wi;                     /* the wheel turns what was touched last */
static char st_hint[112]; static uint64_t st_hint_until;
static const int CHAOS_P[5] = { P_JUMP, P_RETRIG, P_TUNNEL, P_REVERSE, P_GATEPROB };
static const char *const CHAOS_L[5] = { "J", "R", "T", "V", "G" };
static const char *const CHAOS_H[5] = { "JUMP  ·  K3 CHAOS, ENCODER 1", "RETRIG  ·  K3 CHAOS, ENCODER 2", "TUNNEL  ·  K3 CHAOS, ENCODER 3",
  "REVERSE  ·  K3 CHAOS, ENCODER 4", "GATE CHANCE  ·  K2 TONE, ENCODER 4" };

static void st_say(const char *a, const char *b, const char *c)
{
  scpy(st_hint, a, sizeof st_hint);
  if (b) { scat(st_hint, "  ·  ", sizeof st_hint); scat(st_hint, b, sizeof st_hint); }
  if (c) scat(st_hint, c, sizeof st_hint);
  st_hint_until = vibe_frames() + (uint64_t)(6.0f * g_sr);
}
static const char *note_name(int n, char *b)           /* 48 = C3, as the VIBE counts */
{
  static const char *const NN[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
  char t[8]; scpy(b, NN[n % 12], 8); scat(b, vg_itoa(n / 12 - 1, t), 8); return b;
}
static int st_in(int x, int y, int rx, int ry, int rw, int rh) { return x >= rx && x < rx + rw && y >= ry && y < ry + rh; }
static void st_fit(char *b, int font, int maxw)        /* a text too wide loses its end */
{
  int n = 0; while (b[n]) n++;
  while (n > 1 && vg_text_width(b, font) > maxw) { n--; while (n > 1 && ((unsigned char)b[n] & 0xC0) == 0x80) n--; b[n] = 0; }
}

/* ---- what is where ---------------------------------------------------------------------------------------------- */
static int st_slice_at(int x, int y, int *row)
{
  *row = 0;
  if (x < SWV_X || x >= SWV_X + SWV_W) return -1;
  if (y >= SROW_Y - 2 && y < SROW_Y + SROW_H + 2) { *row = 1; return (x - SWV_X) / 56; }
  if (y >= SWV_Y && y < SWV_Y + SWV_H) { int beats = pv_st.beats > 0 ? pv_st.beats : 16; return (x - SWV_X) * beats / SWV_W; }
  return -1;
}
static int st_fx_at(int x, int y)
{
  if (x < SFX_X || y < SFX_Y) return -1;
  int c = (x - SFX_X) / SFX_W, r = (y - SFX_Y) / SFX_H;
  return c < 4 && r < 4 ? r * 4 + c : -1;
}
static void st_slices_update(void)
{
  uint32_t m = 0;
  for (int i = 0; i < 10; i++) if (sp[i].kind == SK_SLICE && sp[i].id < 16) m |= 1u << sp[i].id;
  st_slices = m; held_update();
}
static void st_release(int p)
{
  int was = sp[p].kind; sp[p].kind = SK_NONE;
  if (was == SK_FX) fx_press(sp[p].id, 0);
  if (was == SK_SLICE) st_slices_update();
}
static void stage_let_go(void) { for (int i = 0; i < 10; i++) st_release(i); }   /* every finger off the stage */
static void st_sample(int d)                           /* encoder A, a step – round the samples that are there */
{
  int n = 0; for (int i = 0; i < PV_SLOTS; i++) if (pv_slots[i].valid) n++;
  if (n < 1) n = 1;
  int v = (int)pget(P_SAMPLE) % n + d; if (v < 0) v = n - 1; if (v >= n) v = 0;
  pset(P_SAMPLE, (float)v);
}
static void st_chaos_set(int k, int y)
{
  float v = 1.0f - (float)(y - SCH_Y) / (float)SCH_H;
  pset(CHAOS_P[k], vd_clamp(v, 0, 1)); param_changed(CHAOS_P[k]);
}

static void st_down(int p, int x, int y, int mods)
{
  int alt = mods & (VIBE_STAGE_MOD_SHIFT | VIBE_STAGE_MOD_RIGHT), row, s; char t[16], n[8];
  st_release(p);
  sp[p].x = (int16_t)x; sp[p].y = (int16_t)y; sp[p].acc = 0;
  if (y < 64) {                                        /* the header */
    if (st_in(x, y, 212, 6, 46, 52)) { st_sample(-1); st_say("SAMPLE", "ENCODER A", 0); }
    else if (st_in(x, y, 428, 6, 46, 52)) { st_sample(1); st_say("SAMPLE", "ENCODER A", 0); }
    else if (st_in(x, y, 488, 10, 44, 44)) { play_press(); st_say("PLAY, FROM THE TOP", "THE PLAY KEY", 0); }
    else if (st_in(x, y, 532, 10, 44, 44)) { if (stop_press()) st_say("ALL LET GO", "STOP, AND STOP AGAIN WHILE IT STANDS STILL", 0); else st_say("STOP", "THE STOP KEY", 0); }
    else if (st_in(x, y, 588, 16, 52, 32)) { toggle(P_HALF); st_say("HALF TIME", "F1", 0); }
    else if (st_in(x, y, 640, 16, 52, 32)) { toggle(P_DIR); st_say("THE BREAK BACKWARDS", "F5", 0); }
    else if (st_in(x, y, 692, 16, 56, 32)) {
      fx_latch_mode = !fx_latch_mode; if (!fx_latch_mode) fx_latched = 0;
      fx_update(); st_say(fx_latch_mode ? "LATCH: EFFECTS STAY ON" : "LATCH OFF", "F3 ON K5 FX", 0);
    }
    else if (x >= 760) { sp[p].kind = SK_TEMPO; st_wk = SK_TEMPO; st_say("TEMPO", "DATA  ·  DRAG UP AND DOWN, OR THE WHEEL", 0); }
    return;
  }
  s = st_slice_at(x, y, &row);
  if (s >= 0) {
    int beats = pv_st.beats > 0 ? pv_st.beats : 16;
    if (s >= 16 || (!row && beats > 16)) { if (!row) { pv_send(C_TAP, s, 0); st_say("A JUMP TO THAT SLICE", "TOUCH THE WAVEFORM", 0); } return; }
    sp[p].kind = SK_SLICE; sp[p].id = (uint8_t)s; st_slices_update();
    scpy(t, "SLICE ", sizeof t); scat(t, vg_itoa(s + 1, n), sizeof t);
    scpy(st_hint, t, sizeof st_hint); scat(st_hint, "  ·  PAD ", sizeof st_hint); scat(st_hint, n, sizeof st_hint);
    scat(st_hint, "  ·  KEY ", sizeof st_hint); scat(st_hint, note_name(48 + s, n), sizeof st_hint);
    scat(st_hint, "  ·  TWO HELD: RETRIGGER", sizeof st_hint); st_hint_until = vibe_frames() + (uint64_t)(6.0f * g_sr);
    return;
  }
  if (x < SFX_X + 4 * SFX_W && y >= SFX_Y && y < SFX_Y + 4 * SFX_H) {   /* an effect */
    int c = st_fx_at(x, y); if (c < 0) return;
    if (alt) fx_toggle(c);
    else { fx_press(c, 1); if (!fx_latch_mode) { sp[p].kind = SK_FX; sp[p].id = (uint8_t)c; } }
    scpy(st_hint, FX_NAME[c], sizeof st_hint); scat(st_hint, "  ·  K5 FX: PAD ", sizeof st_hint); scat(st_hint, vg_itoa(c + 1, n), sizeof st_hint);
    scat(st_hint, "  ·  ELSEWHERE SHIFT + PAD  ·  KEY ", sizeof st_hint); scat(st_hint, note_name(64 + c, n), sizeof st_hint);
    st_hint_until = vibe_frames() + (uint64_t)(6.0f * g_sr);
    return;
  }
  if (st_in(x, y, 508, 272, 60, 26)) {                 /* the input: off, heard and recorded, recorded only */
    int v = ((int)pget(P_INPUT) + 1) % 3; pset(P_INPUT, (float)v); param_changed(P_INPUT);
    st_say(v == 0 ? "INPUT OFF" : v == 1 ? "INPUT ON: HEARD AND RECORDED" : "INPUT ON: RECORDED, NOT HEARD", "K4 TWICE (INPUT), ENCODER 1", 0);
    return;
  }
  if (st_in(x, y, SGB_X - 4, 270, SGB_W + 8, 30)) {    /* GRAB: the bars just played stay */
    tape_grab(); st_say("GRAB: KEEP THE BARS JUST PLAYED", "K4 TAPE: ENTER / DATA PUSH  ·  PEDAL (SETUP)", 0);
    return;
  }
  { int dx = x - RG_CX, dy = y - RG_CY;                /* the ring: REC */
    if (dx * dx + dy * dy <= (RG_R + 4) * (RG_R + 4)) { tape_rec(alt || shift); st_say("THE TAPE RECORDS", "THE REC KEY  ·  SHIFT + REC: UNTIL PRESSED AGAIN  ·  PEDAL", 0); return; } }
  if (st_in(x, y, STB_X, STB_Y, 3 * STB_W, 2 * STB_H)) {   /* the tape's keys */
    int k = (x - STB_X) / STB_W + 3 * ((y - STB_Y) / STB_H);
    static const char *const TK[6] = { "THE TAPE RECORDS", "THE TAPE: HEARD OR NOT", "THE TAPE BEFORE THE LAST TAKE", "A BLANK TAPE (PRESS TWICE)",
      "THE BREAK: HEARD OR NOT", "THE TAPE BECOMES A SAMPLE, CUT ON ITS HITS" };
    if (k == 0) tape_rec(alt || shift); else tape_key(k);
    scpy(t, "K4 TAPE, F", sizeof t); scat(t, vg_itoa(k + 1, n), sizeof t); st_say(TK[k], t, 0);
    return;
  }
  { int dx = x - SDL_CX, dy = y - SDL_CY;              /* the dial */
    if (dx * dx + dy * dy <= (SDL_R + 14) * (SDL_R + 14)) { sp[p].kind = SK_DIAL; st_wk = SK_DIAL; st_say("BREAK: EVERY CHANCE AND THE FOLD AT ONCE", "ENCODER B  ·  DRAG UP AND DOWN, OR THE WHEEL", 0); return; } }
  if (st_in(x, y, SCH_X - 2, SCH_Y - 6, 5 * 16, SCH_H + 26)) {   /* a chance */
    int k = (x - SCH_X + 2) / 16; if (k > 4) k = 4;
    sp[p].kind = SK_CHAOS; sp[p].id = (uint8_t)k; st_wk = SK_CHAOS; st_wi = k; st_chaos_set(k, y); st_say(CHAOS_H[k], 0, 0);
    return;
  }
  if (st_in(x, y, STAB_X, STAB_Y, 3 * STAB_W, 2 * STAB_H)) {     /* a page */
    int k = (x - STAB_X) / STAB_W + 3 * ((y - STAB_Y) / STAB_H);
    open_k(k);
    scpy(t, "K", sizeof t); scat(t, vg_itoa(k + 1, n), sizeof t); st_say(VIEW_NAME[view()], t, ALT[k] >= 0 ? "  ·  AGAIN: THE PAGE BEHIND IT" : 0);
    return;
  }
  if (st_in(x, y, STAB_X, SKN_Y, 192, 4 * SKN_H)) {    /* one of the page's four values */
    int c = (y - SKN_Y) / SKN_H, v = view(), pr = VIEW_P[v][c];
    if (v == V_LOAD && c > 0) return;
    sp[p].kind = SK_KNOB; sp[p].id = (uint8_t)c; st_wk = SK_KNOB; st_wi = c;
    scpy(t, "ENCODER ", sizeof t); scat(t, vg_itoa(c + 1, n), sizeof t);
    st_say(pr >= 0 ? PARAMS[pr].name : v == V_LOAD ? "The file" : pr == -2 ? "Length" : "Step slice", t, "  ·  DRAG LEFT AND RIGHT, OR THE WHEEL");
    return;
  }
}
static void st_move(int p, int x, int y)
{
  int row, s;
  switch (sp[p].kind) {
  case SK_SLICE:
    s = st_slice_at(x, y, &row);
    if (s >= 0 && s < 16 && s != sp[p].id) { sp[p].id = (uint8_t)s; st_slices_update(); }
    break;
  case SK_FX: if (!fx_latch_mode) { int c = st_fx_at(x, y); if (c >= 0 && c != sp[p].id) { fx_press(sp[p].id, 0); sp[p].id = (uint8_t)c; fx_press(c, 1); } } break;   /* (LATCH switched on meanwhile: it keeps the one it holds) */
  case SK_DIAL: if (y != sp[p].y) { turn(P_BREAK, (float)(sp[p].y - y) / 2.5f); sp[p].y = (int16_t)y; } break;
  case SK_TEMPO: { sp[p].acc += (float)(sp[p].y - y) / 4.0f; sp[p].y = (int16_t)y; int d = (int)sp[p].acc; if (d) { sp[p].acc -= (float)d; turn(P_TEMPO, (float)d); } break; }
  case SK_CHAOS: st_chaos_set(sp[p].id, y); break;
  case SK_KNOB: { sp[p].acc += (float)(x - sp[p].x) / 5.0f; sp[p].x = (int16_t)x; int d = (int)sp[p].acc; if (d) { sp[p].acc -= (float)d; encoder_turn(VE_1 + sp[p].id, (float)d); } break; }
  default: break;
  }
}
static void stage_event(const vibe_event *e)
{
  int p = e->midi[0] < 10 ? e->midi[0] : 9, x = VIBE_STAGE_X(e), y = VIBE_STAGE_Y(e);
  switch (e->id) {
  case VIBE_STAGE_DOWN: st_down(p, x, y, e->midi[1]); break;
  case VIBE_STAGE_MOVE: st_move(p, x, y); break;
  case VIBE_STAGE_UP: st_release(p); break;
  case VIBE_STAGE_WHEEL:
    if (st_wk == SK_TEMPO) turn(P_TEMPO, e->value);
    else if (st_wk == SK_CHAOS) turn(CHAOS_P[st_wi], e->value * 2.0f);
    else if (st_wk == SK_KNOB) encoder_turn(VE_1 + st_wi, e->value);
    else turn(P_BREAK, e->value * 2.0f);
    break;
  case VIBE_STAGE_HIDDEN: stage_let_go(); break;
  default: break;
  }
}

/* ---- the ring: the tape as a loop, the clock's one at twelve o'clock, the head going round ------------------------- */
static uint16_t rg_col[RG_S * RG_S];                   /* the column of the tape's overview a pixel shows (twelve = 0, clockwise) */
static uint16_t rg_d4[RG_S * RG_S];                    /* its distance from the centre, in quarter pixels */
static int rg_ready;
static float turn_of(float y, float x)                 /* atan2 in turns, good to a tenth of a degree */
{
  float ax = x < 0 ? -x : x, ay = y < 0 ? -y : y, mx = ax > ay ? ax : ay, mn = ax > ay ? ay : ax;
  if (mx < 1e-9f) return 0;
  float a = mn / mx, s = a * a, r = ((-0.0464964749f * s + 0.15931422f) * s - 0.327622764f) * s * a + a;
  if (ay > ax) r = 1.57079637f - r;
  if (x < 0) r = 3.14159274f - r;
  if (y < 0) r = -r;
  return r * (1.0f / 6.28318531f);
}
static void st_ring(uint16_t *fb)
{
  char t[24], b[48];
  if (!rg_ready) {
    for (int j = 0; j < RG_S; j++) for (int i = 0; i < RG_S; i++) {
      float dx = (float)i + 0.5f - RG_S / 2, dy = (float)j + 0.5f - RG_S / 2, a = turn_of(dx, -dy);
      if (a < 0) a += 1.0f;
      int c = (int)(a * PV_OVERVIEW); if (c >= PV_OVERVIEW) c = PV_OVERVIEW - 1;
      rg_col[j * RG_S + i] = (uint16_t)c; rg_d4[j * RG_S + i] = (uint16_t)(vd_sqrt(dx * dx + dy * dy) * 4.0f + 0.5f);
    }
    rg_ready = 1;
  }
  int rec = pv_st.tape_rec, has = pv_st.tape_has, first = rec == TR_FIRST || rec == TR_CLOSING, e8 = pv_st.tape_e8;
  int len = pv_st.tape_len > 0 ? pv_st.tape_len : 1, show = has || first;
  int one = has ? (int)((int64_t)pv_st.tape_off * PV_OVERVIEW / len) % PV_OVERVIEW : 0;
  const int mid4 = (RG_R + RG_IN) * 2, half = (RG_R - RG_IN) / 2;
  static uint8_t out4[PV_OVERVIEW], in4[PV_OVERVIEW];
  for (int c = 0; c < PV_OVERVIEW; c++) {              /* the waveform's two sides: outwards and inwards, a thin line at least */
    out4[c] = (uint8_t)(3 + (show ? tov_hi[c] : 0) * (half - 3) * 4 / 128);
    in4[c] = (uint8_t)(3 + (show ? tov_lo[c] : 0) * (half - 3) * 4 / 128);
  }
  uint16_t band = VIBE_HEX(rec ? 0x2C121D : PANEL), rim = VIBE_HEX(PINK), heard = VIBE_HEX(0x2F7FB0);
  int garc = 0, ghead = 0, grev = (int)pget(P_TAPE_SPEED) < 3;   /* GRAB: how much of the loop it would make is there – a line behind the head */
  if (!rec && pv_st.grab_len > 0 && pv_st.grab_fill >= pv_grab_min(pv_st.grab_len)) {
    garc = (int)((int64_t)pv_st.grab_fill * PV_OVERVIEW / pv_st.grab_len); if (garc > PV_OVERVIEW) garc = PV_OVERVIEW;
    ghead = (int)(pv_st.grab_pos * (float)PV_OVERVIEW); if (ghead >= PV_OVERVIEW) ghead = PV_OVERVIEW - 1; if (ghead < 0) ghead = 0;
  }
  uint16_t wave = VIBE_HEX(!show ? 0x2A2A33 : rec ? 0xFF8FB0 : (pv_tape_mute ? 0x5A5A66 : 0xD8C06A));
  for (int j = 0; j < RG_S; j++) {
    uint16_t *row = fb + (RG_CY - RG_S / 2 + j) * SW + (RG_CX - RG_S / 2);
    const uint16_t *cc = rg_col + j * RG_S, *dd = rg_d4 + j * RG_S;
    for (int i = 0; i < RG_S; i++) {
      int d = dd[i];
      if (d < RG_IN * 4 || d > RG_R * 4 + 12) continue;
      int c = cc[i] + one; if (c >= PV_OVERVIEW) c -= PV_OVERVIEW;
      if (d > RG_R * 4) {                                                /* a rim while it records – else what it has heard */
        if (rec) row[i] = rim;
        else if (garc && d > RG_R * 4 + 4) { int k = grev ? c - ghead : ghead - c; if (k < 0) k += PV_OVERVIEW; if (k < garc) row[i] = heard; }
        continue;
      }
      int rel = d - mid4;
      row[i] = (rel >= 0 ? rel <= out4[c] : -rel <= in4[c]) ? wave : band;
    }
  }
  if (has && e8 > 0) {
    int div = e8 > 16 ? 8 : (e8 > 4 ? 2 : 1);          /* bars, quarters or eighths: whatever gives a few marks */
    for (int i = 0; i < e8; i += div) {
      float a = (float)i / (float)e8, sx = vd_sin(a), cy = -vd_sin(a + 0.25f);
      vg_line(RG_CX + sx * (RG_IN - 7), RG_CY + cy * (RG_IN - 7), RG_CX + sx * (RG_IN - 2), RG_CY + cy * (RG_IN - 2), 2, i ? 0x4A4A55 : TEXT);
    }
    float th = pv_st.tape_pos - (float)pv_st.tape_off / (float)len; th -= (float)(int)th; if (th < 0) th += 1.0f;
    float sx = vd_sin(th), cy = -vd_sin(th + 0.25f);
    vg_line(RG_CX + sx * (RG_IN + 1), RG_CY + cy * (RG_IN + 1), RG_CX + sx * (RG_R + 3), RG_CY + cy * (RG_R + 3), 3, TEXT);
    vg_circle(RG_CX + sx * (RG_R + 3), RG_CY + cy * (RG_R + 3), 4.5f, rec ? PINK : YELLOW);
  }
  vg_tri(RG_CX - 5, RG_CY - RG_R - 10, RG_CX + 6, RG_CY - RG_R - 10, RG_CX + 0.5f, RG_CY - RG_R - 3, show ? TEXT : DIM);   /* the clock's one */
  /* in its middle: what the tape is */
  const char *l1 = "BLANK", *l2 = "CLICK: REC"; uint32_t c1 = DIM, c2 = DIM;
  if (rec == TR_FIRST) { scpy(b, vg_ftoa((float)pv_st.tape_len / PV_RATE, 1, t), sizeof b); scat(b, " s", sizeof b); l1 = b; c1 = PINK; l2 = "REC: CLOSE"; c2 = PINK; }
  else if (rec == TR_CLOSING) { l1 = "..."; c1 = PINK; l2 = "ON THE BAR"; c2 = PINK; }
  else if (has) {
    if (e8 >= 8 && e8 % 8 == 0) { scpy(b, vg_itoa(e8 / 8, t), sizeof b); scat(b, e8 == 8 ? " BAR" : " BARS", sizeof b); }
    else { scpy(b, vg_itoa(e8, t), sizeof b); scat(b, "/8", sizeof b); }
    l1 = b; c1 = TEXT;
    if (rec) { l2 = "RECORDING"; c2 = PINK; }
    else if (pv_tape_mute) l2 = "MUTED";
    else { static char bp[24]; scpy(bp, vg_ftoa(pv_st.tape_bpm, 1, t), sizeof bp); scat(bp, " BPM", sizeof bp); l2 = bp; }
  } else if (pv_st.tape_erasing) { l1 = "..."; l2 = "ERASING"; }
  vg_text(l1, RG_CX, RG_CY - 22, VG_BIG, c1, VG_CENTER);
  vg_text(l2, RG_CX, RG_CY + 5, VG_SMALL, c2, VG_CENTER);
}

/* ---- the picture ------------------------------------------------------------------------------------------------ */
static void st_chip(int x, int w, const char *t, uint32_t c, int on)
{
  vg_round(x, 20, w, 24, 6, on ? c : PANEL);
  vg_text(t, x + w / 2, 24, VG_SMALL, on ? 0x000000 : DIM, VG_CENTER);
}
static void st_meter(int x, int y, int h, float peak, uint32_t c)
{
  vg_rect(x, y, 10, h, PANEL);
  int m = (int)(peak * (float)h); if (m > h) m = h; if (m < 0) m = 0;
  vg_rect(x, y + h - m, 10, m, peak > 0.89f ? PINK : c);
}
static int knob_row(int v, int c, const char **nm, char *b, int max, float *v01)   /* encoder c + 1 on page v: its name, its value */
{
  char t[16]; int p = VIEW_P[v][c];
  b[0] = 0; *v01 = 0; *nm = "";
  if (p >= 0) { *nm = PARAMS[p].name; value_text(p, b, max); *v01 = (pget(p) - PARAMS[p].min) / (PARAMS[p].max - PARAMS[p].min); return 1; }
  if (p == -2) { *nm = "Length"; scpy(b, vg_itoa(pv_st.seq_len, t), max); *v01 = pv_st.seq_len / 128.0f; return 1; }
  if (p == -3) { int bb = pv_st.beats > 0 ? pv_st.beats : 16, in = seq_cur < pv_st.seq_len;
    *nm = "Step slice"; scpy(b, in ? vg_itoa(pv_st.seq[seq_cur] % bb + 1, t) : "–", max); *v01 = in ? (float)(pv_st.seq[seq_cur] % bb) / (float)bb : 0; return 1; }
  if (v == V_LOAD && c == 0) { *nm = "File"; scpy(b, nlines ? field(lines[sel < nlines ? sel : 0], 2) : "–", max); *v01 = nlines > 1 ? (float)sel / (float)(nlines - 1) : 0; return 1; }
  return 0;
}

void vibe_on_stage(uint16_t *fb, int w, int h)
{
  (void)w; (void)h;
  char t[32], b[96];
  int v = view(), beats = pv_st.beats > 0 ? pv_st.beats : 16, cur_s = pv_st.beat % 16;
  uint32_t bits = pv_fx_bits;
  st_live = 30;
  vg_clear(BG);

  /* the header: the name, the sample, the transport, three switches, the tempo */
  { int lw = vg_text("PIKO", 20, 4, VG_BIG | VG_X2, ACCENT, VG_LEFT); vg_text("VIBE", 20 + lw, 4, VG_BIG | VG_X2, TEXT, VG_LEFT); }
  vg_round(212, 8, 262, 48, 8, PANEL);
  vg_tri(226, 32, 238, 22, 238, 42, DIM); vg_tri(460, 32, 448, 22, 448, 42, DIM);
  value_text(P_SAMPLE, b, sizeof b); fit_dots(b, sizeof b, VG_BIG, 190);
  vg_text(b, 343, 9, VG_BIG, TEXT, VG_CENTER);
  vg_text("SAMPLE  ·  A", 343, 36, VG_SMALL, DIM, VG_CENTER);
  vg_round(490, 12, 40, 40, 8, PANEL);
  vg_tri(504, 21, 504, 43, 521, 32, pv_st.muted ? DIM : ((pv_st.beat_total & 1) ? GREEN : 0x2F8C45));
  vg_round(534, 12, 40, 40, 8, PANEL); vg_rect(547, 25, 14, 14, pv_st.muted ? PINK : DIM);
  st_chip(590, 48, "HALF", TEXT, pget(P_HALF) > 0.5f); st_chip(642, 48, "REV", YELLOW, pget(P_DIR) > 0.5f); st_chip(694, 52, "LATCH", VIOLET, fx_latch_mode);
  { float bp = pv_st.bpm; int x10 = (int)(bp * 10.0f + 0.5f);
    scpy(b, x10 % 10 && bp < 400 ? vg_ftoa(bp, 1, t) : vg_itoa((int)(bp + 0.5f), t), sizeof b); }
  vg_text(b, 884, 4, VG_BIG | VG_X2, pv_st.muted ? DIM : TEXT, VG_RIGHT);
  vg_text(pv_st.clock_src == CLK_DAW ? "DAW" : pv_st.clock_src == CLK_EXT ? "CLK" : "BPM", 890, 12, VG_SMALL, pv_st.clock_src ? TEAL : DIM, VG_LEFT);
  vg_text("DATA", 890, 31, VG_SMALL, 0x4A4A55, VG_LEFT);
  st_meter(934, 10, 44, pv_st.peak, GREEN);

  /* the waveform: the slices, where each one's hit is, what is held, where it plays */
  { int slot = pv_st.slot; pv_slot *s = &pv_slots[slot]; int mid = SWV_Y + SWV_H / 2;
    vg_round(SWV_X - 8, SWV_Y - 6, SWV_W + 16, SWV_H + 12, 8, PANEL);
    if (!s->valid) vg_text("LOADING …", SWV_X + SWV_W / 2, mid - 13, VG_BIG, DIM, VG_CENTER);
    else {
      int sb = pv_st.beat % beats, len = pv_st.len > 0 ? pv_st.len : 1, off = pget(P_MUTE_BREAK) > 0.5f;   /* (not heard: dark) */
      for (int i = 0; i < beats && i < 16; i++) if ((pv_held >> i) & 1) vg_rect_a(SWV_X + i * SWV_W / beats, SWV_Y, SWV_W / beats, SWV_H, YELLOW, 0.22f);
      if (!pv_st.muted) vg_rect_a(SWV_X + sb * SWV_W / beats, SWV_Y, SWV_W / beats + 1, SWV_H, pv_st.retrig ? PINK : ACCENT, off ? 0.10f : 0.24f);
      for (int c = 0; c < PV_OVERVIEW; c++) {
        int hi = s->ov_hi[c] * (SWV_H / 2 - 3) / 128, lo = s->ov_lo[c] * (SWV_H / 2 - 3) / 128, in = (c * beats / PV_OVERVIEW) == sb && !pv_st.muted;
        vg_rect(SWV_X + c * 2, mid - hi, 2, hi + lo + 1, off ? (in ? 0x6E6E7A : 0x3E3E48) : (in ? TEXT : 0x8A8A96));
      }
      for (int i = 1; i < beats; i++) vg_rect(SWV_X + i * SWV_W / beats, SWV_Y, 1, SWV_H, i % 4 ? LINE : 0x3C3C48);
      if (pget(P_CUT) > 0.5f && s->cuts == s->beats * 2 && s->len > 0 && beats == s->beats)
        for (int i = 0; i < beats; i++) { int px = (int)((int64_t)pv_cuts[slot][i * 2] * SWV_W / s->len); vg_rect(SWV_X + px, SWV_Y, 3, 10, ACCENT); }
      vg_rect(SWV_X + (int)((int64_t)pv_st.frame * SWV_W / len), SWV_Y - 3, 3, SWV_H + 6, off ? 0x7A3A1A : ACCENT);
      if (off) vg_text("BREAK MUTED  ·  THE CLOCK RUNS ON", SWV_X + SWV_W - 6, SWV_Y + SWV_H - 20, VG_SMALL, DIM, VG_RIGHT);
    }
  }
  for (int i = 0; i < 16; i++) {
    int x = SWV_X + i * 56, on = i == cur_s && !pv_st.muted, hd = (pv_held >> i) & 1;
    uint32_t c = hd ? YELLOW : on ? (pv_st.retrig ? PINK : ACCENT) : (i < beats ? 0x26262E : 0x141418);
    vg_round(x + 2, SROW_Y, 52, SROW_H, 5, c);
    if (i < beats) vg_text(vg_itoa(i + 1, t), x + 28, SROW_Y + 4, VG_MED, hd || on ? 0x000000 : DIM, VG_CENTER);
  }

  /* the names of what lies below */
  vg_text("PUNCH-IN EFFECTS  ·  HOLD ONE  ·  K5 FX: THE PADS  ·  KEYS E4-G5", SFX_X, SLAB_Y, VG_SMALL, DIM, VG_LEFT);
  vg_text("TAPE LOOP  ·  K4", 508, SLAB_Y, VG_SMALL, DIM, VG_LEFT);
  vg_text("BREAK  ·  B", STAB_X, SLAB_Y, VG_SMALL, DIM, VG_LEFT);
  vg_text("CHAOS  ·  K3", 928, SLAB_Y, VG_SMALL, DIM, VG_RIGHT);

  /* the sixteen effects */
  { int lead = pv_fx_src;
    for (int i = 0; i < FX_COUNT; i++) {
      int x = SFX_X + (i % 4) * SFX_W, y = SFX_Y + (i / 4) * SFX_H, on = (bits >> i) & 1;
      uint32_t c = i > FX_DOUBLE ? TEAL : (i == FX_STUTTER ? PINK : VIOLET);
      int big = vg_text_width(FX_NAME[i], VG_BIG) <= SFX_W - 8;
      vg_round(x, y, SFX_W - 4, SFX_H - 4, 7, on ? c : PANEL);
      if (!on) vg_rect(x + 9, y + SFX_H - 14, 16, 3, c);
      if (on && i == lead) vg_frame(x, y, SFX_W - 4, SFX_H - 4, 2, TEXT);
      vg_text(FX_NAME[i], x + (SFX_W - 4) / 2, y + (big ? 9 : 14), big ? VG_BIG : VG_MED, on ? 0x000000 : TEXT, VG_CENTER);
      vg_text(vg_itoa(i + 1, t), x + SFX_W - 13, y + SFX_H - 24, VG_SMALL, on ? 0x000000 : 0x4A4A55, VG_RIGHT);
      if ((fx_latched >> i) & 1) vg_rect(x + SFX_W - 17, y + 8, 6, 6, 0x000000);
    }
  }

  /* the tape: the input's switch and level, the ring, its six keys */
  { int in = (int)pget(P_INPUT);
    vg_round(508, 274, 58, 22, 6, in ? GREEN : PANEL);
    vg_text(in == 0 ? "IN: OFF" : in == 1 ? "IN: THRU" : "IN: TAPE", 537, 277, VG_SMALL, in ? 0x000000 : DIM, VG_CENTER);
    st_meter(510, 306, 126, pv_st.in_peak, GREEN); st_meter(524, 306, 126, pv_st.tape_peak, YELLOW);
    { int gl = pv_st.grab_len, gf = pv_st.grab_fill, ok = gf >= pv_grab_min(gl), full = ok && gf >= gl;   /* GRAB: lit when all it would take is there */
      vg_round(SGB_X, 274, SGB_W, 22, 6, grb.state ? TEXT : full ? SKY : PANEL);
      if (ok && !full && !grb.state) vg_rect(SGB_X + 5, 291, (int)((int64_t)gf * (SGB_W - 10) / (gl > 0 ? gl : 1)), 2, SKY);
      vg_text("GRAB", SGB_X + SGB_W / 2, 277, VG_SMALL, full || grb.state ? 0x000000 : ok ? TEXT : DIM, VG_CENTER); }
    st_ring(fb);
    for (int k = 0; k < 6; k++) {
      int x = STB_X + (k % 3) * STB_W, y = STB_Y + (k / 3) * STB_H, on = soft_on(V_TAPE, k);
      vg_round(x, y, STB_W - 4, STB_H - 3, 6, on ? (k == 0 || k == 3 ? PINK : YELLOW) : PANEL);
      vg_text(SOFT_TAPE[k], x + (STB_W - 4) / 2, y + 5, VG_BOLD, on ? 0x000000 : TEXT, VG_CENTER);
    }
  }

  /* BREAK, and the five chances it moves */
  { float br = pget(P_BREAK); const float cx = SDL_CX, cy = SDL_CY, R = SDL_R; int drag = 0;
    for (int i = 0; i < 10; i++) if (sp[i].kind == SK_DIAL) drag = 1;
    vg_circle(cx, cy, R, PANEL);
    for (int i = 0; i <= 24; i++) {
      float a = 0.375f + 0.75f * (float)i / 24.0f, s = vd_sin(a), c = vd_sin(a + 0.25f);
      vg_line(cx + c * (R + 5), cy + s * (R + 5), cx + c * (R + 12), cy + s * (R + 12), 3, br > 0.004f && (float)i / 24.0f <= br ? ACCENT : 0x34343E);
    }
    { float a = 0.375f + 0.75f * br, s = vd_sin(a), c = vd_sin(a + 0.25f);
      vg_line(cx + c * (R - 15), cy + s * (R - 15), cx + c * (R - 4), cy + s * (R - 4), 5, drag ? TEXT : ACCENT); }
    vg_text(vg_itoa((int)(br * 100.0f + 0.5f), t), SDL_CX, SDL_CY - 14, VG_BIG, TEXT, VG_CENTER);
    for (int k = 0; k < 5; k++) {
      int x = SCH_X + k * 16, hh = (int)(vd_clamp(pget(CHAOS_P[k]), 0, 1) * (float)SCH_H + 0.5f);
      vg_rect(x, SCH_Y, 12, SCH_H, PANEL); vg_rect(x, SCH_Y + SCH_H - hh, 12, hh, PINK);
      vg_text(CHAOS_L[k], x + 6, SCH_Y + SCH_H + 3, VG_SMALL, DIM, VG_CENTER);
    }
  }

  /* the six pages and the four values of the one that is open: K1-K6 and encoders 1-4 */
  for (int i = 0; i < 6; i++) {
    int x = STAB_X + (i % 3) * STAB_W, y = STAB_Y + (i / 3) * STAB_H, on = i == kpage;
    vg_round(x, y, STAB_W - 3, STAB_H - 3, 5, on ? KCOL[i] : PANEL);
    vg_text(VIEW_NAME[on ? v : i], x + (STAB_W - 3) / 2, y, VG_SMALL, on ? 0x000000 : DIM, VG_CENTER);
    if (ALT[i] >= 0) vg_rect(x + STAB_W - 10, y + 3, 3, 3, on ? 0x000000 : KCOL[i]);
  }
  for (int c = 0; c < 4; c++) {
    const char *nm; float v01; int y = SKN_Y + c * SKN_H, mine = 0;
    for (int i = 0; i < 10; i++) if (sp[i].kind == SK_KNOB && sp[i].id == c) mine = 1;
    if (!knob_row(v, c, &nm, b, sizeof b, &v01)) continue;
    vg_text(vg_itoa(c + 1, t), STAB_X, y, VG_SMALL, KCOL[kpage], VG_LEFT);
    scpy(t, nm, sizeof t); st_fit(t, VG_SMALL, 66);
    vg_text(t, STAB_X + 12, y, VG_SMALL, mine ? TEXT : DIM, VG_LEFT);
    vg_rect(STAB_X + 82, y + 6, 46, 5, LINE); vg_rect(STAB_X + 82, y + 6, (int)(46 * vd_clamp(v01, 0, 1)), 5, KCOL[kpage]);
    st_fit(b, VG_SMALL, 58);
    vg_text(b, 928, y, VG_SMALL, TEXT, VG_RIGHT);
  }
  if (v == V_LOAD) vg_text("or drop a WAV onto the window", STAB_X, SKN_Y + 2 * SKN_H, VG_SMALL, DIM, VG_LEFT);

  /* the line at the bottom: what was said, what was pressed and which control of the device it is */
  vg_rect(SWV_X - 8, 506, SWV_W + 16, 1, LINE);
  if (toast_t > 0) vg_text(toast, SWV_X - 8, 513, VG_MED, YELLOW, VG_LEFT);
  else if (help) vg_text("HOME: THE CONTROLS ARE LISTED ON THE DISPLAY  ·  HOME AGAIN CLOSES THE LIST", SWV_X - 8, 513, VG_MED, SKY, VG_LEFT);   /* (the stage may stand alone: what HOME did is said here too) */
  else if (vibe_frames() < st_hint_until) vg_text(st_hint, SWV_X - 8, 513, VG_MED, TEXT, VG_LEFT);
  else vg_text("hold a slice or an effect  ·  click the ring: the tape records  ·  the wheel turns what was touched last", SWV_X - 8, 513, VG_SMALL, DIM, VG_LEFT);
  vg_text("Esc: the device", 936, 513, VG_SMALL, DIM, VG_RIGHT);
  if (shift) vg_text("SHIFT", 936 - vg_text_width("Esc: the device", VG_SMALL) - 14, 513, VG_SMALL, YELLOW, VG_RIGHT);
}
