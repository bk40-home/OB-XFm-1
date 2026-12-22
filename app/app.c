/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
/* OB-X FM-1, stage 1: the gate's screens. At power-on it plays every case (gate.h) by itself and fills in the table: the
 * average and the peak of the render, in % of a block. Then it times the voice's parts. About 35 s. Then
 *   HOME     the parts: CPU cycles a frame, on one core
 *   PRESET   a case held, to hear it and read it live (C1: the second core's job, WAIT: the first waiting for it)
 *   PLAY     everything again
 *   MASTER   the volume (it can be at zero: the figures are the same)
 * Part of fm1-base's unity build (gfx.c, announce.c in scope). */
#include "gate.h"

static const char *const ROW_NAME[GATE_ROWS] = {"SAW 2P", "SAW 4P", "FULL 2P", "FULL 4P", "HIGH 4P"};
#define GATE_COLS 3u
static const struct { uint8_t nv; const char *name; } COL[GATE_COLS] = {
    {8, "8"}, {10, "10"}, {12, "12"}};
static const char *const PART_NAME[GATE_PARTS] = {"CONTROL", "OSC SAW", "OSC FULL", "FILTER 2P", "FILTER 4P", "AMP", "1 DIVIDE"};
#define PARTS_AT CELLS                   /* want: CELLS .. + GATE_PARTS - 1, a part */
#define PART_MS 150u

#define CELLS (GATE_ROWS * GATE_COLS)
#define NONE (CELLS + GATE_PARTS)    /* no case: silence */
#define SETTLE_MS 300u
#define MEASURE_MS 1500u

static int two_cores;
static volatile uint32_t want = NONE;    /* the case to play (main loop), its figures below (audio interrupt) */
static volatile uint32_t m_reset, m_n, m_sum, m_peak, m_c1, m_wait, m_over;
static uint32_t live = NONE;
static uint16_t parts[GATE_PARTS];  /* cycles a frame; 0: not timed yet */

typedef struct { uint8_t done, over; uint16_t avg, peak; } cell_t;   /* 0.1 % */
static cell_t cells[CELLS];
static struct {
    uint32_t at, since, measuring, held, pick, btn, redraw, shown, page;
} ui;

/* ------------------------------------------------------------------ sound --- */
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    static float mix[2u * APP_BLOCK] PLAT_POOL;
    static float gain;
    float target = (float)master_q12 * (8388607.0f * 0.12f / 4096.0f);
    uint32_t pkt, i, c = want;
    int port;
    gate_time_t t;
    while (plat_midi_in(&pkt, &port)) {}
    if (c >= CELLS || n > APP_BLOCK) {
        live = NONE;
        if (c < NONE) {                  /* a part: 15 cycles a tick at 360 MHz */
            uint32_t k = c - PARTS_AT;
            parts[k] = (uint16_t)((gate_part(k) * 15u + GATE_PART_BLOCKS * 8u) / (GATE_PART_BLOCKS * 16u));
        }
        for (i = 0; i < 2u * n; i++)
            lr[i] = 0;
        return;
    }
    gate_render(c / GATE_COLS, COL[c % GATE_COLS].nv, c != live, mix, n, &t);
    live = c;
    for (i = 0; i < 2u * n; i++) {
        float x;
        gain += (target - gain) * 0.002f;
        x = mix[i] * gain;
        lr[i] = (int32_t)(x > 8.3e6f ? 8.3e6f : x < -8.3e6f ? -8.3e6f : x);
    }
    if (m_reset) {
        m_n = m_sum = m_peak = m_c1 = m_wait = m_over = 0;
        m_reset = 0;
    }
    if (m_n < 4096u) {                   /* (the sums stay under 2^32 at any load) */
        m_sum += t.total >> 4;
        m_c1 += t.c1 >> 4;
        m_wait += t.wait >> 4;
        m_n++;
    }
    if (t.total > m_peak) m_peak = t.total;
    if (t.over) m_over = 1;
}
void app_panic(void) { want = NONE; }

static uint32_t permille(uint32_t ticks) { return ticks * 10u / (GATE_BUDGET / 100u); }
static uint32_t mean(uint32_t sum) { return m_n ? permille((sum / m_n) << 4) : 0u; }

