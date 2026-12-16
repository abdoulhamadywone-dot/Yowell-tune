#pragma once

#include "../core/BuildConfig.h"
#include "../core/Localization.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <memory>
#include <vector>

namespace yowell::ui
{

struct LabeledKnob
{
    juce::Slider slider;
    juce::Label label;
    core::TextKey titleKey;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;

    void init(juce::Component& parent,
              juce::AudioProcessorValueTreeState& apvts,
              const char* paramId,
              core::TextKey key,
              juce::Colour accent,
              const juce::String& suffix = {},
              bool silverPlate = false);

    void updateText();
    void layout(juce::Rectangle<int> area);
};

class ModuleCardBase : public juce::Component
{
public:
    ModuleCardBase(core::TextKey titleKey, juce::Colour accent, juce::Path icon, bool silverPlate = false);
    void paint(juce::Graphics& g) override;
    bool isSilver() const noexcept { return silver_; }

protected:
    juce::Rectangle<int> getContentArea() const;

    core::TextKey titleKey_;
    juce::Colour accent_;
    juce::Path icon_;
    bool silver_ = false;
};

class PitchScaleCard : public ModuleCardBase
{
public:
    explicit PitchScaleCard(juce::AudioProcessorValueTreeState& apvts);
    void resized() override;
    void refreshLocalizedText();

    std::function<void()> onKeyDetect;
    // empty text = idle ("Auto key"); active = listening (gold button)
    void setKeyStatus(const juce::String& text, bool active);

private:
    juce::ToggleButton enableBtn_;
    juce::TextButton keyBtn_;
    juce::String keyStatus_;
    juce::ComboBox keyBox_;
    juce::ComboBox scaleBox_;
    juce::Label keyLabel_;
    juce::Label scaleLabel_;

    LabeledKnob retuneKnob_;
    LabeledKnob humanizeKnob_;
    LabeledKnob amountKnob_;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> enableAttach_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> keyAttach_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> scaleAttach_;
};

class FormantAiCard : public ModuleCardBase
{
public:
    explicit FormantAiCard(juce::AudioProcessorValueTreeState& apvts);
    void paint(juce::Graphics& g) override;
    void resized() override;
    void refreshLocalizedText();
    void setVoiceActivity(float probability);

private:
    juce::ToggleButton preserveBtn_;
    juce::Label aiModeBadge_;

    LabeledKnob formantKnob_;
    LabeledKnob aiCleanKnob_;
    LabeledKnob warmthKnob_;
    float voiceActivity_ = 0.0f;
    juce::Rectangle<int> vadArea_;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> preserveAttach_;
};

class VocalStripCard : public ModuleCardBase
{
public:
    explicit VocalStripCard(juce::AudioProcessorValueTreeState& apvts);
    void resized() override;
    void refreshLocalizedText();

private:
    LabeledKnob hpfKnob_;
    LabeledKnob deEsserThreshKnob_;
    LabeledKnob deEsserKnob_;
    LabeledKnob eqLowKnob_;
    LabeledKnob eqMidKnob_;
    LabeledKnob eqHighKnob_;
    LabeledKnob compThreshKnob_;
    LabeledKnob compRatioKnob_;
    LabeledKnob compAttackKnob_;
    LabeledKnob compReleaseKnob_;
    LabeledKnob compMakeupKnob_;
};

class IoMixCard : public ModuleCardBase
{
public:
    explicit IoMixCard(juce::AudioProcessorValueTreeState& apvts);
    void paint(juce::Graphics& g) override;
    void resized() override;
    void refreshLocalizedText();
    void updateLevels(float inputPeakDb, float outputPeakDb);

private:
    LabeledKnob inputKnob_;
    LabeledKnob outputKnob_;
    LabeledKnob mixKnob_;

    float inPeakDb_ = -96.0f;
    float outPeakDb_ = -96.0f;
};

} // namespace yowell::ui
