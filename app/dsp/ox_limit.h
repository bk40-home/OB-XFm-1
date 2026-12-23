/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
/* The output's limiter: stereo, in place, OX_LIMIT_LATE frames (2.9 ms) late. It sees a peak that long before it goes out,
 * and eases down to it over that time, wherever in a block it falls; it comes back slowly (about 0.15 s). The gain is a
 * smooth curve, no corners: a corner in it is heard as a click, on a low note above all. Nothing goes over the ceiling.
 * Under it nothing is touched: the output is the input's bits, late.
 *
 *   ox_limit_init(&l)
 *   ox_limit_run(&l, lr, n, ceiling)    n frames, a multiple of 16; the ceiling the same every time */
#pragma once
#include <stdint.h>
#include "ox_math.h"

#define OX_LIMIT_PARTS 8u               /* of OX_CTL frames */
#define OX_LIMIT_LATE (OX_LIMIT_PARTS * OX_CTL)

typedef struct {
    float late[OX_LIMIT_PARTS][2u * OX_CTL];    /* the sound on its way */
    float need[OX_LIMIT_PARTS + 1u];    /* the gain each part asks for: those on their way, and the one that goes out */
    float a[4], b[4];                   /* two running means, one after the other */
    float back;                         /* the least of need, coming back slowly */
    float s1, s2;                       /* the last mean, and the one before */
    float gain;                         /* what the last frame out had */
    uint32_t at, need_at, mean_at;
} ox_limit_t;

void ox_limit_init(ox_limit_t *l);
void ox_limit_run(ox_limit_t *l, float *lr, uint32_t n, float ceiling);
