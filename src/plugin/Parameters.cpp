#include "Parameters.h"

namespace fd2::ids
{
juce::String slot (int index)
{
    return "p" + juce::String (index + 1);
}

juce::String frameRouteTarget (int index)
{
    return "fr" + juce::String (index + 1) + "T";
}

juce::String frameRouteAmount (int index)
{
    return "fr" + juce::String (index + 1) + "A";
}
} // namespace fd2::ids

namespace fd2
{

namespace
{
    struct FrameTargetInfo
    {
        const char* paramId;
        const char* name;
    };

    // In FrameTarget order.
    const FrameTargetInfo frameTargets[] = {
        { nullptr, "None" },
        { ids::distDrive, "Dist Drive" }, { ids::distTone, "Dist Tone" }, { ids::distMix, "Dist Mix" },
        { ids::chorusMix, "Chorus Mix" }, { ids::chorusRate, "Chorus Rate" }, { ids::chorusDepth, "Chorus Depth" },
        { ids::chorusFeedback, "Chorus Fdbk" }, { ids::chorusDelay, "Chorus Delay" },
        { ids::phaserMix, "Phaser Mix" }, { ids::phaserRate, "Phaser Rate" }, { ids::phaserDepth, "Phaser Depth" },
        { ids::phaserFeedback, "Phaser Fdbk" }, { ids::phaserFreq, "Phaser Freq" },
        { ids::delayMix, "Delay Mix" }, { ids::delayTime, "Delay Time" }, { ids::delayFeedback, "Delay Fdbk" },
        { ids::delayTone, "Delay Tone" },
        { ids::reverbMix, "Rev Mix" }, { ids::reverbSize, "Rev Size" }, { ids::reverbDamp, "Rev Damp" },
        { ids::reverbWidth, "Rev Width" },
        { ids::stereoWidth, "Width" },
        { ids::fltCutoff, "Cutoff" }, { ids::fltReso, "Reso" },
    };
    static_assert (std::size (frameTargets) == (size_t) FrameTarget::Count, "one entry per FrameTarget");

    using APF = juce::AudioParameterFloat;
    using Range = juce::NormalisableRange<float>;
    using ToText = std::function<juce::String (float, int)>;

    // Readable value text for knobs and the host ("250 ms", "+50%", "-9.0 dB").
    const ToText secondsText = [] (float v, int) { return v < 0.9995f ? juce::String (juce::roundToInt (v * 1000.0f)) + " ms" : juce::String (v, 2) + " s"; };
    const ToText percentText = [] (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; };
    const ToText bipolarText = [] (float v, int) { const int p = juce::roundToInt (v * 100.0f); return (p > 0 ? "+" : "") + juce::String (p) + "%"; };
    const ToText hzText = [] (float v, int)
    {
        if (v >= 10000.0f) return juce::String (v / 1000.0f, 1) + " kHz";
        if (v >= 1000.0f)  return juce::String (v / 1000.0f, 2) + " kHz";
        if (v >= 100.0f)   return juce::String (juce::roundToInt (v)) + " Hz";
        return juce::String (v, v < 10.0f ? 2 : 1) + " Hz";
    };
    const ToText msText = [] (float v, int) { return juce::String (v, v < 10.0f ? 1 : 0) + " ms"; };
    const ToText centsText = [] (float v, int) { return juce::String (juce::roundToInt (v)) + " ct"; };
    const ToText bipolarCentsText = [] (float v, int) { const int c = juce::roundToInt (v); return (c > 0 ? "+" : "") + juce::String (c) + " ct"; };
    const ToText semiText = [] (float v, int) { return juce::String (juce::roundToInt (v)) + " st"; };
    const ToText dbText = [] (float v, int) { return juce::String (v, 1) + " dB"; };
    const ToText plainText = [] (float v, int) { return juce::String (v, 2); };

    float parseValue (const juce::String& text)
    {
        const auto t = text.trim().toLowerCase();
        float v = t.getFloatValue();
        if (t.endsWith ("khz"))
            v *= 1000.0f;
        else if (t.endsWith ("ms"))
            v /= 1000.0f;
        else if (t.endsWith ("%"))
            v /= 100.0f;
        return v;
    }

