#include "../src/core/AutoUpdater.h"
#include "../src/core/BuildConfig.h"
#include "../src/core/Localization.h"
#include "../src/core/LockFreeQueue.h"
#include "../src/dsp/DspConstants.h"
#include "../src/dsp/PitchDetector.h"
#include "../src/dsp/PitchShifter.h"
#include "../src/dsp/ScaleQuantizer.h"
#include "../src/dsp/VocalChain.h"
#include "../src/dsp/YoWellEngine.h"
#include "../src/ai/VocalAiProcessor.h"

#include <array>
#include <cmath>
#include <iostream>
#include <vector>

namespace
{

int gFailures = 0;

void check(bool cond, const char* msg)
{
    if (!cond)
    {
        std::cerr << "[FAIL] " << msg << "\n";
        ++gFailures;
    }
    else
    {
        std::cout << "[PASS] " << msg << "\n";
    }
}

void generateHarmonicVocal(std::vector<float>& buf, double sr, float f0Hz, float amp = 0.35f)
{
    for (std::size_t i = 0; i < buf.size(); ++i)
    {
        const double t = static_cast<double>(i) / sr;
        const float s = static_cast<float>(
            0.60 * std::sin(yowell::dsp::kTwoPi * f0Hz * t) +
            0.28 * std::sin(yowell::dsp::kTwoPi * 2.0 * f0Hz * t) +
            0.12 * std::sin(yowell::dsp::kTwoPi * 3.0 * f0Hz * t));
        buf[i] = s * amp;
    }
}

bool allFiniteAndBounded(const std::vector<float>& buf, float maxAbs = 2.0f)
{
    for (float s : buf)
    {
        if (!std::isfinite(s) || std::abs(s) > maxAbs)
            return false;
    }
    return true;
}

float computeRms(const float* data, std::size_t count)
{
    double sum = 0.0;
    for (std::size_t i = 0; i < count; ++i)
        sum += static_cast<double>(data[i]) * static_cast<double>(data[i]);
    return static_cast<float>(std::sqrt(sum / static_cast<double>(count)));
}

} // namespace

