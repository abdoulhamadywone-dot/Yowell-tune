#pragma once

// YO WELL — neural voice denoiser.
//
// A recurrent neural network (RNNoise 0.2 by Jean-Marc Valin / Xiph.Org, BSD licence, model
// built into the plugin) estimates, every 10 ms, how much of each frequency band is voice and how
// much is noise: background hiss, air/breath noise of the microphone, fan, room rumble, traffic...
// It works at 48 kHz, so other project rates are converted to 48 kHz and back with a high-quality
// windowed-sinc converter. Latency is constant (reported to the host) whatever the settings.
//
// Real-time safe: every buffer and network state is allocated in prepare().

#include "../core/BuildConfig.h"
#include <array>
#include <atomic>
#include <cstdint>
#include <vector>

struct DenoiseState;

namespace yowell::ai
{

class NeuralDenoiser
{
public:
    static constexpr int kFrame = 480;          // 10 ms at 48 kHz
    static constexpr int kNetDelay = 2 * kFrame; // the network's own output delay (two frames)

    NeuralDenoiser();
    ~NeuralDenoiser();

    void prepare(double sampleRate, int numChannels);
    void reset() noexcept;

    int getLatencySamples() const noexcept { return latency_; }

    // In place. amount 0..1 (0 = untouched, 1 = full network output). When keepRunning is true the
    // network runs even at 0 % (the vocal assistant uses its voice detector).
    void process(float* const* channelData, int numChannels, int numSamples, float amount, bool keepRunning) noexcept;

    // Probability that the last analysed 10 ms frame contains voice (0..1).
    float getVoiceProbability() const noexcept { return vad_.load(std::memory_order_relaxed); }

    // Diagnostics for tests: output samples read before the network had produced them (must stay 0).
    int getUnderruns() const noexcept { return underruns_; }

private:
    struct SincTable
    {
        static constexpr int kTaps = 16, kPhases = 512;
        std::vector<float> c;
        void build(double cutoff); // cutoff relative to the Nyquist frequency of the slower rate
        inline const float* coeffs(double frac) const noexcept
        {
            return &c[static_cast<size_t>(static_cast<int>(frac * kPhases + 0.5) * kTaps)];
        }
    };

    struct Ring
    {
        std::vector<float> b;
        int64_t mask = 0;
        void prepare(int minSize);
        void clear() noexcept;
        inline float& at(int64_t t) noexcept { return b[static_cast<size_t>(t & mask)]; }
        inline float at(int64_t t) const noexcept { return b[static_cast<size_t>(t & mask)]; }
    };

    struct Channel
    {
        DenoiseState* net = nullptr;
        Ring in;                 // host-rate input, absolute index
        Ring y48;                // 48 kHz output aligned with the 48 kHz input (y48[j] = clean x48[j])
        std::array<float, kFrame> frame{};
        std::array<float, kFrame> frameOut{};
        std::array<std::array<float, kFrame>, 2> history{}; // last two input frames (bypass path)
        int fill = 0;
        int64_t calls = 0;       // frames analysed
        int64_t j48 = 0;         // next 48 kHz input sample to produce
    };

    float readHost(const Ring& r, double pos) const noexcept;
    float read48(const Ring& r, double pos) const noexcept;
    void runFrame(Channel& c, bool useNet, bool reportVad) noexcept;

    double sr_ = 48000.0;
    bool direct_ = true;          // project at 48 kHz: no rate conversion
    double hostPer48_ = 1.0;      // host samples per 48 kHz sample
    int numChannels_ = 1;
    int latency_ = 0;             // host samples
    int64_t written_ = 0;         // host samples received
    float amountSmoothed_ = 0.0f;
    float smoothCoeff_ = 0.001f;
    std::array<Channel, core::kMaxSupportedChannels> ch_{};
    SincTable up_, down_;
    std::atomic<float> vad_{ 0.0f };
    int underruns_ = 0;
};

} // namespace yowell::ai
