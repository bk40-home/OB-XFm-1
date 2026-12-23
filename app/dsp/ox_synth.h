/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Kris Bishop (bk40-home). From OB-Xf's src/engine/{SynthEngine,Motherboard,Smoother}.h (OB-Xd by
 * Vadim Filatov; Copyright 2013-2025 by its authors and the Surge Synth Team's contributors). */
/* The synth: OX_VOICES voices, one patch. All calls from one place (the audio interrupt), but ox_synth_share, which one
 * or two cores call at once with a share and a buffer each.
 *
 *   ox_synth_init(&y, seed)
 *   ox_synth_patch(&y, &p)              a patch, or a knob of it changed
 *   ox_synth_on / _off / _pedal / _bend / _release (all keys up) / _panic (silence)
 *   n = ox_synth_begin(&y, frames)      frames: a multiple of OX_CTL, OX_FRAMES at most; how many voices will sound
 *   ox_synth_share(&y, k, of, buf, late)   share k of `of` into buf (stereo, cleared here): every `of`-th sounding voice.
 *                                       late (or 0): asked before each voice, 1 leaves the rest out this once
 *   the sum of the shares is the output: OB-Xf's own level, 1.0 = full scale
 *
 * Voice handling for now: next free voice in turn, else the oldest note's (the patch's POLYPHONY, 12 at most). Stage 4
 * brings OB-Xf's own: unison, priority, keys given back their stolen voice. */
#pragma once
#include <stdint.h>
#include "ox_voice.h"

#define OX_VOICES 12u
#define OX_FRAMES 256u

typedef struct {
    ox_sound_t sound;
    ox_voice_t voice[OX_VOICES];
    ox_ctl_t ctl[OX_FRAMES / OX_CTL];
    float cutoff, reso, mode, bend, bend_to;    /* smoothed as OB-Xf does */
    uint32_t age[OX_VOICES], clock;
    uint32_t total, last;                       /* voices in use; the last one given a note */
    uint32_t frames, nplay;
    uint8_t play[OX_VOICES];
    uint8_t pedal;
    volatile uint32_t left_out[2];              /* voices left out, a share (never reset) */
} ox_synth_t;

void ox_synth_init(ox_synth_t *y, uint32_t seed);
void ox_synth_patch(ox_synth_t *y, const ox_patch_t *p);
void ox_synth_on(ox_synth_t *y, uint32_t note, float vel);
void ox_synth_off(ox_synth_t *y, uint32_t note);
void ox_synth_pedal(ox_synth_t *y, int down);
void ox_synth_bend(ox_synth_t *y, float wheel);     /* -1 .. 1 */
void ox_synth_release(ox_synth_t *y);
void ox_synth_panic(ox_synth_t *y);
uint32_t ox_synth_begin(ox_synth_t *y, uint32_t frames);
void ox_synth_share(ox_synth_t *y, uint32_t k, uint32_t of, float *buf, int (*late)(void));
