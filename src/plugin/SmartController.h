#pragma once

// YO WELL — "intelligent" features driven from the message thread:
//  - Vocal assistant: listens to the singing, then sets level, neural cleaning, low cut, EQ,
//    de-esser, compressor and key by itself (with a one-click undo).
//  - Automatic key: listens to the singing and sets the key and scale of the pitch correction.

#include "../dsp/YoWellEngine.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <map>

namespace yowell
{

class SmartController : private juce::Timer
{
public:
    enum class State
    {
        Idle = 0,
        Listening,     // assistant
        Applied,       // assistant finished, settings applied
        NotEnough,     // assistant could not hear enough singing
        KeyListening,  // automatic key
        KeyApplied,
        KeyFailed
    };

    SmartController(juce::AudioProcessorValueTreeState& apvts, dsp::YoWellEngine& engine);
    ~SmartController() override;

    void startAssistant();
    void startKeyDetection();
    void cancel();
    void undoAssistant();
    bool canUndo() const noexcept { return !snapshot_.empty(); }

    State getState() const noexcept { return state_.load(); }
    float getProgress() const noexcept { return progress_.load(); }  // 0..1
    int getFoundKey() const noexcept { return foundKey_.load(); }     // 0..11
    bool getFoundMinor() const noexcept { return foundMinor_.load(); }
    const ai::AssistantSettings& getLastSettings() const noexcept { return last_; }

private:
    void timerCallback() override;
    void setParam(const char* id, float plainValue);
    float getParam(const char* id) const;
    void applyKey(const dsp::KeyEstimate& k);

    juce::AudioProcessorValueTreeState& apvts_;
    dsp::YoWellEngine& engine_;
    std::atomic<State> state_{ State::Idle };
    std::atomic<float> progress_{ 0.0f };
    std::atomic<int> foundKey_{ -1 };
    std::atomic<bool> foundMinor_{ false };
    double startMs_ = 0.0;
    ai::AssistantSettings last_;
    std::map<juce::String, float> snapshot_;
};

} // namespace yowell
