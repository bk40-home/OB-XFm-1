/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Kris Bishop (bk40-home). From OB-Xf's src/engine/{Voice,VoiceControlQuad}.h (OB-Xd by Vadim
 * Filatov; Copyright 2013-2025 by its authors and the Surge Synth Team's contributors). */
/* One OB-Xf voice: glide, two envelopes, LFO 2, the oscillators, the filter, the pan.
 *
 *   ox_voice_init(&v, k, seed)       voice k: its own fixed offsets from the seed (OB-Xf's "slop"), its pan place
 *   ox_voice_sound(&v, &s)           after the patch or a knob changed
 *   ox_voice_on(&v, &s, note, vel)   vel 0..1; under 0: the velocity it had
 *   ox_voice_off(&v)                 the key is up; with the pedal down it sounds on
 *   ox_voice_pedal(&v, down)
 *   ox_voice_render(&v, &s, c, n, lr)   n control blocks of OX_CTL frames, added to lr (stereo); c: n of them
 *
 * As OB-Xf: the amplitude and the cutoff's envelope and LFOs come 31 frames late, oscillator 2's pitch 15 (to meet the
 * oscillators' own delay). Not as OB-Xf: everything is worked out once in OX_CTL frames and ramped between; the
 * +-1.7 Hz of noise on the cutoff is left out. */
#pragma once
#include <stdint.h>
#include "ox_env.h"
#include "ox_filter.h"
#include "ox_lfo.h"
#include "ox_osc.h"
#include "ox_sound.h"

typedef struct {                        /* what all voices share, at the end of a control block (ox_synth) */
    float cutoff;                       /* semitones */
    float reso;                         /* the filter's, after its curve */
    float mode;
    float bend;                         /* the wheel, -1 .. 1 */
    float lfo1_was, lfo1_mid, lfo1;     /* LFO 1 where the block begins, half way, at its end */
    float lfo1_late;                    /* 31 frames before its end */
    float vib_was, vib_mid, vib;        /* the vibrato, semitones */
} ox_ctl_t;

typedef struct {
    ox_osc_t osc;
    ox_filter_t flt;
    ox_env_t amp, fil;
    ox_env_par_t amp_p, fil_p;
    float amp1, amp2, fil1, fil2;       /* the envelopes a block and two blocks ago, scaled by the velocity */
    ox_lfo_t lfo;
    float lfo1, lfo2;                   /* LFO 2 a block and two blocks ago */
    float level;                        /* the amplitude the last block ended at */
    float inc2, mid2;                   /* oscillator 2's step a block ago; half way in that block (0: a straight ramp) */
    float start2;                       /* where its step begins, a block after a start from silence */
    float glide;                        /* the note as played, from A6 (its filter's state) */
    float k0, g1, g8, g9, g15, g16;        /* how much of a step the pitch has gone: before a block's 1st frame (k0 is under
                                         * 0), at its 1st, 8th, 9th, 16th; and the state after it */
    float vel;
    float drift1, drift2;               /* its fixed offsets, -0.5 .. 0.5 */
    float slop_level, slop_amp, slop_fil, slop_cut, slop_porta;
    uint8_t note, pan;
    uint8_t gated, pedal, sounding;
    uint8_t fresh;                      /* 2: started from silence, not rendered yet; 1: one block since */
} ox_voice_t;

void ox_voice_init(ox_voice_t *v, uint32_t k, uint32_t seed);
void ox_voice_sound(ox_voice_t *v, const ox_sound_t *s);
void ox_voice_on(ox_voice_t *v, const ox_sound_t *s, uint32_t note, float vel);
void ox_voice_off(ox_voice_t *v);
void ox_voice_pedal(ox_voice_t *v, int down);
void ox_voice_render(ox_voice_t *v, const ox_sound_t *s, const ox_ctl_t *c, uint32_t n, float *lr);
