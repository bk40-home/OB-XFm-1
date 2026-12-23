/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
/* The tempo of a MIDI clock (24 a beat), for the LFOs that follow it. No FM-1 code.
 *
 *   ox_clock_init(&c, hz)        hz: what the times count in
 *   ox_clock_tick(&c, now)       a clock (F8) came in at `now`
 *   bpm = ox_clock_bpm(&c, now)  the tempo over the last beat, 20 .. 400; 0: no clock, or none for half a second
 *
 * A beat's average, given out again only when it has moved by 0.2 %: a steady clock's jitter does not reach the LFOs. */
#pragma once
#include <stdint.h>

#define OX_CLOCKS 24u

typedef struct {
    uint32_t hz, n;                         /* n: clocks since it began */
    uint32_t at[OX_CLOCKS];
    float bpm;
} ox_clock_t;

void ox_clock_init(ox_clock_t *c, uint32_t hz);
void ox_clock_tick(ox_clock_t *c, uint32_t now);
float ox_clock_bpm(ox_clock_t *c, uint32_t now);
