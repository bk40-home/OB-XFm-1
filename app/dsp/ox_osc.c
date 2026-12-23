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
#define POW_N 32                        /* the cross-mod's table: steps an octave, octaves each way */
#define POW_OCT 8
static float ox_pow[2 * POW_OCT * POW_N + 1] OX_BIG;

#define JIT (0.0577622650f)             /* ln 2 / 12: a semitone, to first order */
#define WHITE 2.32835e-10f              /* OB-Xf's white noise at 44.1 kHz: 4.6567e-10 / 2 */

void ox_osc_init(void)
{
    int32_t i;
    for (i = 0; i < OX_BLEP_ROWS * OX_BLEP_N; i++) {
        ox_step[i] = ox_step_rom[i];
        ox_ramp[i] = ox_ramp_rom[i];
    }
    for (i = 0; i <= 2 * POW_OCT * POW_N; i++)
        ox_pow[i] = ox_exp2f((float)(i - POW_OCT * POW_N) * (1.0f / POW_N));
}

void ox_osc_reset(ox_osc_t *o, uint32_t seed)
{
    uint8_t *b = (uint8_t *)o;
    uint32_t i;
    for (i = 0; i < sizeof *o; i++)
        b[i] = 0;
    o->rng = seed;
    o->w1.pw = o->w2.pw = 0.5f;
}

/* OB-Xf draws three numbers a frame from one generator (oscillator 1's jitter, 2's, the mixer's noise). The noise takes
 * every third here too, so it is the same noise; the jitters take the first two of a block */
#define LCG_A 1103515245u
#define LCG_C 12345u
#define LCG_A3 (LCG_A * LCG_A * LCG_A)
#define LCG_C3 (LCG_C * (LCG_A * LCG_A + LCG_A + 1u))

/* a run of one oscillator's frames: what the loop keeps in registers, handed over at an edge */
typedef struct {
    float *ring;
    float ph, d;                        /* the phase after its step d, not wrapped yet (on return: wrapped) */
    float lim;                          /* the next edge's place */
    float slope, off;                   /* the plain wave: slope x phase + off */
    float dlim;                         /* a frame's change of lim (the width, moving) */
    float pw, dp;                       /* the width at the block's start; its change a frame */
    uint32_t pos, high, kind;
    ox_wraps_t *out;                    /* oscillator 1: where its wraps go (0: nobody asks) */
} run_t;

/* one band-limited edge, `off` of a frame ago, in frame `at` of the ring's: taken from the 15 before it to the 15 after */
OX_HOT static __attribute__((noinline)) void edge(float *ring, uint32_t at, const float *table, float off, float scale)
{
    float x = off * 64.0f, b, a;
    int32_t k = (int32_t)x, n, m;
    const float *r;
    float *q;
    if (k > 63)
        k = 63;
    b = ((float)k - x) * scale;         /* (taken away: both weights negated) */
    a = -scale - b;
    r = table + k * OX_BLEP_N + 1;      /* (a row's first point falls on a frame gone out already) */
    at = (at - 15u) & (OX_RING - 1u);
    q = ring + at;
    n = (int32_t)(OX_RING - at);
    m = 31 - n;
    if (m <= 0)
        n = 31;
    for (;;) {
        for (; n >= 4; n -= 4, q += 4, r += 4) {
            q[0] += r[0] * a + r[OX_BLEP_N] * b;
            q[1] += r[1] * a + r[OX_BLEP_N + 1] * b;
            q[2] += r[2] * a + r[OX_BLEP_N + 2] * b;
            q[3] += r[3] * a + r[OX_BLEP_N + 3] * b;
        }
        for (; n > 0; n--, q++, r++)
            *q += r[0] * a + r[OX_BLEP_N] * b;
        if (m <= 0)
            return;
        n = m;
        m = 0;
        q = ring;
    }
}