/* --------------------------------------------------------------------- UI --- */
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
void app_say(const char *a, const char *b) { (void)a; (void)b; }

static void start(uint32_t c)
{
    want = c;
    ui.since = plat_ms();
    ui.measuring = 0;
    ui.redraw = 1;
}
static void table_again(void)
{
    uint32_t i;
    for (i = 0; i < CELLS; i++) cells[i].done = cells[i].over = 0;
    for (i = 0; i < GATE_PARTS; i++) parts[i] = 0;
    ui.page = 0;
    ui.held = 0;
    ui.at = 0;
    start(0);
}

void app_init(void)
{
    gate_init();
    two_cores = plat_cpu2_set(1) == 0;
}

static uint32_t worst(uint32_t col)      /* the column's highest average, 0.1 %; 9999: left voices out, or not run */
{
    uint32_t r, w = 0;
    for (r = 0; r < GATE_ROWS; r++) {
        const cell_t *c = &cells[r * GATE_COLS + col];
        if (!c->done || c->over) return 9999u;
        if (c->avg > w) w = c->avg;
    }
    return w;
}

static void draw_table(void)
{
    char t[40], *p;
    uint32_t r, c;
    cv_begin(240, 44, C_BLACK);
    cv_text(6, 2, &FONT_B, APP_NAME, C_WHITE);
    p = put(t, two_cores && !plat_cpu2_gave_up() ? "2 CORES" : "1 CORE ");
    if (plat_cpu2_gave_up()) { p = put(p, "FAIL "); num(p, (uint32_t)plat_cpu2_gave_up()); }
    cv_text(234 - text_w(&FONT_XS, t), 6, &FONT_XS, t, two_cores && !plat_cpu2_gave_up() ? C_HI : C_WHITE);
    cv_text(6, 28, &FONT_XS, "VOICES", C_GRAY);
    for (c = 0; c < GATE_COLS; c++)
        cv_text(62 + (int32_t)c * 58, 28, &FONT_XS, COL[c].name, C_GRAY);
    cv_blit(0, 0);
    for (r = 0; r < GATE_ROWS; r++) {
        cv_begin(240, 28, C_BLACK);
        cv_text(6, 7, &FONT_XS, ROW_NAME[r], C_WHITE);
        for (c = 0; c < GATE_COLS; c++) {
            const cell_t *q = &cells[r * GATE_COLS + c];
            int32_t x = 60 + (int32_t)c * 58;
            if (want == r * GATE_COLS + c) cv_rect(x - 2, 0, 44, 27, C_LINE);
            if (!q->done) { cv_text(x + 2, 7, &FONT_XS, "-", C_DIM); continue; }
            if (q->over) { cv_text(x + 2, 7, &FONT_XS, "OVER", C_HI); continue; }
            num(t, (q->avg + 5u) / 10u);
            cv_text(x + 2, 1, &FONT_XS, t, q->avg > 500u ? C_HI : C_WHITE);
            num(t, (q->peak + 5u) / 10u);
            cv_text(x + 20, 13, &FONT_XS, t, C_GRAY);
        }
        cv_blit(0, 46 + r * 28);
    }
    cv_begin(240, 52, C_BLACK);
    if (ui.held && want < CELLS) {       /* the case held, live */
        p = put(t, "CPU "); p = num(p, mean(m_sum) / 10u);
        p = put(p, "  PEAK "); p = num(p, permille(m_peak) / 10u);
        p = put(p, "  C1 "); p = num(p, mean(m_c1) / 10u);
        p = put(p, "  WAIT "); num(p, mean(m_wait) / 10u);
        cv_text(6, 4, &FONT_XS, t, C_WHITE);
    } else if (ui.at < NONE) {
        cv_text(6, 4, &FONT_XS, "MEASURING", C_HI);
    } else {
        uint32_t v = !two_cores ? 0u : worst(2) <= 500u ? 12u : worst(1) <= 500u ? 10u : worst(0) <= 500u ? 8u : 0u;
        p = put(t, "RESULT: ");
        if (v) { p = num(p, v); put(p, " VOICES"); } else put(p, two_cores ? "UNDER 8 VOICES" : "ONE CORE ONLY");
        cv_text(6, 4, &FONT_XS, t, C_HI);
    }
    p = put(t, "XRUNS "); p = num(p, plat_xruns());
    p = put(p, "  C1 STACK "); num(p, plat_cpu2_stack());
    cv_text(6, 20, &FONT_XS, t, C_GRAY);
    cv_text(6, 36, &FONT_XS, "HOME: PARTS  PRESET: HOLD  PLAY: AGAIN", C_DIM);
    cv_blit(0, 188);
}

