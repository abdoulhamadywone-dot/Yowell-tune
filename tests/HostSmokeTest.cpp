// YO WELL — host smoke test (from KoraVox)
//
// Loads the built VST3 file the way a DAW does and exercises it: scan, instantiate, process
// audio, save/restore state and open/close the editor. Built for both 32-bit and 64-bit
// Windows in CI, so the 32-bit plugin (used by 32-bit hosts such as Cubase 5) is loaded by a
// real 32-bit host before every release. pluginval only exists as a 64-bit program.
//
// Usage: YoWellHostTest <path to .vst3 file or bundle> [--no-editor]
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#if JUCE_LINUX
 #include <dlfcn.h>
#endif

static int failures = 0;

#if JUCE_LINUX
// JUCE installs its tolerant X11 error handler only in GUI applications. This is a console
// program, and on a bare virtual display (Xvfb, no window manager) a harmless BadAtom error
// would make Xlib's default handler abort the process. Install a tolerant handler instead.
static int ignoreXError(void*, void*) { return 0; }
static void installTolerantXErrorHandler() {
    if (auto* lib = dlopen("libX11.so.6", RTLD_LAZY | RTLD_GLOBAL))
        if (auto* setHandler = (void* (*)(int (*)(void*, void*))) dlsym(lib, "XSetErrorHandler"))
            setHandler(ignoreXError);
}
#endif

static void check(bool ok, const juce::String& what) {
    std::printf("  %s %s\n", ok ? "ok:  " : "FAIL:", what.toRawUTF8());
    if (!ok) {
        ++failures;
        if (std::getenv("GITHUB_ACTIONS") != nullptr)
            std::printf("::error title=Host test::%s\n", what.toRawUTF8());
    }
    std::fflush(stdout);
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::printf("usage: YoWellHostTest <plugin.vst3> [--no-editor]\n");
        return 2;
    }
    const juce::String path = juce::String::fromUTF8(argv[1]);
    const bool withEditor = !(argc > 2 && juce::String(argv[2]) == "--no-editor");

    juce::ScopedJuceInitialiser_GUI juceInit;
#if JUCE_LINUX
    installTolerantXErrorHandler();
