#pragma once

#include "DspConstants.h"

namespace yowell::dsp
{

struct QuantizerSettings
{
    int   keyRoot = 0;          // 0=C .. 11=B
    ScaleType scale = ScaleType::Chromatic;
    float retuneSpeedMs = 25.0f;
    float humanize = 20.0f;     // 0..100 %
    float correctionAmount = 90.0f; // 0..100 %
    bool  enabled = true;
};

struct QuantizerResult
{
    float targetHz = 0.0f;
    float correctedHz = 0.0f;
    float pitchRatio = 1.0f;
    float centsError = 0.0f;
    int   targetMidiNote = -1;
};

/**
 * Musical scale quantizer with retune-speed slew limiting and vibrato humanization.
 * Zero allocations.
 */
class ScaleQuantizer
{
public:
    void prepare(double sampleRate) noexcept;
    void reset() noexcept;

    QuantizerResult process(float detectedHz,
                            bool voiced,
                            float confidence,
                            int blockSamples,
                            const QuantizerSettings& settings) noexcept;

private:
    int findNearestAllowedMidi(float midiFloat, int keyRoot, ScaleType scale) const noexcept;

    double sampleRate_ = 48000.0;
    float smoothedRatio_ = 1.0f;
    float lastTargetMidi_ = 60.0f;
    float slowMidiTracker_ = 60.0f;
    bool  hasTrackedNote_ = false;
};

} // namespace yowell::dsp
