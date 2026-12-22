/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Kris Bishop (bk40-home). From OB-Xf's src/engine/Filter.h and AudioUtils.h (OB-Xd by Vadim Filatov;
 * Copyright 2013-2025 by its authors and the Surge Synth Team's contributors). */
/* OB-Xf's voice filter, after the oscillators' 12 Hz DC filter and BRIGHTNESS. One voice, mono, float, in place.
 *
 *   ox_filter_reset(&f)
 *   ox_filter_coef(&p)              after cut_hz, reso or the mode changed: p's own constants
 *   ox_filter_render(&f, &p, buf)   OX_CTL frames; the cutoff glides to p's over the block
 *
 *   2-pole  a state-variable filter with a diode pair in its damping; MODE LP - notch - HP, or LP - BP - HP (bp),
 *           PUSH: a little more ring
 *   4-pole  a ladder, atan on its first stage; MODE 24 - 18 - 12 - 6 dB, or one of 15 Xpander responses
 * Not as OB-Xf: the cutoff's tangent once a block, ramped between (there: every frame); no HQ mode. */
#pragma once
#include <stdint.h>
#include "ox_math.h"

#define OX_XPANDER_N 15u

typedef struct {
    /* the caller's */
    float cut_hz;                       /* 0 .. 21,930 (the caller holds the range) */
    float reso;                         /* 0 .. 0.991 (after OB-Xf's curve) */
    float mode;                         /* 0 .. 1 */
    float bright;                       /* BRIGHTNESS: ox_bright(Hz) */
    uint8_t four, bp, push, xpander, xmode;
    /* ox_filter_coef's */
    float g;                            /* tan(pi cut_hz / 44100) */
    float m[5];                         /* the output: input after feedback, then poles 1..4 (2-pole: v, y1, y2) */
} ox_filter_par_t;

typedef struct {
    float dc, br, s1, s2, s3, s4;
    float g;                            /* the last block's */
} ox_filter_t;

float ox_bright(float hz);              /* 7,000 .. 26,000 Hz: the one-pole's step */
void ox_filter_reset(ox_filter_t *f);
void ox_filter_coef(ox_filter_par_t *p);
void ox_filter_render(ox_filter_t *f, const ox_filter_par_t *p, float *buf);
