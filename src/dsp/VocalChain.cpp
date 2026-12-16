#include "VocalChain.h"
#include "DspConstants.h"
#include <algorithm>
#include <cmath>

namespace yowell::dsp
{

void VocalChain::Biquad::setHighPass(double sr, float freqHz, float q) noexcept
{
    const float fc = clampf(freqHz, 15.0f, static_cast<float>(sr * 0.45));
    const float w0 = kTwoPi * fc / static_cast<float>(sr);
    const float cosW0 = std::cos(w0);
    const float alpha = std::sin(w0) / (2.0f * q);
    const float a0Inv = 1.0f / (1.0f + alpha);

    b0 = ((1.0f + cosW0) * 0.5f) * a0Inv;
    b1 = (-(1.0f + cosW0)) * a0Inv;
    b2 = ((1.0f + cosW0) * 0.5f) * a0Inv;
    a1 = (-2.0f * cosW0) * a0Inv;
    a2 = (1.0f - alpha) * a0Inv;
}

void VocalChain::Biquad::setBandPass(double sr, float freqHz, float q) noexcept
{
    const float fc = clampf(freqHz, 100.0f, static_cast<float>(sr * 0.45));
    const float w0 = kTwoPi * fc / static_cast<float>(sr);
    const float cosW0 = std::cos(w0);
    const float alpha = std::sin(w0) / (2.0f * q);
    const float a0Inv = 1.0f / (1.0f + alpha);

    b0 = alpha * a0Inv;
    b1 = 0.0f;
    b2 = -alpha * a0Inv;
    a1 = (-2.0f * cosW0) * a0Inv;
    a2 = (1.0f - alpha) * a0Inv;
}

void VocalChain::Biquad::setLowShelf(double sr, float freqHz, float slope, float gainDb) noexcept
{
    const float A = std::pow(10.0f, gainDb / 40.0f);
    const float w0 = kTwoPi * clampf(freqHz, 20.0f, static_cast<float>(sr * 0.45)) / static_cast<float>(sr);
    const float cosW0 = std::cos(w0);
    const float sinW0 = std::sin(w0);
    const float alpha = sinW0 * 0.5f * std::sqrt((A + 1.0f / A) * (1.0f / slope - 1.0f) + 2.0f);
    const float twoSqrtAAlpha = 2.0f * std::sqrt(A) * alpha;

    const float a0 = (A + 1.0f) + (A - 1.0f) * cosW0 + twoSqrtAAlpha;
    const float a0Inv = 1.0f / a0;

    b0 = (A * ((A + 1.0f) - (A - 1.0f) * cosW0 + twoSqrtAAlpha)) * a0Inv;
    b1 = (2.0f * A * ((A - 1.0f) - (A + 1.0f) * cosW0)) * a0Inv;
    b2 = (A * ((A + 1.0f) - (A - 1.0f) * cosW0 - twoSqrtAAlpha)) * a0Inv;
    a1 = (-2.0f * ((A - 1.0f) + (A + 1.0f) * cosW0)) * a0Inv;
    a2 = ((A + 1.0f) + (A - 1.0f) * cosW0 - twoSqrtAAlpha) * a0Inv;
}

void VocalChain::Biquad::setPeak(double sr, float freqHz, float q, float gainDb) noexcept
{
    const float A = std::pow(10.0f, gainDb / 40.0f);
    const float w0 = kTwoPi * clampf(freqHz, 20.0f, static_cast<float>(sr * 0.45)) / static_cast<float>(sr);
    const float cosW0 = std::cos(w0);
    const float alpha = std::sin(w0) / (2.0f * q);

    const float a0 = 1.0f + alpha / A;
    const float a0Inv = 1.0f / a0;

    b0 = (1.0f + alpha * A) * a0Inv;
    b1 = (-2.0f * cosW0) * a0Inv;
    b2 = (1.0f - alpha * A) * a0Inv;
    a1 = (-2.0f * cosW0) * a0Inv;
    a2 = (1.0f - alpha / A) * a0Inv;
}

void VocalChain::Biquad::setHighShelf(double sr, float freqHz, float slope, float gainDb) noexcept
{
    const float A = std::pow(10.0f, gainDb / 40.0f);
    const float w0 = kTwoPi * clampf(freqHz, 20.0f, static_cast<float>(sr * 0.45)) / static_cast<float>(sr);
    const float cosW0 = std::cos(w0);
    const float sinW0 = std::sin(w0);
    const float alpha = sinW0 * 0.5f * std::sqrt((A + 1.0f / A) * (1.0f / slope - 1.0f) + 2.0f);
    const float twoSqrtAAlpha = 2.0f * std::sqrt(A) * alpha;

    const float a0 = (A + 1.0f) - (A - 1.0f) * cosW0 + twoSqrtAAlpha;
    const float a0Inv = 1.0f / a0;

    b0 = (A * ((A + 1.0f) + (A - 1.0f) * cosW0 + twoSqrtAAlpha)) * a0Inv;
    b1 = (-2.0f * A * ((A - 1.0f) + (A + 1.0f) * cosW0)) * a0Inv;
    b2 = (A * ((A + 1.0f) + (A - 1.0f) * cosW0 - twoSqrtAAlpha)) * a0Inv;
    a1 = (2.0f * ((A - 1.0f) - (A + 1.0f) * cosW0)) * a0Inv;
    a2 = ((A + 1.0f) - (A - 1.0f) * cosW0 - twoSqrtAAlpha) * a0Inv;
}

void VocalChain::prepare(double sampleRate, int numChannels)
{
    sampleRate_ = (std::max)(8000.0, sampleRate);
    numChannels_ = (std::min)((std::max)(1, numChannels), core::kMaxSupportedChannels);
    limLen_ = (std::max)(16, static_cast<int>(std::lround(0.0015 * sampleRate_)));   // 1.5 ms look-ahead
    for (auto& d : limDelay_) d.assign(static_cast<size_t>(limLen_), 0.0f);
    limReq_.assign(static_cast<size_t>(limLen_), 1.0f);
    limAtk_ = 1.0f - std::exp(-1.0f / (0.25f * static_cast<float>(limLen_)));
    limRel_ = 1.0f - std::exp(-1.0f / (0.080f * static_cast<float>(sampleRate_)));
    reset();
}

void VocalChain::reset() noexcept
{
    for (auto& cf : filters_)
    {
        cf.hpf.reset();
        cf.deEsserSidechain.reset();
        cf.deEsserDynamicShelf.reset();
        cf.eqLow.reset();
        cf.eqMid.reset();
        cf.eqHigh.reset();
        cf.dcX1 = 0.0f;
        cf.dcY1 = 0.0f;
    }

    deEsserEnv_ = 0.0f;
    compEnvDb_ = -96.0f;
    compRms_ = 0.0f;
    for (auto& d : limDelay_) std::fill(d.begin(), d.end(), 0.0f);
    std::fill(limReq_.begin(), limReq_.end(), 1.0f);
    limPos_ = 0;
    limGain_ = 1.0f;
    lastHpfFreq_ = -1.0f;
    lastEqLow_ = -999.0f;
    lastEqMid_ = -999.0f;
    lastEqHigh_ = -999.0f;

    for (auto& cf : filters_)
        cf.deEsserSidechain.setBandPass(sampleRate_, 6600.0f, 1.4f);
}

void VocalChain::updateFilterCoefficients(const VocalChainParams& params) noexcept
{
    if (std::abs(params.hpfFreqHz - lastHpfFreq_) > 0.1f)
    {
        lastHpfFreq_ = params.hpfFreqHz;
        for (int ch = 0; ch < numChannels_; ++ch)
            filters_[static_cast<std::size_t>(ch)].hpf.setHighPass(sampleRate_, params.hpfFreqHz, 0.70710678f);
    }

    if (std::abs(params.eqLowDb - lastEqLow_) > 0.02f)
    {
        lastEqLow_ = params.eqLowDb;
        for (int ch = 0; ch < numChannels_; ++ch)
            filters_[static_cast<std::size_t>(ch)].eqLow.setLowShelf(sampleRate_, 145.0f, 0.75f, params.eqLowDb);
    }

    if (std::abs(params.eqMidDb - lastEqMid_) > 0.02f)
    {
        lastEqMid_ = params.eqMidDb;
        for (int ch = 0; ch < numChannels_; ++ch)
            filters_[static_cast<std::size_t>(ch)].eqMid.setPeak(sampleRate_, 3200.0f, 0.9f, params.eqMidDb);
    }

    if (std::abs(params.eqHighDb - lastEqHigh_) > 0.02f)
    {
        lastEqHigh_ = params.eqHighDb;
        for (int ch = 0; ch < numChannels_; ++ch)
            filters_[static_cast<std::size_t>(ch)].eqHigh.setHighShelf(sampleRate_, 10500.0f, 0.75f, params.eqHighDb);
    }
}

VocalChainMeters VocalChain::process(float* const* channelData,
                                     int numChannels,
                                     int numSamples,
                                     const VocalChainParams& params) noexcept
{
    VocalChainMeters meters{};
    if (channelData == nullptr || numChannels <= 0 || numSamples <= 0)
        return meters;

    const int activeCh = (std::min)(numChannels, numChannels_);
    updateFilterCoefficients(params);

    const float deEsserAtk = 1.0f - std::exp(-1.0f / (static_cast<float>(sampleRate_) * 0.0012f));
    const float deEsserRel = 1.0f - std::exp(-1.0f / (static_cast<float>(sampleRate_) * 0.045f));
    const float deEsserDepth = clampf(params.deEsserAmount * 0.01f, 0.0f, 1.0f);

    const float compAtk = 1.0f - std::exp(-1.0f / (static_cast<float>(sampleRate_) * (std::max)(0.0005f, params.compAttackMs * 0.001f)));
    const float compRel = 1.0f - std::exp(-1.0f / (static_cast<float>(sampleRate_) * (std::max)(0.010f, params.compReleaseMs * 0.001f)));
    const float ratio = (std::max)(1.0f, params.compRatio);
    const float makeupLin = dbToLinear(params.compMakeupDb);
    const float warmth = clampf(params.warmthAmount * 0.01f, 0.0f, 1.0f);
    // RMS detector (5 ms): the gain follows the level of the voice, not every cycle of the waveform
    // (a sample-peak detector makes the gain ripple at audio rate = distortion on low voices).
    const float rmsCoef = 1.0f - std::exp(-1.0f / (static_cast<float>(sampleRate_) * 0.005f));

    constexpr float kKneeDb = 6.0f;
    float maxDeEsserGr = 0.0f;
    float maxCompGr = 0.0f;

    for (int n = 0; n < numSamples; ++n)
    {
        float sidechainSib = 0.0f;
        float detectorLevel = 0.0f;
        std::array<float, core::kMaxSupportedChannels> sibBands{};

        // 1. HPF + De-Esser Sidechain Detection
        for (int ch = 0; ch < activeCh; ++ch)
        {
            auto& cf = filters_[static_cast<std::size_t>(ch)];
            float x = channelData[ch][n];
            x = cf.hpf.process(x);
            channelData[ch][n] = x;

            const float sibBand = cf.deEsserSidechain.process(x);
            sibBands[static_cast<std::size_t>(ch)] = sibBand;
            sidechainSib = (std::max)(sidechainSib, std::abs(sibBand));
        }

        const float deCoeff = (sidechainSib > deEsserEnv_) ? deEsserAtk : deEsserRel;
        deEsserEnv_ += (sidechainSib - deEsserEnv_) * deCoeff;

        const float sibDb = linearToDb(deEsserEnv_);
        float deEsserGain = 1.0f;
        if (deEsserDepth > 0.001f && sibDb > params.deEsserThreshDb)
        {
            const float overDb = sibDb - params.deEsserThreshDb;
            const float reductionDb = clampf(overDb * 0.75f * deEsserDepth, 0.0f, 14.0f);
            deEsserGain = dbToLinear(-reductionDb);
            maxDeEsserGr = (std::max)(maxDeEsserGr, reductionDb);
        }

        // 2. Apply Split-Band De-Esser Attenuation + 3-Band Musical EQ + Compressor Detection
        for (int ch = 0; ch < activeCh; ++ch)
        {
            auto& cf = filters_[static_cast<std::size_t>(ch)];
            float x = channelData[ch][n];

            // Gentle wideband-weighted sibilance dip using already-extracted bandpass sample
            if (deEsserGain < 0.999f)
            {
                const float highBand = sibBands[static_cast<std::size_t>(ch)];
                x = (x - highBand) + highBand * deEsserGain;
            }

            // 3-band EQ
            x = cf.eqLow.process(x);
            x = cf.eqMid.process(x);
            x = cf.eqHigh.process(x);

            channelData[ch][n] = x;
            detectorLevel = (std::max)(detectorLevel, std::abs(x));
        }

        // 3. Soft-Knee Compressor, RMS detector
        compRms_ += (detectorLevel * detectorLevel - compRms_) * rmsCoef;
        const float levelDb = 10.0f * std::log10((std::max)(compRms_, 1.0e-12f)) + 3.0f; // +3 dB: RMS of a sine ~ its peak
        float targetGrDb = 0.0f;
        const float halfKnee = kKneeDb * 0.5f;
        const float over = levelDb - params.compThreshDb;
        if (ratio > 1.01f)
        {
            if (over > halfKnee)
                targetGrDb = over * (1.0f - 1.0f / ratio);
            else if (over > -halfKnee)
            {
                const float xk = over + halfKnee;
                targetGrDb = ((1.0f - 1.0f / ratio) * xk * xk) / (2.0f * kKneeDb);
            }
        }

        const float compCoeff = (targetGrDb > compEnvDb_) ? compAtk : compRel;
        if (compEnvDb_ < 0.0f)
            compEnvDb_ = 0.0f;
        compEnvDb_ += (targetGrDb - compEnvDb_) * compCoeff;
        maxCompGr = (std::max)(maxCompGr, compEnvDb_);

        const float compGain = dbToLinear(-compEnvDb_) * makeupLin;

        // 4. Gain + subtle harmonic warmth + DC blocker
        float peak = 0.0f;
        for (int ch = 0; ch < activeCh; ++ch)
        {
            auto& cf = filters_[static_cast<std::size_t>(ch)];
            float x = channelData[ch][n] * compGain;

            if (warmth > 0.005f)
            {
                const float drive = 1.0f + warmth * 1.4f;
                const float sat = fastTanh(x * drive + 0.03f * warmth * x * x) / drive;
                x = x + (sat - x) * (warmth * 0.65f);
            }
            // 5 Hz DC blocker, always on (switching it with the warmth would click)
            const float yDc = x - cf.dcX1 + 0.9992f * cf.dcY1;
            cf.dcX1 = x;
            cf.dcY1 = yDc;
            x = yDc;

            channelData[ch][n] = x;
            peak = (std::max)(peak, std::abs(x));
        }

        // 5. Look-ahead limiter: the gain is already down when a peak leaves the 1.5 ms delay,
        //    so loud notes are turned down smoothly instead of being clipped (no crackle).
        constexpr float kCeiling = 0.944f; // -0.5 dBFS
        limReq_[static_cast<size_t>(limPos_)] = peak > kCeiling ? kCeiling / peak : 1.0f;
        float need = 1.0f;
        for (float g : limReq_) need = (std::min)(need, g);
        limGain_ += (need - limGain_) * (need < limGain_ ? limAtk_ : limRel_);
        for (int ch = 0; ch < activeCh; ++ch)
        {
            auto& dl = limDelay_[static_cast<std::size_t>(ch)];
            const float delayed = dl[static_cast<size_t>(limPos_)];
            dl[static_cast<size_t>(limPos_)] = channelData[ch][n];
            float y = delayed * limGain_;
            // last-resort smooth knee (continuous, slope 1 at the knee): never a hard edge
            const float ay = std::abs(y);
            if (ay > 0.92f)
                y = std::copysign(0.92f + 0.07f * std::tanh((ay - 0.92f) / 0.07f), y);
            channelData[ch][n] = y;
        }
        if (++limPos_ >= limLen_)
            limPos_ = 0;
    }

    meters.compGainReductionDb = maxCompGr;
    meters.deEsserReductionDb = maxDeEsserGr;
    return meters;
}

} // namespace yowell::dsp
