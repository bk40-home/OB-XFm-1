// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kris Bishop (bk40-home)
// The firmware's oscillators and filters (app/dsp) beside OB-Xf's own scalar code, compiled as it is. The computer only.
// Prints each case's difference in dB below OB-Xf's output; exits 1 when one is over its limit. (tools/compare/run.sh)
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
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
extern "C" {
#include "ox_filter.h"
#include "ox_osc.h"
}
namespace juce { Colour::Colour(uint32) noexcept {} }

static constexpr int N = 44096;
static int bad;
static void report(const char *name, const std::vector<float> &a, const std::vector<float> &b, double limit)
{
    double e = 0, r = 0, pk = 0;
    for (int i = 256; i < N; i++) e += double(a[i] - b[i]) * (a[i] - b[i]), r += double(a[i]) * a[i], pk = std::max(pk, std::fabs(double(b[i])));
    const double db = 10 * std::log10((e + 1e-30) / (r + 1e-30));
    const bool ok = db < limit && std::isfinite(db);
    bad += !ok;
    std::printf("%-46s %8.1f dB  peak %6.3f %s\n", name, db, pk, ok ? "" : "  <-- OVER");
}
static void osc(int w1, int w2, bool sync, float xm, float n1, float n2, float ring)
{
    static OscillatorBlock o;
    new (&o) OscillatorBlock();
    ox_osc_t x; ox_osc_par_t p{};
    o.setSampleRate(44100.f);
    o.gen.noise.seedWhiteNoise(1234);
    ox_osc_reset(&x, 1234);
    x.w1.ph = o.osc1.phase = 0.13f; x.w2.ph = o.osc2.phase = 0.61f;
    auto &q = o.par;
    q.mod.oscPitchNoise = 0.f; q.osc.saw1 = w1 & 1; q.osc.pulse1 = w1 & 2; q.osc.saw2 = w2 & 1; q.osc.pulse2 = w2 & 2;
    q.osc.sync = sync; q.osc.crossmod = xm; q.osc.pw = 0.4f; q.mix.osc1 = .7f; q.mix.osc2 = .6f; q.mix.ringMod = ring; q.mix.noise = .1f;
    q.pitch.notePlaying = n1 - 93.f; q.osc.pitch2 = n2 - n1;
    o.osc1.pw = o.osc2.pw = 0.7f;
    std::fill(o.delay.pitch.dl.begin(), o.delay.pitch.dl.end(), n2 - 93.f);     // (else its first 15 frames play A4)
    p.inc1 = getPitch(n1 - 93.f) / 44100.f; p.inc2 = getPitch(n2 - 93.f) / 44100.f;
    p.pw1 = p.pw2 = 0.7f; p.xmod = xm / 12.f; p.mix1 = .7f; p.mix2 = .6f; p.ring = ring; p.noise = .1f; p.level = 1.f;
    p.wave1 = w1; p.wave2 = w2; p.sync = sync;
    std::vector<float> a(N), b(N);
    for (float &s : a) s = o.ProcessSample();
    for (int i = 0; i < N; i += 16) ox_osc_render(&x, &p, &b[i]);
    char t[96]; const char *W[] = {"tri", "saw", "pul", "s+p"};
    std::snprintf(t, sizeof t, "osc %s %s%s xmod %4.1f notes %.0f %.0f ring %.1f", W[w1], W[w2], sync ? " sync" : "", xm, n1 , n2, ring);
    // free-running phases drift by float rounding: cross-mod multiplies it
    report(t, a, b, xm != 0.f ? -30 : -50);
}
static void filt(bool four, bool bp, bool push, bool xp, int xmode, float mode, float res, float hz)
{
    Filter f; ox_filter_t x; ox_filter_par_t p{};
    f.setSampleRate(44100.f); f.reset(); f.setResonance(res); f.setMultimode(mode);
    f.par.bpBlend2Pole = bp; f.par.push2Pole = push; f.par.xpander4Pole = xp; f.par.xpanderMode = xmode;
    ox_filter_reset(&x);
    p.cut_hz = hz; p.reso = res; p.mode = mode; p.bright = ox_bright(26000.f); p.four = four; p.bp = bp; p.push = push; p.xpander = xp; p.xmode = xmode;
    ox_filter_coef(&p);
    std::vector<float> a(N), b(N);
    float ph = 0, dc = 0, br = 0; const float ds = tpt_unwarped_scale(12.f, 1 / 44100.f), bc = tan(22040.f * pi / 44100.f), bs = bc / (1 + bc);
    for (int i = 0; i < N; i++) { ph += 110.f / 44100.f; if (ph >= 1) ph -= 1; b[i] = 3.f * (ph - .5f); }
    for (int i = 0; i < N; i++) {
        float s = b[i]; s = s - tpt_process_scaled_cutoff(dc, s, ds); s = tpt_process_scaled_cutoff(br, s, bs);
        a[i] = four ? f.apply4Pole(s, hz) : f.apply2Pole(s, hz);
    }
    for (int i = 0; i < N; i += 16) ox_filter_render(&x, &p, &b[i]);
    char t[96];
    std::snprintf(t, sizeof t, "flt %s%s%s mode %.2f %s%d res %.2f %5.0f Hz", four ? "4P" : "2P", bp ? " bp" : "", push ? " push" : "", mode, xp ? "xp" : "--", xmode, res, hz);
    report(t, a, b, res > .9f ? -40 : -80);
}
int main()
{
    ox_osc_init();
    for (int s = 0; s < 2; s++) for (int a = 0; a < 4; a++) for (int b = 0; b < 4; b++) osc(a, b, s, 0, 48, 67.3f, 0);
    for (int s = 0; s < 2; s++) for (int a = 0; a < 4; a++) osc(a, 3, s, 6, 60, 55.1f, .4f);
    osc(3, 3, true, 24, 72, 84.2f, 1); osc(3, 3, true, 0, 108, 101.7f, .5f); osc(1, 2, false, 0, 24, 30.5f, 0);
    for (float hz : {60.f, 800.f, 6000.f, 18000.f}) for (float r : {0.f, .6f, .98f}) {
        filt(false, false, false, false, 0, .0f, r, hz); filt(false, false, true, false, 0, .4f, r, hz);
        filt(false, true, false, false, 0, .3f, r, hz); filt(false, true, false, false, 0, .8f, r, hz);
        for (float m : {0.f, .2f, .5f, .9f, 1.f}) filt(true, false, false, false, 0, m, r, hz);
    }
    for (int m = 0; m < 15; m++) filt(true, false, false, true, m, 0, .5f, 1500.f);
    double e = 0;
    for (int i = -40000; i < 40000; i++) e = std::max(e, std::fabs(ox_atanf(i * 1e-3f) - std::atan(i * 1e-3)));
    std::printf("atan: worst error %.1e\n", e); bad += e > 2e-6; e = 0;
    for (int i = 1; i < 22000; i++) { double x = i * M_PI / 44100; e = std::max(e, std::fabs(ox_tanf(float(x)) / std::tan(x) - 1)); }
    std::printf("tan: worst relative error to 22 kHz %.1e\n", e); bad += e > 2e-5; e = 0;
    for (int i = -5000; i < 5000; i++) e = std::max(e, std::fabs(ox_exp2f(i * 1e-3f) / std::exp2(double(i * 1e-3f)) - 1));
    std::printf("exp2: worst relative error %.1e\n%s\n", e, bad ? "FAILED" : "all within limits"); bad += e > 1e-6;
    return bad != 0;
}
