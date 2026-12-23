/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Kris Bishop (bk40-home). From OB-Xf: see ox_pages.h */
#include "ox_pages.h"
#include "ox_math.h"

#define P(x) OX_P_##x
#define NO OX_NONE
#define LFO_PAGES(n) \
    {OX_S_LFO, OX_G_LFO##n, "LFO " #n, {P(LFO##n##_RATE), P(LFO##n##_TEMPO_SYNC), P(LFO##n##_MOD_AMOUNT1), P(LFO##n##_MOD_AMOUNT2)}}, \
    {OX_S_LFO, OX_G_LFO##n, "LFO " #n " WAVE", {P(LFO##n##_WAVE1), P(LFO##n##_WAVE2), P(LFO##n##_WAVE3), P(LFO##n##_PW)}}, \
    {OX_S_LFO, OX_G_LFO##n, "LFO " #n " AMT 1 TO", {P(LFO##n##_TO_OSC1_PITCH), P(LFO##n##_TO_OSC2_PITCH), P(LFO##n##_TO_FILTER_CUTOFF), NO}}, \
    {OX_S_LFO, OX_G_LFO##n, "LFO " #n " AMT 2 TO", {P(LFO##n##_TO_OSC1_PW), P(LFO##n##_TO_OSC2_PW), P(LFO##n##_TO_VOLUME), NO}}

/* every parameter but HQ MODE, which is not ported */
const ox_page_t ox_page[OX_NPAGES] = {
    LFO_PAGES(1),
    LFO_PAGES(2),
    {OX_S_LFO, OX_G_VIB, "VIBRATO", {P(VIBRATO_WAVE), P(VIBRATO_RATE), NO, NO}},
    {OX_S_EDIT, OX_G_OSC1, "OSC 1", {P(OSC1_PITCH), P(OSC1_SAW_WAVE), P(OSC1_PULSE_WAVE), P(OSC_PW)}},
    {OX_S_EDIT, OX_G_OSC2, "OSC 2", {P(OSC2_PITCH), P(OSC2_SAW_WAVE), P(OSC2_PULSE_WAVE), P(OSC2_PW_OFFSET)}},
    {OX_S_EDIT, OX_G_OSC2, "OSC 2 TO 1", {P(OSC2_DETUNE), P(OSC_SYNC), P(OSC_CROSSMOD), P(OSC2_KEYTRACK)}},
    {OX_S_EDIT, OX_G_MOD, "ENV TO PITCH", {P(ENV_TO_PITCH_AMOUNT), P(ENV_TO_PITCH_BOTH_OSCS), P(ENV_TO_PITCH_INVERT), NO}},
    {OX_S_EDIT, OX_G_MOD, "ENV TO PW", {P(ENV_TO_PW_AMOUNT), P(ENV_TO_PW_BOTH_OSCS), P(ENV_TO_PW_INVERT), NO}},
    {OX_S_EDIT, OX_G_MIX, "MIXER", {P(OSC1_MIX), P(OSC2_MIX), P(RING_MOD_MIX), P(NOISE_MIX)}},
    {OX_S_EDIT, OX_G_MIX, "TONE", {P(NOISE_COLOR), P(OSC_BRIGHTNESS), NO, NO}},
    {OX_S_ENV, OX_G_FENV, "FILTER ENV", {P(FILTER_ENV_ATTACK), P(FILTER_ENV_DECAY), P(FILTER_ENV_SUSTAIN), P(FILTER_ENV_RELEASE)}},
    {OX_S_ENV, OX_G_FENV, "FILTER ENV +", {P(FILTER_ENV_ATTACK_CURVE), P(VEL_TO_FILTER_ENV), P(FILTER_ENV_INVERT), NO}},
    {OX_S_ENV, OX_G_AENV, "AMP ENV", {P(AMP_ENV_ATTACK), P(AMP_ENV_DECAY), P(AMP_ENV_SUSTAIN), P(AMP_ENV_RELEASE)}},
    {OX_S_ENV, OX_G_AENV, "AMP ENV +", {P(AMP_ENV_ATTACK_CURVE), P(VEL_TO_AMP_ENV), NO, NO}},
    {OX_S_SEL, OX_G_FILTER, "FILTER", {P(FILTER_CUTOFF), P(FILTER_RESONANCE), P(FILTER_ENV_AMOUNT), P(FILTER_KEY_FOLLOW)}},
    {OX_S_SEL, OX_G_FILTER, "FILTER TYPE", {P(FILTER4_POLE_MODE), P(FILTER_MODE), P(FILTER2_POLE_BP_BLEND), P(FILTER2_POLE_PUSH)}},
    {OX_S_SEL, OX_G_FILTER, "XPANDER", {P(FILTER4_POLE_XPANDER), P(FILTER_XPANDER_MODE), NO, NO}},
    {OX_S_GLO, OX_G_VOICE, "VOICE", {P(POLYPHONY), P(NOTE_PRIORITY), P(ENV_LEGATO_MODE), P(VOICE_REASSIGN)}},
    {OX_S_GLO, OX_G_VOICE, "UNISON", {P(UNISON), P(UNISON_VOICES), P(UNISON_DETUNE), P(PORTAMENTO)}},
    {OX_S_GLO, OX_G_BEND, "PITCH BEND", {P(PITCH_BEND_UP), P(PITCH_BEND_DOWN), P(BEND_OSC2_ONLY), NO}},
    {OX_S_GLO, OX_G_BEND, "MASTER", {P(VOLUME), P(TRANSPOSE), P(TUNE), NO}},
    {OX_S_GLO, OX_G_SLOP, "VARIATION", {P(FILTER_SLOP), P(ENVELOPE_SLOP), P(PORTAMENTO_SLOP), P(LEVEL_SLOP)}},
    {OX_S_GLO, OX_G_PAN, "PAN 1-4", {P(PAN_VOICE1), P(PAN_VOICE2), P(PAN_VOICE3), P(PAN_VOICE4)}},
    {OX_S_GLO, OX_G_PAN, "PAN 5-8", {P(PAN_VOICE5), P(PAN_VOICE6), P(PAN_VOICE7), P(PAN_VOICE8)}},
};

#define L(n, a) [P(LFO##n##_TEMPO_SYNC)] = a "SYNC", [P(LFO##n##_RATE)] = a "RATE", [P(LFO##n##_MOD_AMOUNT1)] = a "AMOUNT 1", \
    [P(LFO##n##_MOD_AMOUNT2)] = a "AMOUNT 2", [P(LFO##n##_WAVE1)] = a "SINE-TRI", [P(LFO##n##_WAVE2)] = a "PULSE-SAW", \
    [P(LFO##n##_WAVE3)] = a "S&H-S&G", [P(LFO##n##_TO_OSC1_PITCH)] = a "OSC1 PIT", [P(LFO##n##_TO_OSC2_PITCH)] = a "OSC2 PIT", \
    [P(LFO##n##_TO_FILTER_CUTOFF)] = a "CUTOFF", [P(LFO##n##_TO_OSC1_PW)] = a "OSC1 PW", [P(LFO##n##_TO_OSC2_PW)] = a "OSC2 PW", \
    [P(LFO##n##_TO_VOLUME)] = a "VOLUME", [P(LFO##n##_PW)] = a "PULSE W"
#define N(n, a) [P(LFO##n##_TEMPO_SYNC)] = a "SYNC", [P(LFO##n##_RATE)] = a "RATE", [P(LFO##n##_MOD_AMOUNT1)] = a "AMOUNT 1", \
    [P(LFO##n##_MOD_AMOUNT2)] = a "AMOUNT 2", [P(LFO##n##_WAVE1)] = a "SINE-TRIANGLE", [P(LFO##n##_WAVE2)] = a "PULSE-SAW", \
    [P(LFO##n##_WAVE3)] = a "S&H-S&G", [P(LFO##n##_TO_OSC1_PITCH)] = a "TO OSC 1 PITCH", [P(LFO##n##_TO_OSC2_PITCH)] = a "TO OSC 2 PITCH", \
    [P(LFO##n##_TO_FILTER_CUTOFF)] = a "TO CUTOFF", [P(LFO##n##_TO_OSC1_PW)] = a "TO OSC 1 PW", \
    [P(LFO##n##_TO_OSC2_PW)] = a "TO OSC 2 PW", [P(LFO##n##_TO_VOLUME)] = a "TO VOLUME", [P(LFO##n##_PW)] = a "PULSE WIDTH"

const char *const ox_label[OX_NPARAM] = {
    [P(VOLUME)] = "VOLUME", [P(TRANSPOSE)] = "TRANSPOSE", [P(TUNE)] = "TUNE", [P(POLYPHONY)] = "VOICES", [P(HQ_MODE)] = "HQ",
    [P(UNISON_VOICES)] = "PER KEY", [P(PORTAMENTO)] = "PORTA", [P(UNISON)] = "UNISON", [P(UNISON_DETUNE)] = "DETUNE",
    [P(ENV_LEGATO_MODE)] = "RETRIG", [P(NOTE_PRIORITY)] = "PRIORITY", [P(VOICE_REASSIGN)] = "REASSIGN",
    [P(OSC1_PITCH)] = "PITCH", [P(OSC2_DETUNE)] = "DETUNE", [P(OSC2_PITCH)] = "PITCH", [P(OSC2_KEYTRACK)] = "KEYTRACK",
    [P(OSC1_SAW_WAVE)] = "SAW", [P(OSC1_PULSE_WAVE)] = "PULSE", [P(OSC2_SAW_WAVE)] = "SAW", [P(OSC2_PULSE_WAVE)] = "PULSE",
    [P(OSC_PW)] = "WIDTH", [P(OSC2_PW_OFFSET)] = "WIDTH +", [P(ENV_TO_PITCH_AMOUNT)] = "AMOUNT", [P(ENV_TO_PITCH_BOTH_OSCS)] = "BOTH OSC",
    [P(ENV_TO_PITCH_INVERT)] = "INVERT", [P(ENV_TO_PW_AMOUNT)] = "AMOUNT", [P(ENV_TO_PW_BOTH_OSCS)] = "BOTH OSC",
    [P(ENV_TO_PW_INVERT)] = "INVERT", [P(OSC_CROSSMOD)] = "X-MOD", [P(OSC_SYNC)] = "SYNC", [P(OSC_BRIGHTNESS)] = "BRIGHT",
    [P(OSC1_MIX)] = "OSC 1", [P(OSC2_MIX)] = "OSC 2", [P(RING_MOD_MIX)] = "RING MOD", [P(NOISE_MIX)] = "NOISE",
    [P(NOISE_COLOR)] = "NOISE", [P(PITCH_BEND_UP)] = "UP", [P(PITCH_BEND_DOWN)] = "DOWN", [P(BEND_OSC2_ONLY)] = "OSC2 ONLY",
    [P(VIBRATO_WAVE)] = "WAVE", [P(VIBRATO_RATE)] = "RATE", [P(FILTER_CUTOFF)] = "CUTOFF", [P(FILTER_RESONANCE)] = "RESO",
    [P(FILTER_ENV_AMOUNT)] = "ENV AMT", [P(FILTER_KEY_FOLLOW)] = "KEYTRACK", [P(FILTER_MODE)] = "MODE",
    [P(FILTER2_POLE_BP_BLEND)] = "BP BLEND", [P(FILTER2_POLE_PUSH)] = "PUSH", [P(FILTER4_POLE_MODE)] = "4-POLE",
    [P(FILTER4_POLE_XPANDER)] = "XPANDER", [P(FILTER_XPANDER_MODE)] = "TYPE", L(1, ""), L(2, ""),
    [P(FILTER_ENV_ATTACK)] = "ATTACK", [P(FILTER_ENV_DECAY)] = "DECAY", [P(FILTER_ENV_SUSTAIN)] = "SUSTAIN",
    [P(FILTER_ENV_RELEASE)] = "RELEASE", [P(FILTER_ENV_ATTACK_CURVE)] = "CURVE", [P(VEL_TO_FILTER_ENV)] = "VELOCITY",
    [P(FILTER_ENV_INVERT)] = "INVERT", [P(AMP_ENV_ATTACK)] = "ATTACK", [P(AMP_ENV_DECAY)] = "DECAY", [P(AMP_ENV_SUSTAIN)] = "SUSTAIN",
    [P(AMP_ENV_RELEASE)] = "RELEASE", [P(AMP_ENV_ATTACK_CURVE)] = "CURVE", [P(VEL_TO_AMP_ENV)] = "VELOCITY",
    [P(PORTAMENTO_SLOP)] = "PORTA", [P(FILTER_SLOP)] = "FILTER", [P(ENVELOPE_SLOP)] = "ENVELOPE", [P(LEVEL_SLOP)] = "LEVEL",
    [P(PAN_VOICE1)] = "VOICE 1", [P(PAN_VOICE2)] = "VOICE 2", [P(PAN_VOICE3)] = "VOICE 3", [P(PAN_VOICE4)] = "VOICE 4",
    [P(PAN_VOICE5)] = "VOICE 5", [P(PAN_VOICE6)] = "VOICE 6", [P(PAN_VOICE7)] = "VOICE 7", [P(PAN_VOICE8)] = "VOICE 8",
};
const char *const ox_name[OX_NPARAM] = {
    [P(VOLUME)] = "VOLUME", [P(TRANSPOSE)] = "TRANSPOSE", [P(TUNE)] = "TUNE", [P(POLYPHONY)] = "VOICES", [P(HQ_MODE)] = "HQ MODE",
    [P(UNISON_VOICES)] = "UNISON VOICES", [P(PORTAMENTO)] = "PORTAMENTO", [P(UNISON)] = "UNISON", [P(UNISON_DETUNE)] = "UNISON DETUNE",
    [P(ENV_LEGATO_MODE)] = "ENVELOPE RETRIGGER", [P(NOTE_PRIORITY)] = "NOTE PRIORITY", [P(VOICE_REASSIGN)] = "VOICE REASSIGN",
    [P(OSC1_PITCH)] = "OSC 1 PITCH", [P(OSC2_DETUNE)] = "OSC 2 DETUNE", [P(OSC2_PITCH)] = "OSC 2 PITCH", [P(OSC2_KEYTRACK)] = "OSC 2 KEYTRACK",
    [P(OSC1_SAW_WAVE)] = "OSC 1 SAW", [P(OSC1_PULSE_WAVE)] = "OSC 1 PULSE", [P(OSC2_SAW_WAVE)] = "OSC 2 SAW", [P(OSC2_PULSE_WAVE)] = "OSC 2 PULSE",
    [P(OSC_PW)] = "PULSE WIDTH", [P(OSC2_PW_OFFSET)] = "OSC 2 WIDTH OFFSET", [P(ENV_TO_PITCH_AMOUNT)] = "ENV TO PITCH",
    [P(ENV_TO_PITCH_BOTH_OSCS)] = "ENV TO PITCH BOTH OSCS", [P(ENV_TO_PITCH_INVERT)] = "ENV TO PITCH INVERT", [P(ENV_TO_PW_AMOUNT)] = "ENV TO PW",
    [P(ENV_TO_PW_BOTH_OSCS)] = "ENV TO PW BOTH OSCS", [P(ENV_TO_PW_INVERT)] = "ENV TO PW INVERT", [P(OSC_CROSSMOD)] = "CROSSMOD",
    [P(OSC_SYNC)] = "OSC SYNC", [P(OSC_BRIGHTNESS)] = "BRIGHTNESS", [P(OSC1_MIX)] = "OSC 1 LEVEL", [P(OSC2_MIX)] = "OSC 2 LEVEL",
    [P(RING_MOD_MIX)] = "RING MOD LEVEL", [P(NOISE_MIX)] = "NOISE LEVEL", [P(NOISE_COLOR)] = "NOISE COLOUR", [P(PITCH_BEND_UP)] = "BEND UP",
    [P(PITCH_BEND_DOWN)] = "BEND DOWN", [P(BEND_OSC2_ONLY)] = "BEND OSC 2 ONLY", [P(VIBRATO_WAVE)] = "VIBRATO WAVE", [P(VIBRATO_RATE)] = "VIBRATO RATE",
    [P(FILTER_CUTOFF)] = "CUTOFF", [P(FILTER_RESONANCE)] = "RESONANCE", [P(FILTER_ENV_AMOUNT)] = "FILTER ENV AMOUNT",
    [P(FILTER_KEY_FOLLOW)] = "FILTER KEYTRACK", [P(FILTER_MODE)] = "FILTER MODE", [P(FILTER2_POLE_BP_BLEND)] = "BAND-PASS BLEND",
    [P(FILTER2_POLE_PUSH)] = "FILTER PUSH", [P(FILTER4_POLE_MODE)] = "4-POLE FILTER", [P(FILTER4_POLE_XPANDER)] = "XPANDER FILTER",
    [P(FILTER_XPANDER_MODE)] = "XPANDER TYPE", N(1, "LFO 1 "), N(2, "LFO 2 "), [P(FILTER_ENV_ATTACK)] = "FILTER ATTACK",
    [P(FILTER_ENV_DECAY)] = "FILTER DECAY", [P(FILTER_ENV_SUSTAIN)] = "FILTER SUSTAIN", [P(FILTER_ENV_RELEASE)] = "FILTER RELEASE",
    [P(FILTER_ENV_ATTACK_CURVE)] = "FILTER ATTACK CURVE", [P(VEL_TO_FILTER_ENV)] = "VELOCITY TO FILTER", [P(FILTER_ENV_INVERT)] = "FILTER ENV INVERT",
    [P(AMP_ENV_ATTACK)] = "AMP ATTACK", [P(AMP_ENV_DECAY)] = "AMP DECAY", [P(AMP_ENV_SUSTAIN)] = "AMP SUSTAIN", [P(AMP_ENV_RELEASE)] = "AMP RELEASE",
    [P(AMP_ENV_ATTACK_CURVE)] = "AMP ATTACK CURVE", [P(VEL_TO_AMP_ENV)] = "VELOCITY TO AMP", [P(PORTAMENTO_SLOP)] = "PORTAMENTO VARIATION",
    [P(FILTER_SLOP)] = "FILTER VARIATION", [P(ENVELOPE_SLOP)] = "ENVELOPE VARIATION", [P(LEVEL_SLOP)] = "LEVEL VARIATION",
    [P(PAN_VOICE1)] = "PAN VOICE 1", [P(PAN_VOICE2)] = "PAN VOICE 2", [P(PAN_VOICE3)] = "PAN VOICE 3", [P(PAN_VOICE4)] = "PAN VOICE 4",
    [P(PAN_VOICE5)] = "PAN VOICE 5", [P(PAN_VOICE6)] = "PAN VOICE 6", [P(PAN_VOICE7)] = "PAN VOICE 7", [P(PAN_VOICE8)] = "PAN VOICE 8",
};

/* ---- values */
static char *put(char *b, const char *s) { while (*s) *b++ = *s++; *b = 0; return b; }
static char *fixed(char *b, float x, uint32_t places)           /* x rounded to so many decimals */
{
    char t[12];
    uint32_t n = 0, v, k, scale = 1;
    for (k = 0; k < places; k++) scale *= 10u;
    v = (uint32_t)(int32_t)(ox_absf(x) * (float)scale + 0.5f);
    if (x < 0.0f && v) *b++ = '-';
    do { t[n++] = (char)('0' + v % 10u); v /= 10u; if (n == places) t[n++] = '.'; } while (v || n <= places + (places ? 1u : 0u));
    while (n) *b++ = t[--n];
    *b = 0;
    return b;
}
static char *percent(char *b, float x) { return put(fixed(b, x, 1), "%"); }
static char *signed2(char *b, float x) { if (x > 0.004f) *b++ = '+'; return fixed(b, x, 2); }
static char *blend(char *b, float v, const char *left, const char *right)     /* a knob between two waves */
{
    const float x = v * 200.0f - 100.0f;
    if (ox_absf(x) < 0.5f) return put(b, "OFF");
    return put(fixed(put(b, x < 0.0f ? left : right), ox_absf(x), 0), "%");
}
static char *time_of(char *b, float v, float least)
{
    const float ms = ox_curve(v, least, 60000.0f, 900.0f, 9.81538349f);
    if (ms >= 1000.0f) return put(fixed(b, ms * 0.001f, 2), " S");
    return put(fixed(b, ms, ms < 100.0f ? 1u : 0u), " MS");
}

void ox_text(char b[OX_TEXT], const ox_patch_t *p, uint32_t id)
{
    static const char *const LEGATO[] = {"BOTH", "FILTER", "AMP", "ALWAYS"}, *const PRIO[] = {"LAST", "LOW", "HIGH"};
    static const char *const COLOR[] = {"WHITE", "PINK", "RED"}, *const TO[] = {"OFF", "ON", "INV"};
    static const char *const XP[] = {"LP4", "LP3", "LP2", "LP1", "HP3", "HP2", "HP1", "BP4", "BP2", "N2", "PH3", "HP2+LP1",
                                     "HP3+LP1", "N2+LP1", "PH3+LP1"};
    static const char *const BEAT[] = {"4/1", "3/1", "2/1", "1/1 D", "1/1", "1/2 D", "1/1 T", "1/2", "1/4 D", "1/2 T", "1/4",
                                       "1/8 D", "1/4 T", "1/8", "1/16 D", "1/8 T", "1/16", "1/32 D", "1/16 T", "1/32", "1/32 T"};
    const uint32_t q = p->q[id];
    const float v = (float)q / (float)ox_param[id].steps;
    float x;
    switch (id) {
    case P(POLYPHONY): case P(UNISON_VOICES): fixed(b, (float)(q + 1u), 0); break;
    case P(ENV_LEGATO_MODE): put(b, LEGATO[q & 3u]); break;
    case P(NOTE_PRIORITY): put(b, PRIO[q % 3u]); break;
    case P(NOISE_COLOR): put(b, COLOR[q % 3u]); break;
    case P(VIBRATO_WAVE): put(b, q ? "SQUARE" : "SINE"); break;
    case P(FILTER_XPANDER_MODE): put(b, XP[q < 15u ? q : 14u]); break;
    case P(TRANSPOSE): if (q > 24u) *b++ = '+'; fixed(b, (float)q - 24.0f, 0); break;
    case P(TUNE): x = v * 200.0f - 100.0f; if (x > 0.04f) *b++ = '+'; put(fixed(b, x, 1), " C"); break;
    case P(OSC1_PITCH): case P(OSC2_PITCH): signed2(b, v * 48.0f - 24.0f); break;
    case P(OSC2_DETUNE): put(fixed(b, 0.1f + 59.9f * v, 1), " C"); break;     /* (the plugin's words: its engine bends the knob) */
    case P(ENV_TO_PITCH_AMOUNT): fixed(b, v * 36.0f, 2); break;
    case P(PITCH_BEND_UP): case P(PITCH_BEND_DOWN): fixed(b, v * 48.0f, q % 100u ? 2u : 0u); break;
    case P(OSC_PW): percent(b, 50.0f + 47.5f * v); break;
    case P(OSC2_PW_OFFSET): percent(b, 47.5f * v); break;
    case P(LFO1_PW): case P(LFO2_PW): percent(b, 50.0f + 45.0f * v); break;
    case P(OSC1_MIX): case P(OSC2_MIX): case P(RING_MOD_MIX): case P(NOISE_MIX):    /* the plugin's scale: a cube */
        if (!q) put(b, "-INF");
        else put(fixed(b, 18.0617997f * ox_log2f(v), 1), " DB");
        break;
    case P(VIBRATO_RATE): put(fixed(b, 2.0f + 10.0f * v, 2), " HZ"); break;
    case P(FILTER_CUTOFF):
        x = 440.0f * ox_exp2f((v * 120.0f - 45.0f) * (1.0f / 12.0f));
        if (x >= 1000.0f) put(fixed(b, x * 0.001f, 2), " KHZ");
        else put(fixed(b, x, x < 100.0f ? 1u : 0u), " HZ");
        break;
    case P(LFO1_RATE): case P(LFO2_RATE):
        if (p->q[id == P(LFO1_RATE) ? P(LFO1_TEMPO_SYNC) : P(LFO2_TEMPO_SYNC)]) { put(b, BEAT[(int32_t)(v * 20.0f)]); break; }
        x = ox_curve(v, 0.0f, 250.0f, 3775.0f, 11.8826430f);
        put(fixed(b, x, x < 10.0f ? 2u : x < 100.0f ? 1u : 0u), " HZ");
        break;
    case P(LFO1_WAVE1): case P(LFO2_WAVE1): blend(b, v, "SIN ", "TRI "); break;
    case P(LFO1_WAVE2): case P(LFO2_WAVE2): blend(b, v, "PUL ", "SAW "); break;
    case P(LFO1_WAVE3): case P(LFO2_WAVE3): blend(b, v, "S&H ", "S&G "); break;
    case P(FILTER_ENV_ATTACK): case P(FILTER_ENV_DECAY): case P(FILTER_ENV_RELEASE): time_of(b, v, 1.0f); break;
    case P(AMP_ENV_ATTACK): case P(AMP_ENV_DECAY): time_of(b, v, 4.0f); break;
    case P(AMP_ENV_RELEASE): time_of(b, v, 8.0f); break;
    case P(PAN_VOICE1): case P(PAN_VOICE2): case P(PAN_VOICE3): case P(PAN_VOICE4):
    case P(PAN_VOICE5): case P(PAN_VOICE6): case P(PAN_VOICE7): case P(PAN_VOICE8):
        x = v * 200.0f - 100.0f;
        if (ox_absf(x) < 0.5f) put(b, "CENTRE");
        else put(fixed(b, ox_absf(x), 0), x < 0.0f ? " L" : " R");
        break;
    default:
        if (!ox_param[id].choice) percent(b, v * 100.0f);
        else if (ox_param[id].steps == 2u) put(b, TO[q % 3u]);
        else put(b, q ? "ON" : "OFF");
    }
}

uint32_t ox_shape(uint32_t id)
{
    if ((id >= P(PAN_VOICE1) && id <= P(PAN_VOICE8)) || id == P(TRANSPOSE) || id == P(TUNE) || id == P(OSC1_PITCH) || id == P(OSC2_PITCH) ||
        (id >= P(LFO1_WAVE1) && id <= P(LFO1_WAVE3)) || (id >= P(LFO2_WAVE1) && id <= P(LFO2_WAVE3)))
        return OX_W_CENTRE;
    if (!ox_param[id].choice || ox_param[id].steps > 14u) return OX_W_VALUE;
    return ox_param[id].steps == 1u && id != P(VIBRATO_WAVE) ? OX_W_SWITCH : OX_W_CHOICE;
}

int ox_used(const ox_patch_t *p, uint32_t id)
{
    const uint16_t *q = p->q;
    uint32_t i;
    switch (id) {
    case P(HQ_MODE): return 0;
    case P(UNISON_VOICES): case P(UNISON_DETUNE): return q[P(UNISON)] != 0;
    case P(OSC_PW): return q[P(OSC1_PULSE_WAVE)] || q[P(OSC2_PULSE_WAVE)];
    case P(OSC2_PW_OFFSET): return q[P(OSC2_PULSE_WAVE)] != 0;
    case P(NOISE_COLOR): return q[P(NOISE_MIX)] != 0;
    case P(ENV_TO_PITCH_BOTH_OSCS): case P(ENV_TO_PITCH_INVERT): return q[P(ENV_TO_PITCH_AMOUNT)] != 0;
    case P(ENV_TO_PW_BOTH_OSCS): case P(ENV_TO_PW_INVERT): return q[P(ENV_TO_PW_AMOUNT)] != 0;
    case P(FILTER2_POLE_BP_BLEND): case P(FILTER2_POLE_PUSH): return !q[P(FILTER4_POLE_MODE)];
    case P(FILTER4_POLE_XPANDER): return q[P(FILTER4_POLE_MODE)] != 0;
    case P(FILTER_XPANDER_MODE): return q[P(FILTER4_POLE_MODE)] && q[P(FILTER4_POLE_XPANDER)];
    case P(FILTER_MODE): return !(q[P(FILTER4_POLE_MODE)] && q[P(FILTER4_POLE_XPANDER)]);
    case P(LFO1_MOD_AMOUNT1): case P(LFO1_MOD_AMOUNT2): case P(LFO2_MOD_AMOUNT1): case P(LFO2_MOD_AMOUNT2):
        i = id == P(LFO1_MOD_AMOUNT1) ? P(LFO1_TO_OSC1_PITCH) : id == P(LFO1_MOD_AMOUNT2) ? P(LFO1_TO_OSC1_PW)
          : id == P(LFO2_MOD_AMOUNT1) ? P(LFO2_TO_OSC1_PITCH) : P(LFO2_TO_OSC1_PW);
        return q[i] || q[i + 1u] || q[i + 2u];
    default: return 1;
    }
}

int ox_turn(ox_patch_t *p, uint32_t id, int32_t by, int fine)
{
    const ox_param_t *d = &ox_param[id];
    const int32_t was = p->q[id], top = d->steps;
    int32_t step = 1, v;
    if (!d->choice && !fine) step = top == 4000 ? 40 : 100;     /* 1 %, or a semitone of the pitch knobs */
    v = was + by * step;
    v = v < 0 ? 0 : v > top ? top : v;
    p->q[id] = (uint16_t)v;
    return v != was;
}

int32_t ox_nth(int32_t n)
{
    uint32_t i, k;
    for (i = 0; n >= 0 && i < OX_NPAGES; i++)
        for (k = 0; k < 4u; k++)
            if (ox_page[i].id[k] != NO && n-- == 0) return ox_page[i].id[k];
    return -1;
}
int32_t ox_place(uint32_t id)
{
    int32_t n = 0;
    uint32_t i, k;
    for (i = 0; i < OX_NPAGES; i++)
        for (k = 0; k < 4u; k++) {
            if (ox_page[i].id[k] == NO) continue;
            if (ox_page[i].id[k] == id) return n;
            n++;
        }
    return -1;
}
