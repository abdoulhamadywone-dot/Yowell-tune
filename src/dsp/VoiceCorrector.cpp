#include "VoiceCorrector.h"
#include <algorithm>
#include <cmath>

namespace yowell::dsp
{

VoiceCorrector::VoiceCorrector()
{
    for (auto& h : keyHist_) h.store(0.0f);
    for (auto& h : pitchHist_) h.store(0.0f);
}

koravox::Scale VoiceCorrector::toKoraScale(ScaleType s) noexcept
{
    switch (s)
    {
        case ScaleType::Major:           return koravox::Scale::Major;
        case ScaleType::NaturalMinor:    return koravox::Scale::NaturalMinor;
        case ScaleType::HarmonicMinor:   return koravox::Scale::HarmonicMinor;
        case ScaleType::PentatonicMajor: return koravox::Scale::PentatonicMajor;
        case ScaleType::PentatonicMinor: return koravox::Scale::PentatonicMinor;
        case ScaleType::Dorian:          return koravox::Scale::Dorian;
        case ScaleType::MelodicMinor:    return koravox::Scale::MelodicMinor;
        case ScaleType::Phrygian:        return koravox::Scale::Phrygian;
        case ScaleType::Lydian:          return koravox::Scale::Lydian;
        case ScaleType::Mixolydian:      return koravox::Scale::Mixolydian;
        case ScaleType::Locrian:         return koravox::Scale::Locrian;
        case ScaleType::Blues:           return koravox::Scale::Blues;
        case ScaleType::Chromatic:
        default:                         return koravox::Scale::Chromatic;
    }
}

void VoiceCorrector::prepare(double sampleRate, int numChannels)
{
    sr_ = (std::max)(8000.0, sampleRate);
    numChannels_ = std::clamp(numChannels, 1, core::kMaxSupportedChannels);

    detector_.prepare(sr_);
    marks_.prepare(sr_, detector_.maxLagSamples());
    const float tMax = marks_.maxPeriod();
    // Output time = input time - latency. A grain needed for output sample t comes from a mark at
    // most ~2 periods later, and that mark is analysed once `lookahead` more input has arrived.
    latency_ = marks_.lookahead() + static_cast<int>(std::ceil(2.0f * tMax)) + 2;

    const int ringSize = latency_ + 64 + static_cast<int>(std::ceil(4.0f * tMax)) + 256;
    monoRing_.prepare(ringSize);
    for (auto& r : chRing_) r.prepare(ringSize);
    for (auto& v : voice_) v.prepare(static_cast<int>(std::ceil(4.0f * tMax)) + 512);
    for (auto& v : octave_) v.prepare(static_cast<int>(std::ceil(4.0f * tMax)) + 512);
    ctl_.assign(static_cast<size_t>(koravox::MarkTracker::kCap), koravox::GrainControl{});
    for (auto& d : dryDelay_) d.prepare(latency_ + 8);

    mono_.assign(kChunk, 0.0f);
    for (auto& w : wet_) w.assign(kChunk, 0.0f);
    for (auto& w : oct_) w.assign(kChunk, 0.0f);
    reset();
}

void VoiceCorrector::reset()
{
    detector_.reset();
    monoRing_.clear();
    for (auto& r : chRing_) r.clear();
    marks_.reset();
    for (auto& v : voice_) v.reset();
    for (auto& v : octave_) v.reset();
    std::fill(ctl_.begin(), ctl_.end(), koravox::GrainControl{});
    for (auto& d : dryDelay_) d.clear();
    quant_.reset();
    lastNote_ = -1000;
    svf1_ = svf2_ = 0.0f;
    corr_ = 0.0f;
    noteAge_ = 0.0f;
    unvoicedTime_ = 1.0f;
    lastShift_ = 0.0f;
    procMix_ = voicedMix_ = octMix_ = 0.0f;
    outHint_ = 0;
}

int VoiceCorrector::lateGrains() const noexcept
{
    int n = 0;
    for (auto& v : voice_) n += v.lateGrains;
    for (auto& v : octave_) n += v.lateGrains;
    return n;
}

KeyEstimate VoiceCorrector::estimateKey(const float* h) noexcept
{
    // Krumhansl-Kessler key profiles correlated with the histogram of sung notes
    static const float major[12] = { 6.35f, 2.23f, 3.48f, 2.33f, 4.38f, 4.09f, 2.52f, 5.19f, 2.39f, 3.66f, 2.29f, 2.88f };
    static const float minor[12] = { 6.33f, 2.68f, 3.52f, 5.38f, 2.60f, 3.53f, 2.54f, 4.75f, 3.98f, 2.69f, 3.34f, 3.17f };
    KeyEstimate r;
    float total = 0;
    for (int i = 0; i < 12; ++i) total += (std::max)(0.0f, h[i]);
    r.seconds = total;
    if (total < 1.5f)
        return r;
    auto pearson = [&](const float* prof, int key)
    {
        float mx = 0, my = 0;
        for (int i = 0; i < 12; ++i) { mx += h[(i + key) % 12]; my += prof[i]; }
        mx /= 12; my /= 12;
        float sxy = 0, sxx = 0, syy = 0;
        for (int i = 0; i < 12; ++i)
        {
            const float a = h[(i + key) % 12] - mx, b = prof[i] - my;
            sxy += a * b; sxx += a * a; syy += b * b;
        }
        return sxy / std::sqrt(sxx * syy + 1e-12f);
    };
    float c[24];
    int best = 0;
    for (int k = 0; k < 24; ++k)
    {
        c[k] = pearson(k < 12 ? major : minor, k % 12);
        if (c[k] > c[best]) best = k;
    }
    // the relative major/minor uses the same notes: it is not a real competitor
    const int relative = best < 12 ? 12 + (best + 9) % 12 : (best - 12 + 3) % 12;
    float second = -1;
    for (int k = 0; k < 24; ++k)
        if (k != best && k != relative) second = (std::max)(second, c[k]);
    r.key = best % 12;
    r.minor = best >= 12;
    r.confidence = std::clamp(c[best], 0.0f, 1.0f) * std::clamp(0.35f + (c[best] - second) / 0.2f, 0.0f, 1.0f)
                 * std::clamp(total / 6.0f, 0.3f, 1.0f);
    return r;
}

KeyEstimate VoiceCorrector::getKeyEstimate() const noexcept
{
    float h[12];
    for (int i = 0; i < 12; ++i) h[i] = keyHist_[static_cast<size_t>(i)].load(std::memory_order_relaxed);
    return estimateKey(h);
}

float VoiceCorrector::getPitchPercentileHz(float percentile) const noexcept
{
    float total = 0;
    for (auto& v : pitchHist_) total += v.load(std::memory_order_relaxed);
    if (total < 1.0f)
        return 0.0f;
    const float want = std::clamp(percentile, 0.0f, 1.0f) * total;
    float acc = 0;
    for (int n = 0; n < 128; ++n)
    {
        acc += pitchHist_[static_cast<size_t>(n)].load(std::memory_order_relaxed);
        if (acc >= want)
            return midiToHz(static_cast<float>(n));
    }
    return midiToHz(127.0f);
}

void VoiceCorrector::controlMark(int64_t k, const koravox::PitchMark& m, const CorrectorParams& p) noexcept
{
    const float dt = (std::max)(1.0f, m.prevSpacing) / static_cast<float>(sr_);
    const uint16_t keyMask = koravox::transposeMask(koravox::scaleMask(toKoraScale(p.scale)), p.keyRoot);

    // key detection / pitch range: in-tune, clearly pitched periods count most
    if (m.voiced && keyListening_.load(std::memory_order_relaxed))
    {
        const int nr = static_cast<int>(std::lround(m.midi));
        const float dev = std::fabs(m.midi - static_cast<float>(nr));
        const float w = dt * (std::max)(0.0f, 1.0f - 2.5f * dev) * std::clamp((m.clarity - 0.5f) / 0.4f, 0.0f, 1.0f);
        auto& slot = keyHist_[static_cast<size_t>(((nr % 12) + 12) % 12)];
        slot.store(slot.load(std::memory_order_relaxed) + w, std::memory_order_relaxed);
        if (nr >= 0 && nr < 128)
        {
            auto& ps = pitchHist_[static_cast<size_t>(nr)];
            ps.store(ps.load(std::memory_order_relaxed) + dt, std::memory_order_relaxed);
        }
    }

    float shift = 0.0f;
    if (m.voiced)
    {
        const int target = quant_.process(m.midi, keyMask);
        const bool onset = unvoicedTime_ > 0.04f;
        if (onset || std::fabs(m.midi - svf2_) > 1.0f)
        {
            svf1_ = 0;
            svf2_ = m.midi;
        }
        else
        {
            // 2.5 Hz state-variable low-pass of the pitch: separates the vibrato from the note
            const float g = std::tan(kPi * 2.5f * (std::min)(dt, 0.05f)), k2 = 1.41421356f;
            const float a1 = 1.0f / (1.0f + g * (g + k2)), a2 = g * a1, a3 = g * a2;
            const float v3 = m.midi - svf2_;
            const float v1 = a1 * svf1_ + a2 * v3;
            const float v2 = svf2_ + a2 * svf1_ + a3 * v3;
            svf1_ = 2.0f * v1 - svf1_;
            svf2_ = 2.0f * v2 - svf2_;
        }

        if (onset || target != lastNote_)
            noteAge_ = 0;
        lastNote_ = target;
        unvoicedTime_ = 0;
        noteAge_ += dt;

        // Auto-Tune law (KoraVox 1.3):
        //  d    = deviation of this period from the target note (semitones)
        //  vibC = vibrato part of the sung pitch (pitch minus its 2.5 Hz low-pass); the Vibrato
        //         control scales it before correction (100 % = untouched, 0 % = flat)
        //  The correction follows the deviation through a one-pole filter whose time constant is the
        //  retune speed (0 ms = instant / robot, slower = natural). "Naturel" slows it down on held
        //  notes only; Flex-Tune corrects only the notes sung close to their target.
        const float vibC = std::clamp(m.midi - svf2_, -1.0f, 1.0f);
        const float vibAdd = (std::clamp(p.vibrato, 0.0f, 2.0f) - 1.0f) * vibC;
        const float d = m.midi - static_cast<float>(target);
        float w = 1.0f;
        if (p.flexTune > 0.001f)
        {
            const float z = 0.6f - 0.55f * std::clamp(p.flexTune, 0.0f, 1.0f);
            const float u = std::clamp((std::fabs(d) - z) / 0.25f, 0.0f, 1.0f);
            w = 1.0f - u * u * (3.0f - 2.0f * u);
        }
        const float ct = std::clamp(w * (d + vibAdd), -2.0f, 2.0f);
        const float held = std::clamp((noteAge_ - 0.08f) / 0.25f, 0.0f, 1.0f);
        const float tau = 0.001f * (std::max)(0.0f, p.retuneMs) + std::clamp(p.humanize, 0.0f, 1.0f) * held * 0.25f;
        const float aC = tau > 1.0e-4f ? std::exp(-dt / tau) : 0.0f;
        corr_ = onset ? ct : aC * corr_ + (1.0f - aC) * ct;
        shift = p.enabled ? vibAdd - std::clamp(p.correction, 0.0f, 1.0f) * corr_ : 0.0f;

        inputMidi_.store(m.midi, std::memory_order_relaxed);
        targetMidi_.store(static_cast<float>(target), std::memory_order_relaxed);
        correctedMidi_.store(m.midi + shift, std::memory_order_relaxed);
        clarity_.store(m.clarity, std::memory_order_relaxed);
    }
    else
    {
        unvoicedTime_ += dt;
        inputMidi_.store(0.0f, std::memory_order_relaxed);
        correctedMidi_.store(0.0f, std::memory_order_relaxed);
        clarity_.store(0.0f, std::memory_order_relaxed);
    }
    voiced_.store(m.voiced, std::memory_order_relaxed);
    lastShift_ = shift;
    ctl_[static_cast<size_t>(k & (koravox::MarkTracker::kCap - 1))] = { shift, 1.0f };
}

void VoiceCorrector::process(float* const* channelData, int numChannels, int numSamples, const CorrectorParams& p,
                             float* const* octaveOut) noexcept
{
    if (channelData == nullptr || numChannels <= 0 || numSamples <= 0)
        return;
    if (keyResetPending_.exchange(false))
    {
        for (auto& h : keyHist_) h.store(0.0f);
        for (auto& h : pitchHist_) h.store(0.0f);
    }
    const int nCh = (std::min)(numChannels, numChannels_);
    for (int done = 0; done < numSamples;)
    {
        const int n = (std::min)(kChunk, numSamples - done);
        processChunk(channelData, nCh, done, n, p, octaveOut);
        done += n;
    }
}

void VoiceCorrector::processChunk(float* const* ch, int nCh, int off, int n, const CorrectorParams& p,
                                  float* const* octaveOut) noexcept
{
    const float fsr = static_cast<float>(sr_);
    for (int i = 0; i < n; ++i)
    {
        float s = 0.0f;
        for (int c = 0; c < nCh; ++c) s += ch[c][off + i];
        mono_[static_cast<size_t>(i)] = s / static_cast<float>(nCh);
    }

    // analysis: one pitch mark per period, each one controlled as soon as it exists
    monoRing_.push(mono_.data(), n);
    for (int c = 0; c < nCh; ++c) chRing_[static_cast<size_t>(c)].push(ch[c] + off, n);
    detector_.push(mono_.data(), n);
    marks_.run(monoRing_, detector_, [&](int64_t k, const koravox::PitchMark& m) { controlMark(k, m, p); });

    const int64_t o = monoRing_.written - n - latency_; // input time of this chunk's first output sample

    const bool need = (p.enabled && (p.correction > 0.001f || std::fabs(p.vibrato - 1.0f) > 0.001f))
                   || std::fabs(p.formantSt) > 0.01f;
    const float procStep = static_cast<float>(n) / (0.03f * fsr);
    const float pm0 = procMix_;
    const float pm1 = need ? (std::min)(1.0f, procMix_ + procStep) : (std::max)(0.0f, procMix_ - procStep);
    procMix_ = pm1;

    auto ctlOf = [this](int64_t k) { return ctl_[static_cast<size_t>(k & (koravox::MarkTracker::kCap - 1))]; };
    if (need || pm0 > 0.0f)
    {
        float formant = std::exp2(std::clamp(p.formantSt, -6.0f, 6.0f) / 12.0f);
        if (!p.formantPreserve)
            formant *= std::exp2(lastShift_ / 12.0f); // formants follow the corrected pitch
        for (int c = 0; c < nCh; ++c)
            voice_[static_cast<size_t>(c)].render(o, n, marks_, chRing_[static_cast<size_t>(c)], formant, ctlOf,
                                                  wet_[static_cast<size_t>(c)].data());
    }
    else
    {
        for (int c = 0; c < nCh; ++c)
        {
            if (voice_[static_cast<size_t>(c)].isStarted()) voice_[static_cast<size_t>(c)].reset();
            std::fill(wet_[static_cast<size_t>(c)].begin(), wet_[static_cast<size_t>(c)].begin() + n, 0.0f);
        }
    }

    // "Crystal" voice: the corrected voice one octave up, formants kept (bright, not chipmunk).
    // Only voiced periods are rendered; it fades in/out over 30 ms when switched.
    if (octaveOut != nullptr)
    {
        const bool needOct = p.octaveVoice;
        const float om0 = octMix_;
        const float om1 = needOct ? (std::min)(1.0f, octMix_ + procStep) : (std::max)(0.0f, octMix_ - procStep);
        octMix_ = om1;
        if (needOct || om0 > 0.0f)
        {
            auto octOf = [this](int64_t k)
            {
                auto g = ctl_[static_cast<size_t>(k & (koravox::MarkTracker::kCap - 1))];
                g.shift += 12.0f;
                g.gain = (k >= marks_.oldest() && k < marks_.size() && marks_[k].voiced) ? 1.0f : 0.0f; // no octave consonants
                return g;
            };
            for (int c = 0; c < nCh; ++c)
            {
                auto& ob = oct_[static_cast<size_t>(c)];
                octave_[static_cast<size_t>(c)].render(o, n, marks_, chRing_[static_cast<size_t>(c)], 1.0f, octOf, ob.data());
                for (int i = 0; i < n; ++i)
                {
                    const float t = static_cast<float>(i + 1) / static_cast<float>(n);
                    octaveOut[c][off + i] = ob[static_cast<size_t>(i)] * (om0 + (om1 - om0) * t);
                }
            }
        }
        else
        {
            for (int c = 0; c < nCh; ++c)
            {
                if (octave_[static_cast<size_t>(c)].isStarted()) octave_[static_cast<size_t>(c)].reset();
                std::fill(octaveOut[c] + off, octaveOut[c] + off + n, 0.0f);
            }
        }
    }

    // consonants and breaths pass through untouched (unless the formants are shifted)
    const float lv0 = voicedMix_;
    float lv1 = lv0;
    {
        bool voicedOut = false;
        const int64_t cnt = marks_.size();
        if (cnt > 0)
        {
            const double t = static_cast<double>(o) + 0.5 * n;
            int64_t k = std::clamp(outHint_, marks_.oldest(), cnt - 1);
            while (k + 1 < cnt && std::fabs(marks_[k + 1].pos - t) <= std::fabs(marks_[k].pos - t)) ++k;
            outHint_ = k;
            voicedOut = marks_[k].voiced;
        }
        const float target = (voicedOut || std::fabs(p.formantSt) > 0.01f) ? 1.0f : 0.0f;
        const float step = static_cast<float>(n) / (0.006f * fsr);
        lv1 = target > lv0 ? (std::min)(target, lv0 + step) : (std::max)(target, lv0 - step);
        voicedMix_ = lv1;
    }

    for (int c = 0; c < nCh; ++c)
    {
        auto& dl = dryDelay_[static_cast<size_t>(c)];
        const float* wet = wet_[static_cast<size_t>(c)].data();
        float* x = ch[c] + off;
        for (int i = 0; i < n; ++i)
        {
            const float t = static_cast<float>(i + 1) / static_cast<float>(n);
            dl.push(x[i]);
            const float dry = dl.readInt(latency_ + 1);
            const float pm = (pm0 + (pm1 - pm0) * t) * (lv0 + (lv1 - lv0) * t);
            x[i] = dry + (wet[i] - dry) * pm;
        }
    }
}

} // namespace yowell::dsp
