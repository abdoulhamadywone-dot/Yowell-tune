#include "HeaderBar.h"
#include "YoWellLookAndFeel.h"
#include "HardwareStyle.h"
#include "../core/ParameterIds.h"
#include <cmath>

namespace yowell::ui
{

HeaderBar::HeaderBar(juce::AudioProcessorValueTreeState& apvts,
                     std::function<void(int)> onPresetSelected)
    : apvts_(apvts),
      onPresetSelected_(std::move(onPresetSelected))
{
    auto& loc = core::Localization::instance();

    assistantBtn_.setColour(juce::TextButton::buttonOnColourId, palette::kElectricBlue);
    assistantBtn_.onClick = [this]() { if (onAssistantClicked) onAssistantClicked(); };
    addAndMakeVisible(assistantBtn_);

    addAndMakeVisible(presetBox_);
    presetBox_.onChange = [this]()
    {
        if (onPresetSelected_ && presetBox_.getSelectedId() > 0)
            onPresetSelected_(presetBox_.getSelectedId() - 1);
    };

    addAndMakeVisible(languageBox_);
    for (int i = 0; i < static_cast<int>(core::Language::Count); ++i)
    {
        const auto lang = static_cast<core::Language>(i);
        languageBox_.addItem(loc.getLanguageDisplayName(lang), i + 1);
    }
    languageBox_.setSelectedId(static_cast<int>(loc.getLanguage()) + 1, juce::dontSendNotification);
    languageBox_.onChange = [this]()
    {
        const int id = languageBox_.getSelectedId();
        if (id > 0)
            core::Localization::instance().setLanguage(static_cast<core::Language>(id - 1));
    };

    bypassBtn_.setClickingTogglesState(true);
    addAndMakeVisible(bypassBtn_);
    bypassAttach_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        apvts_, core::params::kBypass, bypassBtn_);
    bypassBtn_.onStateChange = [this]() { refreshLocalizedText(); };

    addAndMakeVisible(updateBtn_);
    updateBtn_.onClick = [this]() { showUpdateMenu(); };

    addAndMakeVisible(sizeBtn_);
    sizeBtn_.onClick = [this]() { if (onSizeClicked) onSizeClicked(); };

    juce::Component::SafePointer<HeaderBar> safeThis(this);
    updaterListenerId_ = core::AutoUpdater::instance().addListener([safeThis]()
    {
        juce::MessageManager::callAsync([safeThis]()
        {
            if (safeThis != nullptr)
                safeThis->refreshUpdateButton();
        });
    });

    refreshLocalizedText();
    core::AutoUpdater::instance().checkForUpdatesAsync(false);
}

HeaderBar::~HeaderBar()
{
    core::AutoUpdater::instance().removeListener(updaterListenerId_);
}

void HeaderBar::syncSelection(int currentProgram)
{
    const int wantedPresetId = juce::jlimit(1, 8, currentProgram + 1);
    if (presetBox_.getSelectedId() != wantedPresetId)
        presetBox_.setSelectedId(wantedPresetId, juce::dontSendNotification);

    const int wantedLangId = static_cast<int>(core::Localization::instance().getLanguage()) + 1;
    if (languageBox_.getSelectedId() != wantedLangId)
        languageBox_.setSelectedId(wantedLangId, juce::dontSendNotification);
}

void HeaderBar::refreshLocalizedText()
{
    auto& loc = core::Localization::instance();
    const int prevPreset = (std::max)(1, presetBox_.getSelectedId());

    presetBox_.clear(juce::dontSendNotification);
    presetBox_.addItem(loc.get(core::TextKey::PresetNaturalStudio), 1);
    presetBox_.addItem(loc.get(core::TextKey::PresetHardModern), 2);
    presetBox_.addItem(loc.get(core::TextKey::PresetWarmRap), 3);
    presetBox_.addItem(loc.get(core::TextKey::PresetAiryPop), 4);
    presetBox_.addItem(loc.get(core::TextKey::PresetAfroMelodic), 5);
    presetBox_.addItem(loc.get(core::TextKey::PresetCleanPodcast), 6);
    presetBox_.addItem(loc.get(core::TextKey::PresetRapNoTune), 7);
    presetBox_.addItem(loc.get(core::TextKey::PresetCrystalPop), 8);
    presetBox_.setSelectedId(juce::jlimit(1, 8, prevPreset), juce::dontSendNotification);
    presetBox_.setTooltip(loc.get(core::TextKey::PresetLabel));
    languageBox_.setTooltip(loc.get(core::TextKey::LanguageLabel));
    sizeBtn_.setButtonText(loc.get(core::TextKey::SizeButton));
    sizeBtn_.setTooltip(loc.get(core::TextKey::SizeButton));
    bypassBtn_.setTooltip(loc.get(core::TextKey::Bypass));

    const int langId = static_cast<int>(loc.getLanguage()) + 1;
    if (languageBox_.getSelectedId() != langId)
        languageBox_.setSelectedId(langId, juce::dontSendNotification);

    const bool bypassed = bypassBtn_.getToggleState();
    bypassBtn_.setButtonText(bypassed ? loc.get(core::TextKey::Bypassed)
                                      : loc.get(core::TextKey::Active));
    bypassBtn_.setColour(juce::TextButton::textColourOffId, palette::kAccentEmerald);
    bypassBtn_.setColour(juce::TextButton::textColourOnId, juce::Colour(0xff2a1a00));

    assistantBtn_.setTooltip(loc.get(core::TextKey::AssistantHint));
    if (assistantStatus_.isEmpty())
        assistantBtn_.setButtonText(loc.get(core::TextKey::AssistantButton));
    refreshUpdateButton();
    repaint();
}

