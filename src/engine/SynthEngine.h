#pragma once

#include "core/Renderer.h"
#include "engine/EffectsChain.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <atomic>
#include <memory>
#include <vector>

namespace fd2
{

/**
    What a frame route can move. The order is saved (as each route's target choice), so only ever append.
    FX targets follow the lead voice's frame position (the effects are shared by all notes);
    the filter targets follow each voice's own frame position.
*/
enum class FrameTarget : int
{
    None = 0,
    DistDrive, DistTone, DistMix,
    ChorusMix, ChorusRate, ChorusDepth, ChorusFeedback, ChorusDelay,
    PhaserMix, PhaserRate, PhaserDepth, PhaserFeedback, PhaserFreq,
    DelayMix, DelayTime, DelayFeedback, DelayTone,
    ReverbMix, ReverbSize, ReverbDamp, ReverbWidth,
    StereoWidth,
    FilterCutoff, FilterReso,
    Count
};

constexpr int kNumFrameRoutes = 4;

/**
    One frame route: the target moves by `amount` (-1..1 of its whole range) times the frame position (0..1),
    from where its knob is (`base`, normalised 0..1). `range` is the target parameter's range.
*/
struct FrameRoute
{
    FrameTarget target = FrameTarget::None;
    float amount = 0.0f;
    float base = 0.0f;
    const juce::NormalisableRange<float>* range = nullptr;

    bool active() const noexcept { return target != FrameTarget::None && range != nullptr && amount != 0.0f; }

    /** The target's value (in its own units) at this frame position. */
    float valueAt (float framePosition) const noexcept
    {
        const float norm = juce::jlimit (0.0f, 1.0f, base + amount * framePosition);
        return range->convertFrom0to1 (norm);
    }
};

/** Synth settings, read from the host parameters once per block. */
struct EngineSettings
{
    float frame = 0.0f;

    float ampAttack = 0.005f, ampDecay = 0.2f, ampSustain = 0.8f, ampRelease = 0.3f;
    float modAttack = 0.5f, modDecay = 0.5f, modSustain = 0.0f, modRelease = 0.5f;

    float lfoRate = 1.0f;
    int lfoShape = 0; // 0 sine, 1 triangle, 2 saw up, 3 square, 4 saw down, 5 S&H
    bool lfoRetrigger = true;

    // How far each source moves the frame position (-1..1 of the whole table).
    float envToFrame = 0.0f, lfoToFrame = 0.0f, velToFrame = 0.0f, noteToFrame = 0.0f, wheelToFrame = 0.0f;

    // Enhanced unison
    int unisonVoices = 1;
    float unisonDetune = 15.0f; // cents, total spread
    float unisonSpread = 0.5f;  // stereo width 0..1
    float unisonBlend = 1.0f;   // 0..1 side voice level relative to center
    float unisonPhase = 1.0f;   // 0..1 initial phase randomization
    int unisonMode = 0;         // 0 Linear, 1 Super, 2 Octave, 3 Fifth

    // Voicing & tuning
    int voiceMode = 0;          // 0 Poly, 1 Mono Legato, 2 Mono Retrig
    int maxVoices = 16;         // 1..16 (poly voice limit)
    float glide = 0.0f;         // seconds (works in mono and poly)
    int octave = 0;             // -3..+3
    float fineTune = 0.0f;      // -100..+100 cents
    float pitchBendRange = 2.0f;// 1..24 semitones
    float velToAmp = 0.75f;     // 0..1 velocity sensitivity

    // Sub oscillator
    float subLevel = 0.0f;      // 0..1
    int subOctave = -1;         // -2, -1, 0
    int subShape = 0;           // 0 Sine, 1 Triangle, 2 Saw, 3 Square

    // Per-voice TPT state-variable filter
    int filterType = 0;         // 0 Off, 1 LP 12, 2 LP 24, 3 HP 12, 4 BP 12, 5 Notch
    float filterCutoff = 18000.0f; // Hz
    float filterReso = 0.1f;    // 0..0.95
    float filterDrive = 0.0f;   // 0..1
    float filterEnv = 0.0f;     // -1..1 (Mod Env -> Cutoff)
    float filterLfo = 0.0f;     // -1..1 (LFO -> Cutoff)
    float filterKey = 0.0f;     // 0..1 (Keytrack -> Cutoff)

    // Master FX chain
    FxSettings fx;

    // The frame position moving FX and filter knobs
    std::array<FrameRoute, kNumFrameRoutes> frameRoutes {};

    float gainDb = -9.0f;
    bool softLimit = true;
};

/**
    Hands wavetables from the message thread to the audio thread without locking the audio
    thread or freeing memory on it.
*/
class TableExchange
{
public:
    TableExchange();

    /** Any non-audio thread: queue a new table. */
    void publish (std::shared_ptr<const Wavetable> table);

    /** Message thread: free tables the audio thread has finished with. */
    void collectGarbage();

