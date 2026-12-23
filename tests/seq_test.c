/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
/* app/seq/ox_seq: count-in, recording, QUANT, the loop, TRANSPOSE, a MIDI clock, no note left hanging, the click (sh tests/run_tests.sh) */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "ox_seq.h"

#define N 256u
#define BEAT 22050u
static int bad, checks;
#define OK(c, ...) do { checks++; if (!(c)) { bad++; printf("FAIL " __VA_ARGS__); printf("\n"); } } while (0)
static ox_seq_t q;
static uint32_t now, on_at[64], on_note[64], on_n, held[4];
static float lr[2u * N], loud;

static void block(void)
{
    uint32_t i, last = 0;
    const uint32_t n = ox_seq_ahead(&q, BEAT, N);
    OK(!q.lost, "lost");
    for (i = 0; i < n; i++) {
        const uint32_t note = q.ev[i].note;
        OK(q.ev[i].at < N && q.ev[i].at % OX_SEQ_PIECE == 0u && q.ev[i].at >= last, "out of order");
        last = q.ev[i].at;
        if (q.ev[i].vel) {
            held[note >> 5] |= 1u << (note & 31u);
            if (on_n < 64u) { on_at[on_n] = now + q.ev[i].at; on_note[on_n++] = note; }
        } else held[note >> 5] &= ~(1u << (note & 31u));
    }
    memset(lr, 0, sizeof lr);
    ox_seq_click(&q, lr, N);
    for (i = 0, loud = 0; i < 2u * N; i++) if (fabsf(lr[i]) > loud) loud = fabsf(lr[i]);
    now += N;
}
static void to(uint32_t frame) { while (now < frame) block(); }
static int near_(uint32_t a, uint32_t b, uint32_t by) { return a + by >= b && a <= b + by; }
static int none_held(void) { return !(held[0] | held[1] | held[2] | held[3]); }
static void fresh(void) { ox_seq_init(&q); now = on_n = 0; memset(held, 0, sizeof held); }

int main(void)
{
    uint32_t i, start, clicks, p;
    float was;
    /* stopped: nothing */
    fresh();
    for (i = 0; i < 50u; i++) { block(); OK(!on_n && loud == 0.0f, "stopped, but something"); }
    OK(!ox_seq_key(&q, 60, 100), "a key taken while stopped");

    /* REC from stopped: four clicks, then bar 1. Two notes a little off, one just before bar 1; 1/16 QUANT */
    fresh();
    q.set[OX_SEQ_LENGTH] = 1;
    ox_seq_arm(&q, 1);
    q.run = 1;
    for (clicks = 0, was = 0; now < 4u * BEAT - 1500u;) { block(); if (loud > 0.05f && was < 0.001f) clicks++; was = loud; }
    OK(clicks == 4u && q.counting == 1u && !q.live, "the count-in: %u clicks", clicks);
    OK(!ox_seq_key(&q, 48, 90), "an early key does not sound");
    to(4u * BEAT + 2000u);
    OK(q.live && !q.counting, "it did not start");
    start = now - (now - 4u * BEAT);
    ox_seq_key(&q, 48, 0);
    to(start + BEAT + 900u);
    ox_seq_key(&q, 52, 80);
    to(start + BEAT + 6000u);
    ox_seq_key(&q, 52, 0);
    OK(on_n == 0u, "what was just played is played again in the same pass");
    to(start + 4u * BEAT + 100u);
    ox_seq_arm(&q, 0);
    to(start + 8u * BEAT - 3000u);
    OK(on_n == 2u && on_note[0] == 48u && on_note[1] == 52u, "the loop: %u notes", on_n);
    OK(near_(on_at[0], start + 4u * BEAT, 300u) && near_(on_at[1], start + 5u * BEAT, 300u), "off the grid: %u %u", on_at[0] - start, on_at[1] - start);
    OK(q.s.t[0].n == 4u, "%u events", q.s.t[0].n);

    /* TRANSPOSE: a key moves it from the next note, and does not sound; its key-up neither */
    q.set[OX_SEQ_XPOSE] = 1;
    block();
    OK(ox_seq_key(&q, 63, 100) && ox_seq_key(&q, 63, 0) && !ox_seq_key(&q, 63, 0), "the key was not taken");
    on_n = 0;
    to(start + 12u * BEAT - 3000u);
    OK(on_n == 2u && on_note[0] == 51u && on_note[1] == 55u, "transposed to %u %u", on_note[0], on_note[1]);
    /* STOP in a note: it ends */
    to(start + 13u * BEAT + 600u);
    OK(!none_held(), "no note there");
    ox_seq_play(&q, 0);
    block();
    OK(none_held() && !q.live, "left hanging");
    on_n = 0;
    ox_seq_play(&q, 1);
    start = now;
    block();
    OK(on_n == 1u && near_(on_at[0], start, 64u), "PLAY is not from bar 1, at once");
    q.clear = 1;
    block();
    OK(none_held() && !q.s.t[0].n, "CLEAR");

    /* a MIDI START: nothing before the first clock; then held to it, also when the clock is 2 % fast; STOP */
    fresh();
    q.set[OX_SEQ_COUNT] = 0;
    ox_seq_arm(&q, 1);
    q.run = 1;
    block();
    ox_seq_key(&q, 60, 100); block(); ox_seq_key(&q, 60, 0); block();
    ox_seq_play(&q, 0);
    block();
    ox_seq_ext(&q, 1);
    on_n = 0;
    for (i = 0; i < 20u; i++) block();
    OK(!on_n && q.live, "it did not wait for the clock");
    start = now;
    for (p = 0; p < 24u * 16u; p++) { to(start + (uint32_t)((float)p * (float)BEAT / 24.0f / 1.02f)); ox_seq_pulse(&q); }
    block();
    OK(q.s.ticks >= (p - 1u) * 4u && q.s.ticks <= (p - 1u) * 4u + 4u, "%u ticks at pulse %u", q.s.ticks, p);
    OK(on_n == 2u && near_(on_at[1], start + (uint32_t)(8.0f * (float)BEAT / 1.02f), 700u), "the second round at %u", on_at[1] - start);
    for (i = 0; i < 40u; i++) block();
    OK(q.s.ticks <= (p - 1u) * 4u + 4u, "it ran on without a clock");
    ox_seq_ext(&q, 0);
    block();
    OK(none_held() && !q.live, "STOP");

    /* full: 256 notes, and every one ends */
    fresh();
    q.set[OX_SEQ_COUNT] = 0; q.set[OX_SEQ_LENGTH] = 32; q.set[OX_SEQ_QUANT] = 0;
    ox_seq_arm(&q, 1);
    q.run = 1;
    for (i = 0; i < 300u; i++) { block(); ox_seq_key(&q, 30u + i % 60u, 100); block(); block(); ox_seq_key(&q, 30u + i % 60u, 0); }
    OK(q.s.t[0].n == MV_SEQ_NEV, "full at %u", q.s.t[0].n);
    ox_seq_play(&q, 0); block(); ox_seq_play(&q, 1);
    for (i = 0; i < 1100u; i++) block();
    ox_seq_play(&q, 0);
    block();
    OK(none_held(), "left hanging after 256");
    printf("seq_test: %d checks: %s\n", checks, bad ? "FAILED" : "ok");
    return bad != 0;
}
