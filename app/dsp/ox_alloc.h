/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Kris Bishop (bk40-home). From OB-Xf's src/engine/{Motherboard,VoiceQueue}.h (OB-Xd by Vadim Filatov;
 * Copyright 2013-2025 by its authors and the Surge Synth Team's contributors). */
/* Which voices a key gets, as OB-Xf gives them out: in turn, several a key in unison, stolen by NOTE PRIORITY (the last
 * key, the lowest, the highest), given back when the key that took them goes up; VOICE REASSIGN: a key gets its old one.
 *
 *   ox_alloc_init(&a)
 *   ox_alloc_set(&a, v, total, per_key, priority, reassign)     a patch's settings; per_key 1: no unison
 *   ox_alloc_on(&a, v, s, note, vel)     v: the voices, `total` of them in use; note 0 .. 127
 *   ox_alloc_off(&a, v, s, note)
 *   ox_alloc_pedal(&a, v, voices, down)    all voices there are, in use or not
 *   ox_alloc_clear(&a)                   no key waits for a voice any more */
#pragma once
#include <stdint.h>
#include "ox_voice.h"

enum { OX_LAST, OX_LOWEST, OX_HIGHEST };

typedef struct {
    int32_t at;                         /* OB-Xf's queue: a search starts after this voice */
    int32_t last;                       /* the last one given out in turn */
    uint32_t total, per_key;
    uint32_t clock, age[128];           /* when each key was played last */
    uint8_t owed[128];                  /* voices taken from a key still held */
    uint8_t priority, reassign;
} ox_alloc_t;

void ox_alloc_init(ox_alloc_t *a);
void ox_alloc_set(ox_alloc_t *a, ox_voice_t *v, uint32_t total, uint32_t per_key, uint32_t priority, uint32_t reassign);
void ox_alloc_on(ox_alloc_t *a, ox_voice_t *v, const ox_sound_t *s, uint32_t note, float vel);
void ox_alloc_off(ox_alloc_t *a, ox_voice_t *v, const ox_sound_t *s, uint32_t note);
void ox_alloc_pedal(ox_alloc_t *a, ox_voice_t *v, uint32_t voices, int down);
void ox_alloc_clear(ox_alloc_t *a);
