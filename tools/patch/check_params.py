# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kris Bishop (bk40-home)
"""ox_params.py against OB-Xf's own ParameterList (tools/compare/dump_params.cpp's lines, on stdin or a file).

  build/compare/dump_params | python3 tools/patch/check_params.py
Same IDs in the same order; a knob where OB-Xf has a float, a choice where it has a whole number with as many
values (but BY_ENGINE's three); the same default.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ox_params as P   # noqa: E402

# Where the table goes by OB-Xf's engine, not its parameter list: (OB-Xf's type, its span) checked instead
BY_ENGINE = {
    "Transpose": ("float", 48),      # processTranspose: juce::roundToInt, whole semitones: a choice of 49
    "PitchBendUp": ("int", 48),      # processBendUpRange: value * 48, not rounded (2.22 is in the factory patches): a knob
    "PitchBendDown": ("int", 48),
}


def main(f):
    rows = [l.rstrip("\n").split("\t") for l in f if l.strip()]
    fails = []
    if [r[0] for r in rows] != [p[0] for p in P.PARAMS]:
        ours, theirs = [p[0] for p in P.PARAMS], [r[0] for r in rows]
        fails.append(f"IDs differ: only in OB-Xf {sorted(set(theirs) - set(ours))}, only here {sorted(set(ours) - set(theirs))}"
                     + ("" if set(ours) != set(theirs) else " (the order differs)"))
    for r, (pid, rule, n, dn) in zip(rows, P.PARAMS):
        if r[0] != pid:
            continue
        kind, lo, hi, d01 = r[1], float(r[2]), float(r[3]), float(r[5])
        if pid in BY_ENGINE:
            if (kind, int(round(hi - lo))) != BY_ENGINE[pid]:
                fails.append(f"{pid}: {kind} {lo:g}..{hi:g} in OB-Xf, {BY_ENGINE[pid]} expected (BY_ENGINE)")
        elif rule == "q" and kind != "float":
            fails.append(f"{pid}: a knob here, {kind} in OB-Xf")
        elif rule != "q" and (kind == "float" or int(round(hi - lo)) != n):
            fails.append(f"{pid}: a choice of {n + 1} here, {kind} {lo:g}..{hi:g} in OB-Xf")
        if P.f32(dn) != P.f32(d01):
            fails.append(f"{pid}: default {dn} here, {d01} in OB-Xf")
    for x in fails:
        print("FAIL " + x)
    print(f"check_params: {len(rows)} parameters in OB-Xf, {P.NPARAM} here: {'FAILED' if fails else 'the same'}")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main(open(sys.argv[1]) if len(sys.argv) > 1 else sys.stdin))
