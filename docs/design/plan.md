# OB-X FM-1: the plan in short

OB-Xf at `d7b28e5` (22 Dec 2026), on fm1-base at `f5a9d4f`. Signed off 22 Dec 2026.

| Stage | What |
| --- | --- |
| **1 Gate** (this build) | The real oscillators and filters, 8 / 10 / 12 voices, timed on the FM-1. 12 voices if the worst case averages 50 % or less, else the most that does |
| 2 Patches | OB-Xf's 104 parameters, the `.fxp` converter, factory banks |
| 3 Voice | Envelopes, mixer, noise, control: the first playable build, compared with OB-Xf |
| 4 Modulation and voices | LFOs, vibrato, voice variation, portamento, unison (with a UNI MAX setting), priority, legato |
| 5 Screens | Pages, HOME, bank browser, SAVE |
| 6 Web | Patch library with `.fxp` and OB-Xd import, an OB-Xf-style panel |
| 7 Release | |

Not ported: HQ (2 x) mode, more than 12 voices. Later: effects and an arpeggiator as global extras, off by default.

## How close the sound code is (stage 1)

`sh tools/compare/run.sh ../OB-Xf` plays the same input through `app/dsp` and OB-Xf's own scalar code, at fixed pitch
and cutoff. Difference below OB-Xf's output:

| | Best | Worst |
| --- | --- | --- |
| Oscillators, 43 cases (every wave pair, sync, cross-mod, ring) | -144 dB | -56 dB |
| Filters, 123 cases (both types, every mode) | -116 dB | -53 dB (2-pole PUSH, self-oscillating) |
