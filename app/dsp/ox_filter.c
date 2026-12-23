/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Kris Bishop (bk40-home). From OB-Xf: see ox_filter.h */
#include "ox_filter.h"

#ifndef OX_HOT
#define OX_HOT
#endif
#define FS_INV (1.0f / 44100.0f)
#define DC_STEP 8.541e-4f               /* 12 Hz, unwarped: c / (1 + c), c = 12 pi / 44100 */
#define RES_CORR 0.0220203f             /* OB-Xf's (970 / 44000) sqrt(44000 / 44100) */

/* OB-Xf's damping of the ladder's first stage, atan(x RES_CORR) / RES_CORR. Below 19 (a voice is below 10) as
 * x (1 + A x^2) / (1 + B x^2): relative error 4e-6, and a divide is as dear as two steps of a series on the FM-1 */
#define AT_A (0.25130227f * RES_CORR * RES_CORR)
#define AT_B (0.58437321f * RES_CORR * RES_CORR)
#define AT_MAX2 361.0f

static const int8_t XPANDER[OX_XPANDER_N][5] = {
    {0, 0, 0, 0, 1}, {0, 0, 0, 1, 0}, {0, 0, 1, 0, 0}, {0, 1, 0, 0, 0},         /* LP4 LP3 LP2 LP1 */
    {1, -3, 3, -1, 0}, {1, -2, 1, 0, 0}, {1, -1, 0, 0, 0},                      /* HP3 HP2 HP1 */
    {0, 0, 2, -4, 2}, {0, -2, 2, 0, 0}, {1, -2, 2, 0, 0}, {1, -3, 6, -4, 0},    /* BP4 BP2 N2 PH3 */
    {0, -1, 2, -1, 0}, {0, -1, 3, -3, 1}, {0, -1, 2, -2, 0}, {0, -1, 3, -6, 4}, /* HP2 HP3 N2 PH3, each + LP1 */
};

float ox_bright(float hz)
{
    float c;
    if (hz > 22040.0f)                  /* OB-Xf: 10 Hz below half the rate */
        hz = 22040.0f;
    c = ox_tanf(hz * (OX_PI * FS_INV));
    return c / (1.0f + c);
}

void ox_filter_reset(ox_filter_t *f)
{
    f->dc = f->br = f->s1 = f->s2 = f->s3 = f->s4 = 0.0f;
    f->g = -1.0f;                       /* no glide into the first block */
}

OX_HOT void ox_filter_coef(ox_filter_par_t *p)
{
    float m = p->mode;
    int32_t i;
    p->g = ox_tanf(p->cut_hz * (OX_PI * FS_INV));
    p->m[0] = p->m[1] = p->m[2] = p->m[3] = p->m[4] = 0.0f;
    if (!p->four) {
        if (!p->bp) {
            p->m[0] = m;
            p->m[2] = 1.0f - m;
        } else if (m < 0.5f) {
            p->m[1] = 2.0f * m;
            p->m[2] = 1.0f - 2.0f * m;
        } else {
            p->m[0] = 2.0f * m - 1.0f;
            p->m[1] = 2.0f - 2.0f * m;
        }
    } else {
        float up = 1.0f + 3.5f * p->reso * 0.45f;       /* the level the resonance takes, half given back */
        if (p->xpander) {
            const int8_t *x = XPANDER[p->xmode < OX_XPANDER_N ? p->xmode : 0u];
            for (i = 0; i < 5; i++)
                p->m[i] = (float)x[i] * up;
        } else {
            int32_t k = (int32_t)(m * 3.0f);            /* 0: 24 -> 18, 1: 18 -> 12, 2: 12 -> 6, 3: 6 dB */
            float x = m * 3.0f - (float)k;
            if (k > 2) {
                k = 2;
                x = 1.0f;
            }
            p->m[4 - k] = (1.0f - x) * up;
            p->m[3 - k] = x * up;
        }
    }
}

/* the DC filter, then BRIGHTNESS */
OX_INLINE float front(float x, float *dc, float *br, const float bright)
{
    float v = (x - *dc) * DC_STEP;
    x -= v + *dc;
    *dc += v + v;
    v = (x - *br) * bright;
    x = v + *br;
    *br = x + v;
    return x;
}

