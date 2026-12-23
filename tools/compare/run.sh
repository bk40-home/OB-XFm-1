#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kris Bishop (bk40-home)
# The firmware's DSP against OB-Xf's own code, on this computer (no FM-1, no JieLi toolchain).
#   sh tools/compare/run.sh [OB-Xf checkout, with its submodules]     (default: ../OB-Xf; pinned: d7b28e5)
# Then the patch parameter table against OB-Xf's own list. Needs g++ 11 or later. JUCE is compiled once, into build/compare.
set -e
cd "$(dirname "$0")/../.."
O=$(cd "${1:-../OB-Xf}" && pwd)
OUT=build/compare
mkdir -p "$OUT/shim/filesystem"
printf '#pragma once\n#include <filesystem>\nnamespace fs = std::filesystem;\n' > "$OUT/shim/filesystem/import.h"
D="-std=c++20 -O1 -w -ffp-contract=off -DJUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1 -DJUCE_USE_CURL=0 -DJUCE_WEB_BROWSER=0 -DNDEBUG -DJUCE_STANDALONE_APPLICATION=1 -DFMT_HEADER_ONLY"
I="-I$OUT/shim -Iapp/dsp -Iapp/patch -Iapp/patch/gen -I$OUT -I$O/libs/JUCE/modules -I$O/src -I$O/src/engine -I$O/src/core -I$O/src/parameter -I$O/src/utilities -I$O/libs/fmt/include -I$O/libs/simde -I$O/libs/MTS-ESP/Client -I$O/libs/sst/sst-basic-blocks/include -I$O/libs/sst/sst-cpputils/include -I$O/libs/sst/sst-plugininfra/include"
for m in juce_core/juce_core juce_core/juce_core_CompilationTime juce_audio_basics/juce_audio_basics juce_audio_formats/juce_audio_formats juce_dsp/juce_dsp; do
    f="$OUT/$(basename "$m").o"
    [ -f "$f" ] || g++ $D $I -c "$O/libs/JUCE/modules/$m.cpp" -o "$f"
done
[ -f "$OUT/mts.o" ] || g++ $D $I -c "$O/libs/MTS-ESP/Client/libMTSClient.cpp" -o "$OUT/mts.o"
JUCE="$OUT/juce_core.o $OUT/juce_core_CompilationTime.o $OUT/juce_audio_basics.o $OUT/juce_audio_formats.o $OUT/juce_dsp.o $OUT/mts.o"
mkdir -p "$OUT/our"
for f in app/dsp/*.c app/patch/*.c app/patch/gen/*.c; do
    cc -std=c99 -O2 -ffp-contract=off -Wall -Wextra -Werror -Wdouble-promotion -pedantic -Iapp/dsp -Iapp/patch -Iapp/patch/gen \
       -c "$f" -o "$OUT/our/$(basename "$f" .c).o"
done
g++ $D $I -c tools/compare/cmp_dsp.cpp -o "$OUT/our/cmp_dsp.obj"
g++ "$OUT/our/cmp_dsp.obj" "$OUT"/our/*.o $JUCE -lpthread -ldl -lrt -o "$OUT/cmp_dsp"
"$OUT/cmp_dsp" > "$OUT/dsp.txt" || { cat "$OUT/dsp.txt"; exit 1; }
tail -n 4 "$OUT/dsp.txt"
# the whole synth against OB-Xf's whole engine, on the factory patches (about two minutes)
sed -n '/handlers = {/,/^    };/p' "$O/src/parameter/ParameterCoordinator.h" | grep 'SynthEngine &s' > "$OUT/handlers.inc"
g++ $D $I -c tools/compare/cmp_voice.cpp -o "$OUT/our/cmp_voice.obj"
g++ "$OUT/our/cmp_voice.obj" "$OUT"/our/*.o $JUCE -lpthread -ldl -lrt -o "$OUT/cmp_voice"
"$OUT/cmp_voice"
# the parameter table (tools/patch/ox_params.py) against OB-Xf's own list
mkdir -p "$OUT/params"
g++ $D $I -c tools/compare/dump_params.cpp -o "$OUT/params/dump_params.o"
g++ "$OUT/params/dump_params.o" "$OUT/juce_core.o" "$OUT/juce_core_CompilationTime.o" -lpthread -ldl -lrt -o "$OUT/params/dump_params"
"$OUT/params/dump_params" | python3 tools/patch/check_params.py
