/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Kris Bishop (bk40-home). From OB-Xf's src/engine/{SynthEngine,Motherboard,Smoother}.h (OB-Xd by
 * Vadim Filatov; Copyright 2013-2025 by its authors and the Surge Synth Team's contributors). */
/* The synth: OX_VOICES voices, one patch. All calls from one place (the audio interrupt), but ox_synth_share, which one
 * or two cores call at once with a share and a buffer each.
 *
 *   ox_synth_init(&y, seed)
 *   ox_synth_patch(&y, &p)              a patch, or a knob of it changed
 *   ox_synth_on / _off / _pedal / _bend / _wheel (vibrato) / _release (all keys up) / _panic (silence)
 *   ox_synth_uni_max(&y, n)             voices a key in unison, n at most (UNI MAX: chords on patches that take 4 or 8); 0: as
 *                                       the patch says
 *   ox_synth_tempo(&y, bpm)             for the LFOs that follow it; 120 at the start
 *   n = ox_synth_begin(&y, frames)      frames: a multiple of OX_CTL, OX_FRAMES at most; how many voices will sound
 *   ox_synth_share(&y, k, of, buf, late)   share k of `of` into buf (stereo, cleared here): every `of`-th sounding voice.
 *                                       late (or 0): asked before each voice, 1 leaves the rest out this once
 *   the sum of the shares is the output: OB-Xf's own level, 1.0 = full scale
 * Voices are given out as OB-Xf does (ox_alloc.h), the patch's POLYPHONY held to 12. */
#pragma once
#include <stdint.h>
#include "ox_alloc.h"
#include "ox_voice.h"

#define OX_VOICES 12u
#define OX_FRAMES 256u

typedef struct {
    ox_sound_t sound;
    ox_voice_t voice[OX_VOICES];
    ox_ctl_t ctl[OX_FRAMES / OX_CTL];
    float cutoff, reso, mode, bend, bend_to;    /* smoothed as OB-Xf does */
    float wheel, wheel_to;
    ox_lfo_t lfo1, vibrato;
    float lfo1_1, lfo1_2;                       /* LFO 1 a block and two blocks ago */
    float vib;
    ox_alloc_t alloc;
    float bpm;
    uint32_t uni_max;
    ox_patch_t patch;                           /* what the sound was made from */
    uint32_t frames, nplay;
    uint8_t play[OX_VOICES];
    volatile uint32_t left_out[2];              /* voices left out, a share (never reset) */
} ox_synth_t;

void ox_synth_init(ox_synth_t *y, uint32_t seed);
void ox_synth_patch(ox_synth_t *y, const ox_patch_t *p);
void ox_synth_on(ox_synth_t *y, uint32_t note, float vel);
void ox_synth_off(ox_synth_t *y, uint32_t note);
void ox_synth_pedal(ox_synth_t *y, int down);
void ox_synth_bend(ox_synth_t *y, float wheel);     /* -1 .. 1 */
void ox_synth_wheel(ox_synth_t *y, float wheel);    /* 0 .. 1 */
void ox_synth_uni_max(ox_synth_t *y, uint32_t n);
void ox_synth_tempo(ox_synth_t *y, float bpm);
void ox_synth_release(ox_synth_t *y);
void ox_synth_panic(ox_synth_t *y);
uint32_t ox_synth_begin(ox_synth_t *y, uint32_t frames);
void ox_synth_share(ox_synth_t *y, uint32_t k, uint32_t of, float *buf, int (*late)(void));
