/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
/* OB-X FM-1, stage 3: the voice, to play. One screen for now (the pages are stage 5):
 *   keys, MIDI    play (velocity; MIDI: sustain and pitch wheel too)       OCT- / OCT+   octave
 *   PRESET        the factory patches                                      SELECT        the bank
 *   HOME          INIT                                                     GLO           the test patch: the dearest voice
 *   K1 .. K4      cutoff, resonance, filter envelope, release              PLAY          a chord of 12 notes, held, or off
 * The bottom lines are the measuring: the render in % of a block (average, peak), over a second.
 * Part of fm1-base's unity build (gfx.c, announce.c in scope). */
#include "ox_factory.h"
#include "ox_limit.h"
#include "ox_synth.h"

#define BUDGET 139320u                  /* plat_ticks24 in a block: 256 / 44100 s at 24 MHz */
#define LATEST (BUDGET - BUDGET / 8u)   /* no voice is begun after this */
#define LOUD 2.0f                       /* OB-Xf's level to ours: + 6 dB, the limiter above it */
#define CEILING 0.94f
#define METER_BLOCKS 172u               /* a second */

/* ------------------------------------------------------------------ sound --- */
/* the main loop to the render: notes in a ring, a patch whole */
enum { NOTE_START = 1, NOTE_END, NOTES_END };
#define RING 64u
static uint32_t ring[RING];
static volatile uint32_t ring_in, ring_out;
static ox_patch_t patch;                /* the main loop's */
static ox_patch_t patch_new;            /* handed over while patch_go is 1 */
static volatile uint32_t patch_go;

static ox_synth_t synth PLAT_POOL;
static float half[2][2u * APP_BLOCK] PLAT_POOL;    /* each core's own mix */
static ox_limit_t limiter;
static uint32_t block_t0;
static volatile uint32_t cpu_avg, cpu_peak, now_voices, now_left, now_limit;   /* the meter: 0.1 %; voices; left out; 1 limiting */
static int two_cores;

static void send(uint32_t kind, uint32_t note, uint32_t vel)
{
    const uint32_t i = ring_in;
    if (i - ring_out >= RING) return;
    ring[i % RING] = kind << 16 | note << 8 | vel;
    ring_in = i + 1u;                   /* (one core: the render sees the entry before the count) */
}
static void patch_send(void)
{
    patch_go = 0;                       /* the render may come at any point: it takes none while this one is written */
    __asm__ volatile("" ::: "memory");
    patch_new = patch;
    __asm__ volatile("" ::: "memory");
    patch_go = 1;
}

static int late(void) { return plat_ticks24() - block_t0 > LATEST; }
static void second(uint32_t of) { ox_synth_share(&synth, 1u, of, half[1], late); }

static void midi_in(void)
{
    uint32_t pkt;
    int port;
    while (plat_midi_in(&pkt, &port)) {
        const uint32_t st = pkt >> 8 & 0xF0u, d1 = pkt >> 16 & 0x7Fu, d2 = pkt >> 24 & 0x7Fu;
        if (st == 0x90u && d2) ox_synth_on(&synth, d1, (float)d2 * (1.0f / 127.0f));
        else if (st == 0x80u || st == 0x90u) ox_synth_off(&synth, d1);
        else if (st == 0xE0u) {
            const int32_t b = (int32_t)(d2 << 7 | d1) - 8192;
            ox_synth_bend(&synth, (float)b * (b > 0 ? 1.0f / 8191.0f : 1.0f / 8192.0f));
        } else if (st == 0xB0u && d1 == 64u) ox_synth_pedal(&synth, d2 >= 64u);
        else if (st == 0xB0u && d1 == 120u) ox_synth_panic(&synth);
        else if (st == 0xB0u && d1 == 123u) ox_synth_release(&synth);
    }
}
static void main_in(void)
{
    if (patch_go) {
        ox_synth_patch(&synth, &patch_new);
        patch_go = 0;
    }
    while (ring_out != ring_in) {
        const uint32_t e = ring[ring_out % RING], note = e >> 8 & 0x7Fu;
        ring_out++;
        if (e >> 16 == NOTE_START) ox_synth_on(&synth, note, (float)(e & 0x7Fu) * (1.0f / 127.0f));
        else if (e >> 16 == NOTE_END) ox_synth_off(&synth, note);
        else ox_synth_release(&synth);
    }
}

