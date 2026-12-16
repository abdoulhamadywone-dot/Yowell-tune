#include "HeaderBar.h"
#include "YoWellLookAndFeel.h"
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
    bypassBtn_.setColour(juce::TextButton::buttonOnColourId, palette::kDangerRed);
    bypassBtn_.setColour(juce::TextButton::textColourOffId, palette::kElectricBlue);
    bypassBtn_.setColour(juce::TextButton::textColourOnId, palette::kTextPrimary);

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
    assistantBtn_.setColour(juce::TextButton::textColourOffId, done ? palette::kAccentCyan : palette::kElectricBlue);
    assistantBtn_.setColour(juce::TextButton::textColourOnId, palette::kBgDeep);
}

void HeaderBar::paint(juce::Graphics& g)
{
    // KoraVox header: gold title, strings motif, dim subtitle (drawn over the window gradient)
    g.setColour(palette::kElectricBlue);
    g.setFont(juce::Font(juce::FontOptions(30.0f, juce::Font::bold)));
    g.drawText("YO WELL", 18, 6, 150, 34, juce::Justification::centredLeft);

    // sound-wave motif, same spirit as the kora strings of KoraVox
    for (int i = 0; i < 7; ++i)
    {
        const float h = 6.0f + 9.0f * std::abs(std::sin(0.9f * static_cast<float>(i) + 0.6f));
        const float x = 160.0f + 6.0f * static_cast<float>(i);
        g.setColour(palette::kElectricBlue.withAlpha(0.15f + 0.08f * static_cast<float>(i)));
        g.drawLine(x, 23.0f - h, x, 23.0f + h, 1.6f);
    }

    auto& loc = core::Localization::instance();
    g.setColour(palette::kTextSecondary);
    g.setFont(juce::Font(juce::FontOptions(12.5f)));
    const int subMaxW = (std::max)(160, assistantBtn_.getX() - 28);
    g.drawText(loc.get(core::TextKey::AppSubtitle) + "   v" YOWELL_VERSION_STR,
               20, 38, subMaxW, 18, juce::Justification::centredLeft, true);
}

void HeaderBar::resized()
{
    auto r = getLocalBounds().reduced(14, 14);
    r.setHeight(30);
    bypassBtn_.setBounds(r.removeFromRight(96));
    r.removeFromRight(8);
    updateBtn_.setBounds(r.removeFromRight(84));
    r.removeFromRight(8);
    languageBox_.setBounds(r.removeFromRight(108));
    r.removeFromRight(8);
    presetBox_.setBounds(r.removeFromRight(176));
    r.removeFromRight(8);
    assistantBtn_.setBounds(r.removeFromRight(juce::jmin(250, juce::jmax(150, r.getWidth() - 230))));
}

} // namespace yowell::ui
