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
      crystalCard_(p.getApvts()),
      ioMixCard_(p.getApvts())
{
    setLookAndFeel(&lookAndFeel_);

    addAndMakeVisible(content_);
    content_.setBounds(0, 0, kDesignW, kDesignH);
    content_.addAndMakeVisible(headerBar_);
    headerBar_.onAssistantClicked = [this]() { onAssistantClicked(); };
    headerBar_.onSizeClicked = [this]() { showSizeMenu(); };
    pitchCard_.onKeyDetect = [this]() { onKeyClicked(); };
    for (auto* c : std::initializer_list<juce::Component*>{ &pitchGraph_, &spectrum_, &pitchCard_, &formantAiCard_,
                                                            &vocalStripCard_, &crystalCard_, &ioMixCard_, &vuIn_, &vuOut_ })
        content_.addAndMakeVisible(c);

    content_.addAndMakeVisible(graphDetachBtn_);
    graphDetachBtn_.onClick = [this]() { toggleDetach(kGraph); };
    pitchCard_.onDetachClicked = [this]() { toggleDetach(kPitch); };
    formantAiCard_.onDetachClicked = [this]() { toggleDetach(kFormant); };
    vocalStripCard_.onDetachClicked = [this]() { toggleDetach(kStrip); };
    crystalCard_.onDetachClicked = [this]() { toggleDetach(kCrystal); };
    ioMixCard_.onDetachClicked = [this]() { toggleDetach(kIo); };
    for (int m = 0; m < kNumModules; ++m)
    {
        auto& ph = placeholders_[static_cast<size_t>(m)];
        ph.setRepaintsOnMouseActivity(true);
        ph.onClick = [this, m]() { dock(m); };
        content_.addChildComponent(ph);
    }

    juce::Component::SafePointer<YoWellAudioProcessorEditor> safeThis(this);
    langListenerId_ = core::Localization::instance().addListener([safeThis]()
    {
        juce::MessageManager::callAsync([safeThis]()
        {
            if (safeThis != nullptr)
                safeThis->refreshLanguage();
        });
    });

    layoutContent();

    // any size, always the same proportions: everything stays visible
    const float s = processor_.getUiScale();   // read before the limits below resize the window
    setResizable(true, true);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio(static_cast<double>(kDesignW) / static_cast<double>(kDesignH));
    setResizeLimits(kDesignW * 6 / 10, kDesignH * 6 / 10, kDesignW * 2, kDesignH * 2);
    setSize(juce::roundToInt(kDesignW * s), juce::roundToInt(kDesignH * s));
    constructed_ = true;

    headerBar_.syncSelection(processor_.getCurrentProgram());
    lastSyncRevision_ = processor_.getUiSyncRevision();
    refreshLanguage();

    startTimerHz(30);
}

YoWellAudioProcessorEditor::~YoWellAudioProcessorEditor()
{
    stopTimer();
    core::Localization::instance().removeListener(langListenerId_);
    for (auto& w : windows_)
        w.reset();
    setLookAndFeel(nullptr);
}

juce::Component& YoWellAudioProcessorEditor::moduleComponent(int m)
{
    switch (m)
    {
        case kGraph:   return pitchGraph_;
        case kPitch:   return pitchCard_;
        case kFormant: return formantAiCard_;
        case kStrip:   return vocalStripCard_;
        case kCrystal: return crystalCard_;
        case kIo:
        default:       return ioMixCard_;
    }
}

juce::String YoWellAudioProcessorEditor::moduleTitle(int m) const
{
    auto& loc = core::Localization::instance();
    switch (m)
    {
        case kGraph:   return loc.get(core::TextKey::DetectedNote) + " · " + loc.get(core::TextKey::SectionPitchScale);
        case kPitch:   return loc.get(core::TextKey::SectionPitchScale);
        case kFormant: return loc.get(core::TextKey::SectionFormantAi);
        case kStrip:   return loc.get(core::TextKey::SectionVocalStrip);
        case kCrystal: return loc.get(core::TextKey::SectionCrystal);
        case kIo:
        default:       return loc.get(core::TextKey::SectionIoMix);
    }
}

void YoWellAudioProcessorEditor::toggleDetach(int m)
{
    if (m < 0 || m >= kNumModules)
        return;
    if (windows_[static_cast<size_t>(m)] != nullptr)
    {
        dock(m);
        return;
    }
    auto& comp = moduleComponent(m);
    const auto slot = slots_[static_cast<size_t>(m)];
    juce::Component::SafePointer<YoWellAudioProcessorEditor> safeThis(this);
    windows_[static_cast<size_t>(m)] = std::make_unique<ui::DetachedWindow>(
        "YO WELL - " + moduleTitle(m), comp, slot, lookAndFeel_,
        [safeThis, m]() { if (safeThis != nullptr) safeThis->dock(m); });
    if (auto* card = dynamic_cast<ui::ModuleCardBase*>(&comp))
        card->setDetached(true);
    if (m == kGraph)
        graphDetachBtn_.setVisible(false);
    auto& ph = placeholders_[static_cast<size_t>(m)];
    ph.setText(core::Localization::instance().get(core::TextKey::DetachedHere));
    ph.setBounds(slot);
    ph.setVisible(true);
}

