#include "ScaleQuantizer.h"
#include <cmath>

namespace yowell::dsp
{

void ScaleQuantizer::prepare(double sampleRate) noexcept
{
    sampleRate_ = (std::max)(8000.0, sampleRate);
    reset();
}

void ScaleQuantizer::reset() noexcept
{
    smoothedRatio_ = 1.0f;
    lastTargetMidi_ = 60.0f;
    slowMidiTracker_ = 60.0f;
    hasTrackedNote_ = false;
}

int ScaleQuantizer::findNearestAllowedMidi(float midiFloat, int keyRoot, ScaleType scale) const noexcept
{
    const auto& masks = getScaleMasks();
    const int scaleIdx = clampf(static_cast<float>(scale), 0.0f, static_cast<float>(ScaleType::Count) - 1.0f) >= 0.0f
        ? static_cast<int>(scale)
        : 0;
    const auto& mask = masks[static_cast<std::size_t>(scaleIdx)];

    const int baseMidi = static_cast<int>(std::round(midiFloat));
    int bestMidi = baseMidi;
    float bestDist = 1.0e6f;

    // Search +/- 12 semitones around detected note
    for (int offset = -12; offset <= 12; ++offset)
    {
        const int cand = baseMidi + offset;
        if (cand < 24 || cand > 108)
            continue;

        const int pitchClass = ((cand - keyRoot) % 12 + 12) % 12;
        if (mask[static_cast<std::size_t>(pitchClass)])
        {
            const float dist = std::abs(static_cast<float>(cand) - midiFloat);
            if (dist < bestDist)
            {
                bestDist = dist;
                bestMidi = cand;
            }
        }
    }
    return bestMidi;
}

QuantizerResult ScaleQuantizer::process(float detectedHz,
                                        bool voiced,
                                        float confidence,
                                        int blockSamples,
                                        const QuantizerSettings& settings) noexcept
{
    QuantizerResult res;

    if (!settings.enabled || !voiced || detectedHz <= 20.0f)
    {
        // Gently relax toward unity ratio on unvoiced consonants / silence
        const float dtSec = static_cast<float>(blockSamples) / static_cast<float>(sampleRate_);
        const float relaxCoeff = 1.0f - std::exp(-dtSec / 0.035f);
        smoothedRatio_ += (1.0f - smoothedRatio_) * relaxCoeff;

        res.pitchRatio = smoothedRatio_;
        res.targetHz = detectedHz;
        res.correctedHz = detectedHz * smoothedRatio_;
        return res;
    }

    const float inputMidi = hzToMidi(detectedHz);
    const int targetMidi = findNearestAllowedMidi(inputMidi, settings.keyRoot, settings.scale);
    const float targetMidiF = static_cast<float>(targetMidi);

    // Track slow pitch center for humanize (preserves expressive vibrato around target note)
    if (!hasTrackedNote_ || std::abs(targetMidiF - lastTargetMidi_) > 0.5f)
    {
        slowMidiTracker_ = inputMidi;
        lastTargetMidi_ = targetMidiF;
        hasTrackedNote_ = true;
    }
    else
    {
        const float dtSec = static_cast<float>(blockSamples) / static_cast<float>(sampleRate_);
        const float trackAlpha = 1.0f - std::exp(-dtSec / 0.12f);
        slowMidiTracker_ += (inputMidi - slowMidiTracker_) * trackAlpha;
    }

    const float centsErr = (inputMidi - targetMidiF) * 100.0f;
    const float corrDepth = clampf(settings.correctionAmount * 0.01f, 0.0f, 1.0f);
    const float humanizeNorm = clampf(settings.humanize * 0.01f, 0.0f, 1.0f);

    // Humanize preserves rapid micro-deviations (vibrato) when pitch is within +/- 65 cents of target
    const float vibratoDelta = inputMidi - slowMidiTracker_;
    const float vibratoWeight = (std::abs(centsErr) < 65.0f) ? (humanizeNorm * 0.65f) : 0.0f;

    const float desiredMidi = targetMidiF + vibratoDelta * vibratoWeight;
    const float blendedMidi = inputMidi + (desiredMidi - inputMidi) * corrDepth;
    const float desiredRatio = clampf(std::pow(2.0f, (blendedMidi - inputMidi) / 12.0f), 0.5f, 2.0f);

    // Retune speed slew limiter
    const float dtSec = static_cast<float>(blockSamples) / static_cast<float>(sampleRate_);
    const float tauSec = (std::max)(0.0015f, settings.retuneSpeedMs * 0.001f);
    // Confidence-weighted speed so unstable breaths don't whip pitch
    const float effectiveAlpha = (1.0f - std::exp(-dtSec / tauSec)) * clampf(confidence, 0.25f, 1.0f);
    smoothedRatio_ += (desiredRatio - smoothedRatio_) * effectiveAlpha;
    smoothedRatio_ = clampf(smoothedRatio_, 0.5f, 2.0f);

    res.targetMidiNote = targetMidi;
    res.targetHz = midiToHz(targetMidiF);
    res.correctedHz = detectedHz * smoothedRatio_;
    res.pitchRatio = smoothedRatio_;
    res.centsError = centsErr;
    return res;
}

} // namespace yowell::dsp
