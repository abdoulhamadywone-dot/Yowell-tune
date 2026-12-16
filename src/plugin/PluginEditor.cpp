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
    headerBar_.onAssistantClicked = [this]() { onAssistantClicked(); };
    pitchCard_.onKeyDetect = [this]() { onKeyClicked(); };
    addAndMakeVisible(pitchGraph_);
    addAndMakeVisible(spectrum_);
    addAndMakeVisible(pitchCard_);
    addAndMakeVisible(formantAiCard_);
    addAndMakeVisible(vocalStripCard_);
    addAndMakeVisible(ioMixCard_);
    addAndMakeVisible(vuIn_);
    addAndMakeVisible(vuOut_);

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
    setResizeLimits(980, 640, 1600, 1000);
    setSize(1120, 700);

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
    vuIn_.setCaption(core::Localization::instance().get(core::TextKey::InputGain));
    vuOut_.setCaption(core::Localization::instance().get(core::TextKey::OutputGain));
    refreshSmartStatus();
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

    formantAiCard_.setVoiceActivity(processor_.getEngine().getDenoiser().getVoiceProbability());

    constexpr float dt = 1.0f / 45.0f;
    vuIn_.pushLevelDb(gotFrame ? latestTelemetry_.inputPeakDb : -100.0f, dt);
    vuOut_.pushLevelDb(gotFrame ? latestTelemetry_.outputPeakDb : -100.0f, dt);
    spectrum_.update(processor_.getEngine().getSpectrumAnalyzer(), latestTelemetry_);

    if (++smartTick_ >= 5)
    {
        smartTick_ = 0;
        refreshSmartStatus();
    }
}

juce::String YoWellAudioProcessorEditor::keyName(int key, bool minor) const
{
    auto& loc = core::Localization::instance();
    static const char* fr[] = { "Do", "Do#", "R\xc3\xa9", "Mib", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "Sib", "Si" };
    static const char* en[] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "G#", "A", "Bb", "B" };
    const int k = ((key % 12) + 12) % 12;
    const bool french = loc.getLanguage() == core::Language::French;
    return juce::String::fromUTF8(french ? fr[k] : en[k]) + " "
         + loc.get(minor ? core::TextKey::MinorWord : core::TextKey::MajorWord);
}

void YoWellAudioProcessorEditor::refreshSmartStatus()
{
    auto& loc = core::Localization::instance();
    auto& smart = processor_.getSmart();
    const auto st = smart.getState();
    const auto pct = juce::String(juce::roundToInt(smart.getProgress() * 100.0f));
    using S = SmartController::State;

    switch (st)
    {
        case S::Listening:
            headerBar_.setAssistantStatus(loc.get(core::TextKey::AssistantListening).replace("{p}", pct), true, false);
            pitchCard_.setKeyStatus({}, false);
            break;
        case S::Applied:
            headerBar_.setAssistantStatus(juce::String::fromUTF8("\xe2\x9c\x93 ") + loc.get(core::TextKey::AssistantApplied), false, true);
            pitchCard_.setKeyStatus(smart.getFoundKey() >= 0
                                        ? loc.get(core::TextKey::KeyApplied).replace("{k}", keyName(smart.getFoundKey(), smart.getFoundMinor()))
                                        : juce::String(), false);
            break;
        case S::NotEnough:
            headerBar_.setAssistantStatus(loc.get(core::TextKey::AssistantNotEnough), false, false);
            break;
        case S::KeyListening:
            headerBar_.setAssistantStatus({}, false, false);
            pitchCard_.setKeyStatus(loc.get(core::TextKey::KeyListening).replace("{p}", pct), true);
            break;
        case S::KeyApplied:
            headerBar_.setAssistantStatus({}, false, false);
            pitchCard_.setKeyStatus(loc.get(core::TextKey::KeyApplied).replace("{k}", keyName(smart.getFoundKey(), smart.getFoundMinor())), false);
            break;
        case S::KeyFailed:
            headerBar_.setAssistantStatus({}, false, false);
            pitchCard_.setKeyStatus(loc.get(core::TextKey::KeyFailed), false);
            break;
        case S::Idle:
        default:
            headerBar_.setAssistantStatus({}, false, false);
            pitchCard_.setKeyStatus({}, false);
            break;
    }
}

void YoWellAudioProcessorEditor::onAssistantClicked()
{
    auto& smart = processor_.getSmart();
    const auto st = smart.getState();
    using S = SmartController::State;
    if (st == S::Listening)
    {
        smart.cancel();
    }
    else if (st == S::Applied && smart.canUndo())
    {
        auto& loc = core::Localization::instance();
        juce::PopupMenu menu;
        menu.addItem(1, loc.get(core::TextKey::AssistantRestart));
        menu.addItem(2, loc.get(core::TextKey::AssistantUndo));
        juce::Component::SafePointer<YoWellAudioProcessorEditor> safeThis(this);
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&headerBar_.getAssistantButton()),
                           [safeThis](int choice)
                           {
                               if (safeThis == nullptr || choice == 0)
                                   return;
                               auto& sm = safeThis->processor_.getSmart();
                               if (choice == 1) sm.startAssistant();
                               else sm.undoAssistant();
                               safeThis->refreshSmartStatus();
                           });
        return;
    }
    else
    {
        smart.startAssistant();
    }
    refreshSmartStatus();
}

void YoWellAudioProcessorEditor::onKeyClicked()
{
    auto& smart = processor_.getSmart();
    if (smart.getState() == SmartController::State::KeyListening)
        smart.cancel();
    else
        smart.startKeyDetection();
    refreshSmartStatus();
}

void YoWellAudioProcessorEditor::paint(juce::Graphics& g)
{
    // rack
    juce::ColourGradient bg(juce::Colour(0xff1a1a1d), 0.0f, 0.0f, ui::palette::kBgDeep, 0.0f, static_cast<float>(getHeight()), false);
    g.setGradientFill(bg);
    g.fillAll();
    // meter bridge faceplate behind the two VU meters
    if (!bridge_.isEmpty())
        ui::hw::drawPlate(g, bridge_.toFloat(), ui::hw::Plate::Black);
}

void YoWellAudioProcessorEditor::resized()
{
    auto r = getLocalBounds();
    headerBar_.setBounds(r.removeFromTop(64));

    auto main = r.reduced(10);
    main.removeFromTop(2);
    auto visualRow = main.removeFromTop(juce::jmax(180, main.getHeight() - 360));
    const int rowW = visualRow.getWidth();
    pitchGraph_.setBounds(visualRow.removeFromLeft(static_cast<int>(rowW * 0.45f)));
    visualRow.removeFromLeft(10);
    spectrum_.setBounds(visualRow.removeFromLeft(static_cast<int>(rowW * 0.19f)));
    visualRow.removeFromLeft(10);
    bridge_ = visualRow;
    {
        auto m = visualRow.reduced(20, 18);
        const int vuW = (m.getWidth() - 12) / 2;
        const int vuH = juce::jmin(m.getHeight(), static_cast<int>(vuW * 0.80f) + 18);
        auto row = m.withSizeKeepingCentre(m.getWidth(), vuH);
        vuIn_.setBounds(row.removeFromLeft(vuW));
        row.removeFromLeft(12);
        vuOut_.setBounds(row.removeFromLeft(vuW));
    }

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
