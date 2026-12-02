#include "HarmonicOps.h"

#include "Types.h"

#include <algorithm>
#include <map>
#include <random>

namespace fd2
{

bool harmonicOpGenerates (HarmonicOp op) noexcept
{
    return op == HarmonicOp::GenerateSaw || op == HarmonicOp::RandomizeLow
        || op == HarmonicOp::RandomizeLowHalf || op == HarmonicOp::RandomizeAll;
}

bool applyHarmonicOp (std::vector<float>& values, HarmonicOp op, HarmonicChannel channel, int bin, uint32_t seed,
                      int fillCount)
{
    constexpr int count = kDrawnHarmonics;
    const bool phases = channel == HarmonicChannel::Phases;
    bin = std::clamp (bin, 0, count - 1);
    fillCount = std::clamp (fillCount, 1, count);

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
                v[(size_t) h] = phases || h >= fillCount ? 0.0f : 1.0f / (float) (h + 1);
            break;

        case HarmonicOp::RandomizeLow:
        case HarmonicOp::RandomizeLowHalf:
            for (int h = 0; h <= bin; ++h)
                v[(size_t) h] = randomValue (op == HarmonicOp::RandomizeLowHalf);
            break;

        case HarmonicOp::RandomizeAll:
            for (int h = 0; h < fillCount; ++h)
                v[(size_t) h] = randomValue (false);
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
                v[(size_t) h] *= std::max (0.0f, 1.0f - (float) h / (float) fillCount);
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

namespace
{
    bool isWhole (int tick) noexcept { return tick % kHarmonicTicks == 0; }

    std::vector<float>& wholeValues (Node& n, HarmonicChannel ch) { return ch == HarmonicChannel::Phases ? n.phases : n.levels; }
    const std::vector<float>& wholeValues (const Node& n, HarmonicChannel ch) { return ch == HarmonicChannel::Phases ? n.phases : n.levels; }
    std::map<int, float>& partialValues (Node& n, HarmonicChannel ch) { return ch == HarmonicChannel::Phases ? n.partialPhases : n.partialLevels; }
    const std::map<int, float>& partialValues (const Node& n, HarmonicChannel ch) { return ch == HarmonicChannel::Phases ? n.partialPhases : n.partialLevels; }
}

float drawnValueAt (const Node& node, HarmonicChannel channel, int tick)
{
    if (tick <= 0)
        return 0.0f;

    if (isWhole (tick))
    {
        const auto& v = wholeValues (node, channel);
        const auto i = (size_t) (tick / kHarmonicTicks - 1);
        return i < v.size() ? v[i] : 0.0f;
    }

    const auto& m = partialValues (node, channel);
    const auto it = m.find (tick);
    return it != m.end() ? it->second : 0.0f;
}

void setDrawnValueAt (Node& node, HarmonicChannel channel, int tick, float value)
{
    if (tick <= 0 || tick > kMaxHarmonicTick)
        return;

    if (isWhole (tick))
    {
        auto& v = wholeValues (node, channel);
        if (v.size() < (size_t) kDrawnHarmonics)
            v.resize ((size_t) kDrawnHarmonics, 0.0f);
        v[(size_t) (tick / kHarmonicTicks - 1)] = value;
        return;
    }

    auto& m = partialValues (node, channel);
    if (value == 0.0f)
        m.erase (tick);
    else
        m[tick] = value;
}

bool hasDrawnLevels (const Node& node)
{
    return ! node.partialLevels.empty()
        || std::any_of (node.levels.begin(), node.levels.end(), [] (float x) { return x != 0.0f; });
}

bool applyHarmonicOp (Node& node, HarmonicOp op, HarmonicChannel channel, int tick, uint32_t seed, int count)
{
    auto& whole = wholeValues (node, channel);
    auto& partials = partialValues (node, channel);
    const auto oldPartials = partials;

    // The whole harmonics: at or above the click (clear HF) or at or below it (the rest).
    const int firstAbove = (tick + kHarmonicTicks - 1) / kHarmonicTicks - 1; // 0-based: the first at or above
    const int lastBelow = tick / kHarmonicTicks - 1;                         // 0-based: the last at or below; -1 = none
    const bool usesBelow = op == HarmonicOp::ClearLow || op == HarmonicOp::RandomizeLow
                        || op == HarmonicOp::RandomizeLowHalf || op == HarmonicOp::RepeatGroup;
    bool changed = false;

    if (! (usesBelow && lastBelow < 0))
        changed = applyHarmonicOp (whole, op, channel, op == HarmonicOp::ClearHigh ? std::max (0, firstAbove) : lastBelow, seed, count);

    std::map<int, float> next;
    switch (op)
    {
        case HarmonicOp::ClearAll:
        case HarmonicOp::GenerateSaw:
            break;

        case HarmonicOp::ClearHigh:
            next = std::map<int, float> (partials.begin(), partials.lower_bound (tick));
            break;

        case HarmonicOp::ClearLow:
            next = std::map<int, float> (partials.upper_bound (tick), partials.end());
            break;

        case HarmonicOp::ProgressiveFade:
            for (const auto& [t, x] : partials)
            {
                const float faded = x * std::max (0.0f, 1.0f - ((float) t / kHarmonicTicks - 1.0f) / (float) std::max (1, count));
                if (faded > 0.0f)
                    next[t] = faded;
            }
            break;

        case HarmonicOp::OctaveUp:
            for (const auto& [t, x] : partials)
            {
                if (2 * t > kMaxHarmonicTick)
                    continue;
                if (isWhole (2 * t))
                {
                    // Lands on a whole harmonic: an odd one, so no whole harmonic moved there.
                    if (whole.size() < (size_t) kDrawnHarmonics)
                        whole.resize ((size_t) kDrawnHarmonics, 0.0f);
                    whole[(size_t) (2 * t / kHarmonicTicks - 1)] = x;
                    changed = true;
                }
                else
                {
                    next[2 * t] = x;
                }
            }
            break;

        case HarmonicOp::OctaveDown:
            for (const auto& [t, x] : partials)
                if (t % 2 == 0) // half of an odd tick is off the finest grid
                    next[t / 2] = x;
            break;

        default:
            next = partials;
            break;
    }

    partials = std::move (next);
    return changed || partials != oldPartials;
}

} // namespace fd2
