/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Kris Bishop (bk40-home). From OB-Xf: see ox_env.h */
#include "ox_env.h"

#define FRAMES 44.1f                    /* a millisecond */
#define LN2 0.693147181f
#define ATTACK_LN (-7.17011954f)        /* ln 0.001 - ln 1.3 */

OX_INLINE float pow8(float x) { x *= x; x *= x; return x * x; }
OX_INLINE float least(float a, float b) { return a < b ? a : b; }
OX_INLINE float attack_level(const ox_env_t *e, const ox_env_par_t *p) { return e->out + p->curve * (e->lin - e->out); }

void ox_env_set(ox_env_par_t *p, float attack, float decay, float sus, float release, float curve, float stretch)
{
    const float a = attack * stretch * FRAMES;
    p->a = 1.0f + ATTACK_LN / (3.0f * a);
    p->a8 = pow8(p->a);
    p->a16 = p->a8 * p->a8;
    p->line = 0.9f / (0.966666667f * a);
    p->d = 1.0f + LN2 * ox_log2f(least(sus + 0.0001f, 0.99f)) / (decay * stretch * FRAMES);
    p->d8 = pow8(p->d);
    p->d16 = p->d8 * p->d8;
    p->r = LN2 / (release * stretch * FRAMES);
    p->sus = sus;
    p->curve = curve;
}

void ox_env_reset(ox_env_t *e)
{
    e->out = e->lin = 0.0f;
    e->r = e->r8 = e->r16 = e->mid = 0.0f;
    e->stage = OX_ENV_SILENT;
}

void ox_env_attack(ox_env_t *e, const ox_env_par_t *p)
{
    e->stage = OX_ENV_ATTACK;
    if (e->out != 0.0f) {               /* from a level: shared 1.6 : 1 between the curve and the line, as OB-Xf */
        const float x = e->out / ((1.0f - p->curve) * (1.6f / 2.6f) + p->curve * (1.0f / 2.6f));
        e->out = (1.6f / 2.6f) * x;
        e->lin = (1.0f / 2.6f) * x;
    } else
        e->lin = 0.0f;
}

static void release_rate(ox_env_t *e, const ox_env_par_t *p)
{
    e->r = 1.0f + (-16.6096405f - ox_log2f(e->out + 0.0001f)) * p->r;
    e->r8 = pow8(e->r);
    e->r16 = e->r8 * e->r8;
}

void ox_env_release(ox_env_t *e, const ox_env_par_t *p)
{
    if (e->stage == OX_ENV_ATTACK)
        e->out = least(attack_level(e, p), 0.99f);
    if (e->stage != OX_ENV_RELEASE)
        release_rate(e, p);
    e->stage = OX_ENV_RELEASE;
}

void ox_env_changed(ox_env_t *e, const ox_env_par_t *p)
{
    if (e->stage == OX_ENV_RELEASE)
        release_rate(e, p);
}

/* one frame, OB-Xf's processSample */
static float frame(ox_env_t *e, const ox_env_par_t *p)
{
    switch (e->stage) {
    case OX_ENV_ATTACK:
        if (e->out - 1.0f <= -0.1f) {
            e->out = 1.0f - (1.0f - e->out) * p->a;
            e->lin += p->line;
            return attack_level(e, p);
        }
        e->out = least(attack_level(e, p), 0.99f);
        e->stage = OX_ENV_DECAY;
        /* fall through */
    case OX_ENV_DECAY:
        if (e->out - p->sus < 1.0e-5f)
            e->stage = OX_ENV_SUSTAIN;
        else
            e->out *= p->d;
        break;
    case OX_ENV_SUSTAIN:
        e->out = least(p->sus, 0.9f);
        break;
    case OX_ENV_RELEASE:
        if (e->out > 2.0e-5f)
            e->out *= e->r;
        else
            e->stage = OX_ENV_SILENT;
        break;
    default:
        e->out = 0.0f;
        break;
    }
    return e->out;
}

float ox_env_step(ox_env_t *e, const ox_env_par_t *p)
{
    float to;
    uint32_t i;
    switch (e->stage) {
    case OX_ENV_ATTACK:
        to = 1.0f - (1.0f - e->out) * p->a16;
        if (to > 0.9f) break;
        e->mid = 1.0f - (1.0f - e->out) * p->a8;
        e->mid += p->curve * (e->lin + 8.0f * p->line - e->mid);
        e->out = to;
        e->lin += 16.0f * p->line;
        return attack_level(e, p);
    case OX_ENV_DECAY:
        to = e->out * p->d16;
        if (to - p->sus < 1.0e-5f) break;
        e->mid = e->out * p->d8;
        return e->out = to;
    case OX_ENV_SUSTAIN:
        return e->mid = e->out = least(p->sus, 0.9f);
    case OX_ENV_RELEASE:
        to = e->out * e->r16;
        if (to <= 2.0e-5f) break;
        e->mid = e->out * e->r8;
        return e->out = to;
    default:
        return e->mid = e->out = 0.0f;
    }
    for (i = 0, to = 0.0f; i < OX_CTL; i++) {
        to = frame(e, p);
        if (i == 7u) e->mid = to;
    }
    return to;
}
