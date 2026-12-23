# Patches

OB-X FM-1 plays OB-Xf's own patches. This is how it keeps them. Stage 2 of the port
(`claude/obxfm1-port-proposal-2026-12-22.md` in the project).

## The parameters

OB-Xf has 104 sound parameters (`src/parameter/ParameterList.h`), each kept as a float 0..1. The FM-1 keeps each as a
whole number **q**. The table is `tools/patch/ox_params.py`; `tools/patch/gen_patches.py` writes it into
`app/patch/gen/ox_params.h` / `.c` for the firmware.

| Kind | q | Back to OB-Xf's 0..1 | Parameters |
|---|---|---|---|
| Knob | 0..4000 | q / 4000 (0.25, 0.3, 0.5, 0.75 exact) | 58 |
| Pitch knob | 0..4800 | q / 4800: a cent (osc pitch), 0.01 semitone (bend) | 4 |
| Env to pitch | 0..3600 | q / 3600: a cent | 1 |
| Choice | what OB-Xf's engine makes of the value | the value OB-Xf gives that choice | 41 |

A choice is read the way OB-Xf's engine reads it (`src/engine/SynthEngine.h`, the `process*` functions), so a file's
in-between values (an `EnvLegatoMode` of 0.48, say) land on the same choice OB-Xf plays: switches at 0.5 (`HQMode`
above 0.5), voices `1 + int(v * 32)`, legato `int(v * 3)`, priority `int(v * 2)`, Xpander mode and transpose rounded,
noise colour in thirds, LFO "to" switches rounded to off / on / inverted.

Two parameters go by the engine, not the list: **Transpose** is a float in the list but the engine rounds it to whole
semitones, so it is a choice of 49; **pitch bend** is a whole number in the list but the engine reads it as `v * 48`
unrounded (2.22 semitones is in the factory patches), so it is a knob in 0.01 semitones.

Precision against all 621 factory files (`sh tools/patch/check.sh`): every knob within half a step (0.0125 % of its
travel; cutoff 0.015 semitone; oscillator pitch 0.5 cent); every choice the same in OB-Xf's engine; tempo-synced LFO
rates on the same division.

## The record (format 1)

160 bytes a patch in a user bank. A factory patch keeps the first 142 (the rest is zero).

| Bytes | What |
|---|---|
| 0 | Format: 1. Anything else (0xFF: erased flash) is an empty slot, read as Init |
| 1 | Flags: bit 0 favourite |
| 2..33 | Name: 32 printable ASCII characters, NUL-padded |
| 34..37 | HOME's four knobs: a parameter number each, 0xFF = the firmware's choice |
| 38..141 | The 104 parameters' q, in ParameterList's order, each in its bits (12, 13, or 1 to 6 for a choice), least significant bit first: 832 bits |
| 142..159 | Zero. Kept for OB-Xf's velocity / pressure matrix (decision 7): 8 rows of source 3 + target 5 + depth 10 bits |

`app/patch/ox_patch.c` packs and unpacks it; `tools/patch/ox_params.py` does the same in Python and
`library/adapter-obxfm1.js` in the library page. None has any FM-1 code, so the C goes to the Teensy 4.1 as it is.

## Factory banks

Every OB-Xf factory patch with a CC0 or public-domain licence: 620 of the 621 (`Bells/Singing Noise` has no licence,
author or category: left out until Surge Synth Team says). Five banks, read-only:

| Bank | Categories | Patches |
|---|---|---|
| 1 Bass Lead | Basses, Leads, Plucks, Guitars | 120 |
| 2 Keys Perc | Keys, Organs, Mallets, Percussion | 125 |
| 3 Pads Strings | Pads, Strings, Atmospheres, Soundscapes, Voices, Bells | 126 |
| 4 Brass FX | Brass, Winds, FX, Drums | 121 |
| 5 General MIDI | General MIDI, in program order | 128 |

Within a category, by file name. The full list with authors: `app/patch/gen/ox_factory.tsv`. In the firmware: about
88 KB of flash.

One name is longer than 32 characters: *No Longer Do I Tread The Sand Barefoot* is kept as *No Longer Do I Tread The
Sand Ba*.

## User banks

Eight banks of 128 (`app/patch/ox_prog.c`, no FM-1 code: the flash is reached through five calls). A bank is 128 x 160 = 20,480
bytes, exactly five 4 KiB sectors. There are nine places for eight banks, 0x97000 .. 0xC3FFF, so one is always free; the **map**, a
small store object, says which place holds which bank. Without a map (a new FM-1, another firmware's data) every bank is empty, and
nothing is erased until the first save.

| A save into | Does | The power cut in it leaves |
|---|---|---|
| a slot never used | writes the record where it is, its first byte last. No erase | the slot empty |
| a slot that holds a patch (a star, too) | writes the whole bank, changed, into the free place, reads it back, then saves the map | the old bank |

Many slots at once (the library page): `ox_prog_put` lays them aside in the free place, `ox_prog_end` adds the slots not put and
saves the map. A bank of 128 costs one erase of a bank, not 128; until the end it reads as it was, and a power cut leaves it so.

`tests/prog_test.c` does 700 saves and cuts the power in 200 of them, then 400 batches, cut in 195. A bank's place changes at each such save, which spreads the
wear over the nine.

| Store object | At | |
|---|---|---|
| Map | 0xD8000 | `OBJ_BANKS` |
| Settings | 0xDA000 | `OBJ_SET`: tempo, clock, channel, UNI MAX, theme, Bluetooth, velocity curve, the program, the factory patches' stars |
| Panel calibration, Bluetooth's address | 0xDC000, 0xDE000 | fm1-base's |

A user patch's star is flag bit 0 of its record. A copy saved elsewhere starts without one.

That area is the one M-Vsynth2 and JT-80x0 save into. **Back up their banks first.**

## Tools

| | |
|---|---|
| `python3 tools/patch/fxp.py FILE.fxp` | What OB-X FM-1 keeps of a file: name, warnings, the record. `--values`: every parameter |
| `python3 tools/patch/gen_patches.py [OB-Xf]` | Writes `app/patch/gen/` (the table and the factory banks) |
| `sh tools/patch/check.sh [OB-Xf]` | All 621 files there and back; the firmware's unpacking against Python's; `app/patch/gen/` current |
| `sh tools/compare/run.sh [OB-Xf]` | Also: the table against OB-Xf's own parameter list (IDs, order, ranges, defaults) |
| `sh tests/run_tests.sh` | The record's and the banks' own checks (`tests/patch_test.c`, `prog_test.c`), no OB-Xf needed |

`fxp.py` writes `.fxp` files too (`fxp.write`), as OB-Xf's own. It refuses an OB-Xd file (fxID `Obxd`): the library page reads those.

## The library page

`docs/library.html`: `library/adapter-obxfm1.js` on fm1-kit's page. Its SysEx is described in `app/ui/ox_library.c`.

- **OB-Xd** `.fxp` and `.fxb` are converted after OB-Xf's `ObxdImporter.cpp`. `tests/data` holds made-up OB-Xd programs and what
  OB-Xf's own importer, compiled, makes of them (`tools/compare/dump_obxd.cpp`, in `run.sh`); `tests/library_test.js` compares. A bank's
  programs keep their slots; its unused ones ("Default") are empty slots.
- **A saved `.fxp`** has OB-Xf's own values if the patch came from a file (not rounded to the FM-1's steps), its author, licence,
  category and matrix. Two attributes are ours, and OB-Xf passes over them: `fm1_home` (HOME's knobs) and `fm1_fav` (the star).
  A patch read back from the FM-1 has none of the author, licence, category or matrix: keep the files.
