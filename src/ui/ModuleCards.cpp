#include "ModuleCards.h"
#include "YoWellLookAndFeel.h"
#include "../core/ParameterIds.h"
#include "../dsp/DspConstants.h"

namespace yowell::ui
{

void LabeledKnob::init(juce::Component& parent,
                       juce::AudioProcessorValueTreeState& apvts,
                       const char* paramId,
                       core::TextKey key,
                       juce::Colour accent,
                       const juce::String& suffix)
{
    titleKey = key;

    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 56, 14);
    slider.setColour(juce::Slider::rotarySliderFillColourId, accent);
    slider.setTextValueSuffix(suffix);
    if (auto* param = apvts.getParameter(paramId))
        slider.setDoubleClickReturnValue(true, static_cast<double>(param->convertFrom0to1(param->getDefaultValue())));
    parent.addAndMakeVisible(slider);

    label.setJustificationType(juce::Justification::centred);
    label.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::plain)));
    label.setColour(juce::Label::textColourId, palette::kTextSecondary);
    parent.addAndMakeVisible(label);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, paramId, slider);
    updateText();
}

void LabeledKnob::updateText()
{
    label.setText(core::Localization::instance().get(titleKey), juce::dontSendNotification);
}

void LabeledKnob::layout(juce::Rectangle<int> area)
{
    label.setBounds(area.removeFromTop(14));
    slider.setBounds(area);
}

// ============================================================================
ModuleCardBase::ModuleCardBase(core::TextKey titleKey, juce::Colour accent, juce::Path icon)
    : titleKey_(titleKey), accent_(accent), icon_(std::move(icon))
{
}

juce::Rectangle<int> ModuleCardBase::getContentArea() const
{
    return getLocalBounds().reduced(12, 10).withTrimmedTop(26);
}

void ModuleCardBase::paint(juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour(palette::kPanelBg);
    g.fillRoundedRectangle(b, 10.0f);
    g.setColour(palette::kBorderSubtle);
    g.drawRoundedRectangle(b.reduced(0.5f), 10.0f, 1.0f);

    // Subtle top accent line
    g.setColour(accent_.withAlpha(0.75f));
    g.fillRoundedRectangle(14.0f, 1.0f, 36.0f, 2.5f, 1.2f);

    // Minimalist icon + module title
    if (!icon_.isEmpty())
    {
        juce::Path p = icon_;
        p.applyTransform(juce::AffineTransform::translation(14.0f, 11.0f));
        g.setColour(accent_);
        g.strokePath(p, juce::PathStrokeType(1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    g.setColour(palette::kTextPrimary);
    g.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::bold)));
    const auto titleJust = core::Localization::instance().isRightToLeft()
        ? juce::Justification::centredRight
        : juce::Justification::centredLeft;
    g.drawText(core::Localization::instance().get(titleKey_),
               36, 10, getWidth() - 48, 18, titleJust, true);
}

// ============================================================================
PitchScaleCard::PitchScaleCard(juce::AudioProcessorValueTreeState& apvts)
    : ModuleCardBase(core::TextKey::SectionPitchScale,
                     palette::kElectricBlue,
                     YoWellLookAndFeel::createTuningForkIcon())
{
    addAndMakeVisible(enableBtn_);
    enableAttach_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        apvts, core::params::kPitchEnable, enableBtn_);

    keyLabel_.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::plain)));
    keyLabel_.setColour(juce::Label::textColourId, palette::kTextSecondary);
    addAndMakeVisible(keyLabel_);

    scaleLabel_.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::plain)));
    scaleLabel_.setColour(juce::Label::textColourId, palette::kTextSecondary);
    addAndMakeVisible(scaleLabel_);

    const juce::StringArray keys{ "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    keyBox_.addItemList(keys, 1);
    addAndMakeVisible(keyBox_);
    keyAttach_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        apvts, core::params::kKeyRoot, keyBox_);

    const juce::StringArray scales{ "Chromatic", "Major", "Natural Minor", "Harmonic Minor", "Pentatonic Maj", "Pentatonic Min", "Dorian" };
    scaleBox_.addItemList(scales, 1);
    addAndMakeVisible(scaleBox_);
    scaleAttach_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        apvts, core::params::kScaleType, scaleBox_);

    retuneKnob_.init(*this, apvts, core::params::kRetuneSpeedMs, core::TextKey::RetuneSpeed, palette::kElectricBlue, " ms");
    humanizeKnob_.init(*this, apvts, core::params::kHumanize, core::TextKey::Humanize, palette::kElectricBlue, "%");
    amountKnob_.init(*this, apvts, core::params::kCorrectionAmt, core::TextKey::CorrectionAmount, palette::kElectricBlue, "%");

    refreshLocalizedText();
}

