/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
/* What app/dsp needs to know of the FM-1, included first in each of its units (fm1.toml o2_include): the DSP itself has
 * no FM-1 code, so it can go to another board (the Teensy) as it is. */
#pragma once
#include "plat.h"
#define MV_POOL PLAT_POOL                /* the same for M-vance's (app/fx) */
#define MV_DLY_MS 900u                  /* its delay's lines: 159 KB (1303 ms, M-vance's, does not fit beside our tables) */
#define OX_BIG PLAT_POOL                /* big zeroed buffers: the pool, not .bss */
