#pragma once

#include <cstdint>
#include <cstddef>

namespace yowell::core
{

#if defined(YOWELL_ARCH_X86) && YOWELL_ARCH_X86
    inline constexpr bool kIsX86 = true;
    inline constexpr bool kIsX64 = false;
    inline constexpr const char* kArchLabel = "x86 LITE";
    inline constexpr int kSpectrumFftOrder = 10;   // 1024-pt FFT for low memory on 32-bit
    inline constexpr int kPitchHistoryCapacity = 256;
    inline constexpr int kMaxLookaheadSamples = 1024;
    inline constexpr int kLpcOrder = 12;
    inline constexpr int kAiFrameHop = 256;
#else
    inline constexpr bool kIsX86 = false;
    inline constexpr bool kIsX64 = true;
    inline constexpr const char* kArchLabel = "x64 PRO";
    inline constexpr int kSpectrumFftOrder = 11;   // 2048-pt FFT for high-res spectral view
    inline constexpr int kPitchHistoryCapacity = 512;
    inline constexpr int kMaxLookaheadSamples = 2048;
    inline constexpr int kLpcOrder = 16;
    inline constexpr int kAiFrameHop = 128;
#endif

inline constexpr int kSpectrumFftSize = 1 << kSpectrumFftOrder;
inline constexpr int kMaxSupportedChannels = 2;
inline constexpr int kMaxPitchWindowSamples = 4096;

struct PitchTelemetryFrame
{
    float inputHz = 0.0f;
    float targetHz = 0.0f;
    float correctedHz = 0.0f;
    float confidence = 0.0f;
    float centsError = 0.0f;
    float inputPeakDb = -96.0f;
    float outputPeakDb = -96.0f;
    float compGainReductionDb = 0.0f;
    float deEsserReductionDb = 0.0f;
    float cpuLoadPercent = 0.0f;
    int   detectedMidiNote = -1;
    bool  voiced = false;
};

} // namespace yowell::core
