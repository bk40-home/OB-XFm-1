#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kris Bishop (bk40-home)
# The firmware as WebAssembly for the web panel: docs/panel/sim (kept in git, so the page works without this).
#   sh tools/build_sim.sh          after a change to app/ that the web panel should have; run_tests.sh says when it is behind
# Needs Python with Pillow, and Zig (its zig cc is the compiler): the one fm1-base pins, fetched once into ~/.zig, its checksum
# checked. ZIG: another one.
set -e
cd "$(dirname "$0")/.."
if [ -z "$ZIG" ]; then
    # shellcheck disable=SC2046
    set -- $(awk '$1 == "zig" && $2 == "linux-x64" { print $3, $4, $5 }' base/tools/toolchain.lock)
    [ $# = 3 ] || { echo "build_sim.sh: base/ pins no Zig: git submodule update --init --recursive"; exit 1; }
    D="$HOME/.zig/$1"
    if [ ! -x "$D/zig" ]; then
        echo "build_sim.sh: fetching Zig $1 (once) into $D"
        rm -rf "$D.new"
        mkdir -p "$D.new"
        curl --proto '=https' -fL --retry 3 -o "$D.tar.xz" "$3"
        echo "$2  $D.tar.xz" | sha256sum -c - || { echo "build_sim.sh: wrong checksum, not unpacked"; exit 1; }
        tar -xJf "$D.tar.xz" -C "$D.new" --strip-components=1
        [ -x "$D.new/zig" ] || { echo "build_sim.sh: no zig in the package"; exit 1; }
        mv "$D.new" "$D"
    fi
    export ZIG="$D/zig"
fi
"${PYTHON:-python3}" base/tools/build.py app --web
FROM=app/build/emu TO=docs/panel/sim
mkdir -p $TO/parts
cp $FROM/app.wasm $FROM/app.js $FROM/app_worklet.js $FROM/app_own_worklet.js $FROM/worklet.js base/web/fm1panel.js $TO/
cp $FROM/parts/*.js $TO/parts/
sh tools/sim_sources.sh > $TO/sources.txt
echo "built    $TO ($(wc -c < $TO/app.wasm) B wasm)"
