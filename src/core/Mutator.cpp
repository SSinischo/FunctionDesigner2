#include "Mutator.h"

#include "Library.h"
#include "Printer.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cmath>
#include <functional>
#include <map>
#include <random>
#include <set>

namespace fd2
{

namespace
{
    constexpr int kFingerprintHarmonics = 64; // harmonics a spectral fingerprint evaluates

    /** sin(2 pi h i / kFingerprintSize) for h = 1..kFingerprintHarmonics: fingerprints build waves from harmonics a lot. */
    const std::vector<double>& sineTable()
    {
        static const std::vector<double> table = []
        {
            std::vector<double> t ((size_t) kFingerprintHarmonics * kFingerprintSize);
            const double twoPi = 6.28318530717958647692;
            for (int h = 1; h <= kFingerprintHarmonics; ++h)
                for (int i = 0; i < kFingerprintSize; ++i)
                    t[(size_t) (h - 1) * kFingerprintSize + (size_t) i] = std::sin (twoPi * h * i / kFingerprintSize);
            return t;
        }();
        return table;
    }
} // namespace

std::vector<float> fingerprint (const Node& root, Mode mode, const ParamValues& params, bool* invalid, int frames)
{
    frames = std::max (2, frames);
    const bool spectral = mode == Mode::Spectral;
    const int n = spectral ? kFingerprintHarmonics : kFingerprintSize;
    const Program prog = compileProgram (root, params);

    std::vector<double> regs ((size_t) prog.numRegisters * (size_t) n, 0.0);
    double* phase = regs.data() + (size_t) RegPhase * n;
    double* harmonic = regs.data() + (size_t) RegHarmonic * n;
    double* rnd = regs.data() + (size_t) RegRand * n;
    const auto& sines = sineTable();

    for (int i = 0; i < n; ++i)
    {
        phase[i] = (double) i / n;
        harmonic[i] = spectral ? (double) (i + 1) : 1.0;
        rnd[i] = randomForIndex ((uint32_t) (i * (kTableSize / kFingerprintSize)));
    }

    // Each drawn node carries its own drawing.
    fillDrawnRegisters (prog, regs.data(), n, spectral);

    std::vector<float> out ((size_t) frames * kFingerprintSize, 0.0f);
    int bad = 0;

    for (int f = 0; f < frames; ++f)
    {
        std::fill_n (regs.data() + (size_t) RegFrame * n, n, (double) f / (frames - 1));
        runProgram (prog, regs.data(), n, spectral);
        const double* src = regs.data() + (size_t) prog.outRegister * n;
        float* dst = out.data() + (size_t) f * kFingerprintSize;

        if (spectral)
        {
            std::fill_n (dst, kFingerprintSize, 0.0f);
            for (int h = 1; h <= n; ++h)
            {
                double a = src[h - 1];
                if (! std::isfinite (a)) { ++bad; a = 0.0; }
                if (a == 0.0)
                    continue;
                const double* row = sines.data() + (size_t) (h - 1) * kFingerprintSize;
                for (int i = 0; i < kFingerprintSize; ++i)
                    dst[i] += (float) (a * row[i]);
            }
        }
        else
        {
            for (int i = 0; i < kFingerprintSize; ++i)
            {
                double v = src[i];
                if (! std::isfinite (v) || std::abs (v) > 1.0e6) { ++bad; v = 0.0; }
                dst[i] = (float) v;
            }
        }
    }

    if (invalid != nullptr)
        *invalid = bad > (frames * n) / 100;

    // Remove DC per frame, then normalize: we compare shapes, not levels.
    float peak = 0.0f;
    for (int f = 0; f < frames; ++f)
    {
        float* w = out.data() + (size_t) f * kFingerprintSize;
        double mean = 0.0;
        for (int i = 0; i < kFingerprintSize; ++i) mean += w[i];
        mean /= kFingerprintSize;
        for (int i = 0; i < kFingerprintSize; ++i)
        {
            w[i] -= (float) mean;
            peak = std::max (peak, std::abs (w[i]));
        }
    }

    if (peak < 1.0e-5f)
        return {};

    for (auto& v : out)
        v /= peak;

    return out;
}

std::vector<float> previewOf (const Node& root, Mode mode, const ParamValues& params)
{
    return fingerprint (root, mode, params, nullptr, kPreviewFrames);
}

int harmonicRichness (const std::vector<float>& fp, int frames)
{
    if (fp.size() < (size_t) frames * kFingerprintSize)
        return 0;

    const auto& sines = sineTable();
    constexpr int maxH = kFingerprintHarmonics < kFingerprintSize / 2 - 1 ? kFingerprintHarmonics : kFingerprintSize / 2 - 1;
    int best = 0;

    for (int f = 0; f < frames; ++f)
    {
        const float* w = fp.data() + (size_t) f * kFingerprintSize;
        std::array<double, 128> mag {};
        double loudest = 0.0;

        for (int h = 1; h <= maxH; ++h)
        {
            const double* row = sines.data() + (size_t) (h - 1) * kFingerprintSize;
            double re = 0.0, im = 0.0;
            for (int i = 0; i < kFingerprintSize; ++i)
            {
                // cos(2 pi h i / N) = sin(2 pi (h i + N/4) / N), which is the first row at another index.
                const size_t ci = (size_t) ((h * i + kFingerprintSize / 4) % kFingerprintSize);
                im += w[i] * row[i];
                re += w[i] * sines[ci];
            }
            mag[(size_t) h] = std::sqrt (re * re + im * im);
            loudest = std::max (loudest, mag[(size_t) h]);
        }

        if (loudest <= 0.0)
            continue;

        int count = 0;
        for (int h = 1; h <= maxH; ++h)
            if (mag[(size_t) h] > loudest * 0.03)
                ++count;
        best = std::max (best, count);
    }

    return best;
}

std::vector<float> changeAcrossFrames (const std::vector<float>& preview, const std::vector<float>& base)
{
    std::vector<float> out ((size_t) kPreviewFrames, 1.0f);
    const size_t need = (size_t) kPreviewFrames * kFingerprintSize;
    if (preview.size() < need || base.size() < need)
        return out;

    for (int f = 0; f < kPreviewFrames; ++f)
    {
        const float* a = preview.data() + (size_t) f * kFingerprintSize;
        const float* b = base.data() + (size_t) f * kFingerprintSize;

        // Compare shapes, not levels: each slice is scaled to the same loudness first, so a part of the
        // table that is unchanged reads as unchanged even if another part got louder.
        double ea = 0.0, eb = 0.0;
        for (int i = 0; i < kFingerprintSize; ++i)
        {
            ea += a[i] * a[i];
            eb += b[i] * b[i];
        }
        const double ra = std::sqrt (ea / kFingerprintSize), rb = std::sqrt (eb / kFingerprintSize);
        if (ra < 1.0e-4 || rb < 1.0e-4)
        {
            out[(size_t) f] = (ra < 1.0e-4 && rb < 1.0e-4) ? 0.0f : 1.0f;
            continue;
        }

        double same = 0.0, flipped = 0.0;
        for (int i = 0; i < kFingerprintSize; ++i)
        {
            const double x = a[i] / ra, y = b[i] / rb;
            same += (x - y) * (x - y);
            flipped += (x + y) * (x + y);
        }
        const double d = 0.5 * std::sqrt (std::min (same, flipped) / kFingerprintSize);
        // Small differences matter to the ear, so lift them: 0.05 already reads as a clear change.
        out[(size_t) f] = (float) std::clamp (std::sqrt (d / 0.6), 0.0, 1.0);
    }

    return out;
}

double sweepProfileAt (const SweepProfile& p, double frame)
{
    frame = std::clamp (frame, 0.0, 1.0);
    switch (p.shape)
    {
        case SweepShape::Ramp:
        {
            const double x = p.reversed ? 1.0 - frame : frame;
            return std::pow (x, std::pow (4.0, 2.0 * p.curve - 1.0));
        }
        case SweepShape::Peak:
        case SweepShape::Dip:
        {
            const double z = (frame - p.center) / std::max (std::abs (p.width), 0.01);
            const double bump = std::exp (-z * z);
            return p.shape == SweepShape::Peak ? bump : 1.0 - bump;
        }
        case SweepShape::Rise:
        {
            const double start = std::clamp (p.center, 0.0, 0.95);
            return std::clamp ((frame - start) / (1.0 - start), 0.0, 1.0);
        }
        case SweepShape::Fall:
            return 1.0 - std::clamp (frame / std::clamp (p.center, 0.05, 1.0), 0.0, 1.0);
    }
    return frame;
}

bool profileSwaps (const SweepProfile& p)
{
    return (p.shape == SweepShape::Ramp && p.reversed) || p.shape == SweepShape::Dip || p.shape == SweepShape::Fall;
}

namespace
{
    double shapeDistance (const std::vector<float>& a, const std::vector<float>& b)
    {
        if (a.size() != b.size() || a.empty())
            return 1.0;

        double same = 0.0, flipped = 0.0;
        for (size_t i = 0; i < a.size(); ++i)
        {
            same += (a[i] - b[i]) * (a[i] - b[i]);
            flipped += (a[i] + b[i]) * (a[i] + b[i]);
        }

        // An upside-down copy sounds the same, so it does not count as different.
        return std::sqrt (std::min (same, flipped) / (double) a.size());
    }

    double sliceDistance (const float* a, const float* b, int count)
    {
        double same = 0.0, flipped = 0.0;
        for (int i = 0; i < count; ++i)
        {
            same += (a[i] - b[i]) * (a[i] - b[i]);
            flipped += (a[i] + b[i]) * (a[i] + b[i]);
        }
        return std::sqrt (std::min (same, flipped) / (double) count);
    }