/* where the run goes on from here: the plain wave and the next edge, at the width pw */
static void aim(run_t *c, float pw)
{
    c->lim = 1.0f;
    c->dlim = 0.0f;
    if (!c->kind) {                     /* a triangle: up to the middle, down from there */
        const uint32_t up = c->ph < 0.5f;
        if (up) c->lim = 0.5f;
        c->slope = up ? 2.0f : -2.0f;
        c->off = up ? -0.5f : 1.5f;
        return;
    }
    c->slope = c->kind & OX_SAW ? 1.0f : 0.0f;
    c->off = c->kind & OX_SAW ? -0.5f : 0.0f;
    if (c->kind & OX_PULSE) {
        c->off += c->high ? pw : pw - 1.0f;
        if (!c->high) {
            c->lim = pw;
            c->dlim = c->dp;
        }
    }
}

/* the edges of frame i: the phase has passed lim, or oscillator 1 resets it (sr, sf of a frame ago) */
OX_HOT static __attribute__((noinline)) void edges(run_t *c, uint32_t i, uint32_t sr, float sf)
{
    const uint32_t at = c->pos + i, kind = c->kind;
    const float x = c->ph, d = c->d, di = 1.0f / d, off = (x - 1.0f) * di, pw = c->pw + c->dp * (float)(int32_t)(i + 1u);
    const uint32_t wrap = x >= 1.0f && (!sr || off > sf);       /* a wrap the sync's reset did not come before */
    float *ring = c->ring, scale;
    if (kind) {
        scale = (kind & OX_SAW) && wrap ? 1.0f : 0.0f;
        if (kind & OX_PULSE) {
            const float sum = d - c->dp;
            float y = x;
            uint32_t hi = c->high;
            if (hi && wrap) {
                y -= 1.0f;
                scale += 1.0f;
                hi = 0;
            }
            if (!hi && y >= pw && y - sum <= pw) {
                const float f = (y - pw) / sum;
                if (!sr || f > sf) {
                    edge(ring, at, ox_step, f, -1.0f);
                    hi = 1;
                    if (y >= 1.0f && wrap) {            /* up and down again within the frame */
                        scale += 1.0f;
                        hi = 0;
                    }
                }
            }
            c->high = hi;
        }
        if (scale != 0.0f)
            edge(ring, at, ox_step, off, scale);
        if (sr) {
            scale = 0.0f;
            if (kind & OX_SAW)
                scale = (wrap ? x - 1.0f : x) - d * sf;
            if (kind & OX_PULSE)
                scale += c->high ? 1.0f : 0.0f;
            edge(ring, at, ox_step, sf, scale);
        }
    } else {
        const float g = 64.0f * d;
        float y = x, f;
        if (wrap) {
            y -= 1.0f;
            edge(ring, at, ox_ramp, off, -g);
        }
        if ((wrap || x < 1.0f) && y >= 0.5f && y - d < 0.5f) {
            f = (y - 0.5f) * di;
            if (!sr || f > sf)
                edge(ring, at, ox_ramp, f, g);
        }
        if (sr) {
            const float t = y - d * sf;
            if (t > 0.5f)
                edge(ring, at, ox_ramp, sf, -g);
            edge(ring, at, ox_step, sf, 1.0f - 2.0f * ox_absf(t - 0.5f));
        }
    }
    if (x >= 1.0f) {
        c->ph = x - 1.0f;
        if (c->out && c->out->n < OX_NSYNC) {
            c->out->at[c->out->n] = (uint8_t)i;
            c->out->off[c->out->n++] = c->ph * di;
        }
    }
    if (sr) c->ph = d * sf;
    c->high = c->ph >= pw;
    aim(c, pw);
}

/* frames i .. end of the run: a loop for each of its forms (the flags are constants at each call).
 * pm: the pitch's factor each frame, or 0; d, dd: the step and its ramp */
