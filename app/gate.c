/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
/* See gate.h: the voice and the two cores' shares */
#include "gate.h"
#include "plat.h"


OX_INLINE void control(gvoice_t *v, const grow_t *r, float l, ox_osc_par_t *p, ox_filter_par_t *f)
{
    p->inc1 = 9.97732426e-3f * ox_exp2f((v->note - 69.0f + 0.1f * l) * (1.0f / 12.0f));      /* 440 / 44100 */
    p->inc2 = 9.97732426e-3f * ox_exp2f((v->note - 61.93f - 0.1f * l) * (1.0f / 12.0f));
    p->pw1 = p->pw2 = 0.7f + 0.2f * l;
    p->xmod = r->cross ? 0.5f + 0.4f * l : 0.0f;
    f->cut_hz = 440.0f * ox_exp2f(1.5f + 2.5f * l);
    ox_filter_coef(f);
}
OX_INLINE void fixed(const grow_t *r, ox_osc_par_t *p, ox_filter_par_t *f)
{
    p->jitter = 0.1f;
    p->mix1 = p->mix2 = 0.8f;
    p->ring = r->cross ? 0.4f : 0.0f;
    p->noise = r->cross ? 0.1f : 0.0f;
    p->wave1 = p->wave2 = r->wave;
    p->sync = r->cross;
    f->reso = 0.7f;
    f->mode = 0.3f;
    f->bright = 0.93f;
    f->four = r->four;
    f->bp = f->push = f->xpander = f->xmode = 0;
}
OX_INLINE void amp(gvoice_t *v, float l, const float *buf, float *lr)
{
    float e = v->env;
    const float to = e + (0.6f + 0.3f * l - e) * 0.05f, de = (to - e) * (1.0f / OX_CTL), pr = v->pan, pl = 1.0f - pr;
    int32_t i;
    v->env = to;
    for (i = 0; i < OX_CTL; i++) {
        const float x = buf[i] * (e += de);
        lr[2 * i] += x * pl;
        lr[2 * i + 1] += x * pr;
    }
}

static void gate_voice(gvoice_t *v, const grow_t *r, float lfo, float *lr, uint32_t n)
{
    ox_osc_par_t p;
    ox_filter_par_t f;
    float buf[OX_CTL];
    uint32_t pos;
    fixed(r, &p, &f);
    for (pos = 0; pos < n; pos += OX_CTL) {
        float l = lfo + (float)pos * 2.0e-4f;
        l = 4.0f * ox_absf(l - (float)(int32_t)l - 0.5f) - 1.0f;
        control(v, r, l, &p, &f);
        ox_osc_render(&v->osc, &p, buf);
        ox_filter_render(&v->flt, &f, buf);
        amp(v, l, buf, lr + 2u * pos);
    }
}

static void gate_run_part(gvoice_t *v, uint32_t part, float *buf)
{
    grow_t r;
    ox_osc_par_t p;
    ox_filter_par_t f;
    uint32_t k, i;
    r.wave = part == 2u ? OX_SAW | OX_PULSE : OX_SAW;
    r.cross = part == 2u;
    r.four = part == 4u;
    r.low = 48.0f;
    fixed(&r, &p, &f);
    control(v, &r, 0.1f, &p, &f);
    for (k = 0; k < GATE_PART_BLOCKS; k++) {
        switch (part) {
        case 0: control(v, &r, 0.01f * (float)k, &p, &f); buf[k & 15u] = p.inc1 + f.g; break;
        case 1: case 2: ox_osc_render(&v->osc, &p, buf); break;
        case 3: case 4: ox_filter_render(&v->flt, &f, buf); break;
        case 5: amp(v, 0.1f, buf, buf + OX_CTL); break;
        default:                        /* 16 divides, each waiting for the last */
            for (i = 0; i < OX_CTL; i++)
                buf[0] = 1.5f / (buf[0] + 0.5f);
            break;
        }
    }
}

#define LATEST (GATE_BUDGET - GATE_BUDGET / 8u)  /* no voice is begun after this */

static gvoice_t gv[GATE_NV] PLAT_POOL;
static float half[2][512] PLAT_POOL;     /* each core's own mix */

static struct {
    uint32_t row, n, t0;
    float lfo;
    volatile uint32_t c1, over;
} job;

static const grow_t ROW[GATE_ROWS] = {
    {OX_SAW, 0, 0, 36.0f},              /* SAW 2P: a saw each, 2-pole */
    {OX_SAW, 0, 1, 36.0f},              /* SAW 4P */
    {OX_SAW | OX_PULSE, 1, 0, 36.0f},   /* FULL 2P: saw + pulse each, sync, cross-mod, ring, noise */
    {OX_SAW | OX_PULSE, 1, 1, 36.0f},   /* FULL 4P */
    {OX_SAW | OX_PULSE, 1, 1, 60.0f},   /* HIGH 4P: two octaves up (more edges) */
};

void gate_init(void) { ox_osc_init(); }

/* every second voice from first, into out */
static void share(uint32_t first, uint32_t nv, float *out)
{
    uint32_t v, i;
    for (i = 0; i < 2u * job.n; i++)
        out[i] = 0.0f;
    for (v = first; v < nv; v += 2u) {
        const float lfo = job.lfo + 0.07f * (float)v;
        if (plat_ticks24() - job.t0 > LATEST) {
            job.over = 1;
            return;
        }
        gate_voice(&gv[v], &ROW[job.row], lfo, out, job.n);
    }
}

static void second(uint32_t nv)          /* runs on the second core: the odd voices */
{
    uint32_t t = plat_ticks24();
    share(1u, nv, half[1]);
    job.c1 = plat_ticks24() - t;
}

static void voices_reset(float low)
{
    uint32_t i;
    for (i = 0; i < GATE_NV; i++) {
        ox_osc_reset(&gv[i].osc, 1234567u * (i + 1u));
        ox_filter_reset(&gv[i].flt);
        gv[i].env = 0.0f;
        gv[i].pan = i & 1u ? 0.7f : 0.3f;
        gv[i].note = low + 5.0f * (float)i - (i >= 6u ? 23.0f : 0.0f);
    }
}

void gate_render(uint32_t row, uint32_t nv, int start, float *lr, uint32_t n, gate_time_t *t)
{
    static float lfo;
    uint32_t i, t1;
    int on2;
    if (start)
        voices_reset(ROW[row].low);
    job.t0 = plat_ticks24();
    job.row = row;
    job.n = n;
    job.lfo = lfo;
    job.over = 0;
    job.c1 = 0;
    lfo += (float)n * 1.1e-5f;           /* 0.5 Hz */
    if (lfo >= 1.0f) lfo -= 1.0f;
    on2 = plat_cpu2_on() && plat_cpu2_run(second, nv);
    share(0u, nv, half[0]);
    t1 = plat_ticks24();
    if (!on2 || plat_cpu2_wait() != 0)
        second(nv);
    t->wait = on2 ? plat_ticks24() - t1 : 0u;
    for (i = 0; i < 2u * n; i++)
        lr[i] = half[0][i] + half[1][i];
    t->total = plat_ticks24() - job.t0;
    t->c1 = job.c1;
    t->over = job.over;
}

uint32_t gate_part(uint32_t part)
{
    static float buf[3u * OX_CTL] PLAT_POOL;
    uint32_t t, i;
    voices_reset(48.0f);
    for (i = 0; i < 3u * OX_CTL; i++)
        buf[i] = i < OX_CTL ? 0.1f * (float)i - 0.8f : 0.0f;
    t = plat_ticks24();
    gate_run_part(&gv[0], part, buf);
    return plat_ticks24() - t;
}