    double roundNice (double v)
    {
        if (std::abs (v) >= 10.0) return std::round (v);
        return std::round (v * 100.0) / 100.0;
    }

    NodePtr makeMotionEnvelope (NodePtr base, NodePtr target, const SweepProfile& p)
    {
        switch (p.shape)
        {
            case SweepShape::Ramp:
            {
                if (p.reversed)
                    std::swap (base, target);

                if (std::abs (p.curve - 0.5) < 1e-6)
                    return makeCall ("sweep", { std::move (base), std::move (target) });

                return makeCall ("sweep", { std::move (base), std::move (target), makeNumber (roundNice (p.curve)) });
            }

            case SweepShape::Peak:
                return makeCall ("peak", { std::move (base), std::move (target),
                                           makeNumber (roundNice (p.center)), makeNumber (roundNice (p.width)) });

            case SweepShape::Dip:
                return makeCall ("peak", { std::move (target), std::move (base),
                                           makeNumber (roundNice (p.center)), makeNumber (roundNice (p.width)) });

            case SweepShape::Rise:
                // Holds the original until `center`, then moves to the variation by the last frame.
                return makeCall ("fade", { std::move (base), std::move (target),
                                           makeNumber (roundNice (std::clamp (p.center, 0.0, 0.95))), makeNumber (1.0) });

            case SweepShape::Fall:
                // The variation at the first frame, back to the original by `center`.
                return makeCall ("fade", { std::move (target), std::move (base),
                                           makeNumber (0.0), makeNumber (roundNice (std::clamp (p.center, 0.05, 1.0))) });
        }

        return makeCall ("sweep", { std::move (base), std::move (target) });
    }

    NodePtr makeMotionMorph (NodePtr origWave, NodePtr mutWave, const SweepProfile& p)
    {
        if (p.shape == SweepShape::Ramp && std::abs (p.curve - 0.5) < 1e-6)
        {
            if (p.reversed)
                return makeCall ("morph", { std::move (mutWave), std::move (origWave) });
            return makeCall ("morph", { std::move (origWave), std::move (mutWave) });
        }

        auto env = makeMotionEnvelope (makeNumber (0.0), makeNumber (1.0), p);
        return makeCall ("mix", { std::move (origWave), std::move (mutWave), std::move (env) });
    }

    struct Slot
    {
        NodePtr* slot;
        Node* parent;
        size_t index;
    };

    void collectSlots (NodePtr& slot, Node* parent, size_t index, std::vector<Slot>& out)
    {
        out.push_back ({ &slot, parent, index });
        for (size_t i = 0; i < slot->children.size(); ++i)
            collectSlots (slot->children[i], slot.get(), i, out);
    }

    class Mutations
    {
    public:
        Mutations (std::mt19937& r, Mode m) : rng (r), mode (m), lib (Library::instance()) {}

        using Fn = std::function<std::string (std::vector<Slot>&, NodePtr&)>;

        struct Entry
        {
            double weight;
            const char* kind; // used to keep a batch varied (see mutate())
            Fn fn;
        };

        using Table = std::vector<Entry>;

        /** State for the current candidate (reset by mutate() before each attempt). */
        std::vector<std::string> kinds;
        SweepProfile activeProfile;
        bool usedSweep = false;
        std::vector<uint64_t> motionNodeIds;

        /** Every variation must follow activeProfile (the user chose a distribution), so no wobbles. */
        bool profileLocked = false;

        /** Fades from `origWave` into `mutWave` with the active profile (a static change heard only where the profile says). */
        NodePtr fadeIn (NodePtr origWave, NodePtr mutWave) { return morphWaves (std::move (origWave), std::move (mutWave)); }

        /** Mutations that add character to a freshly started sound. */
        Table enhancerTable()
        {
            return {
                { 2.4, "shape",    [this] (auto& s, auto&)      { return wrapShaper (s); } },
                { 1.8, "phase",    [this] (auto& s, auto&)      { return warpPhase (s); } },
                { 1.4, "harmonic", [this] (auto&, auto& scope2) { return addHarmonic (scope2); } },
                { 1.2, "selfMod",  [this] (auto& s, auto&)      { return addSelfMod (s); } },
                { 1.0, "symmetry", [this] (auto& s, auto&)      { return mutateSymmetry (s); } },
                { 0.9, "window",   [this] (auto& s, auto&)      { return applyWindow (s); } },
                { 0.9, "ring",     [this] (auto& s, auto&)      { return ringWithStarter (s); } },
                { 0.8, "layer",    [this] (auto&, auto& scope2) { return addLayer (scope2); } },
            };
        }

        /**
            Builds a new sound in `scope`: a starter, then usually one or two enhancers (a shaper, a phase
            trick, an extra harmonic...), then motion if `withMotion`. Counts as one kind (by its starter)
            so a batch of new sounds starts from different places.
        */
        std::string freshSound (NodePtr& scope, bool withMotion)
        {
            auto st = starter();
            const std::string starterKind = st.kind;
            scope = st.node;

            std::string desc = st.name;
            if (! desc.empty())
                desc[0] = (char) std::toupper ((unsigned char) desc[0]);

            const auto savedKinds = kinds;
            const double r = uniform (0.0, 1.0);
            const int enhancers = r < 0.15 ? 0 : (r < 0.65 ? 1 : 2);
            const auto enh = enhancerTable();

            auto lowerFirst = [] (std::string t)
            {
                if (t.size() > 1 && std::isupper ((unsigned char) t[0]) && ! std::isupper ((unsigned char) t[1]))
                    t[0] = (char) std::tolower ((unsigned char) t[0]);
                return t;
            };

            for (int i = 0; i < enhancers; ++i)
            {
                auto d = applyFrom (scope, enh);
                if (! d.empty())
                    desc += ", " + lowerFirst (d);
            }

            if (withMotion)
            {
                Table moves;
                for (auto& entry : motionTable())
                    if (std::string (entry.kind) != "range")
                        moves.push_back (entry);
                auto d = applyFrom (scope, moves);
                if (! d.empty())
                    desc += ", " + lowerFirst (d);
            }

            kinds = savedKinds;
            kinds.push_back ("fresh:" + starterKind);
            lastStarter = starterKind;
            return desc;
        }

        /** Picks a varied motion profile: forward, reverse, curved, middle/early/late peak, or dip. */
        SweepProfile randomSweepProfile()
        {
            SweepProfile p;
            const double roll = uniform (0.0, 1.0);

            if (roll < 0.24)
            {
                p.shape = SweepShape::Ramp;
                p.reversed = false;
                p.curve = pickFrom (std::vector<double> { 0.5, 0.5, 0.25, 0.75 });
            }
            else if (roll < 0.48)
            {
                p.shape = SweepShape::Ramp;
                p.reversed = true;
                p.curve = pickFrom (std::vector<double> { 0.5, 0.5, 0.25, 0.75 });
            }
            else if (roll < 0.68)
            {
                p.shape = SweepShape::Peak;
                p.center = 0.5;
                p.width = pickFrom (std::vector<double> { 0.16, 0.25, 0.38 });
            }
            else if (roll < 0.79)
            {
                p.shape = SweepShape::Peak;
                p.center = pickFrom (std::vector<double> { 0.25, 0.30 });
                p.width = pickFrom (std::vector<double> { 0.15, 0.22 });
            }
            else if (roll < 0.90)
            {
                p.shape = SweepShape::Peak;
                p.center = pickFrom (std::vector<double> { 0.70, 0.75 });
                p.width = pickFrom (std::vector<double> { 0.15, 0.22 });
            }
            else
            {
                p.shape = SweepShape::Dip;
                p.center = pickFrom (std::vector<double> { 0.5, 0.5, 0.28, 0.72 });
                p.width = pickFrom (std::vector<double> { 0.18, 0.25, 0.36 });
            }

            return p;
        }

        /** Mutations that change the wave's shape. */
        Table shapeTable()
        {
            return {
                { 2.5, "nudge",    [this] (auto& s, auto&)      { return nudgeNumber (s); } },
                { 2.0, "swap",     [this] (auto& s, auto&)      { return swapFunction (s); } },
                { 2.2, "shape",    [this] (auto& s, auto&)      { return wrapShaper (s); } },
                { 1.5, "layer",    [this] (auto&, auto& scope2) { return addLayer (scope2); } },
                { 1.6, "harmonic", [this] (auto&, auto& scope2) { return addHarmonic (scope2); } },
                { 1.6, "phase",    [this] (auto& s, auto&)      { return warpPhase (s); } },
                { 1.2, "window",   [this] (auto& s, auto&)      { return applyWindow (s); } },
                { 1.2, "selfMod",  [this] (auto& s, auto&)      { return addSelfMod (s); } },
                { 1.2, "symmetry", [this] (auto& s, auto&)      { return mutateSymmetry (s); } },
                { 1.0, "fill",     [this] (auto& s, auto&)      { return fillEmpty (s); } },
                { 3.0, "seed",     [this] (auto& s, auto&)      { return seedEmpty (s); } },
                { 1.1, "ring",     [this] (auto& s, auto&)      { return ringWithStarter (s); } },
                { 0.6, "replace",  [this] (auto& s, auto&)      { return replaceBranch (s); } },
                { 0.6, "simplify", [this] (auto& s, auto&)      { return simplifyBranch (s); } },
            };
        }

