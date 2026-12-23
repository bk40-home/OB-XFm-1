/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
/* The panel's pictures of a patch, one for each OX_G_*. Where there is a formula they use the engine's own (ox_filter_coef, the
 * LFO itself), so a picture is what is heard; they read the synth, and change nothing. Main loop only. */
#include "ox_math.h"

static int16_t yv[PW + 1] PLAT_POOL;        /* a curve's rows, Q4 */
#define VAL(id) ox_patch_value(&patch, OX_P_##id)
#define SET(id) (patch.q[OX_P_##id])
static int16_t row(float y) { return (int16_t)(fm_clampf(y, (float)PY0, (float)PY1) * 16.0f); }     /* a screen row to Q4 */

static void plot(uint16_t c, int filled, int32_t base, int dash)
{
    if (filled) under(yv, PW + 1, PX0, base * 16 + 8, T.fill);
    curve(yv, PW + 1, PX0, 24, c, dash);
}
static void grid(uint32_t cols, uint32_t rows)
{
    uint32_t i;
    for (i = 1; i < cols; i++) fill(PX0 + (int32_t)(PW * i / cols), PY0, 1, PY1 - PY0, T.grid);
    for (i = 0; i <= rows; i++) fill(PX0, PY0 + (int32_t)((PY1 - PY0) * i / rows), PW, 1, T.grid);
}
static int hot_in(uint32_t a, uint32_t b);  /* (ox_state.c: the knob in hand is one of a .. b) */

/* A D S R from q[a0]; amp: the height, signed, from the row `base`; letters: under the segments */
static void env_curve(uint32_t a0, float attack_curve, float amp, int32_t base, int letters)
{
    static const char *const ADSR[] = {"A", "D", "S", "R"};
    const float s = ox_patch_value(&patch, (int)a0 + 2);
    const int32_t at[5] = {0, 2 + (int32_t)(ox_patch_value(&patch, (int)a0) * 56.0f), 0, 0, 0};
    int32_t p[5], x, i;
    p[0] = 0; p[1] = at[1];
    p[2] = p[1] + 4 + (int32_t)(ox_patch_value(&patch, (int)a0 + 1) * 56.0f);
    p[3] = p[2] + 36;
    p[4] = p[3] + 4 + (int32_t)(ox_patch_value(&patch, (int)a0 + 3) * 56.0f);
    for (x = 0; x <= PW; x++) {
        float y = 0.0f;
        if (x <= p[1]) {                    /* OB-Xf's attack: an RC curve towards 1.6, or a line (CURVE) */
            const float t = (float)x / (float)p[1], rc = 1.6f * (1.0f - fm_exp2f(t * -1.41503750f));
            y = rc + (t - rc) * attack_curve;
        } else if (x <= p[2]) y = s + (1.0f - s) * fm_exp2f(-6.6f * (float)(x - p[1]) / (float)(p[2] - p[1]));
        else if (x <= p[3]) y = s;
        else if (x <= p[4]) y = s * fm_exp2f(-6.6f * (float)(x - p[3]) / (float)(p[4] - p[3]));
        yv[x] = row((float)base - amp * y);
    }
    plot(T.theme, 1, base, 0);
    for (i = 0; letters && i < 4; i++) {
        const int hot = hot_in(a0 + (uint32_t)i, a0 + (uint32_t)i);
        if (hot) curve(yv + p[i], (uint32_t)(p[i + 1] - p[i] + 1), PX0 + p[i], 32, T.accent, 0);
        if (p[i + 1] - p[i] >= 8) text(PX0 + (p[i] + p[i + 1]) / 2, PY1 - 15, 20, &FONT_XS, ADSR[i], hot ? T.accent : T.dim, 1);
    }
    for (i = 1; letters && i < 4; i++) disc((PX0 + p[i]) * 16 + 8, yv[p[i]], 40, T.text);
}
static void g_env(int filter)
{
    grid(8, 4);
    if (filter && SET(FILTER_ENV_INVERT)) env_curve(OX_P_FILTER_ENV_ATTACK, VAL(FILTER_ENV_ATTACK_CURVE), -82.0f, PY0 + 1, 1);
    else if (filter) env_curve(OX_P_FILTER_ENV_ATTACK, VAL(FILTER_ENV_ATTACK_CURVE), 82.0f, PY1 - 1, 1);
    else env_curve(OX_P_AMP_ENV_ATTACK, VAL(AMP_ENV_ATTACK_CURVE), 82.0f, PY1 - 1, 1);
}
static void g_mod(uint32_t page)            /* the filter envelope on pitch or width, up or down from the middle */
{
    const int pw = ox_page[page].id[0] == OX_P_ENV_TO_PW_AMOUNT;
    const float a = pw ? VAL(ENV_TO_PW_AMOUNT) : VAL(ENV_TO_PITCH_AMOUNT);
    const int down = pw ? SET(ENV_TO_PW_INVERT) : SET(ENV_TO_PITCH_INVERT), both = pw ? SET(ENV_TO_PW_BOTH_OSCS) : SET(ENV_TO_PITCH_BOTH_OSCS);
    grid(8, 4);
    fill(PX0, (PY0 + PY1) / 2, PW, 1, T.line);
    env_curve(OX_P_FILTER_ENV_ATTACK, VAL(FILTER_ENV_ATTACK_CURVE), (down ? -42.0f : 42.0f) * a, (PY0 + PY1) / 2, 0);
    chip(PX0 + PW, PY0 - 4, both ? "OSC 1 + 2" : "OSC 2", a > 0.0f ? T.theme : T.dim);
}

