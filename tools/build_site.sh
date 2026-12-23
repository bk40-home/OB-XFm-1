#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kris Bishop (bk40-home)
# The site (GitHub Pages: .github/workflows/pages.yml) around a release's package:
#   sh tools/build_site.sh PACKAGE.fwsc VERSION OUT      look at it:  python3 -m http.server --directory OUT 8003
#   OUT/index.html, install/, firmware/      fm1-base's tools/make_site.py: app/site/landing.md, its installer, the package
#   OUT/panel/, library.html, licences/, words/      docs/, as it is. The simulator is docs/panel/sim: no Emscripten needed
set -e
cd "$(dirname "$0")/.."
[ $# = 3 ] || { echo "usage: sh tools/build_site.sh PACKAGE.fwsc VERSION OUT"; exit 2; }
PY="${PYTHON:-python3}" PKG="$1" V="$2" OUT="$3"
# make_site.py wants its own simulator page: the panel is ours, so it gets the same program and its page is left out
EMU=app/build/emu
[ -f $EMU/app.wasm ] || { mkdir -p $EMU; cp docs/panel/sim/app.wasm $EMU/; }
"$PY" base/tools/make_site.py app "$PKG" "$V" "$OUT"
rm -r "$OUT/emu"
cp -r docs/. "$OUT/"
sh tools/licences.sh > "$OUT/firmware/obxfm1-$V-licences.txt"
"$PY" - "$OUT" <<'PY'
import sys
from pathlib import Path
out = Path(sys.argv[1])
WAS = "Installing can lose what OB-X FM-1 has saved."
NOW = ("OB-X FM-1 keeps its banks where M-Vsynth2, JT-80x0 and other firmwares keep theirs: installing it over one of those can lose them. "
       "Save them first with that firmware's own page. Your own OB-X FM-1 banks: the patch library's Save.")
for name in ("index.html", "install/index.html"):       # (fm1.toml's name is the files'; people know it as this)
    t = (out / name).read_text(encoding="utf-8").replace("OBXFM1", "OB-X FM-1")
    if name.startswith("install"):
        if t.count(WAS) != 1:
            raise SystemExit("build_site.sh: base/web/installer.html words its backup note differently now: see WAS")
        t = t.replace(WAS, NOW)
    (out / name).write_text(t, encoding="utf-8")
PY
echo "site: $OUT (with panel/, library.html, licences/, words/)"
