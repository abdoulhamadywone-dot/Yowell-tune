#include "ModuleCards.h"
#include "YoWellLookAndFeel.h"
#include "HardwareStyle.h"
#include "../core/ParameterIds.h"
#include "../dsp/DspConstants.h"
#include <cmath>

namespace yowell::ui
{

namespace
{
juce::Font labelFont(float h)
{
    auto f = juce::Font(juce::FontOptions(h, juce::Font::bold));
    f.setExtraKerningFactor(0.06f);
    return f;
}

void setParamValue(juce::AudioProcessorValueTreeState& apvts, const char* id, float plain)
{
    if (auto* p = apvts.getParameter(id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->convertTo0to1(plain));
        p->endChangeGesture();
    }
}

float paramValue(juce::AudioProcessorValueTreeState& apvts, const char* id)
{
    auto* v = apvts.getRawParameterValue(id);
    return v != nullptr ? v->load(std::memory_order_relaxed) : 0.0f;
}
} // namespace

// ============================================================================
void LabeledKnob::init(juce::Component& parent,
                       juce::AudioProcessorValueTreeState& apvts,
                       const char* paramId,
                       core::TextKey key,
                       juce::Colour accent,
                       const juce::String& suffix,
                       bool silverPlate,
                       core::TextKey hint)
{
    titleKey = key;
    hintKey = hint;

    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 64, 14);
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
    label.setFont(labelFont(10.0f));
    label.setMinimumHorizontalScale(0.55f);
    label.setBorderSize({ 0, 0, 0, 0 });
    label.setColour(juce::Label::textColourId, silverPlate ? palette::kInk : palette::kGold);
    parent.addAndMakeVisible(label);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, paramId, slider);
    updateText();
}

void LabeledKnob::applyLabelScale()
{
    // a two-word title in a tall label wraps on two lines; a single word is squeezed a little
    const bool twoWords = label.getText().trim().containsChar(' ');
    label.setMinimumHorizontalScale(tallLabel && twoWords ? 0.92f : 0.55f);
}

void LabeledKnob::updateText()
{
    auto& loc = core::Localization::instance();
    label.setText(hw::upper(loc.get(titleKey)), juce::dontSendNotification);
    applyLabelScale();
    if (hintKey != core::TextKey::Count)
        slider.setTooltip(loc.get(hintKey));
}

void LabeledKnob::layout(juce::Rectangle<int> area, int labelH)
{
    // title right above the knob, value right below, the group centred
    constexpr int valueH = 15;
    const int knob = juce::jlimit(24, 120, juce::jmin(area.getWidth() - 4, area.getHeight() - labelH - valueH));
    auto a = area.withSizeKeepingCentre(area.getWidth(), labelH + knob + valueH);
    label.setBounds(a.removeFromTop(labelH).reduced(2, 0)); // never touch the neighbour's title
    tallLabel = labelH > 16;
    applyLabelScale();
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, juce::jmin(area.getWidth() + 4, 90), valueH - 1);
    slider.setBounds(a);
}

// ============================================================================
void DetachButton::paintButton(juce::Graphics& g, bool over, bool down)
{
    auto b = getLocalBounds().toFloat().reduced(2.0f);
    const auto c = (over || down) ? hw::col::kAmber : hw::col::kGold.withAlpha(0.75f);
    g.setColour(c);
    // a window frame with an arrow leaving it (detach) or entering it (dock back)
    const auto box = b.withTrimmedTop(b.getHeight() * 0.28f).withTrimmedRight(b.getWidth() * 0.28f);
    g.drawRoundedRectangle(box, 1.5f, 1.4f);
    juce::Path arrow;
    const juce::Point<float> inner(box.getCentreX(), box.getCentreY());
    const juce::Point<float> outer(b.getRight() - 1.0f, b.getY() + 1.0f);
    const auto from = detached_ ? outer : inner;
    const auto to = detached_ ? inner : outer;
    arrow.addArrow({ from, to }, 1.4f, 5.0f, 4.5f);
    g.fillPath(arrow);
}