    float parseMsValue (const juce::String& text)
    {
        const auto t = text.trim().toLowerCase();
        float v = t.getFloatValue();
        if (t.endsWith ("s") && ! t.endsWith ("ms"))
            v *= 1000.0f;
        return v;
    }

    std::unique_ptr<APF> floatParam (const char* id, const char* name, Range range, float def, const ToText& toText)
    {
        return std::make_unique<APF> (juce::ParameterID { id, 1 }, name, range, def,
                                      juce::AudioParameterFloatAttributes()
                                          .withStringFromValueFunction (toText)
                                          .withValueFromStringFunction ([] (const juce::String& t) { return parseValue (t); }));
    }

    std::unique_ptr<APF> msParam (const char* id, const char* name, Range range, float def)
    {
        return std::make_unique<APF> (juce::ParameterID { id, 1 }, name, range, def,
                                      juce::AudioParameterFloatAttributes()
                                          .withStringFromValueFunction (msText)
                                          .withValueFromStringFunction ([] (const juce::String& t) { return parseMsValue (t); }));
    }

    Range timeRange (float maxSeconds)
    {
        Range r (0.0f, maxSeconds);
        r.setSkewForCentre (maxSeconds * 0.08f);
        return r;
    }
} // namespace

const char* frameTargetParamId (FrameTarget t) noexcept
{
    const auto i = (size_t) t;
    return i < std::size (frameTargets) ? frameTargets[i].paramId : nullptr;
}

juce::String frameTargetName (FrameTarget t)
{
    const auto i = (size_t) t;
    return i < std::size (frameTargets) ? frameTargets[i].name : "None";
}

FrameTarget frameTargetForParam (const juce::String& paramId) noexcept
{
    for (size_t i = 1; i < std::size (frameTargets); ++i)
        if (paramId == frameTargets[i].paramId)
            return (FrameTarget) i;
    return FrameTarget::None;
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (floatParam (ids::frame, "Frame", Range (0.0f, 1.0f), 0.0f, plainText));

    layout.add (floatParam (ids::ampA, "Amp Attack", timeRange (5.0f), 0.005f, secondsText));
    layout.add (floatParam (ids::ampD, "Amp Decay", timeRange (5.0f), 0.25f, secondsText));
    layout.add (floatParam (ids::ampS, "Amp Sustain", Range (0.0f, 1.0f), 0.8f, percentText));
    layout.add (floatParam (ids::ampR, "Amp Release", timeRange (8.0f), 0.3f, secondsText));

    layout.add (floatParam (ids::modA, "Mod Env Attack", timeRange (5.0f), 0.8f, secondsText));
    layout.add (floatParam (ids::modD, "Mod Env Decay", timeRange (5.0f), 1.0f, secondsText));
    layout.add (floatParam (ids::modS, "Mod Env Sustain", Range (0.0f, 1.0f), 0.5f, percentText));
    layout.add (floatParam (ids::modR, "Mod Env Release", timeRange (8.0f), 0.5f, secondsText));

    {
        Range r (0.02f, 20.0f);
        r.setSkewForCentre (1.5f);
        layout.add (floatParam (ids::lfoRate, "LFO Rate", r, 1.0f, hzText));
    }
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { ids::lfoShape, 1 }, "LFO Shape",
                                                              juce::StringArray { "Sine", "Triangle", "Saw Up", "Square", "Saw Down", "S&H" }, 0));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { ids::lfoRetrig, 1 }, "LFO Retrigger", true));

    layout.add (floatParam (ids::envToFrame, "Mod Env > Frame", Range (-1.0f, 1.0f), 0.0f, bipolarText));
    layout.add (floatParam (ids::lfoToFrame, "LFO > Frame", Range (-1.0f, 1.0f), 0.0f, bipolarText));
    layout.add (floatParam (ids::velToFrame, "Velocity > Frame", Range (-1.0f, 1.0f), 0.0f, bipolarText));
    layout.add (floatParam (ids::noteToFrame, "Note > Frame", Range (-1.0f, 1.0f), 0.0f, bipolarText));
    layout.add (floatParam (ids::wheelToFrame, "Mod Wheel > Frame", Range (-1.0f, 1.0f), 0.0f, bipolarText));

    // Enhanced Unison
    layout.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { ids::uniVoices, 1 }, "Unison Voices", 1, SynthEngine::kMaxUnison, 1));
    layout.add (floatParam (ids::uniDetune, "Unison Detune", Range (0.0f, 100.0f), 20.0f, centsText));
    layout.add (floatParam (ids::uniSpread, "Unison Spread", Range (0.0f, 1.0f), 0.6f, percentText));
    layout.add (floatParam (ids::uniBlend, "Unison Blend", Range (0.0f, 1.0f), 1.0f, percentText));
    layout.add (floatParam (ids::uniPhase, "Unison Phase", Range (0.0f, 1.0f), 1.0f, percentText));
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { ids::uniMode, 1 }, "Unison Mode",
                                                              juce::StringArray { "Linear", "Super", "Octave", "Fifth" }, 0));

    // Voicing & Tuning
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { ids::voiceMode, 1 }, "Voice Mode",
                                                              juce::StringArray { "Poly", "Mono Legato", "Mono Retrig" }, 0));
    layout.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { ids::maxVoices, 1 }, "Max Voices", 1, SynthEngine::kMaxVoices, SynthEngine::kMaxVoices));
    layout.add (floatParam (ids::glide, "Glide", timeRange (2.0f), 0.0f, secondsText));
    layout.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { ids::octave, 1 }, "Octave", -3, 3, 0));
    layout.add (floatParam (ids::fineTune, "Fine Tune", Range (-100.0f, 100.0f), 0.0f, bipolarCentsText));
    layout.add (floatParam (ids::bendRange, "Pitch Bend Range", Range (1.0f, 24.0f, 1.0f), 2.0f, semiText));
    layout.add (floatParam (ids::velToAmp, "Velocity > Amp", Range (0.0f, 1.0f), 0.75f, percentText));

    // Sub Oscillator
    layout.add (floatParam (ids::subLevel, "Sub Level", Range (0.0f, 1.0f), 0.0f, percentText));
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { ids::subOctave, 1 }, "Sub Octave",
                                                              juce::StringArray { "-2 Oct", "-1 Oct", "0 Oct" }, 1));
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { ids::subShape, 1 }, "Sub Shape",
                                                              juce::StringArray { "Sine", "Triangle", "Saw", "Square" }, 0));

    // Per-Voice Filter
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { ids::fltType, 1 }, "Filter Type",
                                                              juce::StringArray { "Off", "LP 12", "LP 24", "HP 12", "BP 12", "Notch" }, 0));
    {
        Range r (20.0f, 20000.0f);
        r.setSkewForCentre (1200.0f);
        layout.add (floatParam (ids::fltCutoff, "Filter Cutoff", r, 18000.0f, hzText));
    }
    layout.add (floatParam (ids::fltReso, "Filter Resonance", Range (0.0f, 0.95f), 0.1f, percentText));
    layout.add (floatParam (ids::fltDrive, "Filter Drive", Range (0.0f, 1.0f), 0.0f, percentText));
    layout.add (floatParam (ids::fltEnv, "Mod Env > Cutoff", Range (-1.0f, 1.0f), 0.0f, bipolarText));
    layout.add (floatParam (ids::fltLfo, "LFO > Cutoff", Range (-1.0f, 1.0f), 0.0f, bipolarText));
    layout.add (floatParam (ids::fltKey, "Key > Cutoff", Range (0.0f, 1.0f), 0.0f, percentText));

    // FX: Distortion
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { ids::distMode, 1 }, "Distortion Mode",
                                                              juce::StringArray { "Off", "Soft Clip", "Hard Clip", "Tube", "Wavefold", "Bitcrush", "Rectify" }, 0));
    layout.add (floatParam (ids::distDrive, "Distortion Drive", Range (0.0f, 1.0f), 0.4f, percentText));
    layout.add (floatParam (ids::distTone, "Distortion Tone", Range (0.0f, 1.0f), 0.7f, percentText));
    layout.add (floatParam (ids::distMix, "Distortion Mix", Range (0.0f, 1.0f), 0.5f, percentText));

    // FX: Chorus
    layout.add (floatParam (ids::chorusMix, "Chorus Mix", Range (0.0f, 1.0f), 0.0f, percentText));
    {
        Range r (0.05f, 8.0f);
        r.setSkewForCentre (0.8f);
        layout.add (floatParam (ids::chorusRate, "Chorus Rate", r, 0.6f, hzText));
    }
    layout.add (floatParam (ids::chorusDepth, "Chorus Depth", Range (0.0f, 1.0f), 0.5f, percentText));
    layout.add (floatParam (ids::chorusFeedback, "Chorus Feedback", Range (0.0f, 0.75f), 0.2f, percentText));
    layout.add (msParam (ids::chorusDelay, "Chorus Delay", Range (2.0f, 25.0f), 8.0f));

    // FX: Phaser
    layout.add (floatParam (ids::phaserMix, "Phaser Mix", Range (0.0f, 1.0f), 0.0f, percentText));
    {
        Range r (0.05f, 8.0f);
        r.setSkewForCentre (0.7f);
        layout.add (floatParam (ids::phaserRate, "Phaser Rate", r, 0.5f, hzText));
    }
    layout.add (floatParam (ids::phaserDepth, "Phaser Depth", Range (0.0f, 1.0f), 0.6f, percentText));
    layout.add (floatParam (ids::phaserFeedback, "Phaser Feedback", Range (-0.85f, 0.85f), 0.4f, bipolarText));
    {
        Range r (100.0f, 4000.0f);
        r.setSkewForCentre (700.0f);
        layout.add (floatParam (ids::phaserFreq, "Phaser Frequency", r, 800.0f, hzText));
    }

    // FX: Delay
    layout.add (floatParam (ids::delayMix, "Delay Mix", Range (0.0f, 1.0f), 0.0f, percentText));
    {
        Range r (10.0f, 1500.0f);
        r.setSkewForCentre (300.0f);
        layout.add (msParam (ids::delayTime, "Delay Time", r, 350.0f));
    }
    layout.add (floatParam (ids::delayFeedback, "Delay Feedback", Range (0.0f, 0.90f), 0.4f, percentText));
    layout.add (floatParam (ids::delayTone, "Delay Tone", Range (0.0f, 1.0f), 0.65f, percentText));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { ids::delayPingPong, 1 }, "Delay Ping-Pong", false));

    // FX: Reverb
    layout.add (floatParam (ids::reverbMix, "Reverb Mix", Range (0.0f, 1.0f), 0.0f, percentText));
    layout.add (floatParam (ids::reverbSize, "Reverb Size", Range (0.0f, 1.0f), 0.55f, percentText));
    layout.add (floatParam (ids::reverbDamp, "Reverb Damping", Range (0.0f, 1.0f), 0.45f, percentText));
    layout.add (floatParam (ids::reverbWidth, "Reverb Width", Range (0.0f, 1.0f), 1.0f, percentText));

    // Master Output
    layout.add (floatParam (ids::gain, "Gain", Range (-48.0f, 6.0f), -9.0f, dbText));
    layout.add (floatParam (ids::stereoWidth, "Stereo Width", Range (0.0f, 2.0f), 1.0f, percentText));

    for (int i = 0; i < kNumParamSlots; ++i)
        layout.add (std::make_unique<APF> (juce::ParameterID { ids::slot (i), 1 }, "Param " + juce::String (i + 1),
                                           Range (0.0f, 1.0f), 0.5f));

    // Frame routes: the frame position moving FX and filter knobs.
    {
        juce::StringArray targetNames;
        for (auto& t : frameTargets)
            targetNames.add (t.name);

        for (int i = 0; i < kNumFrameRoutes; ++i)
        {
            const auto n = juce::String (i + 1);
            layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { ids::frameRouteTarget (i), 1 },
                                                                      "Frame Route " + n + " Target", targetNames, 0));
            layout.add (floatParam (ids::frameRouteAmount (i).toRawUTF8(), ("Frame Route " + n + " Amount").toRawUTF8(),
                                    Range (-1.0f, 1.0f), 0.0f, bipolarText));
        }
    }

    return layout;
}