        /** Mutations that make the wave change across the frames (randomized direction, peak, or skew). */
        Table motionTable()
        {
            return {
                { 2.0, "sweep",        [this] (auto& s, auto&)      { return addMotion (s); } },
                { 1.3, "wobble",       [this] (auto& s, auto&)      { return addWobble (s); } },
                { 2.2, "morph",        [this] (auto&, auto& scope2) { return morphToVariant (scope2); } },
                { 2.0, "sweepShape",   [this] (auto& s, auto&)      { return sweepShaper (s); } },
                { 1.6, "sweepPhase",   [this] (auto& s, auto&)      { return sweepPhase (s); } },
                { 1.6, "sweepLayer",   [this] (auto&, auto& scope2) { return sweepAddLayer (scope2); } },
                { 1.2, "sweepWindow",  [this] (auto& s, auto&)      { return sweepWindow (s); } },
                { 1.2, "sweepSelfMod", [this] (auto& s, auto&)      { return sweepSelfMod (s); } },
                { 1.2, "sweepOsc",     [this] (auto& s, auto&)      { return sweepOscParam (s); } },
                { 1.0, "range",        [this] (auto& s, auto&)      { return changeMotionRange (s); } },
            };
        }

        /** Applies one random mutation inside the subtree held by `scope`. Returns a description or "". */
        std::string apply (NodePtr& scope, MutateFocus focus)
        {
            // An empty formula (or part) can only be started, so build something worth hearing in it.
            if (scope->kind == NodeKind::Empty)
                return freshSound (scope, focus == MutateFocus::Motion || (focus == MutateFocus::Any && chance (0.5)));

            Table table;
            if (focus != MutateFocus::Motion)
                table = shapeTable();
            if (focus != MutateFocus::Shape)
                for (auto& entry : motionTable())
                    table.push_back (entry);

            return applyFrom (scope, table);
        }

        std::string applyFrom (NodePtr& scope, const Table& table)
        {
            std::vector<Slot> slots;
            collectSlots (scope, nullptr, 0, slots);

            // An empty formula (or part) can only be started, so start it with something.
            if (scope->kind == NodeKind::Empty)
            {
                auto d = seedEmpty (slots);
                if (! d.empty())
                {
                    kinds.push_back ("seed:" + lastStarter);
                    return d;
                }
            }

            double total = 0.0;
            for (auto& t : table) total += t.weight;

            for (int attempt = 0; attempt < 10; ++attempt)
            {
                double pick = uniform (0.0, total);
                for (auto& entry : table)
                {
                    if (pick < entry.weight)
                    {
                        lastStarter.clear();
                        auto d = entry.fn (slots, scope);
                        if (! d.empty())
                        {
                            // Starters count by what they started, so a batch isn't all "add a formant".
                            kinds.push_back (lastStarter.empty() ? std::string (entry.kind) : std::string (entry.kind) + ":" + lastStarter);
                            return d;
                        }
                        break;
                    }
                    pick -= entry.weight;
                }
            }

            return {};
        }

    private:
        std::mt19937& rng;
        Mode mode;
        const Library& lib;
        std::string lastStarter; // the kind of starter the current mutation used, if any

        double uniform (double lo, double hi) { return std::uniform_real_distribution<double> (lo, hi) (rng); }
        int integer (int lo, int hi) { return std::uniform_int_distribution<int> (lo, hi) (rng); }
        bool chance (double p) { return uniform (0.0, 1.0) < p; }

        template <typename T>
        const T& pickFrom (const std::vector<T>& v) { return v[(size_t) integer (0, (int) v.size() - 1)]; }

        std::vector<Slot*> filter (std::vector<Slot>& slots, const std::function<bool (const Slot&)>& pred)
        {
            std::vector<Slot*> r;
            for (auto& s : slots)
                if (pred (s))
                    r.push_back (&s);
            return r;
        }

        /** "sine's cycles: " for a call input, "× input: " for an operator, "" at the top. */
        std::string describeSlot (const Slot& s) const
        {
            if (s.parent == nullptr)
                return "";

            if (s.parent->kind == NodeKind::Call)
                if (auto* spec = lib.argSpecFor (*s.parent, s.index))
                    return s.parent->name + "'s " + spec->name + ": ";

            return lib.displayName (*s.parent) + " input: ";
        }

        NodePtr envelope (double from, double to)
        {
            auto node = makeMotionEnvelope (numberNode (from), numberNode (to), activeProfile);
            motionNodeIds.push_back (node->id);
            usedSweep = true;
            return node;
        }

        NodePtr morphWaves (NodePtr origWave, NodePtr mutWave)
        {
            auto node = makeMotionMorph (std::move (origWave), std::move (mutWave), activeProfile);
            motionNodeIds.push_back (node->id);
            usedSweep = true;
            return node;
        }

        double nudged (double v)
        {
            if (v == 0.0)
                return roundNice (uniform (0.2, 0.8));

            const bool integral = v == std::floor (v) && std::abs (v) >= 1.0 && std::abs (v) <= 64.0;

            if (integral)
            {
                std::vector<double> options = { v + 1, v - 1, v + 2, v * 2, std::round (v / 2) };
                std::vector<double> valid;
                for (auto o : options)
                    if (o != v && o != 0.0)
                        valid.push_back (o);
                return pickFrom (valid);
            }

            if (std::abs (v) < 1.0)
            {
                for (int i = 0; i < 20; ++i)
                {
                    const double candidate = roundNice (uniform (0.05, 0.95)) * (v < 0 ? -1.0 : 1.0);
                    if (std::abs (candidate - v) > 0.15)
                        return candidate;
                }
                return roundNice (v < 0 ? v + 0.3 : (v > 0.5 ? v - 0.3 : v + 0.3));
            }

            static const double factors[] = { 0.5, 0.66, 1.5, 2.0 };
            return roundNice (v * factors[integer (0, 3)]);
        }

        std::string nudgeNumber (std::vector<Slot>& slots)
        {
            auto nums = filter (slots, [] (const Slot& s) { return (*s.slot)->kind == NodeKind::Number; });
            if (nums.empty())
                return {};

            auto* picked = pickFrom (nums);
            auto& node = **picked->slot;
            const double before = node.number;
            node.number = nudged (before);
            if (node.number == before)
                return {};

            return describeSlot (*picked) + formatNumber (before) + " \xE2\x86\x92 " + formatNumber (node.number);
        }

        std::string swapFunction (std::vector<Slot>& slots)
        {
            auto calls = filter (slots, [] (const Slot& s)
            {
                const auto& n = **s.slot;
                return (n.kind == NodeKind::Call || n.kind == NodeKind::Operator) && ! n.bypassed;
            });

            if (calls.empty())
                return {};

            auto& node = **pickFrom (calls)->slot;

            if (node.kind == NodeKind::Operator)
            {
                std::vector<std::string> options;
                if (node.name == "+") options = { "-", "*" };
                else if (node.name == "-") options = { "+" };
                else if (node.name == "*") options = { "+" };
                if (options.empty())
                    return {};

                const auto before = lib.displayName (node);
                node.name = pickFrom (options);
                return "Changed " + before + " to " + lib.displayName (node);
            }

            static const std::vector<std::vector<std::string>> groups = {
                { "sine", "saw", "square", "triangle" },
                { "fold", "softclip", "clip", "bend", "crush", "rectify" },
                { "mix", "ring", "morph" },
                { "fm", "sync", "quantize", "warp" },
                { "falloff", "lowpass", "highpass", "formant", "hollow" },
                { "lpf", "hpf", "bpf", "notch" },
                { "phaser", "flanger" },
                { "sin", "cos" },
                { "tanh", "atan" },
                { "floor", "round", "ceil" },
                { "min", "max" },
                { "layer_add", "layer_sub", "layer_mix", "layer_ring" },
            };

            for (auto& g : groups)
            {
                if (std::find (g.begin(), g.end(), node.name) == g.end())
                    continue;

                std::vector<std::string> others;
                for (auto& name : g)
                    if (name != node.name)
                        others.push_back (name);

                const auto replacement = pickFrom (others);
                const auto* def = lib.function (replacement);
                if (def == nullptr)
                    return {};

                // Keep the inputs that mean the same thing; reset the rest to defaults.
                const auto* oldDef = lib.function (node.name);
                const size_t keep = (oldDef != nullptr && oldDef->category == Category::Oscillator) ? 2
                                  : (oldDef != nullptr && oldDef->category == Category::Layer) ? 3 // keep the base, wave and curve
                                  : (oldDef != nullptr && oldDef->category == Category::Combiner) ? 2
                                  : (oldDef != nullptr && oldDef->category == Category::Effect) ? 4 // same inputs, same meaning
                                  : (oldDef != nullptr && oldDef->category == Category::Spectral) ? 0 : 1;

                std::vector<NodePtr> kids;
                for (size_t i = 0; i < def->args.size(); ++i)
                    kids.push_back (i < keep && i < node.children.size() ? node.children[i] : makeEmpty());

                const auto before = node.name;
                node.name = replacement;
                node.children = std::move (kids);
                return "Swapped " + before + " for " + replacement;
            }

            return {};
        }

        NodePtr numberNode (double v) { return makeNumber (roundNice (v)); }

