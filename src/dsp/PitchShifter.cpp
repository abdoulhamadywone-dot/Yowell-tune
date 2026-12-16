#include "PitchShifter.h"
#include "DspConstants.h"
#include <algorithm>
#include <cmath>

namespace yowell::dsp
{

void PitchShifter::prepare(double sampleRate, int numChannels) noexcept
{
    sampleRate_ = (std::max)(8000.0, sampleRate);
    numChannels_ = (std::min)((std::max)(1, numChannels), core::kMaxSupportedChannels);

    // ~22 ms Hann grain length for smooth vocal overlap-add
    grainLenSamples_ = clampf(static_cast<float>(sampleRate_ * 0.022), 256.0f, 2048.0f);
    // Average group delay of dual-phasor Hann OLA is 4 + 0.5 * grainLenSamples_
    dryDelaySamples_ = 4 + static_cast<int>(std::round(grainLenSamples_ * 0.5f));

    for (int i = 0; i < kAnalysisFrameSize; ++i)
    {
        hannWindow_[static_cast<std::size_t>(i)] =
            0.5f * (1.0f - std::cos(kTwoPi * static_cast<float>(i) / static_cast<float>(kAnalysisFrameSize - 1)));
    }

    for (int m = 0; m <= kMaxOrder; ++m)
    {
        for (int b = 0; b < kWarpBins; ++b)
        {
            const float omega = kPi * static_cast<float>(b) / static_cast<float>(kWarpBins - 1);
            cosTable_[static_cast<std::size_t>(m)][static_cast<std::size_t>(b)] = std::cos(static_cast<float>(m) * omega);
        }
    }

    reset();
}

void PitchShifter::reset() noexcept
{
    monoRing_.fill(0.0f);
    monoWritePos_ = 0;
    hopCounter_ = 0;

    targetAnalysisK_.fill(0.0f);
    targetSynthK_.fill(0.0f);
    currentAnalysisK_.fill(0.0f);
    currentSynthK_.fill(0.0f);

    for (auto& ch : channels_)
    {
        ch.anaState.fill(0.0f);
        ch.synState.fill(0.0f);
        ch.excDelay.fill(0.0f);
        ch.dryDelay.fill(0.0f);
        ch.delayWritePos = 0;
        ch.inputRms = 0.0f;
        ch.outputRms = 0.0f;
    }

    phasor_ = 0.0f;
    smoothedPitchRatio_ = 1.0f;
    wetMixSmoothed_ = 0.0f;
    lastFormantShiftSt_ = 0.0f;
    lastPreserveFormants_ = true;
}

void PitchShifter::levinsonDurbin(const float* autocorr, int order, float* outRefl, float* outPoly) noexcept
{
    outRefl[0] = 0.0f;
    outPoly[0] = 1.0f;
    for (int i = 1; i <= order; ++i)
    {
        outRefl[i] = 0.0f;
        outPoly[i] = 0.0f;
    }

    float err = autocorr[0];
    if (err <= 1.0e-9f)
        return;

    std::array<float, kMaxOrder + 1> prevPoly{};
    prevPoly[0] = 1.0f;

    for (int m = 1; m <= order; ++m)
    {
        float acc = autocorr[m];
        for (int i = 1; i < m; ++i)
            acc += prevPoly[static_cast<std::size_t>(i)] * autocorr[m - i];

        float km = -acc / (std::max)(err, 1.0e-9f);
        // Clamp reflection coefficient strictly inside unit circle with formant-safe damping
        km = clampf(km, -0.82f, 0.82f);

        outRefl[m] = km;
        outPoly[m] = km;
        for (int i = 1; i < m; ++i)
            outPoly[i] = prevPoly[static_cast<std::size_t>(i)] + km * prevPoly[static_cast<std::size_t>(m - i)];

        err *= (1.0f - km * km);
        if (err <= 1.0e-9f)
            break;

        for (int i = 1; i <= m; ++i)
            prevPoly[static_cast<std::size_t>(i)] = outPoly[i];
    }
}

void PitchShifter::updateLpcCoefficients(float formantShiftSemitones, bool preserveFormants) noexcept
{
    std::array<float, kAnalysisFrameSize> windowed{};
    float energy = 0.0f;
    for (int i = 0; i < kAnalysisFrameSize; ++i)
    {
        const int idx = (monoWritePos_ + i) % kAnalysisFrameSize;
        const float s = monoRing_[static_cast<std::size_t>(idx)] * hannWindow_[static_cast<std::size_t>(i)];
        windowed[static_cast<std::size_t>(i)] = s;
        energy += s * s;
    }

    if (energy < 1.0e-7f)
    {
        targetAnalysisK_.fill(0.0f);
        targetSynthK_.fill(0.0f);
        return;
    }

    // Autocorrelation R[0..kMaxOrder] with Gaussian lag-window (~80 Hz bandwidth expansion)
    // so LPC models smooth vocal formants rather than narrow pitch harmonics.
    const float bwOmega = kTwoPi * 80.0f / static_cast<float>(sampleRate_);
    std::array<float, kMaxOrder + 1> r{};
    for (int lag = 0; lag <= kMaxOrder; ++lag)
    {
        float sum = 0.0f;
        for (int n = 0; n < kAnalysisFrameSize - lag; ++n)
            sum += windowed[static_cast<std::size_t>(n)] * windowed[static_cast<std::size_t>(n + lag)];
        const float lagWin = std::exp(-0.5f * (bwOmega * static_cast<float>(lag)) * (bwOmega * static_cast<float>(lag)));
        r[static_cast<std::size_t>(lag)] = sum * lagWin;
    }
    // Slight lag-0 regularization prevents over-peaky poles
    r[0] = r[0] * 1.01f + 1.0e-5f;

    std::array<float, kMaxOrder + 1> anaPoly{};
    levinsonDurbin(r.data(), kMaxOrder, targetAnalysisK_.data(), anaPoly.data());

    if (!preserveFormants)
    {
        // Bypass formant whitening/resynthesis if user turns Formant Preserve off
        targetAnalysisK_.fill(0.0f);
        targetSynthK_.fill(0.0f);
        return;
    }

    if (std::abs(formantShiftSemitones) < 0.05f)
    {
        targetSynthK_ = targetAnalysisK_;
        return;
    }

    // Independent formant shift via spectral envelope frequency warping -> warped autocorrelation -> Levinson-Durbin
    const float beta = std::pow(2.0f, clampf(formantShiftSemitones, -8.0f, 8.0f) / 12.0f);
    std::array<float, kWarpBins> srcSpec{};
    for (int b = 0; b < kWarpBins; ++b)
    {
        const float omega = kPi * static_cast<float>(b) / static_cast<float>(kWarpBins - 1);
        float re = 1.0f;
        float im = 0.0f;
        for (int m = 1; m <= kMaxOrder; ++m)
        {
            const float am = anaPoly[static_cast<std::size_t>(m)];
            re += am * std::cos(static_cast<float>(m) * omega);
            im -= am * std::sin(static_cast<float>(m) * omega);
        }
        const float mag2 = (std::max)(re * re + im * im, 1.0e-5f);
        srcSpec[static_cast<std::size_t>(b)] = 1.0f / mag2;
    }

    std::array<float, kWarpBins> warpedSpec{};
    for (int b = 0; b < kWarpBins; ++b)
    {
        const float srcPos = (static_cast<float>(b) / beta);
        if (srcPos >= static_cast<float>(kWarpBins - 1))
        {
            warpedSpec[static_cast<std::size_t>(b)] = srcSpec[static_cast<std::size_t>(kWarpBins - 1)] * 0.5f;
        }
        else
        {
            const int i0 = static_cast<int>(srcPos);
            const int i1 = (std::min)(i0 + 1, kWarpBins - 1);
            const float frac = srcPos - static_cast<float>(i0);
            warpedSpec[static_cast<std::size_t>(b)] =
                srcSpec[static_cast<std::size_t>(i0)] * (1.0f - frac) +
                srcSpec[static_cast<std::size_t>(i1)] * frac;
        }
    }

    std::array<float, kMaxOrder + 1> rWarped{};
    for (int lag = 0; lag <= kMaxOrder; ++lag)
    {
        float sum = 0.0f;
        for (int b = 0; b < kWarpBins; ++b)
        {
            const float weight = (b == 0 || b == kWarpBins - 1) ? 0.5f : 1.0f;
            sum += weight * warpedSpec[static_cast<std::size_t>(b)]
                 * cosTable_[static_cast<std::size_t>(lag)][static_cast<std::size_t>(b)];
        }
        rWarped[static_cast<std::size_t>(lag)] = sum / static_cast<float>(kWarpBins - 1);
    }
    rWarped[0] = (std::max)(rWarped[0] * 1.002f, 1.0e-6f);

    std::array<float, kMaxOrder + 1> synPoly{};
    levinsonDurbin(rWarped.data(), kMaxOrder, targetSynthK_.data(), synPoly.data());
}

float PitchShifter::readCubicHermite(int ch, float delaySamples) const noexcept
{
    const auto& buf = channels_[static_cast<std::size_t>(ch)].excDelay;
    const int writePos = channels_[static_cast<std::size_t>(ch)].delayWritePos;

    const int dInt = static_cast<int>(std::floor(delaySamples));
    const float t = delaySamples - static_cast<float>(dInt);

    const float ym1 = buf[static_cast<std::size_t>((writePos - dInt + 1) & kDelayBufMask)];
    const float y0  = buf[static_cast<std::size_t>((writePos - dInt) & kDelayBufMask)];
    const float y1  = buf[static_cast<std::size_t>((writePos - dInt - 1) & kDelayBufMask)];
    const float y2  = buf[static_cast<std::size_t>((writePos - dInt - 2) & kDelayBufMask)];

    const float c0 = y0;
    const float c1 = 0.5f * (y1 - ym1);
    const float c2 = ym1 - 2.5f * y0 + 2.0f * y1 - 0.5f * y2;
    const float c3 = 0.5f * (y2 - ym1) + 1.5f * (y0 - y1);

    return ((c3 * t + c2) * t + c1) * t + c0;
}

void PitchShifter::process(float* const* channelData,
                           int numChannels,
                           int numSamples,
                           float targetPitchRatio,
                           float formantShiftSemitones,
                           bool preserveFormants) noexcept
{
    if (channelData == nullptr || numChannels <= 0 || numSamples <= 0)
        return;

    const int activeCh = (std::min)(numChannels, numChannels_);
    const float clampedRatio = clampf(targetPitchRatio, 0.5f, 2.0f);
    const float clampedFormant = clampf(formantShiftSemitones, -6.0f, 6.0f);
    const bool needsProcessing = (std::abs(clampedRatio - 1.0f) > 0.0015f)
                              || (preserveFormants && std::abs(clampedFormant) > 0.05f);

    lastFormantShiftSt_ = clampedFormant;
    lastPreserveFormants_ = preserveFormants;

    const float kSlew = 0.02f;
    const float mixTarget = needsProcessing ? 1.0f : 0.0f;

    for (int n = 0; n < numSamples; ++n)
    {
        smoothedPitchRatio_ += (clampedRatio - smoothedPitchRatio_) * 0.005f;
        wetMixSmoothed_ += (mixTarget - wetMixSmoothed_) * 0.005f;

        // Mono sum into LPC analysis ring buffer
        float monoSum = 0.0f;
        for (int ch = 0; ch < activeCh; ++ch)
            monoSum += channelData[ch][n];
        monoSum /= static_cast<float>(activeCh);

        monoRing_[static_cast<std::size_t>(monoWritePos_)] = monoSum;
        monoWritePos_ = (monoWritePos_ + 1) % kAnalysisFrameSize;
        if (++hopCounter_ >= kHopSize)
        {
            hopCounter_ = 0;
            updateLpcCoefficients(clampedFormant, preserveFormants);
        }

        // Smooth PARCOR coefficients per sample (guaranteed stable)
        for (int m = 1; m <= kMaxOrder; ++m)
        {
            currentAnalysisK_[static_cast<std::size_t>(m)] +=
                (targetAnalysisK_[static_cast<std::size_t>(m)] - currentAnalysisK_[static_cast<std::size_t>(m)]) * kSlew;
            currentSynthK_[static_cast<std::size_t>(m)] +=
                (targetSynthK_[static_cast<std::size_t>(m)] - currentSynthK_[static_cast<std::size_t>(m)]) * kSlew;
        }

        // Advance dual-phasor grain clock
        const float dPhase = (1.0f - smoothedPitchRatio_) / grainLenSamples_;
        phasor_ += dPhase;
        phasor_ -= std::floor(phasor_);

        float phasor2 = phasor_ + 0.5f;
        if (phasor2 >= 1.0f)
            phasor2 -= 1.0f;

        const float win1 = 0.5f * (1.0f - std::cos(kTwoPi * phasor_));
        const float win2 = 0.5f * (1.0f - std::cos(kTwoPi * phasor2));
        const float delay1 = 4.0f + phasor_ * grainLenSamples_;
        const float delay2 = 4.0f + phasor2 * grainLenSamples_;

        for (int ch = 0; ch < activeCh; ++ch)
        {
            auto& st = channels_[static_cast<std::size_t>(ch)];
            const float x = channelData[ch][n];
            st.dryDelay[static_cast<std::size_t>(st.delayWritePos)] = x;

            // 1. PARCOR Lattice Analysis (Whitening -> excitation)
            float f = x;
            float bPrev = x;
            for (int m = 1; m <= kMaxOrder; ++m)
            {
                const float km = currentAnalysisK_[static_cast<std::size_t>(m)];
                const float oldB = st.anaState[static_cast<std::size_t>(m - 1)];
                const float fNext = f + km * oldB;
                const float bNext = oldB + km * f;
                st.anaState[static_cast<std::size_t>(m - 1)] = bPrev;
                f = fNext;
                bPrev = bNext;
            }
            const float excitation = f;

            // 2. Pitch-shift excitation in circular buffer
            st.excDelay[static_cast<std::size_t>(st.delayWritePos)] = excitation;
            const float shiftedExc =
                win1 * readCubicHermite(ch, delay1) +
                win2 * readCubicHermite(ch, delay2);

            // 3. PARCOR Lattice Synthesis (Formant restoration / shifting)
            float sf = shiftedExc;
            for (int m = kMaxOrder; m >= 1; --m)
            {
                const float km = currentSynthK_[static_cast<std::size_t>(m)];
                const float bDelayed = st.synState[static_cast<std::size_t>(m - 1)];
                sf = sf - km * bDelayed;
                st.synState[static_cast<std::size_t>(m)] = bDelayed + km * sf;
            }
            st.synState[0] = sf;

            // Smooth RMS envelope matching preserves natural vocal dynamics
            st.inputRms  += (x * x - st.inputRms) * 0.004f;
            st.outputRms += (sf * sf - st.outputRms) * 0.004f;
            const float levelGain = clampf(
                std::sqrt((st.inputRms + 1.0e-7f) / (st.outputRms + 1.0e-7f)),
                0.35f, 1.8f);

            float wet = clampf(sf * levelGain, -1.5f, 1.5f);
            if (!std::isfinite(wet))
                wet = 0.0f;

            const float dry = st.dryDelay[static_cast<std::size_t>((st.delayWritePos - dryDelaySamples_) & kDelayBufMask)];
            channelData[ch][n] = dry + (wet - dry) * wetMixSmoothed_;

            st.delayWritePos = (st.delayWritePos + 1) & kDelayBufMask;
        }
    }
}

} // namespace yowell::dsp
