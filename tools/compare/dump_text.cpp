// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Kris Bishop (bk40-home)
// How OB-Xf itself words each parameter's value: ID, value 0..1, text; the values from stdin (tests/pages_test.c --dump).
// tools/compare/run.sh compares it with ours (tools/compare/check_text.py).
#include <juce_audio_processors/juce_audio_processors.h>
#include "ParameterList.h"
#include <cstdio>
#include <iostream>
#include <sstream>
namespace juce { Colour::Colour(uint32) noexcept {} }

int main()
{
    std::string line;
    while (std::getline(std::cin, line))
    {
        std::istringstream in(line);
        std::string id, value;
        std::getline(in, id, '\t');
        std::getline(in, value, '\t');
        for (const auto &p : ParameterList)
            if (id == p.ID.toRawUTF8())
            {
                const auto s = p.meta.valueToString(p.meta.normalized01ToNatural(std::stof(value)));
                std::printf("%s\t%s\t%s\n", id.c_str(), value.c_str(), s ? s->c_str() : "?");
            }
    }
    return 0;
}
