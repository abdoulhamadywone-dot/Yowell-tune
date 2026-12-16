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
#include "LocalizationKeys.inc"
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
    // Note name of a pitch class (0 = C) in the current language: Do Ré Mi... (C D E in English).
    juce::String noteName(int pitchClass) const;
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
