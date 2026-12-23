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
# the voice allocation: random keys in every setting
g++ $D $I -c tools/compare/cmp_alloc.cpp -o "$OUT/our/cmp_alloc.obj"
g++ "$OUT/our/cmp_alloc.obj" "$OUT"/our/*.o $JUCE -lpthread -ldl -lrt -o "$OUT/cmp_alloc"
"$OUT/cmp_alloc"
# the whole synth against OB-Xf's whole engine, on INIT and the 620 factory patches, in four parts at once
sed -n '/handlers = {/,/^    };/p' "$O/src/parameter/ParameterCoordinator.h" | grep 'SynthEngine &s' > "$OUT/handlers.inc"
g++ $D $I -c tools/compare/cmp_voice.cpp -o "$OUT/our/cmp_voice.obj"
g++ "$OUT/our/cmp_voice.obj" "$OUT"/our/*.o $JUCE -lpthread -ldl -lrt -o "$OUT/cmp_voice"
PIDS=
for part in -1:155 155:310 310:465 465:620; do
    "$OUT/cmp_voice" ${part%:*} ${part#*:} "$OUT/voice${part%:*}.part" & PIDS="$PIDS $!"
done
BAD=0
for p in $PIDS; do wait "$p" || BAD=1; done
cat "$OUT/voice-1.part" "$OUT/voice155.part" "$OUT/voice310.part" "$OUT/voice465.part" > "$OUT/voice.tsv"
python3 tools/compare/report.py "$OUT/voice.tsv" || BAD=1
[ $BAD = 0 ] || exit 1
# the parameter table (tools/patch/ox_params.py) against OB-Xf's own list
mkdir -p "$OUT/params"
g++ $D $I -c tools/compare/dump_params.cpp -o "$OUT/params/dump_params.o"
g++ "$OUT/params/dump_params.o" "$OUT/juce_core.o" "$OUT/juce_core_CompilationTime.o" -lpthread -ldl -lrt -o "$OUT/params/dump_params"
"$OUT/params/dump_params" | python3 tools/patch/check_params.py
# the values as the screen says them (app/ui/ox_pages.c) against OB-Xf's own words
cc -std=c99 -O2 -Iapp/ui -Iapp/dsp -Iapp/patch -Iapp/patch/gen tests/pages_test.c app/ui/ox_pages.c app/dsp/ox_clock.c app/patch/*.c \
   app/patch/gen/*.c -o "$OUT/params/pages_test"
"$OUT/params/pages_test" --dump > "$OUT/params/ours.txt"
g++ $D $I -c tools/compare/dump_text.cpp -o "$OUT/params/dump_text.o"
g++ "$OUT/params/dump_text.o" "$OUT/juce_core.o" "$OUT/juce_core_CompilationTime.o" -lpthread -ldl -lrt -o "$OUT/params/dump_text"
"$OUT/params/dump_text" < "$OUT/params/ours.txt" > "$OUT/params/theirs.txt"
python3 tools/compare/check_text.py "$OUT/params/ours.txt" "$OUT/params/theirs.txt"
# OB-Xd's files through OB-Xf's own importer: what tests/library_test.js holds the library page to
mkdir -p "$OUT/obxd/data" "$OUT/obxd/fxp"
g++ $D $I -I"$O/src/state" -c tools/compare/dump_obxd.cpp -o "$OUT/obxd/dump_obxd.o"
g++ $D $I -I"$O/src/state" -c "$O/src/state/ObxdImporter.cpp" -o "$OUT/obxd/ObxdImporter.o"
g++ "$OUT/obxd/dump_obxd.o" "$OUT/obxd/ObxdImporter.o" "$OUT/juce_core.o" "$OUT/juce_core_CompilationTime.o" -lpthread -ldl -lrt -o "$OUT/obxd/dump_obxd"
"$OUT/obxd/dump_obxd" "$OUT/obxd/data"
for f in obxd_bank.fxb obxd_one.fxp obxd_want.tsv; do
    cmp "$OUT/obxd/data/$f" "tests/data/$f" || { echo "OB-Xf's importer changed: copy $OUT/obxd/data/* to tests/data, then sh tests/run_tests.sh"; exit 1; }
done
echo "dump_obxd: tests/data is what OB-Xf's importer gives"
