/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Kris Bishop (bk40-home). From OB-Xf: see ox_osc.h */
#include "ox_osc.h"
#include "gen/ox_blep.h"

#ifndef OX_HOT
#define OX_HOT                          /* where the audio path goes (the FM-1: RAM or flash) */
#endif
#ifndef OX_BIG
#define OX_BIG                          /* where big zeroed buffers go (the FM-1: fm1.toml gives it the pool) */
#endif

_Static_assert(OX_CTL == 16, "the rings hold 15 frames: a block fills one exactly");
static float ox_step[OX_BLEP_ROWS * OX_BLEP_N] OX_BIG, ox_ramp[OX_BLEP_ROWS * OX_BLEP_N] OX_BIG;

#define JIT (0.0577622650f)             /* ln 2 / 12: a semitone, to first order */
#define WHITE 2.32835e-10f              /* OB-Xf's white noise at 44.1 kHz: 4.6567e-10 / 2 */

void ox_osc_init(void)
{
    int32_t i;
    for (i = 0; i < OX_BLEP_ROWS * OX_BLEP_N; i++) {
        ox_step[i] = ox_step_rom[i];
        ox_ramp[i] = ox_ramp_rom[i];
    }
}

void ox_osc_reset(ox_osc_t *o, uint32_t seed)
{
    uint8_t *b = (uint8_t *)o;
    uint32_t i;
    for (i = 0; i < sizeof *o; i++)
        b[i] = 0;
    o->rng = seed;
    for (i = 0; i < 16u; i++)
        o->sf[i] = -1.0f;               /* no sync on its way */
    o->w1.pw = o->w2.pw = 0.5f;
}

/* OB-Xf draws three numbers a frame from one generator (oscillator 1's jitter, 2's, the mixer's noise). Each is a
 * generator of its own here, three steps at a time: the same numbers, and each oscillator a loop of its own */
#define LCG_A 1103515245u
#define LCG_C 12345u
#define LCG_A3 (LCG_A * LCG_A * LCG_A)
#define LCG_C3 (LCG_C * (LCG_A * LCG_A + LCG_A + 1u))

/* one band-limited edge, `off` of a frame ago, into the ring from place at */
OX_HOT static __attribute__((noinline)) void edge(float *fix, uint32_t at, const float *table, float off, float scale)
{
    float x = off * 64.0f, b, a;
    int32_t k = (int32_t)x;
    const float *r;
    uint32_t i, m;
    if (k > 63)
        k = 63;
    b = (x - (float)k) * scale;
    a = scale - b;
    r = table + k * OX_BLEP_N;
    m = 32u - at;
    fix += at;
    for (i = 0; i < m; i++, r++)
        fix[i] += r[0] * a + r[OX_BLEP_N] * b;
    fix -= 32;
    for (; i < 32u; i++, r++)
        fix[i] += r[0] * a + r[OX_BLEP_N] * b;
}

/* the edges of one frame, called when there is one. x: the phase after its step d (not wrapped yet); pw, was: the width
 * now and a frame ago; sr, sf: the sync's reset and its place. Returns the pulse's side */
OX_INLINE uint32_t saw_pulse(float *fix, uint32_t at, float x, float d, float pw, float was, uint32_t hi,
                             const uint32_t kind, uint32_t sr, float sf)
{
    float off = (x - 1.0f) / d, scale;
    const uint32_t wrap = x >= 1.0f && (!sr || off > sf);       /* a wrap the sync's reset did not come before */
    scale = (kind & OX_SAW) && wrap ? 1.0f : 0.0f;
    if (kind & OX_PULSE) {
        const float sum = d - (pw - was);
        float y = x;
        if (hi && wrap) {
            y -= 1.0f;
            scale += 1.0f;
            hi = 0;
        }
        if (!hi && y >= pw && y - sum <= pw) {
            const float f = (y - pw) / sum;
            if (!sr || f > sf) {
                edge(fix, at, ox_step, f, -1.0f);
                hi = 1;
                if (y >= 1.0f && wrap) {                /* up and down again within the frame */
                    scale += 1.0f;
                    hi = 0;
                }
            }
        }
    }
    if (scale != 0.0f)
        edge(fix, at, ox_step, off, scale);
    if (sr) {
        scale = 0.0f;
        if (kind & OX_SAW)
            scale = (wrap ? x - 1.0f : x) - d * sf;
        if (kind & OX_PULSE)
            scale += hi ? 1.0f : 0.0f;
        hi = 0;
        edge(fix, at, ox_step, sf, scale);
    }
    return hi;
}

