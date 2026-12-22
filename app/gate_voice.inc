/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
/* The gate's voice, included twice (gate.h): GATE_FN(name) names it, OX_HOT places it */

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

OX_HOT void GATE_FN(gate_voice)(gvoice_t *v, const grow_t *r, float lfo, float *lr, uint32_t n)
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

OX_HOT void GATE_FN(gate_part)(gvoice_t *v, uint32_t part, float *buf)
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
