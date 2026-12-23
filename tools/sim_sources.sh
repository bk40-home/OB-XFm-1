#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kris Bishop (bk40-home)
# A sum over all the simulator is built from: docs/panel/sim/sources.txt has the one of its build.
cd "$(dirname "$0")/.."
export LC_ALL=C
cat app/*.[ch] app/fm1.toml app/words.tsv app/dsp/*.[ch] app/dsp/gen/*.h app/fx/*.[ch] app/seq/*.[ch] app/patch/*.[ch] app/patch/gen/*.[ch] app/ui/*.[ch] app/ui/gen/*.h app/web/emu/*.js base/web/emu/emu_web.c base/web/emu/worklet.js base/web/emu/parts/*.js base/web/fm1panel.js base/host/plat_host.c | tr -d '\r' | cksum
