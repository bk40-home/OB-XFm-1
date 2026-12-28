# OB-X FM-1

[OB-Xf](https://github.com/surge-synthesizer/OB-Xf), the Surge Synth Team's open-source polysynth, on the M-VAVE FM-1: twelve voices, every
parameter on the panel, and its 620 factory patches built in.

![HOME: the patch Warmth, its place F3 060, a scope, and four knobs: cutoff, resonance, envelope amount, release](img/home.png "HOME, a chord held")

This is version {{VERSION}}, free software. You install it at your own risk, and the installer can put M-VAVE's own firmware back.

**Back up first.** OB-X FM-1 keeps its banks where M-Vsynth2, JT-80x0 and other firmwares keep theirs. Save those with that firmware's own page before
you install.

- [Install](install/) it from Chrome or Edge, with the FM-1 connected by USB.
- [Play it in the browser](panel/): OB-Xf's panel, running the same code as the FM-1. Linked to an FM-1, it edits the real one.
- [Patch library](library.html): open OB-Xf's and OB-Xd's patch files, fill your eight banks, send them and read them back.
- [How to play it](https://github.com/bk40-home/OB-XFm-1/blob/main/docs/PLAYING.md): every button and page.
- [Download {{PKG}}](firmware/{{PKG}}) to use the command-line installer: `python3 base/tools/fm1_install.py {{PKG}}`.

## What is in it

- The voice: OB-Xf's oscillators with sync and cross-modulation, its 2 and 4 pole filters and XPANDER, two envelopes, two LFOs, vibrato, unison and
  voice variation, checked against OB-Xf's own code patch by patch.
- 1,024 slots of your own in eight banks, with names and favourites. The first starts with 68 more patches.
- Chorus, delay and plate reverb, the same for every patch.
- A one-track sequencer to record on, with a metronome. What you record stays until the power goes off.
- An arpeggiator with 14 modes.
- MIDI over USB, Bluetooth and TRS, with clock; a screen reader for every page.

![FILTER: its curve, cutoff, resonance, envelope amount, key tracking](img/filter.png "SEL: the filter")

![EFFECTS: chorus, delay and reverb with their levels](img/effects.png "FX: the effects")

![ARPEGGIATOR: sixteen steps, mode, rate, octave, gate](img/arp.png "ARP: the arpeggiator")

## Credits

By Kris Bishop, under the GPL-3.0. The sound and the panel come from OB-Xf (Surge Synth Team), after OB-Xd by Vadim Filatov. It's built on fm1-base by
Charles Vestal and felucca-bsp, from Felucca by Leo Kuroshita, Hügelton Instruments. The arpeggiator is after Skiff by illuminus5, the plate reverb
after hexefx's by Piotr Zapart. The 68 patches U1 starts with are by ThePresent (ThP Synth Presets), Ingo Weidner
(Ingonator), and Kris after J3PO (Julian Waterfall Pollack), Kujashi (Schiffbauer), Luke's Soundhouse (Lukas Lundh), Breeze and others. [Source](https://github.com/bk40-home/OB-XFm-1), [licences](licences/).

"Oberheim" and "OB-X" are trademarks of their owners, as are M-VAVE and FM-1. This project is not affiliated with any of them, nor with discoDSP or the
Surge Synth Team.
