/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Kris Bishop (bk40-home). From OB-Xf: see ox_lfo.h */
#include "ox_lfo.h"

#ifndef OX_HOT
#define OX_HOT
#endif
/* the smoother: s = c / (1 + c), c = 250 pi / 44100, its state (1 - 2s) closer each frame */
#define SMOOTH8 0.752027906f            /* (1 - 2s)^8: the state after 8 frames */
#define SMOOTH_OUT 0.765663985f         /* (1 - 2s)^7 (1 - s): the output in the 8th */

void ox_lfo_set(ox_lfo_par_t *p, float hz, float wave1, float wave2, float wave3, float pw)
{
    p->inc = hz * (8.0f / 44100.0f);
    p->tri = wave1 > 0.0f ? wave1 : 0.0f;
    p->sine = wave1 < 0.0f ? -wave1 : 0.0f;
    p->saw = wave2 > 0.0f ? wave2 : 0.0f;
    p->pulse = wave2 < 0.0f ? -wave2 : 0.0f;
    p->glide = wave3 > 0.0f ? wave3 : 0.0f;
    p->hold = wave3 < 0.0f ? -wave3 : 0.0f;
    p->width = 0.5f + 0.45f * pw;
    p->bend = -0.5f * pw;
    p->low = -1.0f;
}

float ox_lfo_beat(float rate)
{
    static const float BEAT[21] = {     /* 4/1 3/1 2/1 1/1D 1/1 1/2D 1/1T 1/2 1/4D 1/2T 1/4 .. 1/32T */
        1.0f / 12.0f, 1.0f / 8.0f, 1.0f / 6.0f, 3.0f / 16.0f, 1.0f / 4.0f, 1.0f / 3.0f, 3.0f / 8.0f, 1.0f / 2.0f, 2.0f / 3.0f,
        3.0f / 4.0f, 1.0f, 3.0f / 2.0f, 4.0f / 3.0f, 2.0f, 8.0f / 3.0f, 3.0f, 4.0f, 6.0f, 8.0f, 12.0f, 16.0f};
    return BEAT[(int32_t)(ox_clampf(rate, 0.0f, 1.0f) * 20.0f)];
}

/* -1 .. 1; seed = seed x 0x5DEECE66D + 11 in 48 bits, 16 at a time (no 64-bit multiply): its upper 32 */
static float draw(ox_lfo_t *l)
{
    const uint32_t s0 = l->seed_lo & 0xFFFFu, s1 = l->seed_lo >> 16, a = s0 * 0xE66Du + 11u, b = s1 * 0xE66Du + (a >> 16);
    const uint32_t c = s0 * 0xDEECu, mid = (b & 0xFFFFu) + (c & 0xFFFFu);
    float x;
    l->seed_hi = ((b >> 16) + (c >> 16) + (mid >> 16) + l->seed_hi * 0xE66Du + s1 * 0xDEECu + s0 * 5u) & 0xFFFFu;
    l->seed_lo = mid << 16 | (a & 0xFFFFu);
    x = (float)(l->seed_hi << 16 | l->seed_lo >> 16) * 2.32830644e-10f;
    return x * 2.0f - 1.0f;
}

void ox_lfo_reset(ox_lfo_t *l, uint32_t seed)
{
    l->mid = l->end = l->ph = l->smooth = 0.0f;
    l->seed_lo = seed ^ 0xDEECE66Du;
    l->seed_hi = 5u;
    l->held = l->was = draw(l);
}

void ox_lfo_restart(ox_lfo_t *l) { l->ph = 0.0f; }

/* 8 frames on: the waves' sum there */
OX_INLINE float eight(ox_lfo_t *l, const ox_lfo_par_t *p)
{
    float ph = l->ph + p->inc, y = 0.0f;
    if (ph > 1.0f) {                    /* (250 Hz at most: 0.05 a step) */
        ph -= 1.0f;
        l->was = l->held;
        l->held = draw(l);
    }
    l->ph = ph;
    if (p->sine != 0.0f) {
        float x = ph - 0.5f;
        x = x > 0.25f ? 0.5f - x : x < -0.25f ? -0.5f - x : x;
        y = ox_sin_s(x * (2.0f * OX_PI)) * p->sine;
    } else if (p->tri != 0.0f)
        y = (4.0f * ox_absf(ph - (ph > 0.75f ? 1.25f : 0.25f)) - 1.0f) * p->tri;
    if (p->pulse != 0.0f)
        y += (ph > p->width ? p->low : 1.0f) * p->pulse;
    else if (p->saw != 0.0f) {
        const float a = p->bend;
        float x = 1.0f - 2.0f * ph;
        x += a - a * x * x;
        x += a - a * x * x;
        x += a - a * x * x;
        y += x * p->saw;
    }
    return y + l->held * p->hold + (l->was + (l->held - l->was) * ph) * p->glide;
}

OX_HOT void ox_lfo_step(ox_lfo_t *l, const ox_lfo_par_t *p)
{
    float to = eight(l, p), off = l->smooth - to;
    l->mid = to + off * SMOOTH_OUT;
    off = to + off * SMOOTH8;
    to = eight(l, p);
    off -= to;
    l->end = to + off * SMOOTH_OUT;
    l->smooth = to + off * SMOOTH8;
}

void ox_lfo_idle(ox_lfo_t *l, const ox_lfo_par_t *p)
{
    l->mid = eight(l, p);
    l->smooth = l->end = eight(l, p);
}