void PitchScaleCard::refreshLocalizedText()
{
    auto& loc = core::Localization::instance();
    enableBtn_.setButtonText(loc.get(core::TextKey::PitchEnable));
    keyLabel_.setText(loc.get(core::TextKey::KeyRoot), juce::dontSendNotification);
    scaleLabel_.setText(loc.get(core::TextKey::ScaleType), juce::dontSendNotification);
    retuneKnob_.updateText();
    humanizeKnob_.updateText();
    amountKnob_.updateText();
    repaint();
}

void PitchScaleCard::resized()
{
    auto r = getContentArea();
    auto top = r.removeFromTop(26);
    enableBtn_.setBounds(top.removeFromLeft(120));

    r.removeFromTop(8);
    auto combos = r.removeFromTop(42);
    auto leftC = combos.removeFromLeft(combos.getWidth() / 3);
    combos.removeFromLeft(8);
    keyLabel_.setBounds(leftC.removeFromTop(15));
    keyBox_.setBounds(leftC);
    scaleLabel_.setBounds(combos.removeFromTop(15));
    scaleBox_.setBounds(combos);

    r.removeFromTop(12);
    const int knobW = r.getWidth() / 3;
    retuneKnob_.layout(r.removeFromLeft(knobW));
    humanizeKnob_.layout(r.removeFromLeft(knobW));
    amountKnob_.layout(r);
}

// ============================================================================
FormantAiCard::FormantAiCard(juce::AudioProcessorValueTreeState& apvts)
    : ModuleCardBase(core::TextKey::SectionFormantAi,
                     palette::kAccentCyan,
                     YoWellLookAndFeel::createWaveSparkIcon())
{
    addAndMakeVisible(preserveBtn_);
    preserveAttach_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        apvts, core::params::kFormantPreserve, preserveBtn_);

    aiModeBadge_.setJustificationType(juce::Justification::centredRight);
    aiModeBadge_.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
    aiModeBadge_.setColour(juce::Label::textColourId, palette::kAccentCyan);
    addAndMakeVisible(aiModeBadge_);

    formantKnob_.init(*this, apvts, core::params::kFormantShiftSt, core::TextKey::FormantShift, palette::kAccentCyan, " st");
    aiCleanKnob_.init(*this, apvts, core::params::kAiCleanAmount, core::TextKey::AiClean, palette::kAccentCyan, "%");
    warmthKnob_.init(*this, apvts, core::params::kAiWarmth, core::TextKey::AiWarmth, palette::kAccentCyan, "%");

    refreshLocalizedText();
}

void FormantAiCard::refreshLocalizedText()
{
    auto& loc = core::Localization::instance();
    preserveBtn_.setButtonText(loc.get(core::TextKey::FormantPreserve));
    aiModeBadge_.setText(loc.get(core::kIsX86 ? core::TextKey::AiModeLite : core::TextKey::AiModeFull),
                         juce::dontSendNotification);
    formantKnob_.updateText();
    aiCleanKnob_.updateText();
    warmthKnob_.updateText();
    repaint();
}

void FormantAiCard::resized()
{
    auto r = getContentArea();
    auto top = r.removeFromTop(26);
    preserveBtn_.setBounds(top.removeFromLeft(110));
    aiModeBadge_.setBounds(top);

    r.removeFromTop(18);
    const int knobW = r.getWidth() / 3;
    formantKnob_.layout(r.removeFromLeft(knobW));
    aiCleanKnob_.layout(r.removeFromLeft(knobW));
    warmthKnob_.layout(r);
}

// ============================================================================
VocalStripCard::VocalStripCard(juce::AudioProcessorValueTreeState& apvts)
    : ModuleCardBase(core::TextKey::SectionVocalStrip,
                     palette::kAccentAmber,
                     YoWellLookAndFeel::createSlidersIcon())
{
    hpfKnob_.init(*this, apvts, core::params::kHpfFreqHz, core::TextKey::HpfFreq, palette::kAccentAmber, " Hz");
    deEsserThreshKnob_.init(*this, apvts, core::params::kDeEsserThreshDb, core::TextKey::DeEsserThresh, palette::kAccentAmber, " dB");
    deEsserKnob_.init(*this, apvts, core::params::kDeEsserAmount, core::TextKey::DeEsserAmount, palette::kAccentAmber, "%");
    eqLowKnob_.init(*this, apvts, core::params::kEqLowDb, core::TextKey::EqLow, palette::kAccentAmber, " dB");
    eqMidKnob_.init(*this, apvts, core::params::kEqMidDb, core::TextKey::EqMid, palette::kAccentAmber, " dB");
    eqHighKnob_.init(*this, apvts, core::params::kEqHighDb, core::TextKey::EqHigh, palette::kAccentAmber, " dB");
    compThreshKnob_.init(*this, apvts, core::params::kCompThreshDb, core::TextKey::CompThresh, palette::kAccentAmber, " dB");
    compRatioKnob_.init(*this, apvts, core::params::kCompRatio, core::TextKey::CompRatio, palette::kAccentAmber, ":1");
    compAttackKnob_.init(*this, apvts, core::params::kCompAttackMs, core::TextKey::CompAttack, palette::kAccentAmber, " ms");
    compReleaseKnob_.init(*this, apvts, core::params::kCompReleaseMs, core::TextKey::CompRelease, palette::kAccentAmber, " ms");
    compMakeupKnob_.init(*this, apvts, core::params::kCompMakeupDb, core::TextKey::CompMakeup, palette::kAccentAmber, " dB");
}