// ============================================================================
ModuleCardBase::ModuleCardBase(core::TextKey titleKey, juce::Colour accent, bool silverPlate)
    : titleKey_(titleKey), accent_(accent), silver_(silverPlate)
{
    detachBtn_.onClick = [this]() { if (onDetachClicked) onDetachClicked(); };
    detachBtn_.setTooltip(core::Localization::instance().get(core::TextKey::DetachHint));
    addAndMakeVisible(detachBtn_);
}

void ModuleCardBase::resized()
{
    const bool rtl = core::Localization::instance().isRightToLeft();
    const auto b = getLocalBounds();
    const int x = rtl ? b.getX() + 8 : b.getRight() - 26;
    detachBtn_.setBounds(x, b.getY() + 5, 18, 18);
    layoutContent(b.reduced(12, 8).withTrimmedTop(22));
}

void ModuleCardBase::refreshCardText()
{
    detachBtn_.setTooltip(core::Localization::instance().get(core::TextKey::DetachHint));
    refreshContentText();
    resized();
    repaint();
}

void ModuleCardBase::paint(juce::Graphics& g)
{
    const auto plate = silver_ ? hw::Plate::Silver : hw::Plate::Black;
    const auto b = getLocalBounds().toFloat();
    hw::drawPlate(g, b, plate);
    const bool rtl = core::Localization::instance().isRightToLeft();
    hw::drawEngravedTitle(g, juce::Rectangle<float>(b.getX() + (rtl ? 32.0f : 14.0f), b.getY() + 5.0f, b.getWidth() - 46.0f, 18.0f),
                          getTitle(), plate, rtl);
}

// ============================================================================
PitchScaleCard::PitchScaleCard(juce::AudioProcessorValueTreeState& apvts)
    : ModuleCardBase(core::TextKey::SectionPitchScale, palette::kElectricBlue),
      apvts_(apvts)
{
    // AUTOTUNE on / off: off = the voice is only mixed (rap, spoken word...)
    enableBtn_.setClickingTogglesState(true);
    enableBtn_.setColour(juce::TextButton::textColourOnId, juce::Colour(0xff2a1a00));
    enableBtn_.setColour(juce::TextButton::textColourOffId, palette::kTextPrimary.withAlpha(0.6f));
    addAndMakeVisible(enableBtn_);
    enableAttach_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        apvts, core::params::kPitchEnable, enableBtn_);

    for (auto* l : { &keyLabel_, &scaleLabel_, &styleLabel_ })
    {
        l->setFont(labelFont(10.0f));
        l->setColour(juce::Label::textColourId, palette::kGold);
        l->setBorderSize({ 0, 1, 0, 1 });
        l->setMinimumHorizontalScale(0.6f);
        addAndMakeVisible(*l);
    }

    for (int i = 0; i < 12; ++i)
        keyBox_.addItem(juce::String(i), i + 1);
    addAndMakeVisible(keyBox_);
    keyAttach_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        apvts, core::params::kKeyRoot, keyBox_);

    for (int i = 0; i < static_cast<int>(dsp::ScaleType::Count); ++i)
        scaleBox_.addItem(juce::String(i), i + 1);
    addAndMakeVisible(scaleBox_);
    scaleAttach_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        apvts, core::params::kScaleType, scaleBox_);

    keyBtn_.setColour(juce::TextButton::buttonOnColourId, palette::kElectricBlue);
    keyBtn_.onClick = [this]() { if (onKeyDetect) onKeyDetect(); };
    addAndMakeVisible(keyBtn_);

    for (int i = 0; i < 3; ++i)
    {
        styleBtn_[static_cast<size_t>(i)].setColour(juce::TextButton::textColourOnId, juce::Colour(0xff2a1a00));
        styleBtn_[static_cast<size_t>(i)].onClick = [this, i]() { applyStyle(i); };
        addAndMakeVisible(styleBtn_[static_cast<size_t>(i)]);
    }

    const auto a = palette::kElectricBlue;
    retuneKnob_.init(*this, apvts, core::params::kRetuneSpeedMs, core::TextKey::RetuneSpeed, a, " ms", false, core::TextKey::RetuneHint);
    humanizeKnob_.init(*this, apvts, core::params::kHumanize, core::TextKey::Humanize, a, "%", false, core::TextKey::HumanizeHint);
    flexKnob_.init(*this, apvts, core::params::kFlexTune, core::TextKey::FlexTune, a, "%", false, core::TextKey::FlexHint);
    vibratoKnob_.init(*this, apvts, core::params::kTuneVibrato, core::TextKey::Vibrato, a, "%", false, core::TextKey::VibratoHint);
    amountKnob_.init(*this, apvts, core::params::kCorrectionAmt, core::TextKey::CorrectionAmount, a, "%", false, core::TextKey::AmountHint);

    refreshContentText();
}

