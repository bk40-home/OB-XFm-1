/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Kris Bishop (bk40-home). From OB-Xf: see ox_alloc.h */
#include "ox_alloc.h"

/* OB-Xf looks through its voices from a place that moves (its VoiceQueue): ties go to the first one found, so the place
 * is kept here too. A whole turn leaves it where it was; a search that ends early leaves it there */
#define EACH(a, i, k) for (i = 0, k = (a)->at; i < (a)->total && (k = next(a, k), 1); i++)
static uint32_t per_key(const ox_alloc_t *a) { return a->per_key < a->total ? a->per_key : a->total; }
static int32_t next(const ox_alloc_t *a, int32_t k) { return ++k >= (int32_t)a->total ? 0 : k; }

void ox_alloc_clear(ox_alloc_t *a)
{
    uint32_t i;
    for (i = 0; i < 128u; i++)
        a->owed[i] = 0;
}

void ox_alloc_init(ox_alloc_t *a)
{
    uint32_t i;
    a->at = a->last = -1;
    a->total = a->per_key = 1;
    a->clock = 0;
    a->priority = OX_LAST;
    a->reassign = 0;
    for (i = 0; i < 128u; i++)
        a->age[i] = 0;
    ox_alloc_clear(a);
}

void ox_alloc_set(ox_alloc_t *a, ox_voice_t *v, uint32_t total, uint32_t per_key, uint32_t priority, uint32_t reassign)
{
    uint32_t i;
    if (total != a->total || per_key != a->per_key)
        a->last = -1;
    for (i = total; i < a->total; i++)  /* the voices past the new count end their note */
        ox_voice_off(&v[i]);
    a->total = total;
    a->per_key = per_key;
    if (a->at >= (int32_t)total) a->at %= (int32_t)total;
    a->priority = (uint8_t)priority;
    a->reassign = reassign != 0;
}

/* the held voice to take: the key played longest ago, or the one furthest from the priority's end */
static int32_t to_steal(const ox_alloc_t *a, const ox_voice_t *v)
{
    int32_t k, best = -1;
    uint32_t i;
    EACH(a, i, k) {
        const uint32_t n = v[k].note, b = best < 0 ? 0u : v[best].note;
        if (!v[k].gated) continue;
        if (best < 0 || (a->priority == OX_LAST ? a->clock - a->age[n] > a->clock - a->age[b]
                                                : a->priority == OX_LOWEST ? n > b : n < b))
            best = k;
    }
    return best;
}

/* the key waiting for a voice that is first in line, or -1 */
static int32_t waiting(const ox_alloc_t *a)
{
    int32_t n, best = -1;
    for (n = 0; n < 128; n++) {
        if (!a->owed[n]) continue;
        if (best < 0 || a->priority == OX_HIGHEST || (a->priority == OX_LAST && a->clock - a->age[n] < a->clock - a->age[best]))
            best = n;
    }
    return best;
}

void ox_alloc_on(ox_alloc_t *a, ox_voice_t *v, const ox_sound_t *s, uint32_t note, float vel)
{
    uint32_t i, need = per_key(a), room = 0, take = 1;
    int32_t k;
    a->age[note] = ++a->clock;
    for (i = 0; i < a->total; i++) {
        if (!v[i].gated)
            room++;
        else if (a->priority == OX_LOWEST ? note >= v[i].note : a->priority == OX_HIGHEST && note <= v[i].note)
            take = 0;                   /* a held key comes before this one */
    }
    EACH(a, i, k)                       /* the key's own voices, still held */
        if (need && v[k].gated && v[k].note == note) {
            ox_voice_on(&v[k], s, note, vel);
            need--;
        }
    if (a->reassign)
        for (i = 0; i < a->total && need; i++)
            if (v[i].note == note) {
                ox_voice_on(&v[i], s, note, vel);
                a->last = (int32_t)i;
                need--;
            }
    while (take && need > room && (k = to_steal(a, v)) >= 0) {
        if (a->owed[v[k].note] < 255u) a->owed[v[k].note]++;
        ox_voice_on(&v[k], s, note, vel);
        need--;
    }
    if (need > room) {                  /* it waits for the rest */
        a->owed[note] = (uint8_t)(a->owed[note] + need - room);
        need = room;
    }
    if (!need)
        return;
    a->at = a->last;
    for (i = 0; i < a->total && need; i++) {
        a->at = next(a, a->at);
        if (!v[a->at].gated) {
            ox_voice_on(&v[a->at], s, note, vel);
            a->last = a->at;
            need--;
        }
    }
}

static void let_go(const ox_alloc_t *a, ox_voice_t *v, uint32_t note)
{
    uint32_t i;
    for (i = 0; i < a->total; i++)
        if (v[i].note == note)
            ox_voice_off(&v[i]);
}

void ox_alloc_off(ox_alloc_t *a, ox_voice_t *v, const ox_sound_t *s, uint32_t note)
{
    uint32_t i, give = per_key(a);
    int32_t k, to = waiting(a);
    if (to == (int32_t)note || to < 0) {
        let_go(a, v, note);
        a->owed[note] = 0;
        to = waiting(a);
    }
    for (; give && to >= 0; give--) {   /* the key's voices to those who wait, at the level they had */
        for (i = 0; i < a->total; i++) {
            k = a->at = next(a, a->at);
            if (v[k].note == note && v[k].gated) {
                ox_voice_on(&v[k], s, (uint32_t)to, -1.0f);
                a->owed[to]--;
                break;
            }
        }
        to = waiting(a);
    }
    a->owed[note] = 0;
    let_go(a, v, note);
}

void ox_alloc_pedal(ox_alloc_t *a, ox_voice_t *v, uint32_t voices, int down)
{
    uint32_t i;
    for (i = 0; i < voices; i++)
        ox_voice_pedal(&v[i], down);
    a->at = (a->at + 32) % (int32_t)a->total;   /* (OB-Xf's queue is asked 32 times, whatever its length) */
}
