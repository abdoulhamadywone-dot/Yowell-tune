#include "NeuralDenoiser.h"
#include <algorithm>
#include <cmath>

extern "C"
{
#include "rnnoise.h"
}

namespace yowell::ai
{

namespace
{
double besselI0(double x)
{
    double s = 1.0, t = 1.0;
    for (int k = 1; k < 40; ++k)
    {
        t *= (x / (2.0 * k)) * (x / (2.0 * k));
        s += t;
    }
    return s;
}
} // namespace

void NeuralDenoiser::SincTable::build(double cutoff)
{
    // Kaiser-windowed sinc, value wanted at i + f with taps at i-7 .. i+8
    constexpr double pi = 3.14159265358979323846, beta = 8.0;
    cutoff = std::clamp(cutoff, 0.05, 1.0);
    c.assign(static_cast<size_t>((kPhases + 1) * kTaps), 0.0f);
    for (int p = 0; p <= kPhases; ++p)
    {
        const double f = static_cast<double>(p) / kPhases;
        double tmp[kTaps], sum = 0.0;
        for (int k = 0; k < kTaps; ++k)
        {
            const double x = static_cast<double>(k - (kTaps / 2 - 1)) - f;
            const double s = std::fabs(x) < 1e-9 ? cutoff : std::sin(pi * cutoff * x) / (pi * x);
            const double u = x / (kTaps / 2.0);
            const double w = std::fabs(u) >= 1.0 ? 0.0 : besselI0(beta * std::sqrt(1.0 - u * u)) / besselI0(beta);
            tmp[k] = s * w;
            sum += tmp[k];
        }
        for (int k = 0; k < kTaps; ++k)
            c[static_cast<size_t>(p * kTaps + k)] = static_cast<float>(tmp[k] / sum);
    }
}

void NeuralDenoiser::Ring::prepare(int minSize)
{
    size_t n = 1;
    while (static_cast<int64_t>(n) < static_cast<int64_t>(minSize)) n <<= 1;
    b.assign(n, 0.0f);
    mask = static_cast<int64_t>(n) - 1;
}

void NeuralDenoiser::Ring::clear() noexcept
{
    std::fill(b.begin(), b.end(), 0.0f);
}

NeuralDenoiser::NeuralDenoiser() = default;

NeuralDenoiser::~NeuralDenoiser()
{
    for (auto& c : ch_)
    {
        if (c.net != nullptr)
            rnnoise_destroy(c.net);
        c.net = nullptr;
    }
}

void NeuralDenoiser::prepare(double sampleRate, int numChannels)
{
    sr_ = (std::max)(8000.0, sampleRate);
    numChannels_ = std::clamp(numChannels, 1, core::kMaxSupportedChannels);
    direct_ = std::fabs(sr_ - 48000.0) < 0.5;
    hostPer48_ = sr_ / 48000.0;

    constexpr int taps = SincTable::kTaps;
    if (direct_)
        latency_ = kFrame + kNetDelay;
    else
        latency_ = static_cast<int>(std::ceil(hostPer48_ * (kFrame + kNetDelay + taps + 4))) + taps / 2 + 2;

    up_.build(0.95 * (std::min)(1.0, 48000.0 / sr_));
    down_.build(0.95 * (std::min)(1.0, sr_ / 48000.0));

    for (auto& c : ch_)
    {
        if (c.net == nullptr)
            c.net = rnnoise_create(nullptr);
        c.in.prepare(latency_ + 4096);
        c.y48.prepare(static_cast<int>(std::ceil((latency_ + 4096) / hostPer48_)) + 4096);
    }
    smoothCoeff_ = static_cast<float>(1.0 - std::exp(-1.0 / (0.02 * sr_)));
    reset();
}

void NeuralDenoiser::reset() noexcept
{
    for (auto& c : ch_)
    {
        if (c.net != nullptr)
            rnnoise_init(c.net, nullptr);
        c.in.clear();
        c.y48.clear();
        c.frame.fill(0.0f);
        c.frameOut.fill(0.0f);
        for (auto& h : c.history) h.fill(0.0f);
        c.fill = 0;
        c.calls = 0;
        c.j48 = 0;
    }
    written_ = 0;
    underruns_ = 0;
    amountSmoothed_ = 0.0f;
    vad_.store(0.0f);
}

float NeuralDenoiser::readHost(const Ring& r, double pos) const noexcept
{
    const double fl = std::floor(pos);
    const float* k = up_.coeffs(pos - fl);
    const int64_t i = static_cast<int64_t>(fl) - (SincTable::kTaps / 2 - 1);
    float acc = 0.0f;
    for (int t = 0; t < SincTable::kTaps; ++t) acc += k[t] * r.at(i + t);
    return acc;
}

float NeuralDenoiser::read48(const Ring& r, double pos) const noexcept
{
    const double fl = std::floor(pos);
    const float* k = down_.coeffs(pos - fl);
    const int64_t i = static_cast<int64_t>(fl) - (SincTable::kTaps / 2 - 1);
    float acc = 0.0f;
    for (int t = 0; t < SincTable::kTaps; ++t) acc += k[t] * r.at(i + t);
    return acc;
}

void NeuralDenoiser::runFrame(Channel& c, bool useNet, bool reportVad) noexcept
{
    // Output of call k is the cleaned input frame k-2 (the network looks one frame ahead and
    // overlap-adds two analysis windows): store it aligned with the input.
    if (useNet && c.net != nullptr)
    {
        float in[kFrame];
        for (int i = 0; i < kFrame; ++i) in[i] = c.frame[static_cast<size_t>(i)] * 32768.0f;
        const float v = rnnoise_process_frame(c.net, c.frameOut.data(), in);
        for (auto& s : c.frameOut) s *= (1.0f / 32768.0f);
        if (reportVad)
            vad_.store(v, std::memory_order_relaxed);
    }
    else
    {
        // network idle: pass the input through with the same two-frame delay
        c.frameOut = c.history[1];
    }
    c.history[1] = c.history[0];
    c.history[0] = c.frame;

    const int64_t base = (c.calls - 2) * kFrame;
    if (base >= 0)
        for (int i = 0; i < kFrame; ++i)
            c.y48.at(base + i) = c.frameOut[static_cast<size_t>(i)];
    ++c.calls;
    c.fill = 0;
}

void NeuralDenoiser::process(float* const* data, int numChannels, int numSamples, float amount, bool keepRunning) noexcept
{
    if (data == nullptr || numChannels <= 0 || numSamples <= 0)
        return;
    const int nCh = (std::min)(numChannels, numChannels_);
    const float target = std::clamp(amount, 0.0f, 1.0f);
    const bool useNet = keepRunning || target > 0.0f || amountSmoothed_ > 1.0e-4f;
    if (!useNet)
        vad_.store(0.0f, std::memory_order_relaxed);
    constexpr int halfTaps = SincTable::kTaps / 2;

    for (int n = 0; n < numSamples; ++n)
    {
        amountSmoothed_ += (target - amountSmoothed_) * smoothCoeff_;
        const int64_t r = written_; // host index of this sample
        for (int ci = 0; ci < nCh; ++ci)
        {
            Channel& c = ch_[static_cast<size_t>(ci)];
            const float x = data[ci][n];
            c.in.at(r) = x;

            // 1. host rate -> 48 kHz
            if (direct_)
            {
                c.frame[static_cast<size_t>(c.fill++)] = x;
                ++c.j48;
                if (c.fill == kFrame)
                    runFrame(c, useNet, ci == 0);
            }
            else
            {
                for (;;)
                {
                    const double pos = static_cast<double>(c.j48) * hostPer48_;
                    if (static_cast<int64_t>(std::floor(pos)) + halfTaps + 1 > r)
                        break;
                    c.frame[static_cast<size_t>(c.fill++)] = readHost(c.in, pos);
                    ++c.j48;
                    if (c.fill == kFrame)
                        runFrame(c, useNet, ci == 0);
                }
            }

            // 2. 48 kHz -> host rate, aligned with the input delayed by `latency_`
            const int64_t src = r - latency_;
            float clean = 0.0f, dry = 0.0f;
            if (src >= 0)
            {
                dry = c.in.at(src);
                const double q = direct_ ? static_cast<double>(src) : static_cast<double>(src) / hostPer48_;
                const int64_t need = static_cast<int64_t>(std::floor(q)) + (direct_ ? 0 : halfTaps);
                if (need >= (c.calls - 2) * kFrame)
                    ++underruns_;
                clean = direct_ ? c.y48.at(src) : read48(c.y48, q);
            }
            data[ci][n] = dry + (clean - dry) * amountSmoothed_;
        }
        ++written_;
    }
}

} // namespace yowell::ai
