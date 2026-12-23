/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
/* The effects: JT-80x0's chorus (its MULTI-FX), delay and plate reverb (mv_fx, mv_reverb: M-vance's own files), behind a stereo
 * float bus. No FM-1 code. One instance: the lines are those modules' own (196 KB with a delay of 900 ms).
 *
 *   ox_fx_init()
 *   ox_fx_set(&set)            the settings (0 .. 127 each, but the types); from the render, as ox_fx_run
 *   ox_fx_run(lr, n, ceiling)  n frames, a multiple of 16, in place. lr is the synth after its limiter: nothing over 1
 *   ox_fx_on()                 1: it costs something. All three levels at 0: it does nothing, and the bits are the same
 *   ox_fx_tail()               1: echoes or reverb still sound (or are on their way out)
 *
 * The dry sound stays as it is, in stereo; the effects hear its middle, (L + R) / 2, and only what they add is added:
 *   dry ---------------------------------------------+-> limiter -> out
 *   middle -> chorus (its R is the inverse of its L) -> delay (two lines) -> plate -/
 * The limiter here is a second ox_limit, for what the effects add. It is late by OX_LIMIT_LATE frames, so the first level turned
 * up fades over to it, and the last one turned down back, 128 frames each. */
#pragma once
#include <stdint.h>

enum { OX_FX_CHORUS_TYPE, OX_FX_CHORUS, OX_FX_DELAY_TYPE, OX_FX_DELAY_TIME, OX_FX_DELAY_BACK, OX_FX_DELAY,
       OX_FX_REVERB, OX_FX_SIZE, OX_FX_HIDAMP, OX_FX_LODAMP, OX_FX_LOWPASS, OX_FX_HIPASS, OX_FX_FREEZE, OX_FX_N };
#define OX_FX_CHORUSES 12u
#define OX_FX_DELAYS 5u
typedef struct { uint8_t v[OX_FX_N]; } ox_fx_set_t;

void ox_fx_init(void);
void ox_fx_set(const ox_fx_set_t *set);
void ox_fx_run(float *lr, uint32_t n, float ceiling);
int ox_fx_on(void);
int ox_fx_tail(void);
