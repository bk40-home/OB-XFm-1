// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kris Bishop (bk40-home)
// The firmware's voice allocation (app/dsp/ox_alloc) beside OB-Xf's (Motherboard.h), compiled as it is: random keys and
// pedal in every kind of setting, and after each the same voice must hold the same key. (tools/compare/run.sh)
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <juce_core/juce_core.h>
#include <juce_dsp/juce_dsp.h>
#define private public
#include "SynthEngine.h"
#undef private
extern "C" {
#include "ox_synth.h"
}
namespace juce { Colour::Colour(uint32) noexcept {} }

int main()
{
    std::mt19937 rnd(5);
    auto pick = [&](int n) { return int(rnd() % unsigned(n)); };
    auto y = std::make_unique<ox_synth_t>();
    int events = 0, bad = 0;
    for (int run = 0; run < 600 && bad < 5; run++) {
        auto e = std::make_unique<SynthEngine>();
        e->setSampleRate(44100.f);
        ox_patch_t p;
        ox_patch_init(&p);
        const int total = 1 + pick(12), uni = pick(2), each = 1 + pick(run & 1 ? 4 : 32), prio = pick(3), again = pick(2), legato = pick(4);
        p.q[OX_P_POLYPHONY] = uint16_t(total - 1); p.q[OX_P_UNISON] = uint16_t(uni); p.q[OX_P_UNISON_VOICES] = uint16_t(each - 1);
        p.q[OX_P_NOTE_PRIORITY] = uint16_t(prio); p.q[OX_P_VOICE_REASSIGN] = uint16_t(again); p.q[OX_P_ENV_LEGATO_MODE] = uint16_t(legato);
        auto &m = *e->getMotherboard();
        m.setPolyphony(total); m.setUnisonVoices(each); m.unison = uni; m.reallocate = again;
        e->processNotePriority(float(prio) * 0.5f);
        ox_synth_init(y.get(), 1);
        ox_synth_patch(y.get(), &p);
        std::set<int> held;
        bool pedal = false;
        for (int k = 0; k < 300 && bad < 5; k++, events++) {
            const int what = pick(20);
            if (what == 0) {
                pedal = !pedal;
                if (pedal) e->sustainOn(); else e->sustainOff();
                ox_synth_pedal(y.get(), pedal);
            } else if (what < 11 && held.size() < 16) {
                const int n = 40 + pick(24);
                held.insert(n);
                e->processNoteOn(n, 0.5f, 0); ox_synth_on(y.get(), uint32_t(n), 0.5f);
            } else if (!held.empty()) {
                const int n = *std::next(held.begin(), pick(int(held.size())));
                held.erase(n);
                e->processNoteOff(n, 0.f, 0); ox_synth_off(y.get(), uint32_t(n));
            }
            for (int v = 0; v < total; v++) {
                const auto &a = m.voices[v];
                const auto &b = y->voice[v];
                const bool on = a.ampEnv.state != ADSREnvelope::State::Release && a.ampEnv.state != ADSREnvelope::State::Silent;
                const bool ours = b.amp.stage != OX_ENV_RELEASE && b.amp.stage != OX_ENV_SILENT;
                if (a.gated != bool(b.gated) || on != ours || (a.gated && a.midiNote != b.note)) {
                    std::printf("run %d event %d voice %d: OB-Xf key %d %d %d, ours %d %d %d (voices %d, unison %d x %d, priority %d, reassign %d)\n",
                                run, k, v, a.midiNote, a.gated, on, b.note, b.gated, ours, total, uni, each, prio, again);
                    bad++;
                    break;
                }
            }
        }
    }
    std::printf("voice allocation: %d random keys and pedals in 600 settings: %s\n", events, bad ? "NOT as OB-Xf's" : "as OB-Xf's, voice for voice");
    return bad != 0;
}
