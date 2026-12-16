#include "SmartController.h"
#include "../core/ParameterIds.h"

namespace yowell
{

namespace
{
const char* const kAssistantParams[] = {
    core::params::kInputGainDb, core::params::kAiCleanAmount, core::params::kHpfFreqHz,
    core::params::kDeEsserThreshDb, core::params::kDeEsserAmount, core::params::kEqLowDb,
    core::params::kEqMidDb, core::params::kEqHighDb, core::params::kCompThreshDb,
    core::params::kCompRatio, core::params::kCompAttackMs, core::params::kCompReleaseMs,
    core::params::kCompMakeupDb, core::params::kKeyRoot, core::params::kScaleType
};
constexpr float kKeySecondsWanted = 8.0f;
constexpr double kKeyTimeoutMs = 60000.0;
} // namespace

SmartController::SmartController(juce::AudioProcessorValueTreeState& apvts, dsp::YoWellEngine& engine)
    : apvts_(apvts), engine_(engine)
{
}

SmartController::~SmartController()
{
    stopTimer();
}

float SmartController::getParam(const char* id) const
{
    if (auto* v = apvts_.getRawParameterValue(id))
        return v->load();
    return 0.0f;
}

void SmartController::setParam(const char* id, float plainValue)
{
    if (auto* p = apvts_.getParameter(id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->convertTo0to1(plainValue));
        p->endChangeGesture();
    }
}

void SmartController::startAssistant()
{
    engine_.getAssistant().start();
    engine_.getCorrector().startKeyListening();
    progress_.store(0.0f);
    startMs_ = juce::Time::getMillisecondCounterHiRes();
    state_.store(State::Listening);
    startTimerHz(10);
}

void SmartController::startKeyDetection()
{
    engine_.getCorrector().startKeyListening();
    progress_.store(0.0f);
    startMs_ = juce::Time::getMillisecondCounterHiRes();
    state_.store(State::KeyListening);
    startTimerHz(10);
}

void SmartController::cancel()
{
    engine_.getAssistant().requestStop();
    engine_.getCorrector().stopKeyListening();
    state_.store(State::Idle);
    stopTimer();
}

void SmartController::undoAssistant()
{
    for (const auto& [id, value] : snapshot_)
        setParam(id.toRawUTF8(), value);
    snapshot_.clear();
    state_.store(State::Idle);
}

void SmartController::applyKey(const dsp::KeyEstimate& k)
{
    setParam(core::params::kKeyRoot, static_cast<float>(k.key));
    // scale choices: 0 Chromatic, 1 Major, 2 Natural Minor
    setParam(core::params::kScaleType, k.minor ? 2.0f : 1.0f);
    foundKey_.store(k.key);
    foundMinor_.store(k.minor);
}

void SmartController::timerCallback()
{
    auto& assistant = engine_.getAssistant();
    auto& corrector = engine_.getCorrector();
    const double elapsed = juce::Time::getMillisecondCounterHiRes() - startMs_;

    switch (state_.load())
    {
        case State::Listening:
        {
            progress_.store(juce::jlimit(0.0f, 1.0f, assistant.progress()));
            if (assistant.isListening() && assistant.voiceSeconds() >= ai::VocalAssistant::kVoiceSecondsWanted)
                assistant.requestStop();
            if (!assistant.hasStopped())
                return;

            corrector.stopKeyListening();
            const float lowHz = corrector.getPitchPercentileHz(0.1f);
            const auto s = assistant.compute(lowHz);
            if (!s.valid)
            {
                state_.store(State::NotEnough);
                stopTimer();
                return;
            }
            snapshot_.clear();
            for (auto* id : kAssistantParams)
                snapshot_[juce::String(id)] = getParam(id);

            last_ = s;
            setParam(core::params::kInputGainDb, s.inputGainDb);
            setParam(core::params::kAiCleanAmount, s.aiClean);
            setParam(core::params::kHpfFreqHz, s.hpfHz);
            setParam(core::params::kDeEsserThreshDb, s.deEssThreshDb);
            setParam(core::params::kDeEsserAmount, s.deEssAmount);
            setParam(core::params::kEqLowDb, s.eqLowDb);
            setParam(core::params::kEqMidDb, s.eqMidDb);
            setParam(core::params::kEqHighDb, s.eqHighDb);
            setParam(core::params::kCompThreshDb, s.compThreshDb);
            setParam(core::params::kCompRatio, s.compRatio);
            setParam(core::params::kCompAttackMs, s.compAttackMs);
            setParam(core::params::kCompReleaseMs, s.compReleaseMs);
            setParam(core::params::kCompMakeupDb, s.compMakeupDb);

            const auto k = corrector.getKeyEstimate();
            foundKey_.store(-1);
            if (k.key >= 0 && k.seconds >= 4.0f && k.confidence >= 0.3f)
                applyKey(k);
            progress_.store(1.0f);
            state_.store(State::Applied);
            stopTimer();
            return;
        }
        case State::KeyListening:
        {
            const auto k = corrector.getKeyEstimate();
            progress_.store(juce::jlimit(0.0f, 1.0f, k.seconds / kKeySecondsWanted));
            if (k.key >= 0 && k.seconds >= kKeySecondsWanted && k.confidence >= 0.35f)
            {
                corrector.stopKeyListening();
                applyKey(k);
                state_.store(State::KeyApplied);
                stopTimer();
            }
            else if (elapsed > kKeyTimeoutMs)
            {
                corrector.stopKeyListening();
                if (k.key >= 0 && k.seconds >= 4.0f && k.confidence >= 0.2f)
                {
                    applyKey(k);
                    state_.store(State::KeyApplied);
                }
                else
                {
                    state_.store(State::KeyFailed);
                }
                stopTimer();
            }
            return;
        }
        case State::Idle:
        case State::Applied:
        case State::NotEnough:
        case State::KeyApplied:
        case State::KeyFailed:
        default:
            stopTimer();
            return;
    }
}

} // namespace yowell
