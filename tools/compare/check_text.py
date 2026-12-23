#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kris Bishop (bk40-home)
"""The values as the FM-1's screen says them (app/ui/ox_pages.c) against OB-Xf's own words.
    check_text.py OURS THEIRS      lines of: ID, value 0..1, text (tests/pages_test.c --dump; tools/compare/dump_text.cpp)
A number must be the same to the last digit the coarser of them shows, in the same unit; a word the same word."""
import re, sys

WORDS = {"center": "centre", "dc": "off", "retrigger": "always", "inverted": "inv", "-inf db": "-inf"}
UNITS = {"c": "cents", "db": "db", "semitones": "", "semitone": "", "voices": "", "voice": ""}
WAVES = {"sine": "sin", "triangle": "tri", "pulse": "pul", "sample&hold": "s&h", "sample&glide": "s&g"}
SCALE = {"khz": ("hz", 1000.0), "s": ("ms", 1000.0)}


def parts(text):
    """(number or None, its last digit's worth, the words round it)"""
    t = text.strip().lower()
    m = None if "/" in t or re.match(r"(lp|hp|bp|ph|n)\d", t) else re.search(r"[-+]?\d+(?:\.(\d+))?", t)
    if not m:
        return None, 0.0, WORDS.get(t, t).replace(" ", "")
    words = (t[:m.start()] + " " + t[m.end():]).replace("%", " % ").split()
    words = sorted(w for w in (WAVES.get(w, UNITS.get(w, w)) for w in words) if w)
    x, digit = float(m.group()), 10.0 ** -len(m.group(1) or "")
    if len(words) == 1 and words[0] in SCALE:
        words, k = [SCALE[words[0]][0]], SCALE[words[0]][1]
        x, digit = x * k, digit * k
    return x, digit, " ".join(words)


def main():
    ours, theirs = ([l.rstrip("\n").split("\t") for l in open(p, encoding="utf-8")] for p in sys.argv[1:3])
    if len(ours) != len(theirs):
        raise SystemExit(f"check_text: {len(ours)} of ours, {len(theirs)} of OB-Xf's")
    bad = 0
    for (i, v, a), (j, _, b) in zip(ours, theirs):
        (x, dx, xw), (y, dy, yw) = parts(a), parts(b)
        same = x is None and y is None or x is not None and y is not None and abs(x - y) <= 1.01 * max(dx, dy)
        if i != j or xw != yw or not same:
            bad += 1
            print(f"check_text: {i} at {v}: ours {a!r}, OB-Xf {b!r}")
    print(f"values' text: {len(ours) - bad} of {len(ours)} as OB-Xf's")
    return bad != 0


if __name__ == "__main__":
    sys.exit(main())