void HeaderBar::refreshUpdateButton()
{
    auto& loc = core::Localization::instance();
    const auto snap = core::AutoUpdater::instance().getSnapshot();

    juce::String txt = loc.get(core::TextKey::UpdateCheck);
    juce::Colour textCol = palette::kTextSecondary;
    juce::Colour bgCol = palette::kPanelElevated;

    switch (snap.state)
    {
        case core::UpdateState::Checking:
            txt = loc.get(core::TextKey::UpdateChecking);
            textCol = palette::kAccentCyan;
            break;
        case core::UpdateState::Available:
            txt = loc.get(core::TextKey::UpdateAvailable) + " v" + snap.release.version;
            textCol = palette::kElectricBlue;
            bgCol = palette::kElectricBlue.withAlpha(0.18f);
            break;
        case core::UpdateState::Downloading:
            txt = juce::String(static_cast<int>(snap.downloadProgress * 100.0f)) + "%";
            textCol = palette::kAccentCyan;
            bgCol = palette::kAccentCyan.withAlpha(0.18f);
            break;
        case core::UpdateState::ReadyToInstall:
            txt = loc.get(core::TextKey::UpdateAvailable) + " OK";
            textCol = palette::kAccentEmerald;
            break;
        case core::UpdateState::UpToDate:
            txt = "v" YOWELL_VERSION_STR;
            textCol = palette::kAccentEmerald;
            break;
        case core::UpdateState::Error:
            // no release page online yet: just show the version
            txt = "v" YOWELL_VERSION_STR;
            break;
        case core::UpdateState::Idle:
        default:
            txt = "v" YOWELL_VERSION_STR;
            break;
    }

    updateBtn_.setButtonText(txt);
    updateBtn_.setColour(juce::TextButton::buttonColourId, bgCol);
    updateBtn_.setColour(juce::TextButton::textColourOffId, textCol);
}

void HeaderBar::showUpdateMenu()
{
    auto& loc = core::Localization::instance();
    auto& updater = core::AutoUpdater::instance();
    const auto snap = updater.getSnapshot();

    juce::PopupMenu menu;
    if (snap.state == core::UpdateState::Available && snap.release.isValid)
    {
        menu.addItem(1, loc.get(core::TextKey::UpdateDownloadInstall) + " (v" + snap.release.version + ")");
        menu.addSeparator();
    }
    menu.addItem(2, loc.get(core::TextKey::UpdateCheckNow),
                 snap.state != core::UpdateState::Checking && snap.state != core::UpdateState::Downloading);
    menu.addItem(3, loc.get(core::TextKey::UpdateAutoCheck), true, snap.autoCheckEnabled);
    menu.addSeparator();
    menu.addItem(4, loc.get(core::TextKey::UpdateOpenReleases));

    juce::Component::SafePointer<HeaderBar> safeThis(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&updateBtn_), [safeThis](int choice)
    {
        if (safeThis == nullptr || choice == 0)
            return;

        auto& upd = core::AutoUpdater::instance();
        if (choice == 1)
        {
            const bool isStandalone = juce::JUCEApplicationBase::isStandaloneApp();
            upd.downloadAndInstallAsync(isStandalone);
        }
        else if (choice == 2)
        {
            upd.checkForUpdatesAsync(true);
        }
        else if (choice == 3)
        {
            upd.setAutoCheckEnabled(!upd.isAutoCheckEnabled());
        }
        else if (choice == 4)
        {
            juce::URL(upd.getReleasePageUrl()).launchInDefaultBrowser();
        }
    });
}

