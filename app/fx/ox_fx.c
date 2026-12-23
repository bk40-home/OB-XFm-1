/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
#include "ox_fx.h"
#include "ox_limit.h"
#include "mv_fx.h"
#include "mv_reverb.h"

_Static_assert(OX_FX_FREEZE - OX_FX_REVERB == MV_RV_FREEZE && OX_FX_N - OX_FX_REVERB == MV_RV_N, "the plate's settings, in its order");
#define FADE OX_LIMIT_LATE

static struct {
    mv_fx_t fx;
    mv_rv_t rv;
    ox_limit_t limit;
    uint32_t at;                            /* 0 off; to FADE the limiter fills, to 2 FADE it fades in; 2 FADE: on */
    uint32_t held;                          /* frames the limiter still holds after the last sound */
    float in;                               /* what the effects hear fades in, or a note already there starts in them with a click */
    uint8_t on;                             /* a level is up */
} g;

void ox_fx_init(void)
{
    mv_fx_init(&g.fx);
    mv_rv_init(&g.rv);
    ox_limit_init(&g.limit);
    g.at = g.held = 0;
    g.in = 0.0f;
    g.on = 0;
}

void ox_fx_set(const ox_fx_set_t *set)
{
    const uint8_t *v = set->v;
    uint8_t b[67];                          /* mv_fx_set reads a JP patch: its bytes 61 .. 66 */
    const int chorus = g.fx.on_mfx, reverb = g.rv.on;
    b[61] = v[OX_FX_CHORUS_TYPE] < OX_FX_CHORUSES ? v[OX_FX_CHORUS_TYPE] : 0u;     /* (12, DISTORTION, is mono: not here) */
    b[62] = v[OX_FX_CHORUS];
    b[63] = v[OX_FX_DELAY_TYPE];
    b[64] = v[OX_FX_DELAY_TIME];
    b[65] = v[OX_FX_DELAY_BACK];
    b[66] = v[OX_FX_DELAY];
    mv_fx_set(&g.fx, b, 0u, 0u);
    mv_rv_set(&g.rv, v + OX_FX_REVERB);
    if (!chorus && g.fx.on_mfx) mv_fx_clear(&g.fx);     /* what was in the lines when it was turned down is not heard now */
    if (!reverb && g.rv.on) mv_rv_clear(&g.rv);
    if (!g.on) g.in = 0.0f;
    g.on = (uint8_t)(g.fx.on_mfx | g.fx.on_dly | g.rv.on);
}

int ox_fx_on(void) { return g.on || g.at; }
int ox_fx_tail(void) { return ox_fx_on() && (g.held || mv_fx_ringing(&g.fx) || mv_rv_ringing(&g.rv)); }

/* 16 frames of what the effects add, onto lr */
static void add(float *lr)
{
    int32_t bus[OX_CTL], out[2u * OX_CTL], any = 0;
    uint32_t i;
    for (i = 0; i < OX_CTL; i++) {
        bus[i] = (int32_t)((lr[2u * i] + lr[2u * i + 1u]) * 16384.0f * g.in);
        if (g.in < 1.0f) g.in += 1.0f / 512.0f;
        any |= bus[i];
        out[2u * i] = out[2u * i + 1u] = 0;
    }
    if (any) g.held = FADE + OX_CTL;
    else if (!mv_fx_ringing(&g.fx) && !mv_rv_ringing(&g.rv)) {       /* silence in, no tail: nothing is worked out */
        g.held -= g.held < OX_CTL ? g.held : OX_CTL;
        return;
    }
    mv_fx_out(&g.fx, bus, out, OX_CTL);     /* (the bus comes out with it, on both sides) */
    mv_rv_process(&g.rv, out, OX_CTL);
    for (i = 0; i < OX_CTL; i++) {
        lr[2u * i] += (float)(out[2u * i] - bus[i]) * (1.0f / 32768.0f);
        lr[2u * i + 1u] += (float)(out[2u * i + 1u] - bus[i]) * (1.0f / 32768.0f);
    }
}

void ox_fx_run(float *lr, uint32_t n, float ceiling)
{
    float dry[2u * OX_CTL];
    uint32_t i;
    if (!g.on && !g.at) return;
    if (!g.at) ox_limit_init(&g.limit);
    for (; n >= OX_CTL; n -= OX_CTL, lr += 2u * OX_CTL) {
        const int fading = g.at < 2u * FADE || !g.on;
        if (!g.on && !g.at) return;
        if (fading) for (i = 0; i < 2u * OX_CTL; i++) dry[i] = lr[i];
        if (g.on) add(lr);
        ox_limit_run(&g.limit, lr, OX_CTL, ceiling);
        if (!fading) continue;
        for (i = 0; i < OX_CTL; i++) {
            const float w = g.at <= FADE ? 0.0f : (float)(g.at - FADE) * (1.0f / (float)FADE);
            lr[2u * i] = dry[2u * i] + (lr[2u * i] - dry[2u * i]) * w;
            lr[2u * i + 1u] = dry[2u * i + 1u] + (lr[2u * i + 1u] - dry[2u * i + 1u]) * w;
            if (g.on) g.at += g.at < 2u * FADE;
            else g.at = g.at > FADE + 1u ? g.at - 1u : 0u;
        }
    }
}