void PitchScaleCard::applyStyle(int style)
{
    //                       speed  human  flex  vibrato
    static const float kStyles[3][4] = { { 45.0f, 45.0f, 20.0f, 100.0f },   // natural
                                         { 15.0f, 15.0f,  0.0f,  70.0f },   // modern (RnB, afro)
                                         {  0.0f,  0.0f,  0.0f,   0.0f } }; // robot (hard tune)
    const auto& s = kStyles[juce::jlimit(0, 2, style)];
    setParamValue(apvts_, core::params::kPitchEnable, 1.0f);
    setParamValue(apvts_, core::params::kCorrectionAmt, 100.0f);
    setParamValue(apvts_, core::params::kRetuneSpeedMs, s[0]);
    setParamValue(apvts_, core::params::kHumanize, s[1]);
    setParamValue(apvts_, core::params::kFlexTune, s[2]);
    setParamValue(apvts_, core::params::kTuneVibrato, s[3]);
    refreshStyleLights();
}

void PitchScaleCard::refreshStyleLights()
{
    static const float kStyles[3][4] = { { 45.0f, 45.0f, 20.0f, 100.0f }, { 15.0f, 15.0f, 0.0f, 70.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } };
    const float v[4] = { paramValue(apvts_, core::params::kRetuneSpeedMs), paramValue(apvts_, core::params::kHumanize),
                         paramValue(apvts_, core::params::kFlexTune), paramValue(apvts_, core::params::kTuneVibrato) };
    const bool on = paramValue(apvts_, core::params::kPitchEnable) >= 0.5f;
    for (int i = 0; i < 3; ++i)
    {
        bool match = on;
        for (int k = 0; k < 4 && match; ++k)
            match = std::abs(v[k] - kStyles[i][k]) < 1.0f;
        auto& b = styleBtn_[static_cast<size_t>(i)];
        if (b.getToggleState() != match)
            b.setToggleState(match, juce::dontSendNotification);
    }
}

void PitchScaleCard::refreshContentText()
{
    auto& loc = core::Localization::instance();
    enableBtn_.setButtonText(loc.get(core::TextKey::PitchEnable));
    enableBtn_.setTooltip(loc.get(core::TextKey::AutotuneHint));
    keyBtn_.setTooltip(loc.get(core::TextKey::KeyHint));
    if (keyStatus_.isEmpty())
        keyBtn_.setButtonText(loc.get(core::TextKey::KeyDetect));
    keyLabel_.setText(hw::upper(loc.get(core::TextKey::KeyRoot)), juce::dontSendNotification);
    scaleLabel_.setText(hw::upper(loc.get(core::TextKey::ScaleType)), juce::dontSendNotification);
    styleLabel_.setText(hw::upper(loc.get(core::TextKey::StyleLabel)), juce::dontSendNotification);

    // (the selection is read before renaming: a combo box only knows its selection by its text)
    const int keySel = keyBox_.getSelectedItemIndex();
    const int scaleSel = scaleBox_.getSelectedItemIndex();
    for (int i = 0; i < 12; ++i)
        keyBox_.changeItemText(i + 1, loc.noteName(i));

    static const core::TextKey kScaleKeys[] = {
        core::TextKey::ScaleChromatic, core::TextKey::ScaleMajor, core::TextKey::ScaleNaturalMinor,
        core::TextKey::ScaleHarmonicMinor, core::TextKey::ScalePentaMajor, core::TextKey::ScalePentaMinor,
        core::TextKey::ScaleDorian, core::TextKey::ScaleMelodicMinor, core::TextKey::ScalePhrygian,
        core::TextKey::ScaleLydian, core::TextKey::ScaleMixolydian, core::TextKey::ScaleLocrian, core::TextKey::ScaleBlues };
    static_assert(sizeof(kScaleKeys) / sizeof(kScaleKeys[0]) == static_cast<size_t>(dsp::ScaleType::Count), "one name per scale");
    for (int i = 0; i < static_cast<int>(dsp::ScaleType::Count); ++i)
        scaleBox_.changeItemText(i + 1, loc.get(kScaleKeys[i]));
    // refresh the text shown in the closed boxes
    if (keySel >= 0)
        keyBox_.setSelectedItemIndex(keySel, juce::dontSendNotification);
    if (scaleSel >= 0)
        scaleBox_.setSelectedItemIndex(scaleSel, juce::dontSendNotification);
    keyBox_.setTooltip(loc.get(core::TextKey::KeyRoot));
    scaleBox_.setTooltip(loc.get(core::TextKey::ScaleType));

    const core::TextKey styles[] = { core::TextKey::StyleNatural, core::TextKey::StyleModern, core::TextKey::StyleRobot };
    for (int i = 0; i < 3; ++i)
    {
        styleBtn_[static_cast<size_t>(i)].setButtonText(loc.get(styles[i]));
        styleBtn_[static_cast<size_t>(i)].setTooltip(loc.get(core::TextKey::StyleHint));
    }
    for (auto* k : { &retuneKnob_, &humanizeKnob_, &flexKnob_, &vibratoKnob_, &amountKnob_ })
        k->updateText();
}

