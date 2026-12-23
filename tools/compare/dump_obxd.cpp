// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Kris Bishop (bk40-home)
// OB-Xd files, and what OB-Xf's own importer (state/ObxdImporter.cpp, compiled as it is) makes of them, for
// tests/library_test.js: DIR/obxd_bank.fxb (made-up programs: random values, the ends, the old attribute names, unused
// ones), DIR/obxd_one.fxp (one of them), DIR/obxd_want.tsv (slot, name, the 104 values).
//   dump_obxd DIR
//   dump_obxd --read FILE.fxp ...     our own .fxp files through JUCE's reader: name, category, HOME, the 104 values
#include <juce_audio_processors/juce_audio_processors.h>
#include "Constants.h"
#include "ObxdImporter.h"
#include "ParameterList.h"
#include <cstdio>
#include <random>
namespace juce
{
Colour::Colour(uint32) noexcept {}   // (as dump_params.cpp)
// (juce_audio_processors' only function the importer calls; the module itself needs a desktop to build)
std::unique_ptr<XmlElement> AudioProcessor::getXmlFromBinary(const void *data, int size)
{
    const auto *b = static_cast<const char *>(data);
    if (size <= 8 || ByteOrder::littleEndianInt(b) != 0x21324356) return {};
    const auto n = (int)ByteOrder::littleEndianInt(b + 4);
    return n > 0 ? parseXML(String::fromUTF8(b + 8, jmin(size - 8, n))) : nullptr;
}
}

static juce::MemoryBlock file(const juce::XmlElement &e, bool bank)
{
    juce::MemoryOutputStream x, f;
    x << e.toString(juce::XmlElement::TextFormat().singleLine());
    const int n = (int)x.getDataSize();
    f.write("CcnK", 4); f.writeIntBigEndian(0); f.write(bank ? "FBCh" : "FPCh", 4); f.writeIntBigEndian(1);
    f.write("Obxd", 4); f.writeIntBigEndian(1); f.writeIntBigEndian(bank ? 128 : 1);
    f.writeRepeatedByte(0, bank ? 128 : 28);
    f.writeIntBigEndian(n + 9);
    f.write("VC2!", 4); f.writeInt(n); f.write(x.getData(), (size_t)n); f.writeByte(0);
    return f.getMemoryBlock();
}

int main(int argc, char **argv)
{
    if (argc > 2 && !std::strcmp(argv[1], "--read"))
    {
        for (int i = 2; i < argc; i++)
        {
            juce::MemoryBlock mb;
            juce::File(juce::String::fromUTF8(argv[i])).loadFileAsData(mb);
            const auto *set = static_cast<const fxProgramSet *>(mb.getData());
            if (mb.getSize() < sizeof(fxProgramSet) || !compareMagic(set->chunkMagic, "CcnK") || !compareMagic(set->fxMagic, "FPCh") ||
                (size_t)fxbSwap(set->chunkSize) + sizeof(fxProgramSet) - 8 > mb.getSize()) return 1;
            auto e = juce::AudioProcessor::getXmlFromBinary(set->chunk, fxbSwap(set->chunkSize));
            if (!e || !e->hasTagName("OB-Xf")) return 1;
            std::printf("%s\t%s\t%s", e->getStringAttribute("programName").toRawUTF8(), e->getStringAttribute("category").toRawUTF8(), e->getStringAttribute("ob-xf_version").toRawUTF8());
            for (const auto &p : ParameterList) std::printf("\t%.9g", (float)e->getDoubleAttribute(p.ID, -1));
            std::printf("\n");
        }
        return 0;
    }
    if (argc != 2) return 2;
    const juce::File dir(juce::File::getCurrentWorkingDirectory().getChildFile(argv[1]));
    std::mt19937 r(1979);
    const auto one = [&] { return (float)(r() % 1000001) / 1000000.f; };
    juce::XmlElement bank("discoDSP");
    bank.setAttribute("currentProgram", 3);
    auto *list = new juce::XmlElement("programs");
    bank.addChildElement(list);
    static const char *names[] = {"Fat \"One\" & <Two>", "Default", "J\xc3\xbcmp", " default ", "A Name Much Longer Than The Thirty-Two We Keep"};
    for (int i = 0; i < 44; i++)
    {
        auto *p = new juce::XmlElement("program");
        const bool old = i % 7 == 3;                                     // the oldest files: bare numbers, 8 voices at most
        p->setAttribute("programName", i < 5 ? juce::String::fromUTF8(names[i]) : "Test " + juce::String(i));
        if (!old) p->setAttribute("voiceCount", 32);
        for (int k = 0; k < 80; k++)
        {
            const uint32_t how = r() % 8;                                // the ends, the halves, a missing one, else anything
            const float v = how == 0 ? 0.f : how == 1 ? 1.f : how == 2 ? 0.5f : how == 3 ? (float)(r() % 9) / 8.f : one();
            if (how == 4 && i % 5 == 4) continue;
            p->setAttribute((old ? "" : "Val_") + juce::String(k), v);
        }
        list->addChildElement(p);
    }
    juce::XmlElement single(*list->getChildElement(9));
    single.setTagName("discoDSP");
    const auto fxb = file(bank, true), fxp = file(single, false);
    dir.getChildFile("obxd_bank.fxb").replaceWithData(fxb.getData(), fxb.getSize());
    dir.getChildFile("obxd_one.fxp").replaceWithData(fxp.getData(), fxp.getSize());
    juce::String want;
    const auto say = [&](int idx, bool, const juce::XmlElement &e) {
        Program prog;
        std::vector<std::string> w;
        ObxdImporter::translateProgramFromXml(e, prog, w);
        want << idx << "\t" << prog.getName();
        char t[32];
        for (const auto &p : ParameterList) { std::snprintf(t, sizeof t, "\t%.9g", prog.getValueById(p.ID)); want << t; }
        want << "\n";
    };
    if (!ObxdImporter::isOBXdData(fxb.getData(), fxb.getSize()) || !ObxdImporter::visitPrograms(fxb.getData(), fxb.getSize(), say)) return 1;
    if (!ObxdImporter::visitPrograms(fxp.getData(), fxp.getSize(), say)) return 1;
    dir.getChildFile("obxd_want.tsv").replaceWithText(want, false, false, "\n");
    return 0;
}
