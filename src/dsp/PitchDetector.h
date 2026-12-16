#pragma once

#include "../core/BuildConfig.h"
#include <array>
#include <vector>

namespace yowell::dsp
{

struct PitchDetectionResult
{
    float frequencyHz = 0.0f;
    float confidence = 0.0f;
    bool  voiced = false;
};

/**
 * Real-time YIN pitch detector (cumulative mean normalized difference).
 * Zero allocations after prepare(). Suitable for low-latency vocal tracking.
 */
class PitchDetector
{
public:
    void prepare(double sampleRate) noexcept;
    void reset() noexcept;

    void pushSamples(const float* monoSamples, int numSamples) noexcept;
    PitchDetectionResult detect() noexcept;

    int getWindowSize() const noexcept { return windowSize_; }

private:
    double sampleRate_ = 48000.0;
    int windowSize_ = 1024;
    int minLag_ = 44;
    int maxLag_ = 740;
    int writePos_ = 0;
    int samplesSinceLastDetect_ = 0;

    std::array<float, core::kMaxPitchWindowSamples> ringBuffer_{};
    std::array<float, core::kMaxPitchWindowSamples> analysisFrame_{};
    std::array<float, core::kMaxPitchWindowSamples / 2> cmndf_{};

    PitchDetectionResult lastResult_{};
    int unvoicedHoldFrames_ = 0;
};

} // namespace yowell::dsp
