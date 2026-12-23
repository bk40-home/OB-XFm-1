/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
/* The banks (app/patch/ox_prog) on a flash in RAM: random saves against a plain copy, with the power cut at every step of a
 * save, and what an FM-1 with another firmware's data gives (sh tests/run_tests.sh) */
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ox_prog.h"

static int bad;
#define CHECK(x) do { if (!(x)) { printf("prog_test: line %d: %s\n", __LINE__, #x); bad++; } } while (0)
static uint8_t flash[OX_PROG_BYTES];
static ox_prog_map_t saved;
static int have;
static long left = -1;                      /* flash steps until the power goes; -1: it stays */
static jmp_buf dark;
static long steps, erases;
static void step(void) { steps++; if (left >= 0 && left-- == 0) longjmp(dark, 1); }

static const uint8_t *at(uint32_t off) { return flash + off; }
static int erase(uint32_t off)
{
    if (off % OX_SECTOR || off >= sizeof flash) return -1;
    erases++;
    memset(flash + off, rand() & 1 ? 0xFF : 0x5A, OX_SECTOR / 2);       /* (cut half way: anything) */
    step();
    memset(flash + off, 0xFF, OX_SECTOR);
    return 0;
}
static int wr(uint32_t off, const uint8_t *s, uint32_t n)
{
    if (off + n > sizeof flash) return -1;
    for (uint32_t i = 0; i < n; i++) {
        if (i % 50 == 0) step();
        flash[off + i] &= s[i];
    }
    return 0;
}
static int mload(ox_prog_map_t *m) { if (!have) return -1; *m = saved; return 0; }
static int msave(const ox_prog_map_t *m) { step(); saved = *m; have = 1; step(); return 0; }
static const ox_prog_io_t IO = {at, erase, wr, mload, msave};

static uint8_t want[OX_USER_BANKS][OX_SLOTS][OX_REC_SIZE];
static int matches(const ox_prog_t *g)      /* every user slot is what it should be */
{
    for (uint32_t b = 0; b < OX_USER_BANKS; b++)
        for (uint32_t s = 0; s < OX_SLOTS; s++) {
            const uint8_t *r = ox_prog_rec(g, OX_FACTORY_BANKS + b, s);
            if (want[b][s][0] ? !r || memcmp(r, want[b][s], OX_REC_SIZE) : r != 0) return 0;
        }
    return 1;
}

int main(void)
{
    static ox_prog_t g;
    ox_patch_t p;
    uint32_t b, s;
    char n[OX_NAME_LEN + 1];
    static long cuts;                       /* (static: kept over the longjmp) */
    static int t;
    srand(5);
    for (uint32_t i = 0; i < sizeof flash; i++) flash[i] = (uint8_t)rand();     /* another firmware's */
    ox_prog_init(&g, &IO);
    CHECK(matches(&g));
    CHECK(ox_prog_get(&g, OX_FACTORY_BANKS, 0, &p) == -1 && !strcmp(p.name, "Init"));
    CHECK(ox_prog_save(&g, 0, 0, &p) == OX_PROG_RANGE && ox_prog_save(&g, OX_BANKS, 0, &p) == OX_PROG_RANGE);
    CHECK(ox_prog_free(&g, &b, &s) == 0 && b == OX_FACTORY_BANKS && s == 0);

    for (t = 0; t < 700; t++) {
        const uint32_t ub = (uint32_t)rand() % OX_USER_BANKS, us = t % 3 ? (uint32_t)rand() % OX_SLOTS : (uint32_t)rand() % 4u;
        volatile int cut = 0;
        ox_factory_get(&p, rand() % OX_FACTORY_N);
        left = t % 2 ? rand() % (t % 4 == 1 ? 6 : 480) : -1;  /* (a save where it is: 6 steps; a bank: 480) */
        if (setjmp(dark)) cut = 1;
        else CHECK(ox_prog_save(&g, OX_FACTORY_BANKS + ub, us, &p) == 0);
        left = -1;
        if (cut) {                          /* power on again: the old patch, or the new one whole */
            uint8_t rec[OX_REC_SIZE], old[OX_REC_SIZE];
            cuts++;
            ox_prog_init(&g, &IO);
            if (!matches(&g)) {
                memcpy(old, want[ub][us], sizeof old);
                ox_patch_pack(rec, &p);
                memcpy(want[ub][us], rec, sizeof rec);
                CHECK(matches(&g));
                if (bad) memcpy(want[ub][us], old, sizeof old);
            }
        } else ox_patch_pack(want[ub][us], &p);
        if (t % 20 == 0) { ox_prog_init(&g, &IO); CHECK(matches(&g)); }
    }
    CHECK(matches(&g));
    CHECK(cuts > 100);

    erases = 0;                             /* a new slot of a bank in use: no erase, so the sound plays on */
    have = 0;
    memset(want, 0, sizeof want);
    ox_prog_init(&g, &IO);
    ox_factory_get(&p, 3);
    CHECK(ox_prog_save(&g, OX_FACTORY_BANKS + 1u, 5, &p) == 0 && erases == 5);
    CHECK(ox_prog_save(&g, OX_FACTORY_BANKS + 1u, 6, &p) == 0 && erases == 5);
    CHECK(ox_prog_save(&g, OX_FACTORY_BANKS + 1u, 6, &p) == 0 && erases == 10);
    CHECK(ox_prog_name(&g, OX_FACTORY_BANKS + 1u, 6, n) == 0 && !strcmp(n, p.name));
    CHECK(ox_prog_name(&g, OX_FACTORY_BANKS + 1u, 7, n) == -1 && !n[0]);

    b = 0; s = 0;                           /* the walk: the 620, the two user patches, round */
    ox_prog_next(&g, &b, &s, 619);
    CHECK(b == 4 && s == ox_prog_slots(4) - 1u);
    ox_prog_next(&g, &b, &s, 1);
    CHECK(b == OX_FACTORY_BANKS + 1u && s == 5);
    ox_prog_next(&g, &b, &s, 2);
    CHECK(b == 0 && s == 0);
    ox_prog_next(&g, &b, &s, -1);
    CHECK(b == OX_FACTORY_BANKS + 1u && s == 6);
    if (!bad) printf("prog_test: 700 saves, the power cut in %ld of them: ok\n", cuts);
    return bad != 0;
}
