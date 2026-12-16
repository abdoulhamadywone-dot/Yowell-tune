#include "PluginEditor.h"
#include "../core/Localization.h"
#include "../core/ParameterIds.h"

namespace yowell
{

YoWellAudioProcessorEditor::YoWellAudioProcessorEditor(YoWellAudioProcessor& p)
    : AudioProcessorEditor(&p),
      processor_(p),
      headerBar_(p.getApvts(), [this](int idx) { processor_.setCurrentProgram(idx); }),
      pitchCard_(p.getApvts()),
      formantAiCard_(p.getApvts()),
      vocalStripCard_(p.getApvts()),
      ioMixCard_(p.getApvts())
{
    setLookAndFeel(&lookAndFeel_);

    addAndMakeVisible(headerBar_);
    addAndMakeVisible(pitchGraph_);
    addAndMakeVisible(spectrum_);
    addAndMakeVisible(pitchCard_);
    addAndMakeVisible(formantAiCard_);
    addAndMakeVisible(vocalStripCard_);
    addAndMakeVisible(ioMixCard_);

    juce::Component::SafePointer<YoWellAudioProcessorEditor> safeThis(this);
    langListenerId_ = core::Localization::instance().addListener([safeThis]()
    {
        juce::MessageManager::callAsync([safeThis]()
        {
            if (safeThis != nullptr)
                safeThis->refreshLanguage();
        });
    });

    setResizable(true, true);
    setResizeLimits(940, 620, 1600, 1000);
    setSize(1100, 690);

    headerBar_.syncSelection(processor_.getCurrentProgram());
    lastSyncRevision_ = processor_.getUiSyncRevision();

    startTimerHz(45);
}

YoWellAudioProcessorEditor::~YoWellAudioProcessorEditor()
{
    stopTimer();
    core::Localization::instance().removeListener(langListenerId_);
    setLookAndFeel(nullptr);
}

void YoWellAudioProcessorEditor::refreshLanguage()
{
    headerBar_.refreshLocalizedText();
    pitchGraph_.refreshLocalizedText();
    pitchCard_.refreshLocalizedText();
    formantAiCard_.refreshLocalizedText();
    vocalStripCard_.refreshLocalizedText();
    ioMixCard_.refreshLocalizedText();
    repaint();
}

void YoWellAudioProcessorEditor::timerCallback()
{
    const uint32_t rev = processor_.getUiSyncRevision();
    if (rev != lastSyncRevision_)
    {
        lastSyncRevision_ = rev;
        headerBar_.syncSelection(processor_.getCurrentProgram());
        refreshLanguage();
    }

    auto& apvts = processor_.getApvts();
    const bool bypassed = apvts.getRawParameterValue(core::params::kBypass)->load(std::memory_order_relaxed) >= 0.5f;
    const bool pitchEn  = apvts.getRawParameterValue(core::params::kPitchEnable)->load(std::memory_order_relaxed) >= 0.5f;
    const int  keyRoot  = static_cast<int>(apvts.getRawParameterValue(core::params::kKeyRoot)->load(std::memory_order_relaxed));
    const auto scale    = static_cast<dsp::ScaleType>(static_cast<int>(
        apvts.getRawParameterValue(core::params::kScaleType)->load(std::memory_order_relaxed)));

    pitchGraph_.setScaleContext(keyRoot, scale, pitchEn && !bypassed);

    const float activeAlpha = bypassed ? 0.52f : 1.0f;
    pitchCard_.setAlpha(bypassed ? 0.52f : (pitchEn ? 1.0f : 0.72f));
    formantAiCard_.setAlpha(activeAlpha);
    vocalStripCard_.setAlpha(activeAlpha);
    ioMixCard_.setAlpha(activeAlpha);

    core::PitchTelemetryFrame frame{};
    bool gotFrame = false;
    while (processor_.getEngine().popTelemetry(frame))
    {
        latestTelemetry_ = frame;
        pitchGraph_.pushTelemetry(frame);
        gotFrame = true;
    }

    if (gotFrame)
    {
        ioMixCard_.updateLevels(latestTelemetry_.inputPeakDb, latestTelemetry_.outputPeakDb);
    }
    spectrum_.update(processor_.getEngine().getSpectrumAnalyzer(), latestTelemetry_);
}

void YoWellAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(ui::palette::kBgDeep);
}

void YoWellAudioProcessorEditor::resized()
{
    auto r = getLocalBounds();
    headerBar_.setBounds(r.removeFromTop(56));

    auto main = r.reduced(14);
    auto visualRow = main.removeFromTop(215);
    const int graphW = static_cast<int>(visualRow.getWidth() * 0.70f);
    pitchGraph_.setBounds(visualRow.removeFromLeft(graphW));
    visualRow.removeFromLeft(10);
    spectrum_.setBounds(visualRow);

    main.removeFromTop(12);

    // 4 clean minimalist module cards
    const int totalW = main.getWidth();
    const int gap = 10;
    const int wPitch   = static_cast<int>(totalW * 0.27f);
    const int wFormant = static_cast<int>(totalW * 0.23f);
    const int wStrip   = static_cast<int>(totalW * 0.33f);

    pitchCard_.setBounds(main.removeFromLeft(wPitch));
    main.removeFromLeft(gap);
    formantAiCard_.setBounds(main.removeFromLeft(wFormant));
    main.removeFromLeft(gap);
    vocalStripCard_.setBounds(main.removeFromLeft(wStrip));
    main.removeFromLeft(gap);
    ioMixCard_.setBounds(main);
}

} // namespace yowell
