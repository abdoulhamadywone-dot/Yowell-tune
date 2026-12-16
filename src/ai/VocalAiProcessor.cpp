#include "VocalAiProcessor.h"
#include "../dsp/DspConstants.h"
#include <algorithm>
#include <chrono>
#include <cmath>

#if defined(YOWELL_HAS_ONNX) && YOWELL_HAS_ONNX
    #include <onnxruntime_cxx_api.h>
#endif

namespace yowell::ai
{

VocalAiProcessor::VocalAiProcessor()
    : fft_(kFftOrder)
{
    for (int i = 0; i < kFftSize; ++i)
        sineWindow_[static_cast<std::size_t>(i)] =
            std::sin(dsp::kPi * static_cast<float>(i) / static_cast<float>(kFftSize));

    latestAiMask_.bandGain.fill(1.0f);
    reset();
}

VocalAiProcessor::~VocalAiProcessor()
{
    stopWorkerThread();
}

void VocalAiProcessor::prepare(double sampleRate, int numChannels) noexcept
{
    sampleRate_ = (std::max)(8000.0, sampleRate);
    numChannels_ = (std::min)((std::max)(1, numChannels), core::kMaxSupportedChannels);
    reset();
}

void VocalAiProcessor::reset() noexcept
{
    for (auto& ch : channels_)
    {
        ch.inputRing.fill(0.0f);
        ch.outputRing.fill(0.0f);
        ch.dryDelay.fill(0.0f);
        ch.fftBuffer.fill(0.0f);
        ch.noiseFloor.fill(1.0e-5f);
        ch.smoothedGain.fill(1.0f);
        ch.pos = 0;
        ch.hopCount = 0;
        ch.warmupFrames = 0;
    }
    toWorkerQueue_.clear();
    fromWorkerQueue_.clear();
    latestAiMask_.bandGain.fill(1.0f);
    cleanMixSmoothed_ = 0.0f;
}

AiExecutionMode VocalAiProcessor::getActiveMode() const noexcept
{
    if (modelLoaded_.load(std::memory_order_acquire))
        return core::kIsX86 ? AiExecutionMode::LiteX86 : AiExecutionMode::FullX64;
    return AiExecutionMode::DspFallback;
}

bool VocalAiProcessor::loadModelAsync(const std::string& onnxFilePath)
{
    if (onnxFilePath.empty())
        return false;

    stopWorkerThread();
    pendingModelPath_ = onnxFilePath;
    modelLoadRequested_.store(true, std::memory_order_release);
    startWorkerThread();
    return true;
}

void VocalAiProcessor::startWorkerThread()
{
    if (workerRunning_.load(std::memory_order_acquire))
        return;

    workerRunning_.store(true, std::memory_order_release);
    workerThread_ = std::thread(&VocalAiProcessor::workerLoop, this);
}

void VocalAiProcessor::stopWorkerThread()
{
    workerRunning_.store(false, std::memory_order_release);
    if (workerThread_.joinable())
        workerThread_.join();
    modelLoaded_.store(false, std::memory_order_release);
}

void VocalAiProcessor::workerLoop()
{
#if defined(YOWELL_HAS_ONNX) && YOWELL_HAS_ONNX
    Ort::Env env(ORT_LOGGING_LEVEL_WARNING, "YoWellVocalAI");
    Ort::SessionOptions opts;
    opts.SetIntraOpNumThreads(core::kIsX86 ? 1 : 2);
    opts.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);

    std::unique_ptr<Ort::Session> session;
    try
    {
        std::wstring wpath(pendingModelPath_.begin(), pendingModelPath_.end());
        session = std::make_unique<Ort::Session>(env, wpath.c_str(), opts);
        modelLoaded_.store(true, std::memory_order_release);
    }
    catch (...)
    {
        modelLoaded_.store(false, std::memory_order_release);
        workerRunning_.store(false, std::memory_order_release);
        return;
    }

    Ort::AllocatorWithDefaultOptions allocator;
    auto inputName = session->GetInputNameAllocated(0, allocator);
    auto outputName = session->GetOutputNameAllocated(0, allocator);
    const char* inNames[] = { inputName.get() };
    const char* outNames[] = { outputName.get() };
    const int64_t dims[] = { 1, kAiBands };
    auto memInfo = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);

    AiFeatureFrame feat{};
    while (workerRunning_.load(std::memory_order_acquire))
    {
        if (toWorkerQueue_.pop(feat))
        {
            auto inTensor = Ort::Value::CreateTensor<float>(
                memInfo, feat.bandLogPower.data(), feat.bandLogPower.size(), dims, 2);
            auto outTensors = session->Run(Ort::RunOptions{ nullptr }, inNames, &inTensor, 1, outNames, 1);

            AiMaskFrame mask{};
            const float* outData = outTensors[0].GetTensorData<float>();
            for (int b = 0; b < kAiBands; ++b)
                mask.bandGain[static_cast<std::size_t>(b)] = dsp::clampf(outData[b], 0.05f, 1.0f);
            fromWorkerQueue_.push(mask);
        }
        else
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }
#else
    modelLoaded_.store(false, std::memory_order_release);
    workerRunning_.store(false, std::memory_order_release);
#endif
}

