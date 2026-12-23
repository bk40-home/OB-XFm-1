/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
/* Single-precision helpers for the ox_ modules. No libm, no double (the FM-1's FPU has none). No FM-1 code: builds on
 * any C99 compiler with an IEEE float and arithmetic conversion to int32_t. */
#pragma once
#include <stdint.h>

#define OX_INLINE static inline __attribute__((always_inline))
#define OX_CTL 16                       /* frames per control block: what every ox_ render makes */
#define OX_PI 3.14159265358979f

OX_INLINE float ox_absf(float x) { return x < 0.0f ? -x : x; }
OX_INLINE float ox_clampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }

/* 2^x, -120 < x < 120: relative error 3e-7 (fm1-base's fitted polynomial, MPL-2.0, Copyright (C) 2026 Charles Vestal) */
OX_INLINE float ox_exp2f(float x)
{
    union { float f; int32_t i; } b;
    int32_t n = (int32_t)(x + (x < 0.0f ? -0.5f : 0.5f));
    float f = x - (float)n, p = 1.534580891e-04f;
    p = p * f + 1.339993158e-03f;
    p = p * f + 9.618488972e-03f;
    p = p * f + 5.550328776e-02f;
    p = p * f + 2.402264689e-01f;
    p = p * f + 6.931472057e-01f;
    b.f = p * f + 1.0f;
    b.i = (int32_t)((uint32_t)b.i + ((uint32_t)n << 23));
    return b.f;
}

/* the same with two terms fewer: relative error 3e-6 (0.005 cents), for a pitch worked out every frame */
OX_INLINE float ox_exp2_quick(float x)
{
    union { float f; int32_t i; } b;
    int32_t n = (int32_t)(x + (x < 0.0f ? -0.5f : 0.5f));
    float f = x - (float)n;
    b.f = 1.0f + f * (0.69312419f + f * (0.24024099f + f * (0.05590647f + f * 0.00958286f)));
    b.i = (int32_t)((uint32_t)b.i + ((uint32_t)n << 23));
    return b.f;
}

/* tan x, 0 <= x < pi / 2: sin / cos, each by its series */
OX_INLINE float ox_sin_s(float x)
{
    float z = x * x;
    return x * (1.0f + z * (-1.666666642e-01f + z * (8.333329000e-03f + z * (-1.983970000e-04f + z * 2.718e-06f))));
}
OX_INLINE float ox_tanf(float x) { return ox_sin_s(x) / ox_sin_s((1.57079637f - x) - 4.37113883e-8f); }

/* atan x: absolute error under 2e-6 */
OX_INLINE float ox_atan_s(float x)      /* |x| <= tan(pi / 8) */
{
    float z = x * x;
    return x * (1.0f + z * (-3.33329491539e-1f + z * (1.99777106478e-1f + z * (-1.38776856032e-1f + z * 8.05374449538e-2f))));
}
OX_INLINE float ox_atanf(float x)
{
    float a = ox_absf(x), y;
    if (a <= 0.41421356f)
        return ox_atan_s(x);
    y = a > 2.41421356f ? 1.57079633f + ox_atan_s(-1.0f / a) : 0.785398163f + ox_atan_s((a - 1.0f) / (a + 1.0f));
    return x < 0.0f ? -y : y;
}

/* log2 x, x > 0 (a normal number): absolute error under 2e-7 */
OX_INLINE float ox_log2f(float x)
{
    union { float f; int32_t i; } b;
    int32_t e;
    float s, z;
    b.f = x;
    e = (b.i - 0x3F3504F3) >> 23;       /* the mantissa in sqrt(1/2) .. sqrt(2) */
    b.i -= e * (1 << 23);
    s = (b.f - 1.0f) / (b.f + 1.0f);
    z = s * s;
    return (float)e + s * (2.88539008f + z * (0.961796694f + z * (0.577078016f + z * (0.412198583f + z * 0.320598898f))));
}

/* OB-Xf's logsc: 0..1 to lo..hi, bent by its rolloff; bend = log2(rolloff + 1) */
OX_INLINE float ox_curve(float v, float lo, float hi, float rolloff, float bend)
{
    return (ox_exp2f(v * bend) - 1.0f) / rolloff * (hi - lo) + lo;
}
