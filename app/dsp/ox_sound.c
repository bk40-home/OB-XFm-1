/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Kris Bishop (bk40-home). From OB-Xf: see ox_sound.h */
#include "ox_sound.h"
#include "ox_filter.h"
#include "ox_osc.h"

#define V(id) ox_patch_value(p, OX_P_##id)
#define Q(id) ((uint8_t)p->q[OX_P_##id])

OX_INLINE float ms(float v, float least) { return ox_curve(v, least, 60000.0f, 900.0f, 9.81538349f); }

float ox_sound_reso(float v) { return 0.991f - ox_curve(1.0f - v, 0.0f, 0.991f, 40.0f, 5.35755200f); }

/* an LFO's parameters follow each other in the same order for both; id: the first, .._TEMPO_SYNC */
#define L(id) (id - OX_P_LFO1_TEMPO_SYNC + first)
OX_INLINE float way(uint32_t q, float amount) { return q == 1u ? amount : q == 2u ? -amount : 0.0f; }

static void lfo(ox_lfo_par_t *l, ox_lfo_to_t *t, const ox_patch_t *p, int first, float bpm)
{
    const float rate = ox_patch_value(p, L(OX_P_LFO1_RATE));
    const float a1 = ox_curve(ox_curve(ox_patch_value(p, L(OX_P_LFO1_MOD_AMOUNT1)), 0.0f, 1.0f, 60.0f, 5.93073734f), 0.0f, 60.0f,
                              10.0f, 3.45943162f);
    const float a2 = ox_patch_value(p, L(OX_P_LFO1_MOD_AMOUNT2));
    float hz = p->q[L(OX_P_LFO1_TEMPO_SYNC)] ? bpm * (1.0f / 60.0f) * ox_lfo_beat(rate)
                                             : ox_curve(rate, 0.0f, 250.0f, 3775.0f, 11.8826430f);
    if (hz > 250.0f) hz = 250.0f;
    ox_lfo_set(l, hz, ox_patch_value(p, L(OX_P_LFO1_WAVE1)) * 2.0f - 1.0f, ox_patch_value(p, L(OX_P_LFO1_WAVE2)) * 2.0f - 1.0f,
               ox_patch_value(p, L(OX_P_LFO1_WAVE3)) * 2.0f - 1.0f, ox_patch_value(p, L(OX_P_LFO1_PW)));
    t->pitch1 = way(p->q[L(OX_P_LFO1_TO_OSC1_PITCH)], a1);
    t->pitch2 = way(p->q[L(OX_P_LFO1_TO_OSC2_PITCH)], a1);
    t->cutoff = way(p->q[L(OX_P_LFO1_TO_FILTER_CUTOFF)], a1);
    t->pw1 = way(p->q[L(OX_P_LFO1_TO_OSC1_PW)], a2 * 0.7f);
    t->pw2 = way(p->q[L(OX_P_LFO1_TO_OSC2_PW)], a2 * 0.7f);
    t->vol = way(p->q[L(OX_P_LFO1_TO_VOLUME)], a2 * 0.5f);
    t->dip = ox_absf(t->vol);
    t->on = t->pitch1 != 0.0f || t->pitch2 != 0.0f || t->cutoff != 0.0f || t->pw1 != 0.0f || t->pw2 != 0.0f || t->vol != 0.0f;
}
_Static_assert(OX_P_LFO2_TO_VOLUME - OX_P_LFO2_TEMPO_SYNC == OX_P_LFO1_TO_VOLUME - OX_P_LFO1_TEMPO_SYNC, "the LFOs' order");

