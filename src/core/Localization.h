#pragma once

#include <juce_core/juce_core.h>
#include <array>
#include <functional>
#include <vector>

namespace yowell::core
{

enum class Language : int
{
    French = 0,   // Initial primary language
    English,
    Arabic,       // RTL support flag ready
    Pulaar,
    Soninke,
    Wolof,
    Count
};

enum class TextKey : int
{
    AppTitle = 0,
    AppSubtitle,
    Slogan,
    Bypass,
    Active,
    Bypassed,
    LanguageLabel,
    PresetLabel,
    PresetNaturalStudio,
    PresetHardModern,
    PresetWarmRap,
    PresetAiryPop,
    PresetAfroMelodic,
    PresetCleanPodcast,
    SectionPitchScale,
    PitchEnable,
    KeyRoot,
    ScaleType,
    RetuneSpeed,
    Humanize,
    CorrectionAmount,
    SectionFormantAi,
    FormantShift,
    FormantPreserve,
    AiClean,
    AiWarmth,
    AiModeFull,
    AiModeLite,
    SectionVocalStrip,
    HpfFreq,
    DeEsserThresh,
    DeEsserAmount,
    EqLow,
    EqMid,
    EqHigh,
    CompThresh,
    CompRatio,
    CompAttack,
    CompRelease,
    CompMakeup,
    SectionIoMix,
    InputGain,
    OutputGain,
    DryWetMix,
    DetectedNote,
    CentsLabel,
    GainReduction,
    DeEsserReduction,
    CpuLoad,
    NoSignal,
    UpdateCheck,
    UpdateChecking,
    UpdateAvailable,
    UpdateUpToDate,
    UpdateError,
    UpdateCheckNow,
    UpdateAutoCheck,
    UpdateDownloadInstall,
    UpdateOpenReleases,
    AssistantButton,
    AssistantListening,
    AssistantApplied,
    AssistantNotEnough,
    AssistantUndo,
    AssistantCancel,
    AssistantRestart,
    AssistantHint,
    KeyDetect,
    KeyListening,
    KeyApplied,
    KeyFailed,
    KeyHint,
    MajorWord,
    MinorWord,
    VoiceActivity,
    Count
};

class Localization
{
public:
    static Localization& instance();

    void setLanguage(Language lang);
    Language getLanguage() const noexcept { return currentLang_; }

    bool isRightToLeft() const noexcept { return currentLang_ == Language::Arabic; }

    juce::String get(TextKey key) const;
    juce::String getLanguageDisplayName(Language lang) const;
    juce::String getLanguageCode(Language lang) const;

    // Optional external JSON override loader (e.g. assets/i18n/fr.json)
    bool loadOverridesFromDirectory(const juce::File& i18nDir);

    int addListener(std::function<void()> cb);
    void removeListener(int listenerId);

private:
    Localization();
    void initBuiltinStrings();

    Language currentLang_ = Language::French;
    std::array<std::array<juce::String, static_cast<int>(TextKey::Count)>,
               static_cast<int>(Language::Count)> table_{};
    struct ListenerEntry
    {
        int id = 0;
        std::function<void()> cb;
    };
    std::vector<ListenerEntry> listeners_;
    int nextListenerId_ = 1;
};

} // namespace yowell::core
