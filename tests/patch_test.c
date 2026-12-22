/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
/* The record's own checks, on this computer (tests/run_tests.sh); no OB-Xf needed.
 *   patch_test          every factory patch unpacked, packed and unpacked again: the same bytes, the same patch
 *   patch_test --dump   every factory patch's q, one line each (tools/patch/check.py compares them with OB-Xf's files) */
#include <stdio.h>
#include <string.h>
#include "ox_patch.h"
#include "ox_factory.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static int same(const ox_patch_t *a, const ox_patch_t *b)
{
    return !memcmp(a->q, b->q, sizeof a->q) && !strcmp(a->name, b->name) && !memcmp(a->home, b->home, 4) &&
           a->flags == b->flags;
}

int main(int argc, char **argv)
{
    ox_patch_t p, r;
    uint8_t rec[OX_REC_SIZE];

    if (argc > 1 && !strcmp(argv[1], "--dump")) {
        for (int k = 0; k < OX_FACTORY_N; k++) {
            ox_factory_get(&p, k);
            printf("%s", p.name);
            for (int i = 0; i < OX_NPARAM; i++)
                printf("\t%u", (unsigned)p.q[i]);
            printf("\n");
        }
        return 0;
    }

    /* the table */
    int bits = 0;
    for (int i = 0; i < OX_NPARAM; i++) {
        int b = 0;
        while ((1u << b) <= ox_param[i].steps)
            b++;
        CHECK(b == ox_param[i].bits, "%s: %d bits for %u steps", ox_param[i].id, ox_param[i].bits, (unsigned)ox_param[i].steps);
        CHECK(ox_param[i].def <= ox_param[i].steps, "%s: default past the end", ox_param[i].id);
        bits += ox_param[i].bits;
    }
    CHECK(bits == OX_PARAM_BITS, "%d bits", bits);
    CHECK(OX_REC_USED == OX_OFF_PARAMS + (bits + 7) / 8, "OX_REC_USED %d", OX_REC_USED);
    CHECK(OX_REC_USED + 18 <= OX_REC_SIZE, "no room for the matrix's 18 bytes");

    /* Init, and a record of it */
    ox_patch_init(&p);
    CHECK(!strcmp(p.name, "Init"), "init name %s", p.name);
    ox_patch_pack(rec, &p);
    CHECK(ox_patch_unpack(&r, rec) == 0 && same(&p, &r), "Init round trip");
    CHECK(ox_patch_value(&p, OX_P_FILTER_CUTOFF) == 1.0f && ox_patch_value(&p, OX_P_VOLUME) == 0.5f, "Init values");
    CHECK(p.q[OX_P_POLYPHONY] == 7 && p.q[OX_P_OSC1_SAW_WAVE] == 1, "Init: 8 voices, saw on");

    /* an erased slot, and one of another format */
    memset(rec, 0xFF, sizeof rec);
    CHECK(ox_patch_unpack(&r, rec) == -1 && !strcmp(r.name, "Init"), "erased slot");
    CHECK(ox_factory_get(&r, OX_FACTORY_N) == -1, "past the factory banks");

    /* q past steps is clamped, both ways; a long or odd name is cut and cleaned */
    ox_patch_init(&p);
    p.q[OX_P_FILTER_XPANDER_MODE] = 15;
    p.q[OX_P_VOLUME] = 4095;
    memset(p.name, 'x', OX_NAME_LEN);
    p.name[3] = '\t';
    p.home[2] = OX_P_FILTER_CUTOFF;
    p.flags = OX_FLAG_FAVOURITE;
    ox_patch_pack(rec, &p);
    ox_patch_unpack(&r, rec);
    CHECK(r.q[OX_P_FILTER_XPANDER_MODE] == 14 && r.q[OX_P_VOLUME] == 4000, "clamped %u %u", (unsigned)r.q[OX_P_FILTER_XPANDER_MODE],
          (unsigned)r.q[OX_P_VOLUME]);
    CHECK(strlen(r.name) == OX_NAME_LEN && r.name[3] == '?', "name %s", r.name);
    CHECK(r.home[2] == OX_P_FILTER_CUTOFF && r.home[0] == OX_HOME_NONE && r.flags == OX_FLAG_FAVOURITE, "HOME, flags");
    for (int i = OX_REC_USED; i < OX_REC_SIZE; i++)
        CHECK(rec[i] == 0, "byte %d past the used part: %u", i, (unsigned)rec[i]);

    /* every factory patch */
    for (int b = 0; b < OX_FACTORY_BANKS; b++)
        CHECK(ox_factory_bank_first[b + 1] - ox_factory_bank_first[b] <= 128 &&
              ox_factory_bank_first[b + 1] > ox_factory_bank_first[b], "bank %d size", b);
    CHECK(ox_factory_bank_first[OX_FACTORY_BANKS] == OX_FACTORY_N, "banks cover %d", OX_FACTORY_N);
    for (int k = 0; k < OX_FACTORY_N; k++) {
        CHECK(ox_factory_get(&p, k) == 0, "factory %d: format", k);
        CHECK(p.name[0] != 0, "factory %d: no name", k);
        CHECK(ox_factory_cat[k] < OX_FACTORY_CATS, "factory %d: category", k);
        ox_patch_pack(rec, &p);
        CHECK(!memcmp(rec, ox_factory_rec[k], OX_REC_USED), "factory %d (%s): packed again differs", k, p.name);
        ox_patch_unpack(&r, rec);
        CHECK(same(&p, &r), "factory %d (%s): unpacked again differs", k, p.name);
    }

    printf("patch_test: %d factory patches in %d banks, %d-byte records (%d used): %s\n", OX_FACTORY_N, OX_FACTORY_BANKS,
           OX_REC_SIZE, OX_REC_USED, fails ? "FAILED" : "all passed");
    return fails != 0;
}
