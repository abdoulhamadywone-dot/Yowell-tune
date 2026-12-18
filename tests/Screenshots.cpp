// YO WELL — renders the interface (design check, installer pictures).
// Usage: YOWELL_SHOTS=/some/folder YOWELL_SHOTS_SCALE=2.5 YoWellShots
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#if JUCE_LINUX
 #include <dlfcn.h>
static int ignoreXError(void*, void*) { return 0; }
#endif

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

int main() {
    juce::ScopedJuceInitialiser_GUI init;
#if JUCE_LINUX
    if (auto* lib = dlopen("libX11.so.6", RTLD_LAZY | RTLD_GLOBAL))
        if (auto* setHandler = (void* (*)(int (*)(void*, void*))) dlsym(lib, "XSetErrorHandler")) setHandler(ignoreXError);
#endif
    const char* dirEnv = std::getenv("YOWELL_SHOTS");
    const juce::File dir(dirEnv != nullptr ? juce::String::fromUTF8(dirEnv) : juce::String("/tmp"));
    dir.createDirectory();
    const float scale = std::getenv("YOWELL_SHOTS_SCALE") != nullptr ? (float) std::atof(std::getenv("YOWELL_SHOTS_SCALE")) : 1.0f;
    std::unique_ptr<juce::AudioProcessor> p(createPluginFilter());
    const double sr = 48000.0;
    const int block = 512;
    p->setRateAndBufferSizeDetails(sr, block);
    p->prepareToPlay(sr, block);
    juce::AudioBuffer<float> buf(2, block);
    juce::MidiBuffer midi;
    long pos = 0;
    auto playBlock = [&] {
        for (int i = 0; i < block; ++i, ++pos) {
            const double t = (double) pos / sr, pi2 = 2.0 * juce::MathConstants<double>::pi;
            const double f0 = 349.2 * (1.0 + 0.004 * std::sin(pi2 * 5.0 * t));   // a sung F4 with vibrato
            double v = 0;
            for (int h = 1; h <= 12; ++h) v += 0.12 * std::sin(pi2 * f0 * h * t) / h;
            buf.setSample(0, i, (float) v);
            buf.setSample(1, i, (float) v);
        }
        p->processBlock(buf, midi);
    };
    std::unique_ptr<juce::AudioProcessorEditor> ed(p->createEditorIfNeeded());
    juce::DocumentWindow window("YO WELL", juce::Colours::black, juce::DocumentWindow::closeButton);
    window.setUsingNativeTitleBar(true);
    window.setContentNonOwned(ed.get(), true);
    window.setVisible(true);
    // the message loop runs; a timer plays the voice in real time, then takes the picture
    struct Driver : juce::Timer {
        std::function<void()> tick, done; int n = 0;
        void timerCallback() override { if (++n < 400) tick(); else { stopTimer(); done(); juce::MessageManager::getInstance()->stopDispatchLoop(); } }
    } driver;
    driver.tick = [&] { playBlock(); };
    driver.done = [&] {
        auto img = ed->createComponentSnapshot(ed->getLocalBounds(), true, scale);
        const auto f = dir.getChildFile("yowell.png");
        f.deleteFile();
        juce::FileOutputStream os(f);
        juce::PNGImageFormat().writeImageToStream(img, os);
        std::printf("wrote %s (%d x %d)\n", f.getFullPathName().toRawUTF8(), img.getWidth(), img.getHeight());
    };
    driver.startTimer(10);
    juce::MessageManager::getInstance()->runDispatchLoop();
    window.setVisible(false);
    window.clearContentComponent();
    p->editorBeingDeleted(ed.get());
    ed.reset();
    return 0;
}