void ParameterCache::init (juce::AudioProcessorValueTreeState& s)
{
    auto get = [&] (const juce::String& id)
    {
        auto* p = s.getRawParameterValue (id);
        jassert (p != nullptr);
        return p;
    };

    frame = get (ids::frame);
    ampA = get (ids::ampA); ampD = get (ids::ampD); ampS = get (ids::ampS); ampR = get (ids::ampR);
    modA = get (ids::modA); modD = get (ids::modD); modS = get (ids::modS); modR = get (ids::modR);
    lfoRate = get (ids::lfoRate); lfoShape = get (ids::lfoShape); lfoRetrig = get (ids::lfoRetrig);
    envToFrame = get (ids::envToFrame); lfoToFrame = get (ids::lfoToFrame); velToFrame = get (ids::velToFrame);
    noteToFrame = get (ids::noteToFrame); wheelToFrame = get (ids::wheelToFrame);

    uniVoices = get (ids::uniVoices); uniDetune = get (ids::uniDetune); uniSpread = get (ids::uniSpread);
    uniBlend = get (ids::uniBlend); uniPhase = get (ids::uniPhase); uniMode = get (ids::uniMode);

    voiceMode = get (ids::voiceMode); maxVoices = get (ids::maxVoices); glide = get (ids::glide);
    octave = get (ids::octave); fineTune = get (ids::fineTune);
    bendRange = get (ids::bendRange); velToAmp = get (ids::velToAmp);

    subLevel = get (ids::subLevel); subOctave = get (ids::subOctave); subShape = get (ids::subShape);

    fltType = get (ids::fltType); fltCutoff = get (ids::fltCutoff); fltReso = get (ids::fltReso);
    fltDrive = get (ids::fltDrive); fltEnv = get (ids::fltEnv);
    fltLfo = get (ids::fltLfo); fltKey = get (ids::fltKey);

    distMode = get (ids::distMode); distDrive = get (ids::distDrive);
    distTone = get (ids::distTone); distMix = get (ids::distMix);

    chorusMix = get (ids::chorusMix); chorusRate = get (ids::chorusRate); chorusDepth = get (ids::chorusDepth);
    chorusFeedback = get (ids::chorusFeedback); chorusDelay = get (ids::chorusDelay);

    phaserMix = get (ids::phaserMix); phaserRate = get (ids::phaserRate); phaserDepth = get (ids::phaserDepth);
    phaserFeedback = get (ids::phaserFeedback); phaserFreq = get (ids::phaserFreq);

    delayMix = get (ids::delayMix); delayTime = get (ids::delayTime); delayFeedback = get (ids::delayFeedback);
    delayTone = get (ids::delayTone); delayPingPong = get (ids::delayPingPong);

    reverbMix = get (ids::reverbMix); reverbSize = get (ids::reverbSize);
    reverbDamp = get (ids::reverbDamp); reverbWidth = get (ids::reverbWidth);

    gain = get (ids::gain); stereoWidth = get (ids::stereoWidth);

    for (int i = 0; i < kNumParamSlots; ++i)
        slots[(size_t) i] = get (ids::slot (i));

    for (int i = 0; i < kNumFrameRoutes; ++i)
    {
        routeTarget[(size_t) i] = get (ids::frameRouteTarget (i));
        routeAmount[(size_t) i] = get (ids::frameRouteAmount (i));
    }

    for (size_t t = 1; t < (size_t) FrameTarget::Count; ++t)
    {
        const char* id = frameTargetParamId ((FrameTarget) t);
        targetValue[t] = get (id);
        auto* p = dynamic_cast<juce::RangedAudioParameter*> (s.getParameter (id));
        jassert (p != nullptr);
        targetRange[t] = p != nullptr ? &p->getNormalisableRange() : nullptr;
    }
}