void YoWellAudioProcessorEditor::dock(int m)
{
    if (m < 0 || m >= kNumModules || windows_[static_cast<size_t>(m)] == nullptr)
        return;
    auto& comp = moduleComponent(m);
    content_.addAndMakeVisible(comp);        // takes the module back from the window
    comp.setTransform({});
    comp.setBounds(slots_[static_cast<size_t>(m)]);
    if (m == kGraph)
    {
        graphDetachBtn_.setVisible(true);
        graphDetachBtn_.toFront(false);
    }
    windows_[static_cast<size_t>(m)].reset();
    if (auto* card = dynamic_cast<ui::ModuleCardBase*>(&comp))
        card->setDetached(false);
    placeholders_[static_cast<size_t>(m)].setVisible(false);
}

void YoWellAudioProcessorEditor::showSizeMenu()
{
    auto& loc = core::Localization::instance();
    struct Item { core::TextKey key; float scale; };
    static const Item items[] = { { core::TextKey::SizeSmall, 0.75f }, { core::TextKey::SizeNormal, 0.9f },
                                  { core::TextKey::SizeLarge, 1.15f }, { core::TextKey::SizeHuge, 1.4f } };
    const float now = static_cast<float>(getWidth()) / static_cast<float>(kDesignW);
    juce::PopupMenu menu;
    menu.addSectionHeader(loc.get(core::TextKey::SizeButton));
    for (int i = 0; i < 4; ++i)
        menu.addItem(i + 1, loc.get(items[i].key) + "  (" + juce::String(juce::roundToInt(kDesignW * items[i].scale)) + " x "
                                + juce::String(juce::roundToInt(kDesignH * items[i].scale)) + ")",
                     true, std::abs(now - items[i].scale) < 0.02f);
    juce::Component::SafePointer<YoWellAudioProcessorEditor> safeThis(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&headerBar_.getSizeButton()), [safeThis](int choice)
    {
        if (safeThis == nullptr || choice <= 0)
            return;
        const float s = items[choice - 1].scale;
        safeThis->setSize(juce::roundToInt(kDesignW * s), juce::roundToInt(kDesignH * s));
    });
}

void YoWellAudioProcessorEditor::refreshLanguage()
{
    auto& loc = core::Localization::instance();
    headerBar_.refreshLocalizedText();
    content_.repaint();
    pitchGraph_.refreshLocalizedText();
    vuIn_.setCaption(loc.get(core::TextKey::InputGain));
    vuOut_.setCaption(loc.get(core::TextKey::OutputGain));
    graphDetachBtn_.setTooltip(loc.get(core::TextKey::DetachHint));
    refreshSmartStatus();
    pitchCard_.refreshCardText();
    formantAiCard_.refreshCardText();
    vocalStripCard_.refreshCardText();
    crystalCard_.refreshCardText();
    ioMixCard_.refreshCardText();
    for (int m = 0; m < kNumModules; ++m)
    {
        placeholders_[static_cast<size_t>(m)].setText(loc.get(core::TextKey::DetachedHere));
        if (auto& w = windows_[static_cast<size_t>(m)])
            w->setName("YO WELL - " + moduleTitle(m));
    }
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
    const bool crystalOn = apvts.getRawParameterValue(core::params::kCrystalOn)->load(std::memory_order_relaxed) >= 0.5f;
    const int  keyRoot  = static_cast<int>(apvts.getRawParameterValue(core::params::kKeyRoot)->load(std::memory_order_relaxed));
    const auto scale    = static_cast<dsp::ScaleType>(static_cast<int>(
        apvts.getRawParameterValue(core::params::kScaleType)->load(std::memory_order_relaxed)));

    pitchGraph_.setScaleContext(keyRoot, scale, pitchEn && !bypassed);
    pitchCard_.refreshStyleLights();

    // muted sections are dimmed (but stay usable)
    auto setAlpha = [](juce::Component& c, float a) { if (std::abs(c.getAlpha() - a) > 0.01f) c.setAlpha(a); };
    const float activeAlpha = bypassed ? 0.52f : 1.0f;
    setAlpha(pitchCard_, bypassed ? 0.52f : (pitchEn ? 1.0f : 0.7f));
    setAlpha(crystalCard_, bypassed ? 0.52f : (crystalOn ? 1.0f : 0.75f));
    setAlpha(formantAiCard_, activeAlpha);
    setAlpha(vocalStripCard_, activeAlpha);
    setAlpha(ioMixCard_, activeAlpha);

    core::PitchTelemetryFrame frame{};
    bool gotFrame = false;
    while (processor_.getEngine().popTelemetry(frame))
    {
        latestTelemetry_ = frame;
        pitchGraph_.pushTelemetry(frame);
        gotFrame = true;
    }

    formantAiCard_.setVoiceActivity(processor_.getEngine().getDenoiser().getVoiceProbability());

    constexpr float dt = 1.0f / 30.0f;
    vuIn_.pushLevelDb(gotFrame ? latestTelemetry_.inputPeakDb : -100.0f, dt);
    vuOut_.pushLevelDb(gotFrame ? latestTelemetry_.outputPeakDb : -100.0f, dt);
    spectrum_.update(processor_.getEngine().getSpectrumAnalyzer(), latestTelemetry_);

    if (++smartTick_ >= 3)
    {
        smartTick_ = 0;
        refreshSmartStatus();
    }
}

