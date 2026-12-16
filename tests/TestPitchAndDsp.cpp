// YO WELL 1.1 — offline tests of the engine: artifact-free pitch correction, automatic key,
// neural denoiser (alignment, noise reduction, CPU), vocal assistant, full engine, vocal chain,
// translations and updater helpers. Run: YoWellTests
#include "../src/core/AutoUpdater.h"
#include "../src/core/BuildConfig.h"
#include "../src/core/Localization.h"
#include "../src/dsp/DspConstants.h"
#include "../src/dsp/VocalChain.h"
#include "../src/dsp/VoiceCorrector.h"
#include "../src/dsp/YoWellEngine.h"
#include "../src/ai/NeuralDenoiser.h"
#include "../src/ai/VocalAssistant.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <iostream>
#include <random>
#include <vector>

namespace
{

int gFailures = 0;

void check(bool cond, const char* msg)
{
    std::cout << (cond ? "[PASS] " : "[FAIL] ") << msg << std::endl;
    if (!cond)
        ++gFailures;
}

bool allFiniteAndBounded(const std::vector<float>& buf, float maxAbs = 2.0f)
{
    for (float s : buf)
        if (!std::isfinite(s) || std::abs(s) > maxAbs)
            return false;
    return true;
}

float computeRms(const float* data, std::size_t count)
{
    double acc = 0.0;
    for (std::size_t i = 0; i < count; ++i) acc += static_cast<double>(data[i]) * data[i];
    return count > 0 ? static_cast<float>(std::sqrt(acc / static_cast<double>(count))) : 0.0f;
}

float db(float lin) { return 20.0f * std::log10((std::max)(lin, 1.0e-9f)); }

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

// lag (in samples) of the cross-correlation peak between y and x, searched in [-range, range]
int bestLag(const std::vector<float>& x, const std::vector<float>& y, int expected, int range, size_t from, size_t len)
{
    int best = 0;
    double bestV = -1e30;
    for (int lag = expected - range; lag <= expected + range; ++lag)
    {
        double acc = 0.0;
        for (size_t i = from; i < from + len; ++i)
        {
            const long j = static_cast<long>(i) - lag;
            if (j >= 0 && static_cast<size_t>(j) < x.size() && i < y.size())
                acc += static_cast<double>(x[static_cast<size_t>(j)]) * y[i];
        }
        if (acc > bestV) { bestV = acc; best = lag; }
    }
    return best;
}

} // namespace