/* the filter's response, 20 Hz .. 20 kHz, +24 .. -48 dB, small signals: its poles as they are, the output as ox_filter_coef
 * mixes them */
static void response(const ox_filter_par_t *f, float cut_hz)
{
    const float k = 3.5f * f->reso, r2 = 2.0f * (1.0f - f->reso - (f->push ? 0.035f : 0.0f));
    int32_t x, i;
    for (x = 0; x <= PW; x++) {
        const float w = 20.0f * fm_exp2f((float)x * (9.96578428f / PW)) / cut_hz;       /* s = j w */
        float nr, ni, dr, di, m2;
        if (!f->four) {
            nr = f->m[2] - w * w * f->m[0]; ni = w * f->m[1];
            dr = 1.0f - w * w; di = w * r2;
        } else {                            /* sum of m[i] G^i over 1 + k G^4, G = 1 / (1 + s): both times (1 + s)^4 */
            float pr = 1.0f, pi = 0.0f;     /* (1 + s)^j */
            nr = ni = 0.0f;
            for (i = 4; i >= 0; i--) {
                const float t = pr - pi * w;
                nr += f->m[i] * pr; ni += f->m[i] * pi;
                if (i) { pi += pr * w; pr = t; }
            }
            dr = pr + k; di = pi;
        }
        m2 = (nr * nr + ni * ni) / (dr * dr + di * di + 1e-9f);
        yv[x] = row((float)PY0 + 29.0f - 3.01029996f * fm_log2f(m2 + 1e-9f) * (88.0f / 72.0f));
    }
}
static void g_filter(void)
{
    static const char *const FOUR[] = {"24 DB", "18 DB", "12 DB", "6 DB"};
    ox_filter_par_t f;
    const float cut = VAL(FILTER_CUTOFF) * 120.0f - 45.0f, hz = 440.0f * fm_exp2f(cut * (1.0f / 12.0f));
    const float to = fm_clampf(cut + VAL(FILTER_ENV_AMOUNT) * (SET(FILTER_ENV_INVERT) ? -140.0f : 140.0f), -54.0f, 67.0f);
    const int32_t cx = clamp((int32_t)(fm_log2f(hz * 0.05f) * (PW / 9.96578428f)), 0, PW - 1);
    char s[OX_TEXT];
    f.cut_hz = hz < 21000.0f ? hz : 21000.0f;
    f.reso = ox_sound_reso(VAL(FILTER_RESONANCE));
    f.mode = VAL(FILTER_MODE);
    f.bright = 1.0f;
    f.four = (uint8_t)SET(FILTER4_POLE_MODE); f.bp = (uint8_t)SET(FILTER2_POLE_BP_BLEND); f.push = (uint8_t)SET(FILTER2_POLE_PUSH);
    f.xpander = (uint8_t)SET(FILTER4_POLE_XPANDER); f.xmode = (uint8_t)SET(FILTER_XPANDER_MODE);
    ox_filter_coef(&f);
    grid(8, 3);
    if (SET(FILTER_ENV_AMOUNT)) {           /* where the envelope takes it, dashed */
        response(&f, 440.0f * fm_exp2f(to * (1.0f / 12.0f)));
        curve(yv, PW + 1, PX0, 16, T.accent, 1);
    }
    response(&f, hz);
    plot(hot_in(OX_P_FILTER_CUTOFF, OX_P_FILTER_XPANDER_MODE) ? T.accent : T.theme, 1, PY1, 0);
    fill(PX0 + cx, PY0, 1, PY1 - PY0, T.dim);
    if (f.four && f.xpander) { ox_text(s, &patch, OX_P_FILTER_XPANDER_MODE); chip(PX0 + PW, PY0 - 4, s, T.theme); }
    else if (f.four) chip(PX0 + PW, PY0 - 4, FOUR[(int32_t)(f.mode * 3.0f + 0.5f)], T.theme);
    else chip(PX0 + PW, PY0 - 4, f.mode < 0.02f ? "LP" : f.mode > 0.98f ? "HP" : f.bp ? "LP-BP-HP" : "LP-NOTCH-HP", T.theme);
}

