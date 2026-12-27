/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
#include "ox_seq.h"

#define TRACK 0u                            /* of mv_seq's two (M-vance's UPPER) */

void ox_seq_init(ox_seq_t *q)
{
    static const uint8_t DEF[OX_SEQ_N] = {2, MV_SQQ_16, 0, MV_CKM_REC, 80, 1};
    uint32_t i;
    for (i = 0; i < OX_SEQ_N; i++) q->set[i] = DEF[i];
    for (i = 0; i < MV_SQ_N; i++) q->sq[i] = MV_SQ_DEF[i];
    for (i = 0; i < 4u; i++) q->key[i] = 0;
    q->run = q->arm = q->clear = q->restart = q->live = q->counting = q->ext = q->armed = q->lost = 0;
    q->pulse = q->count_at = q->at = q->n = q->nearly = 0;
    mv_seq_init(&q->s);
    ox_motion_init(&q->mo);
    mv_click_init(&q->click, 44100u);
}

void ox_seq_play(ox_seq_t *q, int on)
{
    q->ext = 0;
    if (!on) q->arm = 0;
    q->run = (uint8_t)(on != 0);
}
void ox_seq_arm(ox_seq_t *q, int on) { q->arm = (uint8_t)(on != 0); }
void ox_seq_ext(ox_seq_t *q, int on)
{
    ox_seq_play(q, on);
    q->pulse = 0;
    q->ext = q->restart = (uint8_t)(on != 0);
}
void ox_seq_pulse(ox_seq_t *q) { if (q->ext) q->pulse++; }

static void emit(void *ctx, uint32_t part, uint32_t note, uint32_t vel)
{
    ox_seq_t *q = (ox_seq_t *)ctx;
    if (part != TRACK || vel & MV_SEQ_PT) return;       /* (a point: nothing here plays them yet) */
    if (q->n == OX_SEQ_EVS) { q->lost = 1; return; }
    q->ev[q->n].at = (uint16_t)q->at;
    q->ev[q->n].note = (uint8_t)note;
    q->ev[q->n++].vel = (uint8_t)vel;
}

int ox_seq_key(ox_seq_t *q, uint32_t note, uint32_t vel)
{
    const uint32_t bit = 1u << (note & 31u);
    uint32_t *const took = &q->key[note >> 5 & 3u], i;
    if (!vel && (*took & bit)) { *took &= ~bit; return 1; }
    if (q->counting) {
        for (i = 0; i < q->nearly && q->early[i].note != note; i++) {}
        if (!vel && i < q->nearly) q->early[i] = q->early[--q->nearly];
        else if (vel && q->counting == 1u && q->count_at >= q->s.beat / 4u * 3u && q->nearly < 8u) {
            q->early[q->nearly].note = (uint8_t)note;
            q->early[q->nearly++].vel = (uint8_t)vel;
        }
        return 0;
    }
    if (!q->live) return 0;
    if (q->armed) { mv_seq_key(&q->s, q->sq, TRACK, note, vel); return 0; }
    if (!vel || !mv_seq_xpose_on(&q->s, q->sq, TRACK)) return 0;
    mv_seq_transpose(&q->s, TRACK, note);
    *took |= bit;
    return 1;
}

