<p align="center"><a href="https://bk40-home.github.io/OB-XFm-1/"><img src="assets/logo.png" width="720" alt="OB-X FM-1, OB-Xf for the M-VAVE FM-1: a resonant filter opening, from blue to yellow"></a></p>

<p align="center"><b>A big analogue-style polysynth in your FM-1: twelve voices, 620 patches, every parameter on the panel.</b></p>

<p align="center">
<a href="https://bk40-home.github.io/OB-XFm-1/"><b>Website</b></a> ·
<a href="https://bk40-home.github.io/OB-XFm-1/install/"><b>Install</b></a> ·
<a href="https://bk40-home.github.io/OB-XFm-1/panel/"><b>Play in the browser</b></a> ·
<a href="https://bk40-home.github.io/OB-XFm-1/library.html"><b>Patch library</b></a> ·
<a href="docs/PLAYING.md"><b>How to play it</b></a> ·
<a href="https://github.com/bk40-home/OB-XFm-1/releases/latest"><b>Latest release</b></a>
</p>

<table>
<tr>
<td width="33%" align="center"><a href="https://bk40-home.github.io/OB-XFm-1/install/"><img src="assets/tile-fm1.png" alt="The FM-1 with OB-X FM-1 on its screen"></a></td>
<td width="33%" align="center"><a href="https://bk40-home.github.io/OB-XFm-1/panel/"><img src="assets/tile-panel.png" alt="OB-Xf's panel in the browser"></a></td>
<td width="33%" align="center"><a href="https://bk40-home.github.io/OB-XFm-1/library.html"><img src="assets/tile-library.png" alt="The patch library: the factory patches above, your eight banks below"></a></td>
</tr>
<tr>
<td align="center" valign="top"><b><a href="https://bk40-home.github.io/OB-XFm-1/install/">Install it</a></b><br>From Chrome or Edge, over USB</td>
<td align="center" valign="top"><b><a href="https://bk40-home.github.io/OB-XFm-1/panel/">Play it now</a></b><br>The same firmware in the browser, no FM-1 needed</td>
<td align="center" valign="top"><b><a href="https://bk40-home.github.io/OB-XFm-1/library.html">Fill your banks</a></b><br>Opens OB-Xf's and OB-Xd's patch files</td>
</tr>
</table>

