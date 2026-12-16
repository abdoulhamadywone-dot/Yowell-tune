#include "Localization.h"

namespace yowell::core
{

Localization& Localization::instance()
{
    static Localization inst;
    return inst;
}

Localization::Localization()
{
    initBuiltinStrings();
}

void Localization::setLanguage(Language lang)
{
    const int idx = static_cast<int>(lang);
    if (idx < 0 || idx >= static_cast<int>(Language::Count))
        return;

    if (currentLang_ != lang)
    {
        currentLang_ = lang;
        const auto snapshot = listeners_;
        for (const auto& entry : snapshot)
        {
            if (entry.cb)
                entry.cb();
        }
    }
}

int Localization::addListener(std::function<void()> cb)
{
    const int id = nextListenerId_++;
    listeners_.push_back({ id, std::move(cb) });
    return id;
}

void Localization::removeListener(int listenerId)
{
    listeners_.erase(
        std::remove_if(listeners_.begin(), listeners_.end(),
                       [listenerId](const ListenerEntry& e) { return e.id == listenerId; }),
        listeners_.end());
}

juce::String Localization::get(TextKey key) const
{
    const int langIdx = static_cast<int>(currentLang_);
    const int keyIdx  = static_cast<int>(key);
    if (keyIdx < 0 || keyIdx >= static_cast<int>(TextKey::Count))
        return {};

    const auto& val = table_[static_cast<std::size_t>(langIdx)][static_cast<std::size_t>(keyIdx)];
    if (val.isNotEmpty())
        return val;

    // Fallback to French (initial primary language)
    return table_[static_cast<std::size_t>(Language::French)][static_cast<std::size_t>(keyIdx)];
}

juce::String Localization::noteName(int pitchClass) const
{
    static const char* solfege[] = { "Do", "Do#", "R\xc3\xa9", "Mib", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "Sib", "Si" };
    static const char* letters[] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "G#", "A", "Bb", "B" };
    static const char* arabic[]  = { "\xd8\xaf\xd9\x88", "\xd8\xaf\xd9\x88#", "\xd8\xb1\xd9\x8a", "\xd9\x85\xd9\x8a\xe2\x99\xad",
                                     "\xd9\x85\xd9\x8a", "\xd9\x81\xd8\xa7", "\xd9\x81\xd8\xa7#", "\xd8\xb5\xd9\x88\xd9\x84",
                                     "\xd8\xb5\xd9\x88\xd9\x84#", "\xd9\x84\xd8\xa7", "\xd8\xb3\xd9\x8a\xe2\x99\xad", "\xd8\xb3\xd9\x8a" };
    const int pc = ((pitchClass % 12) + 12) % 12;
    switch (currentLang_)
    {
        case Language::English: return letters[pc];
        case Language::Arabic:  return juce::String::fromUTF8(arabic[pc]);
        default:                return juce::String::fromUTF8(solfege[pc]);
    }
}

juce::String Localization::getLanguageDisplayName(Language lang) const
{
    switch (lang)
    {
        case Language::French:  return juce::String::fromUTF8("Français");
        case Language::English: return "English";
        case Language::Arabic:  return juce::String::fromUTF8("العربية");
        case Language::Pulaar:  return "Pulaar";
        case Language::Soninke: return juce::String::fromUTF8("Soninké");
        case Language::Wolof:   return "Wolof";
        default:                return "Français";
    }
}

juce::String Localization::getLanguageCode(Language lang) const
{
    switch (lang)
    {
        case Language::French:  return "fr";
        case Language::English: return "en";
        case Language::Arabic:  return "ar";
        case Language::Pulaar:  return "ff";
        case Language::Soninke: return "snk";
        case Language::Wolof:   return "wo";
        default:                return "fr";
    }
}

bool Localization::loadOverridesFromDirectory(const juce::File& i18nDir)
{
    if (!i18nDir.isDirectory())
        return false;

    static const std::array<const char*, static_cast<int>(TextKey::Count)> kJsonKeys = {{
#include "LocalizationJsonKeys.inc"
    }};

    bool loadedAny = false;
    for (int l = 0; l < static_cast<int>(Language::Count); ++l)
    {
        const auto lang = static_cast<Language>(l);
        const auto file = i18nDir.getChildFile(getLanguageCode(lang) + ".json");
        if (!file.existsAsFile())
            continue;

        const auto parsed = juce::JSON::parse(file);
        auto* obj = parsed.getDynamicObject();
        if (obj != nullptr && static_cast<int>(obj->getProperty("_format")) < 2)
            obj = nullptr; // written for an older version: ignore it, the built-in strings are newer
        if (obj != nullptr)
        {
            for (int k = 0; k < static_cast<int>(TextKey::Count); ++k)
            {
                const auto v = obj->getProperty(kJsonKeys[static_cast<std::size_t>(k)]);
                if (v.isString())
                {
                    table_[static_cast<std::size_t>(l)][static_cast<std::size_t>(k)] = v.toString();
                    loadedAny = true;
                }
            }
        }
    }
    return loadedAny;
}

void Localization::initBuiltinStrings()
{
    auto set = [&](Language lang, TextKey k, const char* utf8)
    {
        table_[static_cast<std::size_t>(lang)][static_cast<std::size_t>(k)] = juce::String::fromUTF8(utf8);
    };
#include "LocalizationStrings.inc"
}

} // namespace yowell::core