/* two cycles of the LFO, by the LFO itself; the dot: where it is now (LFO 2: a voice's, the first that sounds) */
static void g_lfo(uint32_t two)
{
    const int by = two ? OX_P_LFO2_TEMPO_SYNC - OX_P_LFO1_TEMPO_SYNC : 0;
    const float a1 = ox_patch_value(&patch, OX_P_LFO1_MOD_AMOUNT1 + by), a2 = ox_patch_value(&patch, OX_P_LFO1_MOD_AMOUNT2 + by);
    const float mid = (float)(PY0 + PY1) / 2.0f + 4.0f;
    ox_lfo_par_t p;
    ox_lfo_t l;
    char s[OX_TEXT];
    int32_t x, on = 0;
    uint32_t i;
    for (i = 0; i < 3u; i++) on |= (a1 > 0.0f && patch.q[OX_P_LFO1_TO_OSC1_PITCH + by + (int)i]) || (a2 > 0.0f && patch.q[OX_P_LFO1_TO_OSC1_PW + by + (int)i]);
    ox_lfo_set(&p, 44100.0f / (8.0f * PW / 2.0f), ox_patch_value(&patch, OX_P_LFO1_WAVE1 + by) * 2.0f - 1.0f, ox_patch_value(&patch, OX_P_LFO1_WAVE2 + by) * 2.0f - 1.0f,
               ox_patch_value(&patch, OX_P_LFO1_WAVE3 + by) * 2.0f - 1.0f, ox_patch_value(&patch, OX_P_LFO1_PW + by));
    ox_lfo_reset(&l, 5);
    for (x = 0; x <= PW; x += 2) {          /* (a step is two of its points: a column each) */
        ox_lfo_idle(&l, &p);
        yv[x] = row(mid - l.mid * 26.0f);
        if (x < PW) yv[x + 1] = row(mid - l.end * 26.0f);
    }
    grid(8, 4);
    plot(on ? T.theme : T.dim, on, (int32_t)mid, 0);
    if (on) {
        const float ph = lfo_phase(two);
        const int32_t px = clamp((int32_t)(ph * (PW / 2.0f)), 0, PW / 2);
        fill(PX0 + px, PY0, 1, PY1 - PY0, T.dim);
        disc((PX0 + px) * 16 + 8, yv[px], 56, T.accent);
    }
    ox_text(s, &patch, (uint32_t)(OX_P_LFO1_RATE + by));
    x = chip(PX0 + PW, PY0 - 4, s, on ? T.theme : T.dim);
    if (!on) chip(x - 4, PY0 - 4, "NO EFFECT", T.dim);
}
static void g_vibrato(void)
{
    const float cycles = 1.0f + 3.0f * VAL(VIBRATO_RATE);
    int32_t x;
    grid(8, 4);
    fill(PX0, (PY0 + PY1) / 2, PW, 1, T.line);
    for (x = 0; x <= PW; x++) {
        float t = (float)x * cycles / PW;
        t -= fm_floorf(t);
        yv[x] = row(76.0f - 30.0f * (SET(VIBRATO_WAVE) ? (t < 0.5f ? 1.0f : 0.0f) : fm_sin_turns(t)));     /* (the square: up only) */
    }
    plot(T.theme, 0, 0, 0);
    text(PX0 + PW, PY0 - 4, 200, &FONT_XS, "BY THE MOD WHEEL", T.dim, 2);
}

