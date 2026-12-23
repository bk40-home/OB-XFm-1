/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
#include "ox_prog.h"

#define MAGIC 0x31425846u                   /* "FXB1" */
#define NOWHERE 0xFFu

void ox_prog_init(ox_prog_t *g, const ox_prog_io_t *io)
{
    uint32_t i, used = 0;
    int ok;
    g->io = io;
    ok = io->map_load(&g->map) == 0 && g->map.magic == MAGIC;
    for (i = 0; ok && i < OX_USER_BANKS; i++) {
        const uint32_t p = g->map.place[i];
        if (p == NOWHERE) continue;
        if (p >= OX_PLACES || used >> p & 1u) ok = 0;
        else used |= 1u << p;
    }
    if (ok) return;
    g->map.magic = MAGIC;
    for (i = 0; i < OX_USER_BANKS; i++) g->map.place[i] = NOWHERE;
}

uint32_t ox_prog_slots(uint32_t bank)
{
    if (bank < OX_FACTORY_BANKS) return (uint32_t)(ox_factory_bank_first[bank + 1u] - ox_factory_bank_first[bank]);
    return bank < OX_BANKS ? OX_SLOTS : 0u;
}

/* a user slot's bytes, empty or not; 0: the bank is nowhere */
static const uint8_t *raw(const ox_prog_t *g, uint32_t bank, uint32_t slot)
{
    const uint32_t p = g->map.place[bank - OX_FACTORY_BANKS];
    return p == NOWHERE ? 0 : g->io->at(p * OX_BANK_BYTES + slot * OX_REC_SIZE);
}

const uint8_t *ox_prog_rec(const ox_prog_t *g, uint32_t bank, uint32_t slot)
{
    const uint8_t *r;
    if (slot >= ox_prog_slots(bank)) return 0;
    if (bank < OX_FACTORY_BANKS) return ox_factory_rec[ox_factory_bank_first[bank] + slot];
    r = raw(g, bank, slot);
    return r && r[OX_OFF_VERSION] == OX_REC_VERSION ? r : 0;
}

int ox_prog_get(const ox_prog_t *g, uint32_t bank, uint32_t slot, ox_patch_t *p)
{
    const uint8_t *r = ox_prog_rec(g, bank, slot);
    if (r) return ox_patch_unpack(p, r);
    ox_patch_init(p);
    return -1;
}

int ox_prog_name(const ox_prog_t *g, uint32_t bank, uint32_t slot, char *name)
{
    const uint8_t *r = ox_prog_rec(g, bank, slot);
    uint32_t i;
    for (i = 0; r && i < OX_NAME_LEN && r[OX_OFF_NAME + i]; i++) {
        const uint8_t c = r[OX_OFF_NAME + i];
        name[i] = c >= 32u && c < 127u ? (char)c : '?';
    }
    name[i] = 0;
    return r ? 0 : -1;
}

static int same(const uint8_t *a, const uint8_t *b, uint32_t n)
{
    while (n && a && *a == *b) { a++; b++; n--; }
    return n == 0;
}

int ox_prog_save(ox_prog_t *g, uint32_t bank, uint32_t slot, const ox_patch_t *p)
{
    const ox_prog_io_t *io = g->io;
    uint8_t rec[OX_REC_SIZE], page[256];    /* (RAM: the flash is not readable while it is written) */
    uint32_t i, was, to, used = 0;
    const uint8_t *old;
    if (bank < OX_FACTORY_BANKS || bank >= OX_BANKS || slot >= OX_SLOTS) return OX_PROG_RANGE;
    ox_patch_pack(rec, p);
    was = g->map.place[bank - OX_FACTORY_BANKS];
    old = raw(g, bank, slot);

    if (old) {                              /* never used: where it is */
        for (i = 0; i < OX_REC_SIZE && old[i] == 0xFFu; i++) {}
        if (i == OX_REC_SIZE) {
            const uint32_t at = was * OX_BANK_BYTES + slot * OX_REC_SIZE;
            if (io->write(at + 1u, rec + 1, OX_REC_SIZE - 1u)) return OX_PROG_WRITE;
            if (!same(io->at(at + 1u), rec + 1, OX_REC_SIZE - 1u)) return OX_PROG_VERIFY;
            if (io->write(at, rec, 1u)) return OX_PROG_WRITE;
            return same(io->at(at), rec, OX_REC_SIZE) ? 0 : OX_PROG_VERIFY;
        }
    }
    for (i = 0; i < OX_USER_BANKS; i++)
        if (g->map.place[i] != NOWHERE) used |= 1u << g->map.place[i];
    for (to = 0; used >> to & 1u; to++) {}  /* (eight banks, nine places) */
    for (i = 0; i < OX_BANK_BYTES; i += OX_SECTOR)
        if (io->erase(to * OX_BANK_BYTES + i)) return OX_PROG_ERASE;
    for (i = 0; i < OX_BANK_BYTES; i += sizeof page) {
        const uint32_t at = to * OX_BANK_BYTES + i, mine = slot * OX_REC_SIZE;
        uint32_t k, blank = 1u;
        old = was == NOWHERE ? 0 : io->at(was * OX_BANK_BYTES + i);
        for (k = 0; k < sizeof page; k++) {
            page[k] = i + k >= mine && i + k < mine + OX_REC_SIZE ? rec[i + k - mine] : old ? old[k] : 0xFFu;
            if (page[k] != 0xFFu) blank = 0;
        }
        if (!blank && io->write(at, page, sizeof page)) return OX_PROG_WRITE;
        if (!same(io->at(at), page, sizeof page)) return OX_PROG_VERIFY;
    }
    g->map.place[bank - OX_FACTORY_BANKS] = (uint8_t)to;
    if (io->map_save(&g->map) == 0) return 0;
    g->map.place[bank - OX_FACTORY_BANKS] = (uint8_t)was;
    return OX_PROG_MAP;
}

void ox_prog_next(const ox_prog_t *g, uint32_t *bank, uint32_t *slot, int32_t by)
{
    uint32_t b = *bank, s = *slot;
    while (by) {
        do {                                /* (it ends: the factory's slots are never empty) */
            if (by > 0) {
                if (++s >= ox_prog_slots(b)) { s = 0; b = b + 1u < OX_BANKS ? b + 1u : 0u; }
            } else if (s) s--;
            else { b = b ? b - 1u : OX_BANKS - 1u; s = ox_prog_slots(b) - 1u; }
        } while (!ox_prog_rec(g, b, s));
        by += by > 0 ? -1 : 1;
    }
    *bank = b;
    *slot = s;
}

int ox_prog_free(const ox_prog_t *g, uint32_t *bank, uint32_t *slot)
{
    uint32_t b, s;
    for (b = OX_FACTORY_BANKS; b < OX_BANKS; b++)
        for (s = 0; s < OX_SLOTS; s++)
            if (!ox_prog_rec(g, b, s)) { *bank = b; *slot = s; return 0; }
    return -1;
}
