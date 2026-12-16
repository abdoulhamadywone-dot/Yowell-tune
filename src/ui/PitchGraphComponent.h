#pragma once

#include "../core/BuildConfig.h"
#include "../dsp/DspConstants.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>

namespace yowell::ui
{

class PitchGraphComponent : public juce::Component
{
public:
    PitchGraphComponent();

    void pushTelemetry(const core::PitchTelemetryFrame& frame);
    void setScaleContext(int keyRoot, dsp::ScaleType scale, bool pitchEnabled);
    void paint(juce::Graphics& g) override;
    void refreshLocalizedText();

private:
    static juce::String midiToNoteName(int midiNote);

    std::array<core::PitchTelemetryFrame, core::kPitchHistoryCapacity> history_{};
    int writeIdx_ = 0;
    core::PitchTelemetryFrame latest_{};
    int keyRoot_ = 0;
    dsp::ScaleType scale_ = dsp::ScaleType::Chromatic;
    bool pitchEnabled_ = true;
};

} // namespace yowell::ui
