/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
/* The arpeggiator: JT-80x0's (mv_arp: M-vance's own file; mv_arp.h has its modes and settings) as this render uses it. While it is
 * on, it has the keys and the voices have its notes. No FM-1 code.
 *
 * The main loop writes a.set[MV_ARP_*], a byte each, within MV_ARP_MIN .. MV_ARP_MAX; ON switches it.
 * The render, in this order:
 *   ox_arp_switch(&a)          the block's first: ON looked at. 1: it came on, end every note. When it went off, a.ev[0 .. a.n)
 *                              are its notes' ends, to do now
 *   ox_arp_key(&a, note, down) a key: 1, the arp has it, it does not sound
 *   ox_arp_clear(&a)           all notes off: nothing held, HOLD's neither
 *   ox_arp_restart(&a)         step 1 now (the sequencer, or a MIDI START, begins)
 *   ox_arp_ahead(&a, beat, n)  n frames on, a beat being `beat` frames: a.ev[0 .. the return) is what to play, as ox_seq_ahead's
 * It counts single frames, so its steps keep to the tempo; a note begins at the piece (OX_SEQ_PIECE) its step falls in. */
#pragma once
#include <stdint.h>
#include "mv_arp.h"
#include "ox_seq.h"

#define OX_ARP_EVS 48u
typedef struct {
    volatile uint8_t set[MV_ARP_N];
    volatile uint8_t live;                  /* it is on, as the render has it */
    mv_arp_t a;
    uint32_t key[4];                        /* keys it has, a bit each */
    uint32_t n;
    ox_seq_ev_t ev[OX_ARP_EVS];
} ox_arp_t;

void ox_arp_init(ox_arp_t *q);
int ox_arp_switch(ox_arp_t *q);
int ox_arp_key(ox_arp_t *q, uint32_t note, int down);
void ox_arp_clear(ox_arp_t *q);
void ox_arp_restart(ox_arp_t *q);
uint32_t ox_arp_ahead(ox_arp_t *q, uint32_t beat, uint32_t n);
static inline int ox_arp_busy(const ox_arp_t *q) { return q->live && *(const volatile uint8_t *)&q->a.nheld; }     /* notes to play */
