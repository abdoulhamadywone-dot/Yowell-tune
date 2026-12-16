#include "YoWellLookAndFeel.h"

namespace yowell::ui
{

YoWellLookAndFeel::YoWellLookAndFeel()
{
    setColour(juce::ResizableWindow::backgroundColourId, palette::kBgDeep);
    setColour(juce::Label::textColourId, palette::kTextPrimary);
    setColour(juce::ComboBox::backgroundColourId, palette::kPanelElevated);
    setColour(juce::ComboBox::textColourId, palette::kTextPrimary);
    setColour(juce::ComboBox::outlineColourId, palette::kBorderSubtle);
    setColour(juce::ComboBox::arrowColourId, palette::kElectricBlue);
    setColour(juce::PopupMenu::backgroundColourId, palette::kPanelBg);
    setColour(juce::PopupMenu::textColourId, palette::kTextPrimary);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, palette::kElectricBlue.withAlpha(0.85f));
    setColour(juce::PopupMenu::highlightedTextColourId, palette::kBgDeep);
    setColour(juce::PopupMenu::headerTextColourId, palette::kElectricBlue);
    setColour(juce::TextButton::buttonColourId, palette::kPanelElevated);
    setColour(juce::TextButton::textColourOffId, palette::kTextPrimary);
    setColour(juce::TextButton::textColourOnId, palette::kBgDeep);
    setColour(juce::ToggleButton::textColourId, palette::kTextPrimary);
    setColour(juce::TextEditor::backgroundColourId, palette::kPanelElevated);
    setColour(juce::TextEditor::textColourId, palette::kTextPrimary);
    setColour(juce::Slider::textBoxTextColourId, palette::kTextSecondary);
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour(juce::TooltipWindow::backgroundColourId, palette::kPanelElevated);
    setColour(juce::TooltipWindow::textColourId, palette::kTextPrimary);
    setColour(juce::TooltipWindow::outlineColourId, palette::kElectricBlue.withAlpha(0.6f));
}

