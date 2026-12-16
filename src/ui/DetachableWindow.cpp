#include "DetachableWindow.h"
#include "HardwareStyle.h"
#include "YoWellLookAndFeel.h"

namespace yowell::ui
{

ScaledHolder::ScaledHolder(juce::Component& content, juce::Rectangle<int> designBounds)
    : content_(content), design_(designBounds.withZeroOrigin())
{
    addAndMakeVisible(content_);
    content_.setTransform({});
    content_.setBounds(design_);
}

void ScaledHolder::resized()
{
    const float s = juce::jmin(static_cast<float>(getWidth()) / static_cast<float>(juce::jmax(1, design_.getWidth())),
                               static_cast<float>(getHeight()) / static_cast<float>(juce::jmax(1, design_.getHeight())));
    const float dx = (static_cast<float>(getWidth()) - static_cast<float>(design_.getWidth()) * s) * 0.5f;
    const float dy = (static_cast<float>(getHeight()) - static_cast<float>(design_.getHeight()) * s) * 0.5f;
    content_.setBounds(design_);
    content_.setTransform(juce::AffineTransform::scale(s).translated(dx, dy));
}

void ScaledHolder::paint(juce::Graphics& g)
{
    g.fillAll(palette::kBgDeep);
}

DetachedWindow::DetachedWindow(const juce::String& title, juce::Component& content, juce::Rectangle<int> designBounds,
                               juce::LookAndFeel& lnf, std::function<void()> onClose)
    : juce::DocumentWindow(title, palette::kBgDeep, juce::DocumentWindow::closeButton | juce::DocumentWindow::maximiseButton),
      onClose_(std::move(onClose))
{
    setLookAndFeel(&lnf);
    setUsingNativeTitleBar(true);
    holder_ = std::make_unique<ScaledHolder>(content, designBounds);
    holder_->setLookAndFeel(&lnf);
    setContentNonOwned(holder_.get(), false);
    setResizable(true, false);
    setResizeLimits(juce::jmax(160, designBounds.getWidth() / 2), juce::jmax(110, designBounds.getHeight() / 2), 4000, 3000);
    // opens 1.6 times bigger than in the main window; drag the border to enlarge more
    centreWithSize(juce::roundToInt(static_cast<float>(designBounds.getWidth()) * 1.6f),
                   juce::roundToInt(static_cast<float>(designBounds.getHeight()) * 1.6f));
    setAlwaysOnTop(true);
    setVisible(true);
    toFront(true);
}

DetachedWindow::~DetachedWindow()
{
    clearContentComponent();
    if (holder_ != nullptr)
        holder_->setLookAndFeel(nullptr);
    holder_.reset();
    setLookAndFeel(nullptr);
}

void DetachedWindow::closeButtonPressed()
{
    // the owner docks the module back and deletes this window (asynchronously, never from here)
    if (onClose_)
        juce::MessageManager::callAsync(onClose_);
}

void DockPlaceholder::paint(juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    hw::drawPlate(g, b, hw::Plate::Black, false);
    g.setColour(hw::col::kGold.withAlpha(isMouseOver() ? 0.9f : 0.5f));
    const float dashes[] = { 6.0f, 4.0f };
    juce::Path p;
    p.addRoundedRectangle(b.reduced(8.0f), 4.0f);
    juce::Path dashed;
    juce::PathStrokeType(1.3f).createDashedStroke(dashed, p, dashes, 2);
    g.fillPath(dashed);
    g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
    g.drawFittedText(text_, getLocalBounds().reduced(18), juce::Justification::centred, 3, 0.7f);
}

void DockPlaceholder::mouseUp(const juce::MouseEvent& e)
{
    if (getLocalBounds().contains(e.getPosition()) && onClick)
        onClick();
}

} // namespace yowell::ui
