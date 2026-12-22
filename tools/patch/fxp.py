# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kris Bishop (bk40-home)
"""OB-Xf's .fxp patch files: read them as OB-Xf does (state/StateManager.cpp), write them back.

  python3 tools/patch/fxp.py FILE.fxp ...            what OB-X FM-1 keeps of each (name, warnings, the record in hex)
  python3 tools/patch/fxp.py --values FILE.fxp       every parameter: the file's value, the FM-1's, the engine's choice

A file is an fxProgramSet ("CcnK" .. "FPCh", fxID "OBXf") whose chunk is JUCE's copyXmlToBinary ("VC2!", the length,
the XML): an <OB-Xf> element with every parameter as an attribute, 0..1. An OB-Xd file (fxID "Obxd") is refused here:
its import (OB-Xf's ObxdImporter.cpp) comes with the library page (stage 6).
"""
import os
import struct
import sys
import xml.etree.ElementTree as ET
from xml.sax.saxutils import quoteattr

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ox_params as P   # noqa: E402

CURRENT_VERSION = "2025-12-13"     # OB-Xf's streaming version at d7b28e5 (Utils.h currentStreamingVersion)
LEGACY_UNISON_BEFORE = 0x20251213  # files older than this keep UnisonVoices on the 8-pan scale (populateProgramFromXml)
MAX_PANNINGS, MAX_VOICES = 8, 32
JUCE_XML_MAGIC = 0x21324356        # "VC2!"


class Program:
    def __init__(self):
        self.values = {p[0]: P.f32(p[3]) for p in P.PARAMS}   # Program::setToDefaultPatch
        self.name, self.author, self.license, self.category, self.project = "Init", "", "", "None", ""
        self.version = CURRENT_VERSION
        self.matrix = []      # (source, target, depth) rows of a VoiceMatrix: kept by OB-Xf, not yet by the FM-1
        self.warnings = []

    def q(self):
        return [P.to_q(i, self.values[p[0]]) for i, p in enumerate(P.PARAMS)]

    def record(self, home=(P.HOME_NONE,) * 4, flags=0):
        return P.pack(self.q(), self.name, home, flags)


def version_number(v):   # Utils.h fromHumanReadableVersion: "2025-12-13" -> 0x20251213; anything else -> 0
    if len(v) != 10 or v[4] != "-" or v[7] != "-":
        return 0
    try:
        return int(v[0:4], 16) << 16 | int(v[5:7], 16) << 8 | int(v[8:10], 16)
    except ValueError:
        return 0


def xml_of(data):
    """the <OB-Xf> element inside an .fxp's bytes (or a bare XML file's)"""
    if data[:4] == b"CcnK":
        if len(data) < 60:
            raise ValueError("too short for an fxp")
        magic, fx_id = data[8:12], data[16:20]
        if fx_id == b"Obxd":
            raise ValueError("an OB-Xd file: its import comes with the library page (stage 6)")
        if magic != b"FPCh":
            raise ValueError(f"fxp kind {magic!r}: only single programs (FPCh) are read")
        n = struct.unpack(">i", data[56:60])[0]
        chunk = data[60:60 + n]
        if len(chunk) != n or n < 0:
            raise ValueError("chunk shorter than its size")
    else:
        chunk = data
    if chunk[:4] == struct.pack("<I", JUCE_XML_MAGIC):
        n = struct.unpack("<I", chunk[4:8])[0]
        text = chunk[8:8 + n]
    else:
        text = chunk
    text = text.split(b"\0")[0]
    return ET.fromstring(text)