void YoWellLookAndFeel::drawRotarySlider(juce::Graphics& g,
                                         int x, int y, int width, int height,
                                         float sliderPos,
                                         float rotaryStartAngle,
                                         float rotaryEndAngle,
                                         juce::Slider& slider)
{
    // KoraVox knob: thick track, value arc (from the centre for +/- parameters), shaded body
    const auto bounds = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                               static_cast<float>(width), static_cast<float>(height)).reduced(3.0f);
    const float r = (std::min)(bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto c = bounds.getCentre();
    const float lw = (std::max)(2.5f, r * 0.16f);
    const float arcR = r - lw * 0.5f;
    const auto acc = slider.findColour(juce::Slider::rotarySliderFillColourId);
    const bool enabled = slider.isEnabled();

    juce::Path bgArc;
    bgArc.addCentredArc(c.x, c.y, arcR, arcR, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
    g.setColour(palette::kBorderSubtle);
    g.strokePath(bgArc, juce::PathStrokeType(lw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const auto range = slider.getRange();
    const bool bipolar = range.getStart() < 0.0 && range.getEnd() > 0.0;
    float from = rotaryStartAngle;
    if (bipolar)
        from = rotaryStartAngle + (rotaryEndAngle - rotaryStartAngle) * static_cast<float>(slider.valueToProportionOfLength(0.0));
    const float to = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);
    if (std::abs(to - from) > 0.001f)
    {
        juce::Path valArc;
        valArc.addCentredArc(c.x, c.y, arcR, arcR, 0.0f, (std::min)(from, to), (std::max)(from, to), true);
        g.setColour(enabled ? acc : acc.withSaturation(0.1f).withAlpha(0.5f));
        g.strokePath(valArc, juce::PathStrokeType(lw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    const float kr = arcR - lw * 1.2f;
    juce::ColourGradient grad(palette::kPanelElevated.brighter(0.25f), c.x, c.y - kr, palette::kBgDeep, c.x, c.y + kr, false);
    g.setGradientFill(grad);
    g.fillEllipse(c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f);
    g.setColour(palette::kBorderSubtle.brighter(0.2f));
    g.drawEllipse(c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f, 1.0f);

    const auto p1 = c.getPointOnCircumference(kr * 0.25f, to);
    const auto p2 = c.getPointOnCircumference(kr * 0.9f, to);
    g.setColour(palette::kTextPrimary);
    g.drawLine({ p1, p2 }, (std::max)(1.8f, r * 0.08f));
}

void YoWellLookAndFeel::drawToggleButton(juce::Graphics& g,
                                         juce::ToggleButton& button,
                                         bool shouldDrawButtonAsHighlighted,
                                         bool)
{
    // KoraVox switch: framed button with a LED
    auto r = button.getLocalBounds().toFloat().reduced(1.0f);
    const bool on = button.getToggleState();
    g.setColour(on ? palette::kElectricBlue.withAlpha(0.18f) : palette::kPanelElevated);
    g.fillRoundedRectangle(r, 6.0f);
    g.setColour(on ? palette::kElectricBlue : (shouldDrawButtonAsHighlighted ? palette::kTextSecondary : palette::kBorderSubtle));
    g.drawRoundedRectangle(r, 6.0f, 1.2f);
    const auto led = r.removeFromLeft(r.getHeight()).reduced(r.getHeight() * 0.3f);
    g.setColour(on ? palette::kElectricBlue : palette::kBorderSubtle.brighter(0.3f));
    g.fillEllipse(led);
    g.setColour(on ? palette::kTextPrimary : palette::kTextSecondary);
    g.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)));
    g.drawText(button.getButtonText(), r.reduced(2.0f, 0.0f), juce::Justification::centredLeft, true);
}

void YoWellLookAndFeel::drawComboBox(juce::Graphics& g,
                                     int width, int height,
                                     bool,
                                     int, int, int, int,
                                     juce::ComboBox& box)
{
    const auto r = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)).reduced(0.5f);
    g.setColour(palette::kPanelElevated);
    g.fillRoundedRectangle(r, 5.0f);
    g.setColour(box.hasKeyboardFocus(false) ? palette::kElectricBlue : palette::kBorderSubtle);
    g.drawRoundedRectangle(r, 5.0f, 1.0f);
    juce::Path arrow;
    const float ax = static_cast<float>(width) - 14.0f, ay = static_cast<float>(height) * 0.5f;
    arrow.addTriangle(ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
    g.setColour(palette::kElectricBlue);
    g.fillPath(arrow);
}

void YoWellLookAndFeel::drawButtonBackground(juce::Graphics& g,
                                             juce::Button& button,
                                             const juce::Colour&,
                                             bool hi,
                                             bool down)
{
    const auto r = button.getLocalBounds().toFloat().reduced(0.5f);
    if (button.getToggleState()) // highlighted action (assistant listening, bypass...)
    {
        const auto base = button.findColour(juce::TextButton::buttonOnColourId);
        g.setColour(down ? base.darker(0.3f) : (hi ? base.brighter(0.15f) : base));
        g.fillRoundedRectangle(r, 5.0f);
        return;
    }
    g.setColour(down ? palette::kElectricBlue.withAlpha(0.4f) : (hi ? palette::kPanelElevated.brighter(0.15f) : palette::kPanelElevated));
    g.fillRoundedRectangle(r, 5.0f);
    g.setColour(hi ? palette::kElectricBlue : palette::kBorderSubtle);
    g.drawRoundedRectangle(r, 5.0f, 1.0f);
}

juce::Label* YoWellLookAndFeel::createSliderTextBox(juce::Slider& slider)
{
    auto* l = LookAndFeel_V4::createSliderTextBox(slider);
    l->setFont(juce::Font(juce::FontOptions(11.5f)));
    l->setColour(juce::Label::textColourId, palette::kTextSecondary);
    l->setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    l->setColour(juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setColour(juce::TextEditor::backgroundColourId, palette::kPanelElevated);
    return l;
}

juce::Font YoWellLookAndFeel::getTextButtonFont(juce::TextButton&, int buttonHeight)
{
    return juce::Font(juce::FontOptions(juce::jmin(14.0f, static_cast<float>(buttonHeight) * 0.5f), juce::Font::bold));
}

void YoWellLookAndFeel::drawPopupMenuBackground(juce::Graphics& g, int width, int height)
{
    g.fillAll(palette::kPanelBg);
    g.setColour(palette::kBorderSubtle);
    g.drawRect(0, 0, width, height, 1);
}

void YoWellLookAndFeel::drawPanel(juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title,
                                  juce::Colour marker, bool rightToLeft)
{
    g.setColour(palette::kPanelBg);
    g.fillRoundedRectangle(r, 10.0f);
    g.setColour(palette::kBorderSubtle);
    g.drawRoundedRectangle(r.reduced(0.5f), 10.0f, 1.0f);
    const float mx = rightToLeft ? r.getRight() - 16.0f : r.getX() + 12.0f;
    g.setColour(marker);
    g.fillRoundedRectangle(mx, r.getY() + 12.0f, 4.0f, 14.0f, 2.0f);
    g.setColour(palette::kTextPrimary);
    g.setFont(juce::Font(juce::FontOptions(14.5f, juce::Font::bold)));
    const auto textArea = juce::Rectangle<float>(r.getX() + 22.0f, r.getY() + 8.0f, r.getWidth() - 44.0f, 22.0f);
    g.drawText(title, textArea, rightToLeft ? juce::Justification::centredRight : juce::Justification::centredLeft, true);
}

juce::Path YoWellLookAndFeel::createTuningForkIcon()
{
    juce::Path p;
    p.startNewSubPath(4.0f, 2.0f);
    p.lineTo(4.0f, 8.5f);
    p.cubicTo(4.0f, 11.5f, 10.0f, 11.5f, 10.0f, 8.5f);
    p.lineTo(10.0f, 2.0f);
    p.startNewSubPath(7.0f, 10.8f);
    p.lineTo(7.0f, 14.5f);
    return p;
}

juce::Path YoWellLookAndFeel::createWaveSparkIcon()
{
    juce::Path p;
    p.startNewSubPath(1.5f, 8.0f);
    p.lineTo(4.0f, 8.0f);
    p.lineTo(6.0f, 3.0f);
    p.lineTo(8.5f, 13.0f);
    p.lineTo(10.5f, 6.0f);
    p.lineTo(12.5f, 8.0f);
    p.lineTo(14.5f, 8.0f);
    return p;
}

juce::Path YoWellLookAndFeel::createSlidersIcon()
{
    juce::Path p;
    p.startNewSubPath(3.0f, 3.0f);  p.lineTo(3.0f, 13.0f);
    p.startNewSubPath(8.0f, 3.0f);  p.lineTo(8.0f, 13.0f);
    p.startNewSubPath(13.0f, 3.0f); p.lineTo(13.0f, 13.0f);
    p.addEllipse(1.5f, 5.5f, 3.0f, 3.0f);
    p.addEllipse(6.5f, 9.0f, 3.0f, 3.0f);
    p.addEllipse(11.5f, 4.0f, 3.0f, 3.0f);
    return p;
}

juce::Path YoWellLookAndFeel::createMeterIcon()
{
    juce::Path p;
    p.addRoundedRectangle(2.0f, 7.0f, 2.5f, 6.5f, 0.8f);
    p.addRoundedRectangle(6.5f, 3.0f, 2.5f, 10.5f, 0.8f);
    p.addRoundedRectangle(11.0f, 5.0f, 2.5f, 8.5f, 0.8f);
    return p;
}

} // namespace yowell::ui
