#pragma once

#include "core/Types.h"
#include "engine/SynthEngine.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>

namespace fd2::ids
{
inline constexpr const char* frame = "frame";
inline constexpr const char* ampA = "ampA";
inline constexpr const char* ampD = "ampD";
inline constexpr const char* ampS = "ampS";
inline constexpr const char* ampR = "ampR";
inline constexpr const char* modA = "modA";
inline constexpr const char* modD = "modD";
inline constexpr const char* modS = "modS";
inline constexpr const char* modR = "modR";
inline constexpr const char* lfoRate = "lfoRate";
inline constexpr const char* lfoShape = "lfoShape";
inline constexpr const char* lfoRetrig = "lfoRetrig";
inline constexpr const char* envToFrame = "envToFrame";
inline constexpr const char* lfoToFrame = "lfoToFrame";
inline constexpr const char* velToFrame = "velToFrame";
inline constexpr const char* noteToFrame = "noteToFrame";
inline constexpr const char* wheelToFrame = "wheelToFrame";
inline constexpr const char* uniVoices = "uniVoices";
inline constexpr const char* uniDetune = "uniDetune";
inline constexpr const char* uniSpread = "uniSpread";
inline constexpr const char* uniBlend = "uniBlend";
inline constexpr const char* uniPhase = "uniPhase";
inline constexpr const char* uniMode = "uniMode";

inline constexpr const char* voiceMode = "voiceMode";
inline constexpr const char* maxVoices = "maxVoices";
inline constexpr const char* glide = "glide";
inline constexpr const char* octave = "octave";
inline constexpr const char* fineTune = "fineTune";
inline constexpr const char* bendRange = "bendRange";
inline constexpr const char* velToAmp = "velToAmp";

inline constexpr const char* subLevel = "subLevel";
inline constexpr const char* subOctave = "subOctave";
inline constexpr const char* subShape = "subShape";

inline constexpr const char* fltType = "fltType";
inline constexpr const char* fltCutoff = "fltCutoff";
inline constexpr const char* fltReso = "fltReso";
inline constexpr const char* fltDrive = "fltDrive";
inline constexpr const char* fltEnv = "fltEnv";
inline constexpr const char* fltLfo = "fltLfo";
inline constexpr const char* fltKey = "fltKey";

inline constexpr const char* distMode = "distMode";
inline constexpr const char* distDrive = "distDrive";
inline constexpr const char* distTone = "distTone";
inline constexpr const char* distMix = "distMix";

inline constexpr const char* chorusMix = "chorusMix";
inline constexpr const char* chorusRate = "chorusRate";
inline constexpr const char* chorusDepth = "chorusDepth";
inline constexpr const char* chorusFeedback = "chorusFeedback";
inline constexpr const char* chorusDelay = "chorusDelay";

inline constexpr const char* phaserMix = "phaserMix";
inline constexpr const char* phaserRate = "phaserRate";
inline constexpr const char* phaserDepth = "phaserDepth";
inline constexpr const char* phaserFeedback = "phaserFeedback";
inline constexpr const char* phaserFreq = "phaserFreq";

inline constexpr const char* delayMix = "delayMix";
inline constexpr const char* delayTime = "delayTime";
inline constexpr const char* delayFeedback = "delayFeedback";
inline constexpr const char* delayTone = "delayTone";
inline constexpr const char* delayPingPong = "delayPingPong";

inline constexpr const char* reverbMix = "reverbMix";
inline constexpr const char* reverbSize = "reverbSize";
inline constexpr const char* reverbDamp = "reverbDamp";
inline constexpr const char* reverbWidth = "reverbWidth";

inline constexpr const char* gain = "gain";
inline constexpr const char* stereoWidth = "stereoWidth";

/** "p1" .. "p16": the host-automatable slots that user parameters are bound to. */
juce::String slot (int index);

/** "fr1T" .. "fr4T" (what frame route i moves) and "fr1A" .. "fr4A" (how far). */
juce::String frameRouteTarget (int index);
juce::String frameRouteAmount (int index);
} // namespace fd2::ids

