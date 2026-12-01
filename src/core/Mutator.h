#pragma once

#include "Compiler.h"
#include "Node.h"
#include "Types.h"

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace fd2
{

/** Shape of a motion envelope across the wavetable frames (0 to 1): where in the wavetable a change is heard. */
enum class SweepShape
{
    Ramp,   // monotonic sweep across the wavetable (start -> end, or end -> start when reversed)
    Peak,   // rises from original at the edges to mutated around `center`
    Dip,    // mutated at both edges, dipping back toward original around `center`
    Rise,   // original up to `center`, then moves to mutated by the last frame ("from here on")
    Fall    // mutated at the first frame, back to original by `center` ("up to here")
};

/** Controls how a sweeping/morphing mutation unfolds across the wavetable frames. */
struct SweepProfile
{
    SweepShape shape = SweepShape::Ramp;
    bool reversed = false;  // for Ramp: false = start -> end, true = end -> start
    double center = 0.5;    // Peak/Dip position, or where Rise starts / Fall ends (0 = first frame, 1 = last)
    double width = 0.25;    // Peak/Dip focus (e.g. 0.14 sharp, 0.25 medium, 0.40 broad)
    double curve = 0.5;     // Ramp skew (0.25 front-loaded, 0.5 linear, 0.75 back-loaded)

    bool operator== (const SweepProfile&) const = default;
};

/** How much of the variation is heard at this frame position (0 = the original, 1 = the variation). */
double sweepProfileAt (const SweepProfile& profile, double frame);

/** True if the profile's formula puts the variation first (end -> start ramps, dips and "up to here"). */
bool profileSwaps (const SweepProfile& profile);

constexpr int kFingerprintSize = 256;
constexpr int kFingerprintFrames = 8;   // used to compare and accept variations (fast)
constexpr int kPreviewFrames = 32;      // used to draw them, and to show where in the wavetable they change

struct Variation
{
    NodePtr root;               // a complete new formula (ids of untouched nodes are preserved)
    std::string description;    // e.g. "Wrapped saw() in fold"
    std::string category;       // short label for the kind of change: "SHAPER", "PHASE", "LAYER", "MOTION", "NEW", ...
    std::vector<float> preview; // kPreviewFrames * kFingerprintSize, normalized for display
    std::vector<float> change;  // kPreviewFrames values: how different it is from the original at each frame (0..1)
    float motion = 0.0f;        // how much the wave changes across the frames (0 = static)
    uint64_t scopeNodeId = 0;   // the node now in the mutated part's place (to mutate it again, or retarget it)

    bool hasSweep = false;               // true if this variation includes a retargetable sweep/peak/morph
    SweepProfile sweepProfile;           // current motion profile (when hasSweep is true)
    std::vector<uint64_t> motionNodeIds; // AST node IDs of the sweep/peak/morph nodes created by this mutation
    std::string baseDescription;         // description without the motion-profile suffix
};

/** What Mutate is allowed to change. */
enum class MutateFocus
{
    Shape,   // the wave's shape (variations may stay static across frames)
    Motion,  // how the wave changes across the wavetable (every variation moves with the frame position)
    Any      // both
};

struct MutateOptions
{
    Mode mode = Mode::Waveform;
    ParamValues params;
    uint64_t scopeId = 0; // 0 = whole formula, otherwise only mutate inside this subtree
    MutateFocus focus = MutateFocus::Shape;
    int count = 8;
    uint32_t seed = 1;

    /** Start something new instead of changing what is there: the part being mutated is replaced by a
        freshly built sound (a starter plus a few shapers, phase tricks or layers; plus motion when the
        focus allows). An empty formula or part always starts fresh. */
    bool fresh = false;

    /** When set, every variation uses this distribution across the wavetable: motion is shaped by it,
        and a static change is faded in with it (so a peak at 0.7 changes only the frames around 0.7).
        When unset, each variation picks its own. */
    std::optional<SweepProfile> profile;
};

/**
    Generates meaningful variations. Each one is checked by rendering a small fingerprint:
    variations that are silent, flat (pure DC), invalid, or nearly identical to the original
    (or to another variation) are rejected. Mutations never insert no-ops like *1 or +0.
    New sounds (fresh, or from an empty formula) must also be harmonically rich enough to be interesting.
*/
std::vector<Variation> mutate (const Node& root, const MutateOptions& options);

/**
    Rewrites a variation's sweep/peak/morph motion to use a new SweepProfile and re-renders its
    preview. If the variation has no motion of its own and `originalScope` is provided (the part
    that was mutated, as it was before), fades between it and the variation's new part using
    `newProfile`. `basePreview` (the original's previewOf) is used to fill in `change`.
*/
Variation retargetVariation (const Variation& variation,
                             const SweepProfile& newProfile,
                             const Node* originalScope,
                             Mode mode,
                             const ParamValues& params,
                             const std::vector<float>* basePreview = nullptr);

/** Short human-readable label for a SweepProfile, e.g. "start -> end", "peak at 0.70". */
std::string describeSweepProfile (const SweepProfile& profile);

/** How much a fingerprint changes from the first frame to any other (0 = identical frames). */
float frameMotion (const std::vector<float>& fingerprint, int frames = kFingerprintFrames);

/** Low-resolution, normalized render used to compare formulas. Empty if silent or flat. */
std::vector<float> fingerprint (const Node& root, Mode mode, const ParamValues& params, bool* invalid = nullptr,
                                int frames = kFingerprintFrames);

/** A kPreviewFrames fingerprint, for drawing. Empty if silent or flat. */
std::vector<float> previewOf (const Node& root, Mode mode, const ParamValues& params);

/** Per frame (kPreviewFrames values, 0..1): how different `preview` is from `basePreview`. All 1 if there is no base. */
std::vector<float> changeAcrossFrames (const std::vector<float>& preview, const std::vector<float>& basePreview);

/** How many harmonics are clearly audible (within about 30 dB of the loudest) in the richest frame. */
int harmonicRichness (const std::vector<float>& fingerprint, int frames = kFingerprintFrames);

} // namespace fd2
