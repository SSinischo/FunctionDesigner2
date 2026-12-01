#include "SynthEngine.h"

#include <cmath>

namespace fd2
{

//==============================================================================
TableExchange::TableExchange()
{
    retired.reserve (32);
}

void TableExchange::publish (std::shared_ptr<const Wavetable> table)
{
    std::shared_ptr<const Wavetable> replaced;
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        replaced = std::move (pending);
        pending = std::move (table);
    }
    // `replaced` (a table the audio thread never saw) is freed here, on the publishing thread.
}

void TableExchange::collectGarbage()
{
    std::vector<std::shared_ptr<const Wavetable>> toFree;
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        toFree.swap (retired);
        retired.reserve (32);
    }
}

bool TableExchange::tryTake (std::shared_ptr<const Wavetable>& current, std::shared_ptr<const Wavetable>& previous)
{
    const juce::SpinLock::ScopedTryLockType tl (lock);

    if (! tl.isLocked() || pending == nullptr || retired.size() >= retired.capacity())
        return false;

    retired.push_back (std::move (previous)); // never frees: capacity was reserved
    previous = std::move (current);
    current = std::move (pending);
    return true;
}

//==============================================================================
namespace
{
    inline float nextRandomBipolar (uint32_t& state) noexcept
    {
        state = state * 1664525u + 1013904223u;
        return ((float) (state >> 8) / 8388608.0f) - 1.0f;
    }

    inline double polyBlep (double t, double dt) noexcept
    {
        if (dt <= 0.0)
            return 0.0;
        if (t < dt)
        {
            const double x = t / dt;
            return x + x - x * x - 1.0;
        }
        if (t > 1.0 - dt)
        {
            const double x = (t - 1.0) / dt;
            return x * x + x + x + 1.0;
        }
        return 0.0;
    }

    inline float subSample (double phase, double inc, int shape) noexcept
    {
        switch (shape)
        {
            case 1: // Triangle
                return (float) (1.0 - 4.0 * std::abs (phase - 0.5));
            case 2: // Saw (PolyBLEP)
                return (float) (2.0 * phase - 1.0 - polyBlep (phase, inc));
            case 3: // Square (PolyBLEP)
            {
                double v = phase < 0.5 ? 1.0 : -1.0;
                v += polyBlep (phase, inc);
                double p2 = phase + 0.5;
                if (p2 >= 1.0) p2 -= 1.0;
                v -= polyBlep (p2, inc);
                return (float) v;
            }
            default: // Sine
                return (float) std::sin (juce::MathConstants<double>::twoPi * phase);
        }
    }

    inline float processSvfStage (float x, float& ic1, float& ic2,
                                  float k, float a1, float a2, float a3, int mode) noexcept
    {
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        if (std::abs (ic1) < 1.0e-20f) ic1 = 0.0f;
        if (std::abs (ic2) < 1.0e-20f) ic2 = 0.0f;

        switch (mode)
        {
            case 1: // LP 12
            case 2: // LP 24
                return v2;
            case 3: // HP 12
                return x - k * v1 - v2;
            case 4: // BP 12
                return v1;
            case 5: // Notch
                return x - k * v1;
            default:
                return x;
        }
    }

