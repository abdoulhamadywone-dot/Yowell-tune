#pragma once

#include <algorithm>
#include <array>
#include <cmath>

namespace yowell::dsp
{

inline constexpr float kPi = 3.14159265358979323846f;
inline constexpr float kTwoPi = 6.28318530717958647692f;

inline float hzToMidi(float hz) noexcept
{
    if (hz <= 1.0e-4f)
        return 0.0f;
    return 69.0f + 12.0f * std::log2(hz / 440.0f);
}

inline float midiToHz(float midi) noexcept
{
    return 440.0f * std::pow(2.0f, (midi - 69.0f) / 12.0f);
}

inline float dbToLinear(float db) noexcept
{
    return std::pow(10.0f, db * 0.05f);
}

inline float linearToDb(float lin) noexcept
{
    return 20.0f * std::log10((std::max)(lin, 1.0e-6f));
}

inline float clampf(float v, float lo, float hi) noexcept
{
    return (std::max)(lo, (std::min)(v, hi));
}

inline float fastTanh(float x) noexcept
{
    const float x2 = x * x;
    return clampf(x * (27.0f + x2) / (27.0f + 9.0f * x2), -1.0f, 1.0f);
}

enum class ScaleType : int
{
    Chromatic = 0,
    Major,
    NaturalMinor,
    HarmonicMinor,
    PentatonicMajor,
    PentatonicMinor,
    Dorian,
    MelodicMinor,       // appended in 1.2: saved projects keep their scale
    Phrygian,
    Lydian,
    Mixolydian,
    Locrian,
    Blues,
    Count
};

inline const std::array<std::array<bool, 12>, static_cast<int>(ScaleType::Count)>& getScaleMasks() noexcept
{
    static constexpr std::array<std::array<bool, 12>, static_cast<int>(ScaleType::Count)> kMasks = {{
        // Chromatic
        {{ true, true, true, true, true, true, true, true, true, true, true, true }},
        // Major (Ionian): 0, 2, 4, 5, 7, 9, 11
        {{ true, false, true, false, true, true, false, true, false, true, false, true }},
        // Natural Minor (Aeolian): 0, 2, 3, 5, 7, 8, 10
        {{ true, false, true, true, false, true, false, true, true, false, true, false }},
        // Harmonic Minor: 0, 2, 3, 5, 7, 8, 11
        {{ true, false, true, true, false, true, false, true, true, false, false, true }},
        // Pentatonic Major: 0, 2, 4, 7, 9
        {{ true, false, true, false, true, false, false, true, false, true, false, false }},
        // Pentatonic Minor: 0, 3, 5, 7, 10
        {{ true, false, false, true, false, true, false, true, false, false, true, false }},
        // Dorian: 0, 2, 3, 5, 7, 9, 10
        {{ true, false, true, true, false, true, false, true, false, true, true, false }},
        // Melodic Minor: 0, 2, 3, 5, 7, 9, 11
        {{ true, false, true, true, false, true, false, true, false, true, false, true }},
        // Phrygian: 0, 1, 3, 5, 7, 8, 10
        {{ true, true, false, true, false, true, false, true, true, false, true, false }},
        // Lydian: 0, 2, 4, 6, 7, 9, 11
        {{ true, false, true, false, true, false, true, true, false, true, false, true }},
        // Mixolydian: 0, 2, 4, 5, 7, 9, 10
        {{ true, false, true, false, true, true, false, true, false, true, true, false }},
        // Locrian: 0, 1, 3, 5, 6, 8, 10
        {{ true, true, false, true, false, true, true, false, true, false, true, false }},
        // Blues: 0, 3, 5, 6, 7, 10
        {{ true, false, false, true, false, true, true, true, false, false, true, false }}
    }};
    return kMasks;
}

} // namespace yowell::dsp
