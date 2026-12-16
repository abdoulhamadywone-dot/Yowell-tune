#pragma once

#include "../core/BuildConfig.h"
#include "../core/Localization.h"
#include "../core/AutoUpdater.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

namespace yowell::ui
{

class HeaderBar : public juce::Component
{
public:
    HeaderBar(juce::AudioProcessorValueTreeState& apvts,
              std::function<void(int)> onPresetSelected);
    ~HeaderBar() override;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void refreshLocalizedText();
    void syncSelection(int currentProgram);

private:
    void refreshUpdateButton();
    void showUpdateMenu();

    juce::AudioProcessorValueTreeState& apvts_;
    std::function<void(int)> onPresetSelected_;

    juce::ComboBox presetBox_;
    juce::ComboBox languageBox_;
    juce::TextButton updateBtn_;
    juce::TextButton bypassBtn_;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttach_;
    int updaterListenerId_ = 0;
};

} // namespace yowell::ui