    SynthEngine::UnisonLayout layoutFor (int count, float detuneCents, float spread, float blend, int mode)
    {
        SynthEngine::UnisonLayout l;
        const float sideWeight = std::clamp (blend, 0.0f, 1.0f);
        float weightSqSum = 0.0f;

        for (int u = 0; u < count; ++u)
        {
            const double pos = count > 1 ? (double) u / (count - 1) * 2.0 - 1.0 : 0.0; // -1..1

            double cents = pos * detuneCents * 0.5;
            if (mode == 1) // Super: nonlinear supersaw curve (tight core, wide edges)
            {
                cents = (0.35 * pos + 0.65 * pos * pos * pos) * detuneCents * 0.5;
            }
            else if (mode == 2 && count > 1) // Octave stack
            {
                const int m = u % 3;
                const double octOffset = m == 1 ? 1200.0 : (m == 2 ? -1200.0 : 0.0);
                cents = octOffset + pos * detuneCents * 0.35;
            }
            else if (mode == 3 && count > 1) // Fifth stack
            {
                const int m = u % 3;
                const double fifthOffset = m == 1 ? 700.0 : (m == 2 ? 1200.0 : 0.0);
                cents = fifthOffset + pos * detuneCents * 0.35;
            }

            l.ratio[(size_t) u] = std::pow (2.0, cents / 1200.0);

            // Center voice(s) stay at full weight; outer voices scale with unisonBlend
            const bool isCenter = (count == 1)
                               || ((count & 1) == 1 && u == count / 2)
                               || ((count & 1) == 0 && (u == count / 2 - 1 || u == count / 2));
            const float weight = isCenter ? 1.0f : sideWeight;
            weightSqSum += weight * weight;

            const double pan = count > 1 ? pos * spread : 0.0;
            const double angle = (pan + 1.0) * 0.25 * juce::MathConstants<double>::pi;
            l.left[(size_t) u] = (float) (std::cos (angle) * juce::MathConstants<double>::sqrt2) * weight;
            l.right[(size_t) u] = (float) (std::sin (angle) * juce::MathConstants<double>::sqrt2) * weight;
        }
        l.norm = 1.0f / std::sqrt (std::max (1.0f, weightSqSum));
        return l;
    }

    /** The effect setting a frame route moves, or nullptr for the filter targets (and None). */
    float* fxField (FxSettings& fx, FrameTarget t) noexcept
    {
        switch (t)
        {
            case FrameTarget::DistDrive:      return &fx.distDrive;
            case FrameTarget::DistTone:       return &fx.distTone;
            case FrameTarget::DistMix:        return &fx.distMix;
            case FrameTarget::ChorusMix:      return &fx.chorusMix;
            case FrameTarget::ChorusRate:     return &fx.chorusRate;
            case FrameTarget::ChorusDepth:    return &fx.chorusDepth;
            case FrameTarget::ChorusFeedback: return &fx.chorusFeedback;
            case FrameTarget::ChorusDelay:    return &fx.chorusDelayMs;
            case FrameTarget::PhaserMix:      return &fx.phaserMix;
            case FrameTarget::PhaserRate:     return &fx.phaserRate;
            case FrameTarget::PhaserDepth:    return &fx.phaserDepth;
            case FrameTarget::PhaserFeedback: return &fx.phaserFeedback;
            case FrameTarget::PhaserFreq:     return &fx.phaserFreq;
            case FrameTarget::DelayMix:       return &fx.delayMix;
            case FrameTarget::DelayTime:      return &fx.delayTimeMs;
            case FrameTarget::DelayFeedback:  return &fx.delayFeedback;
            case FrameTarget::DelayTone:      return &fx.delayTone;
            case FrameTarget::ReverbMix:      return &fx.reverbMix;
            case FrameTarget::ReverbSize:     return &fx.reverbSize;
            case FrameTarget::ReverbDamp:     return &fx.reverbDamp;
            case FrameTarget::ReverbWidth:    return &fx.reverbWidth;
            case FrameTarget::StereoWidth:    return &fx.stereoWidth;
            case FrameTarget::FilterCutoff:
            case FrameTarget::FilterReso:
            case FrameTarget::None:
            case FrameTarget::Count:
                break;
        }
        return nullptr;
    }

    struct FramePair
    {
        int f0 = 0, f1 = 0;
        float frac = 0.0f;
    };

    inline FramePair framesFor (const Wavetable& t, float position) noexcept
    {
        const float fpos = position * (float) (t.numFrames - 1);
        FramePair p;
        p.f0 = juce::jlimit (0, t.numFrames - 1, (int) fpos);
        p.f1 = std::min (p.f0 + 1, t.numFrames - 1);
        p.frac = fpos - (float) p.f0;
        return p;
    }

