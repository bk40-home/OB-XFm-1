/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
/* The sequencer: one track of JT-80x0's (mv_seq, mv_click: M-vance's own files; mv_seq.h says how it records and plays), its transport,
 * count-in and metronome after M-vance's seq_block. No FM-1 code.
 *
 * The main loop writes these, a byte each:
 *   q.set[OX_SEQ_*]            LENGTH 1 .. 32 bars, QUANT (MV_SQQ_*), TRANSPOSE 0 / 1, CLICK (MV_CKM_*), its level 0 .. 127, COUNT-IN 0 / 1
 *   ox_seq_play(&q, on)        from bar 1, by the tempo; off: stopped, not armed any more
 *   ox_seq_arm(&q, on)         recording, on top of what is there
 *   q.clear = 1                the track emptied
 *   q.s.t[0]                   the track, to look at (.ver says that it changed); .root may be written
 *   q.mo                       the knobs turned meanwhile (ox_motion.h), emptied with it
 * The render, in this order:
 *   ox_seq_ext(&q, on)         a MIDI START (on) or STOP        ox_seq_pulse(&q)    a MIDI clock
 *   ox_seq_key(&q, note, vel)  a key, up or down (vel 0): recorded, or, 1, it was TRANSPOSE's: it does not sound
 *   ox_seq_ahead(&q, beat, n)  n frames on, a beat being `beat` frames: q.ev[0 .. the return) is what to play, each at a frame of
 *                              the n, a multiple of OX_SEQ_PIECE; vel 0: a note's end. q.lost: too many, end every note
 *   ox_seq_click(&q, lr, n)    the metronome onto the output, after the limiter */
#pragma once
#include <stdint.h>
#include "mv_click.h"
#include "mv_seq.h"
#include "ox_motion.h"

#define OX_SEQ_PIECE 64u                    /* 1.5 ms */
#define OX_SEQ_EVS 160u
enum { OX_SEQ_LENGTH, OX_SEQ_QUANT, OX_SEQ_XPOSE, OX_SEQ_CLICK, OX_SEQ_LEVEL, OX_SEQ_COUNT, OX_SEQ_N };
typedef struct { uint16_t at; uint8_t note, vel; } ox_seq_ev_t;

typedef struct {
    volatile uint8_t set[OX_SEQ_N];
    volatile uint8_t run, arm, clear, restart;
    volatile uint8_t live, counting;        /* it runs; beats still to count */
    uint8_t ext, armed, lost;               /* a MIDI START's: held to the clock's pulses */
    uint32_t pulse, count_at;
    uint32_t at, n;                         /* the piece being worked out; events listed */
    uint32_t key[4];                        /* keys TRANSPOSE took, a bit each */
    struct { uint8_t note, vel; } early[8];  /* played just before bar 1, in the count: bar 1's */
    uint32_t nearly;
    volatile uint8_t sq[MV_SQ_N];           /* mv_seq's settings */
    mv_seq_t s;
    ox_motion_t mo;
    mv_click_t click;
    ox_seq_ev_t ev[OX_SEQ_EVS];
} ox_seq_t;

void ox_seq_init(ox_seq_t *q);
void ox_seq_play(ox_seq_t *q, int on);
void ox_seq_arm(ox_seq_t *q, int on);
void ox_seq_ext(ox_seq_t *q, int on);
void ox_seq_pulse(ox_seq_t *q);
int ox_seq_key(ox_seq_t *q, uint32_t note, uint32_t vel);
uint32_t ox_seq_ahead(ox_seq_t *q, uint32_t beat, uint32_t n);
void ox_seq_click(ox_seq_t *q, float *lr, uint32_t n);
