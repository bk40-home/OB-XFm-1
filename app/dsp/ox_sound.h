/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Kris Bishop (bk40-home). From OB-Xf's src/engine/SynthEngine.h (OB-Xd by Vadim Filatov; Copyright
 * 2013-2025 by its authors and the Surge Synth Team's contributors). */
/* A patch in the engine's units: OB-Xf's process* functions, once a patch or a knob changes.
 * bpm: for the LFOs that follow the tempo. */
#pragma once
#include <stdint.h>
#include "ox_lfo.h"
#include "ox_patch.h"

typedef struct {                        /* where an LFO goes, its amounts and directions worked in */
    float pitch1, pitch2, cutoff;       /* semitones */
    float pw1, pw2;
    float vol, dip;                     /* the level: 1 - (vol x LFO + dip) */
    uint8_t on;
} ox_lfo_to_t;

typedef struct {
    /* pitches in semitones, 0 = 440 Hz */
    float osc1, osc2;                   /* tune, transpose, the oscillator's pitch (2: and detune) */
    float detune;                       /* UNISON DETUNE: a voice's own drift is up to half of it, unison or not */
    float env_pitch1, env_pitch2;       /* the filter envelope to pitch; 0: not to this one */
    float bend_up, bend_down;
    float pw, pw2, env_pw1, env_pw2;    /* 0 .. 0.95; pw2: oscillator 2's offset */
    float xmod;                         /* octaves */
    float mix1, mix2, ring, noise, bright;
    float porta;                        /* the glide's corner, Hz */
    float cutoff, reso, mode;           /* semitones; 0 .. 1; 0 .. 1 (smoothed by ox_synth) */
    float env_cut, key;                 /* semitones of filter envelope; key tracking 0 .. 1 */
    float env_sign;                     /* the filter envelope: 1, or -1 inverted */
    float vel_amp, vel_filter;
    struct { float a, d, s, r, curve; } amp, filter;   /* ms, 0 .. 1 */
    float slop_porta, slop_cut, slop_env, slop_level;
    float pan[8], volume;
    uint8_t wave1, wave2, sync, key2, bend1, color;    /* key2: oscillator 2 follows the keys; bend1: the wheel bends 1 */
    uint8_t four, bp, push, xpander, xmode;
    ox_lfo_par_t lfo1, lfo2, vibrato;
    ox_lfo_to_t to1, to2;
    uint8_t unison;                     /* voices a key, 1 .. 32 */
    uint8_t priority, reassign;         /* OX_LAST .. (ox_alloc.h) */
    uint8_t voices, legato;             /* 1 .. 32; bit 0: a tied note restarts the amp envelope, bit 1: the filter's */
} ox_sound_t;

void ox_sound_set(ox_sound_t *s, const ox_patch_t *p, float bpm);
float ox_sound_reso(float v);           /* RESONANCE 0 .. 1 to the filter's 0 .. 0.991 */