    inline float readTable (const Wavetable& t, int level, const FramePair& fp, double phase) noexcept
    {
        const int size = Wavetable::size (level);
        const double idx = phase * size;
        const int i0 = std::min ((int) idx, size - 1);
        const float frac = (float) (idx - i0);

        const float* a = t.frame (level, fp.f0);
        const float* b = t.frame (level, fp.f1);
        const float sa = a[i0] + frac * (a[i0 + 1] - a[i0]);
        const float sb = b[i0] + frac * (b[i0 + 1] - b[i0]);
        return sa + fp.frac * (sb - sa);
    }
} // namespace

SynthEngine::SynthEngine() = default;

void SynthEngine::prepare (double sr, int maxBlockSize)
{
    sampleRate = sr > 0.0 ? sr : 44100.0;
    monoScratch.assign ((size_t) std::max (maxBlockSize, 8192), 0.0f);
    effects.prepare (sampleRate, maxBlockSize);

    for (auto& v : voices)
    {
        v.ampEnv.setSampleRate (sampleRate);
        v.modEnv.setSampleRate (sampleRate);
    }

    reset();
}

void SynthEngine::reset()
{
    for (auto& v : voices)
    {
        v.active = false;
        v.keyDown = false;
        v.sustained = false;
        v.ampEnv.reset();
        v.modEnv.reset();
        v.svfIc1L[0] = v.svfIc1L[1] = v.svfIc2L[0] = v.svfIc2L[1] = 0.0f;
        v.svfIc1R[0] = v.svfIc1R[1] = v.svfIc2R[0] = v.svfIc2R[1] = 0.0f;
    }

    effects.reset();
    fxFrameKnown = false;
    fxFrameShown = -1.0f;
    heldCount = 0;
    sustainPedal = false;
    pitchBend = 0.0f;
    hasPlayedNote = false;
    liveFrame = -1.0f;
    activeVoices = 0;
}

void SynthEngine::processEffects (float* left, float* right, int numSamples, const EngineSettings& s)
{
    // The effects are shared by every note, so frame routes follow the lead voice (the newest sounding one),
    // like the live variables. When the notes stop it holds, so tails don't jump; before any note it follows the slider.
    const Voice* lead = nullptr;
    for (auto& v : voices)
        if (v.active && (lead == nullptr || v.startOrder > lead->startOrder))
            lead = &v;

    float target = fxFrame;
    if (lead != nullptr)
    {
        target = lead->framePos;
        if (! fxFrameKnown)
            fxFrame = target; // the first note starts there, without a glide
        fxFrameKnown = true;
    }
    else if (! fxFrameKnown)
    {
        target = fxFrame = juce::jlimit (0.0f, 1.0f, s.frame);
    }

    bool routed = false;
    for (const auto& r : s.frameRoutes)
        routed = routed || (r.active() && r.target != FrameTarget::FilterCutoff && r.target != FrameTarget::FilterReso);

    if (! routed)
    {
        fxFrame = target;
        fxFrameShown = fxFrameKnown ? fxFrame : -1.0f;
        effects.process (left, right, numSamples, s.fx);
        return;
    }

    // A short glide (about 15 ms) towards the lead voice, with the settings updated every 32 samples.
    const float start = fxFrame;
    const float end = target + (start - target) * std::exp ((float) -numSamples / (0.015f * (float) sampleRate));
    constexpr int chunk = 32;

    for (int pos = 0; pos < numSamples; pos += chunk)
    {
        const int len = std::min (chunk, numSamples - pos);
        const float frame = start + (end - start) * (float) (pos + len) / (float) numSamples;

        FxSettings fx = s.fx;
        for (const auto& r : s.frameRoutes)
            if (r.active())
                if (float* field = fxField (fx, r.target))
                    *field = r.valueAt (frame);

        effects.process (left + pos, right + pos, len, fx);
    }

    fxFrame = end;
    fxFrameShown = fxFrameKnown ? fxFrame : -1.0f;
}

