// YO WELL — autotune probe: how much does the full engine actually pull a real-ish voice in tune?
// Prints, for several settings, the remaining error to the target notes and the vibrato kept.
#include "../src/dsp/DspConstants.h"
#include "../src/dsp/VoiceCorrector.h"
#include "../src/dsp/YoWellEngine.h"
#include "../src/dsp/VocalChain.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <random>
#include <string>
#include <vector>

namespace
{
// Synthetic singer from the KoraVox tests: glottal pulses through vowel formants, vibrato, breath.
struct Singer {
    double sr;
    std::mt19937 rng{ 1234 };
    Singer(double s) : sr(s) {}
    std::vector<float> sing(const std::vector<std::pair<float, float>>& notes /* midi, seconds */,
                            bool sibilants, std::vector<float>* truthMidi = nullptr) {
        std::vector<float> out;
        double phase = 0;
        std::normal_distribution<float> nd(0, 1);
        koravox::Biquad f1, f2, f3, sib;
        // vowel "a": F1 750, F2 1200, F3 2600
        f1.set(koravox::Biquad::BandPass, 750, 6, 0, (float) sr);
        f2.set(koravox::Biquad::BandPass, 1200, 8, 0, (float) sr);
        f3.set(koravox::Biquad::BandPass, 2600, 10, 0, (float) sr);
        sib.set(koravox::Biquad::HighPass, 5500, 0.7f, 0, (float) sr);
        float prevMidi = notes.empty() ? 60 : notes[0].first;
        for (size_t k = 0; k < notes.size(); ++k) {
            float midi = notes[k].first;
            int len = (int) (notes[k].second * sr);
            bool rest = midi <= 0;
            for (int i = 0; i < len; ++i) {
                double t = (double) i / sr;
                float s = 0;
                if (!rest) {
                    // short portamento from previous note + delayed vibrato
                    float glide = (float) std::min(1.0, t / 0.06);
                    float base = prevMidi + (midi - prevMidi) * glide;
                    float vib = (float) (std::min(1.0, std::max(0.0, (t - 0.25) / 0.3)) * 0.35 * std::sin(2 * 3.14159265358979323846 * 5.2 * t));
                    float mm = base + vib;
                    if (truthMidi) truthMidi->push_back(mm);
                    double f0 = 440.0 * std::pow(2.0, (mm - 69) / 12.0);
                    phase += f0 / sr;
                    if (phase >= 1) phase -= 1;
                    // sum of harmonics with -12 dB/oct tilt (band-limited)
                    int H = (int) std::min(60.0, 0.45 * sr / f0);
                    for (int h = 1; h <= H; ++h) s += (float) (std::sin(2 * 3.14159265358979323846 * h * phase) / (h * 1.0));
                    s *= 0.25f;
                    float env = (float) std::min({ 1.0, t / 0.03, (notes[k].second - t) / 0.03 });
                    s *= env;
                    s += 0.003f * nd(rng); // breath
                    s = 1.2f * f1.process(s) + 0.8f * f2.process(s) + 0.4f * f3.process(s);
                } else {
                    if (truthMidi) truthMidi->push_back(0);
                    if (sibilants && t > 0.05 && t < notes[k].second - 0.05) s = 0.15f * sib.process(nd(rng));
                }
                out.push_back(s * 0.8f);
            }
            if (!rest) prevMidi = midi;
        }
        return out;
    }
};


// median pitch (MIDI) and median clarity of the voiced frames of a signal, from `from` on
struct PitchStats { float midi = 0, clarity = 0; int frames = 0; };
PitchStats measurePitch(const std::vector<float>& x, double sr, size_t from)
{
    koravox::PitchDetector d;
    d.prepare(sr);
    std::vector<float> m, c;
    int64_t last = -1;
    for (size_t i = 0; i < x.size(); i += 64)
    {
        const int n = static_cast<int>((std::min)(static_cast<size_t>(64), x.size() - i));
        d.push(x.data() + i, n);
        const auto f = d.frameAt(d.time());
        if (f.centre != last && f.voiced && static_cast<size_t>(f.centre) > from)
        {
            m.push_back(f.midi);
            c.push_back(f.clarity);
        }
        last = f.centre;
    }
    PitchStats s;
    s.frames = static_cast<int>(m.size());
    if (m.empty()) return s;
    std::sort(m.begin(), m.end());
    std::sort(c.begin(), c.end());
    s.midi = m[m.size() / 2];
    s.clarity = c[c.size() / 2];
    return s;
}


struct Track { std::vector<float> midi; };

// pitch of every analysis frame (0 = unvoiced), one value per 64 samples
std::vector<float> pitchTrack(const std::vector<float>& x, double sr)
{
    koravox::PitchDetector d;
    d.prepare(sr);
    std::vector<float> out(x.size() / 64 + 1, 0.0f);
    for (size_t i = 0; i + 64 <= x.size(); i += 64)
    {
        d.push(x.data() + i, 64);
        const auto f = d.frameAt(d.time());
        if (f.centre >= 0 && static_cast<size_t>(f.centre / 64) < out.size())
            out[static_cast<size_t>(f.centre / 64)] = f.voiced ? f.midi : 0.0f;
    }
    return out;
}

struct Stats { float medErrCents = 0, p90ErrCents = 0, wobbleCents = 0; int n = 0; };

// truth: sung pitch per sample; target note = nearest note of the scale mask
Stats evaluate(const std::vector<float>& outTrack, const std::vector<float>& truth, int latency, uint16_t mask)
{
    std::vector<float> err, wob;
    std::vector<float> seg;
    int lastTarget = -1;
    auto flush = [&]()
    {
        if (seg.size() > 20)
        {
            // robust spread (median absolute deviation): vibrato depth kept on the held note
            std::vector<float> v = seg;
            std::sort(v.begin(), v.end());
            const float med = v[v.size() / 2];
            for (auto& e : v) e = std::fabs(e - med);
            std::sort(v.begin(), v.end());
            wob.push_back(100.0f * 1.4826f * v[v.size() / 2]);
        }
        seg.clear();
    };
    for (size_t f = 0; f < outTrack.size(); ++f)
    {
        const long src = static_cast<long>(f * 64) - latency;
        if (src < 0 || static_cast<size_t>(src) >= truth.size()) continue;
        const float t = truth[static_cast<size_t>(src)];
        const float o = outTrack[f];
        if (t <= 0) { flush(); lastTarget = -1; continue; }
        if (o <= 0) continue;
        // nearest allowed note to the sung pitch
        int best = -1; float bd = 99;
        for (int n = static_cast<int>(t) - 3; n <= static_cast<int>(t) + 3; ++n)
            if ((mask >> (((n % 12) + 12) % 12)) & 1)
                if (std::fabs(t - n) < bd) { bd = std::fabs(t - n); best = n; }
        if (best != lastTarget) { flush(); lastTarget = best; }
        err.push_back(100.0f * std::fabs(o - best));
        seg.push_back(o);
    }
    flush();
    Stats s;
    s.n = static_cast<int>(err.size());
    if (err.empty()) return s;
    std::sort(err.begin(), err.end());
    s.medErrCents = err[err.size() / 2];
    s.p90ErrCents = err[err.size() * 9 / 10];
    std::sort(wob.begin(), wob.end());
    s.wobbleCents = wob.empty() ? 0 : wob[wob.size() / 2];
    return s;
}

} // namespace

