#pragma once

#include "Compiler.h"
#include "Node.h"
#include "Types.h"

#include <array>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace fd2
{

/**
    A band-limited wavetable. For every mip level and frame it holds mipLevelSize(level) samples
    plus one guard sample (a copy of the first) for interpolation. Higher levels keep fewer
    harmonics and so need fewer samples.
*/
struct Wavetable
{
    int numFrames = kDefaultFrames;
    std::array<size_t, kNumMipLevels> levelOffset {};
    std::vector<float> data;

    void allocate (int frames);

    static int size (int level) noexcept { return mipLevelSize (level); }

    const float* frame (int level, int frameIndex) const noexcept
    {
        return data.data() + levelOffset[(size_t) level] + (size_t) frameIndex * (size_t) (size (level) + 1);
    }

    float* frame (int level, int frameIndex) noexcept
    {
        return data.data() + levelOffset[(size_t) level] + (size_t) frameIndex * (size_t) (size (level) + 1);
    }

    /** The mip level whose harmonics all stay below Nyquist for this fundamental. */
    static int levelForFrequency (double frequency, double sampleRate) noexcept;
};

struct RenderRequest
{
    NodePtr root;               // a private copy; the renderer may run on another thread
    std::vector<NodePtr> extraRoots; // sketches (private copies): previewable and audible, not part of the output
    uint64_t audioNodeId = 0;   // 0 = the root (what you hear); otherwise the node being heard
    uint64_t viewNodeId = 0;    // 0 = the root; otherwise the selected node
    Mode mode = Mode::Waveform;
    int numFrames = kDefaultFrames;
    ParamValues params;
    LiveValues live;
    unsigned liveMask = 0;      // live variables the formula reads (filled by the caller)
    bool safeOutput = true;
    bool buildTable = true;

    std::string sweepParam;     // non-empty: also render the view node while sweeping this parameter
    double sweepMin = 0.0, sweepMax = 1.0, sweepFrame = 0.0;

    uint64_t serial = 0;
};

struct RenderResult
{
    uint64_t serial = 0;
    Mode mode = Mode::Waveform;
    int numFrames = kDefaultFrames;
    uint64_t viewNodeId = 0;
    LiveValues live;
    unsigned liveMask = 0;

    std::shared_ptr<const Wavetable> table;

    std::vector<float> viewFrames;     // numFrames * kDisplaySize: the viewed node's raw output
    std::vector<float> outputFrames;   // numFrames * kDisplaySize: the whole formula after safe output
    std::vector<float> viewHarmonics;  // numFrames * kViewHarmonics: magnitudes; index 0 = harmonic 1
    std::vector<float> viewPhases;     // numFrames * kViewHarmonics: phases, 0..1 of a cycle (0 = a sine starting at 0)
    std::vector<float> sweepFrames;    // kSweepSteps * kDisplaySize (only when a sweep was requested)
    std::unordered_map<uint64_t, std::vector<float>> thumbnails; // node id -> numFrames * kThumbSize

    float viewPeak = 0.0f;
    float outputGain = 1.0f;   // gain applied by safe output
    float outputDc = 0.0f;     // average DC offset removed by safe output
    float rawPeak = 0.0f;      // peak of the audio source before safe output
    bool silent = false;
    bool usesFrame = false;
    double renderMilliseconds = 0.0;

    /** Index of the frame nearest to a 0..1 position. */
    int frameIndex (float position) const noexcept
    {
        const int i = (int) (position * (float) (numFrames - 1) + 0.5f);
        return i < 0 ? 0 : (i >= numFrames ? numFrames - 1 : i);
    }
};

RenderResult render (const RenderRequest& request);

/**
    The phase (0..1 of a cycle) each harmonic gets when a spectral-mode subtree is turned into a wave:
    the phase of the loudest 'drawn' node in the subtree at that harmonic (0 where there is none).
    kDrawnHarmonics values; index 0 = harmonic 1.
*/
std::vector<double> spectralPhases (const Node& subtree);

/** Builds wavetable mip levels from numFrames * kTableSize samples. */
std::shared_ptr<Wavetable> buildWavetable (const std::vector<double>& waves, int numFrames, bool framesDiffer);

} // namespace fd2