static void meter(uint32_t ticks)
{
    static uint32_t n, sum, peak;
    sum += ticks >> 4;
    if (ticks > peak) peak = ticks;
    if (++n < METER_BLOCKS) return;
    cpu_avg = (sum / n << 4) * 10u / (BUDGET / 100u);
    cpu_peak = peak * 10u / (BUDGET / 100u);
    n = sum = peak = 0;
}

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    static float gain;
    const float target = (float)master_q12 * (8388607.0f / 4096.0f);
    float *mix = half[0];
    uint32_t i, of, voices;
    int on2;
    block_t0 = plat_ticks24();
    main_in();
    midi_in();
    voices = ox_synth_begin(&synth, n);
    of = two_cores ? 2u : 1u;
    on2 = of == 2u && voices > 1u && plat_cpu2_on() && plat_cpu2_run(second, of);
    ox_synth_share(&synth, 0u, of, mix, late);
    if (of == 2u && (!on2 || plat_cpu2_wait() != 0))
        second(of);
    for (i = 0; i < 2u * n; i++)
        mix[i] = (mix[i] + (of == 2u ? half[1][i] : 0.0f)) * LOUD;
    ox_limit_run(&limiter, mix, n, CEILING);
    for (i = 0; i < n; i++) {
        gain += (target - gain) * 0.004f;
        lr[2u * i] = (int32_t)(mix[2u * i] * gain);
        lr[2u * i + 1u] = (int32_t)(mix[2u * i + 1u] * gain);
    }
    now_voices = voices;
    now_left = synth.left_out[0] + synth.left_out[1];
    now_limit = limiter.gain < 0.99f;
    meter(plat_ticks24() - block_t0);
}
void app_panic(void) { ox_synth_panic(&synth); }

/* --------------------------------------------------------------------- UI --- */
#define NKNOB 4u
static const struct { uint8_t param; const char *name; } KNOB[NKNOB] = {
    {OX_P_FILTER_CUTOFF, "CUTOFF"}, {OX_P_FILTER_RESONANCE, "RESONANCE"}, {OX_P_FILTER_ENV_AMOUNT, "FILTER ENV"},
    {OX_P_AMP_ENV_RELEASE, "RELEASE"}};
enum { SRC_INIT = -1, SRC_TEST = -2 };
static struct {
    uint32_t keys, btn, shown;
    int32_t src;                        /* the factory patch, or SRC_* */
    int32_t last;                       /* the factory patch chosen last: where PRESET goes on from */
    int32_t octave;
    uint8_t note[NKEYS];                /* what each held key plays (OCT may move meanwhile) */
    uint8_t chord, redraw;
} ui;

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
static void upper(char *d, const char *s, uint32_t n)   /* (the fonts here are capitals) */
{
    while (*s && n--) { *d++ = *s >= 'a' && *s <= 'z' ? (char)(*s - 32) : *s; s++; }
    *d = 0;
}
void app_say(const char *a, const char *b)
{
    char t[48], *p = t;
    if (!ann_on()) return;
    upper(p, a, 22u);
    while (*p) p++;
    if (b && *b) { *p++ = ' '; upper(p, b, 22u); }
    ann_say(t, 0, ANN_NOW);
}

/* the gate's dearest case as a patch: every wave, sync, cross-mod, ring, noise, the 4-pole, 12 voices */
static void test_patch(ox_patch_t *p)
{
    static const struct { uint8_t i; uint16_t q; } SET[] = {
        {OX_P_POLYPHONY, 11}, {OX_P_OSC1_PULSE_WAVE, 1}, {OX_P_OSC2_PULSE_WAVE, 1}, {OX_P_OSC2_PITCH, 3107}, {OX_P_OSC_PW, 1600},
        {OX_P_OSC_CROSSMOD, 500}, {OX_P_OSC_SYNC, 1}, {OX_P_OSC1_MIX, 3200}, {OX_P_OSC2_MIX, 3200}, {OX_P_RING_MOD_MIX, 1600},
        {OX_P_NOISE_MIX, 400}, {OX_P_FILTER_CUTOFF, 2000}, {OX_P_FILTER_RESONANCE, 2000}, {OX_P_FILTER_MODE, 1200},
        {OX_P_FILTER4_POLE_MODE, 1}, {OX_P_FILTER_ENV_AMOUNT, 1200}, {OX_P_FILTER_ENV_ATTACK, 2400}, {OX_P_FILTER_ENV_DECAY, 2800},
        {OX_P_FILTER_ENV_SUSTAIN, 2000}, {OX_P_ENV_TO_PITCH_AMOUNT, 300}, {OX_P_ENV_TO_PW_AMOUNT, 1000}, {OX_P_VOLUME, 400}};
    uint32_t i;
    ox_patch_init(p);
    for (i = 0; i < sizeof SET / sizeof SET[0]; i++) p->q[SET[i].i] = SET[i].q;
    for (i = 0; i <= 8u; i++) p->name[i] = "CPU test"[i];
}