void VocalStripCard::refreshLocalizedText()
{
    hpfKnob_.updateText();
    deEsserThreshKnob_.updateText();
    deEsserKnob_.updateText();
    eqLowKnob_.updateText();
    eqMidKnob_.updateText();
    eqHighKnob_.updateText();
    compThreshKnob_.updateText();
    compRatioKnob_.updateText();
    compAttackKnob_.updateText();
    compReleaseKnob_.updateText();
    compMakeupKnob_.updateText();
    repaint();
}

void VocalStripCard::resized()
{
    auto r = getContentArea();
    const int rowH = r.getHeight() / 3;
    auto row1 = r.removeFromTop(rowH);
    auto row2 = r.removeFromTop(rowH);
    auto row3 = r;

    const int w1 = row1.getWidth() / 4;
    hpfKnob_.layout(row1.removeFromLeft(w1));
    deEsserThreshKnob_.layout(row1.removeFromLeft(w1));
    deEsserKnob_.layout(row1.removeFromLeft(w1));
    eqLowKnob_.layout(row1);

    const int w2 = row2.getWidth() / 4;
    eqMidKnob_.layout(row2.removeFromLeft(w2));
    eqHighKnob_.layout(row2.removeFromLeft(w2));
    compThreshKnob_.layout(row2.removeFromLeft(w2));
    compRatioKnob_.layout(row2);

    const int w3 = row3.getWidth() / 3;
    compAttackKnob_.layout(row3.removeFromLeft(w3));
    compReleaseKnob_.layout(row3.removeFromLeft(w3));
    compMakeupKnob_.layout(row3);
}

// ============================================================================
IoMixCard::IoMixCard(juce::AudioProcessorValueTreeState& apvts)
    : ModuleCardBase(core::TextKey::SectionIoMix,
                     palette::kAccentEmerald,
                     YoWellLookAndFeel::createMeterIcon())
{
    inputKnob_.init(*this, apvts, core::params::kInputGainDb, core::TextKey::InputGain, palette::kAccentEmerald, " dB");
    outputKnob_.init(*this, apvts, core::params::kOutputGainDb, core::TextKey::OutputGain, palette::kAccentEmerald, " dB");
    mixKnob_.init(*this, apvts, core::params::kDryWetMix, core::TextKey::DryWetMix, palette::kElectricBlue, "%");
}

void IoMixCard::refreshLocalizedText()
{
    inputKnob_.updateText();
    outputKnob_.updateText();
    mixKnob_.updateText();
    repaint();
}

void IoMixCard::updateLevels(float inputPeakDb, float outputPeakDb)
{
    inPeakDb_ = inPeakDb_ * 0.65f + inputPeakDb * 0.35f;
    outPeakDb_ = outPeakDb_ * 0.65f + outputPeakDb * 0.35f;
    repaint();
}

void IoMixCard::paint(juce::Graphics& g)
{
    ModuleCardBase::paint(g);

    const auto meterArea = getContentArea().removeFromBottom(32).toFloat();
    auto drawBar = [&](juce::Rectangle<float> r, float db, const juce::String& tag)
    {
        g.setColour(palette::kTextSecondary);
        g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::plain)));
        g.drawText(tag, r.removeFromLeft(28.0f), juce::Justification::centredLeft);

        g.setColour(palette::kPanelElevated);
        g.fillRoundedRectangle(r.reduced(0.0f, 3.0f), 3.0f);

        const float norm = dsp::clampf((db + 60.0f) / 60.0f, 0.0f, 1.0f);
        auto fill = r.reduced(0.0f, 3.0f);
        fill.setWidth(fill.getWidth() * norm);
        g.setColour(db > -1.0f ? palette::kDangerRed : palette::kAccentEmerald);
        g.fillRoundedRectangle(fill, 3.0f);
    };

    auto topBar = meterArea.withHeight(14.0f);
    auto botBar = meterArea.withTop(meterArea.getY() + 17.0f).withHeight(14.0f);
    drawBar(topBar, inPeakDb_, "IN");
    drawBar(botBar, outPeakDb_, "OUT");
}

void IoMixCard::resized()
{
    auto r = getContentArea();
    r.removeFromBottom(38);
    auto row1 = r.removeFromTop(r.getHeight() / 2);
    const int halfW = row1.getWidth() / 2;
    inputKnob_.layout(row1.removeFromLeft(halfW));
    outputKnob_.layout(row1);
    mixKnob_.layout(r);
}

} // namespace yowell::ui
