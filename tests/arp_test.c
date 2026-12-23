/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
/* app/seq/ox_arp: the modes, the steps against the tempo, HOLD, on and off, no note left hanging (sh tests/run_tests.sh) */
#include <stdio.h>
#include <string.h>
#include "ox_arp.h"

#define N 256u
#define BEAT 22050u
static int bad, checks;
#define OK(c, ...) do { checks++; if (!(c)) { bad++; printf("FAIL " __VA_ARGS__); printf("\n"); } } while (0)
static ox_arp_t q;
static uint32_t now, on_n, on_at[4096], on_note[4096], beat = BEAT;
static uint8_t sounds[128];                 /* as the voices have it */

static void take(uint32_t n)
{
    uint32_t i, last = 0;
    for (i = 0; i < n; i++) {
        const ox_seq_ev_t *e = &q.ev[i];
        OK(e->at >= last && e->at < N && e->at % OX_SEQ_PIECE == 0u, "event at %u after %u", e->at, last);
        last = e->at;
        if (e->vel) {
            OK(!sounds[e->note], "note %u begun twice", e->note);
            sounds[e->note] = 1;
            if (on_n < 4096u) { on_at[on_n] = now + e->at; on_note[on_n++] = e->note; }
        } else sounds[e->note] = 0;
    }
}
static uint32_t sounding(void) { uint32_t i, n = 0; for (i = 0; i < 128u; i++) n += sounds[i]; return n; }
static int top(void)                        /* the block's first, as app_render has it */
{
    const int on = ox_arp_switch(&q);
    if (on) memset(sounds, 0, sizeof sounds);
    take(q.n);
    return on;
}
static void block(void) { top(); take(ox_arp_ahead(&q, beat, N)); now += N; }
static void run(uint32_t frames) { const uint32_t end = now + frames; while (now < end) block(); }
static void start(uint32_t mode)
{
    ox_arp_init(&q);
    memset(sounds, 0, sizeof sounds);
    q.set[MV_ARP_ON] = 1; q.set[MV_ARP_MODE] = (uint8_t)mode;
    OK(top() == 1, "coming on ends the voices");
    now = on_n = 0;
}

int main(void)
{
    static const uint8_t GCE[3] = {67, 60, 64};
    static const struct { uint8_t mode, want[6]; } M[] = {
        {MV_AM_UP, {60, 64, 67, 60, 64, 67}}, {MV_AM_DN, {67, 64, 60, 67, 64, 60}}, {MV_AM_UPDN, {60, 64, 67, 64, 60, 64}},
        {MV_AM_UP8, {60, 64, 67, 72, 60, 64}}, {MV_AM_CONV, {60, 67, 64, 60, 67, 64}}, {MV_AM_REPEAT, {64, 64, 64, 64, 64, 64}},
    };
    uint32_t i, k, r = 12345u;
    /* off: it takes nothing */
    ox_arp_init(&q);
    OK(!top() && !ox_arp_key(&q, 60, 1) && !ox_arp_ahead(&q, BEAT, N), "off: the keys are the voices'");
    for (k = 0; k < sizeof M / sizeof M[0]; k++) {
        start(M[k].mode);
        for (i = 0; i < 3u; i++) OK(ox_arp_key(&q, GCE[i], 1) == 1, "on: the key is its own");
        run(BEAT * 2u);
        for (i = 0; i < 6u; i++) OK(on_n > i && on_note[i] == M[k].want[i], "mode %u step %u: %u", M[k].mode, i, on_note[i]);
    }
    /* the steps keep to the tempo: 1/16 for 256 beats, at a tempo whose step is no whole piece; the last where the sequencer's grid has it */
    beat = 21347u;
    start(MV_AM_UP);
    ox_arp_key(&q, 60, 1);
    run(beat * 256u);
    OK(on_at[0] == 0u, "the first key at once");
    OK(on_n >= 1024u, "%u steps in 256 beats", on_n);
    OK(on_at[1020] + OX_SEQ_PIECE + 1024u > beat * 255u && on_at[1020] <= beat * 255u + OX_SEQ_PIECE, "step 1020 at %u, beat 255 at %u", on_at[1020], beat * 255u);
    beat = BEAT;
    /* a key down since before it came on: its end is nobody's, and does not count */
    start(MV_AM_UP);
    q.set[MV_ARP_HOLD] = 1;
    ox_arp_key(&q, 50, 1);
    OK(ox_arp_key(&q, 40, 0) == 1, "an old key's end does not reach the voices");
    ox_arp_key(&q, 53, 1);
    OK(q.a.nheld == 2u && q.a.phys == 2u, "and the next key adds to the chord: %u", q.a.nheld);
    /* HOLD: on with the keys up; off: it ends */
    ox_arp_key(&q, 50, 0); ox_arp_key(&q, 53, 0);
    on_n = 0; run(BEAT);
    OK(on_n >= 4u && ox_arp_busy(&q), "HOLD: %u", on_n);
    q.set[MV_ARP_HOLD] = 0; run(N);
    OK(!ox_arp_busy(&q) && !sounding(), "HOLD off: silent");
    /* step 1 again on a restart */
    start(MV_AM_UP);
    for (i = 0; i < 3u; i++) ox_arp_key(&q, GCE[i], 1);
    run(BEAT / 4u + N);
    on_n = 0; ox_arp_restart(&q); k = now; block();
    OK(on_n == 1u && on_note[0] == 60u && on_at[0] == k, "a restart plays step 1 at once");
    /* all notes off, with keys still down */
    ox_arp_clear(&q); memset(sounds, 0, sizeof sounds); on_n = 0;
    run(BEAT);
    OK(!on_n && ox_arp_key(&q, 60, 0) == 1 && !ox_arp_busy(&q), "all notes off: nothing plays on");
    /* anything at all, for ten minutes: every note that began ends */
    start(MV_AM_UP);
    for (i = 0; i < 100000u; i++) {
        r = r * 1103515245u + 12345u;
        k = r >> 16 & 1023u;
        if (k < 60u) { const uint32_t n = 24u + (r >> 8 & 63u) % 100u; if (!ox_arp_key(&q, n, 1)) {} }
        else if (k < 120u) ox_arp_key(&q, 24u + (r >> 8 & 63u) % 100u, 0);
        else if (k < 140u) { const uint32_t s = MV_ARP_MODE + (r >> 8 & 7u); q.set[s] = (uint8_t)(MV_ARP_MIN[s] + (r >> 11 & 127u) % (MV_ARP_MAX[s] - MV_ARP_MIN[s] + 1u)); }
        else if (k < 143u) q.set[MV_ARP_ON] ^= 1u;
        else if (k < 145u) ox_arp_restart(&q);
        else if (k < 150u) beat = 4000u + (r >> 4 & 0x7FFFu);
        if (on_n > 4000u) on_n = 0;
        block();
        OK(q.n + 1u < OX_ARP_EVS && sounding() <= 4u && (q.live || !sounding()), "%u events, %u sounding", q.n, sounding());
    }
    q.set[MV_ARP_ON] = 0; block();
    OK(!sounding() && !q.live, "off: silent");
    printf("arp_test: %d checks, %s\n", checks, bad ? "FAILED" : "ok");
    return bad != 0;
}