LiveValues SynthEngine::liveValues() const noexcept
{
    LiveValues l;
    l.note = leadNote.load();
    l.velocity = leadVelocity.load();
    l.env = leadEnv.load();
    l.lfo = leadLfo.load();
    l.wheel = wheel.load();
    return l;
}

float SynthEngine::lfoShapeValue (double phase, int shape, float holdValue) const noexcept
{
    switch (shape)
    {
        case 1:  return (float) (1.0 - 4.0 * std::abs (phase - 0.5));         // triangle
        case 2:  return (float) (2.0 * phase - 1.0);                          // saw up
        case 3:  return phase < 0.5 ? 1.0f : -1.0f;                           // square
        case 4:  return (float) (1.0 - 2.0 * phase);                          // saw down
        case 5:  return holdValue;                                            // sample & hold
        default: return (float) std::sin (juce::MathConstants<double>::twoPi * phase);
    }
}

void SynthEngine::updateVoiceControl (Voice& v, const EngineSettings& s, int unison)
{
    const double lfoPhase = s.lfoRetrigger ? v.lfoPhase : globalLfoPhase;
    const float holdVal = s.lfoRetrigger ? v.lfoHold : globalLfoHold;
    v.lfoValue = lfoShapeValue (lfoPhase, s.lfoShape, holdVal);

    // Glide (both mono and poly): move the pitch towards the target note.
    if (s.glide > 0.0005f)
    {
        const double coeff = 1.0 - std::exp (-16.0 / (s.glide * sampleRate));
        v.pitch += ((double) v.note - v.pitch) * coeff;
    }
    else
    {
        v.pitch = v.note;
    }

    float frame = s.frame
                + s.envToFrame * v.modEnvValue
                + s.lfoToFrame * v.lfoValue * 0.5f
                + s.velToFrame * v.velocity
                + s.noteToFrame * ((float) v.pitch - 60.0f) / 48.0f
                + s.wheelToFrame * wheel.load (std::memory_order_relaxed);

    v.framePos = juce::jlimit (0.0f, 1.0f, frame);

    const double tunedPitch = v.pitch
                            + (double) s.octave * 12.0
                            + (double) s.fineTune / 100.0
                            + (double) pitchBend * (double) s.pitchBendRange;
    const double base = 440.0 * std::pow (2.0, (tunedPitch - 69.0) / 12.0);

    for (int u = 0; u < unison; ++u)
    {
        const double freq = base * layout.ratio[(size_t) u];
        v.increment[(size_t) u] = freq / sampleRate;
        v.level[(size_t) u] = Wavetable::levelForFrequency (freq, sampleRate);
    }

    if (s.subLevel > 0.0005f)
    {
        const double subFreq = base * std::pow (2.0, (double) s.subOctave);
        v.subIncrement = subFreq / sampleRate;
    }

    if (s.filterType > 0)
    {
        // Frame routes to the filter follow this voice's own frame position.
        float cutoff = s.filterCutoff, reso = s.filterReso;
        for (const auto& r : s.frameRoutes)
        {
            if (! r.active())
                continue;
            if (r.target == FrameTarget::FilterCutoff)
                cutoff = r.valueAt (v.framePos);
            else if (r.target == FrameTarget::FilterReso)
                reso = r.valueAt (v.framePos);
        }

        const double envOct = (double) s.filterEnv * (double) v.modEnvValue * 6.0;
        const double lfoOct = (double) s.filterLfo * (double) v.lfoValue * 4.0;
        const double keyOct = (double) s.filterKey * ((v.pitch - 60.0) / 12.0);
        const double modulated = (double) cutoff * std::pow (2.0, envOct + lfoOct + keyOct);
        const double fc = std::clamp (modulated, 20.0, 0.45 * sampleRate);

        const float svfG = (float) std::tan (juce::MathConstants<double>::pi * fc / sampleRate);
        v.svfK = std::max (0.08f, 2.0f * (1.0f - std::clamp (reso, 0.0f, 0.95f)));
        v.svfA1 = 1.0f / (1.0f + svfG * (svfG + v.svfK));
        v.svfA2 = svfG * v.svfA1;
        v.svfA3 = svfG * v.svfA2;
    }
}

