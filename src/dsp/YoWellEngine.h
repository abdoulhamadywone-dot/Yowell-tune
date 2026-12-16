#pragma once

#include "../core/BuildConfig.h"
#include "../core/LockFreeQueue.h"
#include "../ai/VocalAiProcessor.h"
#include "PitchDetector.h"
#include "PitchShifter.h"
#include "ScaleQuantizer.h"
#include "SpectrumAnalyzer.h"
#include "VocalChain.h"
#include <array>
#include <vector>

namespace yowell::dsp
{

struct EngineParams
{
    bool  bypass = false;
    float inputGainDb = 0.0f;
    float outputGainDb = 0.0f;
    float dryWetMix = 100.0f;

    QuantizerSettings quantizer{};
    float formantShiftSt = 0.0f;
    bool  formantPreserve = true;

    float aiCleanAmount = 25.0f;
    VocalChainParams vocalChain{};
};

/**
 * Top-level YO WELL real-time audio processing engine.
 * Pre-allocates scratch buffers in prepare(); zero heap allocations in processBlock().
 */
class YoWellEngine
{
public:
    void prepare(double sampleRate, int maxBlockSize, int numChannels);
    void reset() noexcept;

    void processBlock(float* const* channelData,
                      int numChannels,
                      int numSamples,
                      const EngineParams& params) noexcept;

    int getLatencySamples() const noexcept;

    bool popTelemetry(core::PitchTelemetryFrame& out) noexcept
    {
        return telemetryQueue_.pop(out);
    }

    SpectrumAnalyzer& getSpectrumAnalyzer() noexcept { return spectrumAnalyzer_; }
    ai::VocalAiProcessor& getAiProcessor() noexcept { return aiProcessor_; }

private:
    double sampleRate_ = 48000.0;
    int maxBlockSize_ = 512;
    int numChannels_ = 2;

    PitchDetector pitchDetector_;
    ScaleQuantizer scaleQuantizer_;
    PitchShifter pitchShifter_;
    ai::VocalAiProcessor aiProcessor_;
    VocalChain vocalChain_;
    SpectrumAnalyzer spectrumAnalyzer_;

    // Pre-allocated scratch buffers (never resized in processBlock)
    std::vector<float> monoScratch_;
    std::array<std::vector<float>, core::kMaxSupportedChannels> dryScratch_;
    std::array<float*, core::kMaxSupportedChannels> dryPtrs_{};

    // Delay compensation for dry/wet mix when AI OLA + PitchShifter add latency
    static constexpr int kDryDelayBufSize = 4096;
    static constexpr int kDryDelayBufMask = kDryDelayBufSize - 1;
    std::array<std::array<float, kDryDelayBufSize>, core::kMaxSupportedChannels> dryDelayLine_{};
    int dryDelayWritePos_ = 0;

    float bypassWetSmoothed_ = 1.0f;
    float inputGainSmoothed_ = 1.0f;
    float outputGainSmoothed_ = 1.0f;

    core::LockFreeQueue<core::PitchTelemetryFrame, 64> telemetryQueue_;
};

} // namespace yowell::dsp
