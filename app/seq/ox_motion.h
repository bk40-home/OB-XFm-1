/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
/* The sequencer's knobs: what was turned while it recorded, beside the notes of mv_seq, on the same ticks. After mv_seq's automation
 * (one point each few ticks while a knob turns, touch to replace), but a point here has a parameter's whole value, not 7 bits, and
 * takes no room from the notes. No FM-1 code; it does not know what an id is.
 *
 * The main loop, or whoever has the knob:
 *   ox_motion_turn(&m, id, was, to)    the knob id went from was to `to` while the track records
 *   m.mute[id] = 1                     turned while it only plays: the hand has it until the loop goes round
 *   m.moved[id], m.now[id]             played: set `moved` to 0, then read `now`. any_out: there is some
 * The render (ox_seq.c), on each piece:
 *   ox_motion_take(&m, tick, rec)      the turns since the last one, `tick` being the next to play; not recording: thrown away
 *   ox_motion_step(&m, tick)           a tick: old points under a hand go, new ones are written, the others play
 *   ox_motion_end(&m, tick)            recording ends, `tick` the last played: every knob is let go
 *   ox_motion_clear(&m)
 * A knob's first turn in a track also writes where it was before, at bar 1: the loop then comes round as it was recorded. */
#pragma once
#include <stdint.h>

#define OX_MO_N 1024u                       /* points: ten bars of one knob turning without a rest */
#define OX_MO_IDS 112u
#define OX_MO_GAP 4u                        /* ticks between two of a knob's points (21 ms at 120 BPM) */
#define OX_MO_HOLD 96u                      /* a knob still for this long (a beat) is let go */
#define OX_MO_HANDS 8u                      /* knobs recording at once */

typedef struct { uint16_t tick, val; uint8_t id, spare; } ox_mo_pt_t;
typedef struct {
    volatile uint16_t to[OX_MO_IDS], was[OX_MO_IDS], now[OX_MO_IDS];
    volatile uint8_t turned[OX_MO_IDS], moved[OX_MO_IDS], mute[OX_MO_IDS];
    volatile uint8_t any_in, any_out;
    volatile uint16_t n;                    /* points written */
    volatile uint32_t ver;                  /* +1 at each change to them */
    struct { uint8_t used, id, pend; uint16_t val, idle, since; } hand[OX_MO_HANDS];
    ox_mo_pt_t pt[OX_MO_N];                 /* by tick */
} ox_motion_t;

void ox_motion_init(ox_motion_t *m);
void ox_motion_turn(ox_motion_t *m, uint32_t id, uint32_t was, uint32_t to);
void ox_motion_take(ox_motion_t *m, uint32_t tick, int rec);
void ox_motion_step(ox_motion_t *m, uint32_t tick);
void ox_motion_end(ox_motion_t *m, uint32_t tick);
void ox_motion_clear(ox_motion_t *m);
