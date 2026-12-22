# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kris Bishop (bk40-home)
"""OB-X FM-1's parameter table: OB-Xf's 104 sound parameters, in ParameterList.h's order, and how each is kept.

OB-Xf keeps every parameter as a float 0..1 (its "normalised" value). The FM-1 keeps each as a whole number q:
  - a knob:   q = 0..steps, the value q / steps (steps chosen so the value's natural unit lands on whole steps:
              cents for pitch, 0.01 semitone for bend; 4000 elsewhere, so 0.25, 0.3, 0.5 and 0.75 are exact)
  - a choice: q = what OB-Xf's engine makes of the value (SynthEngine.h's process* functions), and back to the value
              OB-Xf itself gives that choice (natural - min) / (max - min). Its rule says how the engine reads it.

Each row: (streaming ID, rule, n, OB-Xf's default as a 0..1 value)
  rule "q"      a knob, n = steps
  rule "ge"     a switch, on when the value >= 0.5                       (n = 1)
  rule "gt"     a switch, on when the value >  0.5 (processHQMode)       (n = 1)
  rule "floor"  int(value * k), at most n: k = FLOOR_K[id]  (Polyphony, UnisonVoices: voices - 1; NotePriority; EnvLegatoMode)
  rule "round"  juce::roundToInt(value * n)                 (FilterXpanderMode)
  rule "transp" juce::roundToInt((value * 2 - 1) * 24) + 24 (Transpose: whole semitones)
  rule "thirds" < 1/3, < 2/3, else                          (NoiseColor: Voice.h setNoiseColor)
  rule "tri"    std::round(value * 2)                       (LFO "to" switches: off, on, inverted)

Checked against OB-Xf itself (IDs, order, ranges, defaults) by tools/compare/run.sh (dump_params.cpp).
"""
import math
import struct

OBXF_COMMIT = "d7b28e5"   # the OB-Xf this table was read against

