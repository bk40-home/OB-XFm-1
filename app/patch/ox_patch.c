/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
/* The record: version, flags, name, HOME, then the parameters' q packed in ParameterList's order, each in
 * ox_param[i].bits, least significant bit first (tools/patch/ox_params.py pack / unpack: the same layout) */
#include "ox_patch.h"
#include "ox_factory.h"

void ox_patch_init(ox_patch_t *p)
{
    static const char init[] = "Init";
    for (int i = 0; i < OX_NPARAM; i++)
        p->q[i] = ox_param[i].def;
    for (int i = 0; i <= OX_NAME_LEN; i++)
        p->name[i] = i < (int)sizeof init ? init[i] : 0;
    for (int i = 0; i < 4; i++)
        p->home[i] = OX_HOME_NONE;
    p->flags = 0;
}

int ox_patch_unpack(ox_patch_t *p, const uint8_t *rec)
{
    if (rec[OX_OFF_VERSION] != OX_REC_VERSION) {
        ox_patch_init(p);
        return -1;
    }
    p->flags = rec[OX_OFF_FLAGS];
    int end = 0;
    for (int i = 0; i < OX_NAME_LEN; i++) {
        uint8_t c = rec[OX_OFF_NAME + i];
        if (!c)
            end = 1;
        p->name[i] = end ? 0 : (c >= 32 && c < 127) ? (char)c : '?';
    }
    p->name[OX_NAME_LEN] = 0;
    for (int i = 0; i < 4; i++)
        p->home[i] = rec[OX_OFF_HOME + i];

    const uint8_t *s = rec + OX_OFF_PARAMS;
    uint32_t acc = 0;
    int nacc = 0;
    for (int i = 0; i < OX_NPARAM; i++) {
        int b = ox_param[i].bits;
        while (nacc < b) {
            acc |= (uint32_t)*s++ << nacc;
            nacc += 8;
        }
        uint32_t v = acc & ((1u << b) - 1u);
        acc >>= b;
        nacc -= b;
        p->q[i] = (uint16_t)(v > ox_param[i].steps ? ox_param[i].steps : v);
    }
    return 0;
}

void ox_patch_pack(uint8_t rec[OX_REC_SIZE], const ox_patch_t *p)
{
    for (int i = 0; i < OX_REC_SIZE; i++)
        rec[i] = 0;
    rec[OX_OFF_VERSION] = OX_REC_VERSION;
    rec[OX_OFF_FLAGS] = p->flags;
    for (int i = 0; i < OX_NAME_LEN && p->name[i]; i++) {
        char c = p->name[i];
        rec[OX_OFF_NAME + i] = (uint8_t)((c >= 32 && c < 127) ? c : '?');
    }
    for (int i = 0; i < 4; i++)
        rec[OX_OFF_HOME + i] = p->home[i];

    uint8_t *d = rec + OX_OFF_PARAMS;
    uint32_t acc = 0;
    int nacc = 0;
    for (int i = 0; i < OX_NPARAM; i++) {
        uint32_t v = p->q[i] > ox_param[i].steps ? ox_param[i].steps : p->q[i];
        acc |= v << nacc;
        nacc += ox_param[i].bits;
        while (nacc >= 8) {
            *d++ = (uint8_t)acc;
            acc >>= 8;
            nacc -= 8;
        }
    }
    if (nacc)
        *d = (uint8_t)acc;
}

float ox_patch_value(const ox_patch_t *p, int i)
{
    return (float)p->q[i] / (float)ox_param[i].steps;
}

int ox_factory_get(ox_patch_t *p, int k)
{
    if (k < 0 || k >= OX_FACTORY_N) {
        ox_patch_init(p);
        return -1;
    }
    return ox_patch_unpack(p, ox_factory_rec[k]);
}