void ox_sound_set(ox_sound_t *s, const ox_patch_t *p, float bpm)
{
    const float all = V(TUNE) * 2.0f - 1.0f + (float)Q(TRANSPOSE) - 24.0f;
    float x;
    uint32_t i;
    s->osc1 = all + V(OSC1_PITCH) * 48.0f;
    s->osc2 = all + V(OSC2_PITCH) * 48.0f + ox_curve(V(OSC2_DETUNE), 0.001f, 0.6f, 19.0f, 4.32192809f);
    s->detune = ox_curve(V(UNISON_DETUNE), 0.001f, 1.0f, 19.0f, 4.32192809f);
    x = V(ENV_TO_PITCH_AMOUNT) * (Q(ENV_TO_PITCH_INVERT) ? -40.0f : 40.0f);
    s->env_pitch2 = x;
    s->env_pitch1 = Q(ENV_TO_PITCH_BOTH_OSCS) ? x : 0.0f;
    s->bend_up = V(PITCH_BEND_UP) * 48.0f;
    s->bend_down = V(PITCH_BEND_DOWN) * 48.0f;
    s->bend1 = !Q(BEND_OSC2_ONLY);
    s->pw = V(OSC_PW) * 0.95f;
    s->pw2 = V(OSC2_PW_OFFSET) * 0.95f;
    x = V(ENV_TO_PW_AMOUNT) * (Q(ENV_TO_PW_INVERT) ? -1.05555556f : 1.05555556f);
    s->env_pw2 = x;
    s->env_pw1 = Q(ENV_TO_PW_BOTH_OSCS) ? x : 0.0f;
    s->xmod = V(OSC_CROSSMOD) * 4.0f;
    s->mix1 = V(OSC1_MIX);
    s->mix2 = V(OSC2_MIX);
    s->ring = V(RING_MOD_MIX);
    s->noise = V(NOISE_MIX);
    s->color = Q(NOISE_COLOR);
    s->bright = ox_bright(7000.0f + V(OSC_BRIGHTNESS) * 19000.0f);
    s->wave1 = (uint8_t)((Q(OSC1_SAW_WAVE) ? OX_SAW : 0u) | (Q(OSC1_PULSE_WAVE) ? OX_PULSE : 0u));
    s->wave2 = (uint8_t)((Q(OSC2_SAW_WAVE) ? OX_SAW : 0u) | (Q(OSC2_PULSE_WAVE) ? OX_PULSE : 0u));
    s->sync = Q(OSC_SYNC);
    s->key2 = Q(OSC2_KEYTRACK);
    s->porta = ox_curve(1.0f - V(PORTAMENTO), 0.14f, 250.0f, 150.0f, 7.23840474f);

    s->cutoff = V(FILTER_CUTOFF) * 120.0f;
    s->reso = V(FILTER_RESONANCE);
    s->mode = V(FILTER_MODE);
    s->env_cut = V(FILTER_ENV_AMOUNT) * 140.0f;
    s->key = V(FILTER_KEY_FOLLOW);
    s->env_sign = Q(FILTER_ENV_INVERT) ? -1.0f : 1.0f;
    s->four = Q(FILTER4_POLE_MODE);
    s->bp = Q(FILTER2_POLE_BP_BLEND);
    s->push = Q(FILTER2_POLE_PUSH);
    s->xpander = Q(FILTER4_POLE_XPANDER);
    s->xmode = Q(FILTER_XPANDER_MODE);

    s->amp.a = ms(V(AMP_ENV_ATTACK), 4.0f);
    s->amp.d = ms(V(AMP_ENV_DECAY), 4.0f);
    s->amp.s = V(AMP_ENV_SUSTAIN);
    s->amp.r = ms(V(AMP_ENV_RELEASE), 8.0f);
    s->amp.curve = V(AMP_ENV_ATTACK_CURVE);
    s->filter.a = ms(V(FILTER_ENV_ATTACK), 1.0f);
    s->filter.d = ms(V(FILTER_ENV_DECAY), 1.0f);
    s->filter.s = V(FILTER_ENV_SUSTAIN);
    s->filter.r = ms(V(FILTER_ENV_RELEASE), 1.0f);
    s->filter.curve = V(FILTER_ENV_ATTACK_CURVE);
    s->vel_amp = V(VEL_TO_AMP_ENV);
    s->vel_filter = V(VEL_TO_FILTER_ENV);

    s->slop_porta = V(PORTAMENTO_SLOP) * 0.75f;
    s->slop_cut = V(FILTER_SLOP) * 18.0f;
    s->slop_env = V(ENVELOPE_SLOP);
    s->slop_level = V(LEVEL_SLOP) * 0.67f;
    for (i = 0; i < 8u; i++)
        s->pan[i] = ox_patch_value(p, OX_P_PAN_VOICE1 + (int)i);
    s->volume = V(VOLUME) * 0.30f;
    s->voices = (uint8_t)(Q(POLYPHONY) + 1u);
    s->legato = Q(ENV_LEGATO_MODE);
    s->unison = (uint8_t)(Q(UNISON) ? Q(UNISON_VOICES) + 1u : 1u);
    s->priority = Q(NOTE_PRIORITY);
    s->reassign = Q(VOICE_REASSIGN);

    lfo(&s->lfo1, &s->to1, p, OX_P_LFO1_TEMPO_SYNC, bpm);
    lfo(&s->lfo2, &s->to2, p, OX_P_LFO2_TEMPO_SYNC, bpm);
    ox_lfo_set(&s->vibrato, 2.0f + V(VIBRATO_RATE) * 10.0f, Q(VIBRATO_WAVE) ? 0.0f : -1.0f, Q(VIBRATO_WAVE) ? -1.0f : 0.0f,
               0.0f, 0.0f);
    s->vibrato.low = 0.0f;
}