        std::string wrapShaper (std::vector<Slot>& slots)
        {
            if (mode == Mode::Spectral)
            {
                auto targets = filter (slots, [] (const Slot& s) { return ! (*s.slot)->isLeaf(); });
                if (targets.empty())
                    return {};

                auto& slot = *pickFrom (targets)->slot;
                switch (integer (0, 5))
                {
                    case 0:
                        slot = makeOperator ("*", { slot, makeCall ("lowpass", { numberNode (integer (4, 32)), makeEmpty() }) });
                        return "Shaped the spectrum with lowpass";
                    case 1:
                        slot = makeOperator ("*", { slot, makeCall ("hollow", { numberNode (uniform (0.5, 1.0)) }) });
                        return "Shaped the spectrum with hollow";
                    case 2:
                        slot = makeOperator ("*", { slot, makeCall ("highpass", { numberNode (integer (2, 8)), makeEmpty() }) });
                        return "Shaped the spectrum with highpass";
                    case 3:
                        slot = makeOperator ("*", { slot, makeCall ("formant", { numberNode (integer (3, 20)), numberNode (integer (2, 6)) }) });
                        return "Shaped the spectrum with formant";
                    case 4:
                    {
                        auto bp = op ("*", makeCall ("lowpass", { numberNode (integer (10, 28)), makeEmpty() }),
                                           makeCall ("highpass", { numberNode (integer (2, 8)), makeEmpty() }));
                        slot = op ("*", slot, bp);
                        return "Bandpassed the spectrum";
                    }
                    default:
                    {
                        auto comb = op ("+", numberNode (0.5), op ("*", numberNode (0.5),
                                        makeCall ("cos", { op ("/", op ("*", makeVariable ("tau"), makeVariable ("harmonic")), numberNode (integer (3, 10))) })));
                        slot = op ("*", slot, comb);
                        return "Notched the spectrum with a comb";
                    }
                }
            }

            auto targets = filter (slots, [] (const Slot& s)
            {
                const auto& n = **s.slot;
                return n.kind == NodeKind::Call || n.kind == NodeKind::Operator;
            });

            if (targets.empty())
                return {};

            auto& slot = *pickFrom (targets)->slot;
            NodePtr wrapped;
            std::string label;

            switch (integer (0, 6))
            {
                case 0:  wrapped = makeCall ("fold", { slot, numberNode (uniform (0.2, 0.9)) }); label = "fold"; break;
                case 1:  wrapped = makeCall ("softclip", { slot, numberNode (uniform (0.2, 0.9)) }); label = "softclip"; break;
                case 2:  wrapped = makeCall ("clip", { slot, numberNode (uniform (0.2, 0.85)) }); label = "clip"; break;
                case 3:  wrapped = makeCall ("bend", { slot, numberNode (chance (0.5) ? uniform (0.15, 0.35) : uniform (0.65, 0.85)) }); label = "bend"; break;
                case 4:  wrapped = makeCall ("crush", { slot, numberNode (integer (2, 6)) }); label = "crush"; break;
                case 5:  wrapped = makeCall ("rectify", { slot }); label = "rectify"; break;
                default:
                {
                    const double bias = (chance (0.5) ? 1.0 : -1.0) * uniform (0.2, 0.55);
                    wrapped = makeCall (chance (0.5) ? "softclip" : "fold", { op ("+", slot, numberNode (bias)), numberNode (uniform (0.25, 0.8)) });
                    label = "asymmetric " + wrapped->name;
                    break;
                }
            }

            slot = wrapped;
            return "Wrapped part of the formula in " + label;
        }

        // ---- Starters: the building blocks of a new sound ----------------------------------

        struct Starter
        {
            NodePtr node;
            std::string name;  // "an FM tone"
            std::string kind;  // "fm"
        };

        std::string randomOscillator()
        {
            static const std::vector<std::string> oscs = { "sine", "saw", "square", "triangle" };
            return pickFrom (oscs);
        }

        NodePtr oscillator (const std::string& name, NodePtr phase, double cycles)
        {
            std::vector<NodePtr> kids { phase ? phase : makeEmpty() };
            kids.push_back (cycles == 1.0 ? makeEmpty() : numberNode (cycles));
            if (name == "square")
                kids.push_back (makeEmpty());
            return makeCall (name, std::move (kids));
        }

        NodePtr op (const char* sym, NodePtr a, NodePtr b) { return makeOperator (sym, { std::move (a), std::move (b) }); }

        Starter waveStarter()
        {
            const auto osc = randomOscillator();

            switch (integer (0, 15))
            {
                case 0:
                {
                    const double k = pickFrom (std::vector<double> { 1, 1, 2, 3 });
                    return { oscillator (osc, nullptr, k), "a " + osc + " wave", "osc-" + osc };
                }
                case 1:
                    return { makeCall ("square", { makeEmpty(), numberNode (integer (1, 2)), numberNode (uniform (0.06, 0.35)) }),
                             "a narrow pulse wave", "pulse" };
                case 2:
                {
                    // A few harmonics added together: the basis of additive synthesis.
                    NodePtr sum = oscillator ("sine", nullptr, 1);
                    const int count = integer (2, 4);
                    for (int h = 0; h < count; ++h)
                        sum = op ("+", sum, op ("*", numberNode (uniform (0.15, 0.7)), oscillator ("sine", nullptr, integer (2, 9))));
                    return { sum, "a few sine harmonics added together", "additive" };
                }
                case 3:
                {
                    const auto modOsc = pickFrom (std::vector<std::string> { "sine", "triangle", "saw" });
                    return { oscillator ("sine", makeCall ("fm", { makeVariable ("phase"), oscillator (modOsc, nullptr, integer (1, 5)),
                                                                   numberNode (uniform (0.1, 0.6)) }), 1),
                             "an FM tone", "fm" };
                }
                case 4:
                    return { oscillator ("saw", makeCall ("sync", { makeVariable ("phase"), numberNode (1.5 + 0.5 * integer (0, 6)) }), 1),
                             "a hard-sync saw", "sync" };
                case 5:
                    return { op ("*", oscillator (osc, nullptr, 1), oscillator (randomOscillator(), nullptr, integer (2, 7))),
                             "two waves multiplied (ring)", "ring" };
                case 6:
                    return { makeCall ("mix", { oscillator (osc, nullptr, 1), oscillator (randomOscillator(), nullptr, integer (2, 6)),
                                                numberNode (uniform (0.25, 0.6)) }),
                             "two waves blended", "blend" };
                case 7:
                {
                    static const std::vector<std::string> shapers = { "fold", "softclip", "bend" };
                    const auto shaper = pickFrom (shapers);
                    const double amount = shaper == "bend" ? (chance (0.5) ? uniform (0.1, 0.3) : uniform (0.7, 0.9)) : uniform (0.3, 0.9);
                    return { makeCall (shaper, { oscillator (osc, nullptr, 1), numberNode (amount) }),
                             "a " + osc + " through " + shaper, "shaped" };
                }
                case 8:
                    return { oscillator (osc, makeCall ("quantize", { makeVariable ("phase"), numberNode (integer (4, 16)) }), 1),
                             "a stepped " + osc, "stepped" };
                case 9:
                    return { oscillator (osc, makeCall ("warp", { makeVariable ("phase"),
                                                                  numberNode (chance (0.5) ? uniform (0.1, 0.3) : uniform (0.7, 0.9)) }), 1),
                             "a phase-warped " + osc, "warped" };
                case 10:
                    // A burst of cycles that dies away within each period: buzzy, vocal tones.
                    return { op ("*", oscillator ("sine", nullptr, integer (3, 12)),
                                 op ("^", op ("-", numberNode (1), makeVariable ("phase")), numberNode (uniform (1.0, 4.0)))),
                             "a decaying burst of sine cycles", "burst" };
                case 11:
                    // Windowed formant / VOSIM-style vocal wave.
                    return { op ("*", oscillator ("sine", nullptr, integer (3, 10)),
                                 op ("^", makeCall ("sin", { op ("*", makeVariable ("pi"), makeVariable ("phase")) }), numberNode (uniform (1.5, 4.0)))),
                             "a vocal formant wave", "formant" };
                case 12:
                    // Asymmetric wavefolder: adds warm even + odd harmonics.
                    return { makeCall ("fold", { op ("+", oscillator (osc, nullptr, 1), numberNode (uniform (0.25, 0.55))),
                                                 numberNode (uniform (0.3, 0.8)) }),
                             "an asymmetric folded " + osc, "asymFold" };
                case 13:
                    // Rectified / sharkfin-like shape.
                    return { makeCall ("rectify", { oscillator (pickFrom (std::vector<std::string> { "saw", "sine", "triangle" }), nullptr, integer (1, 2)) }),
                             "a rectified wave", "rectified" };
                case 14:
                    // Split-cycle hybrid: two different waves stitched in one cycle.
                    return { makeCall ("if", { op ("<", makeVariable ("phase"), numberNode (uniform (0.3, 0.7))),
                                               oscillator (osc, nullptr, 1),
                                               oscillator (randomOscillator(), nullptr, integer (2, 5)) }),
                             "a split-cycle hybrid wave", "split" };
                default:
                    return { makeCall ("steps", { makeEmpty(), numberNode (integer (6, 32)) }), "random steps", "steps" };
            }
        }