namespace fd2
{

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

/** The parameter id a frame route target moves (nullptr for None), and its short name ("Rev Mix"). */
const char* frameTargetParamId (FrameTarget t) noexcept;
juce::String frameTargetName (FrameTarget t);
/** The frame target that moves this parameter, or None if it can't be routed. */
FrameTarget frameTargetForParam (const juce::String& paramId) noexcept;

/** Cached raw parameter pointers for lock-free reads on the audio thread. */
struct ParameterCache
{
    void init (juce::AudioProcessorValueTreeState& state);
    EngineSettings read (bool softLimit) const;
    float slotValue (int index) const; // normalized 0..1

    std::atomic<float>* frame = nullptr;
    std::atomic<float>* ampA = nullptr; std::atomic<float>* ampD = nullptr; std::atomic<float>* ampS = nullptr; std::atomic<float>* ampR = nullptr;
    std::atomic<float>* modA = nullptr; std::atomic<float>* modD = nullptr; std::atomic<float>* modS = nullptr; std::atomic<float>* modR = nullptr;
    std::atomic<float>* lfoRate = nullptr; std::atomic<float>* lfoShape = nullptr; std::atomic<float>* lfoRetrig = nullptr;
    std::atomic<float>* envToFrame = nullptr; std::atomic<float>* lfoToFrame = nullptr; std::atomic<float>* velToFrame = nullptr;
    std::atomic<float>* noteToFrame = nullptr; std::atomic<float>* wheelToFrame = nullptr;
    std::atomic<float>* uniVoices = nullptr; std::atomic<float>* uniDetune = nullptr; std::atomic<float>* uniSpread = nullptr;
    std::atomic<float>* uniBlend = nullptr; std::atomic<float>* uniPhase = nullptr; std::atomic<float>* uniMode = nullptr;

    std::atomic<float>* voiceMode = nullptr; std::atomic<float>* maxVoices = nullptr; std::atomic<float>* glide = nullptr;
    std::atomic<float>* octave = nullptr; std::atomic<float>* fineTune = nullptr;
    std::atomic<float>* bendRange = nullptr; std::atomic<float>* velToAmp = nullptr;

    std::atomic<float>* subLevel = nullptr; std::atomic<float>* subOctave = nullptr; std::atomic<float>* subShape = nullptr;

    std::atomic<float>* fltType = nullptr; std::atomic<float>* fltCutoff = nullptr; std::atomic<float>* fltReso = nullptr;
    std::atomic<float>* fltDrive = nullptr; std::atomic<float>* fltEnv = nullptr;
    std::atomic<float>* fltLfo = nullptr; std::atomic<float>* fltKey = nullptr;

    std::atomic<float>* distMode = nullptr; std::atomic<float>* distDrive = nullptr;
    std::atomic<float>* distTone = nullptr; std::atomic<float>* distMix = nullptr;

    std::atomic<float>* chorusMix = nullptr; std::atomic<float>* chorusRate = nullptr; std::atomic<float>* chorusDepth = nullptr;
    std::atomic<float>* chorusFeedback = nullptr; std::atomic<float>* chorusDelay = nullptr;

    std::atomic<float>* phaserMix = nullptr; std::atomic<float>* phaserRate = nullptr; std::atomic<float>* phaserDepth = nullptr;
    std::atomic<float>* phaserFeedback = nullptr; std::atomic<float>* phaserFreq = nullptr;

    std::atomic<float>* delayMix = nullptr; std::atomic<float>* delayTime = nullptr; std::atomic<float>* delayFeedback = nullptr;
    std::atomic<float>* delayTone = nullptr; std::atomic<float>* delayPingPong = nullptr;

    std::atomic<float>* reverbMix = nullptr; std::atomic<float>* reverbSize = nullptr;
    std::atomic<float>* reverbDamp = nullptr; std::atomic<float>* reverbWidth = nullptr;

    std::atomic<float>* gain = nullptr; std::atomic<float>* stereoWidth = nullptr;
    std::array<std::atomic<float>*, kNumParamSlots> slots {};

    std::array<std::atomic<float>*, kNumFrameRoutes> routeTarget {}, routeAmount {};
    // Per FrameTarget: the target's raw value and range (index 0, None, is unused).
    std::array<std::atomic<float>*, (size_t) FrameTarget::Count> targetValue {};
    std::array<const juce::NormalisableRange<float>*, (size_t) FrameTarget::Count> targetRange {};
};

} // namespace fd2
