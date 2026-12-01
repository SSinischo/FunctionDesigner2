#include "HarmonicOps.h"

#include "Types.h"

#include <algorithm>
#include <random>

namespace fd2
{

bool harmonicOpGenerates (HarmonicOp op) noexcept
{
    return op == HarmonicOp::GenerateSaw || op == HarmonicOp::RandomizeLow
        || op == HarmonicOp::RandomizeLowHalf || op == HarmonicOp::RandomizeAll;
}

bool applyHarmonicOp (std::vector<float>& values, HarmonicOp op, HarmonicChannel channel, int bin, uint32_t seed)
{
    constexpr int count = kDrawnHarmonics;
    const bool phases = channel == HarmonicChannel::Phases;
    bin = std::clamp (bin, 0, count - 1);

    std::vector<float> v (values);
    v.resize ((size_t) count, 0.0f);
    const auto old = v;

    std::mt19937 rng (seed);
    std::uniform_real_distribution<float> unit (0.0f, 1.0f);

    auto randomValue = [&] (bool halfSteps)
    {
        if (! halfSteps)
            return unit (rng);
        // Levels: 0, 50% or 100%. Phases: 0 or 180 degrees.
        return phases ? 0.5f * (float) (rng() % 2) : 0.5f * (float) (rng() % 3);
    };

    switch (op)
    {
        case HarmonicOp::ClearAll:
            std::fill (v.begin(), v.end(), 0.0f);
            break;

        case HarmonicOp::ClearHigh:
            std::fill (v.begin() + bin, v.end(), 0.0f);
            break;

        case HarmonicOp::ClearLow:
            std::fill (v.begin(), v.begin() + bin + 1, 0.0f);
            break;

        case HarmonicOp::GenerateSaw:
            for (int h = 0; h < count; ++h)
                v[(size_t) h] = phases ? 0.0f : 1.0f / (float) (h + 1);
            break;

        case HarmonicOp::RandomizeLow:
        case HarmonicOp::RandomizeLowHalf:
            for (int h = 0; h <= bin; ++h)
                v[(size_t) h] = randomValue (op == HarmonicOp::RandomizeLowHalf);
            break;

        case HarmonicOp::RandomizeAll:
            for (auto& x : v)
                x = randomValue (false);
            break;

        case HarmonicOp::RandomGaps:
        {
            std::vector<int> nonZero;
            for (int h = 0; h < count; ++h)
                if (v[(size_t) h] != 0.0f)
                    nonZero.push_back (h);

            bool any = false;
            for (int h : nonZero)
            {
                if (rng() % 3 == 0)
                {
                    v[(size_t) h] = 0.0f;
                    any = true;
                }
            }

            // Always open at least one gap, so the command visibly does something.
            if (! any && nonZero.size() > 1)
                v[(size_t) nonZero[rng() % nonZero.size()]] = 0.0f;
            break;
        }

        case HarmonicOp::ProgressiveFade:
            for (int h = 0; h < count; ++h)
                v[(size_t) h] *= 1.0f - (float) h / (float) count;
            break;

        case HarmonicOp::OctaveUp:
            std::fill (v.begin(), v.end(), 0.0f);
            for (int h = 0; 2 * (h + 1) <= count; ++h)
                v[(size_t) (2 * (h + 1) - 1)] = old[(size_t) h];
            break;

        case HarmonicOp::OctaveDown:
            std::fill (v.begin(), v.end(), 0.0f);
            for (int h = 0; 2 * (h + 1) <= count; ++h)
                v[(size_t) h] = old[(size_t) (2 * (h + 1) - 1)];
            break;

        case HarmonicOp::RepeatGroup:
            for (int h = bin + 1; h < count; ++h)
                v[(size_t) h] = old[(size_t) (h % (bin + 1))];
            break;
    }

    if (std::all_of (v.begin(), v.end(), [] (float x) { return x == 0.0f; }))
        v.clear();

    std::vector<float> before (values);
    if (std::all_of (before.begin(), before.end(), [] (float x) { return x == 0.0f; }))
        before.clear();
    else
        before.resize ((size_t) count, 0.0f);

    if (v == before)
        return false;

    values = std::move (v);
    return true;
}

} // namespace fd2