void SynthEngine::startVoice (Voice& v, int note, float velocity, const EngineSettings& s)
{
    v.active = true;
    v.note = note;
    v.pitch = (s.glide > 0.0005f && hasPlayedNote) ? lastPlayedPitch : (double) note;
    lastPlayedPitch = (double) note;
    hasPlayedNote = true;
    v.velocity = velocity;
    v.keyDown = true;
    v.sustained = false;
    v.startOrder = ++noteCounter;
    v.lfoPhase = 0.0;
    v.lfoSeed = (uint32_t) (noteCounter * 747796405u + 2891336453u);
    v.lfoHold = nextRandomBipolar (v.lfoSeed);
    v.subPhase = 0.0;

    v.svfIc1L[0] = v.svfIc1L[1] = v.svfIc2L[0] = v.svfIc2L[1] = 0.0f;
    v.svfIc1R[0] = v.svfIc1R[1] = v.svfIc2R[0] = v.svfIc2R[1] = 0.0f;

    const int unison = juce::jlimit (1, kMaxUnison, s.unisonVoices);
    const double phaseRand = std::clamp ((double) s.unisonPhase, 0.0, 1.0);
    juce::Random rng ((juce::int64) noteCounter * 7919);
    for (int u = 0; u < kMaxUnison; ++u)
        v.phase[(size_t) u] = unison > 1 ? rng.nextDouble() * phaseRand : 0.0;

    v.ampEnv.reset();
    v.modEnv.reset();
    v.ampEnv.noteOn();
    v.modEnv.noteOn();
    v.modEnvValue = 0.0f;
    updateVoiceControl (v, s, unison);
}

void SynthEngine::releaseVoice (Voice& v)
{
    v.keyDown = false;

    if (sustainPedal)
    {
        v.sustained = true;
    }
    else
    {
        v.ampEnv.noteOff();
        v.modEnv.noteOff();
    }
}

void SynthEngine::noteOn (int note, float velocity, const EngineSettings& s)
{
    const int limit = juce::jlimit (1, kMaxVoices, s.maxVoices);
    Voice* target = nullptr;

    for (int i = 0; i < limit; ++i)
        if (! voices[(size_t) i].active) { target = &voices[(size_t) i]; break; }

    if (target == nullptr)
    {
        // Steal: prefer the oldest released voice, otherwise the oldest voice.
        for (int i = 0; i < limit; ++i)
        {
            auto& v = voices[(size_t) i];
            if (! v.keyDown && ! v.sustained && (target == nullptr || v.startOrder < target->startOrder))
                target = &v;
        }

        if (target == nullptr)
        {
            for (int i = 0; i < limit; ++i)
            {
                auto& v = voices[(size_t) i];
                if (target == nullptr || v.startOrder < target->startOrder)
                    target = &v;
            }
        }
    }

    startVoice (*target, note, velocity, s);
}

void SynthEngine::noteOff (int note)
{
    for (auto& v : voices)
        if (v.active && v.keyDown && v.note == note)
            releaseVoice (v);
}

