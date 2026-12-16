#include "SpectrumAnalyzer.h"
#include "DspConstants.h"
#include <algorithm>
#include <cmath>

namespace yowell::dsp
{

SpectrumAnalyzer::SpectrumAnalyzer()
    : fft_(kFftOrder),
      window_(static_cast<std::size_t>(kFftSize), juce::dsp::WindowingFunction<float>::hann)
{
    reset();
}

void SpectrumAnalyzer::reset() noexcept
{
    fifo_.fill(0.0f);
    fftWork_.fill(0.0f);
    publishedBins_.fill(-90.0f);
    fifoIndex_ = 0;
    nextBlockReady_.store(false, std::memory_order_release);
}

void SpectrumAnalyzer::pushSamples(const float* monoSamples, int numSamples) noexcept
{
    if (monoSamples == nullptr || numSamples <= 0)
        return;

    for (int i = 0; i < numSamples; ++i)
    {
        fifo_[static_cast<std::size_t>(fifoIndex_)] = monoSamples[i];
        ++fifoIndex_;

        if (fifoIndex_ >= kFftSize)
        {
            if (!nextBlockReady_.load(std::memory_order_acquire))
            {
                std::copy(fifo_.begin(), fifo_.end(), fftWork_.begin());
                std::fill(fftWork_.begin() + kFftSize, fftWork_.end(), 0.0f);

                window_.multiplyWithWindowingTable(fftWork_.data(), static_cast<std::size_t>(kFftSize));
                fft_.performFrequencyOnlyForwardTransform(fftWork_.data());

                const float scale = 2.0f / static_cast<float>(kFftSize);
                for (int b = 0; b < kNumBins; ++b)
                {
                    const float mag = fftWork_[static_cast<std::size_t>(b)] * scale;
                    const float db = clampf(linearToDb(mag), -90.0f, 0.0f);
                    publishedBins_[static_cast<std::size_t>(b)] = db;
                }
                nextBlockReady_.store(true, std::memory_order_release);
            }
            fifoIndex_ = 0;
        }
    }
}

bool SpectrumAnalyzer::pullSpectrum(std::array<float, kNumBins>& outMagnitudesDb) noexcept
{
    if (!nextBlockReady_.load(std::memory_order_acquire))
        return false;

    for (int b = 0; b < kNumBins; ++b)
    {
        const float target = publishedBins_[static_cast<std::size_t>(b)];
        outMagnitudesDb[static_cast<std::size_t>(b)] =
            outMagnitudesDb[static_cast<std::size_t>(b)] * 0.68f + target * 0.32f;
    }

    nextBlockReady_.store(false, std::memory_order_release);
    return true;
}

} // namespace yowell::dsp