        Starter spectralStarter()
        {
            auto falloff = [this] (double lo, double hi) { return makeCall ("falloff", { numberNode (uniform (lo, hi)) }); };

            switch (integer (0, 12))
            {
                case 0: return { falloff (0.5, 2.2), "a simple harmonic slope", "slope" };
                case 1: return { op ("*", makeCall ("hollow", { makeEmpty() }), falloff (0.7, 1.6)), "odd harmonics only (hollow)", "hollow" };
                case 2: return { op ("*", falloff (0.4, 1.2), makeCall ("lowpass", { numberNode (integer (4, 24)), numberNode (integer (1, 4)) })),
                                 "a filtered slope", "lowpass" };
                case 3:
                    return { op ("*", falloff (0.8, 1.3), op ("+", op ("+", numberNode (0.15),
                                 makeCall ("formant", { numberNode (integer (3, 8)), numberNode (integer (1, 3)) })),
                                 op ("*", numberNode (uniform (0.4, 0.9)), makeCall ("formant", { numberNode (integer (10, 24)), numberNode (integer (2, 4)) })))),
                             "a vowel (two formants)", "vowel" };
                case 4: return { op ("*", makeCall ("highpass", { numberNode (integer (3, 10)), makeEmpty() }), falloff (0.5, 1.2)),
                                 "a thin, airy spectrum", "highpass" };
                case 5:
                {
                    // A comb: regular notches across the harmonics, like a flanger frozen in place.
                    auto notches = op ("+", numberNode (0.5), op ("*", numberNode (0.5),
                                       makeCall ("cos", { op ("/", op ("*", makeVariable ("tau"), makeVariable ("harmonic")), numberNode (integer (3, 9))) })));
                    return { op ("*", falloff (0.6, 1.4), notches), "a comb (notched) spectrum", "comb" };
                }
                case 6:
                    return { op ("*", falloff (0.6, 1.5), makeCall ("abs", { makeCall ("noise", { op ("+", makeVariable ("harmonic"), numberNode (integer (1, 99) * 37)) }) })),
                             "a random spectrum", "random" };
                case 7: return { makeCall ("formant", { numberNode (integer (2, 12)), numberNode (uniform (0.6, 3.0)) }), "a single resonance", "resonance" };
                case 8: return { op ("*", falloff (0.7, 1.5), op ("-", numberNode (1), op ("*", numberNode (uniform (0.4, 0.9)), makeCall ("even", { makeVariable ("harmonic") })))),
                                 "a partly hollow slope", "partlyHollow" };
                case 9:
                    // Bandpass spectrum: keeps a mid-range band of harmonics.
                    return { op ("*", makeCall ("lowpass", { numberNode (integer (12, 30)), numberNode (2) }),
                                      makeCall ("highpass", { numberNode (integer (2, 8)), numberNode (2) })),
                             "a bandpassed spectrum", "bandpass" };
                case 10:
                    // Bell-like cluster of two narrow formants.
                    return { op ("+", makeCall ("formant", { numberNode (integer (1, 4)), numberNode (uniform (0.6, 1.5)) }),
                                      op ("*", numberNode (uniform (0.4, 0.9)), makeCall ("formant", { numberNode (integer (7, 19)), numberNode (uniform (0.8, 2.0)) }))),
                             "a metallic bell spectrum", "bell" };
                case 11:
                    // Even harmonics emphasized (octave-shifted organ feel).
                    return { op ("*", makeCall ("even", { makeVariable ("harmonic") }), falloff (0.6, 1.5)),
                             "even harmonics only", "evenOnly" };
                default: return { makeCall ("lowpass", { numberNode (integer (6, 40)), numberNode (4) }), "a flat, buzzy spectrum with a cutoff", "flat" };
            }
        }

        Starter starter() { return mode == Mode::Spectral ? spectralStarter() : waveStarter(); }

        /** Fills an empty slot (or an empty formula) with a starter. */
        std::string seedEmpty (std::vector<Slot>& slots)
        {
            auto empties = filter (slots, [this] (const Slot& s)
            {
                if ((*s.slot)->kind != NodeKind::Empty)
                    return false;
                if (s.parent == nullptr)
                    return true; // an empty formula
                auto* spec = lib.argSpecFor (*s.parent, s.index);
                // Number defaults are handled by fillEmpty and phase inputs by warpPhase; wave inputs get a starter.
                if (spec != nullptr && spec->name == "phase")
                    return false;
                return spec == nullptr || ! spec->defaultTree || spec->defaultTree->kind != NodeKind::Number;
            });

            if (empties.empty())
                return {};

            auto* picked = pickFrom (empties);
            auto st = starter();
            lastStarter = st.kind;
            *picked->slot = st.node;
            return "Started with " + st.name;
        }

        std::string addLayer (NodePtr& scope)
        {
            if (scope->kind == NodeKind::Empty)
                return {};

            auto st = starter();
            lastStarter = st.kind;
            const double amount = roundNice (uniform (0.2, 0.5));

            if (mode == Mode::Spectral)
            {
                scope = op ("+", scope, op ("*", numberNode (amount), st.node));
                return "Added " + st.name;
            }

            scope = makeCall ("mix", { scope, st.node, numberNode (amount) });
            return "Mixed in " + st.name;
        }

        std::string ringWithStarter (std::vector<Slot>& slots)
        {
            auto targets = filter (slots, [] (const Slot& s) { return (*s.slot)->kind == NodeKind::Call || (*s.slot)->kind == NodeKind::Operator; });
            if (targets.empty())
                return {};

            auto& slot = *pickFrom (targets)->slot;

            if (mode == Mode::Spectral)
            {
                auto st = spectralStarter();
                lastStarter = st.kind;
                slot = op ("*", slot, st.node);
                return "Shaped part of the spectrum by " + st.name;
            }

            const auto osc = randomOscillator();
            slot = op ("*", slot, oscillator (osc, nullptr, integer (2, 8)));
            lastStarter = osc;
            return "Multiplied part of the formula by a " + osc + " (ring)";
        }

        std::string replaceBranch (std::vector<Slot>& slots)
        {
            auto targets = filter (slots, [] (const Slot& s)
            {
                return s.parent != nullptr && ((*s.slot)->kind == NodeKind::Call || (*s.slot)->kind == NodeKind::Operator);
            });

            if (targets.empty())
                return {};

            auto& slot = *pickFrom (targets)->slot;
            const auto before = toText (*slot);
            auto st = starter();
            lastStarter = st.kind;
            slot = st.node;
            return "Replaced " + (before.size() > 20 ? before.substr (0, 18) + "..." : before) + " with " + st.name;
        }

        std::string addHarmonic (NodePtr& scope)
        {
            if (scope->kind == NodeKind::Empty)
                return {};

            if (mode == Mode::Spectral)
            {
                if (chance (0.65))
                {
                    const int center = integer (2, 24);
                    const double width = roundNice (uniform (1.0, 4.0));
                    const double amt = roundNice (uniform (0.25, 0.8));
                    scope = op ("+", scope, op ("*", numberNode (amt), makeCall ("formant", { numberNode (center), numberNode (width) })));
                    return "Boosted harmonics around #" + std::to_string (center);
                }

                const bool cutOdd = chance (0.5);
                const double amt = roundNice (uniform (0.4, 0.9));
                scope = op ("*", scope, op ("-", numberNode (1), op ("*", numberNode (amt),
                                                makeCall (cutOdd ? "odd" : "even", { makeVariable ("harmonic") }))));
                return cutOdd ? "Dipped odd harmonics" : "Dipped even harmonics";
            }

            const int h = pickFrom (std::vector<int> { 2, 3, 4, 5, 6, 7 });
            const auto osc = chance (0.7) ? std::string ("sine") : std::string ("triangle");
            const double amt = roundNice (uniform (0.2, 0.55));
            scope = op ("+", scope, op ("*", numberNode (amt), oscillator (osc, nullptr, h)));
            return "Layered harmonic " + std::to_string (h) + " (" + osc + ")";
        }

        std::string applyWindow (std::vector<Slot>& slots)
        {
            if (mode == Mode::Spectral)
                return {};

            auto targets = filter (slots, [] (const Slot& s)
            {
                const auto& n = **s.slot;
                return n.kind == NodeKind::Call || n.kind == NodeKind::Operator;
            });

            if (targets.empty())
                return {};

            auto& slot = *pickFrom (targets)->slot;
            const double power = roundNice (uniform (1.2, 3.5));

            switch (integer (0, 2))
            {
                case 0:
                    slot = op ("*", slot, op ("^", makeCall ("sin", { op ("*", makeVariable ("pi"), makeVariable ("phase")) }), numberNode (power)));
                    return "Windowed the cycle with a bell curve";
                case 1:
                    slot = op ("*", slot, op ("^", op ("-", numberNode (1), makeVariable ("phase")), numberNode (power)));
                    return "Tapered the cycle with a decay curve";
                default:
                    slot = op ("*", slot, op ("^", makeVariable ("phase"), numberNode (power)));
                    return "Tapered the cycle with a rising curve";
            }
        }

        std::string addSelfMod (std::vector<Slot>& slots)
        {
            if (mode == Mode::Spectral)
                return {};

            auto targets = filter (slots, [] (const Slot& s)
            {
                const auto& n = **s.slot;
                return n.kind == NodeKind::Call || n.kind == NodeKind::Operator;
            });

            if (targets.empty())
                return {};

            auto& slot = *pickFrom (targets)->slot;

            if (chance (0.55))
            {
                const double amt = roundNice (uniform (0.15, 0.65));
                slot = oscillator ("sine", makeCall ("fm", { makeVariable ("phase"), slot, numberNode (amt) }), 1);
                return "Fed the wave into a sine's phase (self-FM)";
            }

            const int h = integer (2, 7);
            const double amt = roundNice (uniform (0.35, 0.85));
            slot = op ("*", slot, op ("+", numberNode (1), op ("*", numberNode (amt), oscillator ("sine", nullptr, h))));
            return "Added AM sidebands at harmonic " + std::to_string (h);
        }