static uint32_t bank_of(int32_t k)
{
    uint32_t b = 0;
    while (b + 1u < OX_FACTORY_BANKS && k >= (int32_t)ox_factory_bank_first[b + 1u]) b++;
    return b;
}
static void choose(int32_t src)
{
    ui.src = src;
    if (src >= 0) { ui.last = src; ox_factory_get(&patch, src); }
    else if (src == SRC_TEST) test_patch(&patch);
    else ox_patch_init(&patch);
    patch_send();
    app_say(patch.name, "");
    ui.redraw = 1;
}
static void chord(int on)
{
    uint32_t i;
    for (i = 0; i < 12u; i++)           /* the gate's: 60, 65 .. 85, then 67 .. 92 between them */
        send(on ? NOTE_START : NOTE_END, 60u + 5u * i - (i >= 6u ? 23u : 0u), 100u);
    ui.chord = (uint8_t)on;
}

void app_init(void)
{
    ox_synth_init(&synth, 0x0B5Fu);
    ox_limit_init(&limiter);
    ox_patch_init(&patch);
    ui.src = SRC_INIT;
    two_cores = plat_cpu2_set(1) == 0;
}

static void input(void)
{
    const uint32_t btn = plat_buttons(), down = btn & ~ui.btn;
    uint32_t keys, k;
    int32_t e;
    touch_poll();
    keys = touch_keys();
    for (k = 0; k < NKEYS; k++) {
        const uint32_t bit = 1u << k;
        if (keys & ~ui.keys & bit) {
            const uint32_t v = touch_vel(k), note = (uint32_t)(53 + (int32_t)k + 12 * ui.octave);
            ui.note[k] = (uint8_t)note;
            send(NOTE_START, note, v ? v : 1u);
            plat_midi_send(0x09u | 0x90u << 8 | note << 16 | v << 24, TO_USB);
        } else if (~keys & ui.keys & bit) {
            send(NOTE_END, ui.note[k], 0u);
            plat_midi_send(0x08u | 0x80u << 8 | (uint32_t)ui.note[k] << 16, TO_USB);
        }
    }
    if (down >> B_OCTDN & 1u && ui.octave > -3) { ui.octave--; ui.redraw = 1; }
    if (down >> B_OCTUP & 1u && ui.octave < 3) { ui.octave++; ui.redraw = 1; }
    if (down >> B_HOME & 1u) choose(SRC_INIT);
    if (down >> B_GLO & 1u) choose(SRC_TEST);
    if (down >> B_PLAY & 1u) { chord(!ui.chord); ui.redraw = 1; }
    if ((e = plat_enc(EN_PRESET)) != 0)
        choose(ui.src < 0 ? ui.last : ((ui.last + e) % OX_FACTORY_N + OX_FACTORY_N) % OX_FACTORY_N);
    if ((e = plat_enc(EN_SELECT)) != 0) {
        const int32_t b = clamp((int32_t)bank_of(ui.last) + (e > 0 ? 1 : -1), 0, OX_FACTORY_BANKS - 1);
        choose((int32_t)ox_factory_bank_first[b]);
    }
    (void)plat_enc(EN_ALGO);
    for (k = 0; k < NKNOB; k++)
        if ((e = plat_enc(EN_K1 + (int)k)) != 0) {
            const uint8_t i = KNOB[k].param;
            char t[8];
            patch.q[i] = (uint16_t)clamp((int32_t)patch.q[i] + 40 * e, 0, ox_param[i].steps);
            patch_send();
            num(t, patch.q[i] * 100u / ox_param[i].steps);
            app_say(KNOB[k].name, t);
            ui.redraw = 1;
        }
    ui.keys = keys;
    ui.btn = btn;
    plat_glow(1);
    plat_leds(btn | (uint32_t)ui.chord << B_PLAY, keys);
}
void app_input_only(void) { input(); }

