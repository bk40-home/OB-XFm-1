/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
/* The page table and the values' text (app/ui/ox_pages), and the clock (app/dsp/ox_clock). --dump: every value's text at five
 * places, for tools/compare/check_text.py against the plugin's own */
#include <stdio.h>
#include <string.h>
#include "ox_clock.h"
#include "ox_factory.h"
#include "ox_pages.h"

static int bad;
#define CHECK(x) do { if (!(x)) { printf("pages_test: line %d: %s\n", __LINE__, #x); bad++; } } while (0)
static int says(ox_patch_t *p, uint32_t id, unsigned q, const char *want)
{
    char b[OX_TEXT];
    p->q[id] = (uint16_t)q;
    ox_text(b, p, id);
    if (strcmp(b, want)) printf("pages_test: %s at %u says %s, not %s\n", ox_name[id], q, b, want);
    return !strcmp(b, want);
}

static float clock_at(ox_clock_t *c, uint32_t *t, float bpm, unsigned n, unsigned jitter)
{
    for (unsigned i = 0; i < n; i++) {
        *t += (uint32_t)(24e6f * 60.0f / bpm / 24.0f);
        ox_clock_tick(c, *t + (i * 7919u) % (jitter + 1u));
    }
    return ox_clock_bpm(c, *t);
}

int main(int argc, char **argv)
{
    static int seen[OX_NPARAM];
    ox_patch_t p;
    ox_clock_t c;
    char b[64];
    uint32_t t = 4000000000u;               /* (the times wrap on the way) */
    float x;
    int n = 0, last = 0;
    if (argc > 1 && !strcmp(argv[1], "--dump")) {
        for (uint32_t id = 0; id < OX_NPARAM; id++)
            for (unsigned k = 0; k <= 4; k++) {
                ox_patch_init(&p);
                p.q[id] = (uint16_t)(ox_param[id].steps * k / 4u);
                ox_text(b, &p, id);
                printf("%s\t%.6f\t%s\n", ox_param[id].id, (double)p.q[id] / ox_param[id].steps, b);
            }
        return 0;
    }
    for (int i = 0; i < OX_NPAGES; i++) {
        CHECK(ox_page[i].title && ox_page[i].section >= last && ox_page[i].section < OX_NSECTIONS);
        last = ox_page[i].section;
        for (int k = 0; k < 4; k++)
            if (ox_page[i].id[k] != OX_NONE) { seen[ox_page[i].id[k]]++; n++; }
    }
    for (int i = 0; i < OX_NPARAM; i++) {
        CHECK(seen[i] == (i != OX_P_HQ_MODE));                  /* each on one page, HQ on none */
        CHECK(ox_label[i] && strlen(ox_label[i]) <= 9 && ox_name[i] && strlen(ox_name[i]) <= 24);
        for (int k = 0; k < i; k++) CHECK(strcmp(ox_name[i], ox_name[k]));
        if (i != OX_P_HQ_MODE) CHECK(ox_nth(ox_place((uint32_t)i)) == i);
    }
    CHECK(ox_nth(n) == -1 && ox_nth(-1) == -1 && ox_place(OX_P_HQ_MODE) == -1);
    ox_patch_init(&p);
    for (uint32_t id = 0; id < OX_NPARAM; id++)                 /* every value there is fits */
        for (uint32_t q = 0; q <= ox_param[id].steps; q++) {
            memset(b, 0x55, sizeof b);
            p.q[id] = (uint16_t)q;
            ox_text(b, &p, id);
            if (!memchr(b, 0, OX_TEXT) || !b[0] || b[OX_TEXT] != 0x55) { printf("pages_test: %s at %u: %s\n", ox_name[id], (unsigned)q, b); bad++; break; }
        }
    ox_patch_init(&p);
    CHECK(says(&p, OX_P_OSC1_PITCH, 2400, "0.00") && says(&p, OX_P_OSC2_PITCH, 3107, "+7.07") && says(&p, OX_P_OSC1_PITCH, 0, "-24.00"));
    CHECK(says(&p, OX_P_FILTER_CUTOFF, 1500, "440 HZ") && says(&p, OX_P_FILTER_CUTOFF, 4000, "33.49 KHZ"));
    CHECK(says(&p, OX_P_OSC1_MIX, 0, "-INF") && says(&p, OX_P_OSC1_MIX, 4000, "0.0 DB") && says(&p, OX_P_PAN_VOICE1, 2000, "CENTRE"));
    CHECK(says(&p, OX_P_AMP_ENV_ATTACK, 0, "4.0 MS") && says(&p, OX_P_AMP_ENV_RELEASE, 4000, "60.00 S"));
    CHECK(says(&p, OX_P_TRANSPOSE, 12, "-12") && says(&p, OX_P_POLYPHONY, 7, "8") && says(&p, OX_P_PITCH_BEND_UP, 200, "2"));
    p.q[OX_P_LFO1_TEMPO_SYNC] = 1;
    CHECK(says(&p, OX_P_LFO1_RATE, 2000, "1/4") && says(&p, OX_P_LFO1_RATE, 4000, "1/32 T"));
    ox_patch_init(&p);
    CHECK(ox_turn(&p, OX_P_OSC1_PITCH, 1, 0) && says(&p, OX_P_OSC1_PITCH, p.q[OX_P_OSC1_PITCH], "+1.00"));
    CHECK(ox_turn(&p, OX_P_OSC1_PITCH, -1, 1) && says(&p, OX_P_OSC1_PITCH, p.q[OX_P_OSC1_PITCH], "+0.99"));
    CHECK(ox_turn(&p, OX_P_UNISON, 5, 0) && p.q[OX_P_UNISON] == 1 && !ox_turn(&p, OX_P_UNISON, 1, 0));

    ox_clock_init(&c, 24000000u);
    CHECK(ox_clock_bpm(&c, t) == 0.0f);
    x = clock_at(&c, &t, 120.0f, 24, 0); CHECK(x == 0.0f);
    x = clock_at(&c, &t, 120.0f, 200, 12000); CHECK(x > 119.7f && x < 120.3f);      /* half a millisecond of jitter */
    x = clock_at(&c, &t, 93.5f, 60, 12000); CHECK(x > 93.2f && x < 93.8f);
    CHECK(ox_clock_bpm(&c, t + 13000000u) == 0.0f);
    x = clock_at(&c, &t, 174.0f, 30, 0); CHECK(x > 173.6f && x < 174.4f);
    if (!bad) printf("pages_test: %d knobs on %d pages: ok\n", n, OX_NPAGES);
    return bad != 0;
}
