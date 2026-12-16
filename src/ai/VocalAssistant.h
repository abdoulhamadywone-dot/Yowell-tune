#pragma once

// YO WELL — vocal assistant.
//
// While the assistant listens, the audio thread measures every 10 ms of the raw input: overall
// level and six frequency bands (rumble, body, reference mids, presence, sibilance, air), sorted
// into "voice" and "background" frames with the neural network's voice detector. When enough
// singing has been heard, the message thread turns those statistics into settings: input level,
// noise reduction, low cut, EQ, de-esser and compressor (and the key, measured by the corrector).
//
// The audio thread only increments fixed-size histograms (no allocation, no lock). The message
// thread reads them only after the audio thread has acknowledged the end of the listening.

#include "../dsp/kv/Filters.h"
#include <array>
#include <atomic>
#include <cstdint>

namespace yowell::ai
{

struct AssistantSettings
{
    bool valid = false;
    float inputGainDb = 0.0f;
    float aiClean = 0.0f;        // %
    float hpfHz = 80.0f;
    float deEssThreshDb = -22.0f;
    float deEssAmount = 35.0f;   // %
    float eqLowDb = 0.0f, eqMidDb = 0.0f, eqHighDb = 0.0f;
    float compThreshDb = -18.0f, compRatio = 3.0f, compAttackMs = 10.0f, compReleaseMs = 120.0f, compMakeupDb = 2.0f;
    // what was measured (for the status text and the tests)
    float voiceDb = -100.0f, noiseDb = -100.0f, snrDb = 0.0f;
};

class VocalAssistant
{
public:
    enum Band { Full = 0, Rumble, Body, Mid, Presence, Sibilance, Air, NumBands };
    static constexpr int kBins = 240;          // 0.5 dB bins from -120 to 0 dBFS
    static constexpr float kVoiceSecondsWanted = 12.0f;
    static constexpr float kMaxSeconds = 90.0f;

    void prepare(double sampleRate);

    // message thread
    void start() noexcept;                    // clears and starts listening
    void requestStop() noexcept { stopRequested_.store(true); }
    bool isListening() const noexcept { return listening_.load(); }
    bool hasStopped() const noexcept { return !listening_.load(); }
    float voiceSeconds() const noexcept { return voiceFrames_.load() * 0.01f; }
    float totalSeconds() const noexcept { return totalFrames_.load() * 0.01f; }
    float progress() const noexcept { return voiceSeconds() / kVoiceSecondsWanted; }

    // Computes the settings from what was heard. lowPitchHz: low end of the sung range (0 = unknown).
    AssistantSettings compute(float lowPitchHz) const;

    // audio thread: raw input (before the input gain), voice probability of the neural detector,
    // and whether the pitch tracker currently hears a sung (pitched) note
    void process(const float* mono, int numSamples, float voiceProbability, bool pitched = false) noexcept;

    // Pure helper, exposed for tests: level (dBFS) at the given percentile of a histogram.
    static float percentileDb(const std::array<uint32_t, kBins>& h, float p) noexcept;

private:
    void endFrame(float voiceProbability, bool pitched) noexcept;

    double sr_ = 48000.0;
    int frameLen_ = 480, pos_ = 0;
    std::array<koravox::Biquad, NumBands> f1_{}, f2_{};
    std::array<double, NumBands> acc_{};
    std::array<float, NumBands> refDb_{};      // band levels of a reference vocal spectrum

    std::array<std::array<uint32_t, kBins>, NumBands> voiceHist_{};
    std::array<uint32_t, kBins> noiseHist_{};
    std::array<uint32_t, kBins> allHist_{};

    std::atomic<bool> listening_{ false }, stopRequested_{ false }, resetPending_{ false };
    std::atomic<int> voiceFrames_{ 0 }, totalFrames_{ 0 }, noiseFrames_{ 0 };
};

} // namespace yowell::ai