void SynthEngine::monoNoteOn (int note, float velocity, const EngineSettings& s)
{
    // Keep a stack of held notes so releasing the newest returns to the one before (last-note priority).
    int write = 0;
    for (int i = 0; i < heldCount; ++i)
        if (heldNotes[(size_t) i] != note)
            heldNotes[(size_t) write++] = heldNotes[(size_t) i];
    heldCount = write;
    if (heldCount < (int) heldNotes.size())
        heldNotes[(size_t) heldCount++] = note;

    auto& v = voices[0];
    const bool legato = (voiceModeState == 1);

    if (legato && v.active && v.keyDown)
    {
        // Mono Legato: change pitch (gliding if set) without restarting the envelopes.
        v.note = note;
        lastPlayedPitch = (double) note;
        v.velocity = velocity;
        v.startOrder = ++noteCounter;
        return;
    }

    const double previousPitch = v.pitch;
    const bool wasSounding = v.active;
    startVoice (v, note, velocity, s);

    if (wasSounding && s.glide > 0.0005f)
        v.pitch = previousPitch;
}

void SynthEngine::monoNoteOff (int note)
{
    int write = 0;
    for (int i = 0; i < heldCount; ++i)
        if (heldNotes[(size_t) i] != note)
            heldNotes[(size_t) write++] = heldNotes[(size_t) i];
    heldCount = write;

    auto& v = voices[0];
    if (! v.active || ! v.keyDown || v.note != note)
        return;

    if (heldCount > 0)
    {
        v.note = heldNotes[(size_t) (heldCount - 1)]; // fall back to the previous held note
        lastPlayedPitch = (double) v.note;
        if (voiceModeState == 2) // Mono Retrig: retrigger envelopes on fallback
        {
            v.ampEnv.noteOn();
            v.modEnv.noteOn();
        }
    }
    else
    {
        releaseVoice (v);
    }
}

void SynthEngine::handleMidi (const juce::MidiMessage& m, const EngineSettings& s)
{
    const bool isMono = (voiceModeState > 0);

    if (m.isNoteOn())
    {
        if (isMono)
            monoNoteOn (m.getNoteNumber(), m.getFloatVelocity(), s);
        else
            noteOn (m.getNoteNumber(), m.getFloatVelocity(), s);
    }
    else if (m.isNoteOff())
    {
        if (isMono)
            monoNoteOff (m.getNoteNumber());
        else
            noteOff (m.getNoteNumber());
    }
    else if (m.isPitchWheel())
    {
        pitchBend = (float) (m.getPitchWheelValue() - 8192) / 8192.0f;
    }
    else if (m.isController())
    {
        const int cc = m.getControllerNumber();

        if (cc == 1)
        {
            wheel = (float) m.getControllerValue() / 127.0f;
        }
        else if (cc == 64)
        {
            sustainPedal = m.getControllerValue() >= 64;

            if (! sustainPedal)
            {
                for (auto& v : voices)
                {
                    if (v.active && v.sustained)
                    {
                        v.sustained = false;
                        v.ampEnv.noteOff();
                        v.modEnv.noteOff();
                    }
                }
            }
        }
        else if (cc == 120 || cc == 123)
        {
            heldCount = 0;
            for (auto& v : voices)
            {
                if (v.active)
                {
                    v.keyDown = false;
                    v.sustained = false;
                    v.ampEnv.noteOff();
                    v.modEnv.noteOff();
                }
            }
        }
    }
    else if (m.isAllNotesOff() || m.isAllSoundOff())
    {
        reset();
    }
}

