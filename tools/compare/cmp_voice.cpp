// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kris Bishop (bk40-home)
// The firmware's whole synth (app/dsp/ox_synth) beside OB-Xf's whole engine, compiled as it is, on the factory patches:
// the same notes, the same random offsets. The computer only. (tools/compare/run.sh)
//   cmp_voice                 every patch, a line each into build/compare/voice.tsv; exits 1 when one is over its limit
//   cmp_voice K [OUT]         patch K alone: OUT_obxf.wav and OUT_fm1.wav, to listen to
// Left out on both sides until stage 4: the LFOs, unison, HQ mode, note priority, voice reassign.
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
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
#include "SynthParam.h"
extern "C" {
#include "ox_factory.h"
#include "ox_synth.h"
}
namespace juce { Colour::Colour(uint32) noexcept {} }

using Handler = std::function<void(SynthEngine &, float)>;
static const std::unordered_map<std::string, Handler> &handlers()
{
    using namespace SynthParam::ID;
    static const std::unordered_map<std::string, Handler> h = {
#include "handlers.inc"                 // OB-Xf's own list, cut out of ParameterCoordinator.h by run.sh
    };
    return h;
}

static constexpr int BLOCK = 256, SETTLE = 16384, N = 98304;
using Sound = std::vector<float>;       // interleaved

struct Event { int at, note; float vel; };          // note -1: the wheel to vel
static std::vector<Event> script(bool chord)
{
    std::vector<Event> e = {{0, 48, 0.9f}, {24576, 48, 0}, {40960, 36, 0.4f}, {49152, -1, 0.7f}, {57344, -1, 0},
                            {65536, 36, 0}, {73728, 72, 0.7f}, {86016, 72, 0}};
    if (chord) for (Event x : {Event{8192, 55, 0.6f}, Event{12288, 63, 1.f}, Event{28672, 55, 0}, Event{30720, 63, 0}}) e.push_back(x);
    std::stable_sort(e.begin(), e.end(), [](const Event &a, const Event &b) { return a.at < b.at; });
    return e;
}

static void play(const ox_patch_t &p, bool chord, Sound &ref, Sound &our)
{
    auto eng = std::make_unique<SynthEngine>();
    auto our_y = std::make_unique<ox_synth_t>();
    auto &y = *our_y;
    auto *mb = eng->getMotherboard();
    std::srand(1);
    for (int i = 0; i < MAX_VOICES; i++) mb->voices[i].seedRandom(100 + 2 * i);
    eng->setSampleRate(44100.f);
    for (int i = 0; i < OX_NPARAM; i++) {
        const auto h = handlers().find(ox_param[i].id);
        if (h == handlers().end()) { std::printf("no handler for %s\n", ox_param[i].id); std::exit(2); }
        h->second(*eng, ox_patch_value(&p, i));
    }
    ox_synth_init(&y, 1);
    for (unsigned i = 0; i < OX_VOICES; i++) {      // OB-Xf's random offsets and phases into ours
        auto &a = mb->voices[i];
        auto &b = y.voice[i];
        b.slop_level = a.slop.level; b.slop_amp = a.slop.ampEnv; b.slop_fil = a.slop.filterEnv;
        b.slop_cut = a.slop.cutoff; b.slop_porta = a.slop.portamento;
        b.drift1 = a.oscs.osc1.tuningSlop; b.drift2 = a.oscs.osc2.tuningSlop;
        b.osc.w1.ph = a.oscs.osc1.phase; b.osc.w2.ph = a.oscs.osc2.phase;
        b.osc.rng = uint32_t(a.oscs.gen.noise.white.state);
        a.noiseGen.white.volComp = 0.f;             // its 1.7 Hz of noise on the cutoff
    }
    ox_synth_patch(&y, &p);
    y.last = y.total - 1;
    ref.assign(2 * N, 0.f); our.assign(2 * N, 0.f);
    const auto ev = script(chord);
    size_t at = 0;
    std::vector<float> l(BLOCK), r(BLOCK), h1(2 * BLOCK), h2(2 * BLOCK);
    for (int t = -SETTLE; t < N; t += BLOCK) {
        for (; at < ev.size() && ev[at].at <= t; at++) {
            const auto &e = ev[at];
            if (e.note < 0) { eng->processPitchWheel(e.vel); ox_synth_bend(&y, e.vel); }
            else if (e.vel > 0) { eng->processNoteOn(e.note, e.vel, 0); ox_synth_on(&y, e.note, e.vel); }
            else { eng->processNoteOff(e.note, 0, 0); ox_synth_off(&y, e.note); }
        }
        eng->processBlock(l.data(), r.data(), BLOCK);
        ox_synth_begin(&y, BLOCK);
        ox_synth_share(&y, 0, 2, h1.data(), nullptr);
        ox_synth_share(&y, 1, 2, h2.data(), nullptr);
        if (t < 0) continue;
        for (int i = 0; i < BLOCK; i++) {
            ref[2 * (t + i)] = l[i]; ref[2 * (t + i) + 1] = r[i];
            our[2 * (t + i)] = h1[2 * i] + h2[2 * i]; our[2 * (t + i) + 1] = h1[2 * i + 1] + h2[2 * i + 1];
        }
    }
}

