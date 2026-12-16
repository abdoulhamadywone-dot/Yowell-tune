#include "ModuleCards.h"
#include "YoWellLookAndFeel.h"
#include "HardwareStyle.h"
#include "../core/ParameterIds.h"
#include "../dsp/DspConstants.h"
#include <cmath>

namespace yowell::ui
{

void LabeledKnob::init(juce::Component& parent,
                       juce::AudioProcessorValueTreeState& apvts,
                       const char* paramId,
                       core::TextKey key,
                       juce::Colour accent,
                       const juce::String& suffix,
                       bool silverPlate)
{
    titleKey = key;

    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 64, 15);
    slider.setColour(juce::Slider::rotarySliderFillColourId, accent);
    slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    slider.setColour(juce::Slider::textBoxTextColourId, silverPlate ? palette::kInk : palette::kTextPrimary);
    slider.getProperties().set("silver", silverPlate);
    slider.setRotaryParameters(juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    slider.setPopupDisplayEnabled(false, false, nullptr);
    slider.setTextValueSuffix(suffix);
    if (auto* param = apvts.getParameter(paramId))
        slider.setDoubleClickReturnValue(true, static_cast<double>(param->convertFrom0to1(param->getDefaultValue())));
    parent.addAndMakeVisible(slider);

    label.setJustificationType(juce::Justification::centred);
    label.setInterceptsMouseClicks(false, false);
    auto labelFont = juce::Font(juce::FontOptions(11.0f, juce::Font::bold));
    labelFont.setExtraKerningFactor(0.08f);
    label.setFont(labelFont);
    label.setColour(juce::Label::textColourId, silverPlate ? palette::kInk : palette::kGold);
    parent.addAndMakeVisible(label);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, paramId, slider);
    updateText();
}

void LabeledKnob::updateText()
{
    label.setText(hw::upper(core::Localization::instance().get(titleKey)), juce::dontSendNotification);
}

void LabeledKnob::layout(juce::Rectangle<int> area)
{
    // KoraVox layout: title right above the knob, value right below, the group centred
    constexpr int labelH = 16, valueH = 17;
    const int knob = juce::jlimit(28, 94, juce::jmin(area.getWidth() - 6, area.getHeight() - labelH - valueH));
    auto a = area.withSizeKeepingCentre(area.getWidth(), labelH + knob + valueH);
    label.setBounds(a.removeFromTop(labelH));
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, juce::jmin(area.getWidth(), 90), valueH - 2);
    slider.setBounds(a);
}

// ============================================================================
ModuleCardBase::ModuleCardBase(core::TextKey titleKey, juce::Colour accent, juce::Path icon, bool silverPlate)
    : titleKey_(titleKey), accent_(accent), icon_(std::move(icon)), silver_(silverPlate)
{
}

juce::Rectangle<int> ModuleCardBase::getContentArea() const
{
    return getLocalBounds().reduced(16, 12).withTrimmedTop(26);
}

void ModuleCardBase::paint(juce::Graphics& g)
{
    const auto plate = silver_ ? hw::Plate::Silver : hw::Plate::Black;
    const auto b = getLocalBounds().toFloat();
    hw::drawPlate(g, b, plate);
    hw::drawEngravedTitle(g, juce::Rectangle<float>(b.getX() + 20.0f, b.getY() + 8.0f, b.getWidth() - 40.0f, 20.0f),
                          core::Localization::instance().get(titleKey_), plate, core::Localization::instance().isRightToLeft());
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

    keyLabel_.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    keyLabel_.setColour(juce::Label::textColourId, palette::kGold);
    addAndMakeVisible(keyLabel_);

    scaleLabel_.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    scaleLabel_.setColour(juce::Label::textColourId, palette::kGold);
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

    keyBtn_.setColour(juce::TextButton::buttonOnColourId, palette::kElectricBlue);
    keyBtn_.onClick = [this]() { if (onKeyDetect) onKeyDetect(); };
    addAndMakeVisible(keyBtn_);

    retuneKnob_.init(*this, apvts, core::params::kRetuneSpeedMs, core::TextKey::RetuneSpeed, palette::kElectricBlue, " ms");
    humanizeKnob_.init(*this, apvts, core::params::kHumanize, core::TextKey::Humanize, palette::kElectricBlue, "%");
    amountKnob_.init(*this, apvts, core::params::kCorrectionAmt, core::TextKey::CorrectionAmount, palette::kElectricBlue, "%");

    refreshLocalizedText();
}

