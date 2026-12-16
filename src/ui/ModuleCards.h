#pragma once

#include "../core/BuildConfig.h"
#include "../core/Localization.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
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
    core::TextKey hintKey = core::TextKey::Count;   // Count = no tooltip
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;

    void init(juce::Component& parent,
              juce::AudioProcessorValueTreeState& apvts,
              const char* paramId,
              core::TextKey key,
              juce::Colour accent,
              const juce::String& suffix = {},
              bool silverPlate = false,
              core::TextKey hint = core::TextKey::Count);

    void updateText();
    void layout(juce::Rectangle<int> area, int labelH = 13);
    void applyLabelScale();
    bool tallLabel = false;
};

// Small engraved icon button: "detach into a window" / "dock back".
class DetachButton : public juce::Button
{
public:
    DetachButton() : juce::Button("detach") {}
    void setDetachedLook(bool d) { detached_ = d; repaint(); }
    void paintButton(juce::Graphics& g, bool over, bool down) override;

private:
    bool detached_ = false;
};

// A faceplate module. Every module can be detached into its own resizable window (see the editor).
class ModuleCardBase : public juce::Component
{
public:
    ModuleCardBase(core::TextKey titleKey, juce::Colour accent, bool silverPlate = false);
    void paint(juce::Graphics& g) override;
    void resized() final;
    bool isSilver() const noexcept { return silver_; }
    juce::String getTitle() const { return core::Localization::instance().get(titleKey_); }

    std::function<void()> onDetachClicked;
    void setDetached(bool d) { detachBtn_.setDetachedLook(d); }
    void refreshCardText();

protected:
    virtual void layoutContent(juce::Rectangle<int> area) = 0;
    virtual void refreshContentText() {}

    core::TextKey titleKey_;
    juce::Colour accent_;
    bool silver_ = false;
    DetachButton detachBtn_;
};

class PitchScaleCard : public ModuleCardBase
{
public:
    explicit PitchScaleCard(juce::AudioProcessorValueTreeState& apvts);

    std::function<void()> onKeyDetect;
    // empty text = idle ("Auto key"); active = listening (gold button)
    void setKeyStatus(const juce::String& text, bool active);
    // lights the style button matching the current settings (called by the editor's timer)
    void refreshStyleLights();

private:
    void layoutContent(juce::Rectangle<int> area) override;
    void refreshContentText() override;
    void applyStyle(int style);

    juce::AudioProcessorValueTreeState& apvts_;
    juce::TextButton enableBtn_;
    juce::TextButton keyBtn_;
    juce::String keyStatus_;
    juce::ComboBox keyBox_;
    juce::ComboBox scaleBox_;
    juce::Label keyLabel_, scaleLabel_, styleLabel_;
    std::array<juce::TextButton, 3> styleBtn_;

    LabeledKnob retuneKnob_, humanizeKnob_, flexKnob_, vibratoKnob_, amountKnob_;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> enableAttach_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> keyAttach_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> scaleAttach_;
};

class FormantAiCard : public ModuleCardBase
{
public:
    explicit FormantAiCard(juce::AudioProcessorValueTreeState& apvts);
    void paint(juce::Graphics& g) override;
    void setVoiceActivity(float probability);

private:
    void layoutContent(juce::Rectangle<int> area) override;
    void refreshContentText() override;

    juce::ToggleButton preserveBtn_;

    LabeledKnob formantKnob_;
    LabeledKnob cleanKnob_;
    LabeledKnob warmthKnob_;
    float voiceActivity_ = 0.0f;
    juce::Rectangle<int> vadArea_;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> preserveAttach_;
};

class VocalStripCard : public ModuleCardBase
{
public:
    explicit VocalStripCard(juce::AudioProcessorValueTreeState& apvts);
    void paint(juce::Graphics& g) override;

private:
    void layoutContent(juce::Rectangle<int> area) override;
    void refreshContentText() override;

    LabeledKnob hpfKnob_, deEsserThreshKnob_, deEsserKnob_, eqLowKnob_, eqMidKnob_, eqHighKnob_;
    LabeledKnob compThreshKnob_, compRatioKnob_, compAttackKnob_, compReleaseKnob_, compMakeupKnob_;
    std::array<int, 3> separators_{};
    int sepTop_ = 0, sepBottom_ = 0;
};

class CrystalCard : public ModuleCardBase
{
public:
    explicit CrystalCard(juce::AudioProcessorValueTreeState& apvts);

private:
    void layoutContent(juce::Rectangle<int> area) override;
    void refreshContentText() override;

    juce::TextButton onBtn_;
    LabeledKnob amountKnob_, shimmerKnob_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> onAttach_;
};

class IoMixCard : public ModuleCardBase
{
public:
    explicit IoMixCard(juce::AudioProcessorValueTreeState& apvts);

private:
    void layoutContent(juce::Rectangle<int> area) override;
    void refreshContentText() override;

    LabeledKnob inputKnob_;
    LabeledKnob outputKnob_;
    LabeledKnob mixKnob_;
};

} // namespace yowell::ui
