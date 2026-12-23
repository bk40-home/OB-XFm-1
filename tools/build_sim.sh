#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kris Bishop (bk40-home)
# The firmware as WebAssembly for the web panel: docs/panel/sim (kept in git, so the page works without this).
#   sh tools/build_sim.sh          after a change to app/ that the web panel should have; run_tests.sh says when it is behind
# Needs Emscripten (emcc on PATH, or in ~/emsdk), Python with Pillow.
set -e
cd "$(dirname "$0")/.."
command -v emcc > /dev/null || { [ -f "$HOME/emsdk/emsdk_env.sh" ] && . "$HOME/emsdk/emsdk_env.sh" > /dev/null 2>&1; } || true
command -v emcc > /dev/null || { echo "build_sim.sh: no emcc. Once: git clone https://github.com/emscripten-core/emsdk ~/emsdk && ~/emsdk/emsdk install latest && ~/emsdk/emsdk activate latest"; exit 1; }
"${PYTHON:-python3}" base/tools/build.py app --web
FROM=app/build/emu TO=docs/panel/sim
mkdir -p $TO/parts
cp $FROM/app.wasm $FROM/app.js $FROM/app_worklet.js $FROM/app_own_worklet.js $FROM/worklet.js base/web/fm1panel.js $TO/
cp $FROM/parts/*.js $TO/parts/
sh tools/sim_sources.sh > $TO/sources.txt
echo "built    $TO ($(wc -c < $TO/app.wasm) B wasm)"
