#include "SpectrumComponent.h"
#include "YoWellLookAndFeel.h"
#include "HardwareStyle.h"
#include "../core/Localization.h"
#include "../dsp/DspConstants.h"
#include <cmath>

namespace yowell::ui
{

SpectrumComponent::SpectrumComponent()
{
    magnitudesDb_.fill(-90.0f);
}

void SpectrumComponent::update(dsp::SpectrumAnalyzer& analyzer, const core::PitchTelemetryFrame& telemetry)
{
    analyzer.pullSpectrum(magnitudesDb_);
    telemetry_ = telemetry;
    repaint();
}

void SpectrumComponent::paint(juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    hw::drawScreen(g, bounds);

    const auto specArea = bounds.reduced(14.0f).withTrimmedBottom(42.0f);

    // Draw logarithmic vocal spectrum curve (60 Hz .. 16 kHz)
    juce::Path curve;
    juce::Path fill;
    constexpr int kPoints = 64;
    const int numBins = dsp::SpectrumAnalyzer::kNumBins;

    for (int i = 0; i < kPoints; ++i)
    {
        const float normX = static_cast<float>(i) / static_cast<float>(kPoints - 1);
        const float binNorm = std::pow(normX, 2.2f);
        const int bin = static_cast<int>(dsp::clampf(binNorm * static_cast<float>(numBins - 2) + 1.0f,
                                                     1.0f, static_cast<float>(numBins - 1)));
        const float db = magnitudesDb_[static_cast<std::size_t>(bin)];
        const float normY = dsp::clampf((db + 85.0f) / 85.0f, 0.0f, 1.0f);

        const float px = specArea.getX() + normX * specArea.getWidth();
        const float py = specArea.getBottom() - normY * specArea.getHeight();

        if (i == 0)
        {
            curve.startNewSubPath(px, py);
            fill.startNewSubPath(px, specArea.getBottom());
            fill.lineTo(px, py);
        }
        else
        {
            curve.lineTo(px, py);
            fill.lineTo(px, py);
        }
    }
    fill.lineTo(specArea.getRight(), specArea.getBottom());
    fill.closeSubPath();

    juce::ColourGradient grad(palette::kElectricBlue.withAlpha(0.24f), specArea.getX(), specArea.getY(),
                              palette::kElectricBlue.withAlpha(0.01f), specArea.getX(), specArea.getBottom(), false);
    g.setGradientFill(grad);
    g.fillPath(fill);

    g.setColour(palette::kElectricBlue.withAlpha(0.9f));
    g.strokePath(curve, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Bottom clean telemetry badges: Comp GR, De-Ess GR, CPU
    auto& loc = core::Localization::instance();
    const auto footer = bounds.reduced(12.0f).removeFromBottom(40.0f);
    g.setColour(palette::kPanelElevated);
    g.fillRoundedRectangle(footer, 5.0f);

    // three short lines: compressor and de-esser gain reduction, CPU
    auto f = footer.reduced(7.0f, 3.0f);
    const float lh = f.getHeight() / 3.0f;
    g.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
    auto line = [&](juce::Colour c, const juce::String& name, const juce::String& value)
    {
        auto r = f.removeFromTop(lh);
        g.setColour(c);
        g.drawText(name, r, juce::Justification::centredLeft, true);
        g.drawText(value, r, juce::Justification::centredRight, false);
    };
    line(palette::kAccentAmber, loc.get(core::TextKey::GainReduction), "-" + juce::String(telemetry_.compGainReductionDb, 1) + " dB");
    line(palette::kAccentCyan, loc.get(core::TextKey::DeEsserReduction), "-" + juce::String(telemetry_.deEsserReductionDb, 1) + " dB");
    line(palette::kTextSecondary, loc.get(core::TextKey::CpuLoad), juce::String(telemetry_.cpuLoadPercent, 1) + " %");
}

} // namespace yowell::ui
