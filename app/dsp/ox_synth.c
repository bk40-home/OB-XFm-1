/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Kris Bishop (bk40-home). From OB-Xf: see ox_synth.h */
#include "ox_synth.h"

#ifndef OX_HOT
#define OX_HOT
#endif
/* OB-Xf's Smoother: 0.003 x 48000 / 44000 x 48000 / 44100 of the way a frame; what is left after 16 */
#define SMOOTH16 0.944503f

void ox_synth_init(ox_synth_t *y, uint32_t seed)
{
    ox_patch_t p;
    uint32_t i;
    ox_osc_init();
    y->cutoff = y->reso = y->mode = y->bend = y->bend_to = 0.0f;
    y->clock = 0;
    y->total = OX_VOICES;
    y->last = OX_VOICES - 1u;
    y->frames = y->nplay = 0;
    y->pedal = 0;
    y->left_out[0] = y->left_out[1] = 0;
    for (i = 0; i < OX_VOICES; i++) {
        ox_voice_init(&y->voice[i], i, seed);
        y->age[i] = 0;
    }
    ox_patch_init(&p);
    ox_synth_patch(y, &p);
    y->cutoff = y->sound.cutoff;
    y->reso = y->sound.reso;
    y->mode = y->sound.mode;
}

void ox_synth_patch(ox_synth_t *y, const ox_patch_t *p)
{
    uint32_t i, n;
    ox_sound_set(&y->sound, p);
    n = y->sound.voices < OX_VOICES ? y->sound.voices : OX_VOICES;
    if (n != y->total) {
        for (i = n; i < y->total; i++)  /* the voices past the new count end their note */
            ox_voice_off(&y->voice[i]);
        y->total = n;
        y->last = n - 1u;
    }
    for (i = 0; i < OX_VOICES; i++)
        ox_voice_sound(&y->voice[i], &y->sound);
}

void ox_synth_on(ox_synth_t *y, uint32_t note, float vel)
{
    uint32_t i, k, best = OX_VOICES;
    note &= 127u;
    for (i = 0; i < y->total && best == OX_VOICES; i++)         /* the key's own voice, still held */
        if (y->voice[i].gated && y->voice[i].note == note)
            best = i;
    for (i = 1; i <= y->total && best == OX_VOICES; i++) {      /* the next one with no key */
        k = (y->last + i) % y->total;
        if (!y->voice[k].gated)
            best = y->last = k;
    }
    if (best == OX_VOICES)                                      /* the oldest note's */
        for (i = 0, best = 0; i < y->total; i++)
            if (y->clock - y->age[i] > y->clock - y->age[best])
                best = i;
    y->age[best] = ++y->clock;
    ox_voice_on(&y->voice[best], &y->sound, note, vel);
}

void ox_synth_off(ox_synth_t *y, uint32_t note)
{
    uint32_t i;
    for (i = 0; i < OX_VOICES; i++)
        if (y->voice[i].gated && y->voice[i].note == note)
            ox_voice_off(&y->voice[i]);
}

void ox_synth_pedal(ox_synth_t *y, int down)
{
    uint32_t i;
    y->pedal = down != 0;
    for (i = 0; i < OX_VOICES; i++)
        ox_voice_pedal(&y->voice[i], down);
}

void ox_synth_bend(ox_synth_t *y, float wheel) { y->bend_to = wheel; }

void ox_synth_release(ox_synth_t *y)
{
    uint32_t i;
    ox_synth_pedal(y, 0);
    for (i = 0; i < OX_VOICES; i++)
        if (y->voice[i].gated)
            ox_voice_off(&y->voice[i]);
}

void ox_synth_panic(ox_synth_t *y)
{
    uint32_t i;
    ox_synth_release(y);
    for (i = 0; i < OX_VOICES; i++) {
        ox_voice_t *v = &y->voice[i];
        ox_env_reset(&v->amp);
        ox_env_reset(&v->fil);
        ox_filter_reset(&v->flt);
        v->sounding = 0;
    }
}

uint32_t ox_synth_begin(ox_synth_t *y, uint32_t frames)
{
    const ox_sound_t *s = &y->sound;
    uint32_t i, n = frames / OX_CTL;
    y->frames = frames;
    for (i = 0; i < n; i++) {
        y->cutoff = s->cutoff + (y->cutoff - s->cutoff) * SMOOTH16;
        y->reso = s->reso + (y->reso - s->reso) * SMOOTH16;
        y->mode = s->mode + (y->mode - s->mode) * SMOOTH16;
        y->bend = y->bend_to + (y->bend - y->bend_to) * SMOOTH16;
        y->ctl[i].cutoff = y->cutoff;
        y->ctl[i].reso = ox_sound_reso(y->reso);
        y->ctl[i].mode = y->mode;
        y->ctl[i].bend = y->bend;
    }
    for (i = 0, n = 0; i < OX_VOICES; i++)
        if (y->voice[i].sounding)
            y->play[n++] = (uint8_t)i;
    return y->nplay = n;
}

OX_HOT void ox_synth_share(ox_synth_t *y, uint32_t k, uint32_t of, float *buf, int (*late)(void))
{
    uint32_t i;
    for (i = 0; i < 2u * y->frames; i++)
        buf[i] = 0.0f;
    for (i = k; i < y->nplay; i += of) {
        if (late && late()) {
            y->left_out[k & 1u] += (y->nplay - i + of - 1u) / of;
            return;
        }
        ox_voice_render(&y->voice[y->play[i]], &y->sound, y->ctl, y->frames / OX_CTL, buf);
    }
}
