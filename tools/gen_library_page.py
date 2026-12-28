#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kris Bishop (bk40-home)
"""docs/library.html: OB-X FM-1's patch library page, one file that loads nothing from anywhere (it is committed).

  python3 tools/gen_library_page.py              writes docs/library.html
  python3 tools/gen_library_page.py --out FILE   writes it there
  python3 tools/gen_library_page.py --data FILE  the page's data alone, for tests/library_test.js

fm1-kit's library page (../fm1-kit, or FM1_KIT) with library/adapter-obxfm1.js and mock-obxfm1.js. In the data: the parameter
table (tools/patch/ox_params.py) and the factory banks as the firmware has them (app/patch/gen, so no OB-Xf is needed)."""
import base64
import json
import os
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools/patch"))
import gen_patches      # noqa: E402
import gen_starters     # noqa: E402
import ox_params as P   # noqa: E402

KIT = Path(os.environ.get("FM1_KIT") or ROOT.parent / "fm1-kit")


def data():
    gen = ROOT / "app/patch/gen"
    src = (gen / "ox_factory.c").read_text(encoding="ascii")
    recs = [bytes(int(x, 16) for x in m.split(",")) for m in re.findall(r"\{((?:0x[0-9a-f]{2},?){%d})\}" % P.REC_USED, src)]
    rows = [l.split("\t") for l in (gen / "ox_factory.tsv").read_text(encoding="utf-8").splitlines()[1:]]
    assert len(recs) == len(rows), (len(recs), len(rows))
    banks = []
    for b, (name, _) in enumerate(gen_patches.BANKS):
        mine = [(r, rec) for r, rec in zip(rows, recs) if r[0] == str(b + 1)]
        assert all(P.unpack(rec)[1] == r[2] for r, rec in mine)
        banks.append({"name": f"F{b + 1} {name}", "recs": base64.b64encode(b"".join(rec for _, rec in mine)).decode(),
                      "m": [[r[3], r[4], r[5]] for r, _ in mine]})        # category, author, licence
    st = gen_starters.load()
    starters = {"name": "U1 as it comes", "recs": base64.b64encode(b"".join(x[3] for x in st)).decode(), "m": [["", x[0], ""] for x in st]}
    return {"params": [[i, rule, n, d, P.FLOOR_K.get(i, 0)] for i, rule, n, d in P.PARAMS],
            "rec": {"size": P.REC_SIZE, "used": P.REC_USED, "version": P.REC_VERSION, "name": P.NAME_LEN, "home": P.OFF_HOME, "params": P.OFF_PARAMS},
            "factory": banks, "starters": starters}


def main(argv):
    d = data()
    if "--data" in argv:
        Path(argv[argv.index("--data") + 1]).write_text(json.dumps(d), encoding="utf-8")
        return 0
    if not (KIT / "tools/build_library.py").exists():
        raise SystemExit(f"gen_library_page: no fm1-kit at {KIT}: clone https://github.com/bk40-home/fm1-kit beside this repo, or set FM1_KIT")
    sys.path.insert(0, str(KIT / "tools"))
    from build_library import build
    out = Path(argv[argv.index("--out") + 1]) if "--out" in argv else ROOT / "docs/library.html"
    n = build(out, d, [ROOT / "library/adapter-obxfm1.js", ROOT / "library/mock-obxfm1.js"], stamp="OB-X FM-1")
    print(f"gen_library_page: {out} ({n} bytes, {sum(len(b['m']) for b in d['factory'])} factory patches)")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
