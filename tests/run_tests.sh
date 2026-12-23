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
NOW=$(cat app/*.c app/*.h app/*.toml app/words.tsv app/dsp/*.[ch] app/dsp/gen/*.h app/fx/*.[ch] app/seq/*.[ch] app/patch/*.[ch] app/patch/gen/*.[ch] app/ui/*.[ch] app/ui/gen/*.h app/web/emu/*.js app/tests/*.txt tests/*.sh tests/*.c tests/*.py tests/*.js tests/*.mjs tests/data/* library/*.js tools/cpu.py tools/gen_library_page.py tools/gen_panel.py tools/panel_words.c docs/panel/*.* docs/panel/sim/*.* tools/*sim*.sh tools/patch/*.py | cksum)
[ "$1" != --all ] && [ -f "$SUM" ] && [ "$(cat "$SUM")" = "$NOW" ] && { echo "tests: nothing changed since they last passed"; exit 0; }
python3 base/tools/build.py app --host > app/build.log 2>&1 || { cat app/build.log; exit 1; }
for f in app/web/words/$(sed -n 's/^words: .*words\/\([0-9a-f]*\.json\).*/\1/p' app/build.log); do
    [ -f "docs/words/${f##*/}" ] || echo "note: docs/words lacks this build's words (the screen reader's): cp $f docs/words/"
done
mkdir -p build/patch     # the record and the factory banks (OB-Xf's own files: sh tools/patch/check.sh)
cc -std=c99 -O2 -Wall -Wextra -Werror -Wdouble-promotion -Wconversion -pedantic -Iapp/patch -Iapp/patch/gen \
   tests/patch_test.c app/patch/ox_patch.c app/patch/gen/ox_params.c app/patch/gen/ox_factory.c -o build/patch/patch_test
build/patch/patch_test
cc -std=c99 -O2 -Wall -Wextra -Werror -Wdouble-promotion -Wconversion -pedantic -Iapp/dsp -Iapp/patch -Iapp/patch/gen \
   tests/synth_test.c app/dsp/*.c app/patch/*.c app/patch/gen/*.c -lm -o build/patch/synth_test
build/patch/synth_test
cc -std=c99 -O2 -Wall -Wextra -Werror -Wdouble-promotion -pedantic -DMV_POOL= -DMV_DLY_MS=900u -Iapp/fx -Iapp/dsp \
   tests/fx_test.c app/fx/*.c app/dsp/ox_limit.c -lm -o build/patch/fx_test
cc -std=c99 -O2 -Wall -Wextra -Werror -Wdouble-promotion -pedantic -Iapp/seq tests/seq_test.c app/seq/*.c -lm -o build/patch/seq_test
cc -std=c99 -O2 -Wall -Wextra -Werror -Wdouble-promotion -pedantic -Iapp/seq tests/arp_test.c app/seq/*.c -lm -o build/patch/arp_test
build/patch/arp_test
build/patch/seq_test
build/patch/fx_test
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
app/build/host/obxfm1_host app/tests/remote.txt app/build/host | python3 tests/cpu_test.py app/build/host/obxfm1_host
# the library page's own code, with the firmware at the other end of its wire (needs Node and fm1-kit beside this repo)
KIT="${FM1_KIT:-../fm1-kit}"
if command -v node > /dev/null && [ -f "$KIT/library/model.js" ]; then
    python3 tools/gen_library_page.py --data build/library.json
    node tests/library_test.js build/library.json "$KIT" app/build/host/obxfm1_host
    node tests/handoff_test.mjs build/library.json "$KIT" app/build/host/obxfm1_host          # it and the panel's page: Edit, Keep, one wire
    python3 tools/gen_library_page.py --out build/library.html > /dev/null
    cmp -s build/library.html docs/library.html || echo "note: docs/library.html is older than its sources: python3 tools/gen_library_page.py"
else
    echo "library_test: left out (it needs Node, and fm1-kit at $KIT)"
fi
# the web panel: its layout and rules; and, with OB-Xf beside this repo, that the layout and the art are what it gives now
if command -v node > /dev/null; then
    node tests/panel_test.mjs
    node tests/link_test.mjs app/build/host/obxfm1_host          # the live link, the page's side against the firmware
    node tests/follow_test.mjs app/build/host/obxfm1_host        # the simulator kept the same as an FM-1
    node tests/sim_test.mjs                                      # the simulator the page has (docs/panel/sim)
    [ "$(sh tools/sim_sources.sh)" = "$(cat docs/panel/sim/sources.txt)" ] || echo "note: docs/panel/sim is older than app/: sh tools/build_sim.sh, or flash.ps1 -Sim"
    if [ -f "${OBXF:-../OB-Xf}/assets/binary/VectorTheme/theme.xml" ]; then
        python3 tools/gen_panel.py --out build/panel > /dev/null
        cmp build/panel/layout.json docs/panel/layout.json
        for f in build/panel/art/*.svg; do cmp "$f" "docs/panel/art/${f##*/}"; done
    fi
else
    echo "panel_test, link_test, follow_test, sim_test: left out (they need Node)"
fi
echo "$NOW" > "$SUM"
echo "tests: all passed"
