# The patch library

[Back to the front page](../README.md)

Open the **[patch library](https://bk40-home.github.io/OB-XFm-1/library.html)** (or `docs/library.html` from your own copy) in Chrome or Edge, plug the FM-1 in, **Connect** and allow MIDI. One file, nothing to install; it works offline
and sends nothing anywhere. Without an FM-1: **Sandbox**.

- **Open files / Folder** takes OB-Xf's `.fxp`, OB-Xd's `.fxp` and `.fxb`, and zips of them. An OB-Xd patch is converted as OB-Xf
  itself converts it. The 620 factory patches are built in, and the 68 a new FM-1 has in U1 (*U1 as it comes*), with their authors.
- Drag patches from above into U1 .. U8, then **Send**: only what changed is written, and each slot is read back and compared.
  Double-click plays a patch on the FM-1 without saving it.
- **Save...** gives a bank as a zip of `.fxp` files that OB-Xf opens. Save your banks before trying another firmware.
- Lift the keys to Send: it waits while something sounds. If the cable or the power goes before the read-back, the bank being written
  stays as it was.
- What the FM-1 has no room for stays in the file and is said in the details: HQ, more than 12 voices, the velocity / pressure matrix.
- **Edit ▸** (in **Patch details**, or `I`) plays the patch on the [web panel](PANEL.md). **Keep in library** there brings it back into the slot it came
  from: in U1 .. U8 a change like any other, to Send or undo (Ctrl+Z). What the FM-1 has no room for (author, licence, matrix) stays with
  it. A built-in patch can't be changed: drag it into a bank of your own first, or SAVE it from the panel. Edit needs the page served
  (`.\flash.ps1 -Serve`), not opened from disk.
- The library and the panel may both be connected: one waits while the other reads or writes (not a library opened from disk). `cpu.ps1`
  can't use the FM-1 while either page has it (Windows gives a MIDI port to one program).

After a change to `library/`, the parameters or the factory banks: `python3 tools/gen_library_page.py` (it needs
[fm1-kit](https://github.com/bk40-home/fm1-kit) beside this repo).
