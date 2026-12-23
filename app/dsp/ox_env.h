/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Kris Bishop (bk40-home). From OB-Xf's src/engine/AdsrEnvelope.h (OB-Xd by Vadim Filatov;
 * Copyright 2013-2025 by its authors and the Surge Synth Team's contributors). */
/* OB-Xf's envelope: an attack between an RC curve and a line (CURVE), then RC decay and release.
 *
 *   ox_env_set(&p, ...)      the times and levels, worked out once for a voice (its slop is in the times)
 *   ox_env_reset(&e)         silent
 *   ox_env_attack(&e, &p)    from where it is
 *   ox_env_release(&e, &p)
 *   ox_env_changed(&e, &p)   after ox_env_set, with the envelope running
 *   ox_env_step(&e, &p)      OX_CTL frames on: the level then
 *
 * The same numbers as OB-Xf's sample by sample: a block that stays in one stage is one multiplication by the stage's
 * 16th power, a block with a stage's end in it is stepped frame by frame. */
#pragma once
#include <stdint.h>
#include "ox_math.h"

enum { OX_ENV_SILENT, OX_ENV_ATTACK, OX_ENV_DECAY, OX_ENV_SUSTAIN, OX_ENV_RELEASE };

typedef struct {
    float a, a8, a16, line;               /* what is left of the attack's way after a frame, after 16; the line's step */
    float d, d8, d16, sus, r;             /* release: ln(1e-5 / level) x r a frame */
    float curve;
} ox_env_par_t;

typedef struct {
    float out, lin, r, r8, r16;
    float mid;                          /* the level 8 frames into the last step */
    uint8_t stage;
} ox_env_t;

/* ms, and 0..1 for sus and curve; stretch: all three times' factor (OB-Xf's envelope slop) */
void ox_env_set(ox_env_par_t *p, float attack, float decay, float sus, float release, float curve, float stretch);
void ox_env_reset(ox_env_t *e);
void ox_env_attack(ox_env_t *e, const ox_env_par_t *p);
void ox_env_release(ox_env_t *e, const ox_env_par_t *p);
void ox_env_changed(ox_env_t *e, const ox_env_par_t *p);
float ox_env_step(ox_env_t *e, const ox_env_par_t *p);
