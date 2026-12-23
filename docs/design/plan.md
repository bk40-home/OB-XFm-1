# OB-X FM-1: the plan in short

OB-Xf at `d7b28e5` (22 Dec 2026), on fm1-base at `f5a9d4f`. Signed off 22 Dec 2026.

| Stage | What |
| --- | --- |
| 1 Gate (done: 12 voices) | The real oscillators and filters, 8 / 10 / 12 voices, timed on the FM-1. 12 voices if the worst case averages 50 % or less, else the most that does |
| 2 Patches (done) | OB-Xf's 104 parameters, the `.fxp` converter, factory banks |
| 3 Voice (done) | Envelopes, mixer, noise, control: the first playable build, compared with OB-Xf |
| 4 Modulation and voices (done) | LFOs, vibrato, voice variation, portamento, unison (with a UNI MAX setting), priority, legato |
| 5 Screens (done) | Pages, HOME, bank browser, SAVE, favourites, tempo and MIDI clock, Bluetooth MIDI |
| 6 Web (done) | Patch library with `.fxp` and OB-Xd import; OB-Xf's panel with its simulator and its link to the FM-1; Edit and Keep between them |
| **After 6** (signed off 23 Dec 2026) | B1 the patch list (done), F1 / F2 chorus, delay, reverb (global; done), S1 the sequencer (done), A1 JT-80x0's arpeggiator in place of S2's clips (Kris, 23 Dec), W1 dropped: effects, sequencer and arpeggiator stay on the FM-1 only (Kris, 23 Dec) |
| **7 Release** (ready, 23 Dec) | `release.yml` builds, tests and signs the package on a tag; `pages.yml` puts up the site: install page, panel, library |

Not ported: HQ (2 x) mode, more than 12 voices. Later: effects and an arpeggiator as global extras, off by default.

## How close the sound code is (stage 1)

`sh tools/compare/run.sh ../OB-Xf` plays the same input through `app/dsp` and OB-Xf's own scalar code, at fixed pitch
and cutoff. Difference below OB-Xf's output:

| | Best | Worst |
| --- | --- | --- |
| Oscillators, 43 cases (every wave pair, sync, cross-mod, ring) | -144 dB | -56 dB |
| Filters, 123 cases (both types, every mode) | -116 dB | -53 dB (2-pole PUSH, self-oscillating) |

## The whole synth (stage 4)

The same run then plays random keys and pedal through the voice allocation (180,000 events in 600 settings: the same voice
holds the same key as OB-Xf's, every time), and INIT and the 620 factory patches through the firmware's synth
(`app/dsp/ox_synth`) and OB-Xf's whole engine: 2.2 s of notes, chords, pitch and mod wheel, with the same random offsets, LFO
random numbers and starting phases. LFOs, vibrato, unison and priorities are in; on both sides 12 voices at most, 120 bpm and
no HQ mode. A line for each patch: `build/compare/voice.tsv`.

| | Median | Worst |
| --- | --- | --- |
| Difference in each half octave, within 40 dB of the loudest | 0.08 dB; 601 of 621 under 0.5 dB | 1.5 dB |
| Level | under 0.01 dB | 0.5 dB |
| Sample by sample | -25 dB | (says nothing for the noise patches) |

The limit is 1 dB (1.5 for pink noise) in both. A patch over it is played by OB-Xf again with other noise, and allowed 1.5 x
OB-Xf's distance from itself more. Four need that: 2077 Lead, Die Alone, Glitch Heart, Snare 4.

`build/compare/cmp_voice K NAME` writes patch K as two WAV files to listen to (NAME_obxf.wav, NAME_fm1.wav).

By design not the same: pitch, width, cutoff and envelopes are worked out every 16 frames and ramped (a glide's curve is
allowed for, so the oscillators keep their phase); the +-1.7 Hz of noise on OB-Xf's cutoff is left out; pink noise draws
other random numbers; the oscillators' pitch jitter is drawn once a block instead of every frame, a quarter of the size, so it
wanders as far.
