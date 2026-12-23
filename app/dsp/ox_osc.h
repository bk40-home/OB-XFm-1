/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Kris Bishop (bk40-home). From OB-Xf's src/engine/{OscillatorBlock,SawOsc,PulseOsc,TriangleOsc,Noise}.h
 * (OB-Xd by Vadim Filatov; Copyright 2013-2025 by its authors and the Surge Synth Team's contributors). */
/* OB-Xf's oscillator block: two oscillators (saw, pulse, both, or a triangle when neither), hard sync 1 -> 2, cross-mod
 * 1 -> pitch of 2, ring, noise (white, pink, red) and the mixer. One voice, mono, float.
 *
 *   ox_osc_init()                once at start: the correction tables into RAM (read every edge; the flash cache is small)
 *   ox_osc_reset(&o, seed)       a voice's state from silence
 *   ox_osc_render(&o, &p, out)      OX_CTL frames; the increments and widths glide to p's values over the block
 *
 * The same maths as OB-Xf's, arranged for one core without SIMD:
 *   - a band-limited edge is 32 points of a table added to a ring; saw and pulse of one oscillator share one ring, and
 *     their wrap (the same place, the same table) is added once
 *   - an oscillator is a loop of its own, a block at a time, one for each wave; 15 frames' delay is a ring of 16
 *   - the pitch jitter (0.05 semitone at most) as 1 + x ln2 / 12, exact to 5e-6; the cross-mod's 2^x per frame
 * Not as OB-Xf: pitch and width move in OX_CTL ramps (there: every frame); no HQ (2 x) mode. */
#pragma once
#include <stdint.h>
#include "ox_math.h"

#define OX_SAW 1u
enum { OX_WHITE, OX_PINK, OX_RED };
#define OX_PULSE 2u                     /* OX_SAW | OX_PULSE: both; 0: triangle */

typedef struct {
    float inc1, inc2;                   /* cycles a frame at the block's end (before jitter and cross-mod), <= 0.45 */
    float bow1, bow2;                   /* a curved glide: how far its mean step is off the straight ramp's (else 0) */
    float pw1, pw2;                     /* pulse width, 0.1 .. 1, at the block's end */
    float xmod;                         /* cross-mod in octaves per unit of oscillator 1 (0 .. 4) */
    float jitter;                       /* pitch noise, semitones per unit of white noise (OB-Xf: 0.1) */
    float mix1, mix2, ring, noise;      /* levels, 0 .. 1 */
    float level;                        /* of the whole block's output; 1: as OB-Xf's */
    uint8_t color;                      /* the noise: OX_WHITE, OX_PINK, OX_RED */
    uint8_t wave1, wave2;               /* OX_SAW | OX_PULSE */
    uint8_t sync;
} ox_osc_par_t;

typedef struct {
    float fix[32], dl[16];              /* corrections to come (a ring), and the plain wave 15 frames late */
    float ph, inc, pw;
    uint32_t high;                      /* the pulse is past its width */
} ox_wave_t;

typedef struct {
    ox_wave_t w1, w2;
    float x1[16], pm[16], sf[16];       /* oscillator 1's output, the cross-mod and the sync's place (< 0: none), late */
    uint32_t pos;                       /* the rings' place, all of them */
    uint32_t rng;                       /* the noise: the jitters' and the mixer's, in OB-Xf's order */
    int32_t row[10], sum;               /* pink: Phil Burk's rows and their sum */
    uint32_t row_at;
    float red;
} ox_osc_t;

void ox_osc_init(void);
void ox_osc_reset(ox_osc_t *o, uint32_t seed);
void ox_osc_render(ox_osc_t *o, const ox_osc_par_t *p, float *out);
