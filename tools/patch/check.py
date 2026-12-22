# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kris Bishop (bk40-home)
"""Every OB-Xf factory patch, there and back (sh tools/patch/check.sh runs it).

  python3 tools/patch/check.py OB-XF_CHECKOUT PATCH_TEST_DUMP GEN_DIR

1. file -> record -> OB-Xf's values: each knob within half a step; each choice the same choice in OB-Xf's engine,
   from the file's value and from the value written back; tempo-synced LFO rates on the same division
2. -> .fxp -> read again -> record: the same bytes (what the library page will write, OB-Xf reads as the FM-1 has it)
3. the firmware's own unpacking (tests/patch_test.c --dump) gives the same numbers as this
4. the generated files in the repo are what gen_patches.py writes now
Prints the largest error of each knob, in its own units.
"""
import filecmp
import os
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import ox_params as P   # noqa: E402
import fxp              # noqa: E402
import gen_patches      # noqa: E402

SYNCED_RATES = 21           # core/Constants.h syncedRatesCount: Lfo.h recalcRate, int(value * 20)
UNITS = {   # a knob's natural span and unit, for the report (ParameterList.h)
    "Transpose": (48, "st"), "Tune": (200, "cents"), "Osc1Pitch": (48, "st"), "Osc2Pitch": (48, "st"),
    "EnvToPitchAmount": (36, "st"), "PitchBendUp": (48, "st"), "PitchBendDown": (48, "st"), "FilterCutoff": (120, "st"),
}   # the rest: % of the knob's travel


def main(obxf, dump, gen_dir):
    fails = []
    items, left = gen_patches.collect(obxf)
    root = os.path.join(obxf, gen_patches.PATCH_DIR)
    every = sorted(os.path.join(c, f) for c in os.listdir(root) for f in os.listdir(os.path.join(root, c)))
    worst = {p[0]: (0.0, "") for p in P.PARAMS if p[1] == "q"}
    names_cut = []

    for rel in every:   # all 621, the one left out of the banks too
        pr = fxp.load_file(os.path.join(root, rel))
        rec = pr.record()
        q, name, _, _ = P.unpack(rec)
        if name != pr.name:
            names_cut.append((pr.name, name))
        for i, (pid, rule, n, _) in enumerate(P.PARAMS):
            v = pr.values[pid]
            back = P.to_value(i, q[i])
            if rule == "q":
                err = abs(back - min(max(v, 0.0), 1.0))
                if err > 0.5 / n + 1e-7:
                    fails.append(f"{rel} {pid}: {v} -> {back}, more than half a step")
                if err > worst[pid][0]:
                    worst[pid] = (err, rel)
            else:
                if P.engine_index(i, v) != q[i] or P.engine_index(i, back) != q[i]:
                    fails.append(f"{rel} {pid}: {v} is choice {P.engine_index(i, v)} in OB-Xf, written back {back} "
                                 f"is {P.engine_index(i, back)}")
        for k in ("1", "2"):
            if q[P.INDEX[f"LFO{k}TempoSync"]]:
                v = pr.values[f"LFO{k}Rate"]
                back = P.to_value(P.INDEX[f"LFO{k}Rate"], q[P.INDEX[f"LFO{k}Rate"]])
                if int(P.f32(v * (SYNCED_RATES - 1))) != int(P.f32(back * (SYNCED_RATES - 1))):
                    fails.append(f"{rel} LFO{k}Rate: synced division changes ({v} -> {back})")
        again = fxp.load(fxp.write(fxp.from_record(rec, {"author": pr.author, "license": pr.license})))
        if again.record() != rec:
            fails.append(f"{rel}: written as .fxp and read again, the record differs")
        if again.version != fxp.CURRENT_VERSION or again.license != pr.license:
            fails.append(f"{rel}: the written .fxp lost its version or licence")

    # the firmware's unpacking against this
    lines = open(dump, encoding="ascii").read().splitlines()
    if len(lines) != len(items):
        fails.append(f"patch_test --dump: {len(lines)} patches, the banks have {len(items)}")
    for k, (line, (_, _, rel, pr)) in enumerate(zip(lines, items)):
        cols = line.split("\t")
        if cols[0] != P.clean_name(pr.name) or [int(x) for x in cols[1:]] != pr.q():
            fails.append(f"factory {k} ({rel}): the firmware's numbers differ from the file's")

    # the generated files are current
    with tempfile.TemporaryDirectory() as t:
        gen_patches.main([obxf, "--out", t])
        for f in sorted(os.listdir(t)):
            if not os.path.exists(os.path.join(gen_dir, f)) or not filecmp.cmp(os.path.join(t, f), os.path.join(gen_dir, f),
                                                                                 shallow=False):
                fails.append(f"{gen_dir}/{f}: not what gen_patches.py writes now: run it, then the tests again")

    print(f"\ncheck: {len(every)} files read, {len(items)} in the banks, {len(left)} left out")
    for a, b in names_cut:
        print(f"  name shortened: {a!r} -> {b!r}")
    print("  largest error of each knob (half a step at most), in its units:")
    for pid, (err, rel) in worst.items():
        span, unit = UNITS.get(pid, (100, "%"))
        if err:
            print(f"    {pid:22s} {err * span:9.5f} {unit:5s} {rel}")
    exact = [pid for pid, (err, _) in worst.items() if not err]
    if exact:
        print(f"    exact in every file: {', '.join(exact)}")
    for f in fails[:40]:
        print("FAIL " + f)
    print(f"check: {'FAILED, ' + str(len(fails)) + ' problems' if fails else 'all passed'}")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:4]))