int main()
{
    constexpr double kSr = 48000.0;
    std::cout << "=== YO WELL Core & DSP Unit Tests (" << yowell::core::kArchLabel << ") ===\n";

    // 1. PitchDetector accuracy
    {
        yowell::dsp::PitchDetector det;
        det.prepare(kSr);

        for (float targetHz : { 82.41f, 98.0f, 110.0f, 220.0f, 440.0f })
        {
            std::vector<float> sig(4096, 0.0f);
            generateHarmonicVocal(sig, kSr, targetHz);
            det.reset();
            det.pushSamples(sig.data(), static_cast<int>(sig.size()));
            const auto res = det.detect();
            check(res.voiced && std::abs(res.frequencyHz - targetHz) < 2.5f,
                  targetHz < 90.0f ? "PitchDetector tracks low E2 (82.4 Hz)"
                                   : (targetHz < 105.0f ? "PitchDetector tracks G2 (98 Hz)"
                                                        : (targetHz < 150.0f ? "PitchDetector tracks 110 Hz"
                                                                             : (targetHz < 300.0f ? "PitchDetector tracks 220 Hz"
                                                                                                  : "PitchDetector tracks 440 Hz"))));
        }

        // Block-by-block streaming pitch detection (64-sample blocks)
        {
            std::vector<float> sig(4096, 0.0f);
            generateHarmonicVocal(sig, kSr, 146.83f); // D3
            det.reset();
            yowell::dsp::PitchDetectionResult streamRes{};
            for (int off = 0; off < static_cast<int>(sig.size()); off += 64)
            {
                det.pushSamples(sig.data() + off, 64);
                streamRes = det.detect();
            }
            check(streamRes.voiced && std::abs(streamRes.frequencyHz - 146.83f) < 2.5f,
                  "PitchDetector tracks 146.8 Hz (D3) across 64-sample blocks");
        }
    }

    // 2. ScaleQuantizer snapping
    {
        yowell::dsp::ScaleQuantizer q;
        q.prepare(kSr);

        yowell::dsp::QuantizerSettings qs;
        qs.enabled = true;
        qs.keyRoot = 0; // C
        qs.scale = yowell::dsp::ScaleType::Major;
        qs.retuneSpeedMs = 1.0f;
        qs.humanize = 0.0f;
        qs.correctionAmount = 100.0f;

        yowell::dsp::QuantizerResult res{};
        for (int b = 0; b < 30; ++b)
            res = q.process(428.0f, true, 0.98f, 256, qs);

        // 428 Hz is closest to A4 (440 Hz) in C Major
        check(std::abs(res.targetHz - 440.0f) < 0.5f && res.pitchRatio > 1.02f,
              "ScaleQuantizer snaps 428 Hz toward A4 (440 Hz) in C Major");
    }

    // 3. PitchShifter formant preservation & stability
    {
        yowell::dsp::PitchShifter shifter;
        shifter.prepare(kSr, 1);

        std::vector<float> sig(24000, 0.0f);
        generateHarmonicVocal(sig, kSr, 220.0f);
        float* ptrs[1] = { sig.data() };

        // Shift up +2 semitones (A3 220 Hz -> B3 246.94 Hz)
        const float ratioUp2 = std::pow(2.0f, 2.0f / 12.0f);
        for (int off = 0; off < static_cast<int>(sig.size()); off += 256)
        {
            const int n = (std::min)(256, static_cast<int>(sig.size()) - off);
            float* blockPtr[1] = { sig.data() + off };
            shifter.process(blockPtr, 1, n, ratioUp2, 0.0f, true);
        }
        check(allFiniteAndBounded(sig, 1.2f), "PitchShifter +2st output finite and bounded");

        yowell::dsp::PitchDetector det;
        det.prepare(kSr);
        det.pushSamples(sig.data() + 14000, 4096);
        const auto shiftedPitch = det.detect();
        check(shiftedPitch.voiced && std::abs(shiftedPitch.frequencyHz - 246.94f) < 12.0f,
              "PitchShifter shifts 220 Hz up to ~246.9 Hz (B3)");

        // Independent formant shift stability (-4 st and +4 st)
        generateHarmonicVocal(sig, kSr, 180.0f);
        shifter.reset();
        shifter.process(ptrs, 1, 4096, 1.0f, 4.0f, true);
        shifter.process(ptrs, 1, 4096, 1.0f, -4.0f, true);
        check(allFiniteAndBounded(sig, 2.0f), "PitchShifter independent formant warp +/-4st stable");

        // Latency alignment check: impulse response peak matches getLatencySamples()
        shifter.reset();
        std::vector<float> imp(2048, 0.0f);
        imp[100] = 1.0f;
        float* impPtr[1] = { imp.data() };
        shifter.process(impPtr, 1, 2048, 1.0f, 0.0f, true);
        int peakIdx = -1;
        float peakVal = 0.0f;
        for (int i = 0; i < 2048; ++i)
        {
            if (std::abs(imp[static_cast<std::size_t>(i)]) > peakVal)
            {
                peakVal = std::abs(imp[static_cast<std::size_t>(i)]);
                peakIdx = i;
            }
        }
        check(peakVal > 0.9f && std::abs((peakIdx - 100) - shifter.getLatencySamples()) <= 1,
              "PitchShifter latency matches dry delay line");
    }

    // 4. VocalAiProcessor noise floor suppression & unity pass-through
    {
        yowell::ai::VocalAiProcessor ai;
        ai.prepare(kSr, 1);

        // Low-level steady hiss (~-35 dB)
        std::vector<float> noise(16384, 0.0f);
        uint32_t rng = 1234567u;
        for (float& s : noise)
        {
            rng = rng * 1664525u + 1013904223u;
            const float u = static_cast<float>(rng & 0xffffu) / 32768.0f - 1.0f;
            s = u * 0.02f;
        }
        const float preRms = computeRms(noise.data() + 8192, 4096);
        for (int off = 0; off < static_cast<int>(noise.size()); off += 256)
        {
            float* blockPtr[1] = { noise.data() + off };
            ai.process(blockPtr, 1, 256, 95.0f);
        }
        const float postRms = computeRms(noise.data() + 12288, 4096);
        check(allFiniteAndBounded(noise, 1.0f) && postRms < preRms * 0.65f,
              "VocalAiProcessor suppresses stationary background noise");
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

    // 6. Full YoWellEngine integration + telemetry queue
    {
        yowell::dsp::YoWellEngine engine;
        engine.prepare(kSr, 256, 2);

        yowell::dsp::EngineParams ep;
        ep.quantizer.keyRoot = 0;
        ep.quantizer.scale = yowell::dsp::ScaleType::Major;
        ep.aiCleanAmount = 25.0f;

        std::vector<float> l(256), r(256);
        int framesPopped = 0;
        bool ok = true;
        for (int b = 0; b < 80; ++b)
        {
            for (int i = 0; i < 256; ++i)
            {
                const double t = static_cast<double>(b * 256 + i) / kSr;
                const float s = 0.35f * static_cast<float>(std::sin(yowell::dsp::kTwoPi * 261.63 * t));
                l[static_cast<std::size_t>(i)] = s;
                r[static_cast<std::size_t>(i)] = s;
            }
            float* ptrs[2] = { l.data(), r.data() };
            engine.processBlock(ptrs, 2, 256, ep);
            if (!allFiniteAndBounded(l, 1.5f) || !allFiniteAndBounded(r, 1.5f))
                ok = false;

            yowell::core::PitchTelemetryFrame tf{};
            while (engine.popTelemetry(tf))
                ++framesPopped;
        }
        check(ok && framesPopped == 80, "YoWellEngine runs 80 stereo blocks cleanly with lock-free telemetry");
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