static float osc_wave(float ph, uint32_t saw, uint32_t pulse, float width)
{
    float y = 0.0f;
    if (saw) y += 2.0f * ph - 1.0f;
    if (pulse) y += ph < width ? 1.0f : -1.0f;
    if (!saw && !pulse) y = ph < 0.5f ? 4.0f * ph - 1.0f : 3.0f - 4.0f * ph;
    return saw && pulse ? y * 0.5f : y;
}
static void g_osc(int second)
{
    const float w1 = 0.5f + 0.475f * VAL(OSC_PW), w2 = fm_minf(w1 + 0.475f * VAL(OSC2_PW_OFFSET), 0.98f);
    const float ratio = fm_clampf(fm_exp2f((VAL(OSC2_PITCH) - VAL(OSC1_PITCH)) * 4.0f), 0.25f, 8.0f);
    char s[OX_TEXT];
    int32_t x, pass;
    grid(8, 4);
    for (pass = second ? 0 : 1; pass < 2; pass++) {     /* OSC 2 over OSC 1, faint */
        for (x = 0; x <= PW; x++) {
            float t = (float)x * 2.0f / PW, u;
            t -= fm_floorf(t);
            if (!second || !pass) u = osc_wave(t, SET(OSC1_SAW_WAVE), SET(OSC1_PULSE_WAVE), w1);
            else {
                t = SET(OSC_SYNC) ? t * ratio : (float)x * 2.0f / PW * ratio;
                u = osc_wave(t - fm_floorf(t), SET(OSC2_SAW_WAVE), SET(OSC2_PULSE_WAVE), w2);
            }
            yv[x] = row(80.0f - 32.0f * u);
        }
        curve(yv, PW + 1, PX0, 24, pass ? T.theme : T.line, 0);
    }
    if (!second) { ox_text(s, &patch, OX_P_OSC1_PITCH); chip(PX0 + PW, PY0 - 4, s, T.theme); return; }
    x = PX0 + PW;
    if (SET(OSC_CROSSMOD)) x = chip(x, PY0 - 4, "X-MOD", T.theme) - 4;
    if (SET(OSC_SYNC)) x = chip(x, PY0 - 4, "SYNC", T.theme) - 4;
    if (!SET(OSC2_KEYTRACK)) chip(x, PY0 - 4, "FIXED PITCH", T.theme);
}
static void g_mix(void)
{
    static const char *const COLOR[] = {"WHITE", "PINK", "RED"};
    const uint8_t id[4] = {OX_P_OSC1_MIX, OX_P_OSC2_MIX, OX_P_RING_MOD_MIX, OX_P_NOISE_MIX};
    uint32_t i;
    for (i = 0; i < 4u; i++) {
        const int32_t y = PY0 + 8 + (int32_t)i * 20;
        const uint16_t c = hot_in(id[i], id[i]) ? T.accent : T.theme;
        text(PX0 + 2, y - 3, 60, &FONT_XS, ox_label[id[i]], T.dim, 0);
        rrect(PX0 + 64, y, 150, 8, 4, T.raised);
        rrect(PX0 + 64, y, (int32_t)(ox_patch_value(&patch, id[i]) * 150.0f), 8, 4, c);
    }
    text(PX0 + PW, PY1 - 12, 100, &FONT_XS, SET(NOISE_MIX) ? COLOR[SET(NOISE_COLOR) % 3u] : "", T.dim, 2);
}

