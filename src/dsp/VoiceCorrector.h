#pragma once

// YO WELL — artifact-free pitch correction (pitch-synchronous overlap-add).
//
// Same engine as KoraVox 1.3: one pitch mark is placed on every glottal pulse of the voice, then
// the voice is rebuilt by overlap-adding two-period grains re-spaced to the corrected period.
// Formants and transients stay natural, there is no "metallic" or "flanger" sound, and the CPU
// load is small and regular (no FFT frames).

#include "../core/BuildConfig.h"
#include "DspConstants.h"
#include "kv/Psola.h"
#include <array>
#include <atomic>
#include <cstdint>
#include <vector>

namespace yowell::dsp
{

struct CorrectorParams
{
    bool enabled = true;
    int keyRoot = 0;                        // 0 = C
    ScaleType scale = ScaleType::Chromatic;
    float correction = 0.9f;                // 0..1
    float retuneMs = 25.0f;                 // 0 = instant (robot effect) .. 200 = very gentle
    float humanize = 0.2f;                  // 0..1 keeps the singer's vibrato and softens held notes
    float formantSt = 0.0f;                 // -6..+6 semitones
    bool formantPreserve = true;            // false: formants follow the corrected pitch
};

struct KeyEstimate
{
    int key = -1;            // 0..11, -1 = not enough singing heard yet
    bool minor = false;
    float confidence = 0.0f; // 0..1
    float seconds = 0.0f;    // in-tune singing analysed
};

class VoiceCorrector
{
public:
    VoiceCorrector();

    void prepare(double sampleRate, int numChannels);
    void reset();

    int getLatencySamples() const noexcept { return latency_; }

    // In place, any block size, numChannels 1 or 2.
    void process(float* const* channelData, int numChannels, int numSamples, const CorrectorParams& p) noexcept;

    // Latest analysis (written by the audio thread, read by the UI).
    float getInputMidi() const noexcept     { return inputMidi_.load(std::memory_order_relaxed); }
    float getTargetMidi() const noexcept    { return targetMidi_.load(std::memory_order_relaxed); }
    float getCorrectedMidi() const noexcept { return correctedMidi_.load(std::memory_order_relaxed); }
    float getClarity() const noexcept       { return clarity_.load(std::memory_order_relaxed); }
    bool  isVoiced() const noexcept         { return voiced_.load(std::memory_order_relaxed); }

    // Key detection: start (clears what was heard), read the estimate at any time, stop.
    void startKeyListening() noexcept { keyResetPending_.store(true); keyListening_.store(true); }
    void stopKeyListening() noexcept  { keyListening_.store(false); }
    bool isKeyListening() const noexcept { return keyListening_.load(); }
    KeyEstimate getKeyEstimate() const noexcept;
    static KeyEstimate estimateKey(const float* histogram12) noexcept;

    // Pitch range of the singer, used by the vocal assistant (only filled while key listening).
    float getPitchPercentileHz(float percentile) const noexcept;

    // Diagnostics for tests: grains that arrived too late to be complete (must stay 0).
    int lateGrains() const noexcept;

    static koravox::Scale toKoraScale(ScaleType s) noexcept;

private:
    static constexpr int kChunk = 64;

    void processChunk(float* const* channelData, int numChannels, int offset, int n, const CorrectorParams& p) noexcept;
    void controlMark(int64_t k, const koravox::PitchMark& m, const CorrectorParams& p) noexcept;

    double sr_ = 48000.0;
    int numChannels_ = 1;
    int latency_ = 0;

    koravox::PitchDetector detector_;
    koravox::InputRing monoRing_;
    std::array<koravox::InputRing, core::kMaxSupportedChannels> chRing_;
    koravox::MarkTracker marks_;
    std::array<koravox::GrainVoice, core::kMaxSupportedChannels> voice_;
    std::vector<koravox::GrainControl> ctl_;
    std::array<koravox::DelayLine, core::kMaxSupportedChannels> dryDelay_;

    std::vector<float> mono_;
    std::array<std::vector<float>, core::kMaxSupportedChannels> wet_;

    // per-mark control state
    koravox::NoteQuantizer quant_;
    int lastNote_ = -1000;
    float svf1_ = 0.0f, svf2_ = 0.0f;   // 2.5 Hz low-pass of the sung pitch (vibrato extraction)
    float corr_ = 0.0f;                 // retune-smoothed correction
    float noteAge_ = 0.0f, unvoicedTime_ = 1.0f;
    float lastShift_ = 0.0f;
    float procMix_ = 0.0f, voicedMix_ = 0.0f;
    int64_t outHint_ = 0;

    std::atomic<float> inputMidi_{ 0.0f }, targetMidi_{ 0.0f }, correctedMidi_{ 0.0f }, clarity_{ 0.0f };
    std::atomic<bool> voiced_{ false };

    std::atomic<bool> keyListening_{ false }, keyResetPending_{ false };
    std::array<std::atomic<float>, 12> keyHist_;
    std::array<std::atomic<float>, 128> pitchHist_;   // seconds of singing per MIDI note
};

} // namespace yowell::dsp
