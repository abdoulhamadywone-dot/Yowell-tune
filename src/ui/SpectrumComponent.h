#pragma once

#include "../core/BuildConfig.h"
#include "../dsp/SpectrumAnalyzer.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>

namespace yowell::ui
{

class SpectrumComponent : public juce::Component
{
public:
    SpectrumComponent();

    void update(dsp::SpectrumAnalyzer& analyzer, const core::PitchTelemetryFrame& telemetry);
    void paint(juce::Graphics& g) override;

private:
    std::array<float, dsp::SpectrumAnalyzer::kNumBins> magnitudesDb_{};
    core::PitchTelemetryFrame telemetry_{};
};

} // namespace yowell::ui
