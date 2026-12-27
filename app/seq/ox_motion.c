/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
#include "ox_motion.h"

static uint32_t first(const ox_motion_t *m, uint32_t tick)      /* the first point at or after tick */
{
    uint32_t lo = 0, hi = m->n;
    while (lo < hi) { const uint32_t k = (lo + hi) >> 1; if (m->pt[k].tick < tick) lo = k + 1u; else hi = k; }
    return lo;
}
static int hand_of(const ox_motion_t *m, uint32_t id)           /* -1: nobody has it */
{
    uint32_t k;
    for (k = 0; k < OX_MO_HANDS; k++) if (m->hand[k].used && m->hand[k].id == id) return (int)k;
    return -1;
}
static void put(ox_motion_t *m, uint32_t tick, uint32_t id, uint32_t val)       /* one a tick and knob; full: not written */
{
    uint32_t i = first(m, tick), k;
    for (; i < m->n && m->pt[i].tick == tick; i++)
        if (m->pt[i].id == id) { m->pt[i].val = (uint16_t)val; m->ver++; return; }
    if (m->n >= OX_MO_N) return;
    for (k = m->n; k > i; k--) m->pt[k] = m->pt[k - 1u];
    m->pt[i].tick = (uint16_t)tick; m->pt[i].val = (uint16_t)val; m->pt[i].id = (uint8_t)id; m->pt[i].spare = 0;
    m->n++;
    m->ver++;
}
static void erase(ox_motion_t *m, uint32_t tick, uint32_t id)
{
    uint32_t i = first(m, tick);
    while (i < m->n && m->pt[i].tick == tick && m->pt[i].id != id) i++;
    if (i >= m->n || m->pt[i].tick != tick) return;
    for (; i + 1u < m->n; i++) m->pt[i] = m->pt[i + 1u];
    m->n--;
    m->ver++;
}

void ox_motion_init(ox_motion_t *m)
{
    uint32_t i;
    for (i = 0; i < OX_MO_IDS; i++) { m->to[i] = m->was[i] = m->now[i] = 0; m->turned[i] = m->moved[i] = m->mute[i] = 0; }
    for (i = 0; i < OX_MO_HANDS; i++) m->hand[i].used = 0;
    m->any_in = m->any_out = 0;
    m->n = 0;
    m->ver = 0;
}
void ox_motion_turn(ox_motion_t *m, uint32_t id, uint32_t was, uint32_t to)
{
    if (id >= OX_MO_IDS) return;
    if (!m->turned[id]) m->was[id] = (uint16_t)was;
    m->to[id] = (uint16_t)to;
    m->turned[id] = 1;                      /* (one core has both sides: it is seen after the values) */
    m->any_in = 1;
}
void ox_motion_take(ox_motion_t *m, uint32_t tick, int rec)
{
    uint32_t id, k, i;
    int h;
    if (!m->any_in) return;
    m->any_in = 0;
    for (id = 0; id < OX_MO_IDS; id++) {
        if (!m->turned[id]) continue;
        m->turned[id] = 0;
        if (!rec) continue;
        h = hand_of(m, id);
        if (h < 0) {                        /* a new one: a free hand, else the one still for longest */
            for (k = 0, h = 0; k < OX_MO_HANDS; k++) {
                if (!m->hand[k].used) { h = (int)k; break; }
                if (m->hand[k].idle > m->hand[h].idle) h = (int)k;
            }
            m->hand[h].used = 1;
            m->hand[h].id = (uint8_t)id;
            m->hand[h].since = OX_MO_GAP;
            m->mute[id] = 0;
            for (i = 0; i < m->n && m->pt[i].id != id; i++) {}
            if (i == m->n && tick) put(m, 0, id, m->was[id]);
        }
        m->hand[h].val = m->to[id];
        m->hand[h].pend = 1;
        m->hand[h].idle = 0;
    }
}
void ox_motion_step(ox_motion_t *m, uint32_t tick)
{
    uint32_t k, i;
    for (k = 0; k < OX_MO_HANDS; k++) {
        if (!m->hand[k].used) continue;
        erase(m, tick, m->hand[k].id);
        if (m->hand[k].since < OX_MO_GAP) m->hand[k].since++;
        if (m->hand[k].pend && m->hand[k].since >= OX_MO_GAP) {
            put(m, tick, m->hand[k].id, m->hand[k].val);
            m->hand[k].pend = 0;
            m->hand[k].since = 0;
        } else if (++m->hand[k].idle >= OX_MO_HOLD) m->hand[k].used = 0;
    }
    if (!tick) for (i = 0; i < OX_MO_IDS; i++) m->mute[i] = 0;
    for (i = first(m, tick); i < m->n && m->pt[i].tick == tick; i++) {
        const uint32_t id = m->pt[i].id;
        if (m->mute[id] || hand_of(m, id) >= 0) continue;
        m->now[id] = m->pt[i].val;
        m->moved[id] = 1;
        m->any_out = 1;
    }
}
void ox_motion_end(ox_motion_t *m, uint32_t tick)
{
    uint32_t k;
    for (k = 0; k < OX_MO_HANDS; k++) {
        if (m->hand[k].used && m->hand[k].pend) put(m, tick, m->hand[k].id, m->hand[k].val);
        m->hand[k].used = m->hand[k].pend = 0;
    }
}
void ox_motion_clear(ox_motion_t *m)
{
    uint32_t k;
    for (k = 0; k < OX_MO_HANDS; k++) m->hand[k].used = m->hand[k].pend = 0;
    m->n = 0;
    m->ver++;
}
