#pragma once

#include "PluginProcessor.h"
#include "../ui/YoWellLookAndFeel.h"
#include "../ui/HeaderBar.h"
#include "../ui/PitchGraphComponent.h"
#include "../ui/SpectrumComponent.h"
#include "../ui/ModuleCards.h"
#include "../ui/HardwareStyle.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace yowell
{

class YoWellAudioProcessorEditor : public juce::AudioProcessorEditor,
                                   private juce::Timer
{
public:
    explicit YoWellAudioProcessorEditor(YoWellAudioProcessor& processor);
    ~YoWellAudioProcessorEditor() override;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    void timerCallback() override;
    void refreshLanguage();
    void refreshSmartStatus();
    void onAssistantClicked();
    void onKeyClicked();
    juce::String keyName(int key, bool minor) const;

    YoWellAudioProcessor& processor_;
    ui::YoWellLookAndFeel lookAndFeel_;
    juce::TooltipWindow tooltip_{ this, 600 };

    ui::HeaderBar headerBar_;
    ui::PitchGraphComponent pitchGraph_;
    ui::SpectrumComponent spectrum_;

    ui::PitchScaleCard pitchCard_;
    ui::FormantAiCard formantAiCard_;
    ui::VocalStripCard vocalStripCard_;
    ui::IoMixCard ioMixCard_;
    ui::hw::VuMeter vuIn_, vuOut_;
    juce::Rectangle<int> bridge_;

    core::PitchTelemetryFrame latestTelemetry_{};
    int langListenerId_ = 0;
    uint32_t lastSyncRevision_ = 0;
    int smartTick_ = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(YoWellAudioProcessorEditor)
};

} // namespace yowell
