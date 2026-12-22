# OB-X FM-1

[OB-Xf](https://github.com/surge-synthesizer/OB-Xf), the Surge Synth Team's open-source polysynth, on the M-VAVE FM-1.
Built on [fm1-base](https://github.com/charlesvestal/fm1-base). GPL-3.0-only (`LICENSING.md`).

**Status: stage 1 of 7.** This build plays no notes yet. It measures how many voices the FM-1 can play, with OB-Xf's
real oscillators and filters. The plan: `docs/design/plan.md`.

## Build and flash

`.\flash.ps1` on Windows (tests, WSL build, install). Or in WSL / Linux: `sh build.sh`, giving `app/build/obxfm1.fwsc`.
It needs the JieLi toolchain and AC79 SDK where M-Vsynth2 has them.

## The gate build

It plays every case by itself at power-on, about 35 s, and fills in a table: rows are sounds, columns are voices.

| | |
| --- | --- |
| White | average CPU, % of an audio block (highlighted above 50) |
| Grey | peak |
| OVER | voices were left out to finish in time |
| HOME | the other screen: CPU cycles a frame for each part of a voice |
| PRESET | hold one case, to hear it and read it live |
| PLAY | run the table again |

## Layout

```
app/          the firmware: app.c, fm1.toml (build settings), dsp/ (the sound: no FM-1 code, builds anywhere)
base/         fm1-base, a submodule (its own submodule: felucca-bsp)
tools/        gen_blep.py (tables from OB-Xf), compare/ (our DSP beside OB-Xf's own code)
tests/        run_tests.sh (the simulator)
```