juce::String YoWellAudioProcessorEditor::keyName(int key, bool minor) const
{
    auto& loc = core::Localization::instance();
    return loc.noteName(key) + " " + loc.get(minor ? core::TextKey::MinorWord : core::TextKey::MajorWord);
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
    g.fillAll(ui::palette::kBgDeep);
}

void YoWellAudioProcessorEditor::resized()
{
    const float s = static_cast<float>(getWidth()) / static_cast<float>(kDesignW);
    content_.setBounds(0, 0, kDesignW, kDesignH);
    content_.setTransform(juce::AffineTransform::scale(s));
    if (constructed_)
        processor_.setUiScale(s);
}

void YoWellAudioProcessorEditor::ContentPane::paint(juce::Graphics& g)
{
    juce::ColourGradient bg(juce::Colour(0xff1a1a1d), 0.0f, 0.0f, ui::palette::kBgDeep, 0.0f, static_cast<float>(getHeight()), false);
    g.setGradientFill(bg);
    g.fillAll();
    if (!bridge.isEmpty())
    {
        ui::hw::drawPlate(g, bridge.toFloat(), ui::hw::Plate::Black);
        // the product line engraved under the VU meters
        auto sub = juce::Font(juce::FontOptions(8.5f, juce::Font::bold));
        sub.setExtraKerningFactor(0.14f);
        g.setFont(sub);
        g.setColour(ui::palette::kGold.withAlpha(0.85f));
        g.drawText(ui::hw::upper(core::Localization::instance().get(core::TextKey::AppSubtitle)),
                   bridge.getX() + 16, bridge.getBottom() - 22, bridge.getWidth() - 32, 12, juce::Justification::centred, true);
    }
}

void YoWellAudioProcessorEditor::layoutContent()
{
    // design layout (940 x 600)
    headerBar_.setBounds(0, 0, kDesignW, 46);

    slots_[kGraph]   = { 8, 52, 520, 168 };
    spectrum_.setBounds(536, 52, 164, 168);
    content_.bridge  = { 708, 52, 224, 168 };
    slots_[kPitch]   = { 8, 228, 552, 182 };
    slots_[kFormant] = { 568, 228, 364, 182 };
    slots_[kStrip]   = { 8, 418, 592, 174 };
    slots_[kCrystal] = { 608, 418, 152, 174 };
    slots_[kIo]      = { 768, 418, 164, 174 };

    for (int m = 0; m < kNumModules; ++m)
    {
        if (windows_[static_cast<size_t>(m)] == nullptr)
            moduleComponent(m).setBounds(slots_[static_cast<size_t>(m)]);
        placeholders_[static_cast<size_t>(m)].setBounds(slots_[static_cast<size_t>(m)]);
    }
    graphDetachBtn_.setBounds(slots_[kGraph].getRight() - 28, slots_[kGraph].getY() + 8, 18, 18);
    graphDetachBtn_.toFront(false);

    {
        auto m = content_.bridge.reduced(12, 14);
        const int vuW = (m.getWidth() - 10) / 2;
        const int vuH = juce::jmin(m.getHeight(), static_cast<int>(vuW * 0.82f) + 18);
        auto row = m.withSizeKeepingCentre(m.getWidth(), vuH);
        vuIn_.setBounds(row.removeFromLeft(vuW));
        row.removeFromLeft(10);
        vuOut_.setBounds(row.removeFromLeft(vuW));
    }

}

} // namespace yowell