void PitchScaleCard::layoutContent(juce::Rectangle<int> r)
{
    // left column: on/off, automatic key, key and scale, style buttons
    auto left = r.removeFromLeft(juce::jmin(206, r.getWidth() * 2 / 5));
    r.removeFromLeft(10);

    auto row = left.removeFromTop(24);
    enableBtn_.setBounds(row.removeFromLeft(row.getWidth() / 2 - 3));
    row.removeFromLeft(6);
    keyBtn_.setBounds(row);

    left.removeFromTop(7);
    auto labels = left.removeFromTop(13);
    auto boxes = left.removeFromTop(24);
    const int keyW = 64;
    keyLabel_.setBounds(labels.removeFromLeft(keyW));
    labels.removeFromLeft(6);
    scaleLabel_.setBounds(labels);
    keyBox_.setBounds(boxes.removeFromLeft(keyW));
    boxes.removeFromLeft(6);
    scaleBox_.setBounds(boxes);

    left.removeFromTop(7);
    styleLabel_.setBounds(left.removeFromTop(13));
    auto styles = left.removeFromTop(24);
    const int sw = (styles.getWidth() - 8) / 3;
    for (int i = 0; i < 3; ++i)
    {
        styleBtn_[static_cast<size_t>(i)].setBounds(styles.removeFromLeft(i < 2 ? sw : styles.getWidth()));
        if (i < 2) styles.removeFromLeft(4);
    }

    // right: the five Auto-Tune controls
    const int kw = r.getWidth() / 5;
    retuneKnob_.layout(r.removeFromLeft(kw));
    humanizeKnob_.layout(r.removeFromLeft(kw));
    flexKnob_.layout(r.removeFromLeft(kw));
    vibratoKnob_.layout(r.removeFromLeft(kw));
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
    : ModuleCardBase(core::TextKey::SectionFormantAi, palette::kAccentCyan, true)
{
    addAndMakeVisible(preserveBtn_);
    preserveAttach_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        apvts, core::params::kFormantPreserve, preserveBtn_);


    formantKnob_.init(*this, apvts, core::params::kFormantShiftSt, core::TextKey::FormantShift, palette::kAccentCyan, " st", true);
    cleanKnob_.init(*this, apvts, core::params::kAiCleanAmount, core::TextKey::AiClean, palette::kAccentCyan, "%", true);
    warmthKnob_.init(*this, apvts, core::params::kAiWarmth, core::TextKey::AiWarmth, palette::kAccentCyan, "%", true);

    refreshContentText();
}

