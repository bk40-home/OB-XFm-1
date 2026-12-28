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

## The starter patches

U1 is not empty on a new FM-1: it holds 68 patches: 17 from OB-Xd's community, 51 by Kris, most reworked from its patches. They are read from the firmware
(`app/patch/gen/ox_starter.c`, whole records) for as long as U1 has no place of its own in flash, so nothing is written to put them there. The
first save or Send into U1 takes them along; from then on they are yours to change or empty, and they do not come back. An FM-1 with patches
saved in U1 keeps those until BANKS on GLOBAL 2 is used (`ox_prog_renew`: NEW U1, or CLEAR ALL for all eight); the library page has them as a source, *U1 as it comes*.

| U1 | Patch | By | From |
|---|---|---|---|
| 001 | PAD - Golden Hour | Kris Bishop, after PAD - Oberheim 1981 by J3PO | J3PO Gold Bank, reworked |
| 002 | PAD - Endless Chord | Kris Bishop, after PAD - Play a Long Chord by J3PO | J3PO Gold Bank, reworked |
| 003 | BASS - Peat Bog | Kris Bishop, after BASS - Moogie Pluck by J3PO | J3PO Gold Bank, reworked |
| 004 | BASS - Low Tide | Kris Bishop, after BASS - Wide Low One by J3PO | J3PO Gold Bank, reworked |
| 005 | PLUCK - Brass Bells | Kris Bishop, after PLUCK - 80s Bells by J3PO | J3PO Gold Bank, reworked |
| 006 | POLY - Long Shadows | Kris Bishop, after POLY - Long Decay Plucks by J3PO | J3PO Gold Bank, reworked |
| 007 | FX - Launch Window | Kris Bishop, after FX - Modulated Riser by J3PO | J3PO Gold Bank, reworked |
| 008 | FX - Trapdoor | Kris Bishop, after FX - Wide Sub Drop by J3PO | J3PO Gold Bank, reworked |
| 009 | LEAD - Bramble | Kris Bishop, after Huckleberry by J3PO | J3PO Factory, reworked |
| 010 | BRASS - Dusk Parade | Kris Bishop, after Subdivide by J3PO | J3PO Factory, reworked |
| 011 | BRASS - Savanna | Kris Bishop, after Africa by J3PO | J3PO Factory, reworked |
| 012 | BASS - Low Rider | Kris Bishop, after West Coast Gangsta Bass by J3PO | J3PO Factory, reworked |
| 013 | ThP BS Acid Buzzsaw 02 | ThePresent (ThP Synth Presets) | The Bass Project |
| 014 | ThP BS Agressive Wubber 01 | ThePresent (ThP Synth Presets) | The Bass Project |
| 015 | ThP BS Elektro Bass 04 | ThePresent (ThP Synth Presets) | The Bass Project |
| 016 | ThP BS Growling Bass Attack 02 | ThePresent (ThP Synth Presets) | The Bass Project |
| 017 | ThP BS Hard Attack | ThePresent (ThP Synth Presets) | The Bass Project |
| 018 | ThP BS Mini D Bass 04 | ThePresent (ThP Synth Presets) | The Bass Project |
| 019 | ThP BS Pulse Bass Att 04 | ThePresent (ThP Synth Presets) | The Bass Project |
| 020 | ThP BS Pulse Bass Att 05 | ThePresent (ThP Synth Presets) | The Bass Project |
| 021 | ThP BS Pulse Sub Att 03 | ThePresent (ThP Synth Presets) | The Bass Project |
| 022 | ThP BS Rubber House | ThePresent (ThP Synth Presets) | The Bass Project |
| 023 | Horny OBX IW | Ingo Weidner (Ingonator) | IW Bank 1, raised to 12 voices |
| 024 | Influx Strings IW | Ingo Weidner (Ingonator) | IW Bank 1, raised to 12 voices |
| 025 | Rez Sweep Pd 1 IW | Ingo Weidner (Ingonator) | IW Bank 1, raised to 12 voices |
| 026 | Sync Lead 1 IW | Ingo Weidner (Ingonator) | IW Bank 1 |
| 027 | POLY - Eighties Stack | Kris Bishop, after 80ties Poly by Kujashi | Kujashi, reworked |
| 028 | POLY - Dice Roll | Kris Bishop | new |
| 029 | FX - Distant Siren | Kris Bishop, after Alien siren (Hold) by Kujashi | Kujashi, reworked |
| 030 | STR - Cold Orbit | Kris Bishop, after Alien Strings by Kujashi | Kujashi, reworked |
| 031 | BRASS - Section Chords | Kris Bishop, after Analog Brass (Chrds) by Kujashi | Kujashi, reworked |
| 032 | PAD - Cinder Sky | Kris Bishop, after CS80 Pad by Kujashi | Kujashi, reworked |
| 033 | LEAD - Black Leather | Kris Bishop, after Depeche Lead by Kujashi | Kujashi, reworked |
| 034 | BRASS - Last Fanfare | Kris Bishop, after Europe by Kujashi | Kujashi, reworked |
| 035 | BRASS - Bounce | Kris Bishop, after Jump by Kujashi | Kujashi, reworked |
| 036 | LEAD - Ladder Climber | Kris Bishop, after Like a Moog by Kujashi | Kujashi, reworked |
| 037 | LEAD - Lone Wire | Kris Bishop, after LonelyGuitar(MWpl.solo) by Kujashi | Kujashi, reworked |
| 038 | PAD - Deep Loch | Kris Bishop, after Obi Pad by Kujashi | Kujashi, reworked |
| 039 | PAD - Slow Bloom | Kris Bishop, after Obie Pad 2 by Kujashi | Kujashi, reworked |
| 040 | STR - Paper Strings | Kris Bishop, after Old Stringmachine by Kujashi | Kujashi, reworked |
| 041 | POLY - Breathing Air | Kris Bishop, after Oxygene by Kujashi | Kujashi, reworked |
| 042 | PAD - Childhood Resonance | Kris Bishop, after Childhood by Black Sided Sun | OB-Xf factory F3 007, reworked |
| 043 | FX - Circuit Weather | Kris Bishop, after Sequential Texture by Kujashi | Kujashi, reworked |
| 044 | PAD - Falling Glass | Kris Bishop, after Seventh Sign BS by Kujashi | Kujashi, reworked |
| 045 | PAD - Cloudbank | Kris Bishop, after Slow Pad by Kujashi | Kujashi, reworked |
| 046 | POLY - Tidewater | Kris Bishop, after Slow PWM Poly by Kujashi | Kujashi, reworked |
| 047 | STR - Long Hall | Kris Bishop, after Slow Stringensemble by Kujashi | Kujashi, reworked |
| 048 | LEAD - Torn Sync | Kris Bishop, after Sync Beast by Kujashi | Kujashi, reworked |
| 049 | BRASS - Horizon | Kris Bishop, after Vangelis Brass (MW) by Kujashi | Kujashi, reworked |
| 050 | KEYS - Slow Hymn | Kris Bishop, after Vangelis Hymn by Kujashi | Kujashi, reworked |
| 051 | PAD - Attic Light | Kris Bishop, after Vintage Pad by Kujashi | Kujashi, reworked |
| 052 | LEAD - Razor Wave | Kris Bishop, after Wave Lead var3 by Kujashi | Kujashi, reworked |
| 053 | BASS - Ignitor Stomp | Kris Bishop, after Ignitor by Saif Sameer | OB-Xf factory F1 019, reworked |
| 054 | LEAD - Neon Runner | Kris Bishop, after Axel_LEAD by Luke's Soundhouse | Luke's Soundhouse 80s & Synthwave, reworked |
| 055 | POLY - Night Drive Stab | Kris Bishop, after Axel_STAB CHORDS by Luke's Soundhouse | Luke's Soundhouse 80s & Synthwave, reworked |
| 056 | KEYS - Grit Machine | Kris Bishop, after HALEN why can't by Luke's Soundhouse | Luke's Soundhouse 80s & Synthwave, reworked |
| 057 | STR - Motorway | Kris Bishop, after Cars by Luke's Soundhouse | Luke's Soundhouse 80s & Synthwave, reworked |
| 058 | BRASS - Marching On | Kris Bishop, after Lead_Sweet Dreams by Luke's Soundhouse | Luke's Soundhouse 80s & Synthwave, reworked |
| 059 | PAD - Drifting Lens | Kris Bishop, after Pad Oscillator by Luke's Soundhouse | Luke's Soundhouse 80s & Synthwave, reworked |
| 060 | KEYS - Stage Piano | Kris Bishop, after Piano 2 mks20 by Luke's Soundhouse | Luke's Soundhouse 80s & Synthwave, reworked |
| 061 | PLUCK - Tin Bells | Kris Bishop, after Pulse Bells by Luke's Soundhouse | Luke's Soundhouse 80s & Synthwave, reworked |
| 062 | BASS - Shy Robot | Kris Bishop, after Shy Analog by Luke's Soundhouse | Luke's Soundhouse 80s & Synthwave, reworked |
| 063 | PLUCK - Fjord | Kris Bishop, after Take on me_Layer 1 by Luke's Soundhouse | Luke's Soundhouse 80s & Synthwave, reworked |
| 064 | PLUCK - Fjord Glass | Kris Bishop, after Take on me_Layer 2 by Luke's Soundhouse | Luke's Soundhouse 80s & Synthwave, reworked |
| 065 | BRASS - Stone Wall | Kris Bishop, after BzSEM_Brass_1 by Breeze | KVR Community Bank - Part 1, reworked |
| 066 | Acidic Bass 2 IW | Ingo Weidner (Ingonator) | IW Bank 1 |
| 067 | BP Strings 1 IW | Ingo Weidner (Ingonator) | IW Bank 1, raised to 12 voices |
| 068 | Dont Jump IW | Ingo Weidner (Ingonator) | IW Bank 1, raised to 12 voices |

A patch "after" another started from its settings and was changed; the 17 others are their banks' own, converted as the library page does.
Patches made for 2 to 8 voices use the FM-1's 12 here, but for those that are one voice, or that have no more voices than their unison takes.
The list is `tools/patch/starters.tsv`; after a change, `python3 tools/patch/gen_starters.py`, then `python3 tools/gen_library_page.py`.

## User banks

Eight banks of 128 (`app/patch/ox_prog.c`, no FM-1 code: the flash is reached through five calls). A bank is 128 x 160 = 20,480
bytes, exactly five 4 KiB sectors. There are nine places for eight banks, 0x97000 .. 0xC3FFF, so one is always free; the **map**, a
small store object, says which place holds which bank. Without a map (a new FM-1, another firmware's data) every bank is empty but U1
(above), and nothing is erased until the first save.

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