OB-X FM-1 is open-source firmware for the M-VAVE FM-1. It is [OB-Xf](https://github.com/surge-synthesizer/OB-Xf), the Surge Synth Team's
polysynth, rewritten in C for the FM-1's two cores and checked against OB-Xf's own code, patch by patch. It opens OB-Xf's own patch files; [what does not fit](docs/LIBRARY.md) is HQ
mode, more than 12 voices and the velocity matrix.

## Install

> **Back up first.** OB-X FM-1 keeps its banks and settings where M-Vsynth2, JT-80x0 and other firmwares keep theirs. Save those with that
> firmware's own page before you install.

1. Connect the FM-1 by USB and open the **[install page](https://bk40-home.github.io/OB-XFm-1/install/)** in Chrome or Edge on a computer.
2. Follow it. The same page can put M-VAVE's own firmware back.
3. Play: **PRESET** steps through the patches, **HOME** twice opens the list.

Installing firmware is at your own risk.

## The screens

<table>
<tr>
<td align="center"><img src="app/site/img/home.png" width="240" alt="HOME: the patch Warmth, a scope, four knobs"><br><b>HOME</b><br>The patch, a scope, four knobs</td>
<td align="center"><img src="app/site/img/list.png" width="240" alt="The patch list, on Warmth"><br><b>PATCH LIST</b><br>By bank, category or favourites</td>
<td align="center"><img src="app/site/img/filter.png" width="240" alt="FILTER: its curve and four knobs"><br><b>FILTER</b><br>Every page draws what it does</td>
</tr>
<tr>
<td align="center"><img src="app/site/img/seq.png" width="240" alt="SEQUENCER: a piano roll, with dots where a knob moves"><br><b>SEQUENCER</b><br>Records keys and knobs</td>
<td align="center"><img src="app/site/img/arp.png" width="240" alt="ARPEGGIATOR: sixteen steps, mode, rate, octave, gate"><br><b>ARPEGGIATOR</b><br>14 modes, swing, chance, hold</td>
<td align="center"><img src="app/site/img/effects.png" width="240" alt="EFFECTS: chorus, delay and reverb with their levels"><br><b>EFFECTS</b><br>Chorus, delay, plate reverb</td>
</tr>
</table>

## The synth

| | |
| --- | --- |
| **Voices** | 12, on both cores. Unison, portamento, legato, note priority, and OB-Xf's voice variation, so no two voices are quite the same |
| **Oscillators** | Two a voice: saw, pulse, triangle; sync, cross-modulation, ring modulation, noise, envelope to pitch and pulse width |
| **Filter** | OB-Xf's 2-pole, from low-pass through notch to high-pass, with band-pass and PUSH; its 4-pole, and the XPANDER modes |
| **Modulation** | Filter and amp envelopes with curve and velocity, two LFOs that can follow the tempo, vibrato |
| **Effects** | Chorus, flanger and phaser (12 types), delay to 900 ms, plate reverb with FREEZE. The same for every patch |
| **Sequencer** | One track, up to 32 bars, recorded live on top of itself: notes, knobs, mod wheel, pitch wheel, sustain. TRANSPOSE from the keys, metronome. Kept until power-off |
| **Arpeggiator** | 14 modes, 1 to 4 octaves, gate, swing, chance, hold |
| **Patches** | 620 from the factory in 19 categories, and 1,024 slots of your own in eight banks, with names and favourites. U1 starts with 68 more |
| **MIDI** | USB, Bluetooth and TRS in; clock, START and STOP, program change; USB host for a controller with its own power |
| **Screen** | Six colour themes, and a screen reader for every page |

## The panel, in the browser

<p align="center"><a href="https://bk40-home.github.io/OB-XFm-1/panel/"><img src="assets/panel.png" alt="OB-Xf's whole panel, playing '32 Rez Bass"></a></p>

**[Open the panel](https://bk40-home.github.io/OB-XFm-1/panel/)** and play: it runs the FM-1's own firmware in the page. Plug an FM-1 in and press **Link FM-1**, and the two follow
each other, knob for knob. **[More about it](docs/PANEL.md)**

## Playing it

| Button | What it does |
| --- | --- |
| **PRESET** | The next patch, on any page |
| **HOME** | The home screen; again, the patch list |
| **LFO, EDIT, ENV, SEL, FX, GLO, SEQ** | That section; again, its next page. EDIT is the oscillators, SEL the filter, GLO the settings |
| **KNOB 1 .. 4** | The four on the screen. **SELECT**: the last one again, in its finest steps |
| **ARP** | A tap: on, off. Held: its pages |
| **REC, PLAY** | Record from a bar's count-in, on any page. REC held for a second: clear the track |
| **OCT- / OCT+** | The octave. Both together: all notes off |
| **SAVE** | Name it, choose a slot, SAVE again |

**[Every button and page](docs/PLAYING.md)**

## More to read

| Page | What is in it |
| --- | --- |
| [How to play it](docs/PLAYING.md) | Every button, page and setting |
| [The patch library](docs/LIBRARY.md) | Opening files, sending banks, backing them up |
| [The web panel](docs/PANEL.md) | The simulator, linking an FM-1 |
| [Building it](docs/BUILDING.md) | Build, flash, release, and where the code is |
| [The patch format](docs/PATCHES.md) | How OB-Xf's parameters and patches are kept |
| [The port in short](docs/design/plan.md) | The stages, and how close the sound is to OB-Xf's |
| [Licences](LICENSING.md) | Who made what |

**From the same bench:** [JT-80x0](https://github.com/bk40-home/M-vance), a JP-8000-style virtual analogue, and
[M-Vsynth2](https://github.com/bk40-home/M-Vsynth2), which plays Synth1's patches. Both for the FM-1.

## Credits and licence

By Kris Bishop, GPL-3.0-only: [LICENSE](LICENSE), and [LICENSING.md](LICENSING.md) for who made what. The sound and the panel come from
[OB-Xf](https://github.com/surge-synthesizer/OB-Xf) (Surge Synth Team), after OB-Xd by Vadim Filatov. Built on
[fm1-base](https://github.com/charlesvestal/fm1-base) by Charles Vestal and [felucca-bsp](https://github.com/hugelton/felucca-bsp), from Felucca by Leo Kuroshita
(Hügelton Instruments). The arpeggiator is after [Skiff](https://github.com/illuminus5/skiff) by illuminus5, the plate reverb after hexefx's by Piotr Zapart.

The 68 patches U1 starts with: 10 by **ThePresent** (ThP Synth Presets) and 7 by **Ingo Weidner** (Ingonator), from their banks for OB-Xd, and 51 by Kris,
most of them reworked from OB-Xd patches by **J3PO** (Julian Waterfall Pollack), **Kujashi** (Schiffbauer), **Luke's Soundhouse** (Lukas Lundh) and
**Breeze**, two from OB-Xf factory patches by Saif Sameer and Black Sided Sun. Thank you all. Which is whose:
[docs/PATCHES.md](docs/PATCHES.md#the-starter-patches). The 620 factory patches' authors are in [ox_factory.tsv](app/patch/gen/ox_factory.tsv).

"Oberheim" and "OB-X" are trademarks of their owners, as are M-VAVE and FM-1. This project is not affiliated with any of them, nor with discoDSP or
the Surge Synth Team.
