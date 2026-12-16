#include "YoWellLookAndFeel.h"
#include "HardwareStyle.h"

namespace yowell::ui
{

YoWellLookAndFeel::YoWellLookAndFeel()
{
    setColour(juce::ResizableWindow::backgroundColourId, palette::kBgDeep);
    setColour(juce::Label::textColourId, palette::kTextPrimary);
    setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff120d05));
    setColour(juce::ComboBox::textColourId, hw::col::kAmber);
    setColour(juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
    setColour(juce::ComboBox::arrowColourId, hw::col::kAmber);
    setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xff161618));
    setColour(juce::PopupMenu::textColourId, palette::kTextPrimary);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, hw::col::kAmber);
    setColour(juce::PopupMenu::highlightedTextColourId, juce::Colour(0xff2a1a00));
    setColour(juce::PopupMenu::headerTextColourId, palette::kGold);
    setColour(juce::TextButton::buttonColourId, juce::Colour(0xff2a2a2d));
    setColour(juce::TextButton::buttonOnColourId, hw::col::kAmber);
    setColour(juce::TextButton::textColourOffId, palette::kTextPrimary);
    setColour(juce::TextButton::textColourOnId, juce::Colour(0xff2a1a00));
    setColour(juce::ToggleButton::textColourId, palette::kTextPrimary);
    setColour(juce::TextEditor::backgroundColourId, juce::Colour(0xff120d05));
    setColour(juce::TextEditor::textColourId, hw::col::kAmber);
    setColour(juce::Slider::textBoxTextColourId, palette::kTextPrimary);
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour(juce::TooltipWindow::backgroundColourId, juce::Colour(0xff1b1b1e));
    setColour(juce::TooltipWindow::textColourId, palette::kTextPrimary);
    setColour(juce::TooltipWindow::outlineColourId, palette::kGold.withAlpha(0.6f));
}

void YoWellLookAndFeel::drawRotarySlider(juce::Graphics& g,
                                         int x, int y, int width, int height,
                                         float sliderPos,
                                         float rotaryStartAngle,
                                         float rotaryEndAngle,
                                         juce::Slider& slider)
{
    const auto range = slider.getRange();
    const bool bipolar = range.getStart() < 0.0 && range.getEnd() > 0.0;
    const float zero = bipolar ? static_cast<float>(slider.valueToProportionOfLength(0.0)) : 0.0f;
    const bool silver = static_cast<bool>(slider.getProperties().getWithDefault("silver", false));
    hw::drawKnob(g, juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                           static_cast<float>(width), static_cast<float>(height)).reduced(2.0f),
                 sliderPos, rotaryStartAngle, rotaryEndAngle, bipolar, zero, slider.isEnabled(), silver);
}

void YoWellLookAndFeel::drawToggleButton(juce::Graphics& g,
                                         juce::ToggleButton& button,
                                         bool shouldDrawButtonAsHighlighted,
                                         bool shouldDrawButtonAsDown)
{
    // back-lit switch: amber when on
    const auto r = button.getLocalBounds().toFloat().reduced(2.0f);
    const bool on = button.getToggleState();
    hw::drawLitButton(g, r, on, shouldDrawButtonAsHighlighted, shouldDrawButtonAsDown);
    auto font = juce::Font(juce::FontOptions(12.0f, juce::Font::bold));
    font.setExtraKerningFactor(0.06f);
    g.setFont(font);
    g.setColour(on ? juce::Colour(0xff2a1a00) : palette::kTextPrimary.withAlpha(0.8f));
    g.drawText(hw::upper(button.getButtonText()), r.reduced(4.0f, 0.0f), juce::Justification::centred, true);
}

void YoWellLookAndFeel::drawComboBox(juce::Graphics& g,
                                     int width, int height,
                                     bool,
                                     int, int, int, int,
                                     juce::ComboBox& box)
{
    const auto r = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height));
    hw::drawDisplayWindow(g, r, box.hasKeyboardFocus(false));
    juce::Path arrow;
    const float ax = static_cast<float>(width) - 13.0f, ay = static_cast<float>(height) * 0.5f;
    arrow.addTriangle(ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
    g.setColour(hw::col::kAmber);
    g.fillPath(arrow);
}

juce::Font YoWellLookAndFeel::getComboBoxFont(juce::ComboBox& box)
{
    return juce::Font(juce::FontOptions(juce::jmin(15.0f, static_cast<float>(box.getHeight()) * 0.52f), juce::Font::bold));
}

void YoWellLookAndFeel::drawButtonBackground(juce::Graphics& g,
                                             juce::Button& button,
                                             const juce::Colour&,
                                             bool hi,
                                             bool down)
{
    hw::drawLitButton(g, button.getLocalBounds().toFloat().reduced(1.0f), button.getToggleState(), hi, down);
}

void YoWellLookAndFeel::drawButtonText(juce::Graphics& g, juce::TextButton& button, bool, bool)
{
    auto font = juce::Font(juce::FontOptions(juce::jmin(13.0f, static_cast<float>(button.getHeight()) * 0.45f), juce::Font::bold));
    font.setExtraKerningFactor(0.06f);
    g.setFont(font);
    g.setColour(button.findColour(button.getToggleState() ? juce::TextButton::textColourOnId : juce::TextButton::textColourOffId)
                    .withMultipliedAlpha(button.isEnabled() ? 1.0f : 0.5f));
    g.drawFittedText(hw::upper(button.getButtonText()), button.getLocalBounds().reduced(6, 2), juce::Justification::centred, 1, 0.8f);
}

juce::Label* YoWellLookAndFeel::createSliderTextBox(juce::Slider& slider)
{
    auto* l = LookAndFeel_V4::createSliderTextBox(slider);
    l->setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::bold)));
    l->setColour(juce::Label::textColourId, slider.findColour(juce::Slider::textBoxTextColourId));
    l->setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    l->setColour(juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setColour(juce::TextEditor::backgroundColourId, juce::Colour(0xff120d05));
    return l;
}

juce::Font YoWellLookAndFeel::getTextButtonFont(juce::TextButton&, int buttonHeight)
{
    return juce::Font(juce::FontOptions(juce::jmin(14.0f, static_cast<float>(buttonHeight) * 0.5f), juce::Font::bold));
}

void YoWellLookAndFeel::drawPopupMenuBackground(juce::Graphics& g, int width, int height)
{
    g.fillAll(juce::Colour(0xff161618));
    g.setColour(palette::kGold.withAlpha(0.5f));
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
