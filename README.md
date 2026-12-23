# OB-X FM-1

[OB-Xf](https://github.com/surge-synthesizer/OB-Xf), the Surge Synth Team's open-source polysynth, on the M-VAVE FM-1.
Built on [fm1-base](https://github.com/charlesvestal/fm1-base). GPL-3.0-only (`LICENSING.md`).

**Status: stage 3 of 7.** It plays: OB-Xf's voice, 12 at most on two cores, with the 620 factory patches. Not in it yet: the
LFOs, vibrato, unison and note priority (stage 4), the pages and SAVE (stage 5). The plan: `docs/design/plan.md`.

## Build and flash

`.\flash.ps1` on Windows (tests, WSL build, install). Or in WSL / Linux: `sh build.sh`, giving `app/build/obxfm1.fwsc`.
It needs the JieLi toolchain and AC79 SDK where M-Vsynth2 has them.

## Playing it

| | |
| --- | --- |
| Keys | play, with velocity; OCT- / OCT+ the octave. MIDI over USB and TRS: notes, sustain, pitch wheel |
| PRESET / SELECT | the factory patches / the five banks |
| K1 .. K4 | cutoff, resonance, filter envelope, release (not saved) |
| HOME | OB-Xf's Init patch |
| GLO, PLAY | the test patch (the dearest voice there is); a chord of 12 notes, held until PLAY again |

The bottom lines measure: the render's average and peak over a second in % of a block, the voices sounding, LIMIT while the
limiter works, voices LEFT OUT to finish in time (should stay 0), the second core's stack.

## Layout

```
app/          the firmware: app.c, fm1.toml (build settings)
app/dsp/      the sound, no FM-1 code, builds anywhere: ox_osc, ox_filter, ox_env (each on its own), ox_sound (a patch in the
              engine's units), ox_voice, ox_synth (12 voices), ox_limit
app/patch/    OB-Xf's parameters, the patch record, the factory banks (docs/PATCHES.md)
base/         fm1-base, a submodule (its own submodule: felucca-bsp)
tools/        gen_blep.py (tables from OB-Xf), patch/ (.fxp files), compare/ (our sound beside OB-Xf's own code)
tests/        run_tests.sh: the patch record, the synth on its own, the simulator
```