#endif
    std::printf("[host test] %d-bit host, plugin: %s\n", (int) sizeof(void*) * 8, path.toRawUTF8());

    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> types;
    format.findAllTypesForFile(types, path);
    check(types.size() == 1, "scan finds exactly one plugin (found " + juce::String(types.size()) + ")");
    if (types.isEmpty()) return 1;

    const auto& desc = *types[0];
    std::printf("  plugin: %s by %s, category %s, version %s\n", desc.name.toRawUTF8(),
                desc.manufacturerName.toRawUTF8(), desc.category.toRawUTF8(), desc.version.toRawUTF8());
    check(desc.name == "YO WELL", "plugin name");
    check(desc.manufacturerName == "Diagnostic Music", "vendor name");
    check(!desc.isInstrument, "registered as an effect (insert), not an instrument");

    constexpr double sr = 48000.0;
    constexpr int block = 512;
    juce::String error;
    auto plugin = format.createInstanceFromDescription(desc, sr, block, error);
    check(plugin != nullptr, "instantiate" + (error.isNotEmpty() ? " (" + error + ")" : juce::String()));
    if (plugin == nullptr) return 1;

    // stereo in / stereo out, as an insert on a stereo audio track
    auto layout = plugin->getBusesLayout();
    if (!layout.inputBuses.isEmpty()) layout.inputBuses.getReference(0) = juce::AudioChannelSet::stereo();
    if (!layout.outputBuses.isEmpty()) layout.outputBuses.getReference(0) = juce::AudioChannelSet::stereo();
    check(plugin->setBusesLayout(layout), "accepts stereo in / stereo out");
    auto monoLayout = layout;
    if (!monoLayout.inputBuses.isEmpty()) monoLayout.inputBuses.getReference(0) = juce::AudioChannelSet::mono();
    check(plugin->checkBusesLayoutSupported(monoLayout), "accepts mono in / stereo out");
    auto monoMono = monoLayout;
    if (!monoMono.outputBuses.isEmpty()) monoMono.outputBuses.getReference(0) = juce::AudioChannelSet::mono();
    check(plugin->checkBusesLayoutSupported(monoMono), "accepts mono in / mono out (mono track, Cubase 5)");

    plugin->setRateAndBufferSizeDetails(sr, block);
    plugin->prepareToPlay(sr, block);
    std::printf("  latency: %d samples, %d programs\n", plugin->getLatencySamples(), plugin->getNumPrograms());
    check(plugin->getLatencySamples() > 0 && plugin->getLatencySamples() < (int) sr, "reports a sane latency");

    // factory preset 1 (modern, strong correction)
    if (plugin->getNumPrograms() > 1) plugin->setCurrentProgram(1);

    const int numCh = juce::jmax(plugin->getTotalNumInputChannels(), plugin->getTotalNumOutputChannels());
    juce::AudioBuffer<float> buffer(numCh, block);
    juce::MidiBuffer midi;
    double phase = 0.0;
    bool finite = true;
    float peak = 0.0f;
    const int blocks = (int) (4.0 * sr / block);
    for (int b = 0; b < blocks; ++b) {
        for (int i = 0; i < block; ++i) {
            // a "sung" A3 with vibrato and harmonics
            const double f = 220.0 * std::pow(2.0, 0.3 / 12.0 * std::sin(2.0 * juce::MathConstants<double>::pi * 5.5 * b * block / sr));
            phase += 2.0 * juce::MathConstants<double>::pi * f / sr;
            const float s = (float) (0.25 * std::sin(phase) + 0.1 * std::sin(2 * phase) + 0.05 * std::sin(3 * phase));
            for (int c = 0; c < numCh; ++c) buffer.setSample(c, i, s);
        }
        plugin->processBlock(buffer, midi);
        for (int c = 0; c < plugin->getTotalNumOutputChannels(); ++c)
            for (int i = 0; i < block; ++i) {
                const float v = buffer.getSample(c, i);
                if (!std::isfinite(v)) finite = false;
                peak = juce::jmax(peak, std::abs(v));
            }
    }
    check(finite, "output has no NaN/Inf");
    check(peak > 0.01f && peak < 1.5f, "output is audible and not clipping wildly (peak " + juce::String(peak, 3) + ")");

    // ---------------------------------------------------------------- every control does something
    // Context: autotune on, C major, a voice sung off-key with vibrato and breath noise, Cristal on.
    // Each parameter is set to its minimum then its maximum (all the others at their defaults) and
    // the two outputs must differ audibly (more than -60 dB of difference relative to the output).
    {
        auto& params = plugin->getParameters();
        auto find = [&](const juce::String& name) -> juce::AudioProcessorParameter* {
            for (auto* p : params) if (p->getName(64) == name) return p;
            return nullptr;
        };
        auto resetAll = [&]() {
            for (auto* p : params) p->setValueNotifyingHost(p->getDefaultValue());
            if (auto* p = find("Scale")) p->setValueNotifyingHost(1.0f / 12.0f);            // Major (index 1 of 13)
            if (auto* p = find("Crystal On")) p->setValueNotifyingHost(1.0f);
            if (auto* p = find("Retune Speed")) p->setValueNotifyingHost(0.431f);     // 40 ms, so Humanize matters
        };
        // 3 s off-key melody (C major notes sung 30-40 cents off), vibrato, consonant-like noise bursts
        auto render = [&]() {
            plugin->reset();
            juce::AudioBuffer<float> buf(numCh, block);
            std::vector<float> out;
            double ph = 0.0;
            juce::Random rnd(7);
            const float notes[] = { 60.35f, 64.4f, 67.3f, 64.65f, 62.3f, 60.4f };
            const int total = (int) (3.0 * sr);
            for (int start = 0; start < total; start += block) {
                for (int i = 0; i < block; ++i) {
                    const int n = start + i;
                    const double t = n / sr;
                    const int k = juce::jmin(5, (int) (t / 0.5));
                    const double midi = notes[k] + 0.3 * std::sin(2.0 * juce::MathConstants<double>::pi * 5.5 * t);
                    ph += 2.0 * juce::MathConstants<double>::pi * 440.0 * std::pow(2.0, (midi - 69.0) / 12.0) / sr;
                    float v = (float) (0.30 * std::sin(ph) + 0.15 * std::sin(2 * ph) + 0.08 * std::sin(3 * ph) + 0.04 * std::sin(5 * ph));
                    const double inNote = std::fmod(t, 0.5);
                    if (inNote > 0.44) v = 0.3f * (rnd.nextFloat() * 2.0f - 1.0f);    // loud "s" between notes
                    v += 0.004f * (rnd.nextFloat() * 2.0f - 1.0f);                     // room noise
                    for (int c = 0; c < numCh; ++c) buf.setSample(c, i, v);
                }
                plugin->processBlock(buf, midi);
                for (int i = 0; i < block; ++i) out.push_back(buf.getSample(0, i));
            }
            return out;
        };
        auto diffDb = [](const std::vector<float>& a, const std::vector<float>& b) {
            double e = 0.0, d = 0.0;
            for (size_t i = (size_t) 24000; i < a.size(); ++i) { e += (double) a[i] * a[i]; d += (double) (a[i] - b[i]) * (a[i] - b[i]); }
            return 10.0 * std::log10((d + 1e-20) / (e + 1e-20));
        };
        int dead = 0;
        for (auto* p : params) {
            const auto name = p->getName(64);
            if (name == "Bypass" || name.isEmpty()) continue;
            resetAll();
            p->setValueNotifyingHost(0.0f);
            const auto lo = render();
            resetAll();
            p->setValueNotifyingHost(1.0f);
            const auto hi = render();
            const double dd = diffDb(lo, hi);
            const bool ok = dd > -60.0;
            if (!ok) ++dead;
            std::printf("  %-18s min vs max: %6.1f dB %s\n", name.toRawUTF8(), dd, ok ? "" : "<-- no effect");
        }
        check(dead == 0, "every control changes the sound (" + juce::String(dead) + " without effect)");
        resetAll();
    }

    juce::MemoryBlock state;
    plugin->getStateInformation(state);
    check(state.getSize() > 100, "saves its state (" + juce::String((int) state.getSize()) + " bytes)");
    plugin->setCurrentProgram(0);
    plugin->setStateInformation(state.getData(), (int) state.getSize());
    juce::MemoryBlock state2;
    plugin->getStateInformation(state2);
    check(state2.getSize() > 100, "restores its state");

    if (withEditor) {
        check(plugin->hasEditor(), "has an editor");
        std::unique_ptr<juce::AudioProcessorEditor> editor(plugin->createEditorIfNeeded());
        check(editor != nullptr, "editor opens");
        if (editor != nullptr) {
            std::printf("  editor size: %d x %d\n", editor->getWidth(), editor->getHeight());
            check(editor->getWidth() >= 400 && editor->getHeight() >= 300, "editor has a usable size");
            // show it in a framed top-level window, as a DAW does
            juce::DocumentWindow window("YO WELL host test", juce::Colours::black, juce::DocumentWindow::closeButton);
            window.setUsingNativeTitleBar(true);
            if (auto* w = std::getenv("YOWELL_EDITOR_WIDTH"))   // bigger window for pictures (installer visuals)
                editor->setSize(std::atoi(w), std::atoi(w) * editor->getHeight() / juce::jmax(1, editor->getWidth()));
            window.setContentNonOwned(editor.get(), true);
            window.setVisible(true);
            // YOWELL_HOLD_MS keeps the window open longer (to take a screen capture)
            const int holdMs = std::getenv("YOWELL_HOLD_MS") != nullptr ? std::atoi(std::getenv("YOWELL_HOLD_MS")) : 1500;
            juce::MessageManager::getInstance()->runDispatchLoopUntil(holdMs);
            check(editor->isShowing(), "editor is displayed");
            // optional screenshot for visual checks: YOWELL_SNAPSHOT=/path/to/file.png
            if (auto* snap = std::getenv("YOWELL_SNAPSHOT")) {
                auto img = editor->createComponentSnapshot(editor->getLocalBounds(), true, 1.0f);
                juce::File f(juce::String::fromUTF8(snap));
                f.deleteFile();
                juce::FileOutputStream os(f);
                juce::PNGImageFormat png;
                check(os.openedOk() && png.writeImageToStream(img, os), "editor snapshot written");
            }
            window.setVisible(false);
            window.clearContentComponent();
            editor.reset();
        }
    }

    plugin->releaseResources();
    plugin.reset();

    // put on a track and taken off again, window open or not, while it may still be asking for updates
    {
        double slowest = 0.0;
        bool all = true;
        for (int k = 0; k < 12; ++k) {
            auto p = format.createInstanceFromDescription(desc, sr, block, error);
            if (p == nullptr) { all = false; break; }
            p->prepareToPlay(sr, block);
            juce::AudioBuffer<float> silence(juce::jmax(p->getTotalNumInputChannels(), p->getTotalNumOutputChannels(), 2), block);
            juce::MidiBuffer noMidi;
            silence.clear();
            p->processBlock(silence, noMidi);
            std::unique_ptr<juce::AudioProcessorEditor> ed(withEditor && k % 3 != 2 ? p->createEditorIfNeeded() : nullptr);
            if (ed != nullptr) {
                ed->addToDesktop(juce::ComponentPeer::windowHasTitleBar);
                ed->setVisible(true);
                juce::MessageManager::getInstance()->runDispatchLoopUntil(k % 2 == 0 ? 60 : 300);
            }
            const double t0 = juce::Time::getMillisecondCounterHiRes();
            ed.reset();
            p->releaseResources();
            p.reset();
            slowest = juce::jmax(slowest, juce::Time::getMillisecondCounterHiRes() - t0);
            juce::MessageManager::getInstance()->runDispatchLoopUntil(20);
        }
        check(all && slowest < 1500.0, "put on and taken off 12 times, never waits (slowest " + juce::String(slowest, 0) + " ms)");
    }
    std::printf(failures == 0 ? "HOST TEST PASSED\n" : "HOST TEST FAILED (%d)\n", failures);
    return failures == 0 ? 0 : 1;
}