static void draw(void)
{
    char t[48], *p;
    uint32_t i;
    cv_begin(240, 32, C_BLACK);
    cv_text(8, 6, &FONT_B, APP_NAME, C_WHITE);
    p = put(t, "OCT ");
    if (ui.octave < 0) p = put(p, "-");
    num(p, (uint32_t)(ui.octave < 0 ? -ui.octave : ui.octave));
    cv_text(232 - text_w(&FONT_XS, t), 10, &FONT_XS, t, C_GRAY);
    cv_blit(0, 0);

    cv_begin(240, 76, C_BLACK);
    if (ui.src >= 0) {
        const uint32_t b = bank_of(ui.src);
        p = num(t, b + 1u);
        p = put(p, " ");
        upper(p, ox_factory_bank_name[b], 24u);
        while (*p) p++;
        p = put(p, "  ");
        num(p, (uint32_t)ui.src - ox_factory_bank_first[b] + 1u);
    } else
        put(t, ui.src == SRC_TEST ? "THE DEAREST VOICE" : "START");
    cv_text(8, 6, &FONT_XS, t, C_HI);
    upper(t, patch.name, OX_NAME_LEN);
    if (text_w(&FONT_B, t) <= 224)
        cv_text(8, 28, &FONT_B, t, C_WHITE);
    else {                              /* two lines, at a space */
        uint32_t cut = 0;
        for (i = 0; t[i]; i++) {
            if (t[i] != ' ') continue;
            t[i] = 0;
            if (text_w(&FONT_B, t) <= 224) cut = i;
            t[i] = ' ';
        }
        if (cut) t[cut] = 0;
        cv_text(8, 24, &FONT_B, t, C_WHITE);
        if (cut) cv_text(8, 48, &FONT_B, t + cut + 1u, C_WHITE);
    }
    cv_blit(0, 32);

    cv_begin(240, 76, C_BLACK);
    for (i = 0; i < NKNOB; i++) {
        const int32_t y = 2 + 18 * (int32_t)i;
        const uint32_t q = patch.q[KNOB[i].param], full = ox_param[KNOB[i].param].steps;
        cv_text(8, y, &FONT_XS, KNOB[i].name, C_GRAY);
        cv_rect(100, y + 3, 100, 6, C_LINE);
        cv_rect(100, y + 3, (int32_t)(q * 100u / full), 6, C_HI);
        num(t, q * 100u / full);
        cv_text(208, y, &FONT_XS, t, C_WHITE);
    }
    cv_blit(0, 108);

    cv_begin(240, 56, C_BLACK);
    cv_rect(8, 0, 224, 1, C_LINE);
    p = put(t, "CPU "); p = num(p, (cpu_avg + 5u) / 10u);
    p = put(p, "  PEAK "); p = num(p, (cpu_peak + 5u) / 10u);
    p = put(p, "  VOICES "); p = num(p, now_voices);
    if (now_limit) put(p, "  LIMIT");
    cv_text(8, 6, &FONT_XS, t, C_WHITE);
    p = put(t, plat_cpu2_gave_up() || !two_cores ? "1 CORE" : "2 CORES");
    p = put(p, "  XRUNS "); p = num(p, plat_xruns());
    p = put(p, "  LEFT OUT "); num(p, now_left);
    cv_text(8, 22, &FONT_XS, t, now_left || plat_xruns() ? C_HI : C_GRAY);
    p = put(t, "C1 STACK "); num(p, plat_cpu2_stack());
    cv_text(8, 38, &FONT_XS, t, C_GRAY);
    cv_blit(0, 184);
}

void app_ui_init(void)
{
    touch_on(1);
    lcd_fill(0, 0, 240, 240, C_BLACK);
    ui.redraw = 1;
}

void app_frame(void)
{
    const uint32_t now = plat_ms();
    input();
    if (ann_on() && ann_where()) app_say(APP_NAME, patch.name);
    ann_tick(now);
    if (ui.redraw || now - ui.shown >= 500u) {
        ui.redraw = 0;
        ui.shown = now;
        draw();
    }
}

#ifdef PLAT_HOST
int app_expect(const char *what, int *got)
{
    if (!strcmp(what, "voices")) *got = (int)now_voices;
    else if (!strcmp(what, "patch")) *got = (int)ui.src;
    else if (!strcmp(what, "left")) *got = (int)now_left;
    else if (!strcmp(what, "octave")) *got = (int)ui.octave;
    else if (!strcmp(what, "cutoff")) *got = (int)patch.q[OX_P_FILTER_CUTOFF];
    else return 0;
    return 1;
}
#endif
