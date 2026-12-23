/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
#include "ox_limit.h"
#include "ox_math.h"

#define PARTS 16u
#define DOWN 0.5f                       /* the most the gain falls to in 16 frames, of what it was: no click */
#define BACK 0.0025f                    /* of the way back to 1, 16 frames */

void ox_limit_init(ox_limit_t *l) { l->gain = 1.0f; }

void ox_limit_run(ox_limit_t *l, float *lr, uint32_t n, float ceiling)
{
    float want[PARTS], g = l->gain, top = 0.0f;
    const uint32_t parts = n / OX_CTL;
    uint32_t k, i;
    for (k = 0; k < parts; k++) {
        float m = 0.0f;
        for (i = 0; i < 2u * OX_CTL; i++) {
            const float a = ox_absf(lr[2u * OX_CTL * k + i]);
            if (a > m) m = a;
        }
        want[k] = m > ceiling ? ceiling / m : 1.0f;
        if (m > top) top = m;
    }
    if (top <= ceiling && g == 1.0f)
        return;
    for (k = parts; k-- > 0u;)          /* a part ends as low as the next needs from its start */
        if (k + 1u < parts && want[k + 1u] < want[k])
            want[k] = want[k + 1u];
    for (k = 0; k < parts; k++) {
        float to = g + (1.0f - g) * BACK, d;
        if (to > 0.9999f) to = 1.0f;
        if (want[k] < to) to = want[k];
        if (to < g * DOWN) to = g * DOWN;
        d = (to - g) * (1.0f / OX_CTL);
        for (i = 0; i < 2u * OX_CTL; i++) {
            float x;
            if (!(i & 1u)) g += d;
            x = lr[2u * OX_CTL * k + i] * g;
            if (ox_absf(x) > ceiling) { /* rounded off, up to 1 / 0.9 of the ceiling */
                const float o = ox_absf(x) - ceiling, r = 0.1f * ceiling, y = ceiling + r * o / (o + r);
                x = x < 0.0f ? -y : y;
            }
            lr[2u * OX_CTL * k + i] = x;
        }
        g = to;
    }
    l->gain = g;
}
