#pragma once

#include "../core/BuildConfig.h"
#include <array>
#include <vector>

namespace yowell::dsp
{

struct VocalChainParams
{
    float hpfFreqHz = 75.0f;
    float deEsserThreshDb = -22.0f;
    float deEsserAmount = 35.0f;  // 0..100
    float eqLowDb = 0.0f;
    float eqMidDb = 1.5f;
    float eqHighDb = 2.0f;
    float compThreshDb = -18.0f;
    float compRatio = 3.2f;
    float compAttackMs = 10.0f;
    float compReleaseMs = 120.0f;
    float compMakeupDb = 2.0f;
    float warmthAmount = 15.0f;   // 0..100
};

struct VocalChainMeters
{
    float compGainReductionDb = 0.0f;
    float deEsserReductionDb = 0.0f;
};

/**
 * Complete real-time vocal channel strip:
 * HPF -> Dynamic De-Esser -> 3-Band Musical EQ -> Soft-Knee Vocal Compressor (RMS detector) -> Warmth
 * -> look-ahead peak limiter (-0.5 dBFS, no clipping, no discontinuity).
 * Zero heap allocations after prepare(). Constant latency: getLatencySamples() (the limiter look-ahead).
 */
class VocalChain
{
public:
    void prepare(double sampleRate, int numChannels);
    void reset() noexcept;
    int getLatencySamples() const noexcept { return limLen_; }

    VocalChainMeters process(float* const* channelData,
                             int numChannels,
                             int numSamples,
                             const VocalChainParams& params) noexcept;

private:
    struct Biquad
    {
        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
        float a1 = 0.0f, a2 = 0.0f;
        float z1 = 0.0f, z2 = 0.0f;

        void reset() noexcept { z1 = 0.0f; z2 = 0.0f; }

        float process(float x) noexcept
        {
            const float y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }

        void setHighPass(double sr, float freqHz, float q = 0.70710678f) noexcept;
        void setBandPass(double sr, float freqHz, float q) noexcept;
        void setLowShelf(double sr, float freqHz, float slope, float gainDb) noexcept;
        void setPeak(double sr, float freqHz, float q, float gainDb) noexcept;
        void setHighShelf(double sr, float freqHz, float slope, float gainDb) noexcept;
    };

    void updateFilterCoefficients(const VocalChainParams& params) noexcept;

    double sampleRate_ = 48000.0;
    int numChannels_ = 1;

    struct ChannelFilters
    {
        Biquad hpf;
        Biquad deEsserSidechain;
        Biquad deEsserDynamicShelf;
        Biquad eqLow;
        Biquad eqMid;
        Biquad eqHigh;
        float dcX1 = 0.0f;
        float dcY1 = 0.0f;
    };
    std::array<ChannelFilters, core::kMaxSupportedChannels> filters_{};

    float deEsserEnv_ = 0.0f;
    float compEnvDb_ = -96.0f;
    float compRms_ = 0.0f;

    // look-ahead limiter
    std::array<std::vector<float>, core::kMaxSupportedChannels> limDelay_;
    std::vector<float> limReq_;
    int limLen_ = 0, limPos_ = 0;
    float limGain_ = 1.0f, limAtk_ = 0.1f, limRel_ = 0.001f;

    // Cached parameters to avoid recomputing trig every block when static
    float lastHpfFreq_ = -1.0f;
    float lastEqLow_ = -999.0f;
    float lastEqMid_ = -999.0f;
    float lastEqHigh_ = -999.0f;
};

} // namespace yowell::dsp