void HeaderBar::setAssistantStatus(const juce::String& text, bool active, bool done)
{
    assistantStatus_ = text;
    const auto shown = text.isEmpty() ? core::Localization::instance().get(core::TextKey::AssistantButton) : text;
    if (assistantBtn_.getButtonText() != shown)
        assistantBtn_.setButtonText(shown);
    if (assistantBtn_.getToggleState() != active)
        assistantBtn_.setToggleState(active, juce::dontSendNotification);
    assistantBtn_.setColour(juce::TextButton::textColourOffId, done ? palette::kAccentEmerald : palette::kGold);
    assistantBtn_.setColour(juce::TextButton::textColourOnId, juce::Colour(0xff2a1a00));
}

void HeaderBar::paint(juce::Graphics& g)
{
    // top faceplate of the rack, with the brand plate
    const auto b = getLocalBounds().toFloat().reduced(6.0f, 4.0f);
    hw::drawPlate(g, b, hw::Plate::Black);

    // emblem: gold ring with a sound wave
    const juce::Point<float> e(b.getX() + 30.0f, b.getCentreY());
    juce::ColourGradient ring(juce::Colour(0xfff6d98a), e.x - 12.0f, e.y - 14.0f, juce::Colour(0xff9c6d17), e.x + 12.0f, e.y + 14.0f, false);
    g.setGradientFill(ring);
    g.drawEllipse(e.x - 13.0f, e.y - 13.0f, 26.0f, 26.0f, 2.6f);
    juce::Path wave;
    wave.startNewSubPath(e.x - 9.0f, e.y);
    for (int i = 1; i <= 18; ++i)
    {
        const float t = static_cast<float>(i) / 18.0f;
        wave.lineTo(e.x - 9.0f + 18.0f * t, e.y - 7.0f * std::sin(t * 6.2831853f * 1.5f) * std::sin(t * 3.14159265f));
    }
    g.strokePath(wave, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // logo
    auto logo = juce::Font(juce::FontOptions(21.0f, juce::Font::bold));
    logo.setExtraKerningFactor(0.10f);
    g.setFont(logo);
    g.setColour(juce::Colours::black.withAlpha(0.9f));
    g.drawText("YO WELL", juce::Rectangle<float>(b.getX() + 50.0f, b.getY() + 2.0f, 150.0f, 22.0f).translated(0.0f, 1.5f),
               juce::Justification::centredLeft);
    g.setColour(palette::kTextPrimary);
    g.drawText("YO WELL", juce::Rectangle<float>(b.getX() + 50.0f, b.getY() + 2.0f, 150.0f, 22.0f), juce::Justification::centredLeft);

    // maker label, as on every Diagnostic Music (Khus) plugin
    const auto madeBy = juce::Font(juce::FontOptions(10.0f));
    const auto maker = juce::Font(juce::FontOptions(10.0f, juce::Font::bold));
    const float mbw = juce::GlyphArrangement::getStringWidth(madeBy, "Made By ");
    const float lx = b.getX() + 51.0f, ly = b.getY() + 24.0f;
    g.setFont(madeBy);
    g.setColour(juce::Colour(0xff8e8a80));
    g.drawText("Made By ", juce::Rectangle<float>(lx, ly, mbw + 2.0f, 12.0f), juce::Justification::centredLeft);
    g.setFont(maker);
    g.setColour(palette::kGold);
    const float maxW = static_cast<float>((std::max)(60, assistantBtn_.getX() - static_cast<int>(lx + mbw) - 4));
    g.drawText("Diagnostic Music (Khus)", juce::Rectangle<float>(lx + mbw, ly, maxW, 12.0f), juce::Justification::centredLeft, true);
}

void HeaderBar::resized()
{
    auto r = getLocalBounds().reduced(14, 0).withSizeKeepingCentre(getWidth() - 28, 26);
    bypassBtn_.setBounds(r.removeFromRight(82));
    r.removeFromRight(6);
    updateBtn_.setBounds(r.removeFromRight(66));
    r.removeFromRight(6);
    sizeBtn_.setBounds(r.removeFromRight(62));
    r.removeFromRight(6);
    languageBox_.setBounds(r.removeFromRight(96));
    r.removeFromRight(6);
    presetBox_.setBounds(r.removeFromRight(178));
    r.removeFromRight(6);
    assistantBtn_.setBounds(r.removeFromRight(juce::jlimit(120, 190, r.getWidth() - 190)));
}

} // namespace yowell::ui