#define MOVE 4u                         /* the pulse's width moves */
OX_INLINE float loop(run_t *c, uint32_t i, const uint32_t end, float d, const float dd, const float *pm, const uint32_t kind)
{
    float ph = c->ph, lim = c->lim, off = c->off, slope = c->slope, dlim = c->dlim;
    const float dp = c->dp;
    float *q = c->ring + c->pos;
    do {
        float e;
        d += dd;
        e = d;
        if (pm) {
            e *= pm[i];
            if (e > 0.45f) e = 0.45f;
        }
        ph += e;
        if (kind & MOVE) {
            off += dp;
            lim += dlim;
        }
        if (ph >= lim) {
            c->ph = ph;
            c->d = e;
            edges(c, i, 0, 0.0f);
            ph = c->ph; lim = c->lim; off = c->off;
            if (!(kind & 3u)) slope = c->slope;
            if (kind & MOVE) dlim = c->dlim;
        }
        if (kind & OX_SAW) q[i] += ph + off;
        else if (kind & OX_PULSE) q[i] += off;
        else q[i] += ph * slope + off;
    } while (++i < end);
    c->ph = ph; c->lim = lim; c->off = off;
    return d;
}

OX_INLINE float forms(run_t *c, uint32_t i, uint32_t end, float d, float dd, const float *pm, uint32_t form)
{
    switch (form) {
    case 0: return loop(c, i, end, d, dd, pm, 0u);
    case OX_SAW: return loop(c, i, end, d, dd, pm, OX_SAW);
    case OX_PULSE: return loop(c, i, end, d, dd, pm, OX_PULSE);
    case OX_SAW | OX_PULSE: return loop(c, i, end, d, dd, pm, OX_SAW | OX_PULSE);
    case OX_PULSE | MOVE: return loop(c, i, end, d, dd, pm, OX_PULSE | MOVE);
    default: return loop(c, i, end, d, dd, pm, OX_SAW | OX_PULSE | MOVE);
    }
}
OX_HOT static __attribute__((noinline)) float plain(run_t *c, uint32_t i, uint32_t end, float d, float dd, uint32_t form)
{
    return forms(c, i, end, d, dd, 0, form);
}
OX_HOT static __attribute__((noinline)) float bent(run_t *c, uint32_t i, uint32_t end, float d, float dd, const float *pm,
                                                   uint32_t form)
{
    return forms(c, i, end, d, dd, pm, form);
}

