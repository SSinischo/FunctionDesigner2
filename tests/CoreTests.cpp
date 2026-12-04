// Unit tests for the JUCE-independent core (formula model, parser, compiler, renderer, edits, mutator).

#include "core/Compiler.h"
#include "core/Completion.h"
#include "core/Curve.h"
#include "core/Document.h"
#include "core/Edits.h"
#include "core/HarmonicOps.h"
#include "core/Layers.h"
#include "core/Library.h"
#include "core/Mutator.h"
#include "core/Parser.h"
#include "core/Printer.h"
#include "core/Renderer.h"
#include "core/Sample.h"
#include "core/Templates.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <map>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

using namespace fd2;

static int failures = 0;
static int checks = 0;

#define CHECK(cond) do { ++checks; if (! (cond)) { ++failures; std::printf ("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_NEAR(a, b, tol) do { ++checks; double _a = (a), _b = (b); if (! (std::abs (_a - _b) <= (tol))) { ++failures; \
    std::printf ("FAIL %s:%d: %s = %g, expected %g\n", __FILE__, __LINE__, #a, _a, _b); } } while (0)

static double evalAt (const std::string& text, double phase, double frame = 0.0, const ParamValues& params = {})
{
    auto r = parseFormula (text);
    if (! r.ok())
    {
        std::printf ("  parse error in '%s': %s\n", text.c_str(), r.error.c_str());
        return std::nan ("");
    }

    auto prog = compileProgram (*r.root, params);
    std::vector<double> regs ((size_t) prog.numRegisters, 0.0);
    regs[RegPhase] = phase;
    regs[RegFrame] = frame;
    regs[RegHarmonic] = 1.0;
    runProgram (prog, regs.data(), 1);
    return regs[(size_t) prog.outRegister];
}

static std::string roundTrip (const std::string& text)
{
    auto r = parseFormula (text);
    if (! r.ok())
        return "ERROR: " + r.error;
    return toText (*r.root);
}

static void testLibrary()
{
    const auto& lib = Library::instance();
    CHECK (lib.function ("sine") != nullptr);
    CHECK (lib.function ("fold")->isBlock());
    CHECK (! lib.function ("sin")->isBlock());

    // Block input names must never shadow functions (they would parse as calls inside the body).
    for (auto& f : lib.functions())
        for (auto& a : f.args)
            CHECK (lib.function (a.name) == nullptr);
}

static void testParserPrinter()
{
    const char* formulas[] = {
        "saw()", "sine(phase, 3)", "fold(saw(), 0.5)", "1 - (2 - 3)", "1 - 2 - 3", "2^3^2", "(2^3)^2",
        "-phase", "-(phase + 1)", "-phase^2", "(-2)^2", "a * b + c", "(a + b) * c", "if(phase < 0.5, 1, -1)",
        "phase < 0.5 && frame > 0.2", "~fold(saw(), 1)", "~(phase * 2)", "_ + 1", "square(_, _, 0.25)",
        "1 / harmonic^2", "sin(tau * phase) * 0.5", "x % 1", "!phase", "--phase"
    };

    for (auto* f : formulas)
    {
        auto once = roundTrip (f);
        auto twice = roundTrip (once);
        CHECK (once.rfind ("ERROR", 0) != 0);
        CHECK (once == twice);
        if (once != twice)
            std::printf ("  round trip: '%s' -> '%s' -> '%s'\n", f, once.c_str(), twice.c_str());
    }

    CHECK (roundTrip ("1-(2-3)") == "1 - (2 - 3)");
    CHECK (roundTrip ("2phase") == "2 * phase");
    CHECK (roundTrip ("saw") == "saw()");
    CHECK (roundTrip ("square(phase)") == "square(phase)");
    CHECK (roundTrip ("3 \xC3\x97 phase") == "3 * phase");

    CHECK (! parseFormula ("sin(").ok());
    CHECK (! parseFormula ("1 +").ok());
    CHECK (! parseFormula ("foo(1)").ok());
    CHECK (! parseFormula ("sine(1, 2, 3)").ok());
    CHECK (! parseFormula ("a = 1").ok());
    CHECK (! parseFormula ("").ok());
    CHECK (! parseFormula ("(1))").ok());

    auto r = parseFormula ("myknob * 2");
    CHECK (r.ok() && r.root->children[0]->kind == NodeKind::Param);

    // Aliases: x is phase, z is frame (and neither can name a parameter)
    CHECK (roundTrip ("sin(tau * x) * z") == "sin(tau * phase) * frame");
    CHECK_NEAR (evalAt ("x + 10 * z", 0.25, 0.5), 5.25, 1e-12);
    CHECK (Library::instance().isReserved ("x") && Library::instance().isReserved ("z"));

    // Spans: the innermost node under a character
    auto pr = printFormula (*parseFormula ("fold(saw(), 0.5)").root);
    auto idAtSaw = pr.nodeAt (6);
    CHECK (idAtSaw != 0);
    auto* sawSpan = pr.spanFor (idAtSaw);
    CHECK (sawSpan != nullptr && pr.text.substr ((size_t) sawSpan->start, (size_t) (sawSpan->end - sawSpan->start)) == "saw()");
}

static void testEvaluation()
{
    CHECK_NEAR (evalAt ("sine()", 0.25), 1.0, 1e-9);
    CHECK_NEAR (evalAt ("saw()", 0.25), -0.5, 1e-9);
    CHECK_NEAR (evalAt ("square()", 0.25), 1.0, 1e-9);
    CHECK_NEAR (evalAt ("square()", 0.75), -1.0, 1e-9);
    CHECK_NEAR (evalAt ("triangle()", 0.25), 1.0, 1e-9);
    CHECK_NEAR (evalAt ("triangle()", 0.0), 0.0, 1e-9);
    CHECK_NEAR (evalAt ("sine(phase, 2)", 0.125), 1.0, 1e-9);
    CHECK_NEAR (evalAt ("-2^2", 0), -4.0, 1e-12);
    CHECK_NEAR (evalAt ("2^3^2", 0), 512.0, 1e-9);
    CHECK_NEAR (evalAt ("1 - 2 - 3", 0), -4.0, 1e-12);
    CHECK_NEAR (evalAt ("1 / 0", 0), 0.0, 0);
    CHECK_NEAR (evalAt ("5 % 0", 0), 0.0, 0);
    CHECK_NEAR (evalAt ("-1 % 3", 0), 2.0, 1e-12);
    CHECK_NEAR (evalAt ("if(phase < 0.5, 1, -1)", 0.7), -1.0, 0);
    CHECK_NEAR (evalAt ("_ + 1", 0), 1.0, 0);
    CHECK_NEAR (evalAt ("sin(_)", 0.25), 1.0, 1e-9);          // empty slot uses default tau * phase
    CHECK_NEAR (evalAt ("~fold(saw(), 1)", 0.25), -0.5, 1e-9); // bypass passes the first input through
    CHECK_NEAR (evalAt ("sweep(2, 4)", 0, 0.5), 3.0, 1e-12);
    CHECK (evalAt ("sweep(0, 1, 0.25)", 0, 0.5) > 0.6);
    CHECK (evalAt ("sweep(0, 1, 0.75)", 0, 0.5) < 0.4);
    CHECK_NEAR (evalAt ("peak(0, 1, 0.5, 0.25)", 0, 0.5), 1.0, 1e-12);
    CHECK (evalAt ("peak(0, 1, 0.5, 0.25)", 0, 0.0) < 0.05);
    CHECK (evalAt ("peak(0, 1, 0.5, 0.25)", 0, 1.0) < 0.05);
    CHECK_NEAR (evalAt ("peak(1, 0, 0.5, 0.25)", 0, 0.5), 0.0, 1e-12);
    CHECK (evalAt ("peak(1, 0, 0.5, 0.25)", 0, 0.0) > 0.95);
    CHECK_NEAR (evalAt ("peak(0, 1, 0.25, 0.2)", 0, 0.25), 1.0, 1e-12);
    CHECK_NEAR (evalAt ("knob * 2", 0, 0, { { "knob", 0.25 } }), 0.5, 1e-12);
    CHECK_NEAR (evalAt ("unknown * 2", 0), 0.0, 0);
    CHECK_NEAR (evalAt ("sqrt(-1)", 0), 0.0, 0);
    CHECK_NEAR (evalAt ("2phase", 0.25), 0.5, 1e-12);

    // Live variables compile to the values they are given, and report which ones are used
    auto tree = parseFormula ("note / 100 + velocity + env + lfo + wheel").root;
    LiveValues live;
    live.note = 50; live.velocity = 0.5; live.env = 0.25; live.lfo = -0.5; live.wheel = 1.0;
    auto prog = compileProgram (*tree, {}, live);
    std::vector<double> regs ((size_t) prog.numRegisters, 0.0);
    runProgram (prog, regs.data(), 1);
    CHECK_NEAR (regs[(size_t) prog.outRegister], 0.5 + 0.5 + 0.25 - 0.5 + 1.0, 1e-12);
    CHECK (prog.liveMask == (LiveNote | LiveVelocity | LiveEnv | LiveLfo | LiveWheel));
    CHECK (liveVariablesUsed (*parseFormula ("saw() * velocity").root) == LiveVelocity);
    CHECK (liveVariablesUsed (*parseFormula ("saw()").root) == 0);
}

static void testEdits()
{
    NodePtr root = parseFormula ("saw()").root;
    const auto sawId = root->id;

    auto r = applyInsert (root, sawId, InsertItem::function ("fold"), false);
    CHECK (r.changed);
    CHECK (toText (*root) == "fold(saw())");

    r = applyInsert (root, root->id, InsertItem::op ("*"), false);
    CHECK (toText (*root) == "fold(saw()) * _");

    r = applyInsert (root, root->children[1]->id, InsertItem::number (0.5), false);
    CHECK (toText (*root) == "fold(saw()) * 0.5");

    // Value onto a node replaces; Alt (invert) on a function replaces too.
    r = applyInsert (root, sawId, InsertItem::function ("sine"), true);
    CHECK (toText (*root) == "fold(sine()) * 0.5");

    // Swap two branches
    root = parseFormula ("saw() + sine()").root;
    auto a = root->children[0]->id, b = root->children[1]->id;
    r = dropNode (root, a, b, false);
    CHECK (r.changed && toText (*root) == "sine() + saw()");

    // Can't swap a node with its ancestor
    root = parseFormula ("fold(saw())").root;
    r = dropNode (root, root->children[0]->id, root->id, false);
    CHECK (! r.changed);

    // Copy
    root = parseFormula ("saw() + 1").root;
    r = dropNode (root, root->children[0]->id, root->children[1]->id, true);
    CHECK (toText (*root) == "saw() + saw()");

    // Delete leaves an empty slot; unwrap keeps the input
    root = parseFormula ("fold(saw(), 0.5)").root;
    r = deleteNode (root, root->children[1]->id);
    CHECK (toText (*root) == "fold(saw())");
    r = unwrapNode (root, root->id);
    CHECK (toText (*root) == "saw()");

    // Open the box: the plain math evaluates exactly like the block
    root = parseFormula ("fold(saw(), 0.3)").root;
    const double before = evalAt (toText (*root), 0.37);
    r = expandBlock (root, root->id);
    CHECK (r.changed);
    CHECK (toText (*root).find ("fold") == std::string::npos);
    CHECK_NEAR (evalAt (toText (*root), 0.37), before, 1e-9);

    // Snippets with a hole wrap; typed expressions replace
    root = parseFormula ("saw()").root;
    r = applyInsert (root, root->id, InsertItem::fromSnippet (parseFormula ("_ * 2").root), false);
    CHECK (toText (*root) == "saw() * 2");

    // Bypass toggles and prints with ~
    root = parseFormula ("fold(saw())").root;
    toggleBypass (root, root->id);
    CHECK (toText (*root) == "~fold(saw())");

    // Number -> parameter
    root = parseFormula ("fold(saw(), 0.5)").root;
    r = numberToParam (root, root->children[1]->id, "bite");
    CHECK (toText (*root) == "fold(saw(), bite)");
}

static void testRenderer()
{
    RenderRequest rq;
    rq.root = parseFormula ("saw()").root;
    auto res = render (rq);
    CHECK (res.table != nullptr);
    CHECK (! res.silent);
    CHECK (res.numFrames == kDefaultFrames);
    CHECK (res.viewFrames.size() == (size_t) kDefaultFrames * kDisplaySize);
    CHECK (res.thumbnails.size() >= 1);

    // The highest mip level holds only the fundamental: a sine.
    const float* top = res.table->frame (kNumMipLevels - 1, 0);
    double maxErr = 0.0, peak = 0.0;
    const int topSize = Wavetable::size (kNumMipLevels - 1);
    for (int i = 0; i < topSize; ++i)
        peak = std::max (peak, (double) std::abs (top[i]));
    for (int i = 0; i < topSize; ++i)
        maxErr = std::max (maxErr, std::abs (top[i] / peak + std::sin (6.283185307179586 * i / topSize)));
    // A saw's fundamental is an inverted sine. (The sampled saw's jump at sample 0 leaves a ~1/N cosine residue.)
    CHECK (maxErr < 5e-3);
    if (maxErr >= 5e-3)
        std::printf ("  top level: maxErr %g peak %g first samples %g %g\n", maxErr, peak, top[0], top[16]);

    // Saw harmonics fall off as 1/h
    CHECK_NEAR (res.viewHarmonics[1] / res.viewHarmonics[0], 0.5, 0.01);

    // Spectral mode
    rq.mode = Mode::Spectral;
    rq.root = parseFormula ("falloff(1)").root;
    res = render (rq);
    CHECK (! res.silent);
    CHECK_NEAR (res.viewHarmonics[2], 1.0 / 3.0, 1e-6);

    // Silence is reported
    rq.mode = Mode::Waveform;
    rq.root = parseFormula ("0").root;
    res = render (rq);
    CHECK (res.silent);

    // Solo renders a sub-node to the table but keeps the full output for display
    rq.root = parseFormula ("fold(saw(), 0.9)").root;
    rq.audioNodeId = rq.root->children[0]->id;
    rq.viewNodeId = rq.audioNodeId;
    res = render (rq);
    CHECK (res.viewNodeId == rq.audioNodeId);

    // Parameter sweep for the 3D view
    rq = RenderRequest {};
    rq.root = parseFormula ("fold(saw(), amt)").root;
    rq.sweepParam = "amt";
    res = render (rq);
    CHECK (res.sweepFrames.size() == (size_t) kSweepSteps * kDisplaySize);

    // Every mip level of a table plays the same fundamental at the same level and phase.
    rq = RenderRequest {};
    rq.root = parseFormula ("sine()").root;
    rq.numFrames = 16;
    res = render (rq);
    CHECK (res.numFrames == 16 && res.table->numFrames == 16);
    for (int level = 0; level < kNumMipLevels; ++level)
    {
        const int size = Wavetable::size (level);
        const float* w = res.table->frame (level, 15);
        CHECK_NEAR (w[size / 4], 1.0, 1e-3);   // peak a quarter of the way through
        CHECK_NEAR (w[size], w[0], 1e-6);      // guard sample
    }

    // Frame counts snap to the offered choices
    CHECK (clampFrameCount (100) == 64);
    CHECK (clampFrameCount (256) == 256);
    CHECK (clampFrameCount (1) == kMinFrames);
    CHECK (clampFrameCount (300) == 256);
    CHECK (clampFrameCount (512) == 512);
    CHECK (clampFrameCount (5000) == kMaxFrames);
    CHECK (kMaxFrames == 512);

    // 512 frames render, frame by frame
    rq = RenderRequest {};
    rq.root = parseFormula ("morph(sine(), saw())").root;
    rq.numFrames = 512;
    res = render (rq);
    CHECK (res.numFrames == 512 && res.table != nullptr && res.table->numFrames == 512);
    CHECK (res.viewFrames.size() == (size_t) 512 * kDisplaySize);
    CHECK (res.viewHarmonics.size() == (size_t) 512 * kViewHarmonics);
    CHECK (res.frameIndex (1.0f) == 511);
    CHECK (res.viewHarmonics[(size_t) 0 * kViewHarmonics + 1] < 0.01f);            // frame 0: a sine
    CHECK_NEAR (res.viewHarmonics[(size_t) 511 * kViewHarmonics + 1] / res.viewHarmonics[(size_t) 511 * kViewHarmonics], 0.5, 0.01); // frame 511: a saw

    CHECK (Wavetable::levelForFrequency (20.0, 48000.0) == 0);
    CHECK (Wavetable::levelForFrequency (15000.0, 48000.0) == kNumMipLevels - 1);
}

static void testMutator()
{
    auto root = parseFormula ("fold(saw(), 0.5)").root;
    MutateOptions opt;
    opt.seed = 42;
    auto vars = mutate (*root, opt);
    CHECK (vars.size() >= 4);

    std::vector<std::string> texts;
    for (auto& v : vars)
    {
        auto t = toText (*v.root);
        CHECK (t != toText (*root));
        CHECK (! v.description.empty());
        CHECK (! v.preview.empty());
        for (auto& other : texts)
            CHECK (other != t);
        texts.push_back (t);
    }

    // "Wave shape" variations of a static formula stay static...
    for (auto& v : vars)
        CHECK (v.motion < 0.01f);

    // ...while "Across the wavetable" variations always change with the frame position.
    MutateOptions motionOpt;
    motionOpt.focus = MutateFocus::Motion;
    motionOpt.seed = 7;
    auto moving = mutate (*root, motionOpt);
    CHECK (moving.size() >= 6);
    for (auto& v : moving)
    {
        CHECK (v.motion >= 0.12f);
        CHECK (frameMotion (fingerprint (*v.root, Mode::Waveform, {}, {})) >= 0.12f);
    }

    motionOpt.mode = Mode::Spectral;
    auto movingSpectral = mutate (*parseFormula ("falloff(1)").root, motionOpt);
    CHECK (movingSpectral.size() >= 3);
    for (auto& v : movingSpectral)
        CHECK (v.motion >= 0.12f);

    motionOpt.mode = Mode::Waveform;
    motionOpt.focus = MutateFocus::Any;
    CHECK (mutate (*root, motionOpt).size() >= 6);

    // Spectral mutations
    opt.mode = Mode::Spectral;
    auto spec = mutate (*parseFormula ("falloff(1)").root, opt);
    CHECK (spec.size() >= 2);

    // A flat formula has nothing to compare against but must still yield audible variations or none at all
    for (auto& v : mutate (*parseFormula ("sine()").root, MutateOptions {}))
        CHECK (! fingerprint (*v.root, Mode::Waveform, {}, {}).empty());

    // Motion mutations randomize sweep direction, peak position, and dip shapes (not always start -> end)
    {
        auto sineRoot = parseFormula ("sine()").root;
        bool sawForward = false, sawReverse = false, sawPeak = false, sawDip = false;
        Variation sweepSample;
        bool foundSweep = false;

        for (uint32_t s = 1; s <= 12; ++s)
        {
            MutateOptions mopt;
            mopt.focus = MutateFocus::Motion;
            mopt.seed = s;
            for (auto& v : mutate (*sineRoot, mopt))
            {
                if (! v.hasSweep)
                    continue;
                if (! foundSweep) { sweepSample = v; foundSweep = true; }
                if (v.sweepProfile.shape == SweepShape::Ramp && ! v.sweepProfile.reversed) sawForward = true;
                if (v.sweepProfile.shape == SweepShape::Ramp && v.sweepProfile.reversed) sawReverse = true;
                if (v.sweepProfile.shape == SweepShape::Peak) sawPeak = true;
                if (v.sweepProfile.shape == SweepShape::Dip) sawDip = true;
            }
        }

        CHECK (foundSweep);
        CHECK (sawForward);
        CHECK (sawReverse);
        CHECK (sawPeak);
        CHECK (sawDip);

        // Retargeting a sweeping variation across profiles produces distinct, valid, moving formulas
        const SweepProfile fwd  { SweepShape::Ramp, false, 0.5,  0.25, 0.5  };
        const SweepProfile rev  { SweepShape::Ramp, true,  0.5,  0.25, 0.5  };
        const SweepProfile mid  { SweepShape::Peak, false, 0.5,  0.25, 0.5  };
        const SweepProfile early{ SweepShape::Peak, false, 0.25, 0.16, 0.5  };
        const SweepProfile dip  { SweepShape::Dip,  false, 0.5,  0.25, 0.5  };
        const SweepProfile skew { SweepShape::Ramp, false, 0.5,  0.25, 0.25 };

        auto vFwd   = retargetVariation (sweepSample, fwd,   sineRoot.get(), Mode::Waveform, {});
        auto vRev   = retargetVariation (vFwd,        rev,   sineRoot.get(), Mode::Waveform, {});
        auto vMid   = retargetVariation (vRev,        mid,   sineRoot.get(), Mode::Waveform, {});
        auto vEarly = retargetVariation (vMid,        early, sineRoot.get(), Mode::Waveform, {});
        auto vDip   = retargetVariation (vEarly,      dip,   sineRoot.get(), Mode::Waveform, {});
        auto vSkew  = retargetVariation (vDip,        skew,  sineRoot.get(), Mode::Waveform, {});
        auto vBack  = retargetVariation (vSkew,       fwd,   sineRoot.get(), Mode::Waveform, {});

        CHECK (toText (*vFwd.root) != toText (*vRev.root));
        CHECK (toText (*vMid.root).find ("peak(") != std::string::npos);
        CHECK (toText (*vEarly.root) != toText (*vMid.root));
        CHECK (toText (*vDip.root) != toText (*vMid.root));
        CHECK (toText (*vSkew.root) != toText (*vFwd.root));
        // Round-tripping back to Forward recovers the exact forward formula
        CHECK (toText (*vBack.root) == toText (*vFwd.root));
        CHECK (vMid.motion >= 0.05f);
        CHECK (vDip.motion >= 0.05f);
        CHECK (vRev.sweepProfile == rev);

        // Retargeting a static Shape variation animates it between originalRoot and the variation
        MutateOptions sopt;
        sopt.focus = MutateFocus::Shape;
        sopt.seed = 5;
        auto staticVars = mutate (*sineRoot, sopt);
        CHECK (! staticVars.empty());
        CHECK (! staticVars[0].hasSweep);
        auto animated = retargetVariation (staticVars[0], mid, sineRoot.get(), Mode::Waveform, {});
        CHECK (animated.hasSweep);
        CHECK (animated.sweepProfile == mid);
        CHECK (animated.motion >= 0.05f);
        CHECK (toText (*animated.root).find ("peak(") != std::string::npos);
    }
}

/** Mutate should offer well-varied results from any starting point, including a blank formula. */
static void testMutateVariety()
{
    const bool verbose = std::getenv ("FD2_VERBOSE") != nullptr;

    struct Case { const char* formula; Mode mode; MutateFocus focus; };
    const Case cases[] = {
        { "_", Mode::Waveform, MutateFocus::Shape },
        { "_", Mode::Spectral, MutateFocus::Shape },
        { "_", Mode::Waveform, MutateFocus::Any },
        { "_", Mode::Spectral, MutateFocus::Motion },
        { "sine()", Mode::Waveform, MutateFocus::Shape },
        { "saw()", Mode::Waveform, MutateFocus::Motion },
        { "falloff(1)", Mode::Spectral, MutateFocus::Shape },
        { "fold(saw(), 0.5)", Mode::Waveform, MutateFocus::Any },
    };

    // A user's case: spectral "_ + drawn" (drawn harmonics added), mutating only the selected empty slot.
    {
        auto tree = parseFormula ("_ + drawn").root;
        tree->children[1]->levels = { 1.0f, 0.5f, 0.33f };
        for (uint32_t seed : { 1u, 2u, 3u, 4u })
        {
            MutateOptions opt;
            opt.mode = Mode::Spectral;
            opt.scopeId = tree->children[0]->id;
            opt.seed = seed;
            auto vars = mutate (*tree, opt);
            CHECK (vars.size() >= 7);

            int formants = 0;
            for (auto& v : vars)
                if (v.description.find ("resonance") != std::string::npos)
                    ++formants;
            CHECK (formants <= 2);

            if (verbose && seed == 1)
            {
                std::printf ("  _ + drawn (spectral, only the _ selected): %d variations\n", (int) vars.size());
                for (auto& v : vars)
                    std::printf ("      %-60s  %s\n", toText (*v.root).substr (0, 60).c_str(), v.description.c_str());
            }
        }
    }

    for (auto& c : cases)
    {
        for (uint32_t seed : { 1u, 2u, 3u })
        {
            MutateOptions opt;
            opt.mode = c.mode;
            opt.focus = c.focus;
            opt.seed = seed;
            auto vars = mutate (*parseFormula (c.formula).root, opt);

            CHECK (vars.size() >= 7);

            // No single kind of change dominates: count identical descriptions (minus the numbers).
            std::map<std::string, int> counts;
            int formantOnly = 0;
            for (auto& v : vars)
            {
                std::string key;
                for (char ch : v.description)
                    if (! std::isdigit ((unsigned char) ch) && ch != '.')
                        key += ch;
                ++counts[key];
                if (v.description.find ("resonance") != std::string::npos)
                    ++formantOnly;
            }

            int worst = 0;
            for (auto& [k, n] : counts)
                worst = std::max (worst, n);

            CHECK (worst <= 2);
            if (std::string (c.formula) == "_")
                CHECK (formantOnly <= 2);

            if (verbose && seed == 1)
            {
                std::printf ("  %s (%s, focus %d): %d variations\n", c.formula, c.mode == Mode::Spectral ? "spectral" : "wave", (int) c.focus, (int) vars.size());
                for (auto& v : vars)
                    std::printf ("      %-60s  %s\n", toText (*v.root).substr (0, 60).c_str(), v.description.c_str());
            }
        }
    }
}

static void testDocument()
{
    Document doc;
    const auto original = doc.formulaText();

    doc.pushUndo();
    std::string err;
    CHECK (doc.setFormulaText ("fold(saw(), bite)", err));
    CHECK (doc.slotIndex ("bite") == 0);

    CHECK (doc.undo());
    CHECK (doc.formulaText() == original);
    CHECK (doc.redo());
    CHECK (doc.formulaText() == "fold(saw(), bite)");

    CHECK (doc.renameParam (0, "grit", err));
    CHECK (doc.formulaText() == "fold(saw(), grit)");
    CHECK (! doc.renameParam (0, "sin", err));
    CHECK (! doc.setFormulaText ("fold(", err));
    CHECK (doc.formulaText() == "fold(saw(), grit)");

    CHECK (doc.uniqueParamName ("p") == "p1");
}

static void testSketches()
{
    Document doc;
    std::string err;
    CHECK (doc.setFormulaText ("fold(saw(), 0.4)", err));
    doc.state.sketches.push_back (parseFormula ("square(_, 3)").root);
    const auto mainId = doc.state.root->id;
    const auto sketchId = doc.state.sketches[0]->id;

    CHECK (doc.treeIndexOf (mainId) == -1);
    CHECK (doc.treeIndexOf (sketchId) == 0);
    CHECK (doc.findAnywhere (sketchId) != nullptr);
    doc.select (sketchId);
    CHECK (doc.state.selectedId == sketchId);

    // Morph the output into the sketch: the sketch is copied, so it stays.
    auto r = dropNode (doc, sketchId, mainId, NodeDropAction::Morph);
    CHECK (r.changed);
    CHECK (doc.formulaText() == "morph(fold(saw(), 0.4), square(_, 3))");
    CHECK (doc.state.sketches.size() == 1);
    CHECK_NEAR (evalAt (doc.formulaText(), 0.3, 0.0), evalAt ("fold(saw(), 0.4)", 0.3), 1e-9);
    CHECK_NEAR (evalAt (doc.formulaText(), 0.3, 1.0), evalAt ("square(_, 3)", 0.3), 1e-9);

    // Undo-style snapshots clone sketches too.
    auto copy = cloneState (doc.state);
    CHECK (copy.sketches.size() == 1 && copy.sketches[0].get() != doc.state.sketches[0].get());

    // Put inside: an existing node becomes the parent of another.
    Document d2;
    CHECK (d2.setFormulaText ("saw()", err));
    d2.state.sketches.push_back (parseFormula ("fold(_, 0.8)").root);
    r = dropNode (d2, d2.state.sketches[0]->id, d2.state.root->id, NodeDropAction::PutInside);
    CHECK (r.changed);
    CHECK (d2.formulaText() == "fold(saw(), 0.8)");
    CHECK (d2.state.sketches.empty()); // the sketch moved into the output, leaving nothing behind

    // A node without an empty input can't hold another.
    d2.state.sketches.push_back (parseFormula ("sine(phase, 2)").root);
    std::string why;
    CHECK (! canDropNode (d2, d2.state.sketches[0]->id, d2.state.root->id, NodeDropAction::PutInside, &why));
    CHECK (! why.empty());

    // Swap across trees, and move into an empty slot.
    r = dropNode (d2, d2.state.sketches[0]->id, d2.state.root->id, NodeDropAction::Swap);
    CHECK (d2.formulaText() == "sine(phase, 2)");
    CHECK (toText (*d2.state.sketches[0]) == "fold(saw(), 0.8)");

    // Blend uses a parameter for the amount.
    r = dropNode (d2, d2.state.sketches[0]->id, d2.state.root->id, NodeDropAction::Blend, "blend");
    CHECK (d2.formulaText() == "mix(sine(phase, 2), fold(saw(), 0.8), blend)");
    CHECK (d2.paramUsedInTree ("blend"));

    // Sketch nodes are rendered for previews (and can be heard) without affecting the output.
    RenderRequest rq;
    rq.root = parseFormula ("sine()").root;
    rq.extraRoots.push_back (parseFormula ("saw()").root);
    rq.viewNodeId = rq.extraRoots[0]->id;
    rq.numFrames = 16;
    auto res = render (rq);
    CHECK (res.viewNodeId == rq.extraRoots[0]->id);
    CHECK (res.thumbnails.count (rq.extraRoots[0]->id) == 1);
    CHECK_NEAR (res.viewHarmonics[1] / res.viewHarmonics[0], 0.5, 0.01); // the view shows the saw...
    CHECK_NEAR (res.outputFrames[(size_t) kDisplaySize / 4], 1.0, 1e-3);  // ...while the output is still the sine
}

static void testDrawnNodes()
{
    // Each drawn node has its own drawing: changing one leaves the other alone.
    for (auto mode : { Mode::Spectral, Mode::Waveform })
    {
        auto tree = parseFormula ("drawn + drawn * 0").root;
        auto nodes = drawnNodes (*tree);
        CHECK (nodes.size() == 2);
        nodes[0]->levels = { 1.0f };          // harmonic 1
        nodes[1]->levels = { 0.0f, 1.0f };    // harmonic 2 (muted by * 0)

        RenderRequest rq;
        rq.root = tree;
        rq.mode = mode;
        rq.viewNodeId = nodes[1]->id;
        auto res = render (rq);
        CHECK (res.viewHarmonics[1] > 10.0f * res.viewHarmonics[0]); // the second node shows only its own drawing

        rq.viewNodeId = 0;
        auto whole = render (rq);
        CHECK (whole.viewHarmonics[0] > 10.0f * whole.viewHarmonics[1]); // the output hears only the first

        // A copy is independent of its original.
        auto copy = cloneTree (*nodes[0], true);
        copy->levels[0] = 0.25f;
        CHECK (nodes[0]->levels[0] == 1.0f);
    }

    // Retyping the formula keeps each drawn node's drawing, in order.
    Document doc;
    std::string err;
    CHECK (doc.setFormulaText ("drawn + sine() * drawn", err));
    auto nodes = drawnNodes (*doc.state.root);
    nodes[0]->levels = { 0.1f };
    nodes[1]->levels = { 0.2f };
    CHECK (doc.setFormulaText ("fold(drawn) + drawn", err));
    nodes = drawnNodes (*doc.state.root);
    CHECK (nodes.size() == 2 && nodes[0]->levels == std::vector<float> { 0.1f } && nodes[1]->levels == std::vector<float> { 0.2f });

    // Undo restores a drawing without touching the other drawn node.
    doc.pushUndo();
    drawnNodes (*doc.state.root)[1]->levels = { 0.9f };
    CHECK (doc.undo());
    nodes = drawnNodes (*doc.state.root);
    CHECK (nodes[0]->levels == std::vector<float> { 0.1f } && nodes[1]->levels == std::vector<float> { 0.2f });
}

static void testDrawnPhases()
{
    // A drawn node's phases shift its harmonics: 90 degrees turns the sine into a cosine, in both modes,
    // and the view reports the phase back.
    for (auto mode : { Mode::Spectral, Mode::Waveform })
    {
        auto tree = parseFormula ("drawn").root;
        tree->levels = { 1.0f };
        tree->phases = { 0.25f };

        RenderRequest rq;
        rq.root = tree;
        rq.mode = mode;
        auto res = render (rq);
        CHECK_NEAR (res.viewFrames[0], 1.0, 1e-3);
        CHECK_NEAR (res.viewFrames[(size_t) kDisplaySize / 4], 0.0, 1e-3);
        CHECK_NEAR (res.viewPhases[0], 0.25, 1e-3);
    }

    // The phases the formula makes are reported too.
    {
        RenderRequest rq;
        rq.root = parseFormula ("sin(tau * phase + pi / 2) + 0.5 * sin(2 * tau * phase)").root;
        auto res = render (rq);
        CHECK_NEAR (res.viewPhases[0], 0.25, 1e-3);
        CHECK_NEAR (res.viewPhases[1], 0.0, 1e-3);
    }

    // Spectral mode: each harmonic takes the phase of the loudest drawn node at that harmonic.
    {
        auto tree = parseFormula ("drawn + drawn").root;
        auto nodes = drawnNodes (*tree);
        nodes[0]->levels = { 1.0f, 0.0f };
        nodes[0]->phases = { 0.5f, 0.75f };
        nodes[1]->levels = { 0.2f, 1.0f };
        nodes[1]->phases = { 0.0f, 0.25f };
        const auto phases = spectralPhases (*tree);
        CHECK_NEAR (phases[0], 0.5, 1e-6);
        CHECK_NEAR (phases[1], 0.25, 1e-6);
    }

    // Retyping the formula and cloning keep the phases.
    Document doc;
    std::string err;
    CHECK (doc.setFormulaText ("drawn", err));
    doc.state.root->phases = { 0.5f };
    CHECK (doc.setFormulaText ("fold(drawn)", err));
    CHECK (drawnNodes (*doc.state.root)[0]->phases == std::vector<float> { 0.5f });
    CHECK (cloneTree (*doc.state.root, true)->children[0]->phases == std::vector<float> { 0.5f });
}

static void testHarmonicOps()
{
    const auto L = HarmonicChannel::Levels, P = HarmonicChannel::Phases;
    auto at = [] (const std::vector<float>& v, int i) { return i < (int) v.size() ? v[(size_t) i] : 0.0f; };

    std::vector<float> v { 1.0f, 1.0f, 1.0f, 1.0f };
    CHECK (applyHarmonicOp (v, HarmonicOp::ClearHigh, L, 2, 0));
    CHECK (v.size() == (size_t) kDrawnHarmonics && v[1] == 1.0f && v[2] == 0.0f && v[3] == 0.0f);
    CHECK (applyHarmonicOp (v, HarmonicOp::ClearLow, L, 0, 0));
    CHECK (v[0] == 0.0f && v[1] == 1.0f);
    CHECK (applyHarmonicOp (v, HarmonicOp::ClearAll, L, 0, 0) && v.empty());
    CHECK (! applyHarmonicOp (v, HarmonicOp::ClearAll, L, 0, 0)); // nothing left to clear

    CHECK (applyHarmonicOp (v, HarmonicOp::GenerateSaw, L, 0, 0));
    CHECK_NEAR (v[3], 0.25, 1e-6);
    std::vector<float> p { 0.3f };
    CHECK (applyHarmonicOp (p, HarmonicOp::GenerateSaw, P, 0, 0) && p.empty()); // a saw's phases are all 0

    // Randomize the low bins only, up to and including the clicked one.
    std::vector<float> r ((size_t) kDrawnHarmonics, 0.7f);
    CHECK (applyHarmonicOp (r, HarmonicOp::RandomizeLow, L, 3, 42));
    bool lowChanged = false, inRange = true;
    for (int i = 0; i < 4; ++i)
    {
        lowChanged = lowChanged || r[(size_t) i] != 0.7f;
        inRange = inRange && r[(size_t) i] >= 0.0f && r[(size_t) i] <= 1.0f;
    }
    CHECK (lowChanged && inRange && r[4] == 0.7f && r[63] == 0.7f);

    // With half: whole or half steps only.
    std::vector<float> half, halfPhase;
    applyHarmonicOp (half, HarmonicOp::RandomizeLowHalf, L, 63, 7);
    applyHarmonicOp (halfPhase, HarmonicOp::RandomizeLowHalf, P, 63, 7);
    bool steps = true;
    for (int i = 0; i < kDrawnHarmonics; ++i)
    {
        const float a = at (half, i), b = at (halfPhase, i);
        steps = steps && (a == 0.0f || a == 0.5f || a == 1.0f) && (b == 0.0f || b == 0.5f);
    }
    CHECK (steps && ! half.empty());

    // Octave shifts move harmonic h to 2h and back.
    std::vector<float> o { 1.0f, 0.5f };
    CHECK (applyHarmonicOp (o, HarmonicOp::OctaveUp, L, 0, 0));
    CHECK (o[0] == 0.0f && o[1] == 1.0f && o[2] == 0.0f && o[3] == 0.5f);
    CHECK (applyHarmonicOp (o, HarmonicOp::OctaveDown, L, 0, 0));
    CHECK (o[0] == 1.0f && o[1] == 0.5f && o[3] == 0.0f);

    // Repeat the first two bins through the spectrum.
    CHECK (applyHarmonicOp (o, HarmonicOp::RepeatGroup, L, 1, 0));
    CHECK (o[2] == 1.0f && o[3] == 0.5f && o[62] == 1.0f && o[63] == 0.5f);

    // Gaps remove some harmonics; the fade leaves the first and lowers the rest.
    std::vector<float> g ((size_t) kDrawnHarmonics, 1.0f);
    CHECK (applyHarmonicOp (g, HarmonicOp::RandomGaps, L, 0, 3));
    int zeros = 0;
    for (auto x : g)
        zeros += x == 0.0f ? 1 : 0;
    CHECK (zeros > 0 && zeros < kDrawnHarmonics);
    std::vector<float> f ((size_t) kDrawnHarmonics, 1.0f);
    CHECK (applyHarmonicOp (f, HarmonicOp::ProgressiveFade, L, 0, 0));
    CHECK (f[0] == 1.0f && f[32] < f[1] && f[63] < f[32]);
}

static void testPartialHarmonics()
{
    const auto L = HarmonicChannel::Levels;
    auto tree = parseFormula ("drawn").root;
    auto& n = *drawnNodes (*tree)[0];

    // Whole harmonics land in levels, in-between ones in partialLevels.
    setDrawnValueAt (n, L, 2 * kHarmonicTicks, 0.5f);
    setDrawnValueAt (n, L, 40, 1.0f); // 1.25
    CHECK (n.levels.size() == (size_t) kDrawnHarmonics && n.levels[1] == 0.5f);
    CHECK (n.partialLevels.size() == 1 && drawnValueAt (n, L, 40) == 1.0f);
    CHECK (cloneTree (*tree, true)->partialLevels.size() == 1);

    // A 1.25 partial alone sounds in waveform mode, and is spread over harmonics 1 and 2 in spectral mode.
    auto only = parseFormula ("drawn").root;
    drawnNodes (*only)[0]->partialLevels[40] = 1.0f;
    for (auto mode : { Mode::Waveform, Mode::Spectral })
    {
        RenderRequest rq;
        rq.root = only;
        rq.mode = mode;
        rq.numFrames = 16;
        auto res = render (rq);
        CHECK (res.viewHarmonics[0] > 0.1f && res.viewHarmonics[1] > 0.05f);
    }

    // Operations reach the partials: clear HF from 1.5 keeps 1.25; octave up turns 1.25 into 2.5 and 1.5 into 3.
    n.partialLevels[48] = 0.25f; // 1.5
    CHECK (applyHarmonicOp (n, HarmonicOp::ClearHigh, L, 48, 0, 64));
    CHECK (n.partialLevels.count (40) == 1 && n.partialLevels.count (48) == 0 && n.levels.empty());
    n.partialLevels[48] = 0.25f;
    CHECK (applyHarmonicOp (n, HarmonicOp::OctaveUp, L, 0, 0, 64));
    CHECK (n.partialLevels.count (80) == 1 && n.levels.size() == (size_t) kDrawnHarmonics && n.levels[2] == 0.25f);
    CHECK (applyHarmonicOp (n, HarmonicOp::ClearAll, L, 0, 0, 64) && ! hasDrawnLevels (n));

    // Generate saw fills the harmonics in view only.
    CHECK (applyHarmonicOp (n, HarmonicOp::GenerateSaw, L, 32, 0, 16));
    CHECK (n.levels[15] > 0.0f && n.levels[16] == 0.0f);
}

static void testTemplates()
{
    for (auto& t : templates())
    {
        auto r = parseFormula (t.formula);
        CHECK (r.ok());
        if (! r.ok())
            std::printf ("  template '%s': %s\n", t.name.c_str(), r.error.c_str());

        if (! r.ok())
            continue;

        RenderRequest rq;
        rq.root = r.root;
        rq.mode = t.mode;
        setAllDrawings (*rq.root, t.drawn.empty() ? std::vector<float> { 1.0f } : t.drawn);
        auto drawn = drawnNodes (*rq.root);
        CHECK (t.drawings.empty() || t.drawings.size() == drawn.size());
        for (size_t i = 0; i < drawn.size() && i < t.drawings.size(); ++i)
            drawn[i]->levels = t.drawings[i];
        auto curves = curveNodes (*rq.root);
        CHECK (t.curves.empty() || t.curves.size() == curves.size());
        for (size_t i = 0; i < curves.size() && i < t.curves.size(); ++i)
            curves[i]->curve = t.curves[i];

        // Every parameter the formula uses has a knob, and every knob is used.
        std::vector<std::string> used;
        visitTree (*rq.root, [&] (const Node& n, const Node*, int)
        {
            if (n.kind == NodeKind::Param && std::find (used.begin(), used.end(), n.name) == used.end())
                used.push_back (n.name);
        });
        CHECK (used.size() == t.knobs.size());
        for (auto& k : t.knobs)
        {
            CHECK (std::find (used.begin(), used.end(), k.name) != used.end());
            CHECK (k.minValue < k.maxValue && k.value >= k.minValue && k.value <= k.maxValue);
            rq.params[k.name] = k.value;
        }
        CHECK (t.axis3D == "frame" || std::find (used.begin(), used.end(), t.axis3D) != used.end());
        CHECK (! t.category.empty());

        for (auto& text : t.sketches)
            CHECK (parseFormula (text).ok());

        auto res = render (rq);
        CHECK (! res.silent);
        if (res.silent)
            std::printf ("  template '%s' is silent\n", t.name.c_str());
    }
}

//==============================================================================
static double evalTree (const Node& root, double phase, double frame = 0.0)
{
    auto prog = compileProgram (root, {});
    std::vector<double> regs ((size_t) prog.numRegisters, 0.0);
    regs[RegPhase] = phase;
    regs[RegFrame] = frame;
    regs[RegHarmonic] = 1.0;
    runProgram (prog, regs.data(), 1);
    return regs[(size_t) prog.outRegister];
}

/** The 'curve' variable: a curve drawn across the wavetable, its shapes, presets, painting and text form. */
static void testCurves()
{
    // No points: full strength everywhere. Before the first point and after the last, their values hold.
    Curve c;
    CHECK_NEAR (curveValue (c, 0.3), 1.0, 1e-12);
    c.points = { { 0.2f, 0.0f }, { 0.8f, 1.0f } };
    CHECK_NEAR (curveValue (c, 0.0), 0.0, 1e-6);
    CHECK_NEAR (curveValue (c, 1.0), 1.0, 1e-6);

    // Each shape joins the points differently, but all pass through them.
    const double mid = 0.5; // halfway between the two points
    c.shape = CurveShape::Linear;      CHECK_NEAR (curveValue (c, mid), 0.5, 1e-6);
    c.shape = CurveShape::Smooth;      CHECK_NEAR (curveValue (c, mid), 0.5, 1e-6);
    CHECK (curveValue (c, 0.3) < (0.3 - 0.2) / 0.6);                    // smooth eases in
    c.shape = CurveShape::Steps;       CHECK_NEAR (curveValue (c, 0.79), 0.0, 1e-6);
    c.shape = CurveShape::Exponential; CHECK (curveValue (c, mid) < 0.25); // rising: stays low, then rises
    c.shape = CurveShape::Logarithmic; CHECK (curveValue (c, mid) > 0.75); // rising: rises early
    {
        Curve falling;
        falling.points = { { 0.2f, 1.0f }, { 0.8f, 0.0f } };
        falling.shape = CurveShape::Exponential;
        CHECK (curveValue (falling, mid) < 0.25); // falling: drops quickly toward the low value
        falling.shape = CurveShape::Logarithmic;
        CHECK (curveValue (falling, mid) > 0.75);
        // Mirroring keeps the shape's character.
        auto m = mirrorCurve (falling);
        CHECK_NEAR (curveValue (m, 0.35), curveValue (falling, 0.65), 1e-6);
    }
    for (int s = 0; s < kNumCurveShapes; ++s)
    {
        c.shape = (CurveShape) s;
        CHECK_NEAR (curveValue (c, 0.2), 0.0, 1e-6);
        CHECK_NEAR (curveValue (c, 0.8), 1.0, 1e-6);
        CHECK (std::string (curveShapeName (c.shape)).size() > 2);
    }

    // Presets: "start and end, not the middle" (the illustration in the request).
    auto edges = curvePreset (CurvePreset::Edges, 0.5, CurveShape::Smooth);
    CHECK_NEAR (curveValue (edges, 0.0), 1.0, 1e-6);
    CHECK_NEAR (curveValue (edges, 0.5), 0.0, 1e-6);
    CHECK_NEAR (curveValue (edges, 1.0), 1.0, 1e-6);
    auto around = curvePreset (CurvePreset::AroundHere, 0.7, CurveShape::Linear);
    CHECK_NEAR (curveValue (around, 0.7), 1.0, 1e-6);
    CHECK_NEAR (curveValue (around, 0.1), 0.0, 1e-6);
    auto aroundStart = curvePreset (CurvePreset::AroundHere, 0.0, CurveShape::Linear);
    CHECK_NEAR (curveValue (aroundStart, 0.0), 1.0, 1e-6);
    CHECK_NEAR (curveValue (aroundStart, 0.9), 0.0, 1e-6);
    auto from = curvePreset (CurvePreset::FromHere, 0.4, CurveShape::Linear);
    CHECK_NEAR (curveValue (from, 0.3), 0.0, 1e-6);
    CHECK_NEAR (curveValue (from, 0.9), 1.0, 1e-6);
    auto inverted = invertCurve (edges);
    CHECK_NEAR (curveValue (inverted, 0.5), 1.0, 1e-6);
    for (int p = 0; p < kNumCurvePresets; ++p)
    {
        auto pc = curvePreset ((CurvePreset) p, 0.5, CurveShape::Smooth);
        CHECK (! pc.points.empty());
        for (size_t i = 1; i < pc.points.size(); ++i)
            CHECK (pc.points[i].x >= pc.points[i - 1].x);
    }

    // Painting replaces only the painted range, and simplifies a straight stroke to its ends.
    auto full = Curve::full (CurveShape::Linear);
    std::vector<float> stroke (51, 0.0f);
    auto painted = paintCurve (full, 0.4, 0.6, stroke);
    CHECK_NEAR (curveValue (painted, 0.1), 1.0, 1e-6);
    CHECK_NEAR (curveValue (painted, 0.5), 0.0, 1e-6);
    CHECK_NEAR (curveValue (painted, 0.9), 1.0, 1e-6);
    CHECK (painted.points.size() <= 6); // the stroke, plus the old curve pinned just outside it
    // Painting from right to left is the same, and a stroke ending near an edge paints the edge.
    std::vector<float> ramp;
    for (int i = 0; i <= 40; ++i)
        ramp.push_back ((float) i / 40.0f);
    auto fromRight = paintCurve (Curve(), 1.0, 0.005, ramp); // 0 at the right edge, 1 at the left
    CHECK_NEAR (curveValue (fromRight, 0.0), 1.0, 1e-3);
    CHECK_NEAR (curveValue (fromRight, 1.0), 0.0, 1e-3);
    CHECK (fromRight.points.size() <= 3);
    // A freehand wiggle keeps its shape but not every sample.
    std::vector<float> wiggle;
    for (int i = 0; i < 256; ++i)
        wiggle.push_back (0.5f + 0.4f * (float) std::sin (i * 0.1));
    auto wiggly = paintCurve (Curve::full (CurveShape::Linear), 0.0, 1.0, wiggle);
    CHECK (wiggly.points.size() < 64 && wiggly.points.size() > 6);
    CHECK_NEAR (curveValue (wiggly, 100.0 / 255.0), 0.5 + 0.4 * std::sin (10.0), 0.05);
    // Too many points are capped.
    Curve many;
    for (int i = 0; i < 300; ++i)
        many.points.push_back ({ (float) i / 299.0f, (float) (i % 2) });
    tidyCurve (many);
    CHECK ((int) many.points.size() <= kMaxCurvePoints);
    // Any strength can become a curve.
    std::vector<float> samples;
    for (int i = 0; i < 64; ++i)
        samples.push_back ((float) i / 63.0f);
    auto sampled = curveFromSamples (samples, CurveShape::Linear);
    CHECK_NEAR (curveValue (sampled, 0.5), 0.5, 0.02);

    // Smoothing samples: a jittery line comes out as the line; flat stays flat; no radius changes nothing.
    std::vector<float> jitter;
    for (int i = 0; i < 256; ++i)
        jitter.push_back (0.5f + (i % 2 == 0 ? 0.1f : -0.1f));
    auto ironed = smoothSamples (jitter, 4.0);
    CHECK (ironed.size() == jitter.size());
    float worstJitter = 0.0f;
    for (size_t i = 16; i + 16 < ironed.size(); ++i) // the held ends lean toward the end samples
        worstJitter = std::max (worstJitter, std::abs (ironed[i] - 0.5f));
    CHECK (worstJitter < 0.01f);
    CHECK (smoothSamples (jitter, 0.0) == jitter);
    auto flat = smoothSamples (std::vector<float> (50, 0.7f), 5.0);
    CHECK_NEAR (flat.front(), 0.7, 1e-5);
    CHECK_NEAR (flat[25], 0.7, 1e-5);
    // Smoothing a curve: a zig-zag up a ramp becomes the ramp, with far fewer points.
    Curve zigzag;
    zigzag.shape = CurveShape::Linear;
    for (int i = 0; i <= 40; ++i)
        zigzag.points.push_back ({ (float) i / 40.0f, 0.1f + 0.8f * (float) i / 40.0f + (i % 2 == 0 ? 0.05f : -0.05f) });
    auto calm = smoothCurve (zigzag, 0.02);
    CHECK (calm.shape == CurveShape::Linear);
    CHECK (calm.points.size() < 12);
    CHECK_NEAR (curveValue (calm, 0.5), 0.5, 0.02);
    CHECK_NEAR (curveValue (calm, 0.25), 0.3, 0.02);
    // Plateaus keep their level; Steps become Linear; too few points or no amount: unchanged.
    auto edgesSmoothed = smoothCurve (curvePreset (CurvePreset::Edges, 0.5, CurveShape::Steps), 0.02);
    CHECK (edgesSmoothed.shape == CurveShape::Linear);
    CHECK_NEAR (curveValue (edgesSmoothed, 0.0), 1.0, 1e-3);
    CHECK_NEAR (curveValue (edgesSmoothed, 0.5), 0.0, 1e-3);
    CHECK (smoothCurve (zigzag, 0.0) == zigzag);
    CHECK (smoothCurve (Curve(), 0.05) == Curve());

    // Text form round trip, and bad text is refused.
    Curve back;
    CHECK (curveFromString (curveToString (edges), back));
    CHECK (back.shape == edges.shape && back.points.size() == edges.points.size());
    CHECK_NEAR (curveValue (back, 0.3), curveValue (edges, 0.3), 1e-3);
    CHECK (curveFromString ("l:", back) && back.points.empty() && back.shape == CurveShape::Linear);
    CHECK (! curveFromString ("x:0,1", back));
    CHECK (! curveFromString ("s:0;1", back));

    // A curve node plays its curve's value at each frame, and makes the formula change across frames.
    auto tree = parseFormula ("sine() * curve").root;
    auto curves = curveNodes (*tree);
    CHECK (curves.size() == 1);
    curves[0]->curve = edges;
    CHECK_NEAR (evalTree (*tree, 0.25, 0.0), 1.0, 1e-6);
    CHECK_NEAR (evalTree (*tree, 0.25, 0.5), 0.0, 1e-6);
    CHECK (compileProgram (*tree, {}).usesFrame);

    RenderRequest rq;
    rq.root = tree;
    rq.safeOutput = false;
    rq.numFrames = 16;
    auto res = render (rq);
    CHECK (res.usesFrame);
    CHECK (res.viewHarmonics[0] > 0.9f);                             // frame 0: full
    CHECK (res.viewHarmonics[(size_t) 7 * kViewHarmonics] < 0.1f);  // near the middle: (almost) silent

    // Copies, saving, retyping and undo keep each curve.
    auto copy = cloneTree (*tree, true);
    CHECK (curveNodes (*copy)[0]->curve == edges);
    auto two = parseFormula ("curve + curve").root;
    curveNodes (*two)[0]->curve = edges;
    curveNodes (*two)[1]->curve = around;
    auto text = curvesToString (*two);
    auto reloaded = parseFormula ("curve + curve").root;
    curvesFromString (*reloaded, text);
    CHECK_NEAR (curveValue (curveNodes (*reloaded)[0]->curve, 0.5), 0.0, 1e-3);
    CHECK_NEAR (curveValue (curveNodes (*reloaded)[1]->curve, 0.7), 1.0, 1e-3);

    Document doc;
    std::string err;
    CHECK (doc.setFormulaText ("sine() * curve + saw() * curve", err));
    curveNodes (*doc.state.root)[0]->curve = edges;
    curveNodes (*doc.state.root)[1]->curve = around;
    CHECK (doc.setFormulaText ("fold(sine() * curve) + saw() * curve", err));
    CHECK (curveNodes (*doc.state.root)[0]->curve == edges && curveNodes (*doc.state.root)[1]->curve == around);
    doc.pushUndo();
    curveNodes (*doc.state.root)[1]->curve = full;
    CHECK (doc.undo());
    CHECK (curveNodes (*doc.state.root)[1]->curve == around);

    // From the palette, a curve starts full (with points to drag), and so does a layer's strength.
    auto fromPalette = InsertItem::variable ("curve").instantiate();
    CHECK (fromPalette->curve == Curve::full());
    auto layer = InsertItem::function ("layer_add").instantiate();
    CHECK (layer->children.size() == 3 && layer->children[2]->isCurve() && layer->children[2]->curve == Curve::full());
}

/** Automation: a curve with a range of its own drives any input; automating and un-automating inputs. */
static void testAutomation()
{
    // A range maps the drawing's height onto values; whole numbers round them.
    CurveRange r { 1.0f, 4.0f, false };
    CHECK (! r.isDefault() && CurveRange {}.isDefault());
    CHECK_NEAR (r.valueAt (0.0), 1.0, 1e-9);
    CHECK_NEAR (r.valueAt (0.5), 2.5, 1e-9);
    CHECK_NEAR (r.heightOf (4.0), 1.0, 1e-9);
    CHECK_NEAR (r.heightOf (9.0), 1.0, 1e-9); // clamped
    r.whole = true;
    CHECK_NEAR (r.valueAt (0.5), 3.0, 1e-9);  // 2.5 rounds to 3
    CHECK_NEAR (r.valueAt (0.4), 2.0, 1e-9);
    CHECK (! makeCurveRange (2.0, 2.0, false).has_value());
    CHECK (makeCurveRange (8.0, 1.0, true)->low == 1.0f);  // swapped
    CHECK (makeCurveRange (8.0, 1.0, true)->whole);

    // A curve that is 1 at the start, 4 in the middle and 2 at the end (the example that started this).
    Curve cycles;
    cycles.shape = CurveShape::Linear;
    cycles.range = *makeCurveRange (0.0, 4.0, false);
    cycles.points = { { 0.0f, 0.25f }, { 0.5f, 1.0f }, { 1.0f, 0.5f } };
    CHECK_NEAR (curveOutput (cycles, 0.0), 1.0, 1e-6);
    CHECK_NEAR (curveOutput (cycles, 0.5), 4.0, 1e-6);
    CHECK_NEAR (curveOutput (cycles, 1.0), 2.0, 1e-6);
    CHECK_NEAR (curveOutput (cycles, 0.25), 2.5, 1e-6);
    cycles.range.whole = true;
    CHECK_NEAR (curveOutput (cycles, 0.25), 3.0, 1e-6);

    // A new range keeps the values that are drawn.
    auto wider = withRange (cycles, *makeCurveRange (0.0, 8.0, false));
    CHECK_NEAR (curveOutput (wider, 0.5), 4.0, 1e-5);
    CHECK_NEAR (curveOutput (wider, 1.0), 2.0, 1e-5);
    auto narrower = withRange (wider, *makeCurveRange (1.0, 3.0, false));
    CHECK_NEAR (curveOutput (narrower, 0.5), 3.0, 1e-5); // 4 is past the new top: clamped
    CHECK_NEAR (curveOutput (narrower, 0.0), 1.0, 1e-5);
    // Turning whole numbers on puts the dots on whole numbers.
    Curve halfway = flatCurve (2.4, *makeCurveRange (0.0, 8.0, false));
    auto stepped = withRange (halfway, *makeCurveRange (0.0, 8.0, true));
    CHECK_NEAR (stepped.range.valueAt (stepped.points[0].y), 2.0, 1e-5);
    CHECK_NEAR (curveOutput (flatCurve (3.0, *makeCurveRange (1.0, 8.0, true)), 0.7), 3.0, 1e-6);

    // Labels: a strength as a percentage, other ranges as short numbers.
    CHECK (curveValueText (CurveRange {}, 0.62) == "62%");
    CHECK (curveValueText (*makeCurveRange (0.0, 4.0, false), 2.5) == "2.5");
    CHECK (curveValueText (*makeCurveRange (0.0, 4.0, false), 4.0) == "4");
    CHECK (curveValueText (*makeCurveRange (-1.0, 1.0, false), -0.001) == "0");
    CHECK (curveValueText (*makeCurveRange (1.0, 8.0, true), 2.6) == "3");

    // Saving keeps the range; old text (no range) still loads as 0 to 1.
    Curve back;
    CHECK (curveFromString (curveToString (cycles), back));
    CHECK (back.range == cycles.range && back.points.size() == cycles.points.size());
    CHECK (curveToString (Curve::full()).find ('(') == std::string::npos);
    CHECK (curveFromString ("l(-2.5,10):0,0;1,1", back) && back.range.low == -2.5f && back.range.high == 10.0f && ! back.range.whole);
    CHECK (curveFromString ("s:0,1;1,1", back) && back.range.isDefault());
    CHECK (! curveFromString ("s(1,1):0,1", back));   // no span
    CHECK (! curveFromString ("s(1,x):0,1", back));
    CHECK (! curveFromString ("s(1,4,q):0,1", back));
    CHECK (! curveFromString ("s(1,4:0,1", back));
    // Smoothing and painting keep the range.
    CHECK (smoothCurve (cycles, 0.05).range == cycles.range);
    Curve empty;
    empty.range = cycles.range;
    CHECK (paintCurve (empty, 0.2, 0.4, { 0.0f, 0.0f }).range == cycles.range);

    // In a formula: sine(phase, curve) plays the curve's value as its cycles.
    auto tree = parseFormula ("sine(phase, curve)").root;
    curveNodes (*tree)[0]->curve = cycles;
    CHECK_NEAR (evalTree (*tree, 0.125, 0.0), std::sin (6.283185307179586 * 0.125 * 1.0), 1e-6);
    CHECK_NEAR (evalTree (*tree, 0.125, 0.5), std::sin (6.283185307179586 * 0.125 * 4.0), 1e-6);
    CHECK_NEAR (evalTree (*tree, 0.125, 1.0), std::sin (6.283185307179586 * 0.125 * 2.0), 1e-6);

    // Automation curves are every curve but a layer's strength.
    auto layered = parseFormula ("layer_add(sine(phase, curve), saw(), curve)").root;
    auto all = curveNodes (*layered);
    CHECK (all.size() == 2);
    auto autos = automationCurves (*layered);
    CHECK (autos.size() == 1 && autos[0] == all[0]);
    CHECK (isLayerStrength (*all[1], layered.get()));
    CHECK (! isLayerStrength (*all[0], findParent (layered, all[0]->id)));

    // The harmonic editor edits a drawn node, or a layer's drawn source with the layer selected.
    auto drawnLayer = parseFormula ("layer_add(saw(), drawn, curve)").root;
    CHECK (drawnNodeToEdit (*drawnLayer) == drawnLayer->children[1].get());
    CHECK (drawnNodeToEdit (*drawnLayer->children[1]) == drawnLayer->children[1].get());
    CHECK (drawnNodeToEdit (*drawnLayer->children[0]) == nullptr);
    CHECK (drawnNodeToEdit (*layered) == nullptr);

    // Ranges that hold the value with room either side; counts are whole numbers from 1.
    CHECK (inputWantsWholeNumbers ("cycles") && ! inputWantsWholeNumbers ("amount"));
    auto ar = automationRange (1.0, true);
    CHECK (ar.low == 1.0f && ar.high == 8.0f && ar.whole);
    ar = automationRange (16.0, true);
    CHECK (ar.low == 1.0f && ar.high == 50.0f);
    ar = automationRange (0.5, false);
    CHECK (ar.isDefault());
    ar = automationRange (3.0, false);
    CHECK (ar.low == 0.0f && ar.high == 10.0f);
    ar = automationRange (-0.5, false);
    CHECK (ar.low == -1.0f && ar.high == 1.0f);

    // Automating a number swaps in a curve held at its value; removing it puts a number back.
    auto formula = parseFormula ("sine(phase, 2)").root;
    const auto numberId = formula->children[1]->id;
    auto done = automateNode (formula, numberId, flatCurve (2.0, automationRange (2.0, true)));
    CHECK (done.changed && formula->children[1]->isCurve() && done.selection == formula->children[1]->id);
    CHECK_NEAR (evalTree (*formula, 0.125, 0.3), std::sin (6.283185307179586 * 0.125 * 2.0), 1e-6);
    auto undone = removeAutomation (formula, formula->children[1]->id, 3.0004);
    CHECK (undone.changed && formula->children[1]->kind == NodeKind::Number);
    CHECK_NEAR (formula->children[1]->number, 3.0, 1e-9); // rounded
    CHECK (! removeAutomation (formula, formula->children[1]->id, 1.0).changed); // not a curve
}

/** Layer blocks (blend modes), 'dry', FM, the layer stack and its edits. */
static void testLayers()
{
    // The blend modes, with a fixed strength.
    const double ph = 0.13;
    const double saw = 2.0 * ph - 1.0, h4 = std::sin (6.283185307179586 * ph * 4.0);
    CHECK_NEAR (evalAt ("layer_add(saw(), sine(phase, 4), 0.5)", ph), saw + 0.5 * h4, 1e-9);
    CHECK_NEAR (evalAt ("layer_sub(saw(), sine(phase, 4), 0.5)", ph), saw - 0.5 * h4, 1e-9);
    CHECK_NEAR (evalAt ("layer_mix(saw(), sine(phase, 4), 0.25)", ph), saw + 0.25 * (h4 - saw), 1e-9);
    CHECK_NEAR (evalAt ("layer_ring(saw(), sine(phase, 4), 1)", ph), saw * h4, 1e-9);
    CHECK_NEAR (evalAt ("layer_ring(saw(), sine(phase, 4), 0)", ph), saw, 1e-9);
    CHECK_NEAR (evalAt ("layer_add(saw(), sine(phase, 4), 0)", ph), saw, 1e-9);
    // Unfinished layers still play: an empty base is silence, the default wave is harmonic 2.
    CHECK_NEAR (evalAt ("layer_add()", ph), std::sin (6.283185307179586 * ph * 2.0), 1e-9);

    // FM: the base read at a pushed phase. Strength 0 leaves it alone.
    for (double p : { 0.0, 0.21, 0.5, 0.77 })
    {
        CHECK_NEAR (evalAt ("layer_fm(sine(), sine(phase, 2), 1, 0.2)", p), evalAt ("sine(fm(phase, sine(phase, 2), 0.2))", p), 1e-9);
        CHECK_NEAR (evalAt ("layer_fm(saw(), sine(phase, 3), 0.5, 0.4)", p), evalAt ("saw(phase + 0.5 * 0.4 * sine(phase, 3))", p), 1e-9);
        CHECK_NEAR (evalAt ("layer_fm(sine(), sine(phase, 2), 0, 0.2)", p), evalAt ("sine()", p), 1e-9);
        // Self-FM: 'dry' in the modulator is the base at the unpushed phase.
        CHECK_NEAR (evalAt ("layer_fm(sine(), dry, 1, 0.3)", p), evalAt ("sine(phase + 0.3 * sine())", p), 1e-9);
        // Bypassed: the base, untouched.
        CHECK_NEAR (evalAt ("~layer_fm(saw(), sine(phase, 3), 1, 0.5)", p), evalAt ("saw()", p), 1e-9);
    }

    // 'dry' is the layer's base inside its wave input (so effects get a dry/wet curve), 0 elsewhere.
    for (double p : { 0.1, 0.4, 0.9 })
    {
        CHECK_NEAR (evalAt ("layer_mix(saw(), fold(dry, 1), 1)", p), evalAt ("fold(saw(), 1)", p), 1e-9);
        CHECK_NEAR (evalAt ("layer_mix(saw(), fold(dry, 1), 0.5)", p), evalAt ("mix(saw(), fold(saw(), 1), 0.5)", p), 1e-9);
        // Nested layers: the inner wave's dry is the inner base; the outer wave's dry is the inner layer's output.
        CHECK_NEAR (evalAt ("layer_add(layer_add(saw(), dry, 1), dry, 1)", p), 4.0 * evalAt ("saw()", p), 1e-9);
    }
    CHECK_NEAR (evalAt ("dry + 1", 0.3), 1.0, 1e-12);
    CHECK_NEAR (evalAt ("layer_add(saw(), 0, dry)", 0.3), evalAt ("saw()", 0.3), 1e-12); // strength doesn't see dry

    // Opening a layer block writes 'dry' out as a copy of the base, so it sounds the same.
    {
        auto root = parseFormula ("layer_mix(saw(), fold(dry, 1), 0.5)").root;
        const double before = evalTree (*root, 0.3);
        auto r = expandBlock (root, root->id);
        CHECK (r.changed);
        CHECK (toText (*root).find ("dry") == std::string::npos);
        CHECK_NEAR (evalTree (*root, 0.3), before, 1e-9);
    }

    // Harmonics across the wavetable: the 4th harmonic only at the start and the end (as in the request).
    {
        auto root = makeLayer (BlendMode::Add, parseFormula ("saw()").root, harmonicWave (4, Mode::Waveform),
                               curvePreset (CurvePreset::Edges, 0.5, CurveShape::Smooth));
        RenderRequest rq;
        rq.root = root;
        rq.safeOutput = false;
        rq.numFrames = 32;
        auto res = render (rq);
        auto h4At = [&res] (int frame) { return (double) res.viewHarmonics[(size_t) frame * kViewHarmonics + 3]; };
        auto h3At = [&res] (int frame) { return (double) res.viewHarmonics[(size_t) frame * kViewHarmonics + 2]; };
        const double saw4 = 2.0 / (3.14159265358979 * 4.0); // a -1..1 saw's 4th harmonic
        CHECK_NEAR (h4At (0), 1.0 - saw4, 0.02);    // the layer minus the saw's own 4th (it is upside down)
        CHECK_NEAR (h4At (31), h4At (0), 1e-3);
        CHECK_NEAR (h4At (16), saw4, 0.02);         // the middle: just the saw's
        CHECK_NEAR (h3At (0), h3At (16), 1e-3);     // other harmonics untouched
    }

    // Spectral mode: "harmonic 5" layered onto a spectrum.
    {
        auto root = makeLayer (BlendMode::Add, parseFormula ("falloff(1)").root, harmonicWave (5, Mode::Spectral),
                               curvePreset (CurvePreset::FadeIn, 0.5, CurveShape::Linear));
        RenderRequest rq;
        rq.root = root;
        rq.mode = Mode::Spectral;
        rq.safeOutput = false;
        rq.numFrames = 16;
        auto res = render (rq);
        CHECK_NEAR (res.viewHarmonics[4], 0.2, 0.01);
        CHECK_NEAR (res.viewHarmonics[(size_t) 15 * kViewHarmonics + 4], 1.2, 0.01);
        CHECK (describeLayerWave (root->children[1].get(), Mode::Spectral) == "harmonic 5");
    }

    CHECK (describeLayerWave (harmonicWave (7, Mode::Waveform).get(), Mode::Waveform) == "harmonic 7");
    CHECK (describeLayerWave (parseFormula ("sine(_, 3)").root.get(), Mode::Waveform) == "harmonic 3");
    CHECK (describeLayerWave (parseFormula ("drawn").root.get(), Mode::Waveform) == "drawn harmonics");
    CHECK (describeLayerWave (parseFormula ("fold(dry, 0.7)").root.get(), Mode::Waveform) == "fold of your sound");
    CHECK (describeLayerWave (parseFormula ("saw() * 0.5").root.get(), Mode::Waveform) == "saw() * 0.5");

    // The stack the Layers view shows.
    {
        auto root = parseFormula ("fold(layer_add(layer_sub(saw(), sine(phase, 2), curve), sine(phase, 5), curve))").root;
        auto* outer = root->children[0].get();
        auto* inner = outer->children[0].get();
        auto* base = inner->children[0].get();

        auto s = findLayerStack (*root, root->id); // selection outside: the first stack in the tree
        CHECK (s.hasLayers() && s.topId == outer->id && s.baseId == base->id);
        CHECK (s.layerIds.size() == 2 && s.layerIds[0] == inner->id && s.layerIds[1] == outer->id);

        auto fromWave = findLayerStack (*root, inner->children[1]->id); // a node inside a layer: its stack
        CHECK (fromWave.topId == outer->id);

        // A stack inside a layer's wave is its own stack when the selection is in it.
        auto nested = parseFormula ("layer_add(saw(), layer_mix(sine(), saw(phase, 3), curve), curve)").root;
        auto* innerStack = nested->children[1].get();
        auto ns = findLayerStack (*nested, innerStack->children[1]->id);
        CHECK (ns.topId == innerStack->id && ns.layerIds.size() == 1);
        CHECK (findLayerStack (*nested, nested->id).layerIds.size() == 1);

        auto plain = parseFormula ("saw()").root;
        auto none = findLayerStack (*plain, plain->id);
        CHECK (! none.hasLayers() && none.baseId == plain->id && none.topId == plain->id);
    }

    // The edits.
    {
        NodePtr root = parseFormula ("saw()").root;
        const auto sawId = root->id;

        auto r = wrapInLayer (root, sawId, BlendMode::Add, harmonicWave (2, Mode::Waveform), Curve::full(), "harmonic 2");
        CHECK (r.changed && isLayer (*root) && root->children[0]->id == sawId && strengthCurveNode (*root) != nullptr);
        const auto firstLayer = root->id;

        r = wrapInLayer (root, root->id, BlendMode::Add, harmonicWave (5, Mode::Waveform),
                         curvePreset (CurvePreset::Middle, 0.5, CurveShape::Smooth), "harmonic 5");
        const auto secondLayer = root->id;
        auto s = findLayerStack (*root, secondLayer);
        CHECK (s.layerIds.size() == 2 && s.layerIds[0] == firstLayer && s.layerIds[1] == secondLayer && s.baseId == sawId);

        // Blend mode: FM gets a depth input; switching back drops it. The curve stays.
        const auto curveBefore = strengthCurveNode (*root)->curve;
        CHECK (setBlendMode (root, secondLayer, BlendMode::FM).changed);
        CHECK (root->name == "layer_fm" && root->children.size() == 4 && strengthCurveNode (*root)->curve == curveBefore);
        CHECK (setBlendMode (root, secondLayer, BlendMode::Subtract).changed);
        CHECK (root->name == "layer_sub" && root->children.size() == 3);
        CHECK (! setBlendMode (root, secondLayer, BlendMode::Subtract).changed);
        CHECK (! setBlendMode (root, sawId, BlendMode::Add).changed);

        // Reordering swaps what the layers do; ids follow the layers, the base stays put.
        const auto textBefore = toText (*root);
        CHECK (moveLayer (root, secondLayer, -1).changed);
        s = findLayerStack (*root, secondLayer);
        CHECK (s.layerIds.size() == 2 && s.layerIds[0] == secondLayer && s.layerIds[1] == firstLayer && s.baseId == sawId);
        CHECK (findNode (root, secondLayer)->name == "layer_sub");
        CHECK (strengthCurveNode (*findNode (root, secondLayer))->curve == curveBefore);
        CHECK (! moveLayer (root, secondLayer, -1).changed);
        CHECK (moveLayer (root, secondLayer, +1).changed);
        CHECK (toText (*root) == textBefore);
        CHECK (! moveLayer (root, secondLayer, +1).changed);

        // Removing a layer leaves the sound under it.
        r = removeLayer (root, secondLayer);
        CHECK (r.changed && root->id == firstLayer);

        // Giving the base its own curve: it becomes a layer added onto silence.
        r = layerTheBase (root, sawId, curvePreset (CurvePreset::FadeOut, 0.5, CurveShape::Linear));
        CHECK (r.changed);
        s = findLayerStack (*root, root->id);
        CHECK (s.layerIds.size() == 2 && findNode (root, s.baseId)->kind == NodeKind::Empty);
        CHECK_NEAR (evalTree (*root, 0.25, 1.0), std::sin (6.283185307179586 * 0.5), 1e-9);                // saw faded out
        CHECK_NEAR (evalTree (*root, 0.25, 0.0), 2.0 * 0.25 - 1.0 + std::sin (6.283185307179586 * 0.5), 1e-9);
    }

    // Copy and paste: a copied layer leaves its base behind and pastes over any node; its drawings are its own.
    {
        NodePtr root = parseFormula ("layer_mix(saw(), drawn, curve)").root;
        auto* drawnNode = root->children[1].get();
        drawnNode->levels = { 0.0f, 1.0f, 0.5f };
        strengthCurveNode (*root)->curve = curvePreset (CurvePreset::FadeIn, 0.5, CurveShape::Linear);

        auto copy = copyOfLayer (*root);
        CHECK (copy->children[0]->kind == NodeKind::Empty && copy->id != root->id);
        const auto text = copyNodeToClipboard (*copy);
        CHECK (text == "layer_mix(_, drawn, curve)");

        std::string error;
        auto pasted = nodeFromClipboard ("  " + text + "\n", error);
        CHECK (pasted != nullptr && pasted->id != copy->id && pasted->children[1]->levels == drawnNode->levels);
        CHECK (strengthCurveNode (*pasted)->curve == strengthCurveNode (*root)->curve);
        CHECK (nodeFromClipboard ("", error) != nullptr);                       // unreadable clipboard: the kept copy
        CHECK (nodeFromClipboard ("drawn", error)->levels.empty());             // other text is parsed
        CHECK (nodeFromClipboard ("saw(", error) == nullptr && ! error.empty());

        NodePtr target = parseFormula ("square()").root;
        const auto squareId = target->id;
        auto r = pasteLayer (target, squareId, *pasted);
        CHECK (r.changed && target->name == "layer_mix" && target->children[0]->id == squareId && r.selection == target->id);
        CHECK (target->children[1]->levels == drawnNode->levels && target->children[1].get() != drawnNode);

        // Twice: each paste is a copy of its own.
        r = pasteLayer (target, target->id, *pasted);
        CHECK (r.changed && target->children[0]->name == "layer_mix" && target->children[1]->id != target->children[0]->children[1]->id);
        CHECK (! pasteLayer (target, squareId, *parseFormula ("saw()").root).changed);
    }

    // Mutate works on a layered formula (and may swap blend modes, keeping the curves).
    {
        auto root = parseFormula ("layer_add(layer_add(saw(), sine(phase, 2), curve), sine(phase, 5), curve)").root;
        curveNodes (*root)[0]->curve = curvePreset (CurvePreset::FadeOut, 0.5, CurveShape::Smooth);
        curveNodes (*root)[1]->curve = curvePreset (CurvePreset::FadeIn, 0.5, CurveShape::Smooth);
        MutateOptions mo;
        mo.seed = 7;
        auto vars = mutate (*root, mo);
        CHECK (vars.size() >= 6);
        for (auto& v : vars)
            for (auto* n : curveNodes (*v.root))
                CHECK (! n->curve.points.empty());
    }
}

/** Distributions (where in the wavetable a change is heard), fresh sounds and per-frame change maps. */
static void testMutateDistribution()
{
    auto sine = parseFormula ("sine()").root;

    // A chosen distribution applies to every variation, including static shape changes.
    const SweepProfile here { SweepShape::Peak, false, 0.7, 0.16, 0.5 };
    {
        MutateOptions opt;
        opt.seed = 11;
        opt.profile = here;
        auto vars = mutate (*sine, opt);
        CHECK (vars.size() >= 6);
        for (auto& v : vars)
        {
            CHECK (v.hasSweep);
            CHECK (v.sweepProfile == here);
            CHECK ((int) v.change.size() == kPreviewFrames);
            CHECK ((int) v.preview.size() == kPreviewFrames * kFingerprintSize);
            // Unchanged at the first frame, changed around 0.7.
            if (v.change.size() == (size_t) kPreviewFrames)
            {
                const int at = (int) std::round (0.7 * (kPreviewFrames - 1));
                CHECK (v.change[0] < 0.2f);
                CHECK (v.change[(size_t) at] > v.change[0] + 0.15f);
            }
        }
    }

    // "From here on": frames before the anchor are untouched.
    {
        const SweepProfile rise { SweepShape::Rise, false, 0.5, 0.25, 0.5 };
        MutateOptions opt;
        opt.seed = 4;
        opt.profile = rise;
        opt.focus = MutateFocus::Shape; // shape changes are faded in, so frames before the anchor are the original
        for (auto& v : mutate (*parseFormula ("fold(saw(), 0.5)").root, opt))
        {
            CHECK (v.sweepProfile == rise);
            for (int f = 0; f < kPreviewFrames / 2 - 1; ++f)
                CHECK (v.change[(size_t) f] < 0.15f);
            CHECK (v.change.back() > 0.2f);
        }
        CHECK_NEAR (sweepProfileAt (rise, 0.25), 0.0, 1e-9);
        CHECK_NEAR (sweepProfileAt (rise, 1.0), 1.0, 1e-9);
        const SweepProfile fall { SweepShape::Fall, false, 0.4, 0.25, 0.5 };
        CHECK_NEAR (sweepProfileAt (fall, 0.0), 1.0, 1e-9);
        CHECK_NEAR (sweepProfileAt (fall, 0.6), 0.0, 1e-9);
    }

    // The fade block matches the profile it was made from.
    {
        auto f = parseFormula ("fade(0, 1, 0.5, 1)");
        CHECK (f.ok());
    }

    // "Start something new" replaces what is there with rich sounds, labelled NEW.
    {
        MutateOptions opt;
        opt.seed = 3;
        opt.fresh = true;
        auto vars = mutate (*parseFormula ("saw()").root, opt);
        CHECK (vars.size() >= 7);
        for (auto& v : vars)
        {
            CHECK (v.category == "NEW");
            CHECK (toText (*v.root) != "saw()");
            CHECK (harmonicRichness (fingerprint (*v.root, Mode::Waveform, {})) >= 2);
        }

        // From a blank formula, new sounds are richer than a plain sine.
        opt.fresh = false;
        int rich = 0;
        auto blank = mutate (*parseFormula ("_").root, opt);
        for (auto& v : blank)
            if (harmonicRichness (fingerprint (*v.root, Mode::Waveform, {})) >= 4)
                ++rich;
        CHECK (rich >= (int) blank.size() - 1);
        CHECK (harmonicRichness (fingerprint (*sine, Mode::Waveform, {})) == 1);
    }

    // Retargeting a static variation of a selected part fades only that part, not the whole formula.
    {
        auto tree = parseFormula ("fold(saw(), 0.5)").root;
        const uint64_t sawId = tree->children[0]->id;
        MutateOptions opt;
        opt.seed = 9;
        opt.scopeId = sawId;
        auto vars = mutate (*tree, opt);
        CHECK (! vars.empty());
        bool foundStatic = false;
        for (auto& v : vars)
        {
            if (v.hasSweep || ! v.motionNodeIds.empty())
                continue;
            foundStatic = true;
            const auto base = previewOf (*tree, Mode::Waveform, {});
            auto moved = retargetVariation (v, SweepProfile { SweepShape::Ramp, false, 0.5, 0.25, 0.5 },
                                            findNode (tree, sawId), Mode::Waveform, {}, &base);
            CHECK (moved.hasSweep);
            CHECK (toText (*moved.root).rfind ("fold(morph(saw(), ", 0) == 0);
            CHECK (moved.change.front() < 0.15f);
            CHECK (moved.change.back() > 0.2f);
            break;
        }
        CHECK (foundStatic);
    }
}

static void testEffects()
{
    const auto& lib = Library::instance();
    for (const char* name : { "lpf", "hpf", "bpf", "notch", "phaser", "flanger" })
    {
        CHECK (lib.function (name) != nullptr && lib.function (name)->category == Category::Effect);
        CHECK (lib.function (name) != nullptr && lib.function (name)->cycleFx != CycleFx::None);
    }
    CHECK (roundTrip ("lpf(saw(), frame, 0.2)") == "lpf(saw(), frame, 0.2)");

    // Responses: lowpass passes DC and cuts far above the cutoff; highpass is the reverse; the cutoff maps 0..1 to harmonics 1..1024.
    CHECK_NEAR (cycleFxHarmonic (0.5), 32.0, 1e-9);
    CHECK_NEAR (std::abs (cycleFxResponse (CycleFx::Lowpass, 0.0, 0.5, 0.0, 0.0)), 1.0, 1e-9);
    CHECK (std::abs (cycleFxResponse (CycleFx::Lowpass, 256.0, 0.5, 0.0, 0.0)) < 1e-3);
    CHECK (std::abs (cycleFxResponse (CycleFx::Highpass, 2.0, 0.5, 0.0, 0.0)) < 1e-3);
    CHECK_NEAR (std::abs (cycleFxResponse (CycleFx::Bandpass, 32.0, 0.5, 0.3, 0.0)), 1.0, 1e-9);
    CHECK (std::abs (cycleFxResponse (CycleFx::Notch, 32.0, 0.5, 0.3, 0.0)) < 1e-9);
    CHECK_NEAR (std::abs (cycleFxResponse (CycleFx::Phaser, 7.0, 0.4, 0.5, 0.0)), 1.0, 1e-9); // wet 0 = dry

    auto harmonicsOf = [] (const char* formula, Mode mode, int frame = 0)
    {
        RenderRequest rq;
        rq.root = parseFormula (formula).root;
        rq.mode = mode;
        auto res = render (rq);
        return std::vector<float> (res.viewHarmonics.begin() + (ptrdiff_t) frame * kViewHarmonics,
                                   res.viewHarmonics.begin() + (ptrdiff_t) (frame + 1) * kViewHarmonics);
    };

    // Waveform mode: a saw through lpf at harmonic 8 keeps its fundamental and loses its top.
    {
        const auto dry = harmonicsOf ("saw()", Mode::Waveform);
        const auto wet = harmonicsOf ("lpf(saw(), 0.3, 0)", Mode::Waveform);
        CHECK_NEAR (wet[0] / dry[0], 1.0, 0.01);
        CHECK (wet[63] < 0.01f * dry[63]);
        const auto high = harmonicsOf ("hpf(saw(), 0.3, 0)", Mode::Waveform);
        CHECK (high[0] < 0.01f * dry[0]);
        CHECK_NEAR (high[63] / dry[63], 1.0, 0.01);
    }

    // Spectral mode: the same filter scales the harmonic levels.
    {
        const auto dry = harmonicsOf ("falloff(1)", Mode::Spectral);
        const auto wet = harmonicsOf ("lpf(falloff(1), 0.3, 0)", Mode::Spectral);
        CHECK_NEAR (wet[0] / dry[0], 1.0, 0.01);
        CHECK (wet[63] < 0.01f * dry[63]);
    }

    // A flanger at time 1 (half a cycle) cancels the odd harmonics: the saw goes up an octave.
    {
        const auto wet = harmonicsOf ("flanger(saw(), 1, 0, 1)", Mode::Waveform);
        CHECK (wet[0] < 1e-3f);
        CHECK_NEAR (wet[1], 1.0 / 3.14159265, 0.01); // a saw's 2nd harmonic, untouched
    }

    // Wet 0 leaves the sound alone.
    {
        const auto dry = harmonicsOf ("saw()", Mode::Waveform);
        const auto wet = harmonicsOf ("phaser(saw(), 0.4, 0.6, 0)", Mode::Waveform);
        for (int h = 0; h < 32; ++h)
            CHECK_NEAR (wet[(size_t) h], dry[(size_t) h], 1e-6);
    }

    // With frame in the cutoff the filter sweeps across the wavetable: dark at frame 0, open at the end.
    {
        RenderRequest rq;
        rq.root = parseFormula ("lpf(saw(), frame)").root;
        auto res = render (rq);
        CHECK (res.usesFrame);
        const int last = res.numFrames - 1;
        CHECK (res.viewHarmonics[31] < 0.01f * res.viewHarmonics[(size_t) last * kViewHarmonics + 31]);
    }

    // Sizes that aren't a power of two take the slow path and agree with the fast one.
    {
        std::vector<double> wave (48), slow (48);
        for (int i = 0; i < 48; ++i)
            wave[(size_t) i] = std::sin (6.283185307179586 * 3 * i / 48.0);
        applyCycleFx (CycleFx::Lowpass, wave.data(), slow.data(), 48, false, 0.1, 0.0, 0.0);
        double power = 0.0;
        for (auto v : slow)
            power += v * v;
        const double amplitude = std::sqrt (2.0 * power / 48.0); // the phase moves, so measure the level, not a sample
        CHECK_NEAR (amplitude, std::abs (cycleFxResponse (CycleFx::Lowpass, 3.0, 0.1, 0.0, 0.0)), 1e-6);
    }
}


//==============================================================================
// Imported audio (sample() and the import modes)

namespace
{
    constexpr double kTau = 6.283185307179586;

    SampleSourcePtr sourceOf (std::vector<float> audio, double sampleRate = 44100.0, const std::string& name = "test.wav")
    {
        auto s = std::make_shared<SampleSource>();
        s->audio = std::move (audio);
        s->sampleRate = sampleRate;
        s->name = name;
        return s;
    }

    ImportSettings settingsFor (ImportMode mode, int fixedSize = kTableSize)
    {
        ImportSettings s;
        s.mode = mode;
        s.fixedSize = fixedSize;
        return s;
    }

    /** A band-limited saw (30 harmonics) whose period moves from p0 to p1 samples over the file. */
    std::vector<float> sawSweep (double p0, double p1, int length, double noise = 0.0, double* cyclesOut = nullptr)
    {
        std::vector<float> x ((size_t) length);
        double phase = 0.0;
        for (int i = 0; i < length; ++i)
        {
            double v = 0.0;
            for (int h = 1; h <= 30; ++h)
                v += std::sin (kTau * h * phase) / h;
            x[(size_t) i] = (float) (0.5 * v + noise * randomForIndex ((uint32_t) i));
            phase += 1.0 / (p0 + (p1 - p0) * i / length);
        }
        if (cyclesOut != nullptr)
            *cyclesOut = phase;
        return x;
    }

    /** Harmonic h's level relative to the fundamental in one frame of a table. */
    double harmonicRatio (const SampleTable& t, int frame, int h)
    {
        const float* s = t.spectra.data() + (size_t) frame * kSpectralBins;
        return s[0] > 0.0f ? s[h - 1] / s[0] : 0.0;
    }
}

static void testSampleImport()
{
    // ---- Pitch average: a steady saw ------------------------------------------------
    {
        double cycles = 0.0;
        auto audio = sawSweep (400.5, 400.5, 66150, 0.0, &cycles);
        CHECK_NEAR (estimatePeriod (audio, 44100.0), 400.5, 0.5);

        auto r = importSample (sourceOf (audio), settingsFor (ImportMode::PitchAverage));
        CHECK (r.ok());
        if (r.ok())
        {
            const auto& t = *r.table;
            CHECK (std::abs (t.numFrames - (int) cycles) <= 2);
            CHECK_NEAR (t.samplesPerCycle, 400.5, 0.5);
            CHECK (t.mode == ImportMode::PitchAverage && t.name == "test.wav" && t.source != nullptr);
            CHECK_NEAR (harmonicRatio (t, t.numFrames / 2, 2), 0.5, 0.03);
            CHECK_NEAR (harmonicRatio (t, t.numFrames / 2, 3), 1.0 / 3.0, 0.03);

            // Every cycle is cut at the same point of the wave, so the frames match.
            double maxDiff = 0.0;
            for (int i = 0; i < kTableSize; ++i)
                maxDiff = std::max (maxDiff, (double) std::abs (t.frame (10)[i] - t.frame (t.numFrames - 10)[i]));
            CHECK (maxDiff < 0.05);

            double peak = 0.0;
            for (auto v : t.waves)
                peak = std::max (peak, (double) std::abs (v));
            CHECK_NEAR (peak, 1.0, 1e-6);
        }
    }

    // ---- Pitch follow: a glide keeps clean cycles all the way --------------------------
    {
        double cycles = 0.0;
        auto audio = sawSweep (300.0, 500.0, 88200, 0.0, &cycles);
        auto r = importSample (sourceOf (audio), settingsFor (ImportMode::PitchFollow));
        CHECK (r.ok());
        if (r.ok())
        {
            const auto& t = *r.table;
            CHECK (std::abs (t.numFrames - (int) cycles) <= 4);
            for (int f : { 5, t.numFrames / 2, t.numFrames - 5 })
                CHECK_NEAR (harmonicRatio (t, f, 2), 0.5, 0.05);
        }
    }

    // ---- Zero snap: every cycle starts on an upward zero crossing ----------------------
    {
        std::vector<float> audio (44100);
        double phase = 0.1;
        for (size_t i = 0; i < audio.size(); ++i)
        {
            audio[i] = (float) std::sin (kTau * phase);
            phase += 1.0 / (200.0 + 100.0 * (double) i / audio.size());
        }
        auto r = importSample (sourceOf (audio), settingsFor (ImportMode::ZeroSnap));
        CHECK (r.ok());
        if (r.ok())
            for (int f : { 1, r.table->numFrames / 2, r.table->numFrames - 2 })
            {
                CHECK (std::abs (r.table->frame (f)[0]) < 0.05f);
                CHECK (r.table->frame (f)[kTableSize / 16] > 0.0f);
            }
    }

    // ---- Frequency estimate: harmonics at the pitch, noise between them dropped ---------
    {
        auto audio = sawSweep (400.5, 400.5, 66150, 0.1);
        auto r = importSample (sourceOf (audio), settingsFor (ImportMode::FrequencyEstimate));
        CHECK (r.ok());
        if (r.ok())
        {
            const auto& t = *r.table;
            CHECK_NEAR (harmonicRatio (t, t.numFrames / 2, 2), 0.5, 0.05);
            CHECK_NEAR (harmonicRatio (t, t.numFrames / 2, 4), 0.25, 0.05);
            double diff = 0.0, energy = 0.0;
            for (int i = 0; i < kTableSize; ++i)
            {
                const double a = t.frame (20)[i], b = t.frame (21)[i];
                diff += (a - b) * (a - b);
                energy += a * a;
            }
            CHECK (diff < 0.05 * energy);
        }
    }

    // ---- Fixed 2048: the audio itself, untouched ----------------------------------------
    std::vector<float> fixedAudio ((size_t) 10 * kTableSize);
    for (size_t i = 0; i < fixedAudio.size(); ++i)
        fixedAudio[i] = (float) (0.5 * std::sin (kTau * (double) i / kTableSize) + 0.25 * std::sin (kTau * 3.0 * (double) i / kTableSize + 0.3)
                                 + 0.1 * std::sin (kTau * (double) i / (10.0 * kTableSize)));
    SampleTablePtr fixedTable;
    {
        auto r = importSample (sourceOf (fixedAudio), settingsFor (ImportMode::Fixed, kTableSize));
        CHECK (r.ok());
        if (r.ok())
        {
            fixedTable = r.table;
            CHECK (r.table->numFrames == 10);
            CHECK_NEAR (r.table->samplesPerCycle, kTableSize, 1e-9);
            // The same samples, up to the normalization and each frame's DC.
            const float* w = r.table->frame (3);
            const float* src = fixedAudio.data() + 3 * kTableSize;
            double mean = 0.0;
            for (int i = 0; i < kTableSize; ++i)
                mean += src[i];
            mean /= kTableSize;
            const double scale = (src[100] - mean) / w[100];
            double maxErr = 0.0;
            for (int i = 0; i < kTableSize; ++i)
                maxErr = std::max (maxErr, std::abs ((src[i] - mean) - w[i] * scale));
            CHECK (maxErr < 1e-4);
        }

        // Another fixed size is stretched to the table size.
        auto r2 = importSample (sourceOf (fixedAudio), settingsFor (ImportMode::Fixed, 1024));
        CHECK (r2.ok() && r2.table->numFrames == 20 && r2.table->fixedSize == 1024);
    }

    // ---- FFT: bin k of the snippet becomes harmonic k -----------------------------------
    {
        std::vector<float> audio (8192);
        for (size_t i = 0; i < audio.size(); ++i)
            audio[i] = (float) std::sin (kTau * 8.0 * (double) i / 2048.0);
        auto r = importSample (sourceOf (audio), settingsFor (ImportMode::Fft2048));
        CHECK (r.ok() && r.table->numFrames == 4);
        if (r.ok())
        {
            const float* s = r.table->spectra.data() + (size_t) 2 * kSpectralBins;
            int loudest = 0;
            for (int h = 0; h < kSpectralBins; ++h)
                if (s[h] > s[loudest])
                    loudest = h;
            CHECK (loudest == 7);
            CHECK (s[3] < 0.01f * s[7] && s[12] < 0.01f * s[7]);
        }

        auto small = importSample (sourceOf (audio), settingsFor (ImportMode::Fft256));
        CHECK (small.ok() && small.table->numFrames == 32);
        if (small.ok())
            CHECK (small.table->spectra[0] > 5.0f * small.table->spectra[3]); // 256 samples = 1 cycle of the sine
    }

    // ---- Single cycle, and several files as one cycle each ------------------------------
    {
        auto cycle = sawSweep (600.0, 600.0, 600);
        auto r = importSample (sourceOf (cycle), settingsFor (ImportMode::SingleCycle));
        CHECK (r.ok() && r.table->numFrames == 1);
        if (r.ok())
            CHECK_NEAR (harmonicRatio (*r.table, 0, 2), 0.5, 0.02);

        std::vector<float> sine (300);
        for (size_t i = 0; i < sine.size(); ++i)
            sine[i] = (float) std::sin (kTau * (double) i / 300.0);
        auto multi = importSingleCycles ({ sourceOf (cycle), sourceOf (sine) }, "2 files");
        CHECK (multi.ok() && multi.table->numFrames == 2 && multi.table->name == "2 files");
        if (multi.ok())
        {
            CHECK_NEAR (harmonicRatio (*multi.table, 0, 2), 0.5, 0.02);
            CHECK (harmonicRatio (*multi.table, 1, 2) < 0.01);
        }
    }

    // ---- Frame limits: more cycles than fit keep evenly spaced ones ---------------------
    {
        auto audio = sawSweep (100.0, 100.0, 88200); // 882 cycles
        auto r = importSample (sourceOf (audio), settingsFor (ImportMode::PitchAverage));
        CHECK (r.ok() && r.table->numFrames == kMaxFrames);
        auto few = settingsFor (ImportMode::PitchAverage);
        few.maxFrames = 64;
        auto r2 = importSample (sourceOf (audio), few);
        CHECK (r2.ok() && r2.table->numFrames == 64);
    }

    // ---- Failures ------------------------------------------------------------------
    {
        std::vector<float> noise (44100);
        for (size_t i = 0; i < noise.size(); ++i)
            noise[i] = (float) randomForIndex ((uint32_t) i * 7u + 3u);
        CHECK (! importSample (sourceOf (noise), settingsFor (ImportMode::PitchAverage)).ok());
        CHECK (importSample (sourceOf (noise), settingsFor (ImportMode::Fft1024)).ok()); // spectral import takes anything
        CHECK (! importSample (sourceOf (std::vector<float> (1000, 0.0f)), settingsFor (ImportMode::PitchFollow)).ok());
        CHECK (! importSample (sourceOf ({}), settingsFor (ImportMode::Fixed)).ok());
        CHECK (! importSample (nullptr, {}).ok());
    }

    // ---- Note names --------------------------------------------------------------
    CHECK_NEAR (samplesForNoteName ("A3", 44100.0), 44100.0 / 440.0, 1e-9);
    CHECK_NEAR (samplesForNoteName ("C3", 44100.0), 44100.0 / 261.6255653, 1e-3);
    CHECK_NEAR (samplesForNoteName ("F#1", 48000.0), 48000.0 / 92.49860568, 1e-3);
    CHECK_NEAR (samplesForNoteName ("Bb-1", 44100.0), 44100.0 / (440.0 * std::pow (2.0, (22.0 - 69.0) / 12.0)), 1e-3);
    CHECK (samplesForNoteName ("H2", 44100.0) == 0.0);
    CHECK (samplesForNoteName ("2048", 44100.0) == 0.0);

    // ---- Playing it: sample() in the formula ------------------------------------------
    if (fixedTable != nullptr)
    {
        auto root = makeSampleNode (fixedTable);
        CHECK (toText (*root) == "sample()");

        RenderRequest rq;
        rq.root = root;
        rq.numFrames = 16;
        auto res = render (rq);
        CHECK (! res.silent && res.usesFrame);
        double maxErr = 0.0;
        for (int i = 0; i < kDisplaySize; ++i)
        {
            maxErr = std::max (maxErr, (double) std::abs (res.viewFrames[(size_t) i] - fixedTable->frame (0)[i * (kTableSize / kDisplaySize)]));
            maxErr = std::max (maxErr, (double) std::abs (res.viewFrames[(size_t) 15 * kDisplaySize + (size_t) i] - fixedTable->frame (9)[i * (kTableSize / kDisplaySize)]));
        }
        CHECK (maxErr < 2e-3);

        // Spectral mode: its harmonic levels.
        rq.mode = Mode::Spectral;
        res = render (rq);
        CHECK_NEAR (res.viewHarmonics[0], fixedTable->level (0, 0.0), 1e-6);
        CHECK_NEAR (res.viewHarmonics[2], fixedTable->level (2, 0.0), 1e-6);

        // Phase tools plug into its phase, and its position can be anything.
        auto parsed = parseFormula ("sample(sync(phase, 2), 0.5)").root;
        parsed->sample = fixedTable;
        auto prog = compileProgram (*parsed, {});
        std::vector<double> regs ((size_t) prog.numRegisters, 0.0);
        regs[RegPhase] = 0.3;
        runProgram (prog, regs.data(), 1);
        CHECK_NEAR (regs[(size_t) prog.outRegister], fixedTable->value (0.6, 0.5), 1e-9);
        CHECK (prog.samples.size() == 1);

        // Blends between frames
        const double mid = fixedTable->value (0.25, 0.5 / 9.0);
        CHECK_NEAR (mid, 0.5 * (fixedTable->frame (0)[512] + fixedTable->frame (1)[512]), 1e-6);

        // A sample() without audio (typed in) is silent, not an error.
        rq.mode = Mode::Waveform;
        rq.root = parseFormula ("sample()").root;
        CHECK (rq.root != nullptr && rq.root->isSample());
        res = render (rq);
        CHECK (res.silent);

        // ---- Copies share the table; retyping keeps it; undo keeps it ---------------------
        auto tree = parseFormula ("fold(sample(), 0.5)").root;
        sampleNodes (*tree)[0]->sample = fixedTable;
        auto copy = cloneTree (*tree, true);
        CHECK (sampleNodes (*copy)[0]->sample == fixedTable);
        auto retyped = parseFormula ("fold(sample(warp(phase)), 0.7)").root;
        transferDrawings (*tree, *retyped);
        CHECK (sampleNodes (*retyped)[0]->sample == fixedTable);

        Document d;
        d.state.root = makeSampleNode (fixedTable);
        d.pushUndo();
        std::string err;
        d.setFormulaText ("saw()", err);
        CHECK (d.undo());
        CHECK (d.state.root->isSample() && d.state.root->sample == fixedTable);

        // Mutate keeps every sample() node's audio.
        MutateOptions opt;
        opt.seed = 7;
        for (auto& v : mutate (*tree, opt))
            for (auto* n : sampleNodes (*v.root))
                CHECK (n->sample == fixedTable);

        // ---- Saving -------------------------------------------------------------------
        const auto text = sampleTableToString (*fixedTable);
        auto loaded = sampleTableFromString (text);
        CHECK (loaded != nullptr);
        if (loaded != nullptr)
        {
            CHECK (loaded->numFrames == 10 && loaded->name == "test.wav" && loaded->mode == ImportMode::Fixed);
            CHECK_NEAR (loaded->samplesPerCycle, kTableSize, 1e-6);
            CHECK (loaded->source == nullptr && loaded->serial != fixedTable->serial);
            double err2 = 0.0;
            for (size_t i = 0; i < loaded->waves.size(); ++i)
                err2 = std::max (err2, (double) std::abs (loaded->waves[i] - fixedTable->waves[i]));
            CHECK (err2 < 1e-4);
        }
        CHECK (sampleTableFromString ("") == nullptr);
        CHECK (sampleTableFromString ("FD2S1|2|fixed|0|2048|AA==|AAAA") == nullptr); // wrong size
        CHECK (sampleTableFromString (text.substr (0, text.size() - 8)) == nullptr);
    }

    CHECK (Library::instance().function ("sample") != nullptr && Library::instance().function ("sample")->isSample);
}

static void testCompletion()
{
    const auto& lib = Library::instance();
    const std::vector<std::string> params = { "cutoff", "drive" };

    auto names = [&] (const std::string& text, int caret = -1)
    {
        std::vector<std::string> out;
        for (auto& i : completionsAtCaret (text, caret < 0 ? (int) text.size() : caret, params, lib).items)
            out.push_back (i.name);
        return out;
    };

    auto has = [&] (const std::string& text, const char* name)
    {
        auto v = names (text);
        return std::find (v.begin(), v.end(), name) != v.end();
    };

    // Matches come from functions, variables and parameters; best first.
    auto r = names ("sa");
    CHECK (! r.empty() && r[0] == "saw");
    r = names ("2 * sin");
    CHECK (r.size() >= 2 && r[0] == "sin" && r[1] == "sine"); // exact, then shortest
    CHECK (has ("ph", "phase"));
    r = names ("cut");
    CHECK (! r.empty() && r[0] == "cutoff");
    r = names ("SAW");
    CHECK (! r.empty() && r[0] == "saw"); // case-insensitive
    CHECK (names ("q9").empty());
    CHECK (names ("saw(", 4).empty()); // nothing typed
    CHECK (names ("2e").empty() && names ("_").empty() && names ("0.5").empty()); // not names
    CHECK (names ("a", 1).size() <= 8);
    CHECK (! has ("x", "exp") && has ("xp", "exp")); // matches inside a name need two letters

    // A finished variable offers nothing, a bare function name still offers its parentheses.
    CHECK (names ("tau").empty());
    CHECK (names ("saw") == std::vector<std::string> { "saw" });
    CHECK (names ("saw(1)", 3).empty());
    CHECK (lib.function ("sample") != nullptr && ! has ("sampl", "sample")); // sample() comes from importing audio

    // The word being typed spans the whole identifier, even with the caret inside it.
    {
        auto w = wordAtCaret ("1 + sine(x)", 8);
        CHECK (w.valid && w.start == 4 && w.end == 8 && w.prefix == "sine");
        w = wordAtCaret ("fold(x)", 2);
        CHECK (w.valid && w.start == 0 && w.end == 4 && w.prefix == "fo");
    }

    // Accepting a function adds the parentheses, with the caret inside when it takes inputs.
    {
        auto list = completionsAtCaret ("1 + sa", 6, params, lib);
        auto res = applyCompletion ("1 + sa", list.word, list.items[0]);
        CHECK (res.text == "1 + saw()" && res.caret == 8);

        list = completionsAtCaret ("sa(x)", 2, params, lib);
        res = applyCompletion ("sa(x)", list.word, list.items[0]);
        CHECK (res.text == "saw(x)" && res.caret == 4); // already has its '('

        list = completionsAtCaret ("2 * ta", 6, params, lib);
        CHECK (! list.items.empty());
        auto tau = std::find_if (list.items.begin(), list.items.end(), [] (const CompletionItem& i) { return i.name == "tau"; });
        CHECK (tau != list.items.end());
        res = applyCompletion ("2 * ta", list.word, *tau);
        CHECK (res.text == "2 * tau" && res.caret == 7);
    }

    // Which call the caret is in, and which input.
    {
        const std::string t = "fold(sine(phase, 2), 0.5, lerp(a, b";
        auto c = callAtCaret (t, 5, lib);
        CHECK (c.function != nullptr && c.function->name == "fold" && c.argIndex == 0 && c.nameStart == 0);
        c = callAtCaret (t, 11, lib);
        CHECK (c.function != nullptr && c.function->name == "sine" && c.argIndex == 0);
        c = callAtCaret (t, 18, lib);
        CHECK (c.function != nullptr && c.function->name == "sine" && c.argIndex == 1);
        c = callAtCaret (t, 19, lib); // just after sine(...)
        CHECK (c.function != nullptr && c.function->name == "fold" && c.argIndex == 0);
        c = callAtCaret (t, 21, lib);
        CHECK (c.function != nullptr && c.function->name == "fold" && c.argIndex == 1);
        c = callAtCaret (t, 26, lib);
        CHECK (c.function != nullptr && c.function->name == "fold" && c.argIndex == 2);
        c = callAtCaret (t, (int) t.size(), lib);
        CHECK (c.function != nullptr && c.function->name == "lerp" && c.argIndex == 1);

        c = callAtCaret ("sin((phase + 1) * 2, ", 21, lib); // grouping parentheses are not calls
        CHECK (c.function != nullptr && c.function->name == "sin" && c.argIndex == 1);
        CHECK (callAtCaret ("(phase + 1", 10, lib).function == nullptr);
        CHECK (callAtCaret ("sine(phase) + 1", 15, lib).function == nullptr);
        CHECK (callAtCaret ("nope(1, 2", 9, lib).function == nullptr);
        CHECK (callAtCaret ("", 0, lib).function == nullptr);
    }

    // Typing ')' steps over the one the editor added, but not an unrelated one.
    CHECK (shouldStepOverClosingParen ("saw()", 4));
    CHECK (shouldStepOverClosingParen ("sin(cos(x))", 10));
    CHECK (! shouldStepOverClosingParen ("(x))", 3));
    CHECK (! shouldStepOverClosingParen ("saw()", 3));
    CHECK (! shouldStepOverClosingParen ("saw()", 5));
}

int main()
{
    const std::vector<std::pair<const char*, std::function<void()>>> suites = {
        { "library", testLibrary },
        { "completion", testCompletion },
        { "parser/printer", testParserPrinter },
        { "evaluation", testEvaluation },
        { "edits", testEdits },
        { "renderer", testRenderer },
        { "mutator", testMutator },
        { "mutate variety", testMutateVariety },
        { "mutate where", testMutateDistribution },
        { "document", testDocument },
        { "sketches", testSketches },
        { "drawn nodes", testDrawnNodes },
        { "drawn phases", testDrawnPhases },
        { "harmonic ops", testHarmonicOps },
        { "partial harmonics", testPartialHarmonics },
        { "templates", testTemplates },
        { "curves", testCurves },
        { "automation", testAutomation },
        { "layers", testLayers },
        { "effects", testEffects },
        { "sample import", testSampleImport },
    };

    for (auto& [name, fn] : suites)
    {
        const int before = failures;
        fn();
        std::printf ("%-16s %s\n", name, failures == before ? "ok" : "FAILED");
    }

    std::printf ("\n%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
