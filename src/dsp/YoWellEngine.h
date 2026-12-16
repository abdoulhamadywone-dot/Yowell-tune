#pragma once

#include "../core/BuildConfig.h"
#include "../core/LockFreeQueue.h"
#include "../ai/NeuralDenoiser.h"
#include "../ai/VocalAssistant.h"
#include "SpectrumAnalyzer.h"
#include "Crystal.h"
#include "VocalChain.h"
#include "VoiceCorrector.h"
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

    CorrectorParams corrector{};
    float aiCleanAmount = 25.0f;   // %
    VocalChainParams vocalChain{};
    CrystalParams crystal{};
};

/**
 * Top-level YO WELL real-time engine:
 *   input gain -> neural denoiser -> artifact-free pitch correction (PSOLA) -> vocal chain
 *   -> crystal (sparkle + octave shimmer) -> output gain -> dry/wet (latency-aligned dry).
 * Every buffer is allocated in prepare(); processBlock() never allocates and never locks.
 * The latency is constant for a given sample rate, whatever the settings.
 */
class YoWellEngine
{
public:
    void prepare(double sampleRate, int maxBlockSize, int numChannels);
    void reset() noexcept;

    // monoSource: channel 0 holds a mono voice and numChannels is 2. The voice is cleaned, tuned and
    // mixed once (half the CPU), then the Cristal halo and the output are rendered in stereo.
    void processBlock(float* const* channelData, int numChannels, int numSamples, const EngineParams& params,
                      bool monoSource = false) noexcept;

    int getLatencySamples() const noexcept { return latency_; }

    bool popTelemetry(core::PitchTelemetryFrame& out) noexcept { return telemetryQueue_.pop(out); }

    SpectrumAnalyzer& getSpectrumAnalyzer() noexcept { return spectrumAnalyzer_; }
    VoiceCorrector& getCorrector() noexcept { return corrector_; }
    ai::NeuralDenoiser& getDenoiser() noexcept { return denoiser_; }
    ai::VocalAssistant& getAssistant() noexcept { return assistant_; }

private:
    static constexpr int kChunk = 256;

    void processChunk(float* const* ch, int nCh, int off, int n, const EngineParams& p, bool monoSource) noexcept;

    double sampleRate_ = 48000.0;
    int numChannels_ = 2;
    int latency_ = 0;

    ai::NeuralDenoiser denoiser_;
    ai::VocalAssistant assistant_;
    VoiceCorrector corrector_;
    VocalChain vocalChain_;
    Crystal crystal_;
    std::array<std::vector<float>, core::kMaxSupportedChannels> octave_;
    SpectrumAnalyzer spectrumAnalyzer_;

    std::vector<float> mono_;
    std::array<std::vector<float>, core::kMaxSupportedChannels> dryLine_;
    int dryMask_ = 0, dryPos_ = 0;

    float bypassWetSmoothed_ = 1.0f;
    float inputGainSmoothed_ = 1.0f;
    float outputGainSmoothed_ = 1.0f;
    float smooth_ = 0.002f;
    int telemetryCountdown_ = 0;

    core::LockFreeQueue<core::PitchTelemetryFrame, 64> telemetryQueue_;
};

} // namespace yowell::dsp
