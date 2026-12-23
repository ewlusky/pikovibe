/* PIKOVIBE for the FM-1 - the app's half of the contract with the fm1-base platform.
 * SPDX-License-Identifier: MIT - Copyright (c) 2026 Evan (ewlusky). */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "PIKOVIBE"
#define APP_TAGLINE "BREAKS, CUT LIVE"
#define APP_SPLASH_RGB RGB(255, 96, 150)
#define APP_PALETTE 2u                   /* gfx.c's cyan: values and the wave; the ghost is pink, your hands white */
#define APP_BLOCK 128u                   /* frames per audio block: 2.9 ms at 44.1 kHz. Half the platform's usual 256,
                                          * so a key is heard a block sooner (felucca-bsp's USB audio takes 128 too) */
#define APP_TOUCH                        /* velocity and pressure from the keys */
#define APP_TICK                         /* the keys are read 1,000 times a second in the timer interrupt, so the
                                          * screen and the main loop can never hold up a slice or a pad */
void app_tick(void);
#define APP_CANVAS_PX (240u * 64u)       /* the screen is drawn in strips of at most this many pixels (the splash: 64 rows) */
#define APP_BIG_FONT FONT_M              /* the splash's name in the middle face: 20 KB of flash for the breaks */
#define APP_OVERLOAD                     /* a block that took too long is counted and shown */
void app_overload(void);
#define APP_LOG                          /* the development readout over USB-MIDI (F0 7D 4C 47 F7): the render's own
                                          * time (the longest block, the average), its late blocks, what plays */
void app_log(void (*line)(const char *t));
/* a computer's recording over USB keeps a block more in hand (felucca-bsp chip/usb.c: the ring is written when a
 * render ends, so it must last through the render; plain, it holds 104 frames when a 128-frame render starts, which
 * is enough under about half a block's time). PIKOVIBE's busy scenes take 46 to 67 % (measured on an FM-1, 4.2.1):
 * the ring ran dry, a hold in the recording and a crackle, a few times in a recording's first seconds, until the
 * holds had filled it. Deep, a render may take its whole time. The ring is 4 KB in the pool, the recording 2.9 ms
 * later; the FM-1's own outputs are as they were. APP_USB_STATS: the readout counts the dry runs (app_log's
 * "usb 1 dry 0"), so a recording of a real FM-1 shows whether it held */
#define FM1B_UAC_DEEP 1
#define APP_USB_STATS

/* YOURS (pv_yours.h): a kit of one's own written from a computer over its own SysEx, F0 7D 50 56 .. F7 */
#define APP_SYSEX
int app_sysex(const uint8_t *p, uint32_t n);
/* every flash erase (YOURS's sectors as RESAMPLE writes them, the scenes' SAVE) in windows of about 1 ms with the
 * sound on between them, not one window of 8-17 ms with the sound silenced (fm1-base plat.h): RESAMPLE works while
 * it plays */
#define FM1B_ERASE_SLICED 1

/* the store: the sixteen scenes, and the panel calibration (the platform's) where every fm1-base firmware keeps it */
enum { OBJ_SCENES, OBJ_PANEL, OBJ_NOBJ };
#define APP_STORE_MAP {0xFC000u, 0xDC000u}

/* the contract: the platform calls these */
void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);

/* the host simulator: the app's own checks (the "expect" of the scripts in tests/), and what its "reboot" forgets */
#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
#define APP_HOST_REBOOT
void app_host_reboot(void);
#define APP_HOST_CMD                     /* script commands of its own: "as31" and "as33", the scenes as 3.1 and 3.3 saved them */
int app_host_cmd(const char *cmd, const char *a, const char *b, const char *c, const char *d);
