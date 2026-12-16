#pragma once

// YO WELL — "Cristal": the bright, glassy pop / afro vocal of the moment.
//
//  1. Sparkle: a harmonic exciter on the top of the voice (3-16 kHz) plus an "air" shelf, so the
//     voice sounds expensive and clear without raising the harsh 2-4 kHz zone.
//  2. Shimmer: the corrected voice one octave up (from the PSOLA engine, formants kept) sent into a
//     bright, wide, long reverb: the crystal halo heard behind modern lead vocals.
// No allocation and no lock in process(); no added latency (the octave voice is already aligned).

#include "../core/BuildConfig.h"
#include "kv/Filters.h"
#include <array>
#include <vector>

namespace yowell::dsp
{

struct CrystalParams
{
    bool enabled = false;
    float amount = 40.0f;   // 0..100 sparkle + air
    float shimmer = 25.0f;  // 0..100 octave halo level
};

class Crystal
{
public:
    void prepare(double sampleRate, int numChannels);
    void reset() noexcept;

    // channelData: the processed voice (in place). octave: the +12 st voice per channel (may be null).
    void process(float* const* channelData, const float* const* octave, int numChannels, int numSamples,
                 const CrystalParams& p) noexcept;

    bool needsOctave(const CrystalParams& p) const noexcept { return p.enabled && p.shimmer > 0.05f; }

private:
    float sr_ = 48000.0f;
    int numChannels_ = 2;

    struct Band
    {
        koravox::Biquad hp1, hp2, post, air;
    };
    std::array<Band, core::kMaxSupportedChannels> band_{};

    // shimmer reverb: pre-delay, input filters, 4 allpass diffusers, 8-line feedback delay network
    koravox::Biquad inHp_, inLp_;
    std::vector<float> pre_;
    int preLen_ = 0, prePos_ = 0;
    static constexpr int kAp = 4, kLines = 8;
    std::array<std::vector<float>, kAp> ap_;
    std::array<int, kAp> apPos_{};
    std::array<std::vector<float>, kLines> line_;
    std::array<int, kLines> linePos_{};
    std::array<int, kLines> lineLen_{};
    std::array<float, kLines> damp_{};
    float lineGain_ = 0.85f;
    float dampCoef_ = 0.2f;

    float amountSm_ = 0.0f, shimmerSm_ = 0.0f, onSm_ = 0.0f, smooth_ = 0.001f;
};

} // namespace yowell::dsp
