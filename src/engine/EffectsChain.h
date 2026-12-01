#pragma once

#include <juce_dsp/juce_dsp.h>

#include <array>
#include <vector>

namespace fd2
{

struct FxSettings
{
    // Distortion
    int distMode = 0;         // 0 Off, 1 Soft, 2 Hard, 3 Tube, 4 Fold, 5 Bitcrush, 6 Rectify
    float distDrive = 0.4f;   // 0..1
    float distTone = 0.7f;    // 0..1
    float distMix = 0.5f;     // 0..1

    // Chorus
    float chorusMix = 0.0f;      // 0..1
    float chorusRate = 0.6f;     // Hz
    float chorusDepth = 0.5f;    // 0..1
    float chorusFeedback = 0.2f; // 0..0.75
    float chorusDelayMs = 8.0f;  // 2..25 ms

    // Phaser
    float phaserMix = 0.0f;      // 0..1
    float phaserRate = 0.5f;     // Hz
    float phaserDepth = 0.6f;    // 0..1
    float phaserFeedback = 0.4f; // -0.85..0.85
    float phaserFreq = 800.0f;   // Hz

    // Delay
    float delayMix = 0.0f;       // 0..1
    float delayTimeMs = 350.0f;  // 10..1500 ms
    float delayFeedback = 0.4f;  // 0..0.9
    float delayTone = 0.65f;     // 0..1
    bool delayPingPong = false;

    // Reverb
    float reverbMix = 0.0f;      // 0..1
    float reverbSize = 0.55f;    // 0..1
    float reverbDamp = 0.45f;    // 0..1
    float reverbWidth = 1.0f;    // 0..1

    // Master stereo width (0 = mono, 1 = normal, 2 = extra wide)
    float stereoWidth = 1.0f;
};

/**
    Real-time stereo effects chain: Distortion -> Chorus -> Phaser -> Delay -> Reverb -> Stereo Width.
    All buffers are pre-allocated in prepare(); process() never allocates.
*/
class EffectsChain
{
public:
    void prepare (double sampleRate, int maxBlockSize);
    void reset();

    void process (float* left, float* right, int numSamples, const FxSettings& fx);

private:
    void processDistortion (float* left, float* right, int numSamples, const FxSettings& fx);
    void processChorus (float* left, float* right, int numSamples, const FxSettings& fx);
    void processPhaser (float* left, float* right, int numSamples, const FxSettings& fx);
    void processDelay (float* left, float* right, int numSamples, const FxSettings& fx);
    void processReverb (float* left, float* right, int numSamples, const FxSettings& fx);

    double sampleRate = 44100.0;

    // Distortion state (tone LP + DC blocker + bitcrush hold)
    std::array<float, 2> distLp {};
    std::array<float, 2> distDcX {}, distDcY {};
    std::array<float, 2> crushHold {};
    float crushPhase = 0.0f;

    // Chorus state
    std::vector<float> chorusBufL, chorusBufR;
    int chorusWrite = 0;
    double chorusPhase = 0.0;
    std::array<float, 2> chorusFb {};
    std::array<float, 2> chorusHp {};

    // Phaser state (6-stage all-pass per channel)
    static constexpr int kPhaserStages = 6;
    std::array<std::array<float, kPhaserStages>, 2> phaserZ {};
    std::array<float, 2> phaserFb {};
    double phaserPhase = 0.0;

    // Delay state
    std::vector<float> delayBufL, delayBufR;
    int delayWrite = 0;
    float smoothedDelaySamples = 15000.0f;
    std::array<float, 2> delayLp {};
    std::array<float, 2> delayHp {};

    // Reverb state
    juce::dsp::Reverb reverb;
};

} // namespace fd2