void SynthEngine::renderVoices (float* left, float* right, int start, int count, const EngineSettings& s)
{
    if (current == nullptr || count <= 0)
        return;

    const int unison = juce::jlimit (1, kMaxUnison, s.unisonVoices);
    const Wavetable& table = *current;
    const Wavetable* old = previous.get();
    const double lfoIncrement = (double) s.lfoRate * 16.0 / sampleRate;
    const bool hasSub = s.subLevel > 0.0005f;
    const bool hasFilter = s.filterType > 0;
    const bool hasDrive = hasFilter && s.filterDrive > 0.001f;
    const float driveGain = 1.0f + s.filterDrive * 4.0f;
    const float driveNorm = hasDrive ? 1.0f / std::tanh (driveGain) : 1.0f;
    const float velSens = std::clamp (s.velToAmp, 0.0f, 1.0f);

    for (auto& v : voices)
    {
        if (! v.active)
            continue;

        for (int i = 0; i < count; ++i)
        {
            if ((i & 15) == 0)
            {
                v.lfoPhase += lfoIncrement;
                if (v.lfoPhase >= 1.0)
                {
                    v.lfoPhase -= std::floor (v.lfoPhase);
                    v.lfoHold = nextRandomBipolar (v.lfoSeed);
                }
                updateVoiceControl (v, s, unison);
            }

            const float amp = v.ampEnv.getNextSample();
            v.modEnvValue = v.modEnv.getNextSample();

            if (! v.ampEnv.isActive())
            {
                v.active = false;
                break;
            }

            const int globalIndex = fadePos + start + i;
            const float fade = (old != nullptr && globalIndex < kFadeLength) ? (float) globalIndex / kFadeLength : 1.0f;

            // Each table may have its own frame count, so frame indices are worked out per table.
            const auto fp = framesFor (table, v.framePos);
            const auto oldFp = fade < 1.0f ? framesFor (*old, v.framePos) : FramePair {};

            float sumL = 0.0f, sumR = 0.0f;

            for (int u = 0; u < unison; ++u)
            {
                double& ph = v.phase[(size_t) u];
                const int level = v.level[(size_t) u];

                float sample = readTable (table, level, fp, ph);

                if (fade < 1.0f)
                {
                    const float oldSample = readTable (*old, level, oldFp, ph);
                    sample = oldSample + fade * (sample - oldSample);
                }

                sumL += sample * layout.left[(size_t) u];
                sumR += sample * layout.right[(size_t) u];

                ph += v.increment[(size_t) u];
                if (ph >= 1.0)
                    ph -= std::floor (ph);
            }

            sumL *= layout.norm;
            sumR *= layout.norm;

            if (hasSub)
            {
                const float sub = subSample (v.subPhase, v.subIncrement, s.subShape) * s.subLevel;
                sumL += sub;
                sumR += sub;
                v.subPhase += v.subIncrement;
                if (v.subPhase >= 1.0)
                    v.subPhase -= std::floor (v.subPhase);
            }

            if (hasFilter)
            {
                if (hasDrive)
                {
                    sumL = std::tanh (sumL * driveGain) * driveNorm;
                    sumR = std::tanh (sumR * driveGain) * driveNorm;
                }

                sumL = processSvfStage (sumL, v.svfIc1L[0], v.svfIc2L[0], v.svfK, v.svfA1, v.svfA2, v.svfA3, s.filterType);
                sumR = processSvfStage (sumR, v.svfIc1R[0], v.svfIc2R[0], v.svfK, v.svfA1, v.svfA2, v.svfA3, s.filterType);

                if (s.filterType == 2) // 24 dB/oct LP: cascade second stage
                {
                    sumL = processSvfStage (sumL, v.svfIc1L[1], v.svfIc2L[1], v.svfK, v.svfA1, v.svfA2, v.svfA3, 1);
                    sumR = processSvfStage (sumR, v.svfIc1R[1], v.svfIc2R[1], v.svfK, v.svfA1, v.svfA2, v.svfA3, 1);
                }
            }

            const float gain = amp * ((1.0f - velSens) + velSens * v.velocity);
            left[start + i] += sumL * gain;
            right[start + i] += sumR * gain;
        }
    }
}