int main()
{
    constexpr double kSr = 48000.0;
    Singer singer(kSr);
    // a C-major melody sung like a real (imperfect) singer: notes 20-45 cents off, vibrato, glides
    std::vector<float> truth;
    const auto voice = singer.sing({ { 60.30f, 0.7f }, { 62.38f, 0.7f }, { 64.42f, 0.9f }, { 0, 0.15f },
                                     { 65.25f, 0.6f }, { 67.35f, 1.0f }, { 64.70f, 0.6f }, { 62.25f, 0.6f },
                                     { 0, 0.15f }, { 59.62f, 0.8f }, { 60.40f, 1.2f } }, false, &truth);

    const uint16_t cMajor = koravox::transposeMask(koravox::scaleMask(koravox::Scale::Major), 0);
    const auto inTrack = pitchTrack(voice, kSr);
    const Stats in = evaluate(inTrack, truth, 0, cMajor);
    std::printf("%-46s err median %5.1f c  p90 %5.1f c  wobble %5.1f c\n", "sung voice (input)", in.medErrCents, in.p90ErrCents, in.wobbleCents);

    auto run = [&](const char* name, const yowell::dsp::EngineParams& ep)
    {
        yowell::dsp::YoWellEngine eng;
        eng.prepare(kSr, 512, 2);
        std::vector<float> l = voice, r = voice;
        for (size_t i = 0; i < l.size(); i += 512)
        {
            float* ch[2] = { l.data() + i, r.data() + i };
            eng.processBlock(ch, 2, static_cast<int>((std::min)(static_cast<size_t>(512), l.size() - i)), ep);
        }
        const Stats s = evaluate(pitchTrack(l, kSr), truth, eng.getLatencySamples(), cMajor);
        std::printf("%-46s err median %5.1f c  p90 %5.1f c  wobble %5.1f c\n", name, s.medErrCents, s.p90ErrCents, s.wobbleCents);
    };

    yowell::dsp::EngineParams def; // = plugin defaults
    run("plugin defaults (chromatic, Moderne)", def);
    auto key = def; key.corrector.scale = yowell::dsp::ScaleType::Major;
    run("defaults + key C major", key);
    auto nat = key; nat.corrector.retuneMs = 45; nat.corrector.humanize = 0.45f; nat.corrector.flexTune = 0.2f; nat.corrector.vibrato = 1.0f;
    run("style Naturel", nat);
    auto mod = key; mod.corrector.retuneMs = 15; mod.corrector.humanize = 0.15f; mod.corrector.flexTune = 0; mod.corrector.vibrato = 0.7f;
    run("style Moderne (RnB)", mod);
    auto robot = key; robot.corrector.retuneMs = 0; robot.corrector.humanize = 0; robot.corrector.vibrato = 0;
    run("style Robot (hard tune)", robot);
    auto off = key; off.corrector.enabled = false;
    run("autotune muted (mix only)", off);

    // ---------------------------------------------------------------- artifacts: loud voice
    std::printf("\n[artifacts]\n");
    {
        // 1 kHz sine 2 dB over full scale through the vocal chain with default settings
        yowell::dsp::VocalChain vc;
        vc.prepare(kSr, 1);
        yowell::dsp::VocalChainParams vp;
        std::vector<float> x(48000);
        for (size_t i = 0; i < x.size(); ++i) x[i] = 1.25f * std::sin(2.0 * 3.14159265358979 * 1000.0 * i / kSr);
        float* ch[1] = { x.data() };
        vc.process(ch, 1, static_cast<int>(x.size()), vp);
        float maxStep = 0, maxAbs = 0;
        for (size_t i = 24000; i < x.size(); ++i) { maxStep = (std::max)(maxStep, std::fabs(x[i] - x[i - 1])); maxAbs = (std::max)(maxAbs, std::fabs(x[i])); }
        // a clean sine of peak A has steps <= A * 2*pi*f/fs = 0.131 A
        std::printf("  vocal chain, sine +2 dBFS: peak out %.3f, largest step %.3f (clean sine of that peak: %.3f)\n",
                    maxAbs, maxStep, maxAbs * 0.1309f);
    }
    {
        // loud singer through the whole engine, defaults and Cristal on
        auto loud = voice;
        float pk = 0; for (float v : loud) pk = (std::max)(pk, std::fabs(v));
        for (auto& v : loud) v *= 1.1f / pk;
        for (int cr = 0; cr < 2; ++cr)
        {
            yowell::dsp::EngineParams ep;
            ep.crystal.enabled = cr == 1;
            yowell::dsp::YoWellEngine eng;
            eng.prepare(kSr, 512, 1);
            auto y = loud;
            for (size_t i = 0; i < y.size(); i += 300)
            {
                float* ch[1] = { y.data() + i };
                eng.processBlock(ch, 1, static_cast<int>((std::min)(static_cast<size_t>(300), y.size() - i)), ep);
            }
            float inStep = 0, outStep = 0, outPk = 0;
            for (size_t i = 1; i < loud.size(); ++i) inStep = (std::max)(inStep, std::fabs(loud[i] - loud[i - 1]));
            for (size_t i = 1; i < y.size(); ++i) { outStep = (std::max)(outStep, std::fabs(y[i] - y[i - 1])); outPk = (std::max)(outPk, std::fabs(y[i])); }
            std::printf("  engine %s: input peak 1.10 step %.3f -> output peak %.3f step %.3f, late grains %d\n",
                        cr ? "+ Cristal" : "defaults ", inStep, outPk, outStep, eng.getCorrector().lateGrains());
        }
    }

    {
        // how much the Cristal stages add, relative to the processed voice
        auto render = [&](bool on, float amt, float halo)
        {
            yowell::dsp::EngineParams ep;
            ep.crystal.enabled = on; ep.crystal.amount = amt; ep.crystal.shimmer = halo;
            yowell::dsp::YoWellEngine eng;
            eng.prepare(kSr, 512, 2);
            std::vector<float> l(voice.size(), 0.0f), r(voice.size(), 0.0f);
            std::copy(voice.begin(), voice.end(), l.begin());
            for (size_t i = 0; i < l.size(); i += 512)
            {
                float* ch[2] = { l.data() + i, r.data() + i };
                eng.processBlock(ch, 2, static_cast<int>((std::min)(static_cast<size_t>(512), l.size() - i)), ep, true);
            }
            return std::make_pair(l, r);
        };
        const auto off = render(false, 0, 0);
        auto rms = [](const std::vector<float>& v) { double a = 0; for (float x : v) a += x * x; return std::sqrt(a / v.size()); };
        for (auto cfg : { std::make_pair(100.0f, 0.0f), std::make_pair(0.0f, 100.0f), std::make_pair(45.0f, 30.0f) })
        {
            const auto on = render(true, cfg.first, cfg.second);
            std::vector<float> dl(off.first.size()), dr(off.first.size());
            for (size_t i = 0; i < dl.size(); ++i) { dl[i] = on.first[i] - off.first[i]; dr[i] = on.second[i] - off.second[i]; }
            double lr = 0; for (size_t i = 0; i < dl.size(); ++i) lr += dl[i] * dr[i];
            const double corr = lr / (rms(dl) * rms(dr) * dl.size() + 1e-12);
            std::printf("  Cristal eclat %3.0f halo %3.0f: added signal %.1f dB under the voice, L/R correlation of the added part %.2f\n",
                        cfg.first, cfg.second, 20.0 * std::log10(rms(off.first) / (rms(dl) + 1e-12)), corr);
        }
        std::printf("  mono voice on stereo insert: right = left when Cristal off: %s\n",
                    off.first == off.second ? "yes" : "NO");
    }

    // ---------------------------------------------------------------- CPU per callback
    std::printf("\n[cpu: time per audio callback, %% of the callback's real-time budget]\n");
    for (double sr : { 44100.0, 48000.0 })
        for (int block : { 64, 128, 256, 512 })
            for (int cr = 0; cr < 2; ++cr)
            {
                Singer sg(sr);
                auto v = sg.sing({ { 60.3f, 2.0f }, { 64.4f, 2.0f }, { 67.2f, 2.0f } }, true);
                yowell::dsp::EngineParams ep;
                ep.crystal.enabled = cr == 1;
                yowell::dsp::YoWellEngine eng;
                eng.prepare(sr, block, 1);
                double total = 0, worst = 0;
                int calls = 0;
                std::vector<double> times;
                for (size_t i = 0; i + static_cast<size_t>(block) <= v.size(); i += static_cast<size_t>(block))
                {
                    float* ch[1] = { v.data() + i };
                    const auto t0 = std::chrono::steady_clock::now();
                    eng.processBlock(ch, 1, block, ep);
                    const double dt = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
                    total += dt; ++calls;
                    if (calls > 200) { worst = (std::max)(worst, dt); times.push_back(dt); }
                }
                const double budget = block / sr;
                std::sort(times.begin(), times.end());
                const double p999 = times[static_cast<size_t>(times.size() * 0.999)];
                std::printf("  %5.0f Hz, block %4d%s: mean %5.1f %%  p99.9 %5.1f %%  worst %6.1f %%\n", sr, block, cr ? " +Cristal" : "         ",
                            100.0 * total / calls / budget, 100.0 * p999 / budget, 100.0 * worst / budget);
            }
    return 0;
}
