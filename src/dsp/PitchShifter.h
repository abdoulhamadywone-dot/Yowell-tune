#pragma once

#include "../core/BuildConfig.h"
#include <array>

namespace yowell::dsp
{

/**
 * Real-time Formant-Preserving Pitch & Formant Shifter.
 * Architecture:
 *  - Mono-sum Levinson-Durbin LPC envelope analysis (reflection coefficients k_1..k_P)
 *  - Optional spectral frequency warping for independent Formant Shifting
 *  - Guaranteed-stable PARCOR Lattice analysis (whitening) & synthesis filters
 *  - Dual-phasor Hann-windowed cubic-Hermite excitation pitch shifter
 *  - Smooth unity-bypass crossfade when pitchRatio ~ 1.0 and formantShift ~ 0.0
 * Zero heap allocations in process().
 */
class PitchShifter
{
public:
    static constexpr int kMaxOrder = core::kLpcOrder;
    static constexpr int kAnalysisFrameSize = 512;
    static constexpr int kHopSize = 128;
    static constexpr int kDelayBufSize = 4096;
    static constexpr int kDelayBufMask = kDelayBufSize - 1;
    static constexpr int kWarpBins = 64;

    void prepare(double sampleRate, int numChannels) noexcept;
    void reset() noexcept;

    void process(float* const* channelData,
                 int numChannels,
                 int numSamples,
                 float targetPitchRatio,
                 float formantShiftSemitones,
                 bool preserveFormants) noexcept;

    int getLatencySamples() const noexcept { return dryDelaySamples_; }

private:
    void updateLpcCoefficients(float formantShiftSemitones, bool preserveFormants) noexcept;
    static void levinsonDurbin(const float* autocorr, int order, float* outRefl, float* outPoly) noexcept;
    float readCubicHermite(int ch, float delaySamples) const noexcept;

    double sampleRate_ = 48000.0;
    int numChannels_ = 1;
    float grainLenSamples_ = 1024.0f;
    int dryDelaySamples_ = 516;

    // Analysis hop buffer (mono sum)
    std::array<float, kAnalysisFrameSize> monoRing_{};
    std::array<float, kAnalysisFrameSize> hannWindow_{};
    int monoWritePos_ = 0;
    int hopCounter_ = 0;

    // Precomputed cosine table for formant spectral warping
    std::array<std::array<float, kWarpBins>, kMaxOrder + 1> cosTable_{};

    // Target & smoothed PARCOR reflection coefficients (always |k| < 0.96 -> unconditionally stable)
    std::array<float, kMaxOrder + 1> targetAnalysisK_{};
    std::array<float, kMaxOrder + 1> targetSynthK_{};
    std::array<float, kMaxOrder + 1> currentAnalysisK_{};
    std::array<float, kMaxOrder + 1> currentSynthK_{};

    // Per-channel lattice filter states & excitation delay lines
    struct ChannelState
    {
        std::array<float, kMaxOrder + 1> anaState{};
        std::array<float, kMaxOrder + 1> synState{};
        std::array<float, kDelayBufSize> excDelay{};
        std::array<float, kDelayBufSize> dryDelay{};
        int delayWritePos = 0;
        float inputRms = 0.0f;
        float outputRms = 0.0f;
    };
    std::array<ChannelState, core::kMaxSupportedChannels> channels_{};

    float phasor_ = 0.0f;
    float smoothedPitchRatio_ = 1.0f;
    float wetMixSmoothed_ = 0.0f;
    float lastFormantShiftSt_ = 0.0f;
    bool  lastPreserveFormants_ = true;
};

} // namespace yowell::dsp
