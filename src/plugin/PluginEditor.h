#pragma once

#include "PluginProcessor.h"
#include "../ui/YoWellLookAndFeel.h"
#include "../ui/HeaderBar.h"
#include "../ui/PitchGraphComponent.h"
#include "../ui/SpectrumComponent.h"
#include "../ui/ModuleCards.h"
#include "../ui/HardwareStyle.h"
#include "../ui/DetachableWindow.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <memory>

namespace yowell
{

// The whole interface is laid out once at its design size (940 x 600) and scaled to the window:
// every size (Auto-Tune size by default, smaller or bigger, or any size by dragging the corner)
// shows every control. Each module can also be detached into its own resizable window.
class YoWellAudioProcessorEditor : public juce::AudioProcessorEditor,
                                   private juce::Timer
{
public:
    static constexpr int kDesignW = 940;
    static constexpr int kDesignH = 600;

    explicit YoWellAudioProcessorEditor(YoWellAudioProcessor& processor);
    ~YoWellAudioProcessorEditor() override;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    enum Module { kGraph = 0, kPitch, kFormant, kStrip, kCrystal, kIo, kNumModules };

    void timerCallback() override;
    void refreshLanguage();
    void refreshSmartStatus();
    void onAssistantClicked();
    void onKeyClicked();
    void showSizeMenu();
    void layoutContent();
    void toggleDetach(int module);
    void dock(int module);
    juce::Component& moduleComponent(int module);
    juce::String moduleTitle(int module) const;
    juce::String keyName(int key, bool minor) const;

    YoWellAudioProcessor& processor_;
    ui::YoWellLookAndFeel lookAndFeel_;
    juce::TooltipWindow tooltip_{ this, 600 };

    // the scaled design surface: rack background and meter bridge are painted here
    struct ContentPane : public juce::Component
    {
        juce::Rectangle<int> bridge;
        void paint(juce::Graphics& g) override;
    };
    ContentPane content_;
    ui::HeaderBar headerBar_;
    ui::PitchGraphComponent pitchGraph_;
    ui::SpectrumComponent spectrum_;

    ui::PitchScaleCard pitchCard_;
    ui::FormantAiCard formantAiCard_;
    ui::VocalStripCard vocalStripCard_;
    ui::CrystalCard crystalCard_;
    ui::IoMixCard ioMixCard_;
    ui::hw::VuMeter vuIn_, vuOut_;
    ui::DetachButton graphDetachBtn_;

    std::array<juce::Rectangle<int>, kNumModules> slots_{};
    std::array<ui::DockPlaceholder, kNumModules> placeholders_;
    // declared after the modules: destroyed first, so a detached module is never left dangling
    std::array<std::unique_ptr<ui::DetachedWindow>, kNumModules> windows_;

    core::PitchTelemetryFrame latestTelemetry_{};
    int langListenerId_ = 0;
    uint32_t lastSyncRevision_ = 0;
    int smartTick_ = 0;
    bool constructed_ = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(YoWellAudioProcessorEditor)
};

} // namespace yowell