void FormantAiCard::refreshContentText()
{
    auto& loc = core::Localization::instance();
    preserveBtn_.setButtonText(loc.get(core::TextKey::FormantPreserve));
    formantKnob_.updateText();
    cleanKnob_.updateText();
    warmthKnob_.updateText();
}

void FormantAiCard::layoutContent(juce::Rectangle<int> r)
{
    auto top = r.removeFromTop(22);
    preserveBtn_.setBounds(top.removeFromLeft(juce::jmin(130, top.getWidth() / 2)));

    vadArea_ = r.removeFromBottom(30);
    r.removeFromBottom(4);
    const int knobW = r.getWidth() / 3;
    formantKnob_.layout(r.removeFromLeft(knobW));
    cleanKnob_.layout(r.removeFromLeft(knobW));
    warmthKnob_.layout(r);
}

void FormantAiCard::setVoiceActivity(float probability)
{
    const float v = juce::jlimit(0.0f, 1.0f, probability);
    const float smoothed = voiceActivity_ + (v - voiceActivity_) * 0.35f;
    // only the LED ladder is redrawn, and only when a LED changes
    if (static_cast<int>(smoothed * 20.0f) != static_cast<int>(voiceActivity_ * 20.0f))
    {
        voiceActivity_ = smoothed;
        repaint(vadArea_);
    }
    else
    {
        voiceActivity_ = smoothed;
    }
}

void FormantAiCard::paint(juce::Graphics& g)
{
    ModuleCardBase::paint(g);
    if (vadArea_.isEmpty())
        return;
    auto a = vadArea_.toFloat();
    g.setColour(palette::kInk);
    g.setFont(labelFont(10.0f));
    g.drawText(hw::upper(core::Localization::instance().get(core::TextKey::VoiceActivity)), a.removeFromTop(14.0f),
               juce::Justification::centredLeft, true);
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
    : ModuleCardBase(core::TextKey::SectionVocalStrip, palette::kAccentAmber)
{
    const auto a = palette::kAccentAmber;
    hpfKnob_.init(*this, apvts, core::params::kHpfFreqHz, core::TextKey::HpfFreq, a, " Hz");
    deEsserThreshKnob_.init(*this, apvts, core::params::kDeEsserThreshDb, core::TextKey::DeEsserThresh, a, " dB");
    deEsserKnob_.init(*this, apvts, core::params::kDeEsserAmount, core::TextKey::DeEsserAmount, a, "%");
    eqLowKnob_.init(*this, apvts, core::params::kEqLowDb, core::TextKey::EqLow, a, " dB");
    eqMidKnob_.init(*this, apvts, core::params::kEqMidDb, core::TextKey::EqMid, a, " dB");
    eqHighKnob_.init(*this, apvts, core::params::kEqHighDb, core::TextKey::EqHigh, a, " dB");
    compThreshKnob_.init(*this, apvts, core::params::kCompThreshDb, core::TextKey::CompThresh, a, " dB");
    compRatioKnob_.init(*this, apvts, core::params::kCompRatio, core::TextKey::CompRatio, a, ":1");
    compAttackKnob_.init(*this, apvts, core::params::kCompAttackMs, core::TextKey::CompAttack, a, " ms");
    compReleaseKnob_.init(*this, apvts, core::params::kCompReleaseMs, core::TextKey::CompRelease, a, " ms");
    compMakeupKnob_.init(*this, apvts, core::params::kCompMakeupDb, core::TextKey::CompMakeup, a, " dB");
}

void VocalStripCard::refreshContentText()
{
    for (auto* k : { &hpfKnob_, &deEsserThreshKnob_, &deEsserKnob_, &eqLowKnob_, &eqMidKnob_, &eqHighKnob_,
                     &compThreshKnob_, &compRatioKnob_, &compAttackKnob_, &compReleaseKnob_, &compMakeupKnob_ })
        k->updateText();
}

void VocalStripCard::layoutContent(juce::Rectangle<int> r)
{
    // one row: low cut | de-esser x2 | EQ x3 | compressor x5, with engraved separators between groups
    LabeledKnob* order[] = { &hpfKnob_, &deEsserThreshKnob_, &deEsserKnob_, &eqLowKnob_, &eqMidKnob_, &eqHighKnob_,
                             &compThreshKnob_, &compRatioKnob_, &compAttackKnob_, &compReleaseKnob_, &compMakeupKnob_ };
    constexpr int kGap = 8;
    const int kw = (r.getWidth() - 3 * kGap) / 11;
    sepTop_ = r.getY() + 4;
    sepBottom_ = r.getBottom() - 4;
    int s = 0;
    for (int i = 0; i < 11; ++i)
    {
        if (i == 1 || i == 3 || i == 6)
        {
            separators_[static_cast<size_t>(s++)] = r.getX() + kGap / 2;
            r.removeFromLeft(kGap);
        }
        order[i]->label.setFont(labelFont(9.5f));
        order[i]->layout(r.removeFromLeft(i < 10 ? kw : r.getWidth()), 24); // titles may use two lines
    }
}

void VocalStripCard::paint(juce::Graphics& g)
{
    ModuleCardBase::paint(g);
    for (int x : separators_)
    {
        if (x <= 0) continue;
        g.setColour(juce::Colours::black.withAlpha(0.6f));
        g.drawVerticalLine(x, static_cast<float>(sepTop_), static_cast<float>(sepBottom_));
        g.setColour(hw::col::kGold.withAlpha(0.18f));
        g.drawVerticalLine(x + 1, static_cast<float>(sepTop_), static_cast<float>(sepBottom_));
    }
}

// ============================================================================
CrystalCard::CrystalCard(juce::AudioProcessorValueTreeState& apvts)
    : ModuleCardBase(core::TextKey::SectionCrystal, palette::kAccentCyan)
{
    onBtn_.setClickingTogglesState(true);
    onBtn_.setColour(juce::TextButton::textColourOnId, juce::Colour(0xff2a1a00));
    onBtn_.setColour(juce::TextButton::textColourOffId, palette::kTextPrimary.withAlpha(0.6f));
    addAndMakeVisible(onBtn_);
    onAttach_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, core::params::kCrystalOn, onBtn_);

    amountKnob_.init(*this, apvts, core::params::kCrystalAmount, core::TextKey::CrystalAmount, palette::kAccentCyan, "%", false,
                     core::TextKey::CrystalHint);
    shimmerKnob_.init(*this, apvts, core::params::kCrystalShimmer, core::TextKey::CrystalShimmer, palette::kAccentCyan, "%", false,
                      core::TextKey::CrystalHint);
    refreshContentText();
}

