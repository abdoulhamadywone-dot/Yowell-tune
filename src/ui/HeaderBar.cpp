#include "HeaderBar.h"
#include "YoWellLookAndFeel.h"
#include "../core/ParameterIds.h"

namespace yowell::ui
{

HeaderBar::HeaderBar(juce::AudioProcessorValueTreeState& apvts,
                     std::function<void(int)> onPresetSelected)
    : apvts_(apvts),
      onPresetSelected_(std::move(onPresetSelected))
{
    auto& loc = core::Localization::instance();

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
    const int wantedPresetId = juce::jlimit(1, 6, currentProgram + 1);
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
    presetBox_.setSelectedId(juce::jlimit(1, 6, prevPreset), juce::dontSendNotification);

    const int langId = static_cast<int>(loc.getLanguage()) + 1;
    if (languageBox_.getSelectedId() != langId)
        languageBox_.setSelectedId(langId, juce::dontSendNotification);

    const bool bypassed = bypassBtn_.getToggleState();
    bypassBtn_.setButtonText(bypassed ? loc.get(core::TextKey::Bypassed)
                                      : loc.get(core::TextKey::Active));
    bypassBtn_.setColour(juce::TextButton::buttonColourId, palette::kPanelElevated);
    bypassBtn_.setColour(juce::TextButton::buttonOnColourId, palette::kDangerRed.withAlpha(0.25f));
    bypassBtn_.setColour(juce::TextButton::textColourOffId, palette::kElectricBlue);
    bypassBtn_.setColour(juce::TextButton::textColourOnId, palette::kDangerRed);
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
            txt = loc.get(core::TextKey::UpdateError);
            textCol = palette::kAccentAmber;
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

void HeaderBar::paint(juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour(palette::kPanelBg);
    g.fillRect(b);

    g.setColour(palette::kBorderSubtle);
    g.drawLine(0.0f, b.getBottom() - 0.5f, b.getWidth(), b.getBottom() - 0.5f, 1.0f);

    // Minimalist brand emblem (electric blue wave circle)
    const float emblemX = 18.0f;
    const float emblemY = b.getCentreY();
    g.setColour(palette::kElectricBlue);
    g.drawEllipse(emblemX, emblemY - 12.0f, 24.0f, 24.0f, 1.8f);

    juce::Path wave;
    wave.startNewSubPath(emblemX + 5.0f, emblemY);
    wave.lineTo(emblemX + 9.0f, emblemY - 5.5f);
    wave.lineTo(emblemX + 12.5f, emblemY + 5.5f);
    wave.lineTo(emblemX + 16.0f, emblemY - 3.5f);
    wave.lineTo(emblemX + 19.0f, emblemY);
    g.strokePath(wave, juce::PathStrokeType(1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Title & Subtitle
    g.setColour(palette::kTextPrimary);
    g.setFont(juce::Font(juce::FontOptions(17.0f, juce::Font::bold)));
    g.drawText("YO WELL", 52, 9, 96, 20, juce::Justification::centredLeft);

    auto& loc = core::Localization::instance();
    g.setColour(palette::kTextSecondary);
    g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::plain)));
    const int subMaxW = (std::max)(140, presetBox_.getX() - 62);
    g.drawText(loc.get(core::TextKey::AppSubtitle) + "  •  " + loc.get(core::TextKey::Slogan),
               52, 29, subMaxW, 16, juce::Justification::centredLeft, true);

    // Architecture pill badge (x64 PRO vs x86 LITE)
    const juce::Rectangle<float> archPill(154.0f, 11.0f, 68.0f, 17.0f);
    g.setColour(palette::kElectricBlue.withAlpha(0.14f));
    g.fillRoundedRectangle(archPill, 4.0f);
    g.setColour(palette::kElectricBlue.withAlpha(0.6f));
    g.drawRoundedRectangle(archPill, 4.0f, 0.8f);
    g.setColour(palette::kElectricBlue);
    g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
    g.drawText(core::kArchLabel, archPill.toNearestInt(), juce::Justification::centred);
}

void HeaderBar::resized()
{
    auto r = getLocalBounds().reduced(16, 12);
    bypassBtn_.setBounds(r.removeFromRight(94));
    r.removeFromRight(8);
    updateBtn_.setBounds(r.removeFromRight(92));
    r.removeFromRight(8);
    languageBox_.setBounds(r.removeFromRight(112));
    r.removeFromRight(8);
    presetBox_.setBounds(r.removeFromRight(158));
}

} // namespace yowell::ui
