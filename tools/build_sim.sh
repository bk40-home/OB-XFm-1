#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kris Bishop (bk40-home)
# The firmware as WebAssembly for the web panel: docs/panel/sim (kept in git, so the page works without this).
#   sh tools/build_sim.sh          after a change to app/ that the web panel should have; run_tests.sh says when it is behind
# Needs Emscripten (emcc on PATH, or in ~/emsdk), Python with Pillow.
set -e
EMVER=4.0.9
cd "$(dirname "$0")/.."
# (not emsdk_env.sh: read by sh, it cannot tell where it is)
if ! command -v emcc > /dev/null && [ -x "$HOME/emsdk/upstream/emscripten/emcc" ]; then
    export PATH="$HOME/emsdk/upstream/emscripten:$PATH" EM_CONFIG="$HOME/emsdk/.emscripten"
fi
if ! command -v emcc > /dev/null; then
    echo "build_sim.sh: no emcc on PATH or in ~/emsdk. Once, in WSL:"
    [ -f "$HOME/emsdk/emsdk" ] || echo "  git clone https://github.com/emscripten-core/emsdk ~/emsdk"
    echo "  cd ~/emsdk && git pull && ./emsdk install $EMVER && ./emsdk activate $EMVER"
    exit 1
fi
case "$(emcc --version | head -n 1)" in
    *" $EMVER"*) ;;
    *) echo "note: another Emscripten than the last build's ($EMVER): $(emcc --version | head -n 1)";;
esac
"${PYTHON:-python3}" base/tools/build.py app --web
FROM=app/build/emu TO=docs/panel/sim
mkdir -p $TO/parts
cp $FROM/app.wasm $FROM/app.js $FROM/app_worklet.js $FROM/app_own_worklet.js $FROM/worklet.js base/web/fm1panel.js $TO/
cp $FROM/parts/*.js $TO/parts/
sh tools/sim_sources.sh > $TO/sources.txt
echo "built    $TO ($(wc -c < $TO/app.wasm) B wasm)"