OX_INLINE void triangle(float *fix, uint32_t at, float x, float d, uint32_t sr, float sf)
{
    const float di = 1.0f / d, g = 64.0f * d;
    float off;
    uint32_t pass = 1;
    if (x >= 1.0f) {
        off = (x - 1.0f) * di;
        if (!sr || off > sf) {
            x -= 1.0f;
            edge(fix, at, ox_ramp, off, -g);
        } else
            pass = 0;
    }
    if (pass && x >= 0.5f && x - d < 0.5f) {
        off = (x - 0.5f) * di;
        if (!sr || off > sf)
            edge(fix, at, ox_ramp, off, g);
    }
    if (sr) {
        const float t = x - d * sf;
        if (t > 0.5f)
            edge(fix, at, ox_ramp, sf, -g);
        edge(fix, at, ox_step, sf, 1.0f - 2.0f * ox_absf(t - 0.5f));
    }
}

/* One oscillator, one block. Everything the loop reads is in locals (a store through a float pointer would make the
 * compiler read the parameters again), and the wave and the crossing are constants at each call: a loop for each.
 *   out   the wave, 15 frames late
 *   xs    oscillator 1 with something to say to 2: its sync (the place, or < 0: none) and its pitch factor, for 2's
 *         block, 15 frames late; oscillator 2: the same, read */
typedef struct { float sf[OX_CTL], pm[OX_CTL]; } cross_t;

OX_INLINE void wave(ox_wave_t *w, uint32_t pos, float inc, float bow, float pw_to, float jit, uint32_t *rng, float *out,
                    const uint32_t kind, const uint32_t first, cross_t *xs)
{
    float ph = w->ph, i1 = w->inc, pw = w->pw;
    const float di = (inc - i1) * (1.0f / OX_CTL), dp = (pw_to - pw) * (1.0f / OX_CTL);
    const float ji = jit * 0.5f * (i1 + inc);    /* the jitter's step, at the block's middle pitch */
    /* (the jitter is under 0.4 %: without cross-mod only a pitch near the limit can pass it) */
    const uint32_t held = (!first && xs) || i1 > 0.44f || inc > 0.44f;
    float *fix = w->fix + pos, *dl = w->dl;
    uint32_t r = *rng, high = w->high;
    int32_t i;
    i1 += bow;
    for (i = 0; i < OX_CTL; i++) {
        float d, v, sf = 0.0f, was = pw;
        uint32_t sr = 0;
        i1 += di;
        if (kind & OX_PULSE) pw += dp;
        d = i1 + (float)(int32_t)r * ji;
        r = r * LCG_A3 + LCG_C3;
        if (!first && xs) {
            sf = xs->sf[i];
            sr = sf >= 0.0f;
            d *= xs->pm[i];
        }
        if (held && d > 0.45f) d = 0.45f;
        ph += d;
        if (kind) {
            if (ph >= 1.0f || ((kind & OX_PULSE) && !high && ph >= pw) || sr)
                high = saw_pulse(w->fix, pos + (uint32_t)i, ph, d, pw, was, high, kind, sr, sf);
        } else if (ph >= 1.0f || (ph >= 0.5f && ph - d < 0.5f) || sr)
            triangle(w->fix, pos + (uint32_t)i, ph, d, sr, sf);
        if (ph >= 1.0f) {
            ph -= 1.0f;
            if (first && xs) xs->sf[i] = ph / d;
        } else if (first && xs)
            xs->sf[i] = -1.0f;
        if (sr) ph = d * sf;
        v = kind & OX_SAW ? ph - 0.5f : 0.0f;
        if (kind & OX_PULSE) v += ph >= pw ? pw : pw - 1.0f;
        if (!kind) v = 0.5f - 2.0f * ox_absf(ph - 0.5f);
        /* 15 late: the next place in a ring of 16, which a block fills exactly once */
        dl[i] = v;
        fix[i] = 0.0f;
        if (i < OX_CTL - 1) out[i] = dl[i + 1] - fix[i + 1];
    }
    out[OX_CTL - 1] = dl[0] - w->fix[(pos + OX_CTL) & 31u];
    w->ph = ph;
    w->inc = inc;
    w->pw = pw_to;
    w->high = high;
    *rng = r;
}

OX_INLINE void wave_kind(ox_wave_t *w, uint32_t pos, float inc, float bow, float pw, float jit, uint32_t *rng, float *out,
                         uint32_t kind, const uint32_t first, cross_t *xs)
{
    switch (kind) {
    case 0: wave(w, pos, inc, bow, pw, jit, rng, out, 0u, first, xs); break;
    case OX_SAW: wave(w, pos, inc, bow, pw, jit, rng, out, OX_SAW, first, xs); break;
    case OX_PULSE: wave(w, pos, inc, bow, pw, jit, rng, out, OX_PULSE, first, xs); break;
    default: wave(w, pos, inc, bow, pw, jit, rng, out, OX_SAW | OX_PULSE, first, xs); break;
    }
}

