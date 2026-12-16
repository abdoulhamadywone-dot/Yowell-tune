#pragma once

#include "../core/BuildConfig.h"
#include "../core/LockFreeQueue.h"
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <string>
#include <thread>

namespace yowell::ai
{

enum class AiExecutionMode
{
    DspFallback = 0,
    LiteX86,
    FullX64
};

/**
 * Real-time safe Vocal AI Cleaner & Noise Suppressor.
 * - Audio thread: Zero heap allocations, zero locks, zero model loading.
 *   Uses deterministic STFT Overlap-Add (4x sine-window COLA) with adaptive
 *   noise-floor tracking + optional async ONNX spectral mask refinement.
 * - Background worker thread (when YOWELL_HAS_ONNX=1): Runs Ort::Session off the audio thread.
 * - x86 Lite vs x64 Pro: Adapts FFT frame size (256 vs 512) and band count (16 vs 32).
 */
class VocalAiProcessor
{
public:
    static constexpr int kFftOrder = core::kIsX86 ? 8 : 9; // 256 (x86 Lite) or 512 (x64 Pro)
    static constexpr int kFftSize  = 1 << kFftOrder;
    static constexpr int kHopSize  = kFftSize / 4;          // 75% overlap (4x COLA)
    static constexpr int kNumBins  = (kFftSize / 2) + 1;
    static constexpr int kAiBands  = core::kIsX86 ? 16 : 32;

    VocalAiProcessor();
    ~VocalAiProcessor();

    void prepare(double sampleRate, int numChannels) noexcept;
    void reset() noexcept;

    // Off-audio-thread: request loading an ONNX model asynchronously
    bool loadModelAsync(const std::string& onnxFilePath);
    AiExecutionMode getActiveMode() const noexcept;
    bool isModelLoaded() const noexcept { return modelLoaded_.load(std::memory_order_acquire); }

    // Real-time audio callback (lock-free, allocation-free)
    void process(float* const* channelData,
                 int numChannels,
                 int numSamples,
                 float cleanAmountPercent) noexcept;

    int getLatencySamples() const noexcept { return kFftSize; }

private:
    struct AiFeatureFrame
    {
        std::array<float, kAiBands> bandLogPower{};
    };

    struct AiMaskFrame
    {
        std::array<float, kAiBands> bandGain{};
    };

    void processChannelFrame(int ch) noexcept;
    void startWorkerThread();
    void stopWorkerThread();
    void workerLoop();

    double sampleRate_ = 48000.0;
    int numChannels_ = 1;

    juce::dsp::FFT fft_;
    std::array<float, kFftSize> sineWindow_{};

    struct ChannelOlaState
    {
        std::array<float, kFftSize> inputRing{};
        std::array<float, kFftSize> outputRing{};
        std::array<float, kFftSize> dryDelay{};
        std::array<float, kFftSize * 2> fftBuffer{};
        std::array<float, kNumBins> noiseFloor{};
        std::array<float, kNumBins> smoothedGain{};
        int pos = 0;
        int hopCount = 0;
        int warmupFrames = 0;
    };
    std::array<ChannelOlaState, core::kMaxSupportedChannels> channels_{};

    // Lock-free bridge to background ONNX worker
    core::LockFreeQueue<AiFeatureFrame, 16> toWorkerQueue_;
    core::LockFreeQueue<AiMaskFrame, 16> fromWorkerQueue_;
    AiMaskFrame latestAiMask_{};
    float cleanMixSmoothed_ = 0.0f;

    std::atomic<bool> workerRunning_{ false };
    std::atomic<bool> modelLoaded_{ false };
    std::atomic<bool> modelLoadRequested_{ false };
    std::string pendingModelPath_;
    std::thread workerThread_;
};

} // namespace yowell::ai