static void draw_parts(void)
{
    char t[12];
    uint32_t k;
    cv_begin(240, 44, C_BLACK);
    cv_text(6, 2, &FONT_B, "CYCLES A FRAME", C_WHITE);
    cv_text(6, 28, &FONT_XS, "ONE VOICE", C_GRAY);
    cv_blit(0, 0);
    for (k = 0; k < GATE_PARTS; k++) {
        cv_begin(240, 24, C_BLACK);
        cv_text(6, 4, &FONT_XS, PART_NAME[k], C_WHITE);
        num(t, parts[k]);
        cv_text(120, 4, &FONT_B, parts[k] ? t : "-", C_WHITE);
        cv_blit(0, 44 + k * 24);
    }
    cv_begin(240, 28, C_BLACK);
    cv_text(6, 8, &FONT_XS, "HOME: THE TABLE", C_DIM);
    cv_blit(0, 212);
}
static void draw(void)
{
    if (ui.page) draw_parts();
    else draw_table();
}

void app_ui_init(void)
{
    lcd_fill(0, 0, 240, 240, C_BLACK);
    table_again();
}

static void input(void)
{
    uint32_t btn = plat_buttons(), down = btn & ~ui.btn;
    int32_t e = plat_enc(EN_PRESET), i;
    ui.btn = btn;
    for (i = 0; i < NE; i++)
        if (i != EN_PRESET) (void)plat_enc(i);
    if (down >> B_PLAY & 1u) table_again();
    if (down >> B_HOME & 1u) { ui.page ^= 1u; ui.redraw = 1; }
    if (e) {
        ui.pick = ui.held ? (uint32_t)((int32_t)(ui.pick + CELLS) + e % (int32_t)CELLS) % CELLS : 0u;
        ui.held = 1;
        ui.page = 0;
        ui.at = NONE;
        start(ui.pick);
    }
    plat_glow(1);
    plat_leds(btn, 0);
}
void app_input_only(void) { input(); }

void app_frame(void)
{
    uint32_t now = plat_ms();
    input();
    if (want < CELLS) {
        uint32_t gone = now - ui.since;
        if (!ui.measuring && gone >= SETTLE_MS) {
            m_reset = 1;
            ui.measuring = 1;
        } else if (!ui.held && ui.measuring && gone >= SETTLE_MS + MEASURE_MS) {
            cell_t *c = &cells[ui.at];
            c->avg = (uint16_t)mean(m_sum);
            c->peak = (uint16_t)permille(m_peak);
            c->over = m_over != 0u;
            c->done = 1;
            ui.at++;
            start(ui.at);
        } else if (ui.held && ui.measuring && now - ui.shown >= 500u) {
            ui.redraw = 1;
        }
    }
    else if (want < NONE && now - ui.since >= PART_MS) {
        ui.at++;
        start(ui.at);
    }
    if (ui.redraw) {
        ui.redraw = 0;
        ui.shown = now;
        draw();
    }
}

#ifdef PLAT_HOST
int app_expect(const char *what, int *got)
{
    if (!strcmp(what, "cells")) {        /* how many cases are measured */
        uint32_t i;
        for (*got = 0, i = 0; i < CELLS; i++) *got += cells[i].done;
    } else if (!strcmp(what, "over")) {
        uint32_t i;
        for (*got = 0, i = 0; i < CELLS; i++) *got += cells[i].over;
    } else if (!strcmp(what, "parts")) {
        uint32_t i;
        for (*got = 0, i = 0; i < GATE_PARTS; i++) *got += parts[i] != 0u;
    } else if (!strcmp(what, "case"))
        *got = (int)want;
    else
        return 0;
    return 1;
}
#endif