int main()
{
    constexpr double kSr = 48000.0;

    // ------------------------------------------------------------------ 1. pitch correction
    std::cout << "\n[pitch correction (PSOLA)]\n";
    {
        Singer singer(kSr);
        // A3 sung 40 cents sharp, for 3 seconds
        const auto voice = singer.sing({ { 57.4f, 3.0f } }, false);

        // a) correction off: output = input delayed by the latency, bit for bit
        {
            yowell::dsp::VoiceCorrector vc;
            vc.prepare(kSr, 1);
            yowell::dsp::CorrectorParams p;
            p.enabled = false;
            std::vector<float> y = voice;
            for (size_t i = 0; i < y.size(); i += 333)
            {
                float* ch[1] = { y.data() + i };
                vc.process(ch, 1, static_cast<int>((std::min)(static_cast<size_t>(333), y.size() - i)), p);
            }
            const int L = vc.getLatencySamples();
            float maxErr = 0.0f;
            for (size_t i = static_cast<size_t>(L); i < y.size(); ++i)
                maxErr = (std::max)(maxErr, std::abs(y[i] - voice[i - static_cast<size_t>(L)]));
            std::printf("  corrector latency: %d samples (%.1f ms)\n", L, 1000.0 * L / kSr);
            check(maxErr < 1.0e-6f, "correction off = untouched voice, latency-aligned (null test)");
        }

        // b) correction on, C major, instant retune: A3 brought back in tune, no artifacts.
        //    (C major: the +-35 cent vibrato of a note sung 40 cents sharp must not jump to A#)
        {
            yowell::dsp::VoiceCorrector vc;
            vc.prepare(kSr, 1);
            yowell::dsp::CorrectorParams p;
            p.enabled = true;
            p.scale = yowell::dsp::ScaleType::Major;
            p.correction = 1.0f;
            p.retuneMs = 0.0f;
            p.humanize = 0.0f;
            std::vector<float> y = voice;
            for (size_t i = 0; i < y.size(); i += 512)
            {
                float* ch[1] = { y.data() + i };
                vc.process(ch, 1, static_cast<int>((std::min)(static_cast<size_t>(512), y.size() - i)), p);
            }
            const auto before = measurePitch(voice, kSr, static_cast<size_t>(kSr));
            const auto after = measurePitch(y, kSr, static_cast<size_t>(kSr));
            std::printf("  sung %.2f -> corrected %.2f (target 57.00), clarity %.3f -> %.3f, late grains %d\n",
                        before.midi, after.midi, before.clarity, after.clarity, vc.lateGrains());
            check(std::abs(after.midi - 57.0f) < 0.06f, "40-cent sharp note corrected to within 6 cents");
            check(after.clarity > 0.9f * before.clarity, "corrected voice keeps its periodicity (no metallic artifacts)");
            check(vc.lateGrains() == 0, "every grain rendered in time");
            check(allFiniteAndBounded(y, 1.5f), "corrected output finite and bounded");
        }

        // c) stereo + formant shift: stable
        {
            yowell::dsp::VoiceCorrector vc;
            vc.prepare(kSr, 2);
            yowell::dsp::CorrectorParams p;
            p.correction = 1.0f;
            p.scale = yowell::dsp::ScaleType::Major;
            p.formantSt = 3.0f;
            std::vector<float> l = voice, r = voice;
            for (size_t i = 0; i < l.size(); i += 256)
            {
                float* ch[2] = { l.data() + i, r.data() + i };
                vc.process(ch, 2, static_cast<int>((std::min)(static_cast<size_t>(256), l.size() - i)), p);
            }
            float diff = 0.0f;
            for (size_t i = 0; i < l.size(); ++i) diff = (std::max)(diff, std::abs(l[i] - r[i]));
            check(allFiniteAndBounded(l, 1.5f) && diff < 1.0e-5f, "stereo + formant shift stable, both channels identical for a mono voice");
        }
    }

    // ------------------------------------------------------------------ 2. automatic key
    std::cout << "\n[automatic key]\n";
    {
        Singer singer(kSr);
        // melody in D minor (D F A G F E D C D A Bb A G F E D)
        const std::vector<std::pair<float, float>> mel = {
            { 62, 0.6f }, { 65, 0.5f }, { 69, 0.8f }, { 67, 0.4f }, { 65, 0.5f }, { 64, 0.4f }, { 62, 0.9f },
            { 60, 0.4f }, { 62, 0.6f }, { 69, 0.7f }, { 70, 0.4f }, { 69, 0.6f }, { 67, 0.4f }, { 65, 0.5f },
            { 64, 0.4f }, { 62, 1.0f }, { 57, 0.6f }, { 62, 0.8f } };
        std::vector<float> song;
        for (int rep = 0; rep < 2; ++rep)
        {
            const auto part = singer.sing(mel, false);
            song.insert(song.end(), part.begin(), part.end());
        }
        yowell::dsp::VoiceCorrector vc;
        vc.prepare(kSr, 1);
        vc.startKeyListening();
        yowell::dsp::CorrectorParams p;
        p.enabled = false;
        for (size_t i = 0; i < song.size(); i += 512)
        {
            float* ch[1] = { song.data() + i };
            vc.process(ch, 1, static_cast<int>((std::min)(static_cast<size_t>(512), song.size() - i)), p);
        }
        const auto k = vc.getKeyEstimate();
        std::printf("  key %d %s, confidence %.2f, %.1f s heard; low range %.0f Hz\n", k.key, k.minor ? "minor" : "major",
                    k.confidence, k.seconds, vc.getPitchPercentileHz(0.1f));
        check(k.key == 2 && k.minor, "finds D minor from the sung melody");
        check(vc.getPitchPercentileHz(0.1f) > 150.0f && vc.getPitchPercentileHz(0.1f) < 300.0f, "measures the low end of the sung range");
    }

    // ------------------------------------------------------------------ 3. neural denoiser
    std::cout << "\n[neural denoiser]\n";
    for (double sr : { 48000.0, 44100.0, 96000.0 })
    {
        Singer singer(sr);
        auto clean = singer.sing({ { 0, 1.0f }, { 60, 1.5f }, { 64, 1.5f }, { 0, 1.0f }, { 67, 1.5f } }, false);
        std::mt19937 rng(7);
        std::normal_distribution<float> nd(0.0f, 1.0f);
        std::vector<float> noisy(clean.size());
        const float noiseAmp = 0.01f; // about -40 dBFS of hiss
        for (size_t i = 0; i < clean.size(); ++i) noisy[i] = clean[i] + noiseAmp * nd(rng);

        // a) 0 %: untouched, latency-aligned
        {
            yowell::ai::NeuralDenoiser dn;
            dn.prepare(sr, 1);
            std::vector<float> y = noisy;
            for (size_t i = 0; i < y.size(); i += 300)
            {
                float* ch[1] = { y.data() + i };
                dn.process(ch, 1, static_cast<int>((std::min)(static_cast<size_t>(300), y.size() - i)), 0.0f, false);
            }
            const int L = dn.getLatencySamples();
            float maxErr = 0.0f;
            for (size_t i = static_cast<size_t>(L); i < y.size(); ++i)
                maxErr = (std::max)(maxErr, std::abs(y[i] - noisy[i - static_cast<size_t>(L)]));
            std::printf("  %.1f kHz: latency %d samples (%.1f ms)\n", sr / 1000.0, L, 1000.0 * L / sr);
            check(maxErr < 1.0e-6f, "denoiser at 0 % is a pure delay of exactly its latency");
        }
        // b) 100 %: noise removed, voice kept and aligned
        {
            yowell::ai::NeuralDenoiser dn;
            dn.prepare(sr, 1);
            std::vector<float> y = noisy;
            const auto t0 = std::chrono::steady_clock::now();
            for (size_t i = 0; i < y.size(); i += 512)
            {
                float* ch[1] = { y.data() + i };
                dn.process(ch, 1, static_cast<int>((std::min)(static_cast<size_t>(512), y.size() - i)), 1.0f, false);
            }
            const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            const int L = dn.getLatencySamples();
            // noise-only parts: the rest between the notes (t = 4.2 .. 4.8 s of input)
            const size_t a0 = static_cast<size_t>(4.2 * sr), a1 = static_cast<size_t>(4.8 * sr);
            const float noiseIn = computeRms(noisy.data() + a0, a1 - a0);
            const float noiseOut = computeRms(y.data() + a0 + static_cast<size_t>(L), a1 - a0);
            // voice: correlation with the clean voice at the reported latency
            const int lag = bestLag(clean, y, L, 40, static_cast<size_t>(1.5 * sr), static_cast<size_t>(0.5 * sr));
            double num = 0, e1 = 0, e2 = 0;
            for (size_t i = static_cast<size_t>(1.2 * sr); i < static_cast<size_t>(3.8 * sr); ++i)
            {
                const double c = clean[i], o = y[i + static_cast<size_t>(L)];
                num += c * o; e1 += c * c; e2 += o * o;
            }
            const double corr = num / std::sqrt(e1 * e2 + 1e-12);
            const double cpu = 100.0 * secs / (static_cast<double>(y.size()) / sr);
            std::printf("  %.1f kHz: hiss %.1f dB -> %.1f dB, voice correlation %.3f, alignment error %d samples, CPU %.1f %% of one core, underruns %d\n",
                        sr / 1000.0, db(noiseIn), db(noiseOut), corr, lag - L, cpu, dn.getUnderruns());
            check(db(noiseOut) < db(noiseIn) - 12.0f, "neural denoiser removes at least 12 dB of hiss between phrases");
            check(corr > 0.9, "the voice itself is kept (correlation > 0.9 with the clean voice)");
            check(std::abs(lag - L) <= 2, "cleaned voice exactly aligned with the reported latency");
            check(dn.getUnderruns() == 0, "no output read before the network produced it");
            check(allFiniteAndBounded(y, 1.5f), "denoiser output finite and bounded");
        }
    }

    // ------------------------------------------------------------------ 4. vocal assistant
    std::cout << "\n[vocal assistant]\n";
    {
        // reference-balanced "voice": noise shaped like the assistant's reference spectrum
        auto refDb = [](double f)
        {
            const double lo = f < 150.0 ? -12.0 * std::log2(150.0 / f) : 0.0;
            double hi = 0.0;
            if (f > 800.0) hi -= 4.5 * std::log2((std::min)(f, 8000.0) / 800.0);
            if (f > 8000.0) hi -= 8.0 * std::log2(f / 8000.0);
            return lo + hi;
        };
        std::mt19937 rng(3);
        std::uniform_real_distribution<double> ph(0.0, 6.283185307179586);
        struct Partial { double inc, phase, amp; };
        std::vector<Partial> parts;
        for (double f = 40.0; f < 20000.0; f *= 1.02)
            parts.push_back({ 6.283185307179586 * f / kSr, ph(rng), std::sqrt(2.0 * std::pow(10.0, refDb(f) / 10.0) * f * 0.02) });
        const size_t secs = 16;
        std::vector<float> sig(static_cast<size_t>(kSr) * secs);
        for (auto& p : parts)
            for (size_t i = 0; i < sig.size(); ++i) { sig[i] += static_cast<float>(p.amp * std::sin(p.phase)); p.phase += p.inc; }
        const float rms = computeRms(sig.data(), sig.size());
        // phrases of voice around -26 dBFS (with dynamics) separated by quiet gaps at about -62 dBFS
        std::vector<float> vad(sig.size());
        for (size_t i = 0; i < sig.size(); ++i)
        {
            const double t = static_cast<double>(i) / kSr;
            const bool voiced = std::fmod(t, 2.0) < 1.6;
            const float level = voiced ? 0.05f * (1.0f + 0.6f * static_cast<float>(std::sin(6.2831853 * 0.7 * t))) : 0.0008f;
            sig[i] = sig[i] / rms * level;
            vad[i] = voiced ? 0.95f : 0.02f;
        }
        yowell::ai::VocalAssistant va;
        va.prepare(kSr);
        va.start();
        for (size_t i = 0; i < sig.size(); i += 480)
            va.process(sig.data() + i, 480, vad[i]);
        const auto s = va.compute(180.0f);
        std::printf("  voice %.1f dB, noise %.1f dB (SNR %.1f) -> gain %+.1f dB, clean %.0f %%, low cut %.0f Hz,\n"
                    "  EQ %+.1f/%+.1f/%+.1f dB, de-ess %.1f dB %.0f %%, comp %.1f dB %.1f:1 makeup %.1f dB\n",
                    s.voiceDb, s.noiseDb, s.snrDb, s.inputGainDb, s.aiClean, s.hpfHz, s.eqLowDb, s.eqMidDb, s.eqHighDb,
                    s.deEssThreshDb, s.deEssAmount, s.compThreshDb, s.compRatio, s.compMakeupDb);
        check(s.valid, "assistant has enough voice after 16 s");
        check(std::abs(s.voiceDb + s.inputGainDb + 18.0f) < 1.0f, "input level brings the voice to about -18 dBFS");
        check(s.snrDb > 25.0f && s.snrDb < 45.0f && s.aiClean > 5.0f && s.aiClean < 50.0f, "noise reduction follows the measured signal-to-noise ratio");
        check(std::abs(s.eqLowDb) <= 1.0f && std::abs(s.eqMidDb) <= 1.0f && std::abs(s.eqHighDb) <= 1.0f,
              "a balanced voice gets an (almost) flat EQ");
        check(s.hpfHz >= 100.0f && s.hpfHz <= 160.0f, "low cut placed under the lowest sung notes");
        check(s.compThreshDb > -40.0f && s.compThreshDb < -6.0f && s.compRatio >= 2.0f, "compressor settings in a musical range");

        // a dull voice (no highs): presence and air are boosted
        Singer singer(kSr);
        auto dull = singer.sing({ { 57, 4.0f }, { 60, 4.0f }, { 62, 4.0f }, { 57, 4.0f } }, false);
        koravox::Biquad lp1, lp2;
        lp1.set(koravox::Biquad::LowPass, 1800.0f, 0.7071f, 0.0f, static_cast<float>(kSr));
        lp2.set(koravox::Biquad::LowPass, 1800.0f, 0.7071f, 0.0f, static_cast<float>(kSr));
        for (auto& x : dull) x = lp2.process(lp1.process(x));
        yowell::ai::VocalAssistant vb;
        vb.prepare(kSr);
        vb.start();
        for (size_t i = 0; i + 480 <= dull.size(); i += 480)
            vb.process(dull.data() + i, 480, 0.9f);
        const auto sd = vb.compute(200.0f);
        std::printf("  dull voice -> EQ %+.1f/%+.1f/%+.1f dB\n", sd.eqLowDb, sd.eqMidDb, sd.eqHighDb);
        check(sd.eqMidDb >= 2.0f && sd.eqHighDb >= 2.0f, "a dull voice gets more presence and air");
    }

    // ------------------------------------------------------------------ 5. full engine
    std::cout << "\n[full engine]\n";
    for (double sr : { 44100.0, 48000.0 })
    {
        Singer singer(sr);
        const auto voice = singer.sing({ { 57.3f, 1.2f }, { 0, 0.3f }, { 60.2f, 1.2f }, { 64, 1.0f } }, true);
        yowell::dsp::YoWellEngine engine;
        engine.prepare(sr, 512, 2);

        // a) bypass: the untouched input, delayed by the reported latency
        yowell::dsp::EngineParams bp;
        bp.bypass = true;
        std::vector<float> l = voice, r = voice;
        for (size_t i = 0; i < l.size(); i += 512)
        {
            float* ch[2] = { l.data() + i, r.data() + i };
            engine.processBlock(ch, 2, static_cast<int>((std::min)(static_cast<size_t>(512), l.size() - i)), bp);
        }
        const int L = engine.getLatencySamples();
        float maxErr = 0.0f;
        for (size_t i = static_cast<size_t>(L); i < l.size(); ++i)
            maxErr = (std::max)(maxErr, std::abs(l[i] - voice[i - static_cast<size_t>(L)]));
        std::printf("  %.1f kHz: total latency %d samples (%.1f ms)\n", sr / 1000.0, L, 1000.0 * L / sr);
        check(maxErr < 1.0e-5f, "bypass returns the untouched voice, delayed by exactly the reported latency");

        // b) everything on (a factory-like setting), odd block sizes
        engine.reset();
        yowell::dsp::EngineParams ep;
        ep.corrector.correction = 0.9f;
        ep.corrector.scale = yowell::dsp::ScaleType::Major;
        ep.aiCleanAmount = 40.0f;
        l = voice; r = voice;
        int frames = 0;
        bool ok = true;
        size_t pos = 0;
        const int sizes[] = { 64, 1024, 333, 512, 17, 2048 };
        for (int k = 0; pos < l.size(); ++k)
        {
            const int n = static_cast<int>((std::min)(static_cast<size_t>(sizes[k % 6]), l.size() - pos));
            float* ch[2] = { l.data() + pos, r.data() + pos };
            engine.processBlock(ch, 2, n, ep);
            pos += static_cast<size_t>(n);
            yowell::core::PitchTelemetryFrame tf{};
            while (engine.popTelemetry(tf)) ++frames;
        }
        ok = allFiniteAndBounded(l, 1.01f) && allFiniteAndBounded(r, 1.01f);
        check(ok && frames > 100, "full engine (cleaning + correction + chain) stable with any block size, telemetry flowing");
    }

    // c) the assistant inside the engine hears a (synthetic) singer: voice frames counted, settings valid
    {
        Singer singer(kSr);
        std::vector<float> song;
        for (int rep = 0; rep < 4; ++rep)
        {
            const auto part = singer.sing({ { 62, 1.2f }, { 65, 1.0f }, { 0, 0.4f }, { 69, 1.4f }, { 67, 0.8f } }, true);
            song.insert(song.end(), part.begin(), part.end());
        }
        yowell::dsp::YoWellEngine engine;
        engine.prepare(kSr, 512, 1);
        engine.getAssistant().start();
        engine.getCorrector().startKeyListening();
        yowell::dsp::EngineParams ep;
        ep.aiCleanAmount = 0.0f;
        for (size_t i = 0; i < song.size(); i += 512)
        {
            float* ch[1] = { song.data() + i };
            engine.processBlock(ch, 1, static_cast<int>((std::min)(static_cast<size_t>(512), song.size() - i)), ep);
        }
        auto& as = engine.getAssistant();
        std::printf("  assistant heard %.1f s of voice in %.1f s; neural voice probability now %.2f\n",
                    as.voiceSeconds(), as.totalSeconds(), engine.getDenoiser().getVoiceProbability());
        as.requestStop();
        float more[512] = {};
        float* ch[1] = { more };
        engine.processBlock(ch, 1, 512, ep);
        const auto s = as.compute(engine.getCorrector().getPitchPercentileHz(0.1f));
        check(as.voiceSeconds() > 10.0f && s.valid, "assistant recognises sung phrases inside the running engine");
    }

    // 5. VocalChain HPF + Compressor + Brickwall Safety Limiter
    {
        yowell::dsp::VocalChain chain;
        chain.prepare(kSr, 2);

        std::vector<float> l(4096), r(4096);
        for (std::size_t i = 0; i < l.size(); ++i)
        {
            const double t = static_cast<double>(i) / kSr;
            const float rumble = 0.5f * static_cast<float>(std::sin(yowell::dsp::kTwoPi * 35.0 * t));
            l[i] = rumble;
            r[i] = rumble;
        }
        yowell::dsp::VocalChainParams cp;
        cp.hpfFreqHz = 140.0f;
        cp.compThreshDb = -10.0f;
        cp.compMakeupDb = 0.0f;
        float* ptrs[2] = { l.data(), r.data() };
        chain.process(ptrs, 2, 4096, cp);
        const float postHpfRms = computeRms(l.data() + 2048, 2048);
        check(postHpfRms < 0.08f, "VocalChain HPF attenuates 35 Hz rumble");

        // Hot signal compression & safety ceiling
        std::fill(l.begin(), l.end(), 2.5f);
        std::fill(r.begin(), r.end(), 2.5f);
        cp.hpfFreqHz = 20.0f;
        cp.compThreshDb = -20.0f;
        cp.compRatio = 6.0f;
        cp.compMakeupDb = 6.0f;
        const auto meters = chain.process(ptrs, 2, 4096, cp);
        check(meters.compGainReductionDb > 5.0f && allFiniteAndBounded(l, 1.001f),
              "VocalChain compressor reduces gain & brickwall caps output <= 1.0");

        // De-Esser attenuates 6.6 kHz sibilance without cutting 250 Hz vocal core
        chain.reset();
        cp = yowell::dsp::VocalChainParams{};
        cp.hpfFreqHz = 60.0f;
        cp.deEsserThreshDb = -30.0f;
        cp.deEsserAmount = 100.0f;
        cp.eqLowDb = 0.0f;
        cp.eqMidDb = 0.0f;
        cp.eqHighDb = 0.0f;
        cp.compThreshDb = 0.0f;
        cp.compMakeupDb = 0.0f;
        cp.warmthAmount = 0.0f;

        for (std::size_t i = 0; i < l.size(); ++i)
        {
            const double t = static_cast<double>(i) / kSr;
            const float s6k6 = 0.35f * static_cast<float>(std::sin(yowell::dsp::kTwoPi * 6600.0 * t));
            l[i] = s6k6;
            r[i] = s6k6;
        }
        const float sibPreRms = computeRms(l.data() + 2048, 2048);
        const auto sibMeters = chain.process(ptrs, 2, 4096, cp);
        const float sibPostRms = computeRms(l.data() + 2048, 2048);
        check(sibMeters.deEsserReductionDb > 2.0f && sibPostRms < sibPreRms * 0.78f,
              "VocalChain De-Esser attenuates 6.6 kHz sibilance accurately");
    }

    // 7. Multilingual Localization check (FR, EN, AR, FF, SNK, WO)
    {
        auto& loc = yowell::core::Localization::instance();
        bool langOk = true;
        for (int i = 0; i < static_cast<int>(yowell::core::Language::Count); ++i)
        {
            loc.setLanguage(static_cast<yowell::core::Language>(i));
            for (int k = 0; k < static_cast<int>(yowell::core::TextKey::Count); ++k)
            {
                if (loc.get(static_cast<yowell::core::TextKey>(k)).isEmpty())
                    langOk = false;
            }
        }
        loc.setLanguage(yowell::core::Language::Arabic);
        const bool rtlOk = loc.isRightToLeft();
        loc.setLanguage(yowell::core::Language::French);
        check(langOk && rtlOk, "Localization supports all keys across FR, EN, AR (RTL), FF, SNK, WO");
    }

    // 8. AutoUpdater SemVer & GitHub Release JSON parsing
    {
        using yowell::core::AutoUpdater;
        const bool verOk =
            AutoUpdater::compareVersions("1.0.0", "v1.0.1") > 0 &&
            AutoUpdater::compareVersions("1.0.0", "1.1.0") > 0 &&
            AutoUpdater::compareVersions("1.0.0", "v1.0.0") == 0 &&
            AutoUpdater::compareVersions("1.2.0", "1.1.9") < 0;

        const juce::String sampleJson = R"({
            "tag_name": "v1.0.2",
            "html_url": "https://github.com/abdoulhamadywone-dot/Yowell-tune/releases/tag/v1.0.2",
            "draft": false,
            "prerelease": false,
            "assets": [
                {
                    "name": "YoWell_VocalStudio_v1.0.2_Setup_x86.exe",
                    "browser_download_url": "https://example.com/Setup_x86.exe",
                    "digest": "sha256:AAAA1111"
                },
                {
                    "name": "YoWell_VocalStudio_v1.0.2_Setup_x64.exe",
                    "browser_download_url": "https://example.com/Setup_x64.exe",
                    "digest": "sha256:BBBB2222"
                }
            ]
        })";

        const auto rel64 = AutoUpdater::parseGitHubReleaseJson(sampleJson, false);
        const auto rel86 = AutoUpdater::parseGitHubReleaseJson(sampleJson, true);
        check(verOk &&
              rel64.isValid && rel64.version == "1.0.2" &&
              rel64.assetName.contains("x64") && rel64.expectedSha256 == "bbbb2222" &&
              rel86.isValid && rel86.assetName.contains("x86") && rel86.expectedSha256 == "aaaa1111",
              "AutoUpdater SemVer & GitHub Releases x64/x86 asset parser");
    }

    if (gFailures == 0)
    {
        std::cout << "\nALL YO WELL TESTS PASSED.\n";
        return 0;
    }
    std::cerr << "\nTESTS FAILED: " << gFailures << "\n";
    return 1;
}