        std::string mutateSymmetry (std::vector<Slot>& slots)
        {
            auto targets = filter (slots, [] (const Slot& s)
            {
                const auto& n = **s.slot;
                return n.kind == NodeKind::Call || n.kind == NodeKind::Operator;
            });

            if (targets.empty())
                return {};

            auto& slot = *pickFrom (targets)->slot;

            if (mode == Mode::Spectral)
            {
                if (chance (0.5))
                {
                    const int center = integer (3, 20);
                    const double width = roundNice (uniform (1.2, 4.0));
                    const double depth = roundNice (uniform (0.6, 1.0));
                    slot = op ("*", slot, op ("-", numberNode (1), op ("*", numberNode (depth), makeCall ("formant", { numberNode (center), numberNode (width) }))));
                    return "Carved a spectral notch around harmonic " + std::to_string (center);
                }

                const double p = chance (0.5) ? roundNice (uniform (0.4, 0.7)) : roundNice (uniform (1.5, 2.4));
                slot = op ("^", makeCall ("abs", { slot }), numberNode (p));
                return p < 1.0 ? "Flattened the spectrum (brighter)" : "Sharpened the spectrum (more focused)";
            }

            if (chance (0.55))
            {
                const double split = roundNice (uniform (0.3, 0.7));
                const auto otherOsc = randomOscillator();
                slot = makeCall ("if", { op ("<", makeVariable ("phase"), numberNode (split)),
                                         slot,
                                         oscillator (otherOsc, nullptr, integer (1, 4)) });
                return "Split the cycle with a " + otherOsc + " in the second half";
            }

            const double negScale = roundNice (uniform (0.15, 0.55));
            slot = makeCall ("if", { op (">", slot, numberNode (0)), cloneTree (*slot, true), op ("*", slot, numberNode (negScale)) });
            return "Made the wave asymmetric (even harmonics)";
        }

        std::string simplifyBranch (std::vector<Slot>& slots)
        {
            if (slots.size() < 7)
                return {};

            auto targets = filter (slots, [] (const Slot& s)
            {
                const auto& n = **s.slot;
                if (n.kind != NodeKind::Call && n.kind != NodeKind::Operator)
                    return false;
                if (n.children.empty() || ! n.children[0])
                    return false;
                return ! n.children[0]->isLeaf();
            });

            if (targets.empty())
                return {};

            auto& slot = *pickFrom (targets)->slot;
            const auto removed = lib.displayName (*slot);
            slot = slot->children[0];
            return "Simplified by unwrapping " + removed;
        }

        std::string addMotion (std::vector<Slot>& slots)
        {
            auto nums = filter (slots, [] (const Slot& s)
            {
                const auto& n = **s.slot;
                if (n.kind != NodeKind::Number || n.number == 0.0)
                    return false;
                if (s.parent != nullptr && s.parent->kind == NodeKind::Call
                    && (s.parent->name == "sweep" || s.parent->name == "peak" || s.parent->name == "wobble"))
                    return false;
                return true;
            });

            if (nums.empty())
                return {};

            auto& slot = *pickFrom (nums)->slot;
            const double v = slot->number;
            const bool integral = v == std::floor (v) && std::abs (v) >= 1.0;
            static const double ratios[] = { 0.25, 0.5, 2.0, 3.0 };
            double target = v * ratios[integer (0, 3)];
            if (integral)
                target = std::max (1.0, std::round (target));
            target = roundNice (target);

            if (target == v)
                return {};

            slot = envelope (v, target);
            return "Swept " + formatNumber (v) + " \xE2\x86\x94 " + formatNumber (target);
        }

        std::string warpPhase (std::vector<Slot>& slots)
        {
            if (mode == Mode::Spectral)
                return {};

            auto targets = filter (slots, [this] (const Slot& s)
            {
                const auto& n = **s.slot;
                if (n.kind == NodeKind::Variable && n.name == "phase")
                    return true;

                if (n.kind == NodeKind::Empty && s.parent != nullptr && s.index == 0 && s.parent->kind == NodeKind::Call)
                    if (auto* f = lib.function (s.parent->name))
                        return f->category == Category::Oscillator;

                return false;
            });

            if (targets.empty())
                return {};

            auto& slot = *pickFrom (targets)->slot;
            NodePtr warped;
            std::string label;

            switch (integer (0, 5))
            {
                case 0:
                {
                    const auto modOsc = pickFrom (std::vector<std::string> { "sine", "triangle", "saw" });
                    warped = makeCall ("fm", { makeVariable ("phase"), oscillator (modOsc, nullptr, integer (1, 5)),
                                               numberNode (uniform (0.05, 0.45)) });
                    label = "fm (" + modOsc + ")";
                    break;
                }
                case 1:
                    warped = makeCall ("sync", { makeVariable ("phase"), numberNode (1.5 + 0.5 * integer (0, 5)) });
                    label = "sync";
                    break;
                case 2:
                    warped = makeCall ("warp", { makeVariable ("phase"), numberNode (chance (0.5) ? uniform (0.15, 0.35) : uniform (0.65, 0.85)) });
                    label = "warp";
                    break;
                case 3:
                    warped = makeCall ("quantize", { makeVariable ("phase"), numberNode (pickFrom (std::vector<double> { 6, 8, 12, 16, 24 })) });
                    label = "quantize";
                    break;
                case 4:
                    warped = makeCall ("abs", { op ("-", op ("*", numberNode (2), makeVariable ("phase")), numberNode (1)) });
                    label = "mirror";
                    break;
                default:
                    warped = op ("-", numberNode (1), makeVariable ("phase"));
                    label = "reverse";
                    break;
            }

            slot = warped;
            return "Bent the phase with " + label;
        }

        // ---- Motion: changes across the frames --------------------------------------------

        std::string addWobble (std::vector<Slot>& slots)
        {
            if (profileLocked)
                return {}; // a wobble has its own distribution; the user asked for a specific one

            auto nums = filter (slots, [] (const Slot& s)
            {
                const auto& n = **s.slot;
                if (n.kind != NodeKind::Number || n.number == 0.0)
                    return false;
                if (s.parent != nullptr && s.parent->kind == NodeKind::Call
                    && (s.parent->name == "sweep" || s.parent->name == "peak" || s.parent->name == "wobble"))
                    return false;
                return true;
            });

            if (nums.empty())
                return {};

            auto& slot = *pickFrom (nums)->slot;
            const double v = slot->number;
            const double depth = roundNice (std::max (0.05, std::abs (v) * uniform (0.2, 0.5)));
            const int speed = integer (1, 4);
            slot = makeCall ("wobble", { makeNumber (v), makeNumber (depth), makeNumber (speed) });
            motionNodeIds.push_back (slot->id);
            return "Made " + formatNumber (v) + " wobble " + std::to_string (speed) + "x across the frames";
        }

        std::string morphToVariant (NodePtr& scope)
        {
            auto variant = cloneTree (*scope, true);
            std::string inner;
            const auto shapes = shapeTable();

            for (int i = 0; i < 4 && inner.empty(); ++i)
                inner = applyFrom (variant, shapes);

            if (inner.empty())
                return {};

            scope = morphWaves (scope, variant);
            return "Morphs into a variation (" + inner + ")";
        }

        std::string sweepShaper (std::vector<Slot>& slots)
        {
            auto targets = filter (slots, [] (const Slot& s) { return ! (*s.slot)->isLeaf(); });
            if (targets.empty())
                return {};

            auto& slot = *pickFrom (targets)->slot;

            if (mode == Mode::Spectral)
            {
                switch (integer (0, 5))
                {
                    case 0:
                    {
                        const int a = integer (24, 48), b = integer (3, 10);
                        const bool darken = chance (0.5);
                        slot = op ("*", slot, makeCall ("lowpass", { envelope (darken ? a : b, darken ? b : a), makeEmpty() }));
                        return darken ? "Lowpass cutoff sweeps darker" : "Lowpass cutoff sweeps brighter";
                    }
                    case 1:
                        slot = op ("*", slot, makeCall ("falloff", { envelope (0, roundNice (uniform (0.6, 2.0))) }));
                        return "Spectral falloff sweeps";
                    case 2:
                    {
                        const int from = integer (3, 12), to = integer (14, 30);
                        slot = op ("+", slot, op ("*", numberNode (roundNice (uniform (0.3, 0.7))),
                                                  makeCall ("formant", { envelope (from, to), numberNode (integer (2, 4)) })));
                        return "A formant resonance sweeps through the harmonics";
                    }
                    case 3:
                        slot = op ("*", slot, makeCall ("highpass", { envelope (1, integer (6, 16)), makeEmpty() }));
                        return "Highpass cutoff sweeps through the lows";
                    case 4:
                        slot = op ("*", slot, makeCall ("hollow", { envelope (0, roundNice (uniform (0.7, 1.0))) }));
                        return "Even harmonics fade in and out (hollow)";
                    default:
                    {
                        auto comb = op ("+", numberNode (0.5), op ("*", numberNode (0.5),
                                        makeCall ("cos", { op ("/", op ("*", makeVariable ("tau"), makeVariable ("harmonic")),
                                                                envelope (integer (2, 5), integer (7, 14))) })));
                        slot = op ("*", slot, comb);
                        return "Comb notches sweep across the harmonics";
                    }
                }
            }

            NodePtr wrapped;
            std::string label;
            switch (integer (0, 7))
            {
                case 6:
                    // Fully open at the start, so the first frame stays close to the original.
                    wrapped = makeCall ("lpf", { slot, envelope (1, roundNice (uniform (0.3, 0.55))), numberNode (uniform (0.1, 0.6)) });
                    label = "a lowpass filter";
                    break;
                case 7:
                {
                    const bool phaser = chance (0.5);
                    const double a = roundNice (uniform (0.2, 0.45)), b = roundNice (uniform (0.6, 0.85));
                    const bool up = chance (0.5);
                    wrapped = makeCall (phaser ? "phaser" : "flanger",
                                        { slot, envelope (up ? a : b, up ? b : a), numberNode (uniform (0.3, 0.7)), envelope (0, 1) });
                    label = phaser ? "a phaser" : "a flanger";
                    break;
                }
                case 0:  wrapped = makeCall ("fold", { slot, envelope (0, roundNice (uniform (0.5, 1.0))) }); label = "fold"; break;
                case 1:  wrapped = makeCall ("softclip", { slot, envelope (0, roundNice (uniform (0.5, 1.0))) }); label = "softclip"; break;
                case 2:  wrapped = makeCall ("clip", { slot, envelope (0, roundNice (uniform (0.4, 0.9))) }); label = "clip"; break;
                case 3:  wrapped = makeCall ("bend", { slot, envelope (0.5, chance (0.5) ? roundNice (uniform (0.05, 0.25)) : roundNice (uniform (0.75, 0.95))) }); label = "bend"; break;
                case 4:  wrapped = makeCall ("crush", { slot, envelope (8, integer (2, 4)) }); label = "crush"; break;
                default: wrapped = makeCall ("mix", { cloneTree (*slot, true), makeCall ("rectify", { slot }), envelope (0, 1) }); label = "rectify"; break;
            }

            slot = wrapped;
            return "Sweeps " + label;
        }