void VocalAiProcessor::processChannelFrame(int ch) noexcept
{
    auto& st = channels_[static_cast<std::size_t>(ch)];

    // 1. Copy windowed frame from inputRing
    for (int i = 0; i < kFftSize; ++i)
    {
        const int idx = (st.pos + i) & (kFftSize - 1);
        st.fftBuffer[static_cast<std::size_t>(i)] =
            st.inputRing[static_cast<std::size_t>(idx)] * sineWindow_[static_cast<std::size_t>(i)];
    }
    std::fill(st.fftBuffer.begin() + kFftSize, st.fftBuffer.end(), 0.0f);

    // 2. Forward Real FFT (JUCE packed real/imag layout)
    fft_.performRealOnlyForwardTransform(st.fftBuffer.data(), true);

    // 3. Adaptive spectral noise floor & Wiener vocal mask
    const float floorUpRate = (st.warmupFrames < 8) ? 0.25f : 0.008f;
    constexpr float kFloorDownRate = 0.22f;
    ++st.warmupFrames;

    // Pull latest async AI mask if available (ch == 0 drives telemetry)
    if (ch == 0 && modelLoaded_.load(std::memory_order_acquire))
    {
        AiMaskFrame nextMask{};
        while (fromWorkerQueue_.pop(nextMask))
            latestAiMask_ = nextMask;

        AiFeatureFrame feat{};
        for (int b = 0; b < kAiBands; ++b)
        {
            const int binIdx = 1 + (b * (kNumBins - 2)) / kAiBands;
            const float re = st.fftBuffer[static_cast<std::size_t>(binIdx * 2)];
            const float im = st.fftBuffer[static_cast<std::size_t>(binIdx * 2 + 1)];
            feat.bandLogPower[static_cast<std::size_t>(b)] = std::log1p(re * re + im * im);
        }
        toWorkerQueue_.push(feat);
    }

    const float strength = cleanMixSmoothed_;
    const int binsPerBand = (std::max)(1, (kNumBins - 1) / kAiBands);

    for (int k = 0; k < kNumBins; ++k)
    {
        const float re = st.fftBuffer[static_cast<std::size_t>(k * 2)];
        const float im = st.fftBuffer[static_cast<std::size_t>(k * 2 + 1)];
        const float power = re * re + im * im;

        // Track stationary background noise floor per bin
        float& nf = st.noiseFloor[static_cast<std::size_t>(k)];
        const float rate = (power < nf) ? kFloorDownRate : floorUpRate;
        nf += (power - nf) * rate;
        nf = (std::max)(nf, 1.0e-10f);

        // Wiener spectral gain with vocal floor preservation
        const float snr = power / nf;
        const float overSub = 1.15f + strength * 1.35f;
        float wienerGain = (snr > overSub) ? (1.0f - overSub / snr) : 0.08f;
        wienerGain = dsp::clampf(wienerGain, 0.08f, 1.0f);

        // Blend ONNX AI band mask if loaded
        if (modelLoaded_.load(std::memory_order_acquire))
        {
            const int band = (std::min)(kAiBands - 1, k / binsPerBand);
            wienerGain = 0.5f * wienerGain + 0.5f * latestAiMask_.bandGain[static_cast<std::size_t>(band)];
        }

        // Preserve vocal fundamental & presence smoothness
        float& smoothG = st.smoothedGain[static_cast<std::size_t>(k)];
        smoothG = smoothG * 0.55f + wienerGain * 0.45f;

        const float finalGain = 1.0f + (smoothG - 1.0f) * strength;
        st.fftBuffer[static_cast<std::size_t>(k * 2)]     = re * finalGain;
        st.fftBuffer[static_cast<std::size_t>(k * 2 + 1)] = im * finalGain;
    }

    // 4. Inverse Real FFT + Synthesis Sine Window + 0.5 COLA scaling
    fft_.performRealOnlyInverseTransform(st.fftBuffer.data());

    for (int i = 0; i < kFftSize; ++i)
    {
        const int idx = (st.pos + i) & (kFftSize - 1);
        st.outputRing[static_cast<std::size_t>(idx)] +=
            st.fftBuffer[static_cast<std::size_t>(i)] * sineWindow_[static_cast<std::size_t>(i)] * 0.5f;
    }
}

void VocalAiProcessor::process(float* const* channelData,
                               int numChannels,
                               int numSamples,
                               float cleanAmountPercent) noexcept
{
    if (channelData == nullptr || numChannels <= 0 || numSamples <= 0)
        return;

    const int activeCh = (std::min)(numChannels, numChannels_);
    const float targetClean = dsp::clampf(cleanAmountPercent * 0.01f, 0.0f, 1.0f);

    for (int n = 0; n < numSamples; ++n)
    {
        cleanMixSmoothed_ += (targetClean - cleanMixSmoothed_) * 0.005f;
        const float blend = dsp::clampf(cleanMixSmoothed_ * 20.0f, 0.0f, 1.0f);
        const bool runFft = cleanMixSmoothed_ > 0.0005f;

        for (int ch = 0; ch < activeCh; ++ch)
        {
            auto& st = channels_[static_cast<std::size_t>(ch)];
            const float in = channelData[ch][n];

            // Push input into OLA ring & read accumulated output from oldest slot
            st.inputRing[static_cast<std::size_t>(st.pos)] = in;
            const float olaOut = st.outputRing[static_cast<std::size_t>(st.pos)];
            st.outputRing[static_cast<std::size_t>(st.pos)] = 0.0f;

            const float dryDelayed = st.dryDelay[static_cast<std::size_t>(st.pos)];
            st.dryDelay[static_cast<std::size_t>(st.pos)] = in;

            st.pos = (st.pos + 1) & (kFftSize - 1);
            ++st.hopCount;
            if (st.hopCount >= kHopSize)
            {
                st.hopCount = 0;
                if (runFft)
                    processChannelFrame(ch);
            }

            channelData[ch][n] = dryDelayed + (olaOut - dryDelayed) * blend;
        }
    }
}

} // namespace yowell::ai
