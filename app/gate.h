/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
/* Stage 1, the gate: how many OB-Xf voices the FM-1 plays, and where the time goes. The real oscillators and filters
 * (app/dsp) with a stand-in for the control part, in fixed cases, timed. The engine replaces these files at stage 3.
 *
 * A voice here: both oscillators, DC filter, BRIGHTNESS, the filter, an envelope's gain and the pan. Every OX_CTL
 * frames its pitches (two 2^x), cutoff (2^x and a tangent) and coefficients are worked out again under an LFO, as the
 * engine will. Not in it: the matrix, the note handling, LFO 2 a voice, the limiter.
 */
#pragma once
#include <stdint.h>
#include "ox_filter.h"
#include "ox_osc.h"

#define GATE_NV 12u
#define GATE_ROWS 5u
#define GATE_BUDGET 139320u             /* plat_ticks24 in a block: 256 / 44100 s at 24 MHz */
#define GATE_PARTS 7u
#define GATE_PART_BLOCKS 48u            /* control blocks a part is timed over, a render */

typedef struct {
    ox_osc_t osc;
    ox_filter_t flt;
    float env, pan;
    float note;
} gvoice_t;

typedef struct {                        /* what a voice plays: a row of the table */
    uint8_t wave, cross, four;
    float low;                          /* the chord's lowest note */
} grow_t;

typedef struct {                        /* one block's figures, in ticks */
    uint32_t total;                     /* the whole render */
    uint32_t c1;                        /* the second core's job */
    uint32_t wait;                      /* the first core waiting for it */
    uint32_t over;                      /* 1: voices were left out to end in time */
} gate_time_t;

void gate_init(void);
/* n frames of case (row, voices) into lr; start: from silence */
void gate_render(uint32_t row, uint32_t nv, int start, float *lr, uint32_t n, gate_time_t *t);
uint32_t gate_part(uint32_t part);     /* ticks for GATE_PART_BLOCKS blocks, on the first core */