# fmt: off
PARAMS = [
    # MASTER
    ("Volume",             "q",      4000, 0.5),
    ("Transpose",          "transp", 48,   0.5),
    ("Tune",               "q",      4000, 0.5),
    # GLOBAL
    ("Polyphony",          "floor",  31,   7 / 31),
    ("HQMode",             "gt",     1,    0.0),
    ("UnisonVoices",       "floor",  31,   7 / 31),
    ("Portamento",         "q",      4000, 0.0),
    ("Unison",             "ge",     1,    0.0),
    ("UnisonDetune",       "q",      4000, 0.25),
    ("EnvLegatoMode",      "floor",  3,    0.0),
    ("NotePriority",       "floor",  2,    0.0),
    ("VoiceReassign",      "ge",     1,    0.0),
    # OSCILLATORS
    ("Osc1Pitch",          "q",      4800, 0.5),
    ("Osc2Detune",         "q",      4000, 0.0),
    ("Osc2Pitch",          "q",      4800, 0.5),
    ("Osc2Keytrack",       "ge",     1,    1.0),
    ("Osc1SawWave",        "ge",     1,    1.0),
    ("Osc1PulseWave",      "ge",     1,    0.0),
    ("Osc2SawWave",        "ge",     1,    1.0),
    ("Osc2PulseWave",      "ge",     1,    0.0),
    ("OscPW",              "q",      4000, 0.0),
    ("Osc2PWOffset",       "q",      4000, 0.0),
    ("EnvToPitchAmount",   "q",      3600, 0.0),
    ("EnvToPitchBothOscs", "ge",     1,    1.0),
    ("EnvToPitchInvert",   "ge",     1,    0.0),
    ("EnvToPWAmount",      "q",      4000, 0.0),
    ("EnvToPWBothOscs",    "ge",     1,    1.0),
    ("EnvToPWInvert",      "ge",     1,    0.0),
    ("OscCrossmod",        "q",      4000, 0.0),
    ("OscSync",            "ge",     1,    0.0),
    ("OscBrightness",      "q",      4000, 1.0),
    # MIXER
    ("Osc1Mix",            "q",      4000, 1.0),
    ("Osc2Mix",            "q",      4000, 0.0),
    ("RingModMix",         "q",      4000, 0.0),
    ("NoiseMix",           "q",      4000, 0.0),
    ("NoiseColor",         "thirds", 2,    0.0),
    # CONTROL (the engine reads bend as value * 48, not rounded: 2.22 semitones is in the factory patches)
    ("PitchBendUp",        "q",      4800, 2 / 48),
    ("PitchBendDown",      "q",      4800, 2 / 48),
    ("BendOsc2Only",       "ge",     1,    0.0),
    ("VibratoWave",        "ge",     1,    0.0),
    ("VibratoRate",        "q",      4000, 0.3),
    # FILTER
    ("FilterCutoff",       "q",      4000, 1.0),
    ("FilterResonance",    "q",      4000, 0.0),
    ("FilterEnvAmount",    "q",      4000, 0.0),
    ("FilterKeyFollow",    "q",      4000, 0.0),
    ("FilterMode",         "q",      4000, 0.0),
    ("Filter2PoleBPBlend", "ge",     1,    0.0),
    ("Filter2PolePush",    "ge",     1,    0.0),
    ("Filter4PoleMode",    "ge",     1,    0.0),
    ("Filter4PoleXpander", "ge",     1,    0.0),
    ("FilterXpanderMode",  "round",  14,   0.0),
    # LFO 1
    ("LFO1TempoSync",      "ge",     1,    0.0),
    ("LFO1Rate",           "q",      4000, 0.5),
    ("LFO1ModAmount1",     "q",      4000, 0.0),
    ("LFO1ModAmount2",     "q",      4000, 0.0),
    ("LFO1Wave1",          "q",      4000, 0.0),
    ("LFO1Wave2",          "q",      4000, 0.5),
    ("LFO1Wave3",          "q",      4000, 0.5),
    ("LFO1PW",             "q",      4000, 0.0),
    ("LFO1ToOsc1Pitch",    "tri",    2,    0.0),
    ("LFO1ToOsc2Pitch",    "tri",    2,    0.0),
    ("LFO1ToFilterCutoff", "tri",    2,    0.0),
    ("LFO1ToOsc1PW",       "tri",    2,    0.0),
    ("LFO1ToOsc2PW",       "tri",    2,    0.0),
    ("LFO1ToVolume",       "tri",    2,    0.0),
    # LFO 2
    ("LFO2TempoSync",      "ge",     1,    0.0),
    ("LFO2Rate",           "q",      4000, 0.5),
    ("LFO2ModAmount1",     "q",      4000, 0.0),
    ("LFO2ModAmount2",     "q",      4000, 0.0),
    ("LFO2Wave1",          "q",      4000, 0.0),
    ("LFO2Wave2",          "q",      4000, 0.5),
    ("LFO2Wave3",          "q",      4000, 0.5),
    ("LFO2PW",             "q",      4000, 0.0),
    ("LFO2ToOsc1Pitch",    "tri",    2,    0.0),
    ("LFO2ToOsc2Pitch",    "tri",    2,    0.0),
    ("LFO2ToFilterCutoff", "tri",    2,    0.0),
    ("LFO2ToOsc1PW",       "tri",    2,    0.0),
    ("LFO2ToOsc2PW",       "tri",    2,    0.0),
    ("LFO2ToVolume",       "tri",    2,    0.0),
    # FILTER ENVELOPE
    ("FilterEnvAttack",    "q",      4000, 0.0),
    ("FilterEnvDecay",     "q",      4000, 0.0),
    ("FilterEnvSustain",   "q",      4000, 1.0),
    ("FilterEnvRelease",   "q",      4000, 0.0),
    ("FilterEnvAttackCurve", "q",    4000, 0.0),
    ("VelToFilterEnv",     "q",      4000, 0.0),
    ("FilterEnvInvert",    "ge",     1,    0.0),
    # AMPLIFIER ENVELOPE
    ("AmpEnvAttack",       "q",      4000, 0.0),
    ("AmpEnvDecay",        "q",      4000, 0.0),
    ("AmpEnvSustain",      "q",      4000, 1.0),
    ("AmpEnvRelease",      "q",      4000, 0.0),
    ("AmpEnvAttackCurve",  "q",      4000, 0.0),
    ("VelToAmpEnv",        "q",      4000, 0.0),
    # VOICE VARIATION
    ("PortamentoSlop",     "q",      4000, 0.25),
    ("FilterSlop",         "q",      4000, 0.25),
    ("EnvelopeSlop",       "q",      4000, 0.25),
    ("LevelSlop",          "q",      4000, 0.25),
    ("PanVoice1",          "q",      4000, 0.5),
    ("PanVoice2",          "q",      4000, 0.5),
    ("PanVoice3",          "q",      4000, 0.5),
    ("PanVoice4",          "q",      4000, 0.5),
    ("PanVoice5",          "q",      4000, 0.5),
    ("PanVoice6",          "q",      4000, 0.5),
    ("PanVoice7",          "q",      4000, 0.5),
    ("PanVoice8",          "q",      4000, 0.5),
]
# fmt: on
FLOOR_K = {"Polyphony": 32, "UnisonVoices": 32, "EnvLegatoMode": 3, "NotePriority": 2}   # MAX_VOICES, and the k's

NPARAM = len(PARAMS)
INDEX = {p[0]: i for i, p in enumerate(PARAMS)}