void PitchScaleCard::refreshLocalizedText()
{
    auto& loc = core::Localization::instance();
    enableBtn_.setButtonText(loc.get(core::TextKey::PitchEnable));
    keyBtn_.setTooltip(loc.get(core::TextKey::KeyHint));
    if (keyStatus_.isEmpty())
        keyBtn_.setButtonText(loc.get(core::TextKey::KeyDetect));
    keyLabel_.setText(hw::upper(loc.get(core::TextKey::KeyRoot)), juce::dontSendNotification);
    scaleLabel_.setText(hw::upper(loc.get(core::TextKey::ScaleType)), juce::dontSendNotification);
    retuneKnob_.updateText();
    humanizeKnob_.updateText();
    amountKnob_.updateText();
    repaint();
}

void PitchScaleCard::resized()
{
    auto r = getContentArea();
    auto top = r.removeFromTop(26);
    enableBtn_.setBounds(top.removeFromLeft(118));
    top.removeFromLeft(8);
    keyBtn_.setBounds(top);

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

void PitchScaleCard::setKeyStatus(const juce::String& text, bool active)
{
    keyStatus_ = text;
    const auto shown = text.isEmpty() ? core::Localization::instance().get(core::TextKey::KeyDetect) : text;
    if (keyBtn_.getButtonText() != shown)
        keyBtn_.setButtonText(shown);
    if (keyBtn_.getToggleState() != active)
        keyBtn_.setToggleState(active, juce::dontSendNotification);
    keyBtn_.setColour(juce::TextButton::textColourOffId, text.isEmpty() ? palette::kTextPrimary : palette::kGold);
}

// ============================================================================
FormantAiCard::FormantAiCard(juce::AudioProcessorValueTreeState& apvts)
    : ModuleCardBase(core::TextKey::SectionFormantAi,
                     palette::kAccentCyan,
                     YoWellLookAndFeel::createWaveSparkIcon(),
                     true)
{
    addAndMakeVisible(preserveBtn_);
    preserveAttach_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        apvts, core::params::kFormantPreserve, preserveBtn_);

    aiModeBadge_.setJustificationType(juce::Justification::centredRight);
    aiModeBadge_.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
    aiModeBadge_.setColour(juce::Label::textColourId, palette::kInk);
    addAndMakeVisible(aiModeBadge_);

    formantKnob_.init(*this, apvts, core::params::kFormantShiftSt, core::TextKey::FormantShift, palette::kAccentCyan, " st", true);
    aiCleanKnob_.init(*this, apvts, core::params::kAiCleanAmount, core::TextKey::AiClean, palette::kAccentCyan, "%", true);
    warmthKnob_.init(*this, apvts, core::params::kAiWarmth, core::TextKey::AiWarmth, palette::kAccentCyan, "%", true);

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

    vadArea_ = r.removeFromBottom(36);
    r.removeFromBottom(6);
    r.removeFromTop(4);
    const int knobW = r.getWidth() / 3;
    formantKnob_.layout(r.removeFromLeft(knobW));
    aiCleanKnob_.layout(r.removeFromLeft(knobW));
    warmthKnob_.layout(r);
}

void FormantAiCard::setVoiceActivity(float probability)
{
    const float v = juce::jlimit(0.0f, 1.0f, probability);
    const float smoothed = voiceActivity_ + (v - voiceActivity_) * 0.35f;
    if (std::abs(smoothed - voiceActivity_) > 0.002f)
    {
        voiceActivity_ = smoothed;
        repaint(vadArea_);
    }
}

void FormantAiCard::paint(juce::Graphics& g)
{
    ModuleCardBase::paint(g);
    if (vadArea_.isEmpty())
        return;
    auto a = vadArea_.toFloat();
    g.setColour(palette::kInk);
    g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    g.drawText(hw::upper(core::Localization::instance().get(core::TextKey::VoiceActivity)), a.removeFromTop(17.0f),
               juce::Justification::centredLeft, true);
    // LED ladder in a recessed slot
    auto slot = a.removeFromTop(14.0f);
    hw::drawDisplayWindow(g, slot, false);
    const auto leds = slot.reduced(4.0f, 3.5f);
    constexpr int kLeds = 20;
    const float w = leds.getWidth() / static_cast<float>(kLeds);
    for (int i = 0; i < kLeds; ++i)
    {
        const bool on = (static_cast<float>(i) + 0.5f) / static_cast<float>(kLeds) < voiceActivity_;
        const auto c = i < 14 ? juce::Colour(0xff8ee36a) : (i < 18 ? hw::col::kAmber : hw::col::kLampRed);
        g.setColour(on ? c : c.withAlpha(0.13f));
        g.fillRect(leds.getX() + w * static_cast<float>(i) + 1.0f, leds.getY(), w - 2.0f, leds.getHeight());
    }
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
}

void IoMixCard::resized()
{
    auto r = getContentArea();
    auto row1 = r.removeFromTop(r.getHeight() / 2);
    const int halfW = row1.getWidth() / 2;
    inputKnob_.layout(row1.removeFromLeft(halfW));
    outputKnob_.layout(row1);
    mixKnob_.layout(r);
}

} // namespace yowell::ui
