/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
#include "ox_limit.h"

#define BACK 0.0025f                    /* of the way back to 1, 16 frames */

void ox_limit_init(ox_limit_t *l)
{
    uint32_t k, i;
    for (k = 0; k < OX_LIMIT_PARTS; k++)
        for (i = 0; i < 2u * OX_CTL; i++)
            l->late[k][i] = 0.0f;
    for (k = 0; k <= OX_LIMIT_PARTS; k++)
        l->need[k] = 1.0f;
    for (k = 0; k < 4u; k++)
        l->a[k] = l->b[k] = 1.0f;
    l->back = l->s1 = l->s2 = l->gain = 1.0f;
    l->at = l->need_at = l->mean_at = 0;
}

/* a part's peak in, the next mean out. The means span 4 + 4 - 1 = 7 parts and the curve in ox_limit_run three of them, 9 in
 * all: as many as need holds, so every value the curve is made of is at or under what the part going out asks for */
static float mean(ox_limit_t *l, float peak, float ceiling)
{
    float least = 1.0f, s;
    uint32_t k;
    l->need[l->need_at] = peak > ceiling ? ceiling / peak : 1.0f;
    if (++l->need_at > OX_LIMIT_PARTS) l->need_at = 0;
    for (k = 0; k <= OX_LIMIT_PARTS; k++)
        if (l->need[k] < least) least = l->need[k];
    s = l->back + (1.0f - l->back) * BACK;
    if (s > 0.9999f) s = 1.0f;
    if (least < s) s = least;
    l->back = s;
    k = l->mean_at++ & 3u;
    l->a[k] = s;
    l->b[k] = (l->a[0] + l->a[1] + l->a[2] + l->a[3]) * 0.25f;
    return (l->b[0] + l->b[1] + l->b[2] + l->b[3]) * 0.25f;
}

void ox_limit_run(ox_limit_t *l, float *lr, uint32_t n, float ceiling)
{
    uint32_t left, i;
    for (left = n / OX_CTL; left; left--, lr += 2u * OX_CTL) {
        float *late = l->late[l->at], peak = 0.0f, s0, g, d, dd;
        for (i = 0; i < 2u * OX_CTL; i++) {
            const float a = ox_absf(lr[i]);
            if (a > peak) peak = a;
        }
        s0 = mean(l, peak, ceiling);
        /* a parabola from half way between the last two means to half way between the last and this: it begins where the
         * part before ended, and as steep */
        g = (l->s2 + l->s1) * 0.5f;
        dd = (s0 - 2.0f * l->s1 + l->s2) * (1.0f / (OX_CTL * OX_CTL));
        d = (l->s1 - l->s2) * (1.0f / OX_CTL) + 0.5f * dd;
        for (i = 0; i < 2u * OX_CTL; i += 2u) {
            const float x = late[i], y = late[i + 1u];
            late[i] = lr[i];
            late[i + 1u] = lr[i + 1u];
            g += d;
            d += dd;
            lr[i] = x * g;
            lr[i + 1u] = y * g;
        }
        l->gain = g;
        l->s2 = l->s1;
        l->s1 = s0;
        if (++l->at == OX_LIMIT_PARTS) l->at = 0;
    }
}
