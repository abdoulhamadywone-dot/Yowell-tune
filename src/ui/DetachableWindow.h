#pragma once

// YO WELL — detachable modules: any module of the interface can be taken out into its own window,
// enlarged as much as you like (everything scales, nothing is cut), and docked back.

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

namespace yowell::ui
{

// Shows one component at its design size, scaled up or down to fill the space (letter-boxed).
class ScaledHolder : public juce::Component
{
public:
    ScaledHolder(juce::Component& content, juce::Rectangle<int> designBounds);
    void resized() override;
    void paint(juce::Graphics& g) override;

private:
    juce::Component& content_;
    juce::Rectangle<int> design_;
    juce::TooltipWindow tooltip_{ this, 600 };
};

class DetachedWindow : public juce::DocumentWindow
{
public:
    DetachedWindow(const juce::String& title, juce::Component& content, juce::Rectangle<int> designBounds,
                   juce::LookAndFeel& lnf, std::function<void()> onClose);
    ~DetachedWindow() override;
    void closeButtonPressed() override;

private:
    std::unique_ptr<ScaledHolder> holder_;
    std::function<void()> onClose_;
};

// What stays in the main window while a module is detached.
class DockPlaceholder : public juce::Component
{
public:
    std::function<void()> onClick;
    void setText(const juce::String& t) { text_ = t; repaint(); }
    void paint(juce::Graphics& g) override;
    void mouseUp(const juce::MouseEvent& e) override;

private:
    juce::String text_;
};

} // namespace yowell::ui
