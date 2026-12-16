#include "VocalAssistant.h"
#include <algorithm>
#include <cmath>
#include <complex>

namespace yowell::ai
{

namespace
{
constexpr float kMinDb = -120.0f;

inline int binOf(float db) noexcept
{
    return std::clamp(static_cast<int>((db - kMinDb) * 2.0f), 0, VocalAssistant::kBins - 1);
}

inline float powerToDb(double p) noexcept
{
    return 10.0f * static_cast<float>(std::log10((std::max)(p, 1.0e-13)));
}

// |H(f)|^2 of a biquad
double biquadPower(const koravox::Biquad& b, double f, double sr)
{
    const double w = 2.0 * 3.14159265358979323846 * f / sr;
    const std::complex<double> z1 = std::polar(1.0, -w), z2 = std::polar(1.0, -2.0 * w);
    const auto num = static_cast<double>(b.b0) + static_cast<double>(b.b1) * z1 + static_cast<double>(b.b2) * z2;
    const auto den = 1.0 + static_cast<double>(b.a1) * z1 + static_cast<double>(b.a2) * z2;
    return std::norm(num / den);
}

// Long-term spectrum of a balanced, mix-ready vocal (dB): full body from 150 Hz to 800 Hz, then a
// gentle downward tilt; the tests use the same curve to check that a balanced voice is left alone.
double referenceSpectrumDb(double f)
{
    const double lo = f < 150.0 ? -12.0 * std::log2(150.0 / f) : 0.0;
    double hi = 0.0;
    if (f > 800.0) hi -= 4.5 * std::log2((std::min)(f, 8000.0) / 800.0);
    if (f > 8000.0) hi -= 8.0 * std::log2(f / 8000.0);
    return lo + hi;
}
} // namespace

void VocalAssistant::prepare(double sampleRate)
{
    sr_ = (std::max)(8000.0, sampleRate);
    frameLen_ = (std::max)(1, static_cast<int>(std::lround(sr_ * 0.01)));
    const float fs = static_cast<float>(sr_);
    using B = koravox::Biquad;
    auto setBand = [&](int b, B::Type t1, float fA, B::Type t2, float fB)
    {
        f1_[static_cast<size_t>(b)].set(t1, fA, 0.7071f, 0.0f, fs);
        f2_[static_cast<size_t>(b)].set(t2, fB, 0.7071f, 0.0f, fs);
    };
    setBand(Rumble, B::LowPass, 70.0f, B::LowPass, 70.0f);
    setBand(Body, B::HighPass, 80.0f, B::LowPass, 220.0f);        // what the "Graves" shelf (145 Hz) acts on
    setBand(Mid, B::HighPass, 500.0f, B::LowPass, 2000.0f);       // reference
    setBand(Presence, B::HighPass, 2200.0f, B::LowPass, 4600.0f); // "Présence" bell at 3.2 kHz
    f1_[Sibilance].set(B::BandPass, 6600.0f, 1.4f, 0.0f, fs);     // same band as the de-esser detector
    f2_[Sibilance].set(B::LowPass, 0.45f * fs, 0.7071f, 0.0f, fs);
    setBand(Air, B::HighPass, 10500.0f, B::HighPass, 10500.0f);   // "Air" shelf

    // band levels of the reference spectrum (integrated on a log-frequency grid)
    for (int b = Rumble; b < NumBands; ++b)
    {
        double p = 0.0;
        const double fMax = 0.45 * sr_;
        for (double f = 20.0; f < fMax; f *= 1.01)
        {
            const double h = biquadPower(f1_[static_cast<size_t>(b)], f, sr_) * biquadPower(f2_[static_cast<size_t>(b)], f, sr_);
            p += h * std::pow(10.0, referenceSpectrumDb(f) / 10.0) * f * 0.01; // df = f * 0.01
        }
        refDb_[static_cast<size_t>(b)] = powerToDb(p);
    }
    refDb_[Full] = 0.0f;
    for (auto& f : f1_) f.reset();
    for (auto& f : f2_) f.reset();
}

void VocalAssistant::start() noexcept
{
    stopRequested_.store(false);
    resetPending_.store(true);
    listening_.store(true);
}

void VocalAssistant::process(const float* mono, int numSamples, float vad, bool pitched) noexcept
{
    if (!listening_.load(std::memory_order_acquire))
        return;
    if (resetPending_.exchange(false))
    {
        for (auto& h : voiceHist_) h.fill(0);
        noiseHist_.fill(0);
        allHist_.fill(0);
        acc_.fill(0.0);
        pos_ = 0;
        voiceFrames_.store(0);
        totalFrames_.store(0);
        noiseFrames_.store(0);
        for (auto& f : f1_) f.reset();
        for (auto& f : f2_) f.reset();
    }
    for (int i = 0; i < numSamples; ++i)
    {
        const float x = mono[i];
        acc_[Full] += static_cast<double>(x) * x;
        for (int b = Rumble; b < NumBands; ++b)
        {
            const float y = f2_[static_cast<size_t>(b)].process(f1_[static_cast<size_t>(b)].process(x));
            acc_[static_cast<size_t>(b)] += static_cast<double>(y) * y;
        }
        if (++pos_ >= frameLen_)
        {
            endFrame(vad, pitched);
            if (!listening_.load(std::memory_order_relaxed))
                return;
        }
    }
}

void VocalAssistant::endFrame(float vad, bool pitched) noexcept
{
    std::array<float, NumBands> db{};
    for (int b = 0; b < NumBands; ++b)
        db[static_cast<size_t>(b)] = powerToDb(acc_[static_cast<size_t>(b)] / pos_);
    acc_.fill(0.0);
    pos_ = 0;

    totalFrames_.fetch_add(1);
    ++allHist_[static_cast<size_t>(binOf(db[Full]))];
    // voice: the neural detector hears speech/singing, or the pitch tracker hears a sung note
    if ((vad >= 0.6f || (pitched && vad >= 0.25f)) && db[Full] > -70.0f)
    {
        for (int b = 0; b < NumBands; ++b)
            ++voiceHist_[static_cast<size_t>(b)][static_cast<size_t>(binOf(db[static_cast<size_t>(b)]))];
        voiceFrames_.fetch_add(1);
    }
    else if (vad <= 0.2f && !pitched)
    {
        ++noiseHist_[static_cast<size_t>(binOf(db[Full]))];
        noiseFrames_.fetch_add(1);
    }

    if (stopRequested_.load(std::memory_order_relaxed) || totalFrames_.load() * 0.01f >= kMaxSeconds)
        listening_.store(false, std::memory_order_release);
}

float VocalAssistant::percentileDb(const std::array<uint32_t, kBins>& h, float p) noexcept
{
    uint64_t total = 0;
    for (auto v : h) total += v;
    if (total == 0)
        return kMinDb;
    const double want = std::clamp(static_cast<double>(p), 0.0, 1.0) * static_cast<double>(total);
    uint64_t acc = 0;
    for (int i = 0; i < kBins; ++i)
    {
        acc += h[static_cast<size_t>(i)];
        if (static_cast<double>(acc) >= want)
            return kMinDb + (static_cast<float>(i) + 0.5f) * 0.5f;
    }
    return 0.0f;
}

AssistantSettings VocalAssistant::compute(float lowPitchHz) const
{
    AssistantSettings s;
    if (voiceFrames_.load() < 150) // at least 1.5 s of voice
        return s;
    s.valid = true;

    auto voice = [&](int band, float p) { return percentileDb(voiceHist_[static_cast<size_t>(band)], p); };
    auto r05 = [](float v) { return std::round(v * 2.0f) * 0.5f; };

    // 1. level: bring the singing to about -18 dBFS RMS before the chain
    s.voiceDb = voice(Full, 0.5f);
    s.inputGainDb = r05(std::clamp(-18.0f - s.voiceDb, -12.0f, 12.0f));
    const float g = s.inputGainDb;

    // 2. noise: background level from the frames without voice (or the quietest frames)
    s.noiseDb = noiseFrames_.load() >= 50 ? percentileDb(noiseHist_, 0.5f) : percentileDb(allHist_, 0.05f);
    s.snrDb = s.voiceDb - s.noiseDb;
    // 48 dB of signal-to-noise or more: almost nothing to clean; 12 dB: heavy cleaning
    s.aiClean = std::round(std::clamp((48.0f - s.snrDb) / 36.0f, 0.0f, 1.0f) * 90.0f);
    if (s.aiClean < 8.0f)
        s.aiClean = 8.0f; // a touch of cleaning removes breath/air noise between phrases

    // 3. low cut: under the lowest sung notes, more when there is rumble
    float hpf = lowPitchHz > 50.0f ? 0.7f * lowPitchHz : 80.0f;
    const float rumbleRel = voice(Rumble, 0.5f) - voice(Mid, 0.5f);
    if (rumbleRel > -25.0f)
        hpf += 20.0f;
    s.hpfHz = std::round(std::clamp(hpf, 60.0f, 160.0f));

    // 4. tone: half of the difference with a balanced vocal spectrum, gently limited
    auto eqFor = [&](int band)
    {
        const float measured = voice(band, 0.5f) - voice(Mid, 0.5f);
        const float wanted = refDb_[static_cast<size_t>(band)] - refDb_[Mid];
        return r05(std::clamp(0.5f * (wanted - measured), -4.0f, 4.0f));
    };
    s.eqLowDb = eqFor(Body);
    s.eqMidDb = eqFor(Presence);
    s.eqHighDb = eqFor(Air);

    // 5. de-esser: act on the loudest sibilant moments only (top 12 % of the 6.6 kHz band)
    const float sibTop = voice(Sibilance, 0.88f) + g;
    const float sibExcess = (voice(Sibilance, 0.95f) - voice(Presence, 0.5f)) - (refDb_[Sibilance] - refDb_[Presence]);
    s.deEssThreshDb = r05(std::clamp(sibTop, -40.0f, -6.0f));
    s.deEssAmount = std::round(std::clamp(35.0f + 3.0f * sibExcess, 20.0f, 70.0f));

    // 6. compressor: from the dynamic range of the singing (after the new input level)
    const float p20 = voice(Full, 0.2f) + g, p60 = voice(Full, 0.6f) + g, p90 = voice(Full, 0.9f) + g;
    const float range = p90 - p20;
    s.compRatio = range > 20.0f ? 4.0f : (range > 14.0f ? 3.0f : 2.2f);
    s.compThreshDb = r05(std::clamp(p60 - 2.0f, -40.0f, -6.0f));
    s.compAttackMs = range > 18.0f ? 6.0f : 10.0f;
    s.compReleaseMs = 120.0f;
    s.compMakeupDb = r05(std::clamp((p90 - s.compThreshDb) * (1.0f - 1.0f / s.compRatio) * 0.5f, 0.0f, 8.0f));
    return s;
}

} // namespace yowell::ai
