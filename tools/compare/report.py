# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kris Bishop (bk40-home)
"""cmp_voice's lines in short (tools/compare/run.sh): report.py voice.tsv; exits 1 unless all 621 are there and pass"""
import statistics as st
import sys

rows = [r.rstrip("\n").split("\t") for r in open(sys.argv[1])]
num = [[float(x) for x in r[1:7]] for r in rows]
over = [r for r in rows if r[7] == "OVER"]
loose = [r for r in rows if r[7] == "loose"]
for r in over + loose:
    print(f"{r[7]:5} {r[0]:>3} {r[8]:32} null {r[1]} level {r[2]} bands {r[3]} / {r[4]} dB; OB-Xf from itself {r[6]}")
print(f"the whole synth, INIT and {len(rows) - 1} factory patches: {len(over)} over, {len(loose)} past 1 dB but passed for their own randomness")
print(f"  half-octave bands: median of the means {st.median(n[2] for n in num):.3f} dB; under 0.5 dB: {sum(n[2] < 0.5 for n in num)};"
      f" level: median {st.median(abs(n[1]) for n in num):.3f} dB, worst {max(abs(n[1]) for n in num):.3f}")
print(f"  sample by sample: median {st.median(n[0] for n in num):.1f} dB")
sys.exit(bool(over) or len(rows) != 621)
