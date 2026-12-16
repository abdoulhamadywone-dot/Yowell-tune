#include "PitchGraphComponent.h"
#include "YoWellLookAndFeel.h"
#include "../core/Localization.h"
#include "../dsp/DspConstants.h"
#include <cmath>

namespace yowell::ui
{

PitchGraphComponent::PitchGraphComponent()
{
    history_.fill({});
}

void PitchGraphComponent::pushTelemetry(const core::PitchTelemetryFrame& frame)
{
    history_[static_cast<std::size_t>(writeIdx_)] = frame;
    writeIdx_ = (writeIdx_ + 1) % core::kPitchHistoryCapacity;
    latest_ = frame;
    repaint();
}

void PitchGraphComponent::setScaleContext(int keyRoot, dsp::ScaleType scale, bool pitchEnabled)
{
    if (keyRoot_ != keyRoot || scale_ != scale || pitchEnabled_ != pitchEnabled)
    {
        keyRoot_ = keyRoot;
        scale_ = scale;
        pitchEnabled_ = pitchEnabled;
        repaint();
    }
}

void PitchGraphComponent::refreshLocalizedText()
{
    repaint();
}

juce::String PitchGraphComponent::midiToNoteName(int midiNote)
{
    if (midiNote < 0 || midiNote > 127)
        return "--";
    static const char* kNames[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const int pc = midiNote % 12;
    const int oct = (midiNote / 12) - 1;
    return juce::String(kNames[pc]) + juce::String(oct);
}

void PitchGraphComponent::paint(juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.setColour(palette::kPanelBg);
    g.fillRoundedRectangle(bounds, 10.0f);
    g.setColour(palette::kBorderSubtle);
    g.drawRoundedRectangle(bounds.reduced(0.5f), 10.0f, 1.0f);

    const auto graphArea = bounds.reduced(16.0f, 14.0f).withTrimmedLeft(24.0f).withTrimmedRight(138.0f);

    // Semitone grid covering vocal range (D2 MIDI 38 .. A#5 MIDI 82)
    constexpr float kMinMidi = 38.0f;
    constexpr float kMaxMidi = 82.0f;
    auto midiToY = [&](float midi) -> float
    {
        const float norm = dsp::clampf((midi - kMinMidi) / (kMaxMidi - kMinMidi), 0.0f, 1.0f);
        return graphArea.getBottom() - norm * graphArea.getHeight();
    };

    const auto& masks = dsp::getScaleMasks();
    const int scaleIdx = juce::jlimit(0, static_cast<int>(dsp::ScaleType::Count) - 1, static_cast<int>(scale_));
    const auto& scaleMask = masks[static_cast<std::size_t>(scaleIdx)];

    for (int m = 38; m <= 82; ++m)
    {
        const float y = midiToY(static_cast<float>(m));
        const int pc = ((m - keyRoot_) % 12 + 12) % 12;
        const bool inScale = pitchEnabled_ && scaleMask[static_cast<std::size_t>(pc)];
        const bool isOctaveC = (m % 12 == 0);
        const bool isRoot = (pc == 0);

        if (isOctaveC)
        {
            g.setColour(palette::kBorderSubtle.brighter(0.35f));
            g.drawHorizontalLine(static_cast<int>(y), graphArea.getX(), graphArea.getRight());
            g.setColour(palette::kTextSecondary);
            g.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::plain)));
            g.drawText("C" + juce::String((m / 12) - 1),
                       static_cast<int>(bounds.getX()) + 10, static_cast<int>(y) - 6, 24, 12,
                       juce::Justification::centredLeft);
        }
        else if (inScale && scale_ != dsp::ScaleType::Chromatic)
        {
            g.setColour(isRoot ? palette::kElectricBlue.withAlpha(0.28f)
                               : palette::kElectricBlue.withAlpha(0.11f));
            g.drawHorizontalLine(static_cast<int>(y), graphArea.getX(), graphArea.getRight());
        }
        else if (m % 2 == 0)
        {
            g.setColour(palette::kBorderSubtle.withAlpha(0.22f));
            g.drawHorizontalLine(static_cast<int>(y), graphArea.getX(), graphArea.getRight());
        }
    }

    // Draw raw pitch trace (soft gray) & corrected pitch trace (electric blue)
    juce::Path rawPath;
    juce::Path corrPath;
    bool rawOpen = false;
    bool corrOpen = false;

    const int nPts = core::kPitchHistoryCapacity;
    for (int i = 0; i < nPts; ++i)
    {
        const int idx = (writeIdx_ + i) % nPts;
        const auto& f = history_[static_cast<std::size_t>(idx)];
        const float x = graphArea.getX() + (static_cast<float>(i) / static_cast<float>(nPts - 1)) * graphArea.getWidth();

        if (f.voiced && f.inputHz > 40.0f)
        {
            const float yRaw = midiToY(dsp::hzToMidi(f.inputHz));
            if (!rawOpen)
            {
                rawPath.startNewSubPath(x, yRaw);
                rawOpen = true;
            }
            else
            {
                rawPath.lineTo(x, yRaw);
            }

            const float yCorr = midiToY(dsp::hzToMidi(f.correctedHz > 40.0f ? f.correctedHz : f.inputHz));
            if (!corrOpen)
            {
                corrPath.startNewSubPath(x, yCorr);
                corrOpen = true;
            }
            else
            {
                corrPath.lineTo(x, yCorr);
            }
        }
        else
        {
            rawOpen = false;
            corrOpen = false;
        }
    }

    g.setColour(palette::kTextSecondary.withAlpha(0.55f));
    g.strokePath(rawPath, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour(palette::kElectricBlue.withAlpha(0.22f));
    g.strokePath(corrPath, juce::PathStrokeType(5.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour(palette::kElectricBlue);
    g.strokePath(corrPath, juce::PathStrokeType(2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Right readout card: Detected Note + Cents Deviation Gauge
    const auto readout = bounds.reduced(14.0f).removeFromRight(122.0f);
    g.setColour(palette::kPanelElevated);
    g.fillRoundedRectangle(readout, 8.0f);
    g.setColour(palette::kBorderSubtle);
    g.drawRoundedRectangle(readout, 8.0f, 1.0f);

    auto& loc = core::Localization::instance();
    g.setColour(palette::kTextSecondary);
    g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::plain)));
    g.drawText(loc.get(core::TextKey::DetectedNote),
               readout.getX(), readout.getY() + 10.0f, readout.getWidth(), 16.0f, juce::Justification::centred);

    const juce::String noteStr = latest_.voiced ? midiToNoteName(latest_.detectedMidiNote)
                                                : loc.get(core::TextKey::NoSignal);
    g.setColour(latest_.voiced ? palette::kTextPrimary : palette::kTextSecondary);
    g.setFont(juce::Font(juce::FontOptions(34.0f, juce::Font::bold)));
    g.drawText(noteStr, readout.getX(), readout.getY() + 34.0f, readout.getWidth(), 42.0f, juce::Justification::centred);

    // Cents deviation bar
    const float barY = readout.getY() + 94.0f;
    const float barW = readout.getWidth() - 24.0f;
    const float barX = readout.getX() + 12.0f;
    g.setColour(palette::kBorderSubtle);
    g.fillRoundedRectangle(barX, barY, barW, 4.0f, 2.0f);

    if (latest_.voiced)
    {
        const float normCents = dsp::clampf(latest_.centsError / 50.0f, -1.0f, 1.0f);
        const float centerX = barX + barW * 0.5f;
        const float dotX = centerX + normCents * (barW * 0.45f);
        g.setColour(std::abs(latest_.centsError) < 12.0f ? palette::kAccentEmerald : palette::kElectricBlue);
        g.fillEllipse(dotX - 4.0f, barY - 2.0f, 8.0f, 8.0f);

        const int cInt = static_cast<int>(std::round(latest_.centsError));
        const juce::String centsTxt = (cInt > 0 ? "+" : "") + juce::String(cInt) + " c";
        g.setColour(palette::kTextSecondary);
        g.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::plain)));
        g.drawText(centsTxt, readout.getX(), barY + 12.0f, readout.getWidth(), 16.0f, juce::Justification::centred);
    }

    if (latest_.voiced && latest_.inputHz > 20.0f)
    {
        g.setColour(palette::kTextSecondary);
        g.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::plain)));
        g.drawText(juce::String(latest_.inputHz, 1) + " Hz",
                   readout.getX(), readout.getBottom() - 24.0f, readout.getWidth(), 16.0f, juce::Justification::centred);
    }
}

} // namespace yowell::ui