/* One oscillator, one block, into its ring. pm: oscillator 2's cross-mod; in: the resets it takes; out: 1's wraps */
OX_HOT static void wave(ox_wave_t *w, uint32_t pos, uint32_t kind, float inc, float bow, float pw_to, float jit,
                        const float *pm, const ox_wraps_t *in, ox_wraps_t *out)
{
    run_t c;
    const float dd = (inc - w->inc) * (1.0f / OX_CTL);
    float d = w->inc + bow + jit * (w->inc + inc);
    const float *next = 0;
    uint32_t i, k, form;
    float *q = w->ring + ((pos + OX_CTL) & (OX_RING - 1u));
    for (i = 0; i < OX_CTL; i += 4u) {  /* the frames this block's edges reach first */
        q[i] = q[i + 1u] = q[i + 2u] = q[i + 3u] = 0.0f;
    }
    c.ring = w->ring;
    c.pos = pos;
    c.kind = kind;
    c.ph = w->ph;
    c.high = w->high;
    c.pw = w->pw;
    c.dp = kind & OX_PULSE ? (pw_to - w->pw) * (1.0f / OX_CTL) : 0.0f;
    c.out = out;
    aim(&c, c.pw);
    form = kind | (c.dp != 0.0f ? MOVE : 0u);
    for (i = k = 0; i < OX_CTL;) {
        uint32_t end = OX_CTL;
        if (in && k < in->n) {
            end = in->at[k];
            next = in->off + k;
        } else
            next = 0;
        if (i < end)
            d = pm ? bent(&c, i, end, d, dd, pm, form) : plain(&c, i, end, d, dd, form);
        i = end;
        if (next) {                     /* the frame of a reset, by itself */
            float e;
            d += dd;
            e = pm ? d * pm[i] : d;
            c.d = e > 0.45f ? 0.45f : e;
            c.ph += c.d;
            edges(&c, i, 1u, *next);
            c.ring[pos + i] += c.ph * c.slope + c.off;
            i++;
            k++;
        }
    }
    w->ph = c.ph;
    w->high = c.high;
    w->inc = inc;
    w->pw = pw_to;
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
    const uint32_t pos = o->pos;
    const float jit = p->jitter * (JIT * WHITE * 0.25f * 0.5f);     /* (0.5: of the sum of the block's first and last step) */
    const float *a, *c;
    uint32_t r1 = o->rng * LCG_A + LCG_C, r2 = r1 * LCG_A + LCG_C, r = r2 * LCG_A + LCG_C;
    ox_wraps_t now, in;
    float pm[OX_CTL];
    uint32_t i;
    if (o->w1.inc == 0.0f) {            /* the first block: no glide from nothing */
        o->w1.inc = p->inc1; o->w2.inc = p->inc2;
        o->w1.pw = p->pw1; o->w2.pw = p->pw2;
    }
    now.n = in.n = 0;
    wave(&o->w1, pos, p->wave1, p->inc1, p->bow1, p->pw1, (float)(int32_t)r1 * jit, 0, 0, p->sync ? &now : 0);
    if (p->sync) {                      /* 1's wraps reset 2 15 frames later: all but this block's first frame's, next time */
        for (i = 0; i < o->wraps.n; i++)
            if (o->wraps.at[i]) {
                in.at[in.n] = (uint8_t)(o->wraps.at[i] - 1u);
                in.off[in.n++] = o->wraps.off[i];
            }
        if (now.n && !now.at[0] && in.n < OX_NSYNC) {
            in.at[in.n] = OX_CTL - 1;
            in.off[in.n++] = now.off[0];
        }
        for (i = 0; i < now.n; i++) {
            o->wraps.at[i] = now.at[i];
            o->wraps.off[i] = now.off[i];
        }
    }
    o->wraps.n = now.n;
    o->w1.ring[OX_RING] = o->w1.ring[0];
    o->w1.ring[OX_RING + 1u] = o->w1.ring[1];
    a = o->w1.ring + ((pos - 30u) & (OX_RING - 1u));
    if (p->xmod != 0.0f) {
        const float xm = p->xmod * (float)POW_N;
        for (i = 0; i < OX_CTL; i++) {  /* 2^x: the nearest 32nd of an octave, and from there by ln 2 / 32 */
            const float x = ox_clampf(a[i] * xm, -(POW_OCT - 1.0f) * POW_N, (POW_OCT - 1.0f) * POW_N) + (POW_OCT * POW_N + 0.5f);
            const int32_t k = (int32_t)x;
            const float f = x - 0.5f - (float)k;
            pm[i] = ox_pow[k] * (1.0f + f * (0.0216608494f + f * 2.34596e-4f));
        }
    }
    wave(&o->w2, pos, p->wave2, p->inc2, p->bow2, p->pw2, (float)(int32_t)r2 * jit, p->xmod != 0.0f ? pm : 0,
         in.n ? &in : 0, 0);
    o->w2.ring[OX_RING] = o->w2.ring[0];
    c = o->w2.ring + ((pos - 15u) & (OX_RING - 1u));
    {
        const float lv = 3.0f * p->level, m1 = lv * p->mix1, m2 = lv * p->mix2, rg = lv * p->ring, nl = lv * (p->noise + 0.0006f);
        if (p->color != OX_WHITE) {
            r = colored(o, p->color, r, out);
            for (i = 0; i < OX_CTL; i++)
                out[i] = c[i] * m2 + out[i] * nl + a[i] * (m1 + c[i] * rg);
        } else {
            const float nz = WHITE * nl;
            uint32_t last;
            i = 0;
            do {
                const float y = c[i];
                out[i] = a[i] * (m1 + y * rg) + y * m2 + (float)(int32_t)r * nz;
                last = r;
                r = r * LCG_A3 + LCG_C3;
            } while (++i < OX_CTL);
            r = last;
        }
        o->rng = r;
    }
    o->pos = (pos + OX_CTL) & (OX_RING - 1u);
}
