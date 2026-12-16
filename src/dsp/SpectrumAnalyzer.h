#pragma once

#include "../core/BuildConfig.h"
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>

namespace yowell::dsp
{

/**
 * Lock-free spectral analyzer using juce::dsp::FFT.
 * FFT size adapts automatically to architecture:
 *  - x64 Pro: 2048-point FFT
 *  - x86 Lite: 1024-point FFT
 */
class SpectrumAnalyzer
{
public:
    static constexpr int kFftOrder = core::kSpectrumFftOrder;
    static constexpr int kFftSize  = core::kSpectrumFftSize;
    static constexpr int kNumBins  = kFftSize / 2;

    SpectrumAnalyzer();

    void reset() noexcept;
    void pushSamples(const float* monoSamples, int numSamples) noexcept;

    // UI thread only: reads latest smoothed spectrum magnitudes in dB [-90..0]
    bool pullSpectrum(std::array<float, kNumBins>& outMagnitudesDb) noexcept;

private:
    juce::dsp::FFT fft_;
    juce::dsp::WindowingFunction<float> window_;

    std::array<float, kFftSize> fifo_{};
    std::array<float, kFftSize * 2> fftWork_{};
    int fifoIndex_ = 0;

    std::array<float, kNumBins> publishedBins_{};
    std::atomic<bool> nextBlockReady_{ false };
};

} // namespace yowell::dsp
