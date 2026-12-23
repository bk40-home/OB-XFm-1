/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Kris Bishop (bk40-home). From OB-Xf: see ox_voice.h */
#include "ox_voice.h"

#ifndef OX_HOT
#define OX_HOT
#endif
#define A4 9.97732426e-3f               /* 440 / 44100 */
#define CUT_MAX 21930.0f                /* half the rate less 120 Hz */
#define CUT_PUSH 19000.0f
#define LATE (1.0f / 16.0f)             /* 31 frames late is a 16th of the way from two blocks ago to one; 15, from one */

static float draw(uint32_t *r)
{
    *r = *r * 1103515245u + 12345u;
    return (float)(int32_t)*r * 2.32830644e-10f;
}

void ox_voice_init(ox_voice_t *v, uint32_t k, uint32_t seed)
{
    uint32_t r = seed + 7919u * k;
    ox_osc_reset(&v->osc, r);
    ox_filter_reset(&v->flt);
    ox_env_reset(&v->amp);
    ox_env_reset(&v->fil);
    (void)draw(&r);
    v->slop_level = draw(&r);
    v->slop_amp = draw(&r);
    v->slop_fil = draw(&r);
    v->slop_cut = draw(&r);
    v->slop_porta = draw(&r);
    v->drift1 = draw(&r);
    v->drift2 = draw(&r);
    v->osc.w1.ph = draw(&r);
    v->osc.w2.ph = draw(&r);
    v->amp1 = v->amp2 = v->fil1 = v->fil2 = v->level = v->glide = v->vel = 0.0f;
    v->k0 = v->g1 = v->g8 = v->g9 = v->g15 = v->g16 = v->mid2 = v->start2 = 0.0f;
    v->inc2 = A4;
    v->note = 60;
    v->pan = (uint8_t)(k % 8u);
    v->gated = v->pedal = v->sounding = v->fresh = 0;
}

void ox_voice_sound(ox_voice_t *v, const ox_sound_t *s)
{
    const float c = s->porta * (1.0f + v->slop_porta * s->slop_porta) * (OX_PI / 44100.0f), k = c / (1.0f + c);
    /* 1 - (1 - 2k)^n, doubling n: exact for the slowest glides too, where 1 - 2k would round */
    const float q1 = 2.0f * k, q2 = q1 * (2.0f - q1), q4 = q2 * (2.0f - q2), q8 = q4 * (2.0f - q4);
    const float q3 = q1 + q2 - q1 * q2, q7 = q3 + q4 - q3 * q4, q15 = q7 + q8 - q7 * q8;
    v->k0 = -k / (1.0f - q1);
    v->g1 = k;
    v->g8 = q7 + k - q7 * k;
    v->g9 = q8 + k - q8 * k;
    v->g15 = q15 + k - q15 * k;
    v->g16 = q8 * (2.0f - q8);
    ox_env_set(&v->amp_p, s->amp.a, s->amp.d, s->amp.s, s->amp.r, s->amp.curve, 1.0f + v->slop_amp * s->slop_env);
    ox_env_set(&v->fil_p, s->filter.a, s->filter.d, s->filter.s, s->filter.r, s->filter.curve,
               1.0f + v->slop_fil * s->slop_env);
    ox_env_changed(&v->amp, &v->amp_p);
    ox_env_changed(&v->fil, &v->fil_p);
}

void ox_voice_on(ox_voice_t *v, const ox_sound_t *s, uint32_t note, float vel)
{
    if (!v->sounding) {
        ox_env_reset(&v->amp);
        ox_env_reset(&v->fil);
        v->amp1 = v->amp2 = v->fil1 = v->fil2 = v->level = 0.0f;
        v->fresh = 2;
    }
    v->sounding = 1;
    v->vel = vel;
    v->note = (uint8_t)note;
    if (!v->gated || (s->legato & 1u))
        ox_env_attack(&v->amp, &v->amp_p);
    if (!v->gated || (s->legato & 2u))
        ox_env_attack(&v->fil, &v->fil_p);
    v->gated = 1;
}

static void let_go(ox_voice_t *v)
{
    ox_env_release(&v->amp, &v->amp_p);
    ox_env_release(&v->fil, &v->fil_p);
}

void ox_voice_off(ox_voice_t *v)
{
    if (!v->pedal)
        let_go(v);
    v->gated = 0;
}

void ox_voice_pedal(ox_voice_t *v, int down)
{
    if (!down && v->pedal && !v->gated)
        let_go(v);
    v->pedal = down != 0;
}

/* a pitch (semitones, 0 = 440 Hz) to an oscillator's step, held under its limit */
OX_INLINE float step(float pitch)
{
    const float x = A4 * ox_exp2f(pitch * (1.0f / 12.0f));
    return x > 0.45f ? 0.45f : x;
}

/* a block's first step, middle and last: how far the curve's mean is off the straight ramp's (Simpson) */
OX_INLINE float bow(float from, float mid, float to) { return (2.0f * mid - from - to) * (1.0f / 3.0f); }

