#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kris Bishop (bk40-home)
"""docs/panel/layout.json and docs/panel/art: OB-Xf's panel for the web page, from OB-Xf's own files (nothing placed by hand).

  python3 tools/gen_panel.py             writes them (committed, so OB-Xf is needed only to do this again)
  python3 tools/gen_panel.py --out DIR   writes them there (tests/run_tests.sh compares)

Reads, never writes, OB-Xf's checkout (../OB-Xf, or OBXF):
  assets/binary/VectorTheme/theme.xml   where each widget is, 1150 x 576; the SVGs beside it, copied as they are
  src/editor/ObxfEditorLayout.cpp       which widget is which parameter; the two LFO pages
and ours: tools/patch/ox_params.py, and the firmware's own labels and words (tools/panel_words.c, built with cc).
It stops at anything it does not know: a widget without a place in ROLE, a parameter without exactly one widget.

Left out of the art: OB-Xf's logo (their name; the page has ours) and what only MPE, the plugin's patch list and its save
dialog use."""
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools/patch"))
import ox_params as P   # noqa: E402

OBXF = Path(os.environ.get("OBXF") or ROOT.parent / "OB-Xf")
THEME = OBXF / "assets/binary/VectorTheme"
SIZE = (1150, 576)
FLAT = {"label-filter-mode", "label-filter-options"}      # a browser draws their shadows, over the frame above: without
VOICES = 12                                     # ours (OX_VOICES): OB-Xf has LEDs for 32
# the asset of a widget whose theme.xml names none (createSpecialWidgets' names)
LABEL = {"masterBGLabel": "label-bg-master", "globalBGLabel": "label-bg-global", "filterModeLabel": "label-filter-mode",
         "filterOptionsLabel": "label-filter-options", "osc1TriangleLabel": "label-osc-triangle", "osc2TriangleLabel": "label-osc-triangle",
         "osc1PulseLabel": "label-osc-pulse", "osc2PulseLabel": "label-osc-pulse", "lfo1Wave2Label": "label-lfo-wave2",
         "lfo2Wave2Label": "label-lfo-wave2"}
# what a widget that is no parameter does here: a picture, a button of the page's, or dimmed (the firmware has no such thing)
BUTTON = {"prevPatchButton": "prev", "nextPatchButton": "next", "savePatchButton": "save", "undoPatchButton": "undo",
          "initPatchButton": "init", "groupSelectButton": "group", "lfo1SelectButton": "lfo1", "lfo2SelectButton": "lfo2", "mainMenu": "menu"}
DIM = {"mtsSettingsButton", "lockHQButton", "mpeButton", "midiLearnButton", "mpeSettingsButton", "lockBendRangeButton", "randomizePatchButton"}
TEXT = {"patchNumberMenu": "number", "patchNameLabel": "name", "aboutPage": "title"}
# never on this panel: the plugin's other pages
GONE = re.compile(r"mpe(?!Button$|SettingsButton$)|savePatch(?!Button$)|mts(StatusLabel|DynamicButton)$")


def die(s):
    raise SystemExit("gen_panel: " + s)


def registry():
    """widget -> (kind, OB-Xf's parameter ID, the asset used when theme.xml names none); LFO page -> its widgets"""
    src = (OBXF / "src/editor/ObxfEditorLayout.cpp").read_text(encoding="utf-8")
    ids = (OBXF / "src/parameter/SynthParam.h").read_text(encoding="utf-8").split("namespace ID")[1].split("namespace Name")[0]
    ids = dict(re.findall(r"\b(\w+)\s*\{\s*\"(\w+)\"", ids))
    parts = re.split(r"::(knob|button|multiState|list)Registry\(\)", src)
    out = {}
    for kind, body in zip(parts[1::2], parts[2::2]):
        body = body.split("return reg;")[0]
        for name, pid, rest in re.findall(r"\{\"(\w+)\",\s*\{ID::(\w+),([^\n]*)", body):
            pid = ids[pid]
            asset = re.findall(r"\"([\w-]+)\"", rest)
            out[name] = (kind, pid, asset[-1] if asset else None)
    lfo = {}
    for n in "12":
        m = re.search(r"makePanel\(\"lfo%sSelectButton\",\s*\{(.*?)\}\)" % n, src, re.S) or die("no LFO %s page" % n)
        lfo[n] = re.findall(r"\"(\w+)\"", m[1])
    return out, lfo


def words():
    """the firmware's labels, names, shapes and choices"""
    with tempfile.TemporaryDirectory() as t:
        exe = Path(t) / "words"
        inc = [f"-I{ROOT / 'app' / d}" for d in ("ui", "dsp", "patch", "patch/gen")]
        subprocess.run([os.environ.get("CC", "cc"), "-std=c99", "-O1", *inc, str(ROOT / "tools/panel_words.c"), str(ROOT / "app/ui/ox_pages.c"),
                        str(ROOT / "app/patch/ox_patch.c"), str(ROOT / "app/patch/gen/ox_params.c"), str(ROOT / "app/patch/gen/ox_factory.c"),
                        "-lm", "-o", str(exe)], check=True)
        text = subprocess.run([str(exe)], check=True, capture_output=True, text=True).stdout
    return [ln.split("\t")[1:] for ln in text.splitlines()]


def svg_size(pic):
    e = ET.parse(THEME / f"{pic}.svg").getroot()
    return float(e.get("width")), float(e.get("height"))


