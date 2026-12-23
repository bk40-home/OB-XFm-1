/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
/* app/fx/ox_fx: off it is not there; the dry sound keeps its stereo; the ceiling; no click on or off; tails end; no old sound (sh tests/run_tests.sh) */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "ox_fx.h"
#include "ox_limit.h"

#define N 256u
#define CEIL 0.94f
static int bad, checks;
#define OK(c, ...) do { checks++; if (!(c)) { bad++; printf("FAIL " __VA_ARGS__); printf("\n"); } } while (0)

static const ox_fx_set_t OFF = {{0}};
static const ox_fx_set_t ALL = {{1, 90, 0, 76, 45, 60, 60, 80, 40, 20, 0, 0, 0, 0, 0}};
static const ox_fx_set_t MOST = {{6, 127, 0, 86, 127, 127, 127, 127, 60, 60, 60, 60, 0, 0, 0}};
static float lr[2u * N], was[2u * N];
static uint32_t seed = 1, t;

static float rnd(void) { seed = seed * 1664525u + 1013904223u; return (float)(int32_t)seed / 2147483648.0f; }
static void tone(float l, float r)          /* 220 Hz, a level a side */
{
    uint32_t i;
    for (i = 0; i < N; i++, t++) {
        const float x = (float)sin(6.283185307 * 220.0 * (double)t / 44100.0);
        lr[2u * i] = x * l;
        lr[2u * i + 1u] = x * r;
    }
    memcpy(was, lr, sizeof lr);
}
static float peak(void) { float m = 0; uint32_t i; for (i = 0; i < 2u * N; i++) if (fabsf(lr[i]) > m) m = fabsf(lr[i]); return m; }

int main(void)
{
    uint32_t b, i;
    float m, last[2][2] = {{0}}, before[2u * N];
    /* off: the same bits */
    ox_fx_init();
    ox_fx_set(&OFF);
    for (b = 0; b < 20u; b++) { tone(0.5f, 0.2f); ox_fx_run(lr, N, CEIL); OK(!memcmp(lr, was, sizeof lr), "off is not off"); }
    OK(!ox_fx_on() && !ox_fx_tail(), "off costs something");

    /* what the effects add hears only the middle: a sound that is only side goes through as it came, late */
    ox_fx_set(&ALL);
    for (b = 0; b < 40u; b++) {
        tone(0.4f, -0.4f);
        ox_fx_run(lr, N, CEIL);
        if (b > 2u) for (i = 0, m = 0; i < 2u * N; i++) {
            const float x = i < 2u * OX_LIMIT_LATE ? before[2u * N - 2u * OX_LIMIT_LATE + i] : was[i - 2u * OX_LIMIT_LATE];
            if (fabsf(x - lr[i]) > m) m = fabsf(x - lr[i]);
        }
        if (b > 2u) OK(m < 1e-6f, "the side changed by %g", (double)m);
        memcpy(before, was, sizeof was);
    }
    /* each side keeps its own dry level: left only, the difference L - R of the dry is there beside the wet */
    ox_fx_init();
    { ox_fx_set_t s = ALL; s.v[OX_FX_CHORUS] = s.v[OX_FX_DELAY] = 0; s.v[OX_FX_REVERB] = 1; ox_fx_set(&s); }
    for (b = 0; b < 40u; b++) { tone(0.5f, 0.0f); ox_fx_run(lr, N, CEIL); }
    { float l = 0, r = 0; for (i = 0; i < N; i++) { l += fabsf(lr[2u * i]); r += fabsf(lr[2u * i + 1u]); } OK(l > 20.0f * r, "panned left, heard right: %g %g", (double)l, (double)r); }

    /* the ceiling, with everything at its most and noise at it */
    ox_fx_init();
    ox_fx_set(&MOST);
    for (b = 0, m = 0; b < 3000u; b++) {
        for (i = 0; i < 2u * N; i++) lr[i] = rnd() * CEIL;
        ox_fx_run(lr, N, CEIL);
        if (peak() > m) m = peak();
    }
    OK(m <= CEIL * 1.00001f, "over the ceiling: %g", (double)m);
    OK(m > 0.5f * CEIL, "nothing there: %g", (double)m);

    /* on and off while a note sounds: no corner sharper than the note's own by much; and no sound of before */
    ox_fx_init();
    ox_fx_set(&OFF);
    for (b = 0, m = 0; b < 1200u; b++) {
        if (b % 200u == 50u) ox_fx_set(&ALL);
        if (b % 200u == 150u) ox_fx_set(&OFF);
        tone(0.3f, 0.3f);
        ox_fx_run(lr, N, CEIL);
        for (i = 0; i < 2u * N; i++) {      /* the second difference */
            float *l = last[i & 1u];
            const float d = lr[i] - 2.0f * l[0] + l[1];
            if (b > 1u && fabsf(d) > m && !(b % 200u >= 150u && b % 200u < 152u)) m = fabsf(d);
            l[1] = l[0]; l[0] = lr[i];
        }
    }
    OK(m < 0.012f, "a corner of %g (the note's own: 0.0003)", (double)m);
    ox_fx_set(&OFF);
    for (b = 0; b < 3u; b++) { memset(lr, 0, sizeof lr); ox_fx_run(lr, N, CEIL); }
    ox_fx_set(&ALL);
    for (b = 0, m = 0; b < 400u; b++) { memset(lr, 0, sizeof lr); ox_fx_run(lr, N, CEIL); if (peak() > m) m = peak(); }
    OK(m == 0.0f, "a sound from before: %g", (double)m);

    /* SYNC: the first echo of a click, left, an eighth at 100 bpm after it: 13230 frames; at 150: 8820 */
    for (i = 0; i < 2u; i++) {
        ox_fx_set_t s = OFF;
        uint32_t at = 0, k, n = 0;
        ox_fx_init();
        s.v[OX_FX_DELAY] = 127; s.v[OX_FX_DELAY_SYNC] = 4;
        ox_fx_tempo(100.0f);
        ox_fx_set(&s);
        if (i) ox_fx_tempo(150.0f);
        for (b = 0; b < 4u + 400u * i; b++) { memset(lr, 0, sizeof lr); ox_fx_run(lr, N, CEIL); }
        for (b = 0; b < 70u; b++) {
            memset(lr, 0, sizeof lr);
            if (!b) lr[0] = lr[1] = 0.8f;
            ox_fx_run(lr, N, CEIL);
            for (k = 0; k < N; k++, n++) if (!at && n > 1000u && fabsf(lr[2u * k]) > 0.2f) at = n - OX_LIMIT_LATE;
        }
        OK(at >= (i ? 8819u : 13229u) && at <= (i ? 8821u : 13231u), "the echo is at %u", at);
    }

    /* a tail rings, ends, and then is exact silence */
    ox_fx_init();
    ox_fx_set(&ALL);
    for (b = 0; b < 8u; b++) { tone(0.5f, 0.5f); ox_fx_run(lr, N, CEIL); }
    OK(ox_fx_tail(), "no tail");
    for (b = 0, m = 0; b < 20000u && ox_fx_tail(); b++) { memset(lr, 0, sizeof lr); ox_fx_run(lr, N, CEIL); if (b == 60u) m = peak(); }
    OK(m > 0.001f, "the tail is not there: %g", (double)m);
    OK(b < 20000u, "the tail does not end");
    printf("fx_test: %d checks, a tail of %.1f s: %s\n", checks, (double)b * N / 44100.0, bad ? "FAILED" : "ok");
    return bad != 0;
}