        std::string sweepPhase (std::vector<Slot>& slots)
        {
            if (mode == Mode::Spectral)
                return {};

            auto targets = filter (slots, [this] (const Slot& s)
            {
                const auto& n = **s.slot;
                if (n.kind == NodeKind::Variable && n.name == "phase")
                    return true;

                if (n.kind == NodeKind::Empty && s.parent != nullptr && s.index == 0 && s.parent->kind == NodeKind::Call)
                    if (auto* f = lib.function (s.parent->name))
                        return f->category == Category::Oscillator;

                return false;
            });

            if (targets.empty())
                return {};

            auto& slot = *pickFrom (targets)->slot;
            NodePtr warped;
            std::string what;

            switch (integer (0, 3))
            {
                case 0:
                {
                    const auto modOsc = pickFrom (std::vector<std::string> { "sine", "triangle", "saw" });
                    warped = makeCall ("fm", { makeVariable ("phase"), oscillator (modOsc, nullptr, integer (1, 5)),
                                               envelope (0, roundNice (uniform (0.2, 0.8))) });
                    what = "FM (" + modOsc + ") depth sweeps";
                    break;
                }
                case 1:
                    warped = makeCall ("sync", { makeVariable ("phase"), envelope (1, integer (3, 8)) });
                    what = "hard sync sweeps";
                    break;
                case 2:
                    warped = makeCall ("warp", { makeVariable ("phase"), envelope (0.5, chance (0.5) ? roundNice (uniform (0.05, 0.25)) : roundNice (uniform (0.75, 0.95))) });
                    what = "phase warp sweeps";
                    break;
                default:
                    warped = makeCall ("quantize", { makeVariable ("phase"), envelope (64, integer (4, 12)) });
                    what = "phase quantization sweeps";
                    break;
            }

            slot = warped;
            return what;
        }

        std::string sweepAddLayer (NodePtr& scope)
        {
            if (scope->kind == NodeKind::Empty)
                return {};

            auto st = starter();
            lastStarter = st.kind;
            const double amt = roundNice (uniform (0.35, 0.75));

            if (mode == Mode::Spectral)
            {
                scope = op ("+", scope, op ("*", envelope (0, amt), st.node));
                return "Swells in " + st.name;
            }

            scope = makeCall ("mix", { scope, st.node, envelope (0, amt) });
            return "Swells in " + st.name;
        }

        std::string sweepWindow (std::vector<Slot>& slots)
        {
            if (mode == Mode::Spectral)
                return {};

            auto targets = filter (slots, [] (const Slot& s)
            {
                const auto& n = **s.slot;
                return n.kind == NodeKind::Call || n.kind == NodeKind::Operator;
            });

            if (targets.empty())
                return {};

            auto& slot = *pickFrom (targets)->slot;
            const double maxPow = roundNice (uniform (1.5, 4.0));

            if (chance (0.55))
            {
                slot = op ("*", slot, op ("^", makeCall ("sin", { op ("*", makeVariable ("pi"), makeVariable ("phase")) }), envelope (0, maxPow)));
                return "Bell window sweeps across the cycle";
            }

            slot = op ("*", slot, op ("^", op ("-", numberNode (1), makeVariable ("phase")), envelope (0, maxPow)));
            return "Decay window sweeps across the cycle";
        }

        std::string sweepSelfMod (std::vector<Slot>& slots)
        {
            if (mode == Mode::Spectral)
                return {};

            auto targets = filter (slots, [] (const Slot& s)
            {
                const auto& n = **s.slot;
                return n.kind == NodeKind::Call || n.kind == NodeKind::Operator;
            });

            if (targets.empty())
                return {};

            auto& slot = *pickFrom (targets)->slot;

            if (chance (0.55))
            {
                slot = oscillator ("sine", makeCall ("fm", { makeVariable ("phase"), slot, envelope (0, roundNice (uniform (0.2, 0.75))) }), 1);
                return "Self-FM depth sweeps";
            }

            const int h = integer (2, 7);
            slot = op ("*", slot, op ("+", numberNode (1), op ("*", envelope (0, roundNice (uniform (0.4, 0.9))), oscillator ("sine", nullptr, h))));
            return "AM sidebands (h" + std::to_string (h) + ") sweep";
        }

        std::string sweepOscParam (std::vector<Slot>& slots)
        {
            if (mode == Mode::Spectral)
                return {};

            // Prefer sweeping a square's pulse width, otherwise sweep an oscillator's cycles or a mix's amount.
            auto squares = filter (slots, [] (const Slot& s)
            {
                return (*s.slot)->kind == NodeKind::Call && (*s.slot)->name == "square" && (*s.slot)->children.size() >= 3;
            });

            if (! squares.empty())
            {
                auto& sq = **pickFrom (squares)->slot;
                const double narrow = roundNice (uniform (0.06, 0.25));
                sq.children[2] = envelope (0.5, narrow);
                return "Pulse width sweeps";
            }

            auto mixes = filter (slots, [] (const Slot& s)
            {
                return (*s.slot)->kind == NodeKind::Call && (*s.slot)->name == "mix" && (*s.slot)->children.size() >= 3;
            });

            if (! mixes.empty())
            {
                auto& mx = **pickFrom (mixes)->slot;
                mx.children[2] = envelope (0.0, 1.0);
                return "Mix blend sweeps";
            }

            auto oscs = filter (slots, [this] (const Slot& s)
            {
                const auto& n = **s.slot;
                if (n.kind != NodeKind::Call || n.children.size() < 2)
                    return false;
                auto* f = lib.function (n.name);
                return f != nullptr && f->category == Category::Oscillator && n.name != "steps" && ! f->isSample;
            });

            if (oscs.empty())
                return {};

            auto& osc = **pickFrom (oscs)->slot;
            osc.children[1] = envelope (1, integer (2, 5));
            return osc.name + " cycles sweep";
        }

        std::string changeMotionRange (std::vector<Slot>& slots)
        {
            // Nudge the numbers that already drive motion (the inputs of sweep, peak, wobble).
            auto nums = filter (slots, [] (const Slot& s)
            {
                return (*s.slot)->kind == NodeKind::Number && s.parent != nullptr && s.parent->kind == NodeKind::Call
                    && (s.parent->name == "sweep" || s.parent->name == "peak" || s.parent->name == "wobble");
            });

            if (nums.empty())
                return {};

            auto* picked = pickFrom (nums);
            auto& node = **picked->slot;
            const double before = node.number;
            node.number = nudged (before);
            if (node.number == before)
                return {};

            return "Motion range: " + describeSlot (*picked) + formatNumber (before) + " \xE2\x86\x92 " + formatNumber (node.number);
        }

        std::string fillEmpty (std::vector<Slot>& slots)
        {
            auto empties = filter (slots, [this] (const Slot& s)
            {
                if ((*s.slot)->kind != NodeKind::Empty || s.parent == nullptr)
                    return false;

                auto* spec = lib.argSpecFor (*s.parent, s.index);
                return spec != nullptr && spec->defaultTree && spec->defaultTree->kind == NodeKind::Number;
            });

            if (empties.empty())
                return {};

            auto* s = pickFrom (empties);
            auto* spec = lib.argSpecFor (*s->parent, s->index);
            const double before = spec->defaultTree->number;
            const double after = nudged (before);
            if (after == before)
                return {};

            *s->slot = makeNumber (after);
            return s->parent->name + "'s " + spec->name + ": " + formatNumber (before) + " \xE2\x86\x92 " + formatNumber (after);
        }
    };
} // namespace


namespace
{
    std::string fmt2 (double v)
    {
        char buf[16];
        std::snprintf (buf, sizeof (buf), "%.2f", v);
        return buf;
    }