def layout():
    reg, lfo = registry()
    page = {w: int(n) for n, ws in lfo.items() for w in ws}
    root = ET.parse(THEME / "theme.xml").getroot()
    widgets, pics = [], set()
    for e in root.iter("widget"):
        a = e.attrib
        name = a["name"]
        if GONE.match(name):
            continue
        w = {"n": name, **{k: int(a[k]) for k in ("x", "y", "w", "h", "d", "fh") if k in a}}
        if "d" in w:
            w["w"] = w["h"] = w.pop("d")
        pic = a.get("pic")
        if name in reg:
            kind, pid, asset = reg[name]
            if pid not in P.INDEX:
                die(f"{name}: OB-Xf's parameter {pid} is not in ox_params.py")
            w["id"] = P.INDEX[pid]
            w["k"] = {"knob": "slider" if "fh" in w else "knob", "button": "toggle", "multiState": "multi", "list": "list"}[kind]
            pic = pic or asset
            if pid == "HQMode":
                w["dim"] = 1
        elif name in LABEL:
            w["k"], pic = "label", LABEL[name]
        elif name in BUTTON:
            w["k"], w["do"] = "button", BUTTON[name]
        elif name in DIM:
            w["k"], w["dim"] = "button", 1
        elif name in TEXT:
            w["k"] = TEXT[name]
        elif m := re.fullmatch(r"voice(\d+)LED", name):
            w["k"], w["v"] = "led", int(m[1])
            if w["v"] > VOICES:
                w["dim"] = 1
        elif m := re.fullmatch(r"select(\d+)Button", name):
            w["k"], w["v"], pic = "select", int(m[1]), "button-group-patch"
        else:
            die(f"theme.xml has a widget this script does not know: {name}")
        if name in page:
            w["page"] = page[name]
        if w["k"] in ("number", "name", "title"):
            pic = None
        if pic:
            layers = [f"{pic}-layer{i}" for i in (1, 2)] if w["k"] in ("knob", "slider") else [pic]
            w["pic"], w["sw"] = pic, svg_size(layers[0])[0]
            if w["k"] not in ("knob", "slider"):
                w["frames"] = max(1, round(svg_size(pic)[1] / w["h"]))
            pics.update(layers)
        widgets.append(w)
    seen = [w["id"] for w in widgets if "id" in w]
    if sorted(seen) != list(range(P.NPARAM)):
        die(f"not one widget a parameter: {[p[0] for i, p in enumerate(P.PARAMS) if seen.count(i) != 1]}")
    lost = set(reg) - {w["n"] for w in widgets}
    if lost:
        die(f"OB-Xf's parameters with no place in theme.xml: {sorted(lost)}")
    params = []
    for (pid, rule, n, d), (label, name, shape, *choice) in zip(P.PARAMS, words()):
        q = P.to_q(P.INDEX[pid], d)
        p = {"key": pid, "label": label, "name": name, "steps": n, "init": q, "shape": int(shape)}
        if choice:
            p["words"] = choice
        params.append(p)
    return {"from": f"OB-Xf {P.OBXF_COMMIT}, assets/binary/VectorTheme (GPL-3.0-or-later)", "w": SIZE[0], "h": SIZE[1], "voices": VOICES,
            "params": params, "widgets": widgets}, pics


def background():
    """OB-Xf's background without its logo: the paths that begin inside the widget aboutPage's place"""
    s = (THEME / "background.svg").read_text(encoding="utf-8")
    a = next(e.attrib for e in ET.parse(THEME / "theme.xml").getroot().iter("widget") if e.get("name") == "aboutPage")
    x, y, w, h = (int(a[k]) for k in "xywh")
    gone = 0

    def keep(m):
        nonlocal gone
        at = re.search(r"\bd=\"M\s*(-?[\d.]+)[ ,](-?[\d.]+)", m[0])
        if at and x <= float(at[1]) <= x + w and y <= float(at[2]) <= y + h:
            gone += 1
            return ""
        return m[0]
    s = re.sub(r"<path\b[^>]*/>\n?", keep, s)
    if gone != 6:
        die(f"background.svg: the logo was 6 paths, now {gone}: look at it before going on")
    return s.replace("<svg ", "<!-- OB-Xf's VectorTheme/background.svg without its logo (tools/gen_panel.py) -->\n<svg ", 1)


def main(argv):
    if not (THEME / "theme.xml").exists():
        die(f"no OB-Xf at {OBXF}: clone https://github.com/surge-synthesizer/OB-Xf beside this repo, or set OBXF")
    out = Path(argv[argv.index("--out") + 1]) if "--out" in argv else ROOT / "docs/panel"
    art = out / "art"
    art.mkdir(parents=True, exist_ok=True)
    data, pics = layout()
    for p in sorted(pics):
        if p in FLAT:
            s = re.sub(r" filter=\"url\(#\w+\)\"", "", (THEME / f"{p}.svg").read_text(encoding="utf-8"))
            (art / f"{p}.svg").write_text(s, encoding="utf-8", newline="\n")
        else:
            shutil.copyfile(THEME / f"{p}.svg", art / f"{p}.svg")
    (art / "background.svg").write_text(background(), encoding="utf-8", newline="\n")
    shutil.copyfile(OBXF / "assets/binary/Jersey20.ttf", art / "Jersey20.ttf")
    rows = lambda k: ",\n".join("  " + json.dumps(x) for x in data[k])     # noqa: E731  (a line each: a diff can be read)
    head = {k: v for k, v in data.items() if k not in ("params", "widgets")}
    (out / "layout.json").write_text(json.dumps(head)[:-1] + ",\n\"params\": [\n" + rows("params") + "\n],\n\"widgets\": [\n" + rows("widgets")
                                     + "\n]}\n", encoding="utf-8", newline="\n")
    print(f"gen_panel: {out}: {len(data['widgets'])} widgets, {P.NPARAM} parameters, {len(pics) + 1} pictures, "
          f"{sum(f.stat().st_size for f in art.glob('*.svg')) // 1024} KB")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
