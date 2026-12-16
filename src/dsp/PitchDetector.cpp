#include "PitchDetector.h"
#include "DspConstants.h"
#include <algorithm>
#include <cmath>

namespace yowell::dsp
{

void PitchDetector::prepare(double sampleRate) noexcept
{
    sampleRate_ = (std::max)(8000.0, sampleRate);

    // Choose window size >= ~42 ms (2048 @ 48kHz, 4096 @ 96kHz) so YIN half-window supports >= 65 Hz (C2)
    const int desired = (sampleRate_ > 64000.0) ? 4096 : 2048;
    windowSize_ = (std::min)(desired, core::kMaxPitchWindowSamples);

    // Vocal fundamental range: ~65 Hz (C2) to ~1050 Hz (C6)
    minLag_ = (std::max)(8, static_cast<int>(sampleRate_ / 1050.0));
    maxLag_ = (std::min)((windowSize_ / 2) - 2, static_cast<int>(sampleRate_ / 65.0));
    if (maxLag_ <= minLag_ + 2)
        maxLag_ = minLag_ + 4;

    reset();
}

void PitchDetector::reset() noexcept
{
    ringBuffer_.fill(0.0f);
    analysisFrame_.fill(0.0f);
    cmndf_.fill(1.0f);
    writePos_ = 0;
    samplesSinceLastDetect_ = 0;
    lastResult_ = {};
    unvoicedHoldFrames_ = 0;
}

void PitchDetector::pushSamples(const float* monoSamples, int numSamples) noexcept
{
    if (monoSamples == nullptr || numSamples <= 0)
        return;

    for (int i = 0; i < numSamples; ++i)
    {
        ringBuffer_[static_cast<std::size_t>(writePos_)] = monoSamples[i];
        writePos_ = (writePos_ + 1) % windowSize_;
    }
    samplesSinceLastDetect_ += numSamples;
}

PitchDetectionResult PitchDetector::detect() noexcept
{
    // Throttle full YIN O(W*maxLag) scan to ~128-sample hops (~2.7 ms @ 48 kHz)
    // to keep CPU low on 32/64-sample DAW buffers while preserving responsiveness.
    const int detectHop = (sampleRate_ > 64000.0) ? 256 : 128;
    if (samplesSinceLastDetect_ > 0 && samplesSinceLastDetect_ < detectHop)
        return lastResult_;
    samplesSinceLastDetect_ = 0;

    // Copy chronological window out of ring buffer
    float energySum = 0.0f;
    for (int i = 0; i < windowSize_; ++i)
    {
        const int idx = (writePos_ + i) % windowSize_;
        const float s = ringBuffer_[static_cast<std::size_t>(idx)];
        analysisFrame_[static_cast<std::size_t>(i)] = s;
        energySum += s * s;
    }

    const float rms = std::sqrt(energySum / static_cast<float>(windowSize_));
    // Silence / breath gate (-56 dBFS)
    if (rms < 0.0016f)
    {
        ++unvoicedHoldFrames_;
        if (unvoicedHoldFrames_ > 3)
        {
            lastResult_.voiced = false;
            lastResult_.confidence = 0.0f;
            lastResult_.frequencyHz = 0.0f;
        }
        return lastResult_;
    }

    const int halfWin = windowSize_ / 2;
    cmndf_[0] = 1.0f;
    float runningSum = 0.0f;

    for (int tau = 1; tau <= maxLag_ + 1 && tau < halfWin; ++tau)
    {
        float diffSum = 0.0f;
        for (int j = 0; j < halfWin; ++j)
        {
            const float d = analysisFrame_[static_cast<std::size_t>(j)]
                          - analysisFrame_[static_cast<std::size_t>(j + tau)];
            diffSum += d * d;
        }
        runningSum += diffSum;
        cmndf_[static_cast<std::size_t>(tau)] =
            (runningSum > 1.0e-9f) ? (diffSum * static_cast<float>(tau) / runningSum) : 1.0f;
    }

    // Find first local minimum below absolute threshold (YIN step 4)
    constexpr float kThreshold = 0.18f;
    int bestTau = -1;
    float bestVal = 1.0f;

    for (int tau = minLag_; tau <= maxLag_; ++tau)
    {
        const float val = cmndf_[static_cast<std::size_t>(tau)];
        if (val < kThreshold)
        {
            while (tau + 1 <= maxLag_ &&
                   cmndf_[static_cast<std::size_t>(tau + 1)] < cmndf_[static_cast<std::size_t>(tau)])
            {
                ++tau;
            }
            bestTau = tau;
            bestVal = cmndf_[static_cast<std::size_t>(tau)];
            break;
        }
        if (val < bestVal)
        {
            bestVal = val;
            bestTau = tau;
        }
    }

    if (bestTau < minLag_ || bestVal > 0.35f)
    {
        ++unvoicedHoldFrames_;
        if (unvoicedHoldFrames_ > 4)
        {
            lastResult_.voiced = false;
            lastResult_.confidence = clampf(1.0f - bestVal, 0.0f, 1.0f);
        }
        return lastResult_;
    }

    // Parabolic interpolation for sub-sample precision
    float refinedTau = static_cast<float>(bestTau);
    if (bestTau > minLag_ && bestTau < maxLag_)
    {
        const float s0 = cmndf_[static_cast<std::size_t>(bestTau - 1)];
        const float s1 = cmndf_[static_cast<std::size_t>(bestTau)];
        const float s2 = cmndf_[static_cast<std::size_t>(bestTau + 1)];
        const float denom = 2.0f * (2.0f * s1 - s0 - s2);
        if (std::abs(denom) > 1.0e-6f)
            refinedTau += clampf((s0 - s2) / denom, -0.5f, 0.5f);
    }

    const float detectedHz = static_cast<float>(sampleRate_) / refinedTau;
    if (detectedHz >= 60.0f && detectedHz <= 1100.0f)
    {
        unvoicedHoldFrames_ = 0;
        lastResult_.frequencyHz = detectedHz;
        lastResult_.confidence = clampf(1.0f - bestVal, 0.0f, 1.0f);
        lastResult_.voiced = true;
    }

    samplesSinceLastDetect_ = 0;
    return lastResult_;
}

} // namespace yowell::dsp
