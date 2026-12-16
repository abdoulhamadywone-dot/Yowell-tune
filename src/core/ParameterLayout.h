#pragma once

#include "ParameterIds.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <memory>
#include <vector>

namespace yowell::core
{

inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;

    // Global
    p.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{ params::kBypass, 1 }, "Bypass", false));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kInputGainDb, 1 }, "Input Gain",
        juce::NormalisableRange<float>(-24.0f, 24.0f, 0.1f), 0.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kOutputGainDb, 1 }, "Output Gain",
        juce::NormalisableRange<float>(-24.0f, 24.0f, 0.1f), 0.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kDryWetMix, 1 }, "Mix",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 100.0f));

    // Autotune (justesse & gamme) — Auto-Tune style controls, same law as KoraVox
    p.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{ params::kPitchEnable, 1 }, "Autotune On", true));
    p.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ params::kKeyRoot, 1 }, "Key",
        juce::StringArray{ "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 0));
    p.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ params::kScaleType, 1 }, "Scale",
        juce::StringArray{ "Chromatic", "Major", "Natural Minor", "Harmonic Minor", "Pentatonic Major", "Pentatonic Minor",
                           "Dorian", "Melodic Minor", "Phrygian", "Lydian", "Mixolydian", "Locrian", "Blues" }, 0));
    {
        juce::NormalisableRange<float> retune(0.0f, 400.0f, 0.5f);
        retune.setSkewForCentre(60.0f);
        p.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{ params::kRetuneSpeedMs, 1 }, "Retune Speed", retune, 15.0f));
    }
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kHumanize, 1 }, "Natural",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 15.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kCorrectionAmt, 1 }, "Correction",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 100.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kFlexTune, 1 }, "Flex-Tune",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 0.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kTuneVibrato, 1 }, "Vibrato",
        juce::NormalisableRange<float>(0.0f, 200.0f, 0.5f), 70.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kFormantShiftSt, 1 }, "Formant Shift",
        juce::NormalisableRange<float>(-6.0f, 6.0f, 0.05f), 0.0f));
    p.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{ params::kFormantPreserve, 1 }, "Formant Preserve", true));

    // Perfect Vocal (neural cleaner) & tone
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kAiCleanAmount, 1 }, "P.Neural Clean",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 25.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kAiWarmth, 1 }, "Vocal Warmth",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 15.0f));

    // Cristal
    p.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{ params::kCrystalOn, 1 }, "Crystal On", false));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kCrystalAmount, 1 }, "Crystal Sparkle",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 45.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kCrystalShimmer, 1 }, "Crystal Halo",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 30.0f));

    // Vocal Strip
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kHpfFreqHz, 1 }, "HPF",
        juce::NormalisableRange<float>(20.0f, 220.0f, 1.0f, 0.5f), 75.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kDeEsserThreshDb, 1 }, "De-Esser Thresh",
        juce::NormalisableRange<float>(-48.0f, 0.0f, 0.5f), -22.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kDeEsserAmount, 1 }, "De-Esser Amount",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 35.0f));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kEqLowDb, 1 }, "EQ Low",
        juce::NormalisableRange<float>(-12.0f, 12.0f, 0.1f), 0.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kEqMidDb, 1 }, "EQ Presence",
        juce::NormalisableRange<float>(-12.0f, 12.0f, 0.1f), 1.5f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kEqHighDb, 1 }, "EQ Air",
        juce::NormalisableRange<float>(-12.0f, 12.0f, 0.1f), 2.0f));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kCompThreshDb, 1 }, "Comp Thresh",
        juce::NormalisableRange<float>(-48.0f, 0.0f, 0.5f), -18.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kCompRatio, 1 }, "Comp Ratio",
        juce::NormalisableRange<float>(1.0f, 12.0f, 0.1f, 0.6f), 3.2f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kCompAttackMs, 1 }, "Comp Attack",
        juce::NormalisableRange<float>(1.0f, 60.0f, 0.5f, 0.5f), 10.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kCompReleaseMs, 1 }, "Comp Release",
        juce::NormalisableRange<float>(20.0f, 500.0f, 1.0f, 0.5f), 120.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kCompMakeupDb, 1 }, "Comp Makeup",
        juce::NormalisableRange<float>(0.0f, 18.0f, 0.1f), 2.0f));

    return { p.begin(), p.end() };
}

} // namespace yowell::core
