#include "YoWellEngine.h"
#include "DspConstants.h"
#include <algorithm>
#include <chrono>
#include <cmath>

namespace yowell::dsp
{

void YoWellEngine::prepare(double sampleRate, int maxBlockSize, int numChannels)
{
    (void) maxBlockSize;
    sampleRate_ = (std::max)(8000.0, sampleRate);
    numChannels_ = std::clamp(numChannels, 1, core::kMaxSupportedChannels);

    denoiser_.prepare(sampleRate_, numChannels_);
    assistant_.prepare(sampleRate_);
    corrector_.prepare(sampleRate_, numChannels_);
    vocalChain_.prepare(sampleRate_, numChannels_);
    crystal_.prepare(sampleRate_, numChannels_);
    for (auto& o : octave_) o.assign(kChunk, 0.0f);
    spectrumAnalyzer_.reset();

    latency_ = denoiser_.getLatencySamples() + corrector_.getLatencySamples() + vocalChain_.getLatencySamples();

    int size = 1;
    while (size < latency_ + kChunk + 8) size <<= 1;
    dryMask_ = size - 1;
    for (auto& d : dryLine_) d.assign(static_cast<size_t>(size), 0.0f);
    mono_.assign(kChunk, 0.0f);
    smooth_ = static_cast<float>(1.0 - std::exp(-1.0 / (0.01 * sampleRate_)));
    reset();
}

void YoWellEngine::reset() noexcept
{
    denoiser_.reset();
    corrector_.reset();
    vocalChain_.reset();
    crystal_.reset();
    spectrumAnalyzer_.reset();
    telemetryQueue_.clear();
    for (auto& d : dryLine_) std::fill(d.begin(), d.end(), 0.0f);
    dryPos_ = 0;
    bypassWetSmoothed_ = 1.0f;
    inputGainSmoothed_ = 1.0f;
    outputGainSmoothed_ = 1.0f;
    telemetryCountdown_ = 0;
}

void YoWellEngine::processBlock(float* const* channelData, int numChannels, int numSamples, const EngineParams& params,
                                bool monoSource) noexcept
{
    if (channelData == nullptr || numChannels <= 0 || numSamples <= 0)
        return;
    const int nCh = (std::min)(numChannels, numChannels_);
    for (int done = 0; done < numSamples;)
    {
        const int n = (std::min)(kChunk, numSamples - done);
        processChunk(channelData, nCh, done, n, params, monoSource && nCh == 2);
        done += n;
    }
}

void YoWellEngine::processChunk(float* const* ch, int outCh, int off, int n, const EngineParams& p, bool monoSource) noexcept
{
    const int nCh = monoSource ? 1 : outCh;   // channels processed by the voice stages
    const auto startTime = std::chrono::steady_clock::now();
    const float targetIn = dbToLinear(p.inputGainDb);
    const float targetOut = dbToLinear(p.outputGainDb);
    const float targetWet = p.bypass ? 0.0f : clampf(p.dryWetMix * 0.01f, 0.0f, 1.0f);

    float* x[core::kMaxSupportedChannels] = {};
    for (int c = 0; c < outCh; ++c) x[c] = ch[c] + off;

    // 1. dry copy (untouched input, for bypass and the mix knob), mono for the assistant, input gain
    float inputPeak = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        float m = 0.0f;
        for (int c = 0; c < nCh; ++c)
        {
            dryLine_[static_cast<size_t>(c)][static_cast<size_t>((dryPos_ + i) & dryMask_)] = x[c][i];
            m += x[c][i];
        }
        mono_[static_cast<size_t>(i)] = m / static_cast<float>(nCh);
    }
    assistant_.process(mono_.data(), n, denoiser_.getVoiceProbability(), corrector_.isVoiced());
    for (int i = 0; i < n; ++i)
    {
        inputGainSmoothed_ += (targetIn - inputGainSmoothed_) * smooth_;
        for (int c = 0; c < nCh; ++c)
        {
            x[c][i] *= inputGainSmoothed_;
            inputPeak = (std::max)(inputPeak, std::abs(x[c][i]));
        }
    }

    // 2. neural denoiser
    denoiser_.process(x, nCh, n, p.aiCleanAmount * 0.01f, assistant_.isListening());

    // 3. pitch correction / formant (+ the octave voice of the crystal halo)
    float* oct[core::kMaxSupportedChannels] = {};
    for (int c = 0; c < nCh; ++c) oct[c] = octave_[static_cast<size_t>(c)].data();
    auto cp = p.corrector;
    cp.octaveVoice = crystal_.needsOctave(p.crystal);
    corrector_.process(x, nCh, n, cp, oct);

    // 4. vocal chain (low cut, de-esser, EQ, compressor, warmth, safety limiter)
    const auto meters = vocalChain_.process(x, nCh, n, p.vocalChain);

    // 5. crystal: sparkle, air and the octave halo (stereo even for a mono voice)
    if (monoSource)
    {
        std::copy(x[0], x[0] + n, x[1]);
        std::copy(oct[0], oct[0] + n, octave_[1].data());
        oct[1] = octave_[1].data();
    }
    crystal_.process(x, oct, outCh, n, p.crystal);

    // 6. output gain + latency-aligned dry/wet
    float outputPeak = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        outputGainSmoothed_ += (targetOut - outputGainSmoothed_) * smooth_;
        bypassWetSmoothed_ += (targetWet - bypassWetSmoothed_) * smooth_;
        float m = 0.0f;
        const int dIdx = (dryPos_ + i - latency_) & dryMask_;
        for (int c = 0; c < outCh; ++c)
        {
            const float dry = dryLine_[static_cast<size_t>((std::min)(c, nCh - 1))][static_cast<size_t>(dIdx)];
            const float wet = x[c][i] * outputGainSmoothed_;
            const float out = dry + (wet - dry) * bypassWetSmoothed_;
            x[c][i] = out;
            outputPeak = (std::max)(outputPeak, std::abs(out));
            m += out;
        }
        mono_[static_cast<size_t>(i)] = m / static_cast<float>(outCh);
    }
    dryPos_ = (dryPos_ + n) & dryMask_;
    spectrumAnalyzer_.pushSamples(mono_.data(), n);

    // 7. telemetry for the interface (about every 10 ms)
    telemetryCountdown_ -= n;
    if (telemetryCountdown_ <= 0)
    {
        telemetryCountdown_ = static_cast<int>(sampleRate_ * 0.01);
        const double elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - startTime).count();
        const double budget = static_cast<double>(n) / sampleRate_;

        core::PitchTelemetryFrame f{};
        const float inMidi = corrector_.getInputMidi();
        f.voiced = corrector_.isVoiced() && inMidi > 0.0f;
        if (f.voiced)
        {
            f.inputHz = midiToHz(inMidi);
            f.targetHz = midiToHz(corrector_.getTargetMidi());
            f.correctedHz = midiToHz(corrector_.getCorrectedMidi());
            f.centsError = (inMidi - corrector_.getTargetMidi()) * 100.0f;
            f.detectedMidiNote = static_cast<int>(std::lround(corrector_.getTargetMidi()));
            f.confidence = corrector_.getClarity();
        }
        f.inputPeakDb = linearToDb(inputPeak);
        f.outputPeakDb = linearToDb(outputPeak);
        f.compGainReductionDb = meters.compGainReductionDb;
        f.deEsserReductionDb = meters.deEsserReductionDb;
        f.cpuLoadPercent = clampf(static_cast<float>(elapsed / (std::max)(budget, 1.0e-6) * 100.0), 0.0f, 100.0f);
        telemetryQueue_.push(f);
    }
}

} // namespace yowell::dsp