    /** A short label for the kind of change, shown on each tile. */
    std::string categoryFor (const std::vector<std::string>& kinds)
    {
        if (kinds.empty())
            return "CHANGE";

        const auto k = kinds.front().substr (0, kinds.front().find (':'));
        if (k == "fresh" || k == "seed" || k == "replace")  return "NEW";
        if (k == "nudge" || k == "fill" || k == "range")    return "TWEAK";
        if (k == "swap")                                    return "SWAP";
        if (k == "shape" || k == "symmetry")                return "SHAPER";
        if (k == "layer" || k == "harmonic" || k == "ring") return "LAYER";
        if (k == "phase" || k == "selfMod")                 return "PHASE";
        if (k == "window")                                  return "WINDOW";
        if (k == "simplify")                                return "SIMPLER";
        return "MOTION";
    }
} // namespace

std::string describeSweepProfile (const SweepProfile& p)
{
    auto focus = [&p]
    {
        if (p.width < 0.18) return std::string (", sharp");
        if (p.width > 0.33) return std::string (", broad");
        return std::string();
    };

    switch (p.shape)
    {
        case SweepShape::Ramp:
        {
            const std::string dir = p.reversed ? "end \xE2\x86\x92 start" : "start \xE2\x86\x92 end";
            if (p.curve < 0.4)
                return dir + ", fast start";
            if (p.curve > 0.6)
                return dir + ", late surge";
            return dir;
        }

        case SweepShape::Peak: return "peak at " + fmt2 (p.center) + focus();
        case SweepShape::Dip:  return "dip at " + fmt2 (p.center) + focus();
        case SweepShape::Rise: return "from " + fmt2 (std::clamp (p.center, 0.0, 0.95)) + " on";
        case SweepShape::Fall: return "up to " + fmt2 (std::clamp (p.center, 0.05, 1.0));
    }

    return "start \xE2\x86\x92 end";
}

namespace
{
    /** Re-renders a variation's previews after its formula changed. */
    void refreshPreviews (Variation& v, Mode mode, const ParamValues& params, const std::vector<float>* basePreview)
    {
        auto fp = fingerprint (*v.root, mode, params);
        if (! fp.empty())
            v.motion = frameMotion (fp);

        auto pv = previewOf (*v.root, mode, params);
        if (! pv.empty())
        {
            v.change = changeAcrossFrames (pv, basePreview != nullptr ? *basePreview : std::vector<float> {});
            v.preview = std::move (pv);
        }
    }
} // namespace

Variation retargetVariation (const Variation& variation,
                             const SweepProfile& newProfile,
                             const Node* originalScope,
                             Mode mode,
                             const ParamValues& params,
                             const std::vector<float>* basePreview)
{
    Variation out = variation;
    if (! out.root)
        return out;

    out.root = cloneTree (*variation.root, false);

    // The motion blocks this mutation made hold (base, target) in this order unless the old profile swapped them.
    const bool swapped = variation.hasSweep && profileSwaps (variation.sweepProfile);

    bool rewritten = false;
    for (uint64_t id : variation.motionNodeIds)
    {
        NodePtr* slot = findSlot (out.root, id);
        if (slot == nullptr || ! *slot || (*slot)->kind != NodeKind::Call)
            continue;

        auto& call = **slot;
        NodePtr replacement;

        if ((call.name == "sweep" || call.name == "peak" || call.name == "fade") && call.children.size() >= 2)
        {
            NodePtr a = call.children[0], b = call.children[1];
            replacement = makeMotionEnvelope (swapped ? b : a, swapped ? a : b, newProfile);
        }
        else if (call.name == "morph" && call.children.size() >= 2)
        {
            NodePtr a = call.children[0], b = call.children[1];
            replacement = makeMotionMorph (swapped ? b : a, swapped ? a : b, newProfile);
        }
        else if (call.name == "mix" && call.children.size() >= 3)
        {
            replacement = makeMotionMorph (call.children[0], call.children[1], newProfile);
        }
        else if (call.name == "wobble" && call.children.size() >= 2)
        {
            NodePtr base = call.children[0];
            NodePtr depth = call.children[1];
            NodePtr target;
            if (base && depth && base->kind == NodeKind::Number && depth->kind == NodeKind::Number)
                target = makeNumber (roundNice (base->number + depth->number));
            else
                target = makeOperator ("+", { cloneTree (*base, true), depth });

            replacement = makeMotionEnvelope (base, target, newProfile);
        }

        if (replacement)
        {
            replacement->id = id;
            *slot = std::move (replacement);
            rewritten = true;
        }
    }

    // No motion of its own: fade from the part as it was into the variation's new part.
    if (! rewritten && originalScope != nullptr && originalScope->kind != NodeKind::Empty)
    {
        NodePtr* slot = out.scopeNodeId != 0 ? findSlot (out.root, out.scopeNodeId) : nullptr;
        if (slot == nullptr)
            slot = &out.root;

        auto morphed = makeMotionMorph (cloneTree (*originalScope, true), *slot, newProfile);
        out.motionNodeIds = { morphed->id };
        out.scopeNodeId = morphed->id;
        *slot = std::move (morphed);
        rewritten = true;
    }

    if (! rewritten)
        return out;

    out.hasSweep = true;
    out.sweepProfile = newProfile;
    if (out.baseDescription.empty())
        out.baseDescription = variation.description;
    out.description = out.baseDescription + " (" + describeSweepProfile (newProfile) + ")";

    refreshPreviews (out, mode, params, basePreview);
    return out;
}

float frameMotion (const std::vector<float>& fp, int frames)
{
    if (fp.size() < (size_t) frames * kFingerprintSize)
        return 0.0f;

    double motion = 0.0;
    for (int f = 1; f < frames; ++f)
        motion = std::max (motion, sliceDistance (fp.data(), fp.data() + (size_t) f * kFingerprintSize, kFingerprintSize));

    return (float) motion;
}

std::vector<Variation> mutate (const Node& root, const MutateOptions& options)
{
    std::vector<Variation> result;
    std::mt19937 rng (options.seed);

    bool invalid = false;
    const auto original = fingerprint (root, options.mode, options.params, &invalid);
    const auto basePreview = previewOf (root, options.mode, options.params);
    std::set<std::string> seenText { toText (root) };
    std::vector<std::vector<float>> accepted;

    // The part being mutated, as it is now (to fade from when a distribution is chosen).
    NodePtr probe = cloneTree (root, false);
    NodePtr* probeScope = options.scopeId != 0 ? findSlot (probe, options.scopeId) : &probe;
    if (probeScope == nullptr)
        probeScope = &probe;
    const NodePtr originalScope = *probeScope;
    const bool startsEmpty = originalScope->kind == NodeKind::Empty;
    const bool newSound = options.fresh || startsEmpty;

    Mutations mutations (rng, options.mode);
    mutations.profileLocked = options.profile.has_value();

    // Keep the batch varied: at most two variations of the same kind of change (relaxed if needed),
    // and variations must differ from each other more clearly than from near-duplicates.
    std::map<std::string, int> kindCount;
    constexpr int maxAttempts = 500;

    for (int attempt = 0; attempt < maxAttempts && (int) result.size() < options.count; ++attempt)
    {
        const int kindLimit = attempt < 250 ? 2 : (attempt < 400 ? 3 : 100);
        const double distinct = attempt < 300 ? 0.14 : 0.08;
        // A new sound should be worth hearing: more than a plain sine or a couple of harmonics.
        const int minRichness = ! newSound ? 0 : (attempt < 350 ? 4 : 2);

        mutations.kinds.clear();
        mutations.motionNodeIds.clear();
        mutations.usedSweep = false;
        mutations.activeProfile = options.profile.has_value() ? *options.profile : mutations.randomSweepProfile();

        NodePtr candidate = cloneTree (root, false);
        NodePtr* scope = options.scopeId != 0 ? findSlot (candidate, options.scopeId) : &candidate;
        if (scope == nullptr)
            scope = &candidate;

        std::string description;

        if (newSound)
        {
            // With a distribution chosen, a new sound fades in from what is there, so it doesn't move by itself.
            const bool fadesIn = options.profile.has_value() && ! startsEmpty;
            const bool withMotion = ! fadesIn
                && (options.focus == MutateFocus::Motion
                    || (options.focus == MutateFocus::Any && std::uniform_real_distribution<double> (0.0, 1.0) (rng) < 0.5));
            description = mutations.freshSound (*scope, withMotion);
        }
        else
        {
            const int steps = std::uniform_real_distribution<double> (0.0, 1.0) (rng) < 0.3 ? 2 : 1;
            for (int s = 0; s < steps; ++s)
            {
                auto d = mutations.apply (*scope, options.focus);
                if (! d.empty())
                    description += (description.empty() ? "" : "; ") + d;
            }
        }

        if (description.empty())
            continue;

        // A chosen distribution applies to every variation: a change without motion of its own fades in with it.
        if (options.profile.has_value() && ! mutations.usedSweep && mutations.motionNodeIds.empty() && ! startsEmpty)
            *scope = mutations.fadeIn (cloneTree (*originalScope, true), *scope);

        if (countNodes (*candidate) > 150)
            continue;

        const auto text = toText (*candidate);
        if (! seenText.insert (text).second)
            continue;

        bool bad = false;
        auto fp = fingerprint (*candidate, options.mode, options.params, &bad);

        if (bad || fp.empty())
            continue; // invalid, silent or flat

        if (! original.empty() && shapeDistance (fp, original) < 0.08)
            continue; // too close to what we already have

        if (minRichness > 0 && harmonicRichness (fp) < minRichness)
            continue; // too plain to be a new sound

        bool overused = false;
        for (auto& k : mutations.kinds)
            if (kindCount[k] >= kindLimit)
                overused = true;

        if (overused)
            continue;

        bool duplicate = false;
        for (auto& a : accepted)
            if (shapeDistance (fp, a) < distinct)
                duplicate = true;

        if (duplicate)
            continue;

        const float motion = frameMotion (fp);

        // "Across the wavetable" must actually move when the frame position moves.
        if (options.focus == MutateFocus::Motion && motion < 0.12f)
            continue;

        for (auto& k : mutations.kinds)
            ++kindCount[k];

        accepted.push_back (fp);

        Variation v;
        v.root = candidate;
        v.baseDescription = description;
        v.category = categoryFor (mutations.kinds);
        v.scopeNodeId = (*scope)->id;
        v.hasSweep = mutations.usedSweep;
        v.sweepProfile = mutations.activeProfile;
        v.motionNodeIds = mutations.motionNodeIds;
        v.description = v.hasSweep ? (description + " (" + describeSweepProfile (v.sweepProfile) + ")") : description;
        v.motion = motion;
        v.preview = previewOf (*candidate, options.mode, options.params);
        v.change = changeAcrossFrames (v.preview, basePreview);
        result.push_back (std::move (v));
    }

    return result;
}

} // namespace fd2