static uint32_t last_tick(const mv_seq_track_t *t) { return (t->tick ? t->tick : t->len ? t->len : 1u) - 1u; }     /* the one played last */
static void piece(ox_seq_t *q, uint32_t beat, uint32_t n)
{
    const uint32_t level = q->set[OX_SEQ_LEVEL];
    const mv_seq_track_t *const t = &q->s.t[TRACK];
    uint32_t run = q->run, arm, t0, i;
    /* the count-in: a bar of clicks before a recording that starts from stopped, by hand */
    if (!run) q->counting = 0;
    else if (!q->live && !q->counting && q->set[OX_SEQ_COUNT] && !q->ext && q->arm) {
        q->counting = MV_CK_BEATS;
        q->count_at = q->nearly = 0;
        mv_click_hit(&q->click, 1, level, q->at);
    } else if (q->counting) {
        q->count_at += n;
        if (q->count_at >= beat) {
            q->count_at -= beat;
            if (--q->counting) mv_click_hit(&q->click, 0, level, q->at);
        }
        if (!q->arm) q->counting = 0;       /* REC off in it: it plays */
    }
    if (q->counting) run = 0;
    arm = run && q->arm;
    if (run != q->live || (run && q->restart)) {
        if (q->armed) ox_motion_end(&q->mo, last_tick(t));
        if (q->live) mv_seq_stop(&q->s, q->sq, emit, q);
        if (run) mv_seq_start(&q->s);
        q->live = (uint8_t)run;
        q->restart = q->armed = 0;
    }
    if (q->clear) { mv_seq_clear(&q->s, TRACK, MV_SQC_ALL, emit, q); ox_motion_clear(&q->mo); q->clear = 0; }
    if (q->armed && !arm) { mv_seq_disarm(&q->s, TRACK); ox_motion_end(&q->mo, last_tick(t)); }
    ox_motion_take(&q->mo, t->tick, (int)arm);
    q->armed = (uint8_t)arm;
    /* after a MIDI START: beat 1 is its first clock, and no tick runs past a clock that has not come */
    t0 = q->s.ticks;
    if (run && !(q->ext && !q->pulse))
        mv_seq_tick(&q->s, q->sq, n, beat, q->ext ? (q->pulse - 1u) * 4u : ~0u, emit, q);
    if (run && t->len) for (i = q->s.ticks - t0; i; i--) ox_motion_step(&q->mo, ((uint32_t)t->tick + t->len - i) % t->len);
    if (arm) for (i = 0; i < q->nearly; i++) mv_seq_key(&q->s, q->sq, TRACK, q->early[i].note, q->early[i].vel);
    if (run) q->nearly = 0;
    if (run && (q->set[OX_SEQ_CLICK] == MV_CKM_ON || (q->set[OX_SEQ_CLICK] == MV_CKM_REC && arm))) {
        const uint32_t b = (t0 + MV_SEQ_PPQN - 1u) / MV_SEQ_PPQN;
        if (b * MV_SEQ_PPQN < q->s.ticks) mv_click_hit(&q->click, b % MV_CK_BEATS == 0u, level, q->at);
    }
}

uint32_t ox_seq_ahead(ox_seq_t *q, uint32_t beat, uint32_t n)
{
    q->sq[MV_SQ_LENUP] = q->set[OX_SEQ_LENGTH];
    q->sq[MV_SQ_QUANT] = q->set[OX_SEQ_QUANT];
    q->sq[MV_SQ_XPOSE] = q->set[OX_SEQ_XPOSE] ? MV_SQX_UP : MV_SQX_OFF;
    q->n = 0;
    q->lost = 0;
    if (!q->run && !q->live && !q->clear) return 0;
    q->s.beat = beat;
    for (q->at = 0; q->at < n; q->at += OX_SEQ_PIECE) piece(q, beat, OX_SEQ_PIECE);
    return q->n;
}

void ox_seq_click(ox_seq_t *q, float *lr, uint32_t n)
{
    int32_t out[2u * OX_SEQ_PIECE];
    uint32_t i, k;
    for (k = 0; k < n && mv_click_ringing(&q->click); k += OX_SEQ_PIECE, lr += 2u * OX_SEQ_PIECE) {
        if (q->click.at >= OX_SEQ_PIECE) { q->click.at = (uint16_t)(q->click.at - OX_SEQ_PIECE); continue; }     /* (it begins further on) */
        for (i = 0; i < 2u * OX_SEQ_PIECE; i++) out[i] = 0;
        mv_click_add(&q->click, out, OX_SEQ_PIECE);
        for (i = 0; i < 2u * OX_SEQ_PIECE; i++) {
            const float x = lr[i] + (float)out[i] * (1.0f / 32768.0f);
            lr[i] = x > 1.0f ? 1.0f : x < -1.0f ? -1.0f : x;
        }
    }
}
