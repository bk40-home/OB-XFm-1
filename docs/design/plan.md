# OB-X FM-1: the plan in short

OB-Xf at `d7b28e5` (22 Dec 2026), on fm1-base at `f5a9d4f`. Signed off 22 Dec 2026.

| Stage | What |
| --- | --- |
| 1 Gate (done: 12 voices) | The real oscillators and filters, 8 / 10 / 12 voices, timed on the FM-1. 12 voices if the worst case averages 50 % or less, else the most that does |
| 2 Patches (done) | OB-Xf's 104 parameters, the `.fxp` converter, factory banks |
| **3 Voice** (this build) | Envelopes, mixer, noise, control: the first playable build, compared with OB-Xf |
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

## The whole voice (stage 3)

The same run then plays INIT and the 620 factory patches through the firmware's synth (`app/dsp/ox_synth`) and OB-Xf's whole
engine: 2.2 s of notes and chords with the wheel, the same random offsets in both. On both sides without the LFOs, unison and
HQ. A line for each patch: `build/compare/voice.tsv`.

| | Median | Worst |
| --- | --- | --- |
| Difference in each half octave, within 40 dB of the loudest | 0.03 dB | 1.2 dB (random noise through a sharp filter) |
| Level | under 0.01 dB | 1.0 dB |
| Sample by sample | -29 dB | (says nothing for the noise patches) |

`build/compare/cmp_voice K NAME` writes patch K as two WAV files to listen to (NAME_obxf.wav, NAME_fm1.wav).

By design not the same: pitch, width, cutoff and envelopes are worked out every 16 frames and ramped (a glide's curve is
allowed for, so the oscillators keep their phase); the +-1.7 Hz of noise on OB-Xf's cutoff is left out; pink noise draws
other random numbers.