OX_HOT static void two(ox_filter_t *f, const ox_filter_par_t *p, float *buf, float g, float dg)
{
    float s1 = f->s1, s2 = f->s2, dc = f->dc, br = f->br;
    const float r2 = 2.0f * (1.0f - p->reso - (p->push ? 0.035f : 0.0f)), bright = p->bright;
    const float mv = p->m[0], m1 = p->m[1], m2 = p->m[2];
    int32_t i;
    for (i = 0; i < OX_CTL; i++) {
        float x = front(buf[i], &dc, &br, bright), q = s1 * 0.0876f, d, v, w, y1, y2;
        g += dg;
        d = r2 + g + (((0.0207184f * q + 0.01841666f) * q + 0.37f) * q + 0.1f) * q;      /* 2 x (damping) + g */
        v = (x - s1 * d - s2) / (1.0f + g * d);
        w = v * g;
        y1 = w + s1;
        s1 = w + y1;
        w = y1 * g;
        y2 = w + s2;
        s2 = w + y2;
        buf[i] = v * mv + y1 * m1 + y2 * m2;
    }
    f->s1 = s1; f->s2 = s2; f->dc = dc; f->br = br;
}

/* xp: every pole in the output (Xpander); else two neighbours, pole hi and the one before it.
 * leap: the cutoff moves far within the block: the feedback solved every frame (its ramp would not fit the cutoff's) */
OX_INLINE void four(ox_filter_t *f, const ox_filter_par_t *p, float *buf, float g0, float g1, const uint32_t xp, const uint32_t leap)
{
    float s1 = f->s1, s2 = f->s2, s3 = f->s3, s4 = f->s4, dc = f->dc, br = f->br;
    const float k = 3.5f * p->reso, bright = p->bright, in = 1.0f / OX_CTL;
    const float m0 = p->m[0], m1 = p->m[1], m2 = p->m[2], m3 = p->m[3], m4 = p->m[4];
    const uint32_t hi = m4 != 0.0f ? 4u : m3 != 0.0f ? 3u : 2u;
    const float mh = hi == 4u ? m4 : hi == 3u ? m3 : m2, ml = hi == 4u ? m3 : hi == 3u ? m2 : m1;
    /* the stage's step c, the feedback's solution u and its part of it w = k u (1 - c), ramped: no divide for them */
    float c = g0 / (1.0f + g0), u = 1.0f / (1.0f + k * c * c * c * c), w = k * u * (1.0f - c);
    const float c1 = g1 / (1.0f + g1), u1 = 1.0f / (1.0f + k * c1 * c1 * c1 * c1), w1 = k * u1 * (1.0f - c1);
    const float dcc = (c1 - c) * in, du = (u1 - u) * in, dw = (w1 - w) * in;
    int32_t i;
    for (i = 0; i < OX_CTL; i++) {
        float x = front(buf[i], &dc, &br, bright), y0, y1, y2, y3, y4, v, z;
        c += dcc;
        if (leap) {
            const float c2 = c * c;
            u = 1.0f / (1.0f + k * c2 * c2);
            w = k * u * (1.0f - c);
        } else {
            u += du;
            w += dw;
        }
        y0 = x * u - (c * (c * (c * s1 + s2) + s3) + s4) * w;
        v = (y0 - s1) * c;
        y1 = v + s1;
        v += y1;
        z = v * v;
        s1 = z < AT_MAX2 ? v * (1.0f + AT_A * z) / (1.0f + AT_B * z) : ox_atanf(v * RES_CORR) * (1.0f / RES_CORR);
        v = (y1 - s2) * c; y2 = v + s2; s2 = y2 + v;
        v = (y2 - s3) * c; y3 = v + s3; s3 = y3 + v;
        v = (y3 - s4) * c; y4 = v + s4; s4 = y4 + v;
        if (xp)
            buf[i] = y0 * m0 + y1 * m1 + y2 * m2 + y3 * m3 + y4 * m4;
        else if (hi == 4u)
            buf[i] = y4 * mh + y3 * ml;
        else if (hi == 3u)
            buf[i] = y3 * mh + y2 * ml;
        else
            buf[i] = y2 * mh + y1 * ml;
    }
    f->s1 = s1; f->s2 = s2; f->s3 = s3; f->s4 = s4; f->dc = dc; f->br = br;
}

OX_HOT void ox_filter_render(ox_filter_t *f, const ox_filter_par_t *p, float *buf)
{
    float g = f->g < 0.0f ? p->g : f->g;
    if (p->four) {                      /* the stage's step c = g / (1 + g) moves by more than 0.03 */
        const float by = ox_absf(p->g - g);
        const uint32_t leap = by > 0.03f * (1.0f + g) * (1.0f + p->g) && p->reso > 0.0f;
        if (p->xpander) {
            if (leap) four(f, p, buf, g, p->g, 1u, 1u);
            else four(f, p, buf, g, p->g, 1u, 0u);
        } else {
            if (leap) four(f, p, buf, g, p->g, 0u, 1u);
            else four(f, p, buf, g, p->g, 0u, 0u);
        }
    }
    else
        two(f, p, buf, g, (p->g - g) * (1.0f / OX_CTL));
    f->g = p->g;
}