    /** Audio thread: if a new table is waiting, rotate current -> previous and take it. */
    bool tryTake (std::shared_ptr<const Wavetable>& current, std::shared_ptr<const Wavetable>& previous);

private:
    juce::SpinLock lock;
    std::shared_ptr<const Wavetable> pending;
    std::vector<std::shared_ptr<const Wavetable>> retired;
};

class SynthEngine
{
public:
    static constexpr int kMaxVoices = 16;
    static constexpr int kMaxUnison = 8;

    SynthEngine();

    struct UnisonLayout
    {
        std::array<double, kMaxUnison> ratio {};
        std::array<float, kMaxUnison> left {}, right {};
        float norm = 1.0f;
    };

    void prepare (double sampleRate, int maxBlockSize);
    void reset();

    TableExchange& tables() noexcept { return exchange; }

    /** Renders one block. MIDI events are applied at their sample positions. */
    void process (juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi, const EngineSettings& settings);

    /** Frame position of the most recently started sounding voice, or -1 when silent (for the UI). */
    float liveFramePosition() const noexcept { return liveFrame.load(); }
    /** The frame position the effects follow (the lead voice's, held after the notes stop), or -1 before any note. */
    float fxFramePosition() const noexcept { return fxFrameShown.load(); }
    int activeVoiceCount() const noexcept { return activeVoices.load(); }
    float modWheel() const noexcept { return wheel.load(); }

    /**
        Values for the formula's live variables, taken from the lead voice (the most recently
        started note that is still sounding; in mono mode, the one voice). Safe from any thread.
    */
    LiveValues liveValues() const noexcept;

private:
    struct Voice
    {
        bool active = false;
        int note = -1;
        double pitch = 60.0;      // current pitch in semitones (glides towards note)
        float velocity = 0.0f;
        bool keyDown = false;
        bool sustained = false;
        uint64_t startOrder = 0;

        juce::ADSR ampEnv, modEnv;
        double lfoPhase = 0.0;
        float lfoHold = 0.0f;
        uint32_t lfoSeed = 1;

        std::array<double, kMaxUnison> phase {};
        std::array<double, kMaxUnison> increment {};
        std::array<int, kMaxUnison> level {};
        double subPhase = 0.0;
        double subIncrement = 0.0;

        // Per-voice stereo 2-stage TPT SVF state (stage 0 & stage 1, L & R)
        float svfIc1L[2] {}, svfIc2L[2] {};
        float svfIc1R[2] {}, svfIc2R[2] {};
        float svfK = 1.8f, svfA1 = 0.5f, svfA2 = 0.25f, svfA3 = 0.125f;

        float framePos = 0.0f;
        float modEnvValue = 0.0f;
        float lfoValue = 0.0f;
    };

    void handleMidi (const juce::MidiMessage& m, const EngineSettings& s);
    void noteOn (int note, float velocity, const EngineSettings& s);
    void noteOff (int note);
    void monoNoteOn (int note, float velocity, const EngineSettings& s);
    void monoNoteOff (int note);
    void startVoice (Voice& v, int note, float velocity, const EngineSettings& s);
    void releaseVoice (Voice& v);
    void renderVoices (float* left, float* right, int start, int count, const EngineSettings& s);
    void updateVoiceControl (Voice& v, const EngineSettings& s, int unison);
    float lfoShapeValue (double phase, int shape, float holdValue) const noexcept;

    double sampleRate = 44100.0;
    std::array<Voice, kMaxVoices> voices;
    uint64_t noteCounter = 0;
    bool sustainPedal = false;
    float pitchBend = 0.0f;   // normalized -1..+1
    double globalLfoPhase = 0.0;
    float globalLfoHold = 0.0f;
    uint32_t globalLfoSeed = 0x12345678u;
    int voiceModeState = 0;   // 0 Poly, 1 Mono Legato, 2 Mono Retrig
    double lastPlayedPitch = 60.0;
    bool hasPlayedNote = false;
    std::array<int, 32> heldNotes {};
    int heldCount = 0;

    UnisonLayout layout;
    std::vector<float> monoScratch;
    EffectsChain effects;

    void processEffects (float* left, float* right, int numSamples, const EngineSettings& s);

    float fxFrame = 0.0f;       // the frame position the effects follow, smoothed
    bool fxFrameKnown = false;  // false until a note has played (then it follows the slider)

    TableExchange exchange;
    std::shared_ptr<const Wavetable> current, previous;
    int fadePos = 0;
    static constexpr int kFadeLength = 1024;

    std::atomic<float> liveFrame { -1.0f };
    std::atomic<float> fxFrameShown { -1.0f };
    std::atomic<int> activeVoices { 0 };
    std::atomic<float> wheel { 0.0f };
    std::atomic<float> leadNote { 60.0f }, leadVelocity { 0.8f }, leadEnv { 0.0f }, leadLfo { 0.0f };
};

} // namespace fd2