static void fft(std::vector<std::complex<float>> &a)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; i++) {
        size_t b = n >> 1;
        for (; j & b; b >>= 1) j ^= b;
        j ^= b;
        if (i < j) std::swap(a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        const std::complex<float> w = std::polar(1.f, float(-2 * M_PI / double(len)));
        for (size_t i = 0; i < n; i += len) {
            std::complex<float> x = 1;
            for (size_t k = 0; k < len / 2; k++, x *= w) {
                const auto u = a[i + k], v = a[i + k + len / 2] * x;
                a[i + k] = u + v; a[i + k + len / 2] = u - v;
            }
        }
    }
}
// energies: 93 ms windows by half octaves, 30 Hz up
static constexpr int W = 4096, BANDS = 19;
static std::vector<std::array<double, BANDS>> bands(const Sound &s)
{
    std::vector<std::array<double, BANDS>> out;
    std::vector<std::complex<float>> a(W);
    for (int t = 0; t + W <= N; t += W / 2) {
        std::array<double, BANDS> e{};
        for (int i = 0; i < W; i++) a[i] = {s[2 * (t + i)] * float(0.5 - 0.5 * std::cos(2 * M_PI * i / W)), s[2 * (t + i) + 1] * float(0.5 - 0.5 * std::cos(2 * M_PI * i / W))};
        fft(a);
        for (int k = 3; k < W / 2; k++) {
            const int b = int(2 * std::log2(k * 44100.0 / W / 30));
            if (b >= 0 && b < BANDS) e[b] += std::norm(a[k]) + std::norm(a[W - k]);
        }
        out.push_back(e);
    }
    return out;
}
struct Result { double null, level, mean, worst, peak; };
// random: pink noise draws other numbers than OB-Xf's (the pitch jitter's too), so the bands are compared over the whole
// script, and a little further apart passes
static Result compare(const Sound &a, const Sound &b, bool random)
{
    Result r{};
    double d = 0, ea = 0, eb = 0, n = 0;
    for (size_t i = 0; i < a.size(); i++) {
        d += double(a[i] - b[i]) * (a[i] - b[i]); ea += double(a[i]) * a[i]; eb += double(b[i]) * b[i];
        r.peak = std::max(r.peak, std::fabs(double(b[i])));
    }
    r.null = 10 * std::log10((d + 1e-20) / (ea + 1e-20));
    auto x = bands(a), z = bands(b);
    if (random)
        for (auto *v : {&x, &z}) {
            for (size_t t = 1; t < v->size(); t++) for (int k = 0; k < BANDS; k++) (*v)[0][k] += (*v)[t][k];
            v->resize(1);
        }
    double top = 0, la = 0, lb = 0;     // the level: from 30 Hz up
    for (auto &f : x) for (double v : f) la += v;
    for (auto &f : z) for (double v : f) lb += v;
    r.level = 10 * std::log10((lb + 1e-20) / (la + 1e-20));
    for (auto &f : x) for (double v : f) top = std::max(top, v);
    std::vector<double> all;
    for (size_t t = 0; t < x.size(); t++) for (int k = 0; k < BANDS; k++)
        if (x[t][k] > top * 1e-4) {     // within 40 dB of the loudest
            const double q = std::fabs(10 * std::log10((z[t][k] + 1e-20) / x[t][k]));
            r.mean += q; n++; all.push_back(q);
        }
    if (n > 0) { r.mean /= n; std::sort(all.begin(), all.end()); r.worst = all[size_t(double(all.size() - 1) * 0.99)]; }
    if (!std::isfinite(d) || !std::isfinite(eb)) r.mean = 999;
    return r;
}
static void wav(const std::string &path, const Sound &s)
{
    FILE *f = std::fopen(path.c_str(), "wb");
    const uint32_t bytes = uint32_t(s.size() * 4), v[] = {36 + bytes, 16, 0x00020003u, 44100, 44100 * 8, 0x00200008u, bytes};
    std::fwrite("RIFF", 1, 4, f); std::fwrite(v, 4, 1, f); std::fwrite("WAVEfmt ", 1, 8, f); std::fwrite(v + 1, 4, 5, f);
    std::fwrite("data", 1, 4, f); std::fwrite(v + 6, 4, 1, f); std::fwrite(s.data(), 4, s.size(), f); std::fclose(f);
}
static void still(ox_patch_t &p)        // what stage 3 leaves out
{
    for (int i : {OX_P_HQ_MODE, OX_P_UNISON, OX_P_NOTE_PRIORITY, OX_P_VOICE_REASSIGN, OX_P_LFO1_MOD_AMOUNT1, OX_P_LFO1_MOD_AMOUNT2,
                  OX_P_LFO2_MOD_AMOUNT1, OX_P_LFO2_MOD_AMOUNT2}) p.q[i] = 0;
    p.q[OX_P_POLYPHONY] = std::min<uint16_t>(p.q[OX_P_POLYPHONY], OX_VOICES - 1);
}
int main(int argc, char **argv)
{
    ox_patch_t p;
    Sound a, b;
    if (argc > 1) {
        ox_factory_get(&p, std::atoi(argv[1])); still(p);
        play(p, p.q[OX_P_POLYPHONY] >= 3, a, b);
        const Result r = compare(a, b, p.q[OX_P_NOISE_COLOR] == OX_PINK);
        std::printf("%s: null %.1f dB, level %+.2f dB, bands mean %.2f, 99 %% under %.2f dB\n", p.name, r.null, r.level, r.mean, r.worst);
        if (argc > 2) { wav(std::string(argv[2]) + "_obxf.wav", a); wav(std::string(argv[2]) + "_fm1.wav", b); }
        return 0;
    }
    FILE *f = std::fopen("build/compare/voice.tsv", "w");
    std::fprintf(f, "k\tnull dB\tlevel dB\tbands mean dB\tbands 99%% dB\tpeak\tname\n");
    int over = 0, n = 0;
    std::vector<double> nulls, means, worsts, levels;
    for (int k = -1; k < OX_FACTORY_N; k++) {
        if (k < 0) ox_patch_init(&p); else ox_factory_get(&p, k);
        still(p);
        play(p, p.q[OX_P_POLYPHONY] >= 3, a, b);
        const Result r = compare(a, b, p.q[OX_P_NOISE_COLOR] == OX_PINK);
        const bool bad = r.mean > (p.q[OX_P_NOISE_COLOR] == OX_PINK ? 1.5 : 1.0) || std::fabs(r.level) > 1.0;
        std::fprintf(f, "%d\t%.1f\t%.3f\t%.3f\t%.3f\t%.3f\t%s%s\n", k, r.null, r.level, r.mean, r.worst, r.peak, p.name, bad ? "\tOVER" : "");
        if (bad) std::printf("OVER %3d %-32s null %6.1f level %+.2f bands %.2f / %.2f dB\n", k, p.name, r.null, r.level, r.mean, r.worst);
        over += bad; n++;
        nulls.push_back(r.null); means.push_back(r.mean); worsts.push_back(r.worst); levels.push_back(std::fabs(r.level));
    }
    std::fclose(f);
    for (auto *v : {&nulls, &means, &worsts, &levels}) std::sort(v->begin(), v->end());
    std::printf("the whole voice, INIT and %d factory patches (no LFOs, no unison): %d over\n", n - 1, over);
    std::printf("  difference: median %.1f dB, best %.1f, worst %.1f\n", nulls[n / 2], nulls[0], nulls[n - 1]);
    std::printf("  half-octave bands: median of the means %.3f dB, worst %.3f; level: worst %.3f dB\n", means[n / 2], means[n - 1], levels[n - 1]);
    return over != 0;
}
