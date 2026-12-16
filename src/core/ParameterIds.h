#pragma once

namespace yowell::core::params
{

inline constexpr const char* kBypass          = "bypass";
inline constexpr const char* kInputGainDb     = "input_gain_db";
inline constexpr const char* kOutputGainDb    = "output_gain_db";
inline constexpr const char* kDryWetMix       = "dry_wet_mix";

// Pitch & Scale Correction
inline constexpr const char* kPitchEnable     = "pitch_enable";
inline constexpr const char* kKeyRoot         = "key_root";
inline constexpr const char* kScaleType       = "scale_type";
inline constexpr const char* kRetuneSpeedMs   = "retune_speed_ms";
inline constexpr const char* kHumanize        = "humanize";
inline constexpr const char* kCorrectionAmt   = "correction_amount";
inline constexpr const char* kFormantShiftSt  = "formant_shift_st";
inline constexpr const char* kFormantPreserve = "formant_preserve";
inline constexpr const char* kFlexTune        = "flex_tune";        // 1.2
inline constexpr const char* kTuneVibrato     = "tune_vibrato";     // 1.2

// Perfect Vocal (neural cleaner) — ids kept from 1.0 so saved projects still load
inline constexpr const char* kAiCleanAmount   = "ai_clean_amount";
inline constexpr const char* kAiWarmth        = "ai_warmth";

// Cristal (1.2)
inline constexpr const char* kCrystalOn       = "crystal_on";
inline constexpr const char* kCrystalAmount   = "crystal_amount";
inline constexpr const char* kCrystalShimmer  = "crystal_shimmer";

// Vocal Channel Strip
inline constexpr const char* kHpfFreqHz       = "hpf_freq_hz";
inline constexpr const char* kDeEsserThreshDb = "deesser_thresh_db";
inline constexpr const char* kDeEsserAmount   = "deesser_amount";
inline constexpr const char* kEqLowDb         = "eq_low_db";
inline constexpr const char* kEqMidDb         = "eq_mid_db";
inline constexpr const char* kEqHighDb        = "eq_high_db";
inline constexpr const char* kCompThreshDb    = "comp_thresh_db";
inline constexpr const char* kCompRatio       = "comp_ratio";
inline constexpr const char* kCompAttackMs    = "comp_attack_ms";
inline constexpr const char* kCompReleaseMs   = "comp_release_ms";
inline constexpr const char* kCompMakeupDb    = "comp_makeup_db";

} // namespace yowell::core::params
