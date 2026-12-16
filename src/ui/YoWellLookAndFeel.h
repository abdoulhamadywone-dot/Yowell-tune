#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace yowell::ui
{

// Analog hardware look (see HardwareStyle.h): black rack, anodized / brushed faceplates, amber
// lit buttons and displays, glass screens with blue traces. The historical names are kept so that
// every component follows the look automatically.
namespace palette
{
    inline const juce::Colour kBgDeep         { 0xff0d0d0f }; // rack
    inline const juce::Colour kPanelBg        { 0xff1b1b1e }; // anodized faceplate
    inline const juce::Colour kPanelElevated  { 0xff0b1a2c }; // panes inside the glass screens
    inline const juce::Colour kBorderSubtle   { 0xff21374f }; // screen grid lines
    inline const juce::Colour kElectricBlue   { 0xffffc23d }; // main accent: amber light
    inline const juce::Colour kElectricGlow   { 0xffffe49a };
    inline const juce::Colour kAccentCyan     { 0xff6fd3ff }; // screen cyan
    inline const juce::Colour kAccentAmber    { 0xffffc23d };
    inline const juce::Colour kAccentEmerald  { 0xff7ee08a }; // in tune
    inline const juce::Colour kTextPrimary    { 0xffefe6d2 }; // cream
    inline const juce::Colour kTextSecondary  { 0xff9fb3c8 }; // steel (screens)
    inline const juce::Colour kDangerRed      { 0xffe8402c }; // pilot-lamp red
    inline const juce::Colour kTerracotta     { 0xffe0603a };
    inline const juce::Colour kGold           { 0xffe6b84c }; // engraved labels
    inline const juce::Colour kInk            { 0xff262626 }; // labels on aluminium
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
    juce::Font getComboBoxFont(juce::ComboBox& box) override;
    void drawButtonText(juce::Graphics& g, juce::TextButton& button, bool isMouseOverButton, bool isButtonDown) override;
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
