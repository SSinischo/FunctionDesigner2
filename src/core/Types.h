#pragma once

namespace fd2
{

/** Waveform mode: the formula draws the wave. Spectral mode: the formula sets each harmonic's level. */
enum class Mode
{
    Waveform,
    Spectral
};

constexpr int kTableSize = 2048;             // samples per frame (at the most detailed mip level)
constexpr int kDefaultFrames = 256;          // frames per wavetable, like Serum (user-settable)
constexpr int kMinFrames = 16;
constexpr int kMaxFrames = 512;
constexpr int kMaxHarmonic = kTableSize / 2; // 1024
constexpr int kNumMipLevels = 11;            // level L keeps harmonics up to kMaxHarmonic >> L
constexpr int kSpectralBins = 512;           // harmonics evaluated in spectral mode
constexpr int kDrawnHarmonics = 64;          // harmonics the user can draw
constexpr int kDisplaySize = 512;            // display samples per frame
constexpr int kViewHarmonics = 128;          // harmonics reported for the harmonics view
constexpr int kThumbSize = 48;               // samples per node thumbnail
constexpr int kSweepSteps = 32;              // slices in a parameter-sweep 3D view
constexpr int kNumParamSlots = 16;           // host-automatable parameter slots

/** The frame counts offered to the user. */
constexpr int kFrameCountChoices[] = { 16, 32, 64, 128, 256, 512 };

inline int clampFrameCount (int frames) noexcept
{
    int best = kDefaultFrames;
    for (int c : kFrameCountChoices)
        if (c <= frames)
            best = c;
    return frames < kMinFrames ? kMinFrames : best;
}

/** Samples per frame at a mip level: 4x oversampled relative to its highest harmonic, 64..2048. */
constexpr int mipLevelSize (int level) noexcept
{
    const int size = 4 * (kMaxHarmonic >> level);
    return size > kTableSize ? kTableSize : (size < 64 ? 64 : size);
}

} // namespace fd2