OX_HOT void ox_voice_render(ox_voice_t *v, const ox_sound_t *s, const ox_ctl_t *c, uint32_t n, float *lr)
{
    ox_osc_par_t p;
    ox_filter_par_t f;
    float buf[OX_CTL];
    const float to = (float)v->note - 93.0f;            /* (-93: OB-Xf's) */
    const float amp_v = (1.0f - (1.0f - v->vel) * s->vel_amp) * s->volume;
    const float fil_v = (1.0f - (1.0f - v->vel) * s->vel_filter) * s->env_sign;
    const float base1 = s->osc1 + s->detune * v->drift1, base2 = s->osc2 + s->detune * v->drift2;
    const float cut0 = v->slop_cut * s->slop_cut - 45.0f, cut_max = s->push ? CUT_PUSH : CUT_MAX;
    const float pr = s->pan[v->pan], pl = 1.0f - pr;
    float level = v->level;
    uint32_t b;
    int32_t i;

    p.jitter = 0.1f;
    p.xmod = s->xmod;
    p.mix1 = s->mix1; p.mix2 = s->mix2; p.ring = s->ring; p.noise = s->noise;
    p.level = 1.0f - s->slop_level * v->slop_level;
    p.color = s->color;
    p.wave1 = s->wave1; p.wave2 = s->wave2; p.sync = s->sync;
    f.bright = s->bright;
    f.four = s->four; f.bp = s->bp; f.push = s->push; f.xpander = s->xpander; f.xmode = s->xmode;

    for (b = 0; b < n; b++, c++, lr += 2 * OX_CTL) {
        const float a0 = ox_env_step(&v->amp, &v->amp_p) * amp_v, e0 = ox_env_step(&v->fil, &v->fil_p) * fil_v;
        const float a = v->amp2 + (v->amp1 - v->amp2) * LATE, e = v->fil2 + (v->fil1 - v->fil2) * LATE;
        const float glide = v->glide, go = to - glide, note = glide + go * v->g15, mid = glide + go * v->g8;
        const float bend = c->bend * (c->bend < 0.0f ? s->bend_down : s->bend_up), bend1 = s->bend1 ? bend : 0.0f;
        const float da = (a - level) * (1.0f / OX_CTL);
        const float em = v->fil.mid * fil_v;
        const int curved = ox_absf(note - glide) > 0.02f || ox_absf(e0 - v->fil1) > 0.001f;
        const uint32_t fresh = v->fresh;
        float x;
        if (fresh == 2u) {              /* from silence: from the glide's place, not from the last note's end */
            const float at = glide + go * v->k0;
            v->osc.w1.inc = step(at + base1 + bend1);
            v->osc.w2.inc = v->inc2;    /* (oscillator 2 has its old pitch for 15 frames more, then the first new one) */
            v->start2 = step((s->key2 ? glide + go * v->g1 : -33.0f) + base2 + bend);
            v->osc.w1.pw = ox_clampf(s->pw * 0.5f + 0.5f, 0.1f, 1.0f);
            v->osc.w2.pw = ox_clampf((s->pw + s->pw2) * 0.5f + 0.5f, 0.1f, 1.0f);
            v->flt.g = -1.0f;
        } else if (fresh)
            v->osc.w2.inc = v->start2;
        if (fresh) v->fresh--;
        p.bow1 = v->osc.w1.inc;
        v->amp2 = v->amp1; v->amp1 = a0;
        v->fil2 = v->fil1; v->fil1 = e0;
        v->glide = glide + go * v->g16;

        p.inc1 = step(note + base1 + bend1 + s->env_pitch1 * e0);
        p.bow1 = curved ? bow(p.bow1, step(mid + base1 + bend1 + s->env_pitch1 * em), p.inc1) : 0.0f;
        x = step((s->key2 ? note : -33.0f) + base2 + bend + s->env_pitch2 * e0);
        if (fresh == 2u) {
            p.inc2 = v->inc2;
            p.bow2 = (v->start2 - v->inc2) * LATE;
        } else {
            p.inc2 = v->inc2 + (x - v->inc2) * LATE;
            p.bow2 = v->mid2 != 0.0f ? bow(v->osc.w2.inc, v->mid2, p.inc2) : 0.0f;
        }
        v->mid2 = curved ? step((s->key2 ? glide + go * v->g9 : -33.0f) + base2 + bend + s->env_pitch2 * em) : 0.0f;
        v->inc2 = x;
        p.pw1 = ox_clampf((s->pw + s->env_pw1 * e0) * 0.5f + 0.5f, 0.1f, 1.0f);
        p.pw2 = ox_clampf((s->pw + s->pw2 + s->env_pw2 * e0) * 0.5f + 0.5f, 0.1f, 1.0f);
        ox_osc_render(&v->osc, &p, buf);

        x = 440.0f * ox_exp2f((c->cutoff + cut0 + s->env_cut * e + s->key * (bend + note + 40.0f)) * (1.0f / 12.0f));
        f.cut_hz = x > cut_max ? cut_max : x;
        f.reso = c->reso;
        f.mode = c->mode;
        ox_filter_coef(&f);
        ox_filter_render(&v->flt, &f, buf);

        for (i = 0; i < OX_CTL; i++) {
            const float y = buf[i] * (level += da);
            lr[2 * i] += y * pl;
            lr[2 * i + 1] += y * pr;
        }
        level = a;
        if (v->amp.stage == OX_ENV_SILENT) {
            v->sounding = 0;
            break;
        }
    }
    v->level = level;
}