void CrystalCard::refreshContentText()
{
    auto& loc = core::Localization::instance();
    onBtn_.setButtonText(loc.get(core::TextKey::SectionCrystal));
    onBtn_.setTooltip(loc.get(core::TextKey::CrystalHint));
    amountKnob_.updateText();
    shimmerKnob_.updateText();
}

void CrystalCard::layoutContent(juce::Rectangle<int> r)
{
    onBtn_.setBounds(r.removeFromTop(24).reduced(4, 0));
    r.removeFromTop(4);
    amountKnob_.layout(r.removeFromLeft(r.getWidth() / 2));
    shimmerKnob_.layout(r);
}

// ============================================================================
IoMixCard::IoMixCard(juce::AudioProcessorValueTreeState& apvts)
    : ModuleCardBase(core::TextKey::SectionIoMix, palette::kAccentEmerald)
{
    inputKnob_.init(*this, apvts, core::params::kInputGainDb, core::TextKey::InputGain, palette::kAccentEmerald, " dB");
    outputKnob_.init(*this, apvts, core::params::kOutputGainDb, core::TextKey::OutputGain, palette::kAccentEmerald, " dB");
    mixKnob_.init(*this, apvts, core::params::kDryWetMix, core::TextKey::DryWetMix, palette::kElectricBlue, "%");
}

void IoMixCard::refreshContentText()
{
    inputKnob_.updateText();
    outputKnob_.updateText();
    mixKnob_.updateText();
}

void IoMixCard::layoutContent(juce::Rectangle<int> r)
{
    auto top = r.removeFromTop(r.getHeight() / 2);
    inputKnob_.layout(top.removeFromLeft(top.getWidth() / 2));
    outputKnob_.layout(top);
    mixKnob_.layout(r);
}

} // namespace yowell::ui