static char *put(char *b, const char *s) { while (*s) *b++ = *s++; *b = 0; return b; }
static char *num(char *b, uint32_t v)
{
    char t[10];
    int n = 0;
    do t[n++] = (char)('0' + v % 10u); while (v /= 10u);
    while (n) *b++ = t[--n];
    *b = 0;
    return b;
}
static void g_voice(void)                   /* the voices there are, a key's together */
{
    const uint32_t n = SET(POLYPHONY) + 1u < OX_VOICES ? SET(POLYPHONY) + 1u : OX_VOICES;
    uint32_t each = SET(UNISON) ? SET(UNISON_VOICES) + 1u : 1u, i, keys;
    char s[40], *p;
    if (uni_max && each > uni_max) each = uni_max;
    if (each > n) each = n;
    keys = n / each;
    for (i = 0; i < OX_VOICES; i++) {
        const int on = i < n;
        rrect(PX0 + 4 + (int32_t)i * 18, 62, 14, 26, 3, !on ? T.grid : i / each & 1u ? T.rel : T.theme);
    }
    p = num(s, n); p = put(p, n == 1u ? " VOICE,  " : " VOICES,  "); p = num(p, keys); p = put(p, keys == 1u ? " KEY" : " KEYS");
    text(120, 96, 220, &FONT_B, s, T.text, 1);
    p = s; *p = 0;
    if (SET(POLYPHONY) + 1u > OX_VOICES) { p = put(p, "THE PATCH ASKS FOR "); num(p, SET(POLYPHONY) + 1u); }
    else if (SET(UNISON) && uni_max && SET(UNISON_VOICES) + 1u > uni_max) { p = put(p, "UNI MAX TRIMS "); p = num(p, SET(UNISON_VOICES) + 1u); p = put(p, " A KEY TO "); num(p, uni_max); }
    text(120, 40, 220, &FONT_XS, s, T.warn, 1);
}
static void scale_mark(float x, int32_t y, uint16_t c) { seg((int32_t)(x * 16.0f), y * 16, (int32_t)(x * 16.0f), (y + 18) * 16, 48, c); }
static void g_bend(uint32_t page)
{
    const int master = ox_page[page].id[0] == OX_P_VOLUME;
    const float half = master ? 24.0f : 48.0f, px = (float)PW / 2.0f / half, mid = 120.0f;
    int32_t i;
    fill(PX0, 84, PW, 1, T.line);
    for (i = -4; i <= 4; i++) {             /* octaves, or half ones */
        char s[8], *p = s;
        const int32_t st = i * (int32_t)half / 4;
        fill((int32_t)(mid + (float)st * px), 80, 1, 9, T.line);
        if (i & 1) continue;
        if (st > 0) *p++ = '+'; else if (st < 0) *p++ = '-';
        num(p, (uint32_t)(st < 0 ? -st : st));
        text(clamp((int32_t)(mid + (float)st * px), 20, 220), 92, 30, &FONT_XS, s, T.dim, 1);
    }
    if (master) {
        scale_mark(mid + ((float)SET(TRANSPOSE) - 24.0f + VAL(TUNE) * 2.0f - 1.0f) * px, 60, T.theme);
        rrect(PX0, 40, PW, 8, 4, T.raised);
        rrect(PX0, 40, (int32_t)(VAL(VOLUME) * PW), 8, 4, T.theme);
    } else {
        rrect((int32_t)(mid - VAL(PITCH_BEND_DOWN) * PW / 2.0f), 62, (int32_t)((VAL(PITCH_BEND_DOWN) + VAL(PITCH_BEND_UP)) * PW / 2.0f), 12, 4, T.theme);
        chip(PX0 + PW, PY0 - 4, SET(BEND_OSC2_ONLY) ? "OSC 2" : "OSC 1 + 2", T.theme);
    }
}
static void g_slop(void)                    /* each voice's own place, as far off as the knobs let it */
{
    static const uint8_t id[4] = {OX_P_FILTER_SLOP, OX_P_ENVELOPE_SLOP, OX_P_PORTAMENTO_SLOP, OX_P_LEVEL_SLOP};
    uint32_t i, k;
    for (k = 0; k < 4u; k++) {
        const int32_t y = 44 + (int32_t)k * 21;
        const float a = ox_patch_value(&patch, id[k]);
        text(PX0 + 2, y - 8, 60, &FONT_XS, ox_label[id[k]], T.dim, 0);
        fill(PX0 + 64, y, 150, 1, T.line);
        fill(PX0 + 139, y - 6, 1, 13, T.line);
        for (i = 0; i < OX_VOICES; i++) {
            const ox_voice_t *v = &synth.voice[i];
            const float off = k == 0u ? v->slop_cut : k == 1u ? v->slop_amp : k == 2u ? v->slop_porta : v->slop_level;
            disc((int32_t)(((float)(PX0 + 139) + off * a * 140.0f) * 16.0f), y * 16 + 8, 36, hot_in(id[k], id[k]) ? T.accent : T.theme);
        }
    }
}
static void g_pan(uint32_t page)
{
    uint32_t i;
    text(PX0 + 2, PY0 - 4, 30, &FONT_XS, "L", T.dim, 0);
    text(PX0 + PW - 2, PY0 - 4, 30, &FONT_XS, "R", T.dim, 2);
    fill(120, PY0, 1, PY1 - PY0, T.line);
    for (i = 0; i < 8u; i++) {
        const uint32_t id = OX_P_PAN_VOICE1 + i;
        const int32_t y = PY0 + 13 + (int32_t)i * 10;
        const int here = ox_page[page].id[0] <= id && ox_page[page].id[3] >= id;
        const uint16_t c = hot_in(id, id) ? T.accent : here ? T.theme : T.dim;
        char s[4];
        num(s, i + 1u);
        fill(PX0 + 14, y, PW - 28, 1, T.grid);
        text(PX0 + 6, y - 7, 10, &FONT_XS, s, c, 1);
        disc((int32_t)(((float)(PX0 + 14) + ox_patch_value(&patch, (int)id) * (float)(PW - 28)) * 16.0f), y * 16 + 8, 56, c);
    }
}

static void graph(uint32_t page)
{
    switch (ox_page[page].graph) {
    case OX_G_LFO1: g_lfo(0); break;
    case OX_G_LFO2: g_lfo(1); break;
    case OX_G_VIB: g_vibrato(); break;
    case OX_G_OSC1: g_osc(0); break;
    case OX_G_OSC2: g_osc(1); break;
    case OX_G_MOD: g_mod(page); break;
    case OX_G_MIX: g_mix(); break;
    case OX_G_FILTER: g_filter(); break;
    case OX_G_FENV: g_env(1); break;
    case OX_G_AENV: g_env(0); break;
    case OX_G_VOICE: g_voice(); break;
    case OX_G_BEND: g_bend(page); break;
    case OX_G_SLOP: g_slop(); break;
    default: g_pan(page); break;
    }
}
