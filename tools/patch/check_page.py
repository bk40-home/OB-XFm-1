# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kris Bishop (bk40-home)
"""The library page's reading of OB-Xf's files against fxp.py's (tools/patch/check.sh runs it).

  python3 tools/patch/check_page.py PATCHES_DIR PAGE.tsv     (PAGE.tsv: tests/library_test.js --files)
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fxp              # noqa: E402

root, page = sys.argv[1:3]
rows = [l.split("\t") for l in open(page, encoding="utf-8").read().splitlines()]
bad = [f for f, rec in rows if fxp.load_file(os.path.join(root, f)).record().hex() != rec]
files = sum(f.lower().endswith(".fxp") for _, _, fs in os.walk(root) for f in fs)
for f in bad[:20]:
    print(f"FAIL {f}: the page's record differs")
print(f"check_page: {len(rows)} of {files} files, {len(bad)} differ from fxp.py's")
sys.exit(1 if bad or len(rows) != files else 0)
