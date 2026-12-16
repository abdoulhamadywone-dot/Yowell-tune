#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace yowell::ui
{

// Same colours as KoraVox (the previous plugins): night-blue panels, kora gold, terracotta, teal.
// The historical names are kept so that every component follows the new look automatically.
namespace palette
{
    inline const juce::Colour kBgDeep         { 0xff10131c }; // background
    inline const juce::Colour kPanelBg        { 0xff191e2b }; // panels
    inline const juce::Colour kPanelElevated  { 0xff222938 }; // fields, knob bodies
    inline const juce::Colour kBorderSubtle   { 0xff2c3446 }; // outlines, knob tracks
    inline const juce::Colour kElectricBlue   { 0xfff0a830 }; // main accent: kora gold
    inline const juce::Colour kElectricGlow   { 0xfff6c35e }; // light gold
    inline const juce::Colour kAccentCyan     { 0xff3cc3b0 }; // teal (formant & neural AI)
    inline const juce::Colour kAccentAmber    { 0xfff0a830 }; // gold (vocal chain)
    inline const juce::Colour kAccentEmerald  { 0xff3cc3b0 }; // teal (levels, in tune)
    inline const juce::Colour kTextPrimary    { 0xffe8e6e1 }; // warm white
    inline const juce::Colour kTextSecondary  { 0xff8b93a7 }; // dim text
    inline const juce::Colour kDangerRed      { 0xffe0603a }; // terracotta
    inline const juce::Colour kTerracotta     { 0xffe0603a };
}

class YoWellLookAndFeel : public juce::LookAndFeel_V4
{
public:
    YoWellLookAndFeel();

    void drawRotarySlider(juce::Graphics& g,
                          int x, int y, int width, int height,
                          float sliderPosProportional,
                          float rotaryStartAngle,
                          float rotaryEndAngle,
                          juce::Slider& slider) override;

    void drawToggleButton(juce::Graphics& g,
                          juce::ToggleButton& button,
                          bool shouldDrawButtonAsHighlighted,
                          bool shouldDrawButtonAsDown) override;

    void drawComboBox(juce::Graphics& g,
                      int width, int height,
                      bool isButtonDown,
                      int buttonX, int buttonY, int buttonW, int buttonH,
                      juce::ComboBox& box) override;

    void drawButtonBackground(juce::Graphics& g,
                              juce::Button& button,
                              const juce::Colour& backgroundColour,
                              bool shouldDrawButtonAsHighlighted,
                              bool shouldDrawButtonAsDown) override;

    juce::Label* createSliderTextBox(juce::Slider& slider) override;
    juce::Font getTextButtonFont(juce::TextButton&, int buttonHeight) override;
    void drawPopupMenuBackground(juce::Graphics& g, int width, int height) override;

    // KoraVox panel: rounded block, gold marker and bold title
    static void drawPanel(juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title,
                          juce::Colour marker, bool rightToLeft = false);

    static juce::Path createTuningForkIcon();
    static juce::Path createWaveSparkIcon();
    static juce::Path createSlidersIcon();
    static juce::Path createMeterIcon();
};

} // namespace yowell::ui
