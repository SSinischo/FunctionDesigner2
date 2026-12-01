#pragma once

#include <cstdint>
#include <vector>

namespace fd2
{

/** What a harmonic edit works on: a drawn node's levels (0..1) or its phases (0..1 of a cycle). */
enum class HarmonicChannel
{
    Levels,
    Phases
};

/** The harmonic editor's right-click operations (as in Serum's wavetable editor FFT menu). */
enum class HarmonicOp
{
    ClearAll,          // levels: silence; phases: all 0
    ClearHigh,         // zero the clicked bin and everything above it (a low-pass)
    ClearLow,          // zero everything up to and including the clicked bin (a high-pass)
    GenerateSaw,       // levels: 1 / h; phases: all 0 (with levels 1 / h that is a saw)
    RandomizeLow,      // random values in the bins up to and including the clicked one
    RandomizeLowHalf,  // the same, but each value is a whole or half step: levels 0, 50% or 100%; phases 0 or 180 degrees
    RandomizeAll,      // random values in every bin
    RandomGaps,        // zero about a third of the bins at random
    ProgressiveFade,   // fade the values gradually towards the top bin
    OctaveUp,          // bin h moves to 2h, so the wave sounds an octave higher
    OctaveDown,        // bin 2h moves to h
    RepeatGroup        // repeat the bins from the first to the clicked one through the whole spectrum
};

/** True for operations that make something from nothing (they can start a new drawing). */
bool harmonicOpGenerates (HarmonicOp op) noexcept;

/**
    Applies an operation to a drawn node's levels or phases (index 0 = harmonic 1). `bin` is the clicked
    harmonic (0-based). The values are padded to kDrawnHarmonics; a result with nothing but zeros is
    stored as empty ("no drawing"). Returns true if the values changed.
*/
bool applyHarmonicOp (std::vector<float>& values, HarmonicOp op, HarmonicChannel channel, int bin, uint32_t seed);

} // namespace fd2
