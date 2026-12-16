#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace yowell::ui
{

namespace palette
{
    inline const juce::Colour kBgDeep         { 0xff090b10 }; // Deep obsidian black
    inline const juce::Colour kPanelBg        { 0xff11151e }; // Dark slate panel
    inline const juce::Colour kPanelElevated  { 0xff161b26 };
    inline const juce::Colour kBorderSubtle   { 0xff1f2736 };
    inline const juce::Colour kElectricBlue   { 0xff00a8ff }; // Primary brand electric blue
    inline const juce::Colour kElectricGlow   { 0xff38bdf8 };
    inline const juce::Colour kAccentCyan     { 0xff00d2d3 }; // Formant & AI module accent
    inline const juce::Colour kAccentAmber    { 0xfff59e0b }; // Dynamics / Strip subtle accent
    inline const juce::Colour kAccentEmerald  { 0xff10b981 }; // Healthy signal / I/O accent
    inline const juce::Colour kTextPrimary    { 0xfff4f7fb }; // Crisp white
    inline const juce::Colour kTextSecondary  { 0xff8a94a6 }; // Soft gray
    inline const juce::Colour kDangerRed      { 0xffef4444 };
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

    static juce::Path createTuningForkIcon();
    static juce::Path createWaveSparkIcon();
    static juce::Path createSlidersIcon();
    static juce::Path createMeterIcon();
};

} // namespace yowell::ui
