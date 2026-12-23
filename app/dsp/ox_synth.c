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
    y->cutoff = y->reso = y->mode = y->bend = y->bend_to = y->wheel = y->wheel_to = 0.0f;
    y->lfo1_1 = y->lfo1_2 = y->vib = 0.0f;
    y->bpm = 120.0f;
    y->uni_max = 0;
    y->frames = y->nplay = 0;
    y->left_out[0] = y->left_out[1] = 0;
    ox_lfo_reset(&y->lfo1, seed + 1u);
    ox_lfo_reset(&y->vibrato, seed + 2u);
    ox_alloc_init(&y->alloc);
    for (i = 0; i < OX_VOICES; i++)
        ox_voice_init(&y->voice[i], i, seed);
    ox_patch_init(&p);
    ox_synth_patch(y, &p);
    y->cutoff = y->sound.cutoff;
    y->reso = y->sound.reso;
    y->mode = y->sound.mode;
}

static void sound(ox_synth_t *y)
{
    const ox_sound_t *s = &y->sound;
    uint32_t i, n;
    ox_sound_set(&y->sound, &y->patch, y->bpm);
    n = s->unison;
    if (y->uni_max && n > y->uni_max) n = y->uni_max;
    ox_alloc_set(&y->alloc, y->voice, s->voices < OX_VOICES ? s->voices : OX_VOICES, n, s->priority, s->reassign);
    for (i = 0; i < OX_VOICES; i++)
        ox_voice_sound(&y->voice[i], s);
}

void ox_synth_patch(ox_synth_t *y, const ox_patch_t *p)
{
    y->patch = *p;
    sound(y);
}
void ox_synth_uni_max(ox_synth_t *y, uint32_t n)
{
    y->uni_max = n;
    sound(y);
}
void ox_synth_tempo(ox_synth_t *y, float bpm)
{
    y->bpm = bpm;
    sound(y);
}

void ox_synth_on(ox_synth_t *y, uint32_t note, float vel) { ox_alloc_on(&y->alloc, y->voice, &y->sound, note & 127u, vel); }
void ox_synth_off(ox_synth_t *y, uint32_t note) { ox_alloc_off(&y->alloc, y->voice, &y->sound, note & 127u); }
void ox_synth_pedal(ox_synth_t *y, int down) { ox_alloc_pedal(&y->alloc, y->voice, OX_VOICES, down); }
void ox_synth_bend(ox_synth_t *y, float wheel) { y->bend_to = wheel; }
void ox_synth_wheel(ox_synth_t *y, float wheel) { y->wheel_to = wheel; }

void ox_synth_release(ox_synth_t *y)
{
    uint32_t i;
    ox_synth_pedal(y, 0);
    ox_alloc_clear(&y->alloc);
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
    uint32_t i, n;
    y->frames = frames;
    for (i = 0, n = 0; i < OX_VOICES; i++)
        if (y->voice[i].sounding)
            y->play[n++] = (uint8_t)i;
    y->nplay = n;
    n = frames / OX_CTL;
    for (i = 0; i < n; i++) {
        ox_ctl_t *c = &y->ctl[i];
        float amount;
        c->lfo1_was = y->lfo1_1;
        c->lfo1_late = y->lfo1_2 + (y->lfo1_1 - y->lfo1_2) * (1.0f / 16.0f);
        c->vib_was = y->vib;
        if (y->nplay) {
            ox_lfo_step(&y->lfo1, &s->lfo1);
            ox_lfo_step(&y->vibrato, &s->vibrato);
        } else {
            ox_lfo_idle(&y->lfo1, &s->lfo1);
            ox_lfo_idle(&y->vibrato, &s->vibrato);
        }
        c->lfo1_mid = y->lfo1.mid;
        c->lfo1 = y->lfo1.end;
        y->lfo1_2 = y->lfo1_1;
        y->lfo1_1 = c->lfo1;
        y->wheel = y->wheel_to + (y->wheel - y->wheel_to) * SMOOTH16;
        amount = 4.0f * y->wheel * y->wheel;
        c->vib_mid = y->vibrato.mid * amount;
        c->vib = y->vib = y->vibrato.end * amount;
        y->cutoff = s->cutoff + (y->cutoff - s->cutoff) * SMOOTH16;
        y->reso = s->reso + (y->reso - s->reso) * SMOOTH16;
        y->mode = s->mode + (y->mode - s->mode) * SMOOTH16;
        y->bend = y->bend_to + (y->bend - y->bend_to) * SMOOTH16;
        c->cutoff = y->cutoff;
        c->reso = ox_sound_reso(y->reso);
        c->mode = y->mode;
        c->bend = y->bend;
    }
    return y->nplay;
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
