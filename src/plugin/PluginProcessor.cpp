#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "../core/Localization.h"
#include <mutex>

namespace yowell
{

YoWellAudioProcessor::YoWellAudioProcessor()
#ifndef JucePlugin_PreferredChannelConfigurations
    : AudioProcessor(BusesProperties()
                     .withInput("Input", juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
#else
    :
#endif
      apvts_(*this, nullptr, "YOWELL_STATE", core::createParameterLayout())
{
    cacheParameterPointers();
    loadAssetsAndOptionalAiModel();
}

void YoWellAudioProcessor::loadAssetsAndOptionalAiModel()
{
    static std::once_flag sI18nOnce;
    const auto exeFile = juce::File::getSpecialLocation(juce::File::currentExecutableFile);
    const auto modFile = juce::File::getSpecialLocation(juce::File::currentApplicationFile);

    std::call_once(sI18nOnce, [&]()
    {
        const juce::File candidates[] = {
            exeFile.getParentDirectory().getChildFile("assets/i18n"),
            exeFile.getParentDirectory().getParentDirectory().getChildFile("assets/i18n"),
            modFile.getParentDirectory().getChildFile("assets/i18n"),
            modFile.getParentDirectory().getParentDirectory().getChildFile("assets/i18n"),
            juce::File::getSpecialLocation(juce::File::commonApplicationDataDirectory)
                .getChildFile("Yo Well Audio/YO WELL/assets/i18n")
        };
        for (const auto& dir : candidates)
        {
            if (dir.isDirectory() && core::Localization::instance().loadOverridesFromDirectory(dir))
                break;
        }
    });

#if defined(YOWELL_HAS_ONNX) && YOWELL_HAS_ONNX
    const juce::String modelName = core::kIsX86
        ? "yowell_cleaner_x86_int8.onnx"
        : "yowell_cleaner_x64_fp32.onnx";
    const juce::File modelCandidates[] = {
        exeFile.getParentDirectory().getChildFile("assets/models").getChildFile(modelName),
        exeFile.getParentDirectory().getParentDirectory().getChildFile("assets/models").getChildFile(modelName),
        modFile.getParentDirectory().getChildFile("assets/models").getChildFile(modelName),
        juce::File::getSpecialLocation(juce::File::commonApplicationDataDirectory)
            .getChildFile("Yo Well Audio/YO WELL/assets/models").getChildFile(modelName)
    };
    for (const auto& mf : modelCandidates)
    {
        if (mf.existsAsFile())
        {
            engine_.getAiProcessor().loadModelAsync(mf.getFullPathName().toStdString());
            break;
        }
    }
#endif
}

void YoWellAudioProcessor::cacheParameterPointers()
{
    using namespace core::params;
    pBypass_          = apvts_.getRawParameterValue(kBypass);
    pInputGain_       = apvts_.getRawParameterValue(kInputGainDb);
    pOutputGain_      = apvts_.getRawParameterValue(kOutputGainDb);
    pDryWetMix_       = apvts_.getRawParameterValue(kDryWetMix);

    pPitchEnable_     = apvts_.getRawParameterValue(kPitchEnable);
    pKeyRoot_         = apvts_.getRawParameterValue(kKeyRoot);
    pScaleType_       = apvts_.getRawParameterValue(kScaleType);
    pRetuneSpeed_     = apvts_.getRawParameterValue(kRetuneSpeedMs);
    pHumanize_        = apvts_.getRawParameterValue(kHumanize);
    pCorrectionAmt_   = apvts_.getRawParameterValue(kCorrectionAmt);
    pFormantShift_    = apvts_.getRawParameterValue(kFormantShiftSt);
    pFormantPreserve_ = apvts_.getRawParameterValue(kFormantPreserve);

    pAiClean_         = apvts_.getRawParameterValue(kAiCleanAmount);
    pAiWarmth_        = apvts_.getRawParameterValue(kAiWarmth);

    pHpfFreq_         = apvts_.getRawParameterValue(kHpfFreqHz);
    pDeEsserThresh_   = apvts_.getRawParameterValue(kDeEsserThreshDb);
    pDeEsserAmt_      = apvts_.getRawParameterValue(kDeEsserAmount);
    pEqLow_           = apvts_.getRawParameterValue(kEqLowDb);
    pEqMid_           = apvts_.getRawParameterValue(kEqMidDb);
    pEqHigh_          = apvts_.getRawParameterValue(kEqHighDb);
    pCompThresh_      = apvts_.getRawParameterValue(kCompThreshDb);
    pCompRatio_       = apvts_.getRawParameterValue(kCompRatio);
    pCompAttack_      = apvts_.getRawParameterValue(kCompAttackMs);
    pCompRelease_     = apvts_.getRawParameterValue(kCompReleaseMs);
    pCompMakeup_      = apvts_.getRawParameterValue(kCompMakeupDb);
}

void YoWellAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    const int numCh = (std::min)(getTotalNumOutputChannels(), core::kMaxSupportedChannels);
    engine_.prepare(sampleRate, (std::max)(64, samplesPerBlock), (std::max)(1, numCh));
    setLatencySamples(engine_.getLatencySamples());
}

void YoWellAudioProcessor::releaseResources()
{
    engine_.reset();
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool YoWellAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}
#endif

dsp::EngineParams YoWellAudioProcessor::readCurrentParams() const noexcept
{
    dsp::EngineParams ep;
    ep.bypass               = pBypass_->load(std::memory_order_relaxed) >= 0.5f;
    ep.inputGainDb          = pInputGain_->load(std::memory_order_relaxed);
    ep.outputGainDb         = pOutputGain_->load(std::memory_order_relaxed);
    ep.dryWetMix            = pDryWetMix_->load(std::memory_order_relaxed);

    ep.quantizer.enabled          = pPitchEnable_->load(std::memory_order_relaxed) >= 0.5f;
    ep.quantizer.keyRoot          = static_cast<int>(pKeyRoot_->load(std::memory_order_relaxed));
    ep.quantizer.scale            = static_cast<dsp::ScaleType>(static_cast<int>(pScaleType_->load(std::memory_order_relaxed)));
    ep.quantizer.retuneSpeedMs    = pRetuneSpeed_->load(std::memory_order_relaxed);
    ep.quantizer.humanize         = pHumanize_->load(std::memory_order_relaxed);
    ep.quantizer.correctionAmount = pCorrectionAmt_->load(std::memory_order_relaxed);

    ep.formantShiftSt       = pFormantShift_->load(std::memory_order_relaxed);
    ep.formantPreserve      = pFormantPreserve_->load(std::memory_order_relaxed) >= 0.5f;
    ep.aiCleanAmount        = pAiClean_->load(std::memory_order_relaxed);

    ep.vocalChain.hpfFreqHz       = pHpfFreq_->load(std::memory_order_relaxed);
    ep.vocalChain.deEsserThreshDb = pDeEsserThresh_->load(std::memory_order_relaxed);
    ep.vocalChain.deEsserAmount   = pDeEsserAmt_->load(std::memory_order_relaxed);
    ep.vocalChain.eqLowDb         = pEqLow_->load(std::memory_order_relaxed);
    ep.vocalChain.eqMidDb         = pEqMid_->load(std::memory_order_relaxed);
    ep.vocalChain.eqHighDb        = pEqHigh_->load(std::memory_order_relaxed);
    ep.vocalChain.compThreshDb    = pCompThresh_->load(std::memory_order_relaxed);
    ep.vocalChain.compRatio       = pCompRatio_->load(std::memory_order_relaxed);
    ep.vocalChain.compAttackMs    = pCompAttack_->load(std::memory_order_relaxed);
    ep.vocalChain.compReleaseMs   = pCompRelease_->load(std::memory_order_relaxed);
    ep.vocalChain.compMakeupDb    = pCompMakeup_->load(std::memory_order_relaxed);
    ep.vocalChain.warmthAmount    = pAiWarmth_->load(std::memory_order_relaxed);
    return ep;
}

void YoWellAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int totalIn = getTotalNumInputChannels();
    const int totalOut = getTotalNumOutputChannels();
    for (int ch = totalIn; ch < totalOut; ++ch)
        buffer.clear(ch, 0, buffer.getNumSamples());

    const int numSamples = buffer.getNumSamples();
    if (numSamples <= 0 || totalOut <= 0)
        return;

    const auto params = readCurrentParams();
    engine_.processBlock(buffer.getArrayOfWritePointers(),
                         (std::min)(totalOut, core::kMaxSupportedChannels),
                         numSamples,
                         params);
}

void YoWellAudioProcessor::setCurrentProgram(int index)
{
    currentProgram_ = juce::jlimit(0, getNumPrograms() - 1, index);

    auto setParam = [this](const char* id, float plainValue)
    {
        if (auto* p = apvts_.getParameter(id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost(p->convertTo0to1(plainValue));
            p->endChangeGesture();
        }
    };

    struct PresetValues
    {
        float pitchEnable;
        float retuneMs;
        float humanize;
        float correction;
        float formantSt;
        float formantPreserve;
        float aiClean;
        float aiWarmth;
        float hpfHz;
        float deEssThreshDb;
        float deEssAmt;
        float eqLowDb;
        float eqMidDb;
        float eqHighDb;
        float compThreshDb;
        float compRatio;
        float compAttackMs;
        float compReleaseMs;
        float compMakeupDb;
        float dryWetMix;
    };

    static constexpr PresetValues kPresets[] = {
        // 0: Studio Naturel
        { 1.0f, 28.0f, 35.0f, 85.0f,  0.0f,  1.0f, 22.0f, 15.0f,  75.0f, -22.0f, 35.0f,  0.0f, 1.5f, 2.0f, -18.0f, 3.2f, 10.0f, 120.0f, 2.0f, 100.0f },
        // 1: Modern Rap / Hard
        { 1.0f,  2.5f,  4.0f, 100.0f, 0.0f,  1.0f, 35.0f, 28.0f,  95.0f, -24.0f, 48.0f, -1.0f, 2.8f, 3.2f, -22.0f, 4.8f,  6.0f,  90.0f, 3.5f, 100.0f },
        // 2: Voix Chaude
        { 1.0f, 45.0f, 45.0f, 75.0f, -0.4f,  1.0f, 18.0f, 42.0f,  60.0f, -20.0f, 30.0f,  2.2f, 0.8f, 0.5f, -16.0f, 2.6f, 14.0f, 150.0f, 1.5f, 100.0f },
        // 3: Pop Aeree
        { 1.0f, 15.0f, 22.0f, 92.0f,  0.25f, 1.0f, 30.0f, 18.0f,  85.0f, -23.0f, 42.0f, -0.5f, 2.2f, 4.0f, -20.0f, 3.8f,  8.0f, 110.0f, 2.8f, 100.0f },
        // 4: Afro / Melodique
        { 1.0f, 10.0f, 18.0f, 95.0f,  0.15f, 1.0f, 28.0f, 32.0f,  85.0f, -22.0f, 40.0f,  0.8f, 2.0f, 3.0f, -20.0f, 4.0f,  8.0f, 100.0f, 3.0f, 100.0f },
        // 5: Podcast / Voix Claire
        { 0.0f, 50.0f, 50.0f,  0.0f,  0.0f,  1.0f, 48.0f, 10.0f,  90.0f, -24.0f, 45.0f,  1.0f, 2.5f, 1.8f, -21.0f, 3.5f, 10.0f, 140.0f, 3.0f, 100.0f }
    };

    const auto& pv = kPresets[currentProgram_];
    using namespace core::params;
    setParam(kBypass,          0.0f);
    setParam(kDryWetMix,       pv.dryWetMix);
    setParam(kPitchEnable,     pv.pitchEnable);
    setParam(kRetuneSpeedMs,   pv.retuneMs);
    setParam(kHumanize,        pv.humanize);
    setParam(kCorrectionAmt,   pv.correction);
    setParam(kFormantShiftSt,  pv.formantSt);
    setParam(kFormantPreserve, pv.formantPreserve);
    setParam(kAiCleanAmount,   pv.aiClean);
    setParam(kAiWarmth,        pv.aiWarmth);
    setParam(kHpfFreqHz,       pv.hpfHz);
    setParam(kDeEsserThreshDb, pv.deEssThreshDb);
    setParam(kDeEsserAmount,   pv.deEssAmt);
    setParam(kEqLowDb,         pv.eqLowDb);
    setParam(kEqMidDb,         pv.eqMidDb);
    setParam(kEqHighDb,        pv.eqHighDb);
    setParam(kCompThreshDb,    pv.compThreshDb);
    setParam(kCompRatio,       pv.compRatio);
    setParam(kCompAttackMs,    pv.compAttackMs);
    setParam(kCompReleaseMs,   pv.compReleaseMs);
    setParam(kCompMakeupDb,    pv.compMakeupDb);

    uiSyncRevision_.fetch_add(1, std::memory_order_release);
}

const juce::String YoWellAudioProcessor::getProgramName(int index)
{
    auto& loc = core::Localization::instance();
    switch (index)
    {
        case 0: return loc.get(core::TextKey::PresetNaturalStudio);
        case 1: return loc.get(core::TextKey::PresetHardModern);
        case 2: return loc.get(core::TextKey::PresetWarmRap);
        case 3: return loc.get(core::TextKey::PresetAiryPop);
        case 4: return loc.get(core::TextKey::PresetAfroMelodic);
        case 5: return loc.get(core::TextKey::PresetCleanPodcast);
        default: return loc.get(core::TextKey::PresetNaturalStudio);
    }
}

void YoWellAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts_.copyState();
    state.setProperty("yowell_lang", static_cast<int>(core::Localization::instance().getLanguage()), nullptr);
    state.setProperty("yowell_program", currentProgram_, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary(*xml, destData);
}

void YoWellAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
    {
        if (xml->hasTagName(apvts_.state.getType()))
        {
            const auto tree = juce::ValueTree::fromXml(*xml);
            if (tree.hasProperty("yowell_lang"))
            {
                const int lang = static_cast<int>(tree.getProperty("yowell_lang"));
                core::Localization::instance().setLanguage(static_cast<core::Language>(lang));
            }
            if (tree.hasProperty("yowell_program"))
            {
                currentProgram_ = juce::jlimit(0, getNumPrograms() - 1,
                                               static_cast<int>(tree.getProperty("yowell_program")));
            }
            apvts_.replaceState(tree);
            uiSyncRevision_.fetch_add(1, std::memory_order_release);
        }
    }
}

juce::AudioProcessorEditor* YoWellAudioProcessor::createEditor()
{
    return new YoWellAudioProcessorEditor(*this);
}

} // namespace yowell

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new yowell::YoWellAudioProcessor();
}
