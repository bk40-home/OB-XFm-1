/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
/* The gate's voice with its code in RAM (gate.h): its own copy of app/dsp under other names, in .c1_text. This code
 * calls nothing in the flash (too far for a direct call); the flash reaches it with PLAT_FAR (gate.c) */
#define OX_HOT __attribute__((section(".c1_text")))
#define ox_osc_init gate_init_r
#define ox_osc_reset gate_osc_reset_r
#define ox_osc_render gate_osc_render_r
#define ox_bright gate_bright_r
#define ox_filter_reset gate_filter_reset_r
#define ox_filter_coef gate_filter_coef_r
#define ox_filter_render gate_filter_render_r
#include "dsp/ox_osc.c"
#include "dsp/ox_filter.c"
#include "gate.h"
#define GATE_FN(name) name##_r
#include "gate_voice.inc"