def load(data):
    """bytes of an .fxp -> Program, by OB-Xf's rules: missing parameters keep their defaults, older files' unison
    voices converted"""
    e = xml_of(data)
    if e.tag != "OB-Xf":
        raise ValueError(f"<{e.tag}>: not an OB-Xf patch")
    pr = Program()
    pr.version = e.attrib.get("ob-xf_version", "")
    legacy = version_number(pr.version) < LEGACY_UNISON_BEFORE
    for pid, _, _, _ in P.PARAMS:
        if pid in e.attrib:
            v = P.f32(float(e.attrib[pid]))
        else:
            v = pr.values[pid]
        if legacy and pid == "UnisonVoices":
            old = max(0, min(MAX_PANNINGS - 1, P.round_half_away(P.f32(v * (MAX_PANNINGS - 1)))))
            v = P.f32(P.f32(old) / P.f32(MAX_VOICES - 1))
        if not 0.0 <= v <= 1.0:
            pr.warnings.append(f"{pid} = {v}: outside 0..1, kept at the nearest end")
        pr.values[pid] = v
    pr.name = e.attrib.get("programName", "Init")
    pr.author = e.attrib.get("author", "")
    pr.license = e.attrib.get("license", "")
    pr.category = e.attrib.get("category", "")
    pr.project = e.attrib.get("project", "")
    vm = e.find("VoiceMatrix")
    if vm is not None:
        for r in vm:
            pr.matrix.append((r.attrib.get("source", ""), r.attrib.get("target", ""), float(r.attrib.get("depth", 0))))
    if pr.matrix:
        pr.warnings.append(f"{len(pr.matrix)} velocity / pressure matrix row(s): not yet kept by the FM-1")
    if P.clean_name(pr.name) != pr.name:
        pr.warnings.append(f"name shortened to {P.clean_name(pr.name)!r}")
    return pr


def load_file(path):
    with open(path, "rb") as f:
        return load(f.read())


def from_record(rec, meta=None):
    """a record -> Program (OB-Xf's values for the FM-1's whole numbers); meta: author, license, category, project"""
    u = P.unpack(rec)
    if u is None:
        raise ValueError("empty or unknown record")
    q, name, _, _ = u
    pr = Program()
    for i, p in enumerate(P.PARAMS):
        pr.values[p[0]] = P.to_value(i, q[i])
    pr.name = name
    for k, v in (meta or {}).items():
        setattr(pr, k, v)
    return pr


def write(pr):
    """Program -> bytes of an .fxp that OB-Xf loads (as its own files: every parameter, version, metadata)"""
    attrs = [("ob-xf_version", CURRENT_VERSION)]
    attrs += [(p[0], "%.16g" % pr.values[p[0]]) for p in P.PARAMS]
    attrs += [("voiceCount", str(MAX_VOICES)), ("programName", pr.name), ("author", pr.author),
              ("license", pr.license), ("category", pr.category), ("project", pr.project)]
    body = " ".join(f"{k}={quoteattr(v)}" for k, v in attrs)
    text = f'<?xml version="1.0" encoding="UTF-8"?>\n\n<OB-Xf {body}/>\n'.encode("utf-8")
    chunk = struct.pack("<II", JUCE_XML_MAGIC, len(text)) + text + b"\0"
    name = pr.name.encode("ascii", "replace")[:27].ljust(28, b"\0")
    head = b"CcnK" + struct.pack(">i", 0) + b"FPCh" + struct.pack(">i", 1) + b"OBXf" + struct.pack(">i", 1)
    head += struct.pack("<i", 1) + name + struct.pack(">i", len(chunk))    # (numPrograms as OB-Xf's files have it)
    return head + chunk


def _main(argv):
    values = "--values" in argv
    files = [a for a in argv if not a.startswith("--")]
    if not files:
        print(__doc__)
        return 2
    rc = 0
    for f in files:
        try:
            pr = load_file(f)
        except (OSError, ValueError, ET.ParseError) as ex:
            print(f"{f}: {ex}")
            rc = 1
            continue
        print(f"{f}: {P.clean_name(pr.name)!r} ({pr.category}, {pr.license or 'no licence'}, version {pr.version or 'none'})")
        for w in pr.warnings:
            print(f"  warning: {w}")
        if values:
            for i, p in enumerate(P.PARAMS):
                v = pr.values[p[0]]
                q = P.to_q(i, v)
                print(f"  {p[0]:22s} {v:.9f} -> q {q:5d} = {P.to_value(i, q):.9f}")
        else:
            print("  " + pr.record()[:P.REC_USED].hex())
    return rc


if __name__ == "__main__":
    sys.exit(_main(sys.argv[1:]))