# The record (format 1): 160 bytes a patch in a user bank, the first REC_USED in a factory bank (the rest is zero)
REC_SIZE = 160
REC_VERSION = 1
NAME_LEN = 32
OFF_VERSION, OFF_FLAGS, OFF_NAME, OFF_HOME, OFF_PARAMS = 0, 1, 2, 34, 38
HOME_NONE = 0xFF          # a HOME knob slot with nothing chosen: the firmware's default for it
FLAG_FAVOURITE = 1


def bits_of(n):
    return max(1, int(n).bit_length())


PARAM_BITS = sum(bits_of(p[2]) for p in PARAMS)
REC_USED = OFF_PARAMS + (PARAM_BITS + 7) // 8
MATRIX_BYTES = 18         # kept for the velocity / pressure matrix (decision 7): 8 rows of source 3 + target 5 + depth 10 bits
assert NPARAM == 104 and REC_USED + MATRIX_BYTES <= REC_SIZE, (NPARAM, REC_USED)


# ---- float32, as OB-Xf computes ----
def f32(x):
    return struct.unpack("<f", struct.pack("<f", x))[0]


def round_half_even(x):   # juce::roundToInt (the 6755399441055744.0 trick: the FPU's rounding, ties to even)
    return int(round(x))


def round_half_away(x):   # std::round
    return int(math.floor(x + 0.5)) if x >= 0 else -int(math.floor(-x + 0.5))


def engine_index(i, v):
    """what OB-Xf's engine makes of 0..1 value v for parameter i (a choice); a knob: None"""
    pid, rule, n, _ = PARAMS[i]
    v = f32(v)
    if rule == "q":
        return None
    if rule == "ge":
        return 1 if v >= 0.5 else 0
    if rule == "gt":
        return 1 if v > 0.5 else 0
    if rule == "floor":
        return max(0, min(int(f32(v * FLOOR_K[pid])), n))   # (Polyphony: 1 + int(v * 32), at most 32, kept as - 1)
    if rule == "round":
        return max(0, min(round_half_even(f32(v * n)), n))
    if rule == "transp":
        return max(0, min(round_half_even(f32(f32(f32(v * 2) - 1) * 24)) + 24, 48))
    if rule == "thirds":
        return 0 if v < f32(1 / 3) else 1 if v < f32(2 / 3) else 2
    if rule == "tri":
        return max(0, min(round_half_away(f32(v * 2)), 2))
    raise ValueError(rule)


def to_q(i, v):
    """OB-Xf's 0..1 value -> the FM-1's whole number"""
    _, rule, n, _ = PARAMS[i]
    if rule == "q":
        v = min(max(float(v), 0.0), 1.0)
        return int(math.floor(v * n + 0.5))
    return engine_index(i, v)


def to_value(i, q):
    """the FM-1's whole number -> OB-Xf's 0..1 value (float32, as the firmware: (float)q / (float)n)"""
    return f32(q / PARAMS[i][2])


DEFAULT_Q = [to_q(i, p[3]) for i, p in enumerate(PARAMS)]


# ---- the record ----
def pack(q, name="Init", home=(HOME_NONE,) * 4, flags=0):
    assert len(q) == NPARAM
    rec = bytearray(REC_SIZE)
    rec[OFF_VERSION] = REC_VERSION
    rec[OFF_FLAGS] = flags & 0xFF
    nb = clean_name(name).encode("ascii")
    rec[OFF_NAME:OFF_NAME + len(nb)] = nb
    rec[OFF_HOME:OFF_HOME + 4] = bytes(home)
    acc, nacc, o = 0, 0, OFF_PARAMS
    for i, p in enumerate(PARAMS):
        b = bits_of(p[2])
        v = q[i]
        assert 0 <= v <= p[2], (p[0], v)
        acc |= v << nacc
        nacc += b
        while nacc >= 8:
            rec[o] = acc & 0xFF
            o += 1
            acc >>= 8
            nacc -= 8
    if nacc:
        rec[o] = acc & 0xFF
    return bytes(rec)


def unpack(rec):
    """-> (q, name, home, flags); None for an empty or unknown slot"""
    if len(rec) < REC_USED or rec[OFF_VERSION] != REC_VERSION:
        return None
    name = rec[OFF_NAME:OFF_NAME + NAME_LEN].split(b"\0")[0].decode("ascii", "replace")
    acc = int.from_bytes(rec[OFF_PARAMS:REC_USED], "little")
    q = []
    for p in PARAMS:
        b = bits_of(p[2])
        q.append(min(acc & ((1 << b) - 1), p[2]))
        acc >>= b
    return q, name, tuple(rec[OFF_HOME:OFF_HOME + 4]), rec[OFF_FLAGS]


def clean_name(s):
    """32 printable ASCII characters at most (the FM-1's fonts); others become '?'"""
    s = "".join(c if 32 <= ord(c) < 127 else "?" for c in s)
    return s[:NAME_LEN].rstrip()
