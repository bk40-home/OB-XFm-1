/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
/* app/dsp's synth on its own (sh tests/run_tests.sh): every factory patch stays finite and falls silent; the shares add up;
 * the voices are given out as they should; the limiter's promises. Its sound against OB-Xf: sh tools/compare/run.sh */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "ox_factory.h"
#include "ox_limit.h"
#include "ox_synth.h"

static int bad;
#define CHECK(x) do { if (!(x)) { printf("synth_test: line %d: %s\n", __LINE__, #x); bad++; } } while (0)
static ox_synth_t y, y2;
static float a[512], b[512], c[512];

static float block(ox_synth_t *s)
{
    float m = 0.0f;
    ox_synth_begin(s, 256);
    ox_synth_share(s, 0, 1, a, 0);
    for (int i = 0; i < 512; i++) {
        if (!isfinite(a[i])) return INFINITY;
        if (fabsf(a[i]) > m) m = fabsf(a[i]);
    }
    return m;
}
static unsigned gated(void) { unsigned n = 0; for (unsigned i = 0; i < OX_VOICES; i++) n += y.voice[i].gated; return n; }
static int yes(void) { return 1; }

int main(void)
{
    ox_patch_t p;
    float top = 0.0f;
    int loudest = 0;
    ox_synth_init(&y, 7);
    for (int k = 0; k < OX_FACTORY_N; k++) {            /* patch after patch on one synth, as it is played */
        ox_factory_get(&p, k);
        ox_synth_patch(&y, &p);
        for (unsigned i = 0; i < 6; i++) ox_synth_on(&y, 36 + 11 * i, 1.0f);
        ox_synth_bend(&y, k & 1 ? 1.0f : -1.0f);
        for (int t = 0; t < 60; t++) {
            const float m = block(&y);
            if (!(m < 8.0f)) { printf("synth_test: patch %d %s peaks at %g\n", k, p.name, (double)m); bad++; ox_synth_init(&y, 7); break; }
            if (m > top) { top = m; loudest = k; }
        }
        ox_synth_release(&y);
        CHECK(gated() == 0);
    }
    printf("synth_test: 6 notes of every patch, loudest %.2f (%d)\n", (double)top, loudest);

    ox_patch_init(&p);                                  /* it falls silent by itself */
    ox_synth_patch(&y, &p);
    ox_synth_panic(&y);
    ox_synth_on(&y, 60, 1.0f);
    CHECK(block(&y) > 0.0f);
    ox_synth_off(&y, 60);
    for (int t = 0; t < 40; t++) block(&y);
    CHECK(ox_synth_begin(&y, 256) == 0 && block(&y) == 0.0f);

    p.q[OX_P_POLYPHONY] = 31;                           /* 12 at most; the oldest gives way */
    ox_synth_patch(&y, &p);
    for (unsigned i = 0; i < 13; i++) ox_synth_on(&y, 40 + i, 1.0f);
    CHECK(gated() == 12);
    for (unsigned i = 0; i < OX_VOICES; i++) CHECK(y.voice[i].note != 40);
    ox_synth_on(&y, 45, 0.5f);                          /* a key again: its own voice */
    CHECK(gated() == 12);
    ox_synth_off(&y, 52);                               /* key 40 waits: the last one's voice goes back to it */
    CHECK(gated() == 12);
    { unsigned n = 0; for (unsigned i = 0; i < OX_VOICES; i++) n += y.voice[i].note == 40; CHECK(n == 1); }
    y2 = y;                                             /* two shares are the whole */
    ox_synth_begin(&y, 256); ox_synth_begin(&y2, 256);
    ox_synth_share(&y, 0, 1, a, 0);
    ox_synth_share(&y2, 1, 2, c, 0); ox_synth_share(&y2, 0, 2, b, 0);
    float d = 0.0f;
    for (int i = 0; i < 512; i++) d = fmaxf(d, fabsf(a[i] - b[i] - c[i]));
    CHECK(d < 1e-5f);
    ox_synth_begin(&y, 256);                            /* no time: all left out, and counted */
    ox_synth_share(&y, 1, 2, a, yes);
    CHECK(y.left_out[1] == 6 && a[0] == 0.0f);
    p.q[OX_P_POLYPHONY] = 0;                            /* one voice */
    ox_synth_patch(&y, &p);
    CHECK(gated() <= 1);
    ox_synth_release(&y);
    ox_synth_on(&y, 50, 1.0f); ox_synth_on(&y, 52, 1.0f);
    CHECK(gated() == 1 && y.voice[0].note == 52);
    ox_synth_off(&y, 52);                               /* the key still down has it back */
    CHECK(gated() == 1 && y.voice[0].note == 50);
    ox_synth_on(&y, 52, 1.0f); ox_synth_off(&y, 50);
    ox_synth_pedal(&y, 1); ox_synth_off(&y, 52);        /* the pedal */
    for (int t = 0; t < 40; t++) block(&y);
    CHECK(block(&y) > 0.0f);
    ox_synth_pedal(&y, 0);
    for (int t = 0; t < 40; t++) block(&y);
    CHECK(block(&y) == 0.0f);

    p.q[OX_P_POLYPHONY] = 31; p.q[OX_P_UNISON] = 1; p.q[OX_P_UNISON_VOICES] = 7;       /* unison: 8 a key, 12 voices */
    ox_synth_patch(&y, &p);
    ox_synth_panic(&y);
    ox_synth_on(&y, 60, 1.0f);
    CHECK(gated() == 8);
    ox_synth_on(&y, 64, 1.0f);
    CHECK(gated() == 12);
    ox_synth_panic(&y);
    ox_synth_uni_max(&y, 3);                            /* UNI MAX 3: four keys, whole */
    for (unsigned i = 0; i < 4; i++) ox_synth_on(&y, 60 + i, 1.0f);
    for (unsigned k = 60; k < 64; k++) {
        unsigned n = 0;
        for (unsigned i = 0; i < OX_VOICES; i++) n += y.voice[i].gated && y.voice[i].note == k;
        CHECK(n == 3);
    }
    ox_synth_uni_max(&y, 0);
    ox_synth_panic(&y);
    CHECK(gated() == 0);

    ox_lfo_par_t lp;                                    /* the LFO: a sine of 1 at 5 Hz, a second long */
    ox_lfo_t lf;
    ox_lfo_set(&lp, 5.0f, -1.0f, 0.0f, 0.0f, 0.0f);
    ox_lfo_reset(&lf, 3);
    float lo = 0.0f, hi = 0.0f, was = 0.0f;
    int ups = 0;
    for (int t = 0; t < 2756; t++) {
        ox_lfo_step(&lf, &lp);
        lo = fminf(lo, lf.end); hi = fmaxf(hi, lf.end);
        ups += was < 0.0f && lf.end >= 0.0f;
        was = lf.end;
    }
    CHECK(ups >= 4 && ups <= 5 && hi > 0.99f && hi < 1.001f && lo < -0.99f && lo > -1.001f);
    CHECK(ox_lfo_beat(0.5f) == 1.0f && ox_lfo_beat(1.0f) == 16.0f);

    static ox_limit_t l;
    enum { LATE = 2 * OX_LIMIT_LATE };                  /* (values, both channels) */
    ox_limit_init(&l);
    for (int i = 0; i < 512; i++) a[i] = b[i] = 0.9f * sinf((float)i * 0.05f);
    ox_limit_run(&l, a, 256, 0.94f);
    CHECK(!memcmp(a + LATE, b, (512 - LATE) * sizeof *a));     /* under the ceiling: the same bits, late */
    ox_limit_init(&l);
    top = 0.0f;
    for (int t = 0; t < 40; t++) {
        for (int i = 0; i < 512; i++) a[i] = 6.0f * sinf((float)(t * 512 + i) * 0.05f);
        ox_limit_run(&l, a, 256, 0.94f);
        for (int i = 0; i < 512; i++) top = fmaxf(top, fabsf(a[i]));
    }
    CHECK(top < 0.94f + 1e-4f);                         /* never over it */
    CHECK(l.gain < 0.17f);
    for (int t = 0; t < 700; t++) { memset(a, 0, sizeof a); ox_limit_run(&l, a, 256, 0.94f); }
    CHECK(l.gain == 1.0f);
    /* a lone peak anywhere in a block: under the ceiling, and no corner in the gain (heard as a click). On a steady 0.5 the
     * output is the gain; from one frame to the next its steepness may change by a 32nd of what the whole fall in 16 frames has */
    for (int at = 0; at < 256; at += 5) {
        float was = 0.5f, slope = 0.0f, bend = 0.0f;
        ox_limit_init(&l);
        for (int t = 0; t < 8; t++) {
            for (int i = 0; i < 512; i++) a[i] = 0.5f;
            if (t == 3) a[2 * at + 1] = 4.0f;           /* (the right alone: the left shows the gain) */
            ox_limit_run(&l, a, 256, 0.94f);
            if (!t) continue;                           /* (the silence before it) */
            for (int i = 0; i < 256; i++) {
                const float d = a[2 * i] - was;
                bend = fmaxf(bend, fabsf(d - slope));
                CHECK(fabsf(a[2 * i + 1]) < 0.94f + 1e-4f);
                was = a[2 * i];
                slope = d;
            }
        }
        CHECK(bend < 0.5f * (1.0f - 0.94f / 4.0f) / 16.0f / 32.0f);
    }
    if (!bad) printf("synth_test: ok (a voice %u bytes, the synth %u)\n", (unsigned)sizeof(ox_voice_t), (unsigned)sizeof y);
    return bad != 0;
}
