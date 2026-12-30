/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home). The contract's half after fm1-base's template (MPL-2.0, Charles Vestal) */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "OB-X FM-1"
#define APP_TAGLINE "OB-Xf for the M-VAVE FM-1"     /* (fm1.toml's) */
#define APP_SPLASH_RGB RGB(64, 150, 255)
#define APP_SPLASH                       /* the first screen (ui/ox_splash.c) */
void app_splash(void);
#define APP_TOUCH                        /* velocity from the keys (lib/touch.h) */
#define APP_BLOCK 256u                  /* frames per audio block: 5.8 ms at 44.1 kHz */

#define APP_BLE_AT_BOOT app_bt_on()     /* Bluetooth at power-on: as GLOBAL 2 has it */
int app_bt_on(void);

#define APP_USB_HOST_NAME               /* the USB controller's own name (ui/ox_usb.c) */
#define APP_USB_HOST_NO_RAW             /* its packets as MIDI only: 256 B of RAM saved */

/* the store: the panel's calibration (the platform's), Bluetooth's address, the settings, which place holds which user bank,
 * the effects' settings (ui/ox_effects.c), the sequencer's (ui/ox_sequencer.c), the arpeggiator's (ui/ox_arpeggio.c)
 * (ui/ox_state.c, patch/ox_prog.h). The banks themselves are below, from 0x97000 */
enum { OBJ_PANEL, OBJ_BLE, OBJ_SET, OBJ_BANKS, OBJ_FX, OBJ_SEQ, OBJ_ARP, OBJ_NOBJ };
#define APP_STORE_MAP {0xDC000u, 0xDE000u, 0xDA000u, 0xD8000u, 0xD6000u, 0xD4000u, 0xD2000u}

void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);

#define APP_SYSEX                       /* the CPU's figures (ui/ox_remote.c), the library page's transfers (ui/ox_library.c), the web panel's link (ui/ox_link.c) */
int app_sysex(const uint8_t *p, uint32_t n);
#define APP_WEB                         /* the simulator in the browser has web.c's exports too */

#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
