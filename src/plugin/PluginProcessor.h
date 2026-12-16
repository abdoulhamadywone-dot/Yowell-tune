#pragma once

#include "../core/BuildConfig.h"
#include "../core/ParameterLayout.h"
#include "../dsp/YoWellEngine.h"
#include "SmartController.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>

namespace yowell
{

class YoWellAudioProcessor : public juce::AudioProcessor
{
public:
    YoWellAudioProcessor();
    ~YoWellAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

#ifndef JucePlugin_PreferredChannelConfigurations
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
#endif

    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "YO WELL"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 8; }
    int getCurrentProgram() override { return currentProgram_; }
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getApvts() noexcept { return apvts_; }
    dsp::YoWellEngine& getEngine() noexcept { return engine_; }
    SmartController& getSmart() noexcept { return smart_; }
    uint32_t getUiSyncRevision() const noexcept { return uiSyncRevision_.load(std::memory_order_acquire); }

    // size of the interface (1 = 940 x 600 design size), saved with the project
    float getUiScale() const noexcept { return uiScale_.load(); }
    void setUiScale(float s) noexcept { uiScale_.store(juce::jlimit(0.6f, 2.0f, s)); }

private:
    void cacheParameterPointers();
    void loadAssets();
    dsp::EngineParams readCurrentParams() const noexcept;

    juce::AudioProcessorValueTreeState apvts_;
    dsp::YoWellEngine engine_;
    SmartController smart_{ apvts_, engine_ };
    int currentProgram_ = 0;
    std::atomic<uint32_t> uiSyncRevision_{ 1 };
    std::atomic<float> uiScale_{ 0.9f };

    // Cached atomic parameter pointers (read-only in processBlock, zero lookup overhead)
    std::atomic<float>* pBypass_ = nullptr;
    std::atomic<float>* pInputGain_ = nullptr;
    std::atomic<float>* pOutputGain_ = nullptr;
    std::atomic<float>* pDryWetMix_ = nullptr;

    std::atomic<float>* pPitchEnable_ = nullptr;
    std::atomic<float>* pKeyRoot_ = nullptr;
    std::atomic<float>* pScaleType_ = nullptr;
    std::atomic<float>* pRetuneSpeed_ = nullptr;
    std::atomic<float>* pHumanize_ = nullptr;
    std::atomic<float>* pCorrectionAmt_ = nullptr;
    std::atomic<float>* pFormantShift_ = nullptr;
    std::atomic<float>* pFormantPreserve_ = nullptr;
    std::atomic<float>* pFlexTune_ = nullptr;
    std::atomic<float>* pTuneVibrato_ = nullptr;
    std::atomic<float>* pCrystalOn_ = nullptr;
    std::atomic<float>* pCrystalAmount_ = nullptr;
    std::atomic<float>* pCrystalShimmer_ = nullptr;

    std::atomic<float>* pAiClean_ = nullptr;
    std::atomic<float>* pAiWarmth_ = nullptr;

    std::atomic<float>* pHpfFreq_ = nullptr;
    std::atomic<float>* pDeEsserThresh_ = nullptr;
    std::atomic<float>* pDeEsserAmt_ = nullptr;
    std::atomic<float>* pEqLow_ = nullptr;
    std::atomic<float>* pEqMid_ = nullptr;
    std::atomic<float>* pEqHigh_ = nullptr;
    std::atomic<float>* pCompThresh_ = nullptr;
    std::atomic<float>* pCompRatio_ = nullptr;
    std::atomic<float>* pCompAttack_ = nullptr;
    std::atomic<float>* pCompRelease_ = nullptr;
    std::atomic<float>* pCompMakeup_ = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(YoWellAudioProcessor)
};

} // namespace yowell
