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
        "app_title", "app_subtitle", "slogan", "bypass", "active", "bypassed",
        "language_label", "preset_label", "preset_natural_studio", "preset_hard_modern",
        "preset_warm_rap", "preset_airy_pop", "preset_afro_melodic", "preset_clean_podcast",
        "section_pitch_scale", "pitch_enable",
        "key_root", "scale_type", "retune_speed", "humanize", "correction_amount",
        "section_formant_ai", "formant_shift", "formant_preserve", "ai_clean",
        "ai_warmth", "ai_mode_full", "ai_mode_lite", "section_vocal_strip",
        "hpf_freq", "deesser_thresh", "deesser_amount", "eq_low", "eq_mid",
        "eq_high", "comp_thresh", "comp_ratio", "comp_attack", "comp_release",
        "comp_makeup", "section_io_mix", "input_gain", "output_gain", "dry_wet_mix",
        "detected_note", "cents_label", "gain_reduction", "deesser_reduction",
        "cpu_load", "no_signal",
        "update_check", "update_checking", "update_available", "update_up_to_date",
        "update_error", "update_check_now", "update_auto_check", "update_download_install",
        "update_open_releases",
        "assistant_button",
        "assistant_listening",
        "assistant_applied",
        "assistant_not_enough",
        "assistant_undo",
        "assistant_cancel",
        "assistant_restart",
        "assistant_hint",
        "key_detect",
        "key_listening",
        "key_applied",
        "key_failed",
        "key_hint",
        "major_word",
        "minor_word",
        "voice_activity"
    }};

    bool loadedAny = false;
    for (int l = 0; l < static_cast<int>(Language::Count); ++l)
    {
        const auto lang = static_cast<Language>(l);
        const auto file = i18nDir.getChildFile(getLanguageCode(lang) + ".json");
        if (!file.existsAsFile())
            continue;

        const auto parsed = juce::JSON::parse(file);
        if (auto* obj = parsed.getDynamicObject())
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

    // 1. FRANÇAIS (Langue initiale principale)
    set(Language::French, TextKey::AppTitle,            "YO WELL");
    set(Language::French, TextKey::AppSubtitle,         "Studio vocal intelligent");
    set(Language::French, TextKey::Slogan,              "Your Voice. Your Identity. Your Sound.");
    set(Language::French, TextKey::Bypass,              "Bypass");
    set(Language::French, TextKey::Active,              "ACTIF");
    set(Language::French, TextKey::Bypassed,            "CONTOURNÉ");
    set(Language::French, TextKey::LanguageLabel,       "Langue");
    set(Language::French, TextKey::PresetLabel,         "Préréglage");
    set(Language::French, TextKey::PresetNaturalStudio, "Studio Naturel");
    set(Language::French, TextKey::PresetHardModern,    "Modern Rap / Hard");
    set(Language::French, TextKey::PresetWarmRap,       "Voix Chaude");
    set(Language::French, TextKey::PresetAiryPop,       "Pop Aérée");
    set(Language::French, TextKey::PresetAfroMelodic,   "Afro / Mélodique");
    set(Language::French, TextKey::PresetCleanPodcast,  "Podcast / Voix Claire");
    set(Language::French, TextKey::SectionPitchScale,   "Justesse & gamme");
    set(Language::French, TextKey::PitchEnable,         "Correction");
    set(Language::French, TextKey::KeyRoot,             "Tonalité");
    set(Language::French, TextKey::ScaleType,           "Gamme");
    set(Language::French, TextKey::RetuneSpeed,         "Vitesse");
    set(Language::French, TextKey::Humanize,            "Humaniser");
    set(Language::French, TextKey::CorrectionAmount,    "Intensité");
    set(Language::French, TextKey::SectionFormantAi,    "Formant & IA vocale");
    set(Language::French, TextKey::FormantShift,        "Formant");
    set(Language::French, TextKey::FormantPreserve,     "Préserver");
    set(Language::French, TextKey::AiClean,             "Nettoyage IA");
    set(Language::French, TextKey::AiWarmth,            "Chaleur");
    set(Language::French, TextKey::AiModeFull,          "IA neuronale");
    set(Language::French, TextKey::AiModeLite,          "IA neuronale");
    set(Language::French, TextKey::SectionVocalStrip,   "Chaîne vocale");
    set(Language::French, TextKey::HpfFreq,             "Coupe-Bas");
    set(Language::French, TextKey::DeEsserThresh,       "Seuil De-Ess");
    set(Language::French, TextKey::DeEsserAmount,       "De-Esser");
    set(Language::French, TextKey::EqLow,               "Graves");
    set(Language::French, TextKey::EqMid,               "Présence");
    set(Language::French, TextKey::EqHigh,              "Air");
    set(Language::French, TextKey::CompThresh,          "Seuil Comp");
    set(Language::French, TextKey::CompRatio,           "Ratio");
    set(Language::French, TextKey::CompAttack,          "Attaque");
    set(Language::French, TextKey::CompRelease,         "Relâche");
    set(Language::French, TextKey::CompMakeup,          "Gain Comp");
    set(Language::French, TextKey::SectionIoMix,        "Niveaux & mix");
    set(Language::French, TextKey::InputGain,           "Entrée");
    set(Language::French, TextKey::OutputGain,          "Sortie");
    set(Language::French, TextKey::DryWetMix,           "Mix");
    set(Language::French, TextKey::DetectedNote,        "Note");
    set(Language::French, TextKey::CentsLabel,          "Cents");
    set(Language::French, TextKey::GainReduction,       "Réd. Comp");
    set(Language::French, TextKey::DeEsserReduction,    "Réd. Sibil.");
    set(Language::French, TextKey::CpuLoad,             "CPU");
    set(Language::French, TextKey::NoSignal,            "--");
    set(Language::French, TextKey::UpdateCheck,         "MàJ");
    set(Language::French, TextKey::UpdateChecking,      "Vérif...");
    set(Language::French, TextKey::UpdateAvailable,     "MàJ");
    set(Language::French, TextKey::UpdateUpToDate,      "À jour");
    set(Language::French, TextKey::UpdateError,         "MàJ !");
    set(Language::French, TextKey::UpdateCheckNow,      "Vérifier les mises à jour");
    set(Language::French, TextKey::UpdateAutoCheck,     "MàJ auto au démarrage");
    set(Language::French, TextKey::UpdateDownloadInstall, "Télécharger et installer");
    set(Language::French, TextKey::UpdateOpenReleases,  "Ouvrir GitHub Releases");

    // 2. ENGLISH
    set(Language::English, TextKey::AppTitle,            "YO WELL");
    set(Language::English, TextKey::AppSubtitle,         "Smart vocal studio");
    set(Language::English, TextKey::Slogan,              "Your Voice. Your Identity. Your Sound.");
    set(Language::English, TextKey::Bypass,              "Bypass");
    set(Language::English, TextKey::Active,              "ACTIVE");
    set(Language::English, TextKey::Bypassed,            "BYPASSED");
    set(Language::English, TextKey::LanguageLabel,       "Language");
    set(Language::English, TextKey::PresetLabel,         "Preset");
    set(Language::English, TextKey::PresetNaturalStudio, "Natural Studio");
    set(Language::English, TextKey::PresetHardModern,    "Modern Rap / Hard");
    set(Language::English, TextKey::PresetWarmRap,       "Warm Vocal");
    set(Language::English, TextKey::PresetAiryPop,       "Airy Pop");
    set(Language::English, TextKey::PresetAfroMelodic,   "Afro / Melodic");
    set(Language::English, TextKey::PresetCleanPodcast,  "Podcast / Clean");
    set(Language::English, TextKey::SectionPitchScale,   "Pitch & scale");
    set(Language::English, TextKey::PitchEnable,         "Pitch Tune");
    set(Language::English, TextKey::KeyRoot,             "Key");
    set(Language::English, TextKey::ScaleType,           "Scale");
    set(Language::English, TextKey::RetuneSpeed,         "Retune");
    set(Language::English, TextKey::Humanize,            "Humanize");
    set(Language::English, TextKey::CorrectionAmount,    "Amount");
    set(Language::English, TextKey::SectionFormantAi,    "Formant & vocal AI");
    set(Language::English, TextKey::FormantShift,        "Formant");
    set(Language::English, TextKey::FormantPreserve,     "Preserve");
    set(Language::English, TextKey::AiClean,             "AI Clean");
    set(Language::English, TextKey::AiWarmth,            "Warmth");
    set(Language::English, TextKey::AiModeFull,          "Neural AI");
    set(Language::English, TextKey::AiModeLite,          "Neural AI");
    set(Language::English, TextKey::SectionVocalStrip,   "Vocal strip");
    set(Language::English, TextKey::HpfFreq,             "High-Pass");
    set(Language::English, TextKey::DeEsserThresh,       "De-Ess Thresh");
    set(Language::English, TextKey::DeEsserAmount,       "De-Esser");
    set(Language::English, TextKey::EqLow,               "Low");
    set(Language::English, TextKey::EqMid,               "Presence");
    set(Language::English, TextKey::EqHigh,              "Air");
    set(Language::English, TextKey::CompThresh,          "Threshold");
    set(Language::English, TextKey::CompRatio,           "Ratio");
    set(Language::English, TextKey::CompAttack,          "Attack");
    set(Language::English, TextKey::CompRelease,         "Release");
    set(Language::English, TextKey::CompMakeup,          "Makeup");
    set(Language::English, TextKey::SectionIoMix,        "Levels & mix");
    set(Language::English, TextKey::InputGain,           "Input");
    set(Language::English, TextKey::OutputGain,          "Output");
    set(Language::English, TextKey::DryWetMix,           "Mix");
    set(Language::English, TextKey::DetectedNote,        "Note");
    set(Language::English, TextKey::CentsLabel,          "Cents");
    set(Language::English, TextKey::GainReduction,       "Comp GR");
    set(Language::English, TextKey::DeEsserReduction,    "De-Ess GR");
    set(Language::English, TextKey::CpuLoad,             "CPU");
    set(Language::English, TextKey::NoSignal,            "--");
    set(Language::English, TextKey::UpdateCheck,         "Updates");
    set(Language::English, TextKey::UpdateChecking,      "Checking...");
    set(Language::English, TextKey::UpdateAvailable,     "Update");
    set(Language::English, TextKey::UpdateUpToDate,      "Up to date");
    set(Language::English, TextKey::UpdateError,         "Update !");
    set(Language::English, TextKey::UpdateCheckNow,      "Check for updates");
    set(Language::English, TextKey::UpdateAutoCheck,     "Auto-check on startup");
    set(Language::English, TextKey::UpdateDownloadInstall, "Download & install");
    set(Language::English, TextKey::UpdateOpenReleases,  "Open GitHub Releases");

    // 3. ARABIC (RTL supported)
    set(Language::Arabic, TextKey::AppTitle,            "YO WELL");
    set(Language::Arabic, TextKey::AppSubtitle,         "استوديو الصوت الاحترافي");
    set(Language::Arabic, TextKey::Slogan,              "Your Voice. Your Identity. Your Sound.");
    set(Language::Arabic, TextKey::Bypass,              "تجاوز");
    set(Language::Arabic, TextKey::Active,              "مفعّل");
    set(Language::Arabic, TextKey::Bypassed,            "متجاوز");
    set(Language::Arabic, TextKey::LanguageLabel,       "اللغة");
    set(Language::Arabic, TextKey::PresetLabel,         "إعداد مسبق");
    set(Language::Arabic, TextKey::PresetNaturalStudio, "استوديو طبيعي");
    set(Language::Arabic, TextKey::PresetHardModern,    "راب حديث / قوي");
    set(Language::Arabic, TextKey::PresetWarmRap,       "صوت دافئ");
    set(Language::Arabic, TextKey::PresetAiryPop,       "بوب نقي");
    set(Language::Arabic, TextKey::PresetAfroMelodic,   "أفرو / لحني");
    set(Language::Arabic, TextKey::PresetCleanPodcast,  "بودكاست / صوت صافي");
    set(Language::Arabic, TextKey::SectionPitchScale,   "تصحيح النغمة والسلم");
    set(Language::Arabic, TextKey::PitchEnable,         "التصحيح");
    set(Language::Arabic, TextKey::KeyRoot,             "المفتاح");
    set(Language::Arabic, TextKey::ScaleType,           "السلم");
    set(Language::Arabic, TextKey::RetuneSpeed,         "السرعة");
    set(Language::Arabic, TextKey::Humanize,            "أنسنة");
    set(Language::Arabic, TextKey::CorrectionAmount,    "الشدة");
    set(Language::Arabic, TextKey::SectionFormantAi,    "الفورمانت والذكاء الاصطناعي");
    set(Language::Arabic, TextKey::FormantShift,        "الفورمانت");
    set(Language::Arabic, TextKey::FormantPreserve,     "حفظ الطابع");
    set(Language::Arabic, TextKey::AiClean,             "تنظيف ذكي");
    set(Language::Arabic, TextKey::AiWarmth,            "دفء الصوت");
    set(Language::Arabic, TextKey::AiModeFull,          "ذكاء عصبي");
    set(Language::Arabic, TextKey::AiModeLite,          "ذكاء عصبي");
    set(Language::Arabic, TextKey::SectionVocalStrip,   "معالجة الصوت");
    set(Language::Arabic, TextKey::HpfFreq,             "قطع التردد المنخفض");
    set(Language::Arabic, TextKey::DeEsserThresh,       "عتبة الصفير");
    set(Language::Arabic, TextKey::DeEsserAmount,       "مخفف الصفير");
    set(Language::Arabic, TextKey::EqLow,               "جهير");
    set(Language::Arabic, TextKey::EqMid,               "حضور");
    set(Language::Arabic, TextKey::EqHigh,              "هواء");
    set(Language::Arabic, TextKey::CompThresh,          "عتبة الضغط");
    set(Language::Arabic, TextKey::CompRatio,           "النسبة");
    set(Language::Arabic, TextKey::CompAttack,          "الهجوم");
    set(Language::Arabic, TextKey::CompRelease,         "التحرير");
    set(Language::Arabic, TextKey::CompMakeup,          "تعويض الكسب");
    set(Language::Arabic, TextKey::SectionIoMix,        "المستويات والمزج");
    set(Language::Arabic, TextKey::InputGain,           "الدخل");
    set(Language::Arabic, TextKey::OutputGain,          "الخرج");
    set(Language::Arabic, TextKey::DryWetMix,           "المزج");
    set(Language::Arabic, TextKey::DetectedNote,        "النغمة");
    set(Language::Arabic, TextKey::CentsLabel,          "سنت");
    set(Language::Arabic, TextKey::GainReduction,       "خفض الضغط");
    set(Language::Arabic, TextKey::DeEsserReduction,    "خفض الصفير");
    set(Language::Arabic, TextKey::CpuLoad,             "المعالج");
    set(Language::Arabic, TextKey::NoSignal,            "--");
    set(Language::Arabic, TextKey::UpdateCheck,         "تحديث");
    set(Language::Arabic, TextKey::UpdateChecking,      "فحص...");
    set(Language::Arabic, TextKey::UpdateAvailable,     "تحديث");
    set(Language::Arabic, TextKey::UpdateUpToDate,      "محدّث");
    set(Language::Arabic, TextKey::UpdateError,         "تحديث !");
    set(Language::Arabic, TextKey::UpdateCheckNow,      "التحقق من التحديثات");
    set(Language::Arabic, TextKey::UpdateAutoCheck,     "فحص تلقائي عند التشغيل");
    set(Language::Arabic, TextKey::UpdateDownloadInstall, "تنزيل وتثبيت");
    set(Language::Arabic, TextKey::UpdateOpenReleases,  "فتح صفحة الإصدارات");

    // 4. PULAAR
    set(Language::Pulaar, TextKey::Active,              "INA GULLI");
    set(Language::Pulaar, TextKey::Bypassed,            "DARTINAA");
    set(Language::Pulaar, TextKey::PresetNaturalStudio, "Studio Tagoodi");
    set(Language::Pulaar, TextKey::PresetHardModern,    "Rap Keso / Tiiɗɗo");
    set(Language::Pulaar, TextKey::PresetWarmRap,       "Daande Wuliinde");
    set(Language::Pulaar, TextKey::PresetAiryPop,       "Pop Laaɓɗo");
    set(Language::Pulaar, TextKey::PresetAfroMelodic,   "Afro / Welnde");
    set(Language::Pulaar, TextKey::PresetCleanPodcast,  "Podcast / Laaɓal");
    set(Language::Pulaar, TextKey::SectionPitchScale,   "DAANDE & FONNDE");
    set(Language::Pulaar, TextKey::PitchEnable,         "Feewnugol");
    set(Language::Pulaar, TextKey::KeyRoot,             "Fonnde");
    set(Language::Pulaar, TextKey::ScaleType,           "Daande");
    set(Language::Pulaar, TextKey::RetuneSpeed,         "Yaawre");
    set(Language::Pulaar, TextKey::Humanize,            "Neɗɗaagu");
    set(Language::Pulaar, TextKey::CorrectionAmount,    "Semmbe");
    set(Language::Pulaar, TextKey::SectionFormantAi,    "MBAYDI & HAKKILLE");
    set(Language::Pulaar, TextKey::FormantShift,        "Mbaydi");
    set(Language::Pulaar, TextKey::FormantPreserve,     "Reende");
    set(Language::Pulaar, TextKey::AiClean,             "Laɓɓingol AI");
    set(Language::Pulaar, TextKey::AiWarmth,            "Nguleeki");
    set(Language::Pulaar, TextKey::SectionVocalStrip,   "MOƳƳINGOL DAANDE");
    set(Language::Pulaar, TextKey::SectionIoMix,        "TOLNO & JILLONDIGOL");
    set(Language::Pulaar, TextKey::InputGain,           "Naatgol");
    set(Language::Pulaar, TextKey::OutputGain,          "Yaltugol");
    set(Language::Pulaar, TextKey::DryWetMix,           "Jillo");
    set(Language::Pulaar, TextKey::DetectedNote,        "Daannde");

    // 5. SONINKÉ
    set(Language::Soninke, TextKey::Active,             "A WA SE");
    set(Language::Soninke, TextKey::Bypassed,           "A DARA");
    set(Language::Soninke, TextKey::PresetNaturalStudio, "Studio Nta");
    set(Language::Soninke, TextKey::PresetHardModern,   "Rap Kura / Kulle");
    set(Language::Soninke, TextKey::PresetWarmRap,      "Kanne Tontindi");
    set(Language::Soninke, TextKey::PresetAiryPop,      "Pop Selen");
    set(Language::Soninke, TextKey::PresetAfroMelodic,  "Afro / Helli");
    set(Language::Soninke, TextKey::PresetCleanPodcast, "Podcast / Selen");
    set(Language::Soninke, TextKey::SectionPitchScale,  "KANNE & KOORE");
    set(Language::Soninke, TextKey::PitchEnable,        "Tilannde");
    set(Language::Soninke, TextKey::KeyRoot,            "Koore");
    set(Language::Soninke, TextKey::ScaleType,          "Sigi");
    set(Language::Soninke, TextKey::RetuneSpeed,        "Taga");
    set(Language::Soninke, TextKey::Humanize,           "Adame");
    set(Language::Soninke, TextKey::CorrectionAmount,   "Sempere");
    set(Language::Soninke, TextKey::SectionFormantAi,   "KANNE SIGI & AI");
    set(Language::Soninke, TextKey::FormantShift,       "Sigi");
    set(Language::Soninke, TextKey::FormantPreserve,    "Marandi");
    set(Language::Soninke, TextKey::AiClean,            "Selennde AI");
    set(Language::Soninke, TextKey::AiWarmth,           "Wunne");
    set(Language::Soninke, TextKey::SectionVocalStrip,  "KANNE MOYINDE");
    set(Language::Soninke, TextKey::SectionIoMix,       "DAMME & KAFUNDE");
    set(Language::Soninke, TextKey::InputGain,          "Roonde");
    set(Language::Soninke, TextKey::OutputGain,         "Girende");
    set(Language::Soninke, TextKey::DryWetMix,          "Kafu");
    set(Language::Soninke, TextKey::DetectedNote,       "Kanne");

    // 6. WOLOF
    set(Language::Wolof, TextKey::Active,               "MU NGI DOX");
    set(Language::Wolof, TextKey::Bypassed,             "TAXAW NA");
    set(Language::Wolof, TextKey::PresetNaturalStudio,  "Studio Naturél");
    set(Language::Wolof, TextKey::PresetHardModern,     "Rap Bees / Dëgër");
    set(Language::Wolof, TextKey::PresetWarmRap,        "Baat bu Tàng");
    set(Language::Wolof, TextKey::PresetAiryPop,        "Pop bu Leer");
    set(Language::Wolof, TextKey::PresetAfroMelodic,    "Afro / Neex");
    set(Language::Wolof, TextKey::PresetCleanPodcast,   "Podcast / Leer");
    set(Language::Wolof, TextKey::SectionPitchScale,    "BAAT & GAMME");
    set(Language::Wolof, TextKey::PitchEnable,          "Jubbanti");
    set(Language::Wolof, TextKey::KeyRoot,              "Tonalité");
    set(Language::Wolof, TextKey::ScaleType,            "Gamme");
    set(Language::Wolof, TextKey::RetuneSpeed,          "Gaawaay");
    set(Language::Wolof, TextKey::Humanize,             "Nit-nit");
    set(Language::Wolof, TextKey::CorrectionAmount,     "Dëgëraay");
    set(Language::Wolof, TextKey::SectionFormantAi,     "MELOKAN & IA");
    set(Language::Wolof, TextKey::FormantShift,         "Melokan");
    set(Language::Wolof, TextKey::FormantPreserve,      "Sàmm");
    set(Language::Wolof, TextKey::AiClean,              "Setal IA");
    set(Language::Wolof, TextKey::AiWarmth,             "Tàngaay");
    set(Language::Wolof, TextKey::SectionVocalStrip,    "LEERAL BAAT");
    set(Language::Wolof, TextKey::SectionIoMix,         "NATT & BOOLE");
    set(Language::Wolof, TextKey::InputGain,            "Duggiit");
    set(Language::Wolof, TextKey::OutputGain,           "Génniit");
    set(Language::Wolof, TextKey::DryWetMix,            "Boole");
    set(Language::Wolof, TextKey::DetectedNote,         "Note");

    // 1.1: assistant, automatic key, neural AI
    set(Language::French, TextKey::AssistantButton, "Assistant IA");
    set(Language::French, TextKey::AssistantListening, "Écoute de la voix… {p} %");
    set(Language::French, TextKey::AssistantApplied, "Voix réglée par l'IA");
    set(Language::French, TextKey::AssistantNotEnough, "Pas assez de voix entendue");
    set(Language::French, TextKey::AssistantUndo, "Annuler les réglages de l'IA");
    set(Language::French, TextKey::AssistantCancel, "Arrêter l'écoute");
    set(Language::French, TextKey::AssistantRestart, "Relancer l'assistant");
    set(Language::French, TextKey::AssistantHint, "Lancez la lecture : l'assistant écoute la voix une douzaine de secondes, puis règle tout seul le niveau, le nettoyage IA, le coupe-bas, l'EQ, le de-esser, le compresseur et la tonalité.");
    set(Language::French, TextKey::KeyDetect, "Tonalité auto");
    set(Language::French, TextKey::KeyListening, "Chantez… {p} %");
    set(Language::French, TextKey::KeyApplied, "Trouvée : {k}");
    set(Language::French, TextKey::KeyFailed, "Pas trouvée, chantez plus longtemps");
    set(Language::French, TextKey::KeyHint, "Chantez ou lancez la lecture : YO WELL trouve la tonalité et la gamme du morceau et règle la correction.");
    set(Language::French, TextKey::MajorWord, "majeur");
    set(Language::French, TextKey::MinorWord, "mineur");
    set(Language::English, TextKey::AssistantButton, "AI Assistant");
    set(Language::English, TextKey::AssistantListening, "Listening to the voice… {p} %");
    set(Language::English, TextKey::AssistantApplied, "Voice set by the AI");
    set(Language::English, TextKey::AssistantNotEnough, "Not enough voice heard");
    set(Language::English, TextKey::AssistantUndo, "Undo the AI settings");
    set(Language::English, TextKey::AssistantCancel, "Stop listening");
    set(Language::English, TextKey::AssistantRestart, "Run the assistant again");
    set(Language::English, TextKey::AssistantHint, "Start playback: the assistant listens to the voice for about twelve seconds, then sets the level, AI cleaning, low cut, EQ, de-esser, compressor and key by itself.");
    set(Language::English, TextKey::KeyDetect, "Auto key");
    set(Language::English, TextKey::KeyListening, "Sing… {p} %");
    set(Language::English, TextKey::KeyApplied, "Found: {k}");
    set(Language::English, TextKey::KeyFailed, "Not found, sing a little longer");
    set(Language::English, TextKey::KeyHint, "Sing or start playback: YO WELL finds the key and scale of the song and sets the correction.");
    set(Language::English, TextKey::MajorWord, "major");
    set(Language::English, TextKey::MinorWord, "minor");
    set(Language::Arabic, TextKey::AssistantButton, "المساعد الذكي");
    set(Language::Arabic, TextKey::AssistantListening, "جارٍ الاستماع… {p}٪");
    set(Language::Arabic, TextKey::AssistantApplied, "تم ضبط الصوت");
    set(Language::Arabic, TextKey::AssistantNotEnough, "لم يُسمع صوت كافٍ");
    set(Language::Arabic, TextKey::AssistantUndo, "إلغاء ضبط الذكاء الاصطناعي");
    set(Language::Arabic, TextKey::AssistantCancel, "إيقاف الاستماع");
    set(Language::Arabic, TextKey::AssistantRestart, "إعادة تشغيل المساعد");
    set(Language::Arabic, TextKey::AssistantHint, "شغّل التسجيل: يستمع المساعد إلى الصوت نحو اثنتي عشرة ثانية ثم يضبط المستوى والتنظيف والفلتر والمعادل ومزيل الصفير والضاغط والنغمة تلقائياً.");
    set(Language::Arabic, TextKey::KeyDetect, "نغمة تلقائية");
    set(Language::Arabic, TextKey::KeyListening, "غنِّ… {p}٪");
    set(Language::Arabic, TextKey::KeyApplied, "النغمة: {k}");
    set(Language::Arabic, TextKey::KeyFailed, "لم تُحدد، غنِّ مدة أطول");
    set(Language::Arabic, TextKey::KeyHint, "غنِّ أو شغّل التسجيل: يجد YO WELL نغمة الأغنية وسلمها ويضبط التصحيح.");
    set(Language::Arabic, TextKey::MajorWord, "كبير");
    set(Language::Arabic, TextKey::MinorWord, "صغير");
    set(Language::French, TextKey::VoiceActivity, "Voix détectée par l'IA");
    set(Language::English, TextKey::VoiceActivity, "Voice detected by the AI");
    set(Language::Arabic, TextKey::VoiceActivity, "صوت يكتشفه الذكاء الاصطناعي");
}

} // namespace yowell::core
