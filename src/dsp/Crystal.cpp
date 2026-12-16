#include "Crystal.h"
#include <algorithm>
#include <cmath>

namespace yowell::dsp
{

namespace
{
inline float softClip(float x) noexcept
{
    // smooth, slightly asymmetric: adds 2nd and 3rd harmonics to the top of the voice
    const float y = x + 0.25f * x * x;
    return y / (1.0f + std::fabs(y));
}
} // namespace

void Crystal::prepare(double sampleRate, int numChannels)
{
    sr_ = static_cast<float>((std::max)(8000.0, sampleRate));
    numChannels_ = std::clamp(numChannels, 1, core::kMaxSupportedChannels);
    const float nyq = 0.45f * sr_;
    for (auto& b : band_)
    {
        b.hp1.set(koravox::Biquad::HighPass, 3200.0f, 0.707f, 0.0f, sr_);
        b.hp2.set(koravox::Biquad::HighPass, (std::min)(5200.0f, nyq), 0.707f, 0.0f, sr_);
        b.post.set(koravox::Biquad::LowPass, (std::min)(16000.0f, nyq), 0.707f, 0.0f, sr_);
        b.air.set(koravox::Biquad::HighShelf, (std::min)(11000.0f, nyq), 0.7f, 0.0f, sr_);
    }
    inHp_.set(koravox::Biquad::HighPass, 900.0f, 0.707f, 0.0f, sr_);
    inLp_.set(koravox::Biquad::LowPass, (std::min)(12000.0f, nyq), 0.707f, 0.0f, sr_);

    preLen_ = static_cast<int>(0.028f * sr_);
    pre_.assign(static_cast<size_t>(preLen_ + 1), 0.0f);

    // mutually prime lengths (ms at 48 kHz scaled to the sample rate)
    static const float apMs[kAp] = { 4.77f, 3.59f, 12.73f, 9.31f };
    for (int i = 0; i < kAp; ++i)
        ap_[static_cast<size_t>(i)].assign(static_cast<size_t>((std::max)(8, static_cast<int>(apMs[i] * 0.001f * sr_))), 0.0f);
    static const float lineMs[kLines] = { 29.7f, 37.1f, 41.1f, 43.7f, 47.9f, 53.3f, 59.1f, 67.9f };
    for (int i = 0; i < kLines; ++i)
    {
        lineLen_[static_cast<size_t>(i)] = (std::max)(16, static_cast<int>(lineMs[i] * 0.001f * sr_));
        line_[static_cast<size_t>(i)].assign(static_cast<size_t>(lineLen_[static_cast<size_t>(i)]), 0.0f);
    }
    // ~2.4 s decay (RT60) on the mean line length, bright damping
    const float meanLen = 47.5f * 0.001f * sr_;
    lineGain_ = std::pow(10.0f, -3.0f * meanLen / (2.4f * sr_));
    dampCoef_ = std::exp(-2.0f * 3.14159265f * 9000.0f / sr_);
    smooth_ = 1.0f - std::exp(-1.0f / (0.02f * sr_));
    reset();
}

void Crystal::reset() noexcept
{
    for (auto& b : band_) { b.hp1.reset(); b.hp2.reset(); b.post.reset(); b.air.reset(); }
    inHp_.reset();
    inLp_.reset();
    std::fill(pre_.begin(), pre_.end(), 0.0f);
    prePos_ = 0;
    for (auto& a : ap_) std::fill(a.begin(), a.end(), 0.0f);
    apPos_.fill(0);
    for (auto& l : line_) std::fill(l.begin(), l.end(), 0.0f);
    linePos_.fill(0);
    damp_.fill(0.0f);
    amountSm_ = shimmerSm_ = onSm_ = 0.0f;
}

void Crystal::process(float* const* ch, const float* const* octave, int numChannels, int n, const CrystalParams& p) noexcept
{
    const int nCh = (std::min)(numChannels, numChannels_);
    const float onT = p.enabled ? 1.0f : 0.0f;
    if (onT == 0.0f && onSm_ < 1.0e-4f)
    {
        onSm_ = 0.0f;
        return; // fully off: bit-exact pass-through
    }

    // the air shelf gain changes slowly with the amount (per block is fine)
    const float amountT = std::clamp(p.amount, 0.0f, 100.0f) * 0.01f;
    const float shimmerT = std::clamp(p.shimmer, 0.0f, 100.0f) * 0.01f;
    const float airDb = 7.0f * amountT * (std::max)(onSm_, onT);
    for (int c = 0; c < nCh; ++c)
        band_[static_cast<size_t>(c)].air.set(koravox::Biquad::HighShelf, (std::min)(11000.0f, 0.45f * sr_), 0.7f, airDb, sr_);

    for (int i = 0; i < n; ++i)
    {
        onSm_ += (onT - onSm_) * smooth_;
        amountSm_ += (amountT - amountSm_) * smooth_;
        shimmerSm_ += (shimmerT - shimmerSm_) * smooth_;

        // ---- shimmer reverb input: mono octave voice, band-limited
        float rvIn = 0.0f;
        if (octave != nullptr)
        {
            for (int c = 0; c < nCh; ++c) rvIn += octave[c][i];
            rvIn /= static_cast<float>(nCh);
        }
        rvIn = inLp_.process(inHp_.process(rvIn));
        // pre-delay
        const float delayed = pre_[static_cast<size_t>(prePos_)];
        pre_[static_cast<size_t>(prePos_)] = rvIn;
        if (++prePos_ > preLen_) prePos_ = 0;
        // diffusion
        float d = delayed;
        for (int a = 0; a < kAp; ++a)
        {
            auto& buf = ap_[static_cast<size_t>(a)];
            int& pos = apPos_[static_cast<size_t>(a)];
            const float z = buf[static_cast<size_t>(pos)];
            const float g = 0.62f;
            const float v = d + g * z;
            buf[static_cast<size_t>(pos)] = v;
            d = z - g * v;
            if (++pos >= static_cast<int>(buf.size())) pos = 0;
        }
        // 8-line FDN with Householder feedback
        std::array<float, kLines> out{};
        float sum = 0.0f;
        for (int l = 0; l < kLines; ++l)
        {
            auto& buf = line_[static_cast<size_t>(l)];
            out[static_cast<size_t>(l)] = buf[static_cast<size_t>(linePos_[static_cast<size_t>(l)])];
            sum += out[static_cast<size_t>(l)];
        }
        const float hh = 2.0f / static_cast<float>(kLines) * sum;
        for (int l = 0; l < kLines; ++l)
        {
            const size_t li = static_cast<size_t>(l);
            float fb = (out[li] - hh) * lineGain_;
            damp_[li] = fb + dampCoef_ * (damp_[li] - fb) * 0.35f; // gentle high damping: stays bright
            const float in = d * ((l & 1) ? 0.5f : -0.5f);
            line_[li][static_cast<size_t>(linePos_[li])] = damp_[li] + in;
            if (++linePos_[li] >= lineLen_[li]) linePos_[li] = 0;
        }
        const float revL = 0.5f * (out[0] - out[2] + out[4] - out[6]);
        const float revR = 0.5f * (out[1] - out[3] + out[5] - out[7]);

        const float sh = shimmerSm_ * onSm_;
        const float am = amountSm_ * onSm_;
        for (int c = 0; c < nCh; ++c)
        {
            auto& b = band_[static_cast<size_t>(c)];
            float x = ch[c][i];
            // sparkle: harmonics generated from the top of the voice only
            const float top = b.hp1.process(x);
            const float gen = b.post.process(b.hp2.process(softClip(top * 3.0f) - top * 0.6f));
            x += gen * (0.55f * am);
            x = b.air.process(x);
            // halo
            const float rv = nCh == 1 ? 0.5f * (revL + revR) : (c == 0 ? revL : revR);
            const float oct = octave != nullptr ? octave[c][i] : 0.0f;
            x += sh * (0.55f * rv + 0.06f * oct);
            // safety knee above -1 dBFS (the halo adds energy after the vocal chain's limiter)
            const float ax = std::fabs(x);
            if (ax > 0.89f)
                x = std::copysign(0.89f + 0.11f * std::tanh((ax - 0.89f) / 0.11f), x);
            ch[c][i] = x;
        }
    }
    if (onT == 0.0f && onSm_ < 1.0e-4f)
        reset();
}

} // namespace yowell::dsp
