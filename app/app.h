/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * seq4all on the FM-1: the app's half of fm1-base's contract (device/unity.c, host/plat_host.c).
 * The core (src/, linked here as app/src) is compiled as fm1-base's separate units (fm1.toml o2) and talks to
 * this glue through src/core/s4a_platform.h only. */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "SEQ4ALL"
#define APP_SPLASH_RGB RGB(40, 150, 230)
#define APP_BLOCK 256u                   /* the render is silence: seq4all makes no sound, only MIDI */
#define APP_TOUCH                        /* velocity from the keys (lib/touch.h) */
#define APP_TICK                         /* app_tick at 1 kHz: the sequencer's clock */
#define APP_USB_HOST_NAME                /* Settings > CONNECT names the USB synth */
#define FM1B_ERASE_SLICED 1              /* a save erases flash in ~1 ms windows, the clock running between them */

/* the store: settings, the platform's panel calibration and Bluetooth bonds, then 8 projects of 3 objects each
 * (src/core/s4a.h: OBJ_*). Each object is two 4 KiB sectors from its offset: the projects fill 0xAC000..0xDBFFF, just
 * below the panel's pair, in the data area above the default app area (which ends at 0x93000). */
enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_BLE, OBJ_PROJ_FIRST, OBJ_NOBJ = OBJ_PROJ_FIRST + 24 };
#define APP_STORE_MAP {0xFC000u, 0xDC000u, 0xDE000u, \
    0xAC000u, 0xAE000u, 0xB0000u, 0xB2000u, 0xB4000u, 0xB6000u, 0xB8000u, 0xBA000u, \
    0xBC000u, 0xBE000u, 0xC0000u, 0xC2000u, 0xC4000u, 0xC6000u, 0xC8000u, 0xCA000u, \
    0xCC000u, 0xCE000u, 0xD0000u, 0xD2000u, 0xD4000u, 0xD6000u, 0xD8000u, 0xDA000u}

/* the contract: the platform calls these */
void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);
void app_tick(void);
