/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Kris Bishop (bk40-home). From OB-Xf's src/engine/Lfo.h (OB-Xd by Vadim Filatov; Copyright
 * 2013-2025 by its authors and the Surge Synth Team's contributors). */
/* OB-Xf's LFO: three waves, each a knob between two (sine - triangle, pulse - saw, sample and hold - glide), summed and
 * smoothed at 250 Hz.
 *
 *   ox_lfo_set(&p, hz, wave1, wave2, wave3, pw)   the waves' knobs -1 .. 1, the width 0 .. 1; one p for many LFOs
 *   ox_lfo_beat(rate)                             RATE 0 .. 1 with tempo sync: cycles a beat
 *   ox_lfo_reset(&l, seed)                        at the start of its cycle; its own random numbers
 *   ox_lfo_restart(&l)                            the cycle only (a note's start)
 *   ox_lfo_step(&l, &p)                           OX_CTL frames on: l.mid 8 frames in, l.end at the end, about -3 .. 3
 *   ox_lfo_idle(&l, &p)                           the same with nothing sounding: unsmoothed, as OB-Xf's
 *
 * As OB-Xf: the wave moves every 8 frames, the smoother every frame (here its 8th power: the same numbers). */
#pragma once
#include <stdint.h>
#include "ox_math.h"

typedef struct {
    float inc;                          /* cycles in 8 frames */
    float sine, tri, pulse, saw, hold, glide;   /* the waves' levels */
    float width, bend;                  /* where the pulse falls, 0.5 .. 0.95; the saw's bend */
    float low;                          /* the pulse's low side: -1; the vibrato's: 0 */
} ox_lfo_par_t;

typedef struct {
    float mid, end;
    float ph, smooth;                   /* 0 .. 1; the smoother's state */
    float held, was;                    /* sample and hold: this cycle's, the last one's */
    uint32_t seed_lo, seed_hi;          /* 48 bits: the same generator as OB-Xf's (java.util.Random's) */
} ox_lfo_t;

void ox_lfo_set(ox_lfo_par_t *p, float hz, float wave1, float wave2, float wave3, float pw);
float ox_lfo_beat(float rate);
void ox_lfo_reset(ox_lfo_t *l, uint32_t seed);
void ox_lfo_restart(ox_lfo_t *l);
void ox_lfo_step(ox_lfo_t *l, const ox_lfo_par_t *p);
void ox_lfo_idle(ox_lfo_t *l, const ox_lfo_par_t *p);
