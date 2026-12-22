// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Kris Bishop (bk40-home)
// OB-Xf's own parameter list, one line each: ID, type, min, max, default, default as 0..1, group.
// tools/compare/run.sh compares it with tools/patch/ox_params.py (tools/patch/check_params.py).
#include <juce_audio_processors/juce_audio_processors.h>
#include "ParameterList.h"
#include <cstdio>
namespace juce { Colour::Colour(uint32) noexcept {} }   // (as cmp_dsp.cpp: the one JUCE graphics function the list needs)

int main()
{
    for (const auto &p : ParameterList)
    {
        const auto &m = p.meta;
        const char *t = m.type == pmd::FLOAT ? "float" : m.type == pmd::INT ? "int" : "bool";
        std::printf("%s\t%s\t%.9g\t%.9g\t%.9g\t%.9g\t%s\n", p.ID.toRawUTF8(), t, m.minVal, m.maxVal, m.defaultVal,
                    m.naturalToNormalized01(m.defaultVal), m.groupName.c_str());
    }
    return 0;
}
