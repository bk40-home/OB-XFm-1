/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
#include "ox_clock.h"

void ox_clock_init(ox_clock_t *c, uint32_t hz)
{
    c->hz = hz;
    c->n = 0;
    c->bpm = 0.0f;
}

/* no clock for half a second (a time a little before the last one counts as now) */
static int gone(const ox_clock_t *c, uint32_t now)
{
    return c->n && (int32_t)(now - c->at[(c->n - 1u) % OX_CLOCKS]) > (int32_t)(c->hz / 2u);
}

void ox_clock_tick(ox_clock_t *c, uint32_t now)
{
    if (gone(c, now)) ox_clock_init(c, c->hz);     /* it had stopped */
    if (c->n >= OX_CLOCKS) {                /* a whole beat: this one 24 ago */
        const uint32_t beat = now - c->at[c->n % OX_CLOCKS];
        const float bpm = 60.0f * (float)c->hz / (float)(beat ? beat : 1u);
        const float d = bpm - c->bpm;
        if (bpm >= 20.0f && bpm <= 400.0f && (d > c->bpm * 0.002f || d < c->bpm * -0.002f)) c->bpm = bpm;
    }
    c->at[c->n % OX_CLOCKS] = now;
    if (++c->n == 0u) c->n = OX_CLOCKS;
}

float ox_clock_bpm(ox_clock_t *c, uint32_t now)
{
    if (gone(c, now)) ox_clock_init(c, c->hz);
    return c->bpm;
}
