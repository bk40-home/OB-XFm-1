#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kris Bishop (bk40-home)
# The host tests: the firmware in fm1-base's simulator, played by app/tests/*.txt. Needs a C compiler and Pillow.
#   sh tests/run_tests.sh          only when something changed since the last pass
#   sh tests/run_tests.sh --all    always
# The DSP against OB-Xf's own code is apart (it needs OB-Xf's checkout): sh tools/compare/run.sh
set -e
cd "$(dirname "$0")/.."
SUM=app/build/tests.ok
NOW=$(cat app/*.c app/*.h app/*.toml app/words.tsv app/dsp/*.[ch] app/dsp/gen/*.h app/tests/*.txt tests/*.sh | cksum)
[ "$1" != --all ] && [ -f "$SUM" ] && [ "$(cat "$SUM")" = "$NOW" ] && { echo "tests: nothing changed since they last passed"; exit 0; }
python3 base/tools/build.py app --host > app/build.log 2>&1 || { cat app/build.log; exit 1; }
for t in app/tests/*.txt; do
    echo "== $t"
    app/build/host/obxfm1_host "$t" app/build/host
done
echo "$NOW" > "$SUM"
echo "tests: all passed"
