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
    setColour(juce::ComboBox::arrowColourId, palette::kTextSecondary);
    setColour(juce::PopupMenu::backgroundColourId, palette::kPanelBg);
    setColour(juce::PopupMenu::textColourId, palette::kTextPrimary);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, palette::kElectricBlue.withAlpha(0.25f));
    setColour(juce::PopupMenu::highlightedTextColourId, palette::kTextPrimary);
    setColour(juce::Slider::textBoxTextColourId, palette::kTextSecondary);
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
}

void YoWellLookAndFeel::drawRotarySlider(juce::Graphics& g,
                                         int x, int y, int width, int height,
                                         float sliderPos,
                                         float rotaryStartAngle,
                                         float rotaryEndAngle,
                                         juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                               static_cast<float>(width), static_cast<float>(height)).reduced(4.0f);
    const float radius = (std::min)(bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto center = bounds.getCentre();
    const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

    const auto accent = slider.findColour(juce::Slider::rotarySliderFillColourId, true);
    const auto arcColour = accent.isTransparent() ? palette::kElectricBlue : accent;

    // Subtle track arc
    juce::Path bgArc;
    bgArc.addCentredArc(center.x, center.y, radius - 2.0f, radius - 2.0f,
                        0.0f, rotaryStartAngle, rotaryEndAngle, true);
    g.setColour(palette::kBorderSubtle);
    g.strokePath(bgArc, juce::PathStrokeType(2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Active value arc
    if (sliderPos > 0.001f)
    {
        juce::Path valArc;
        valArc.addCentredArc(center.x, center.y, radius - 2.0f, radius - 2.0f,
                             0.0f, rotaryStartAngle, angle, true);
        g.setColour(arcColour);
        g.strokePath(valArc, juce::PathStrokeType(2.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Minimalist inner knob body
    const float innerR = radius * 0.68f;
    g.setColour(palette::kPanelElevated);
    g.fillEllipse(center.x - innerR, center.y - innerR, innerR * 2.0f, innerR * 2.0f);
    g.setColour(palette::kBorderSubtle.brighter(0.15f));
    g.drawEllipse(center.x - innerR, center.y - innerR, innerR * 2.0f, innerR * 2.0f, 1.0f);

    // Crisp pointer dot/line
    juce::Path pointer;
    pointer.addRoundedRectangle(-1.2f, -innerR + 2.5f, 2.4f, innerR * 0.45f, 1.0f);
    g.setColour(palette::kTextPrimary);
    g.fillPath(pointer, juce::AffineTransform::rotation(angle).translated(center.x, center.y));
}

void YoWellLookAndFeel::drawToggleButton(juce::Graphics& g,
                                         juce::ToggleButton& button,
                                         bool shouldDrawButtonAsHighlighted,
                                         bool)
{
    const auto bounds = button.getLocalBounds().toFloat();
    const bool on = button.getToggleState();

    const float pillW = 32.0f;
    const float pillH = 16.0f;
    const float pillX = bounds.getX() + 2.0f;
    const float pillY = bounds.getCentreY() - pillH * 0.5f;
    const juce::Rectangle<float> pillRect(pillX, pillY, pillW, pillH);

    g.setColour(on ? palette::kElectricBlue.withAlpha(shouldDrawButtonAsHighlighted ? 0.95f : 0.85f)
                   : palette::kPanelElevated);
    g.fillRoundedRectangle(pillRect, pillH * 0.5f);
    g.setColour(on ? palette::kElectricGlow : palette::kBorderSubtle);
    g.drawRoundedRectangle(pillRect, pillH * 0.5f, 1.0f);

    const float thumbD = pillH - 4.0f;
    const float thumbX = on ? (pillRect.getRight() - thumbD - 2.0f) : (pillRect.getX() + 2.0f);
    g.setColour(palette::kTextPrimary);
    g.fillEllipse(thumbX, pillY + 2.0f, thumbD, thumbD);

    g.setColour(on ? palette::kTextPrimary : palette::kTextSecondary);
    g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::plain)));
    g.drawText(button.getButtonText(),
               bounds.withLeft(pillRect.getRight() + 8.0f),
               juce::Justification::centredLeft, true);
}

void YoWellLookAndFeel::drawComboBox(juce::Graphics& g,
                                     int width, int height,
                                     bool,
                                     int, int, int, int,
                                     juce::ComboBox& box)
{
    const auto rect = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)).reduced(0.5f);
    g.setColour(palette::kPanelElevated);
    g.fillRoundedRectangle(rect, 6.0f);
    g.setColour(box.hasKeyboardFocus(true) ? palette::kElectricBlue : palette::kBorderSubtle);
    g.drawRoundedRectangle(rect, 6.0f, 1.0f);

    juce::Path arrow;
    const float ax = static_cast<float>(width) - 14.0f;
    const float ay = static_cast<float>(height) * 0.5f - 2.0f;
    arrow.startNewSubPath(ax - 3.5f, ay);
    arrow.lineTo(ax, ay + 4.0f);
    arrow.lineTo(ax + 3.5f, ay);
    g.setColour(palette::kTextSecondary);
    g.strokePath(arrow, juce::PathStrokeType(1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void YoWellLookAndFeel::drawButtonBackground(juce::Graphics& g,
                                             juce::Button& button,
                                             const juce::Colour& backgroundColour,
                                             bool shouldDrawButtonAsHighlighted,
                                             bool shouldDrawButtonAsDown)
{
    auto col = backgroundColour;
    if (shouldDrawButtonAsDown)
        col = col.brighter(0.15f);
    else if (shouldDrawButtonAsHighlighted)
        col = col.brighter(0.08f);

    const auto r = button.getLocalBounds().toFloat().reduced(0.5f);
    g.setColour(col);
    g.fillRoundedRectangle(r, 6.0f);
    g.setColour(palette::kBorderSubtle);
    g.drawRoundedRectangle(r, 6.0f, 1.0f);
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