/* Pink: a number that changes every frame and ten that change every 2nd, 4th .. 1024th (Phil Burk's method, from OB-Xf's
 * Noise.h), so two draws a frame. Red: white summed, turned back at +-1. Returns the last number drawn */
static __attribute__((noinline)) uint32_t colored(ox_osc_t *o, uint32_t color, uint32_t r, float *nz)
{
    uint32_t last = r, i;
    for (i = 0; i < OX_CTL; i++) {
        if (color == OX_RED) {
            float s = o->red + (float)(int32_t)r * (WHITE * 0.05f);
            o->red = s = s > 1.0f ? 2.0f - s : s < -1.0f ? -2.0f - s : s;
            nz[i] = s;
        } else {
            const uint32_t at = o->row_at = (o->row_at + 1u) & 1023u;
            if (at) {
                uint32_t k = 0;
                const int32_t v = (int32_t)r >> 8;
                while (!(at >> k & 1u)) k++;
                o->sum += v - o->row[k];
                o->row[k] = v;
                r = r * LCG_A3 + LCG_C3;
            }
            nz[i] = (float)(o->sum + ((int32_t)r >> 8)) * (1.0f / 92274688.0f);     /* 11 x 2^23 */
        }
        last = r;
        r = r * LCG_A3 + LCG_C3;
    }
    return last;
}

OX_HOT void ox_osc_render(ox_osc_t *o, const ox_osc_par_t *p, float *out)
{
    float o1[OX_CTL], *x1 = o->x1;
    const float jit = p->jitter * (JIT * WHITE);
    const uint32_t pos = o->pos;
    uint32_t r1 = o->rng * LCG_A + LCG_C, r2 = r1 * LCG_A + LCG_C, r3 = r2 * LCG_A + LCG_C;
    int32_t i;
    if (o->w1.inc == 0.0f) {            /* the first block: no glide from nothing */
        o->w1.inc = p->inc1; o->w2.inc = p->inc2;
        o->w1.pw = p->pw1; o->w2.pw = p->pw2;
    }
    if (p->sync || p->xmod != 0.0f) {
        cross_t now, late;
        const float xm = p->xmod;
        const uint32_t sync = p->sync;
        wave_kind(&o->w1, pos, p->inc1, p->bow1, p->pw1, jit, &r1, o1, p->wave1, 1u, &now);
        for (i = 0; i < OX_CTL; i++) {  /* into the rings, and out 15 late */
            o->sf[i] = sync ? now.sf[i] : -1.0f;
            o->pm[i] = o1[i] * xm;
            late.sf[i] = i < OX_CTL - 1 ? o->sf[i + 1] : o->sf[0];
            late.pm[i] = xm != 0.0f ? ox_exp2_quick(i < OX_CTL - 1 ? o->pm[i + 1] : o->pm[0]) : 1.0f;
        }
        wave_kind(&o->w2, pos, p->inc2, p->bow2, p->pw2, jit, &r2, out, p->wave2, 0u, &late);
    } else {
        wave_kind(&o->w1, pos, p->inc1, p->bow1, p->pw1, jit, &r1, o1, p->wave1, 1u, 0);
        wave_kind(&o->w2, pos, p->inc2, p->bow2, p->pw2, jit, &r2, out, p->wave2, 0u, 0);
        for (i = 0; i < OX_CTL; i++)
            o->sf[i] = -1.0f;
    }
    {
        const float lv = 3.0f * p->level, m1 = lv * p->mix1, m2 = lv * p->mix2, rg = lv * p->ring, nl = lv * (p->noise + 0.0006f);
        const float b = o1[0];
        if (p->color != OX_WHITE) {
            float nz[OX_CTL];
            r3 = colored(o, p->color, r3, nz);
            for (i = 0; i < OX_CTL; i++)
                out[i] = out[i] * m2 + nz[i] * nl + (i < OX_CTL - 1 ? x1[i + 1] : b) * (m1 + out[i] * rg);
            for (i = 0; i < OX_CTL; i++)
                x1[i] = o1[i];
        } else {
            const float nz = WHITE * nl;
            uint32_t last = r3;
            x1[0] = b;
            for (i = 0; i < OX_CTL; i++) {
                float a, c = out[i];
                if (i < OX_CTL - 1) { a = x1[i + 1]; x1[i + 1] = o1[i + 1]; }
                else a = b;
                out[i] = a * (m1 + c * rg) + c * m2 + (float)(int32_t)r3 * nz;
                last = r3;
                r3 = r3 * LCG_A3 + LCG_C3;
            }
            r3 = last;
        }
        o->rng = r3;
    }
    o->pos = (pos + OX_CTL) & 31u;
}
