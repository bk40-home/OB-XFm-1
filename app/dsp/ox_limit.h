/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
/* The output's limiter: stereo, in place, no delay beyond the block it is given. It looks through the whole block
 * first, turns down before a peak inside it, and comes back slowly (about 0.15 s). A peak too early in a block to turn
 * down for is rounded off above the ceiling. Under the ceiling nothing is touched: the output is the input's bits.
 *
 *   ox_limit_init(&l)
 *   ox_limit_run(&l, lr, n, ceiling)    n frames, a multiple of 16, 256 at most */
#pragma once
#include <stdint.h>

typedef struct { float gain; } ox_limit_t;

void ox_limit_init(ox_limit_t *l);
void ox_limit_run(ox_limit_t *l, float *lr, uint32_t n, float ceiling);
