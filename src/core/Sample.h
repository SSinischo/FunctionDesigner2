#pragma once

#include "Types.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace fd2
{

/**
    How audio is turned into a wavetable, after Serum's import modes. Every mode except the FFT ones
    slices the audio into single cycles (one per frame) and stretches each to kTableSize samples.
*/
enum class ImportMode
{
    PitchAverage,      // one cycle length for the whole file: its median pitch (constant-pitch sounds)
    PitchFollow,       // a cycle length per frame from a pitch map (vibrato, glides, complex sounds)
    ZeroSnap,          // as PitchFollow, with every cycle starting and ending on an upward zero crossing
    FrequencyEstimate, // per frame, the harmonics at the tracked pitch, resynthesized (clean, seamless cycles)
    Fixed,             // a fixed number of samples per cycle (2048: no resampling at all)
    Fft256,            // spectral: each frame is the spectrum of a 256-sample snippet (bin k -> harmonic k)
    Fft512,
    Fft1024,
    Fft2048,
    SingleCycle        // the whole file is one cycle
};

constexpr int kNumImportModes = 10;

const char* importModeName (ImportMode m);        // "Pitch average"
const char* importModeShortName (ImportMode m);   // "pitch avg" (status line, Inspector)
const char* importModeKey (ImportMode m);         // "pitchavg" (saved)
bool importModeFromKey (const std::string& key, ImportMode& out);
bool isFftMode (ImportMode m) noexcept;
int fftSizeOf (ImportMode m) noexcept;            // 256..2048 for the FFT modes, else 0

/** Mono audio as decoded from a file. Kept in memory (not saved) so a table can be re-imported in another mode. */
struct SampleSource
{
    std::vector<float> audio;
    double sampleRate = 44100.0;
    std::string name; // the file name, for display
};

using SampleSourcePtr = std::shared_ptr<const SampleSource>;

/**
    An imported wavetable, held by a sample() node. Immutable once made, so copies of the node (undo
    history, Mutate, sketches) share it.
*/
struct SampleTable
{
    int numFrames = 0;
    std::vector<float> waves;   // numFrames * kTableSize, peak-normalized over the whole table, no DC
    std::vector<float> spectra; // numFrames * kSpectralBins: harmonic amplitudes (index 0 = harmonic 1)

    std::string name;           // the source file (or "3 files")
    ImportMode mode = ImportMode::PitchAverage;
    double samplesPerCycle = 0.0; // the cycle length used (average over frames), in source samples; 0 = none
    int fixedSize = kTableSize;   // ImportMode::Fixed: samples per cycle
    SampleSourcePtr source;       // null when loaded from a saved sound (then it can't be re-imported)
    uint64_t serial = 0;          // unique per table (render caching)

    const float* frame (int f) const noexcept { return waves.data() + (size_t) f * kTableSize; }

    /** The wave at a phase (wrapped) and position across the table (0 = first frame, 1 = last; clamped):
        linear between samples and between frames. */
    double value (double phase, double position) const noexcept;

    /** Spectral mode: harmonic (index 0 = harmonic 1) amplitude at a position, linear between frames. */
    double level (int harmonicIndex, double position) const noexcept;
};

using SampleTablePtr = std::shared_ptr<const SampleTable>;

struct ImportSettings
{
    ImportMode mode = ImportMode::PitchAverage;
    int fixedSize = kTableSize;  // ImportMode::Fixed: samples per cycle (16..16384)
    int maxFrames = kMaxFrames;  // more cycles than this: evenly spaced ones are kept
};

struct ImportResult
{
    SampleTablePtr table;
    std::string error;
    bool ok() const noexcept { return table != nullptr; }
};

/** Turns audio into a wavetable. Leading and trailing silence is skipped. */
ImportResult importSample (SampleSourcePtr source, const ImportSettings& settings);

/** One frame per source, each source being one cycle (several files dropped at once). */
ImportResult importSingleCycles (const std::vector<SampleSourcePtr>& sources, const std::string& name);

/** Makes a table from raw frames (numFrames * kTableSize): removes DC, normalizes, computes the spectra. */
std::shared_ptr<SampleTable> makeSampleTable (std::vector<float> waves, int numFrames);

/** The median period (in samples) of the pitched parts of a signal, or 0 when nothing pitched is found. */
double estimatePeriod (const std::vector<float>& audio, double sampleRate);

/** Samples per cycle for a note name ("C2", "F#1", "Bb3"; middle C = C3) at a sample rate, or 0 if it isn't one. */
double samplesForNoteName (const std::string& note, double sampleRate);

/** Text form for saving (16-bit samples, base64, with the name and mode). */
std::string sampleTableToString (const SampleTable& table);
/** Reads sampleTableToString's text; null if it isn't one. */
SampleTablePtr sampleTableFromString (const std::string& text);

} // namespace fd2