EngineSettings ParameterCache::read (bool softLimit) const
{
    EngineSettings e;
    e.frame = frame->load();
    e.ampAttack = ampA->load(); e.ampDecay = ampD->load(); e.ampSustain = ampS->load(); e.ampRelease = ampR->load();
    e.modAttack = modA->load(); e.modDecay = modD->load(); e.modSustain = modS->load(); e.modRelease = modR->load();
    e.lfoRate = lfoRate->load();
    e.lfoShape = (int) lfoShape->load();
    e.lfoRetrigger = lfoRetrig->load() > 0.5f;
    e.envToFrame = envToFrame->load(); e.lfoToFrame = lfoToFrame->load(); e.velToFrame = velToFrame->load();
    e.noteToFrame = noteToFrame->load(); e.wheelToFrame = wheelToFrame->load();

    e.unisonVoices = (int) uniVoices->load();
    e.unisonDetune = uniDetune->load();
    e.unisonSpread = uniSpread->load();
    e.unisonBlend = uniBlend->load();
    e.unisonPhase = uniPhase->load();
    e.unisonMode = (int) uniMode->load();

    e.voiceMode = (int) voiceMode->load();
    e.maxVoices = (int) maxVoices->load();
    e.glide = glide->load();
    e.octave = (int) octave->load();
    e.fineTune = fineTune->load();
    e.pitchBendRange = bendRange->load();
    e.velToAmp = velToAmp->load();

    e.subLevel = subLevel->load();
    e.subOctave = (int) subOctave->load() - 2; // choice 0 -> -2, 1 -> -1, 2 -> 0
    e.subShape = (int) subShape->load();

    e.filterType = (int) fltType->load();
    e.filterCutoff = fltCutoff->load();
    e.filterReso = fltReso->load();
    e.filterDrive = fltDrive->load();
    e.filterEnv = fltEnv->load();
    e.filterLfo = fltLfo->load();
    e.filterKey = fltKey->load();

    e.fx.distMode = (int) distMode->load();
    e.fx.distDrive = distDrive->load();
    e.fx.distTone = distTone->load();
    e.fx.distMix = distMix->load();

    e.fx.chorusMix = chorusMix->load();
    e.fx.chorusRate = chorusRate->load();
    e.fx.chorusDepth = chorusDepth->load();
    e.fx.chorusFeedback = chorusFeedback->load();
    e.fx.chorusDelayMs = chorusDelay->load();

    e.fx.phaserMix = phaserMix->load();
    e.fx.phaserRate = phaserRate->load();
    e.fx.phaserDepth = phaserDepth->load();
    e.fx.phaserFeedback = phaserFeedback->load();
    e.fx.phaserFreq = phaserFreq->load();

    e.fx.delayMix = delayMix->load();
    e.fx.delayTimeMs = delayTime->load();
    e.fx.delayFeedback = delayFeedback->load();
    e.fx.delayTone = delayTone->load();
    e.fx.delayPingPong = delayPingPong->load() > 0.5f;

    e.fx.reverbMix = reverbMix->load();
    e.fx.reverbSize = reverbSize->load();
    e.fx.reverbDamp = reverbDamp->load();
    e.fx.reverbWidth = reverbWidth->load();

    e.fx.stereoWidth = stereoWidth->load();

    e.gainDb = gain->load();
    e.softLimit = softLimit;

    for (int i = 0; i < kNumFrameRoutes; ++i)
    {
        auto& r = e.frameRoutes[(size_t) i];
        const int t = (int) routeTarget[(size_t) i]->load();
        if (t <= 0 || t >= (int) FrameTarget::Count || targetRange[(size_t) t] == nullptr)
            continue;

        r.target = (FrameTarget) t;
        r.amount = routeAmount[(size_t) i]->load();
        r.range = targetRange[(size_t) t];
        r.base = r.range->convertTo0to1 (r.range->snapToLegalValue (targetValue[(size_t) t]->load()));
    }
    return e;
}

float ParameterCache::slotValue (int index) const
{
    return slots[(size_t) index]->load();
}

} // namespace fd2
