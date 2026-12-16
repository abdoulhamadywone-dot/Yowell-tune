#include "YoWellEngine.h"
#include "DspConstants.h"
#include <algorithm>
#include <chrono>
#include <cmath>

namespace yowell::dsp
{

void YoWellEngine::prepare(double sampleRate, int maxBlockSize, int numChannels)
{
    sampleRate_ = (std::max)(8000.0, sampleRate);
    maxBlockSize_ = (std::max)(64, maxBlockSize);
    numChannels_ = (std::min)((std::max)(1, numChannels), core::kMaxSupportedChannels);

    monoScratch_.assign(static_cast<std::size_t>(maxBlockSize_), 0.0f);
    for (int ch = 0; ch < core::kMaxSupportedChannels; ++ch)
    {
        dryScratch_[static_cast<std::size_t>(ch)].assign(static_cast<std::size_t>(maxBlockSize_), 0.0f);
        dryPtrs_[static_cast<std::size_t>(ch)] = dryScratch_[static_cast<std::size_t>(ch)].data();
    }

    pitchDetector_.prepare(sampleRate_);
    scaleQuantizer_.prepare(sampleRate_);
    pitchShifter_.prepare(sampleRate_, numChannels_);
    aiProcessor_.prepare(sampleRate_, numChannels_);
    vocalChain_.prepare(sampleRate_, numChannels_);
    spectrumAnalyzer_.reset();

    reset();
}

void YoWellEngine::reset() noexcept
{
    pitchDetector_.reset();
    scaleQuantizer_.reset();
    pitchShifter_.reset();
    aiProcessor_.reset();
    vocalChain_.reset();
    spectrumAnalyzer_.reset();
    telemetryQueue_.clear();

    for (auto& dl : dryDelayLine_)
        dl.fill(0.0f);
    dryDelayWritePos_ = 0;

    bypassWetSmoothed_ = 1.0f;
    inputGainSmoothed_ = 1.0f;
    outputGainSmoothed_ = 1.0f;
}

int YoWellEngine::getLatencySamples() const noexcept
{
    return aiProcessor_.getLatencySamples() + pitchShifter_.getLatencySamples();
}

void YoWellEngine::processBlock(float* const* channelData,
                                int numChannels,
                                int numSamples,
                                const EngineParams& params) noexcept
{
    if (channelData == nullptr || numChannels <= 0 || numSamples <= 0)
        return;

    const auto startTime = std::chrono::steady_clock::now();
    const int activeCh = (std::min)(numChannels, numChannels_);
    const int blockN = (std::min)(numSamples, static_cast<int>(monoScratch_.size()));
    const int totalLatency = getLatencySamples();

    const float targetInGain = dbToLinear(params.inputGainDb);
    const float targetOutGain = dbToLinear(params.outputGainDb);
    const float targetBypassWet = params.bypass ? 0.0f : clampf(params.dryWetMix * 0.01f, 0.0f, 1.0f);

    float inputPeak = 0.0f;

    // 1. Input Gain + Delay-Compensated Dry Snapshot + Mono Sum for Pitch Detector
    for (int n = 0; n < blockN; ++n)
    {
        inputGainSmoothed_ += (targetInGain - inputGainSmoothed_) * 0.02f;
        float mono = 0.0f;

        for (int ch = 0; ch < activeCh; ++ch)
        {
            const float x = channelData[ch][n] * inputGainSmoothed_;
            channelData[ch][n] = x;
            inputPeak = (std::max)(inputPeak, std::abs(x));
            mono += x;

            // Store in latency-compensated dry ring buffer
            auto& dl = dryDelayLine_[static_cast<std::size_t>(ch)];
            dl[static_cast<std::size_t>(dryDelayWritePos_)] = x;
            const int readIdx = (dryDelayWritePos_ - totalLatency) & kDryDelayBufMask;
            dryScratch_[static_cast<std::size_t>(ch)][static_cast<std::size_t>(n)] =
                dl[static_cast<std::size_t>(readIdx)];
        }
        dryDelayWritePos_ = (dryDelayWritePos_ + 1) & kDryDelayBufMask;
        monoScratch_[static_cast<std::size_t>(n)] = mono / static_cast<float>(activeCh);
    }

    // 2. AI Vocal Cleaner (STFT OLA + optional async ONNX mask)
    aiProcessor_.process(channelData, activeCh, blockN, params.aiCleanAmount);

    // 3. Pitch Detection & Musical Scale Quantization
    pitchDetector_.pushSamples(monoScratch_.data(), blockN);
    const auto pitchRes = pitchDetector_.detect();
    const auto quantRes = scaleQuantizer_.process(
        pitchRes.frequencyHz, pitchRes.voiced, pitchRes.confidence, blockN, params.quantizer);

    // 4. Formant-Preserving Pitch & Formant Shifter
    pitchShifter_.process(channelData, activeCh, blockN,
                          quantRes.pitchRatio, params.formantShiftSt, params.formantPreserve);

    // 5. Vocal Channel Strip (HPF -> De-Esser -> 3-Band EQ -> Compressor -> Warmth -> Safety Limiter)
    const auto stripMeters = vocalChain_.process(channelData, activeCh, blockN, params.vocalChain);

    // 6. Output Gain + Smooth Dry/Wet/Bypass Blend + Output Metering & Spectrum
    float outputPeak = 0.0f;
    for (int n = 0; n < blockN; ++n)
    {
        outputGainSmoothed_ += (targetOutGain - outputGainSmoothed_) * 0.02f;
        bypassWetSmoothed_ += (targetBypassWet - bypassWetSmoothed_) * 0.01f;

        float postMono = 0.0f;
        for (int ch = 0; ch < activeCh; ++ch)
        {
            const float dry = dryScratch_[static_cast<std::size_t>(ch)][static_cast<std::size_t>(n)];
            const float wet = channelData[ch][n] * outputGainSmoothed_;
            const float out = dry + (wet - dry) * bypassWetSmoothed_;
            channelData[ch][n] = out;
            outputPeak = (std::max)(outputPeak, std::abs(out));
            postMono += out;
        }
        monoScratch_[static_cast<std::size_t>(n)] = postMono / static_cast<float>(activeCh);
    }

    spectrumAnalyzer_.pushSamples(monoScratch_.data(), blockN);

    // 7. Compute block CPU load & push lock-free telemetry frame
    const auto endTime = std::chrono::steady_clock::now();
    const double elapsedSec = std::chrono::duration<double>(endTime - startTime).count();
    const double budgetSec = static_cast<double>(blockN) / sampleRate_;
    const float cpuPct = static_cast<float>((elapsedSec / (std::max)(budgetSec, 1.0e-6)) * 100.0);

    core::PitchTelemetryFrame frame{};
    frame.inputHz = pitchRes.frequencyHz;
    frame.targetHz = quantRes.targetHz;
    frame.correctedHz = quantRes.correctedHz;
    frame.confidence = pitchRes.confidence;
    frame.centsError = quantRes.centsError;
    frame.detectedMidiNote = quantRes.targetMidiNote;
    frame.voiced = pitchRes.voiced;
    frame.inputPeakDb = linearToDb(inputPeak);
    frame.outputPeakDb = linearToDb(outputPeak);
    frame.compGainReductionDb = stripMeters.compGainReductionDb;
    frame.deEsserReductionDb = stripMeters.deEsserReductionDb;
    frame.cpuLoadPercent = clampf(cpuPct, 0.0f, 100.0f);

    telemetryQueue_.push(frame);
}

} // namespace yowell::dsp
