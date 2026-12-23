#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kris Bishop (bk40-home)
# The host tests: the firmware in fm1-base's simulator, played by app/tests/*.txt. Needs a C compiler and Pillow.
#   sh tests/run_tests.sh          only when something changed since the last pass
#   sh tests/run_tests.sh --all    always
# The DSP and the parameter table against OB-Xf's own code are apart (they need OB-Xf's checkout): sh tools/compare/run.sh;
# the patches against OB-Xf's files: sh tools/patch/check.sh
set -e
cd "$(dirname "$0")/.."
SUM=app/build/tests.ok
NOW=$(cat app/*.c app/*.h app/*.toml app/words.tsv app/dsp/*.[ch] app/dsp/gen/*.h app/patch/*.[ch] app/patch/gen/*.[ch] app/ui/*.[ch] app/ui/gen/*.h app/tests/*.txt tests/*.sh tests/*.c tests/*.py tests/*.js tests/data/* library/*.js tools/cpu.py tools/gen_library_page.py tools/patch/*.py | cksum)
[ "$1" != --all ] && [ -f "$SUM" ] && [ "$(cat "$SUM")" = "$NOW" ] && { echo "tests: nothing changed since they last passed"; exit 0; }
python3 base/tools/build.py app --host > app/build.log 2>&1 || { cat app/build.log; exit 1; }
mkdir -p build/patch     # the record and the factory banks (OB-Xf's own files: sh tools/patch/check.sh)
cc -std=c99 -O2 -Wall -Wextra -Werror -Wdouble-promotion -Wconversion -pedantic -Iapp/patch -Iapp/patch/gen \
   tests/patch_test.c app/patch/ox_patch.c app/patch/gen/ox_params.c app/patch/gen/ox_factory.c -o build/patch/patch_test
build/patch/patch_test
cc -std=c99 -O2 -Wall -Wextra -Werror -Wdouble-promotion -Wconversion -pedantic -Iapp/dsp -Iapp/patch -Iapp/patch/gen \
   tests/synth_test.c app/dsp/*.c app/patch/*.c app/patch/gen/*.c -lm -o build/patch/synth_test
build/patch/synth_test
cc -std=c99 -O2 -Wall -Wextra -Werror -Wdouble-promotion -Wconversion -pedantic -Iapp/patch -Iapp/patch/gen \
   tests/prog_test.c app/patch/*.c app/patch/gen/*.c -o build/patch/prog_test
build/patch/prog_test
cc -std=c99 -O2 -Wall -Wextra -Werror -Wdouble-promotion -Wconversion -pedantic -Iapp/ui -Iapp/dsp -Iapp/patch -Iapp/patch/gen \
   tests/pages_test.c app/ui/ox_pages.c app/dsp/ox_clock.c app/patch/*.c app/patch/gen/*.c -o build/patch/pages_test
build/patch/pages_test
for t in app/tests/*.txt; do
    echo "== $t"
    app/build/host/obxfm1_host "$t" app/build/host
done
app/build/host/obxfm1_host app/tests/remote.txt app/build/host | python3 tests/cpu_test.py
# the library page's own code, with the firmware at the other end of its wire (needs Node and fm1-kit beside this repo)
KIT="${FM1_KIT:-../fm1-kit}"
if command -v node > /dev/null && [ -f "$KIT/library/model.js" ]; then
    python3 tools/gen_library_page.py --data build/library.json
    node tests/library_test.js build/library.json "$KIT" app/build/host/obxfm1_host
    python3 tools/gen_library_page.py --out build/library.html > /dev/null
    cmp -s build/library.html docs/library.html || echo "note: docs/library.html is older than its sources: python3 tools/gen_library_page.py"
else
    echo "library_test: left out (it needs Node, and fm1-kit at $KIT)"
fi
echo "$NOW" > "$SUM"
echo "tests: all passed"
