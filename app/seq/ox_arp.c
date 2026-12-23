/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
#include "ox_arp.h"

static void keys_none(ox_arp_t *q) { uint32_t i; for (i = 0; i < 4u; i++) q->key[i] = 0; }

void ox_arp_init(ox_arp_t *q)
{
    uint32_t i;
    for (i = 0; i < MV_ARP_N; i++) q->set[i] = MV_ARP_DEF[i];
    q->live = 0;
    q->n = 0;
    keys_none(q);
    mv_arp_init(&q->a);
}

static void put(ox_arp_t *q, const uint16_t *ev, uint32_t ne, uint32_t at)
{
    uint32_t i;
    for (i = 0; i < ne; i++) {
        q->ev[q->n].at = (uint16_t)at;
        q->ev[q->n].note = (uint8_t)(ev[i] >> 7 & 127u);
        q->ev[q->n++].vel = (uint8_t)(ev[i] >> 15 ? ev[i] & 127u : 0u);
    }
}

int ox_arp_switch(ox_arp_t *q)
{
    const uint8_t on = q->set[MV_ARP_ON] != 0u;
    uint16_t ev[MV_ARP_EVMAX];
    q->n = 0;
    if (on == q->live) return 0;
    q->live = on;
    keys_none(q);
    if (on) { mv_arp_init(&q->a); return 1; }
    put(q, ev, mv_arp_stop(&q->a, ev), 0);
    return 0;
}

int ox_arp_key(ox_arp_t *q, uint32_t note, int down)
{
    const uint32_t bit = 1u << (note & 31u);
    uint32_t *const has = &q->key[note >> 5 & 3u];
    if (!q->live) return 0;
    if (down) *has |= bit;
    else if (*has & bit) *has &= ~bit;
    else return 1;                          /* (down since before it came on: its note has ended) */
    mv_arp_key(&q->a, q->set, note, down);
    return 1;
}

void ox_arp_clear(ox_arp_t *q)
{
    uint16_t ev[MV_ARP_EVMAX];
    keys_none(q);
    mv_arp_stop(&q->a, ev);                 /* (their ends are not needed: every voice's comes) */
}

void ox_arp_restart(ox_arp_t *q) { if (q->live) mv_arp_restart(&q->a); }

uint32_t ox_arp_ahead(ox_arp_t *q, uint32_t beat, uint32_t n)
{
    uint16_t ev[MV_ARP_EVMAX];
    uint32_t i;
    q->n = 0;
    if (!q->live) return 0;
    /* a step begins its count at the tick it falls in: ticks of a frame, or each step would be late by what is left of one */
    for (i = 0; i < n && (q->a.nheld || q->a.note) && q->n + MV_ARP_EVMAX <= OX_ARP_EVS; i++)
        put(q, ev, mv_arp_tick(&q->a, q->set, 1u, beat, ev), i - i % OX_SEQ_PIECE);
    if (!i) mv_arp_tick(&q->a, q->set, n, beat, ev);    /* (nothing held: it sees HOLD's switch) */
    return q->n;
}