void SynthEngine::process (juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi, const EngineSettings& s)
{
    buffer.clear();

    if (s.voiceMode != voiceModeState)
    {
        // Switching between poly and mono: let sounding notes fade out cleanly.
        if ((s.voiceMode > 0) != (voiceModeState > 0))
        {
            for (auto& v : voices)
                if (v.active)
                    releaseVoice (v);
            heldCount = 0;
        }
        voiceModeState = s.voiceMode;
    }

    if (exchange.tryTake (current, previous))
        fadePos = previous != nullptr ? 0 : kFadeLength;

    const int numSamples = buffer.getNumSamples();
    const int unison = juce::jlimit (1, kMaxUnison, s.unisonVoices);
    layout = layoutFor (unison, s.unisonDetune, s.unisonSpread, s.unisonBlend, s.unisonMode);

    const juce::ADSR::Parameters ampParams { s.ampAttack, s.ampDecay, s.ampSustain, s.ampRelease };
    const juce::ADSR::Parameters modParams { s.modAttack, s.modDecay, s.modSustain, s.modRelease };
    for (auto& v : voices)
    {
        v.ampEnv.setParameters (ampParams);
        v.modEnv.setParameters (modParams);
    }

    float* left = buffer.getWritePointer (0);
    float* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;

    juce::HeapBlock<float> oversizeScratch; // only if the host exceeds the size it promised
    if (right == nullptr)
    {
        if ((size_t) numSamples <= monoScratch.size())
        {
            right = monoScratch.data();
        }
        else
        {
            oversizeScratch.calloc ((size_t) numSamples);
            right = oversizeScratch.get();
        }
        std::fill_n (right, numSamples, 0.0f);
    }

    int position = 0;
    for (const auto meta : midi)
    {
        const int eventPos = juce::jlimit (0, numSamples, meta.samplePosition);
        renderVoices (left, right, position, eventPos - position, s);
        position = eventPos;
        handleMidi (meta.getMessage(), s);
    }
    renderVoices (left, right, position, numSamples - position, s);

    // Master stereo FX chain (Distortion -> Chorus -> Phaser -> Delay -> Reverb -> Width)
    processEffects (left, right, numSamples, s);

    globalLfoPhase += (double) s.lfoRate * numSamples / sampleRate;
    if (globalLfoPhase >= 1.0)
    {
        globalLfoPhase -= std::floor (globalLfoPhase);
        globalLfoHold = nextRandomBipolar (globalLfoSeed);
    }
    fadePos = std::min (fadePos + numSamples, kFadeLength);

    const float gain = juce::Decibels::decibelsToGain (s.gainDb, -100.0f);

    auto finish = [&] (float* data)
    {
        for (int i = 0; i < numSamples; ++i)
        {
            float x = data[i] * gain;

            if (s.softLimit)
            {
                const float ax = std::abs (x);
                if (ax > 0.8f)
                    x = std::copysign (0.8f + 0.2f * std::tanh ((ax - 0.8f) / 0.2f), x);
            }

            data[i] = juce::jlimit (-1.0f, 1.0f, x); // always protect ears and speakers
        }
    };

    if (buffer.getNumChannels() == 1)
    {
        for (int i = 0; i < numSamples; ++i)
            left[i] = 0.5f * (left[i] + right[i]);
        finish (left);
    }
    else
    {
        finish (left);
        finish (right);
        for (int ch = 2; ch < buffer.getNumChannels(); ++ch)
            buffer.clear (ch, 0, numSamples);
    }

    // Publish state for the UI and for the live formula variables (the lead voice).
    const Voice* newest = nullptr;
    int count = 0;
    for (auto& v : voices)
    {
        if (v.active)
        {
            ++count;
            if (newest == nullptr || v.startOrder > newest->startOrder)
                newest = &v;
        }
    }

    activeVoices = count;
    liveFrame = newest != nullptr ? newest->framePos : -1.0f;

    if (newest != nullptr)
    {
        leadNote = (float) newest->note;
        leadVelocity = newest->velocity;
        leadEnv = newest->modEnvValue;
        leadLfo = newest->lfoValue;
    }
    else
    {
        leadEnv = 0.0f;
        if (! s.lfoRetrigger)
            leadLfo = lfoShapeValue (globalLfoPhase, s.lfoShape, globalLfoHold);
    }
}

} // namespace fd2
