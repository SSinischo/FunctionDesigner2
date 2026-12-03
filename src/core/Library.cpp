#include "Library.h"

#include "Parser.h"
#include "Printer.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <stdexcept>

namespace fd2
{

const char* categoryName (Category c)
{
    switch (c)
    {
        case Category::Operator:   return "Operators";
        case Category::Math:       return "Functions";
        case Category::Logic:      return "Logic";
        case Category::Oscillator: return "Oscillators";
        case Category::Shaper:     return "Shapers";
        case Category::Combiner:   return "Combine";
        case Category::Motion:     return "Motion";
        case Category::Phase:      return "Phase";
        case Category::Spectral:   return "Spectral";
        case Category::Layer:      return "Layers";
        case Category::Effect:     return "Effects";
        case Category::Variable:   return "Variables";
        case Category::Constant:   return "Constants";
    }
    return "";
}

bool isSoundCategory (Category c)
{
    return c == Category::Oscillator || c == Category::Shaper || c == Category::Combiner
        || c == Category::Motion || c == Category::Phase || c == Category::Spectral || c == Category::Layer
        || c == Category::Effect;
}

bool isValidIdentifier (const std::string& s)
{
    if (s.empty() || s == "_")
        return false;

    if (! (std::isalpha ((unsigned char) s[0]) || s[0] == '_'))
        return false;

    return std::all_of (s.begin(), s.end(), [] (char ch) { return std::isalnum ((unsigned char) ch) || ch == '_'; });
}

std::string FunctionDef::signature() const
{
    std::string s = name + "(";

    for (size_t i = 0; i < args.size(); ++i)
    {
        if (i > 0)
            s += ", ";
        s += args[i].name;
    }

    return s + ")";
}

//==============================================================================
namespace
{
    uint32_t hash32 (uint32_t x)
    {
        x ^= x >> 16; x *= 0x7feb352du;
        x ^= x >> 15; x *= 0x846ca68bu;
        x ^= x >> 16;
        return x;
    }

    double fSin (double x)   { return std::sin (x); }
    double fCos (double x)   { return std::cos (x); }
    double fTan (double x)   { return std::tan (x); }
    double fAsin (double x)  { return std::asin (std::clamp (x, -1.0, 1.0)); }
    double fAcos (double x)  { return std::acos (std::clamp (x, -1.0, 1.0)); }
    double fAtan (double x)  { return std::atan (x); }
    double fSinh (double x)  { return std::sinh (x); }
    double fCosh (double x)  { return std::cosh (x); }
    double fTanh (double x)  { return std::tanh (x); }
    double fAbs (double x)   { return std::abs (x); }
    double fSign (double x)  { return x > 0.0 ? 1.0 : (x < 0.0 ? -1.0 : 0.0); }
    double fFloor (double x) { return std::floor (x); }
    double fCeil (double x)  { return std::ceil (x); }
    double fRound (double x) { return std::round (x); }
    double fFrac (double x)  { return x - std::floor (x); }
    double fSqrt (double x)  { return x >= 0.0 ? std::sqrt (x) : 0.0; }
    double fExp (double x)   { return std::exp (std::min (x, 700.0)); }
    double fLn (double x)    { return x > 0.0 ? std::log (x) : 0.0; }
    double fLog2 (double x)  { return x > 0.0 ? std::log2 (x) : 0.0; }
    double fLog10 (double x) { return x > 0.0 ? std::log10 (x) : 0.0; }
    double fOdd (double x)   { return (std::llround (x) % 2 != 0) ? 1.0 : 0.0; }
    double fEven (double x)  { return (std::llround (x) % 2 == 0) ? 1.0 : 0.0; }

    double fNoise (double x)
    {
        auto cell = (int64_t) std::floor (x);
        return hash32 ((uint32_t) cell * 2654435761u + 0x9e3779b9u) / 4294967295.0 * 2.0 - 1.0;
    }

    double fPow (double a, double b)   { return std::pow (a, b); }
    double fMin (double a, double b)   { return std::min (a, b); }
    double fMax (double a, double b)   { return std::max (a, b); }
    double fAtan2 (double y, double x) { return std::atan2 (y, x); }

    double fClamp (double x, double lo, double hi)
    {
        if (lo > hi)
            std::swap (lo, hi);
        return std::min (std::max (x, lo), hi);
    }

    double fLerp (double a, double b, double t) { return a + (b - a) * t; }

    double fSmoothstep (double e0, double e1, double x)
    {
        if (e0 == e1)
            return x < e0 ? 0.0 : 1.0;

        auto t = std::clamp ((x - e0) / (e1 - e0), 0.0, 1.0);
        return t * t * (3.0 - 2.0 * t);
    }

    ArgSpec arg (std::string name, std::string def, std::string desc = {})
    {
        return { std::move (name), std::move (def), std::move (desc), nullptr };
    }

    FunctionDef native1 (std::string name, Fn1 fn, std::string def, std::string desc, Category cat = Category::Math)
    {
        FunctionDef f;
        f.name = std::move (name);
        f.category = cat;
        f.args = { arg ("x", std::move (def)) };
        f.description = std::move (desc);
        f.fn1 = fn;
        return f;
    }

    FunctionDef native2 (std::string name, Fn2 fn, std::vector<ArgSpec> args, std::string desc, Category cat = Category::Math)
    {
        FunctionDef f;
        f.name = std::move (name);
        f.category = cat;
        f.args = std::move (args);
        f.description = std::move (desc);
        f.fn2 = fn;
        return f;
    }

    FunctionDef native3 (std::string name, Fn3 fn, std::vector<ArgSpec> args, std::string desc, Category cat = Category::Math)
    {
        FunctionDef f;
        f.name = std::move (name);
        f.category = cat;
        f.args = std::move (args);
        f.description = std::move (desc);
        f.fn3 = fn;
        return f;
    }

    FunctionDef block (std::string name, Category cat, std::vector<ArgSpec> args, std::string body, std::string desc)
    {
        FunctionDef f;
        f.name = std::move (name);
        f.category = cat;
        f.args = std::move (args);
        f.body = std::move (body);
        f.description = std::move (desc);
        return f;
    }

    OperatorDef op (std::string symbol, std::string display, std::string label, int arity, int precedence,
                    bool rightAssoc, std::vector<ArgSpec> args, std::string desc, Category cat = Category::Operator)
    {
        OperatorDef o;
        o.symbol = std::move (symbol);
        o.display = std::move (display);
        o.label = std::move (label);
        o.arity = arity;
        o.precedence = precedence;
        o.rightAssoc = rightAssoc;
        o.args = std::move (args);
        o.description = std::move (desc);
        o.category = cat;
        return o;
    }
} // namespace

//==============================================================================
Library::Library()
{
    const std::string trigDefault = "tau * phase";

    // ---- Sound blocks: oscillators ------------------------------------------------
    functionList.push_back (block ("sine", Category::Oscillator,
        { arg ("phase", "phase", "Where in the cycle to read the wave (0 to 1)."),
          arg ("cycles", "1", "How many times the wave repeats per cycle. 2 = one octave up, 3 = an octave and a fifth.") },
        "sin(tau * phase * cycles)",
        "The purest tone: a single harmonic, no buzz. Cycles repeats the wave, which moves it up to a higher harmonic."));

    functionList.push_back (block ("saw", Category::Oscillator,
        { arg ("phase", "phase", "Where in the cycle to read the wave (0 to 1)."),
          arg ("cycles", "1", "How many times the wave repeats per cycle.") },
        "2 * frac(phase * cycles) - 1",
        "Bright and buzzy: a ramp that contains every harmonic. The classic synth lead and bass sound."));

    functionList.push_back (block ("square", Category::Oscillator,
        { arg ("phase", "phase", "Where in the cycle to read the wave (0 to 1)."),
          arg ("cycles", "1", "How many times the wave repeats per cycle."),
          arg ("width", "0.5", "How much of the cycle is 'up'. 0.5 is hollow; small or large values sound thin and nasal.") },
        "if(frac(phase * cycles) < width, 1, -1)",
        "Hollow and reedy: at width 0.5 it has only odd harmonics. Moving the width (pulse width) makes it thinner and more nasal."));

    functionList.push_back (block ("triangle", Category::Oscillator,
        { arg ("phase", "phase", "Where in the cycle to read the wave (0 to 1)."),
          arg ("cycles", "1", "How many times the wave repeats per cycle.") },
        "1 - 4 * abs(frac(phase * cycles + 0.25) - 0.5)",
        "Soft and flute-like: odd harmonics that fade away quickly. Between a sine and a square."));

    functionList.push_back (block ("steps", Category::Oscillator,
        { arg ("phase", "phase", "Where in the cycle to read the wave (0 to 1)."),
          arg ("count", "16", "How many random steps per cycle. More steps = brighter, noisier.") },
        "noise(phase * count)",
        "Random stepped wave: a fixed pattern of random levels. Gritty and noisy, great for texture."));

    {
        // Made by importing audio (drag a file onto the window); each sample() node holds its own wavetable.
        FunctionDef s;
        s.name = "sample";
        s.category = Category::Oscillator;
        s.args = { arg ("phase", "phase", "Where in the cycle to read the imported wave (0 to 1). Plug phase tools in here."),
                   arg ("position", "frame", "Where in the imported wavetable to read: 0 = its first frame, 1 = its last.") };
        s.description = "Imported audio as a wavetable: one cycle per frame, blended between frames. Waveform mode plays the "
                        "wave; spectral mode gives its harmonic levels.";
        s.isSample = true;
        functionList.push_back (std::move (s));
    }

    // ---- Sound blocks: shapers ----------------------------------------------------
    functionList.push_back (block ("fold", Category::Shaper,
        { arg ("input", "sine()", "The wave to fold."),
          arg ("amount", "0.5", "How hard to fold (0 to 1). More folding = brighter, more metallic.") },
        "sin(input * (1 + amount * 7) * pi / 2)",
        "Wavefolder: as the wave gets louder it folds back on itself, adding bright, metallic harmonics."));

    functionList.push_back (block ("softclip", Category::Shaper,
        { arg ("input", "sine()", "The wave to saturate."),
          arg ("drive", "0.5", "How hard to push it (0 to 1).") },
        "tanh(input * (1 + drive * 9))",
        "Warm saturation: rounds off the peaks. More drive pushes it toward a square, adding odd harmonics."));

    functionList.push_back (block ("clip", Category::Shaper,
        { arg ("input", "sine()", "The wave to clip."),
          arg ("drive", "0.5", "How hard to push it into the limits (0 to 1).") },
        "clamp(input * (1 + drive * 9), -1, 1)",
        "Hard clipping: chops the peaks flat. Harsher and buzzier than softclip."));

    functionList.push_back (block ("bend", Category::Shaper,
        { arg ("input", "sine()", "The wave to bend."),
          arg ("amount", "0.5", "0.5 leaves it alone; lower makes it thin and peaky, higher makes it fat and boxy.") },
        "sign(input) * abs(input) ^ (4 ^ (1 - 2 * amount))",
        "Bends the wave's curve without changing where it crosses zero. Thin and nasal one way, fat and square-ish the other."));

    functionList.push_back (block ("crush", Category::Shaper,
        { arg ("input", "sine()", "The wave to crush."),
          arg ("bits", "4", "How many bits of detail to keep. Fewer bits = more lo-fi grit.") },
        "round(input * 2 ^ bits) / 2 ^ bits",
        "Bitcrusher: snaps the wave to a few levels, like an old sampler. Adds digital fizz."));

    functionList.push_back (block ("rectify", Category::Shaper,
        { arg ("input", "sine()", "The wave to rectify.") },
        "abs(input) * 2 - 1",
        "Flips the bottom half of the wave up. Adds even harmonics and often sounds an octave higher."));

    // ---- Sound blocks: combiners --------------------------------------------------
    functionList.push_back (block ("mix", Category::Combiner,
        { arg ("a", "sine()", "The first wave."),
          arg ("b", "saw()", "The second wave."),
          arg ("amount", "0.5", "0 = only A, 1 = only B, in between blends them.") },
        "a + (b - a) * amount",
        "Blends two waves together."));

    functionList.push_back (block ("ring", Category::Combiner,
        { arg ("a", "sine()", "The first wave."),
          arg ("b", "sine(phase, 3)", "The second wave.") },
        "a * b",
        "Ring modulation: multiplies two waves. Creates new, often bell-like or metallic tones."));

    functionList.push_back (block ("morph", Category::Combiner,
        { arg ("a", "sine()", "The wave at frame 0."),
          arg ("b", "saw()", "The wave at frame 1.") },
        "a + (b - a) * frame",
        "Morphs from A to B across the wavetable. Move the frame position (or modulate it) to hear the change."));

    // ---- Sound blocks: motion -----------------------------------------------------
    functionList.push_back (block ("sweep", Category::Motion,
        { arg ("from", "0", "The value at frame 0."),
          arg ("to", "1", "The value at frame 1."),
          arg ("skew", "0.5", "0.5 is linear; lower surges early, higher surges late.") },
        "from + (to - from) * frame ^ (4 ^ (2 * skew - 1))",
        "A value that moves from 'from' to 'to' across the wavetable. Plug it into any input to make the sound evolve."));

    functionList.push_back (block ("peak", Category::Motion,
        { arg ("base", "0", "The value at the edges of the wavetable."),
          arg ("apex", "1", "The value at the peak."),
          arg ("center", "0.5", "Where the peak sits across the wavetable (0 = start, 0.5 = middle, 1 = end)."),
          arg ("width", "0.25", "How broad the peak is. Smaller = sharper focus, larger = wider arch.") },
        "base + (apex - base) * exp(-((frame - center) / max(abs(width), 0.01)) ^ 2)",
        "A value that rises from 'base' to 'apex' around 'center' and returns across the wavetable. Swap base and apex for a dip."));

    functionList.push_back (block ("fade", Category::Motion,
        { arg ("from", "0", "The value before 'start'."),
          arg ("to", "1", "The value after 'end'."),
          arg ("start", "0.5", "Where the change begins across the wavetable (0 = first frame, 1 = last)."),
          arg ("end", "1", "Where the change is complete.") },
        "from + (to - from) * clamp((frame - start) / max(end - start, 0.001), 0, 1)",
        "A value that holds at 'from', moves to 'to' between 'start' and 'end', then holds. Use it to change only part of the wavetable."));

    functionList.push_back (block ("wobble", Category::Motion,
        { arg ("center", "0.5", "The middle value."),
          arg ("depth", "0.25", "How far it moves up and down."),
          arg ("speed", "2", "How many wobbles across the wavetable.") },
        "center + depth * sin(tau * frame * speed)",
        "A value that swings up and down across the wavetable."));

    // ---- Sound blocks: phase tools ------------------------------------------------
    functionList.push_back (block ("fm", Category::Phase,
        { arg ("phase", "phase", "The phase to bend."),
          arg ("mod", "sine()", "The wave that pushes the phase around."),
          arg ("amount", "0.2", "How strongly to push it.") },
        "phase + amount * mod",
        "Phase modulation (FM): another wave speeds up and slows down the cycle. Plug into an oscillator's phase for FM tones."));

    functionList.push_back (block ("sync", Category::Phase,
        { arg ("phase", "phase", "The phase to restart."),
          arg ("ratio", "2", "How many times to restart per cycle. Sweep it for the classic sync sound.") },
        "frac(phase * ratio)",
        "Hard sync: restarts the wave several times per cycle, cutting it off mid-way. Plug into an oscillator's phase."));

    functionList.push_back (block ("quantize", Category::Phase,
        { arg ("phase", "phase", "The phase to step."),
          arg ("count", "16", "How many steps per cycle.") },
        "floor(phase * count) / count",
        "Plays the wave in coarse steps, like a low sample rate. Plug into an oscillator's phase."));

    functionList.push_back (block ("warp", Category::Phase,
        { arg ("phase", "phase", "The phase to warp."),
          arg ("amount", "0.5", "0.5 leaves it alone; other values rush through one part of the cycle and linger in another.") },
        "phase ^ (4 ^ (2 * amount - 1))",
        "Phase distortion: speeds up part of the cycle and slows another, reshaping any oscillator plugged on top."));

    // ---- Sound blocks: spectral ---------------------------------------------------
    functionList.push_back (block ("falloff", Category::Spectral,
        { arg ("power", "1", "1 = saw-like, 2 = soft and dark, 0.5 = very bright.") },
        "1 / harmonic ^ power",
        "Spectral mode: how quickly the higher harmonics fade. The basic recipe for brightness."));

    functionList.push_back (block ("lowpass", Category::Spectral,
        { arg ("cutoff", "16", "The harmonic where fading starts."),
          arg ("slope", "2", "How steeply the harmonics above the cutoff fade.") },
        "1 / (1 + (harmonic / cutoff) ^ (2 * slope))",
        "Spectral mode: keeps harmonics below the cutoff and fades the ones above. Lower cutoff = darker. Multiply it with another spectrum."));

    functionList.push_back (block ("highpass", Category::Spectral,
        { arg ("cutoff", "8", "The harmonic where the sound starts."),
          arg ("slope", "2", "How steeply the harmonics below the cutoff fade.") },
        "1 - 1 / (1 + (harmonic / cutoff) ^ (2 * slope))",
        "Spectral mode: removes the low harmonics, leaving a thin, airy sound. Multiply it with another spectrum."));

    functionList.push_back (block ("formant", Category::Spectral,
        { arg ("center", "8", "Which harmonic the bump is centred on."),
          arg ("width", "3", "How many harmonics wide the bump is.") },
        "exp(-((harmonic - center) / width) ^ 2)",
        "Spectral mode: a resonant bump around one harmonic, like a vowel or the body of an instrument. Add several for vowels."));

    functionList.push_back (block ("hollow", Category::Spectral,
        { arg ("amount", "1", "How much of the even harmonics to remove (0 to 1).") },
        "1 - amount * even(harmonic)",
        "Spectral mode: removes the even harmonics for a hollow, square-like or clarinet-like tone. Multiply it with another spectrum."));

    // ---- Sound blocks: layers across the wavetable --------------------------------
    // Each one puts a layer on top of a base sound, as strongly as 'strength' says at each frame.
    // Strength is usually a 'curve' drawn in the Layers view; inside the layer, 'dry' is the base.
    {
        const auto base = [] (const char* def) { return arg ("base", def, "Your sound: what the layer is applied to."); };
        const auto wave = arg ("wave", "sine(phase, 2)",
                               "The layer. sine(phase, 4) is the 4th harmonic. Inside it, 'dry' is the base, so fold(dry) is a folded copy of your sound.");
        const auto strength = arg ("strength", "1",
                                   "How strongly the layer is applied (0 to 1). Usually a curve you draw across the wavetable in the Layers view.");

        auto layer = [&] (const char* name, const char* baseDefault, const char* body, const char* desc)
        {
            auto f = block (name, Category::Layer, { base (baseDefault), wave, strength }, body, desc);
            f.dryInput = 1;
            functionList.push_back (std::move (f));
        };

        layer ("layer_add", "0", "base + wave * strength",
               "Add: puts a wave on top of your sound where the strength says. Draw its curve to choose where in the wavetable "
               "you hear it, e.g. the 4th harmonic at the start and the end but not in the middle.");
        layer ("layer_sub", "0", "base - wave * strength",
               "Subtract: takes a wave away from your sound where the strength says. Subtracting a harmonic your sound already "
               "has cancels it there, which carves notches into the sound.");
        layer ("layer_mix", "0", "base + (wave - base) * strength",
               "Blend: crossfades from your sound to the layer as the strength goes from 0 to 1. With an effect on 'dry' "
               "(e.g. fold(dry)) it is a dry/wet control you draw across the wavetable.");
        layer ("layer_ring", "sine()", "base * (1 + (wave - 1) * strength)",
               "Multiply: ring-modulates your sound with the layer where the strength says; at strength 0 your sound is "
               "untouched. Makes bell-like and metallic tones.");

        FunctionDef fm;
        fm.name = "layer_fm";
        fm.category = Category::Layer;
        fm.args = { base ("sine()"),
                    arg ("mod", "sine(phase, 2)", "The wave that pushes your sound's phase around. Inside it, 'dry' is the base (self-FM)."),
                    strength,
                    arg ("depth", "0.2", "How far the phase is pushed at full strength. 0.1 is subtle; 0.5 and up is wild.") };
        fm.description = "FM: the layer pushes your sound's phase around (frequency modulation), as much as strength x depth "
                         "says, adding bright, bell-like or growling sidebands where you draw it. Works in waveform mode.";
        fm.dryInput = 1;
        fm.modulatesPhase = true;
        functionList.push_back (std::move (fm));
    }

    // ---- Sound blocks: effects ----------------------------------------------------
    // Applied to the whole cycle through its harmonics, once per frame. So an effect whose cutoff, center or time
    // follows 'frame' sweeps as each note moves through the wavetable, separately for every note.
    {
        const auto input = arg ("input", "saw()", "The sound to process.");
        const auto cutoff = arg ("cutoff", "0.5",
                                 "Where the filter acts, 0 to 1: 0 = the 1st harmonic, 0.5 = the 32nd, 1 = the 1024th "
                                 "(each 0.1 is an octave). Plug frame in to sweep it across the wavetable.");
        const auto resonance = arg ("resonance", "0.2", "A boost at the cutoff, 0 to 1. High values ring and whistle.");
        const auto feedback = arg ("feedback", "0.5", "-1 to 1: deeper, more resonant notches as it moves away from 0.");
        const auto wet = arg ("wet", "1", "Dry/wet, 0 to 1. 1 gives the deepest notches.");

        auto effect = [&] (const char* name, CycleFx kind, std::vector<ArgSpec> args, const char* desc)
        {
            FunctionDef f;
            f.name = name;
            f.category = Category::Effect;
            f.args = std::move (args);
            f.description = desc;
            f.cycleFx = kind;
            functionList.push_back (std::move (f));
        };

        effect ("lpf", CycleFx::Lowpass, { input, cutoff, resonance },
                "Lowpass filter (24 dB): keeps the harmonics below the cutoff and fades the ones above, so lower is darker. "
                "lpf(saw(), frame) is a filter sweep across the wavetable that every note plays on its own. The cutoff is "
                "counted in harmonics, so it follows the pitch like a keytracked filter.");
        effect ("hpf", CycleFx::Highpass, { input, cutoff, resonance },
                "Highpass filter (24 dB): removes the harmonics below the cutoff, leaving a thinner, brighter sound. "
                "The cutoff is counted in harmonics, so it follows the pitch.");
        effect ("bpf", CycleFx::Bandpass, { input, cutoff, resonance },
                "Bandpass filter: keeps a band of harmonics around the cutoff, like a nasal, telephone-like voice. "
                "More resonance narrows the band. Sweep the cutoff with frame for a wah.");
        effect ("notch", CycleFx::Notch, { input, cutoff, resonance },
                "Notch filter: cuts a narrow gap at the cutoff and leaves everything else. More resonance narrows the gap.");
        effect ("phaser", CycleFx::Phaser,
                { input, arg ("center", "0.5", "Where the notches sit, 0 to 1 (as a filter's cutoff). Plug frame in for the phaser sweep."),
                  feedback, wet },
                "Phaser, frozen in place: carves a few notches into the harmonics around the center. Sweep the center "
                "with frame (phaser(saw(), frame)) and move through the wavetable for the phaser swirl, per note.");
        effect ("flanger", CycleFx::Flanger,
                { input, arg ("time", "0.5", "The delay, 0 to 1: short makes a few wide notches, long makes many. At 1 it removes "
                                             "the odd harmonics (an octave up). Plug frame in for the flanger sweep."),
                  feedback, wet },
                "Flanger, frozen in place: a comb of evenly spaced notches, from mixing the wave with a delayed copy. "
                "Sweep its time with frame for the jet-plane flange, per note.");
    }

    // ---- Math tier: native functions ----------------------------------------------
    functionList.push_back (native1 ("sin", fSin, trigDefault, "Sine of an angle in radians. sin(tau * phase) is one full wave per cycle."));
    functionList.push_back (native1 ("cos", fCos, trigDefault, "Cosine: the same shape as sine, shifted a quarter cycle."));
    functionList.push_back (native1 ("tan", fTan, trigDefault, "Tangent: shoots off toward infinity twice per turn. Harsh and spiky."));
    functionList.push_back (native1 ("asin", fAsin, "phase", "Inverse sine (input is clamped to -1..1)."));
    functionList.push_back (native1 ("acos", fAcos, "phase", "Inverse cosine (input is clamped to -1..1)."));
    functionList.push_back (native1 ("atan", fAtan, "phase", "Inverse tangent: squashes any value smoothly into -1.57..1.57."));
    functionList.push_back (native1 ("sinh", fSinh, "phase", "Hyperbolic sine."));
    functionList.push_back (native1 ("cosh", fCosh, "phase", "Hyperbolic cosine."));
    functionList.push_back (native1 ("tanh", fTanh, "phase", "Squashes any value smoothly into -1..1: the classic soft-saturation curve."));
    functionList.push_back (native1 ("abs", fAbs, "phase", "Absolute value: makes negative values positive (flips the bottom half up)."));
    functionList.push_back (native1 ("sign", fSign, "phase", "-1 for negative values, 1 for positive: turns any wave into a square."));
    functionList.push_back (native1 ("floor", fFloor, "phase", "Rounds down to a whole number: makes stairs."));
    functionList.push_back (native1 ("ceil", fCeil, "phase", "Rounds up to a whole number."));
    functionList.push_back (native1 ("round", fRound, "phase", "Rounds to the nearest whole number."));
    functionList.push_back (native1 ("frac", fFrac, "phase", "Keeps only the part after the decimal point: turns any rising value into a repeating ramp."));
    functionList.push_back (native1 ("sqrt", fSqrt, "phase", "Square root (0 for negative input)."));
    functionList.push_back (native1 ("exp", fExp, "phase", "e to the power of x: grows very quickly."));
    functionList.push_back (native1 ("ln", fLn, "phase", "Natural logarithm (0 for input of 0 or less)."));
    functionList.push_back (native1 ("log2", fLog2, "phase", "Base-2 logarithm: how many doublings."));
    functionList.push_back (native1 ("log10", fLog10, "phase", "Base-10 logarithm."));
    functionList.push_back (native1 ("noise", fNoise, "phase * 16", "A random value for each whole number of the input: noise(phase * 16) gives 16 random steps."));
    functionList.push_back (native1 ("odd", fOdd, "harmonic", "1 if the (rounded) input is odd, otherwise 0. odd(harmonic) keeps odd harmonics.", Category::Logic));
    functionList.push_back (native1 ("even", fEven, "harmonic", "1 if the (rounded) input is even, otherwise 0.", Category::Logic));

    functionList.push_back (native2 ("pow", fPow, { arg ("x", "phase"), arg ("y", "2") }, "x to the power of y (the same as x ^ y)."));
    functionList.push_back (native2 ("min", fMin, { arg ("a", "phase"), arg ("b", "0.5") }, "The smaller of two values: caps a wave from above."));
    functionList.push_back (native2 ("max", fMax, { arg ("a", "phase"), arg ("b", "0.5") }, "The larger of two values: lifts a wave from below."));
    functionList.push_back (native2 ("atan2", fAtan2, { arg ("y", "phase"), arg ("x", "1") }, "The angle of the point (x, y)."));

    functionList.push_back (native3 ("clamp", fClamp, { arg ("x", "phase"), arg ("lo", "-1"), arg ("hi", "1") }, "Keeps x between lo and hi."));
    functionList.push_back (native3 ("lerp", fLerp, { arg ("a", "0"), arg ("b", "1"), arg ("t", "0.5") }, "Moves from a (t = 0) to b (t = 1)."));
    functionList.push_back (native3 ("smoothstep", fSmoothstep, { arg ("edge0", "0"), arg ("edge1", "1"), arg ("x", "phase") },
                                     "A smooth S-shaped step from 0 to 1 as x goes from edge0 to edge1."));

    {
        FunctionDef f;
        f.name = "if";
        f.category = Category::Logic;
        f.args = { arg ("condition", "phase < 0.5", "Anything other than 0 counts as true."),
                   arg ("then", "1", "The value when the condition is true."),
                   arg ("else", "-1", "The value when the condition is false.") };
        f.description = "Chooses between two values: 'then' where the condition is true, 'else' where it is false.";
        f.isSelect = true;
        functionList.push_back (std::move (f));
    }

    // ---- Operators ----------------------------------------------------------------
    operatorList.push_back (op ("||", "or", "or", 2, 1, false, { arg ("a", "0"), arg ("b", "0") }, "1 if either side is true (not 0).", Category::Logic));
    operatorList.push_back (op ("&&", "and", "and", 2, 2, false, { arg ("a", "1"), arg ("b", "1") }, "1 if both sides are true (not 0).", Category::Logic));
    operatorList.push_back (op ("<", "<", "less than", 2, 3, false, { arg ("a", "phase"), arg ("b", "0.5") }, "1 where A is less than B, otherwise 0.", Category::Logic));
    operatorList.push_back (op (">", ">", "greater than", 2, 3, false, { arg ("a", "phase"), arg ("b", "0.5") }, "1 where A is greater than B, otherwise 0.", Category::Logic));
    operatorList.push_back (op ("<=", "≤", "at most", 2, 3, false, { arg ("a", "phase"), arg ("b", "0.5") }, "1 where A is less than or equal to B.", Category::Logic));
    operatorList.push_back (op (">=", "≥", "at least", 2, 3, false, { arg ("a", "phase"), arg ("b", "0.5") }, "1 where A is greater than or equal to B.", Category::Logic));
    operatorList.push_back (op ("==", "=", "equals", 2, 3, false, { arg ("a", "0"), arg ("b", "0") }, "1 where A equals B.", Category::Logic));
    operatorList.push_back (op ("!=", "≠", "not equal", 2, 3, false, { arg ("a", "0"), arg ("b", "0") }, "1 where A differs from B.", Category::Logic));
    operatorList.push_back (op ("+", "+", "add", 2, 4, false, { arg ("a", "0"), arg ("b", "0") }, "Adds: layers two waves on top of each other."));
    operatorList.push_back (op ("-", "−", "subtract", 2, 4, false, { arg ("a", "0"), arg ("b", "0") }, "Subtracts B from A: layers A with an upside-down B."));
    operatorList.push_back (op ("*", "×", "multiply", 2, 5, false, { arg ("a", "1"), arg ("b", "1") }, "Multiplies: scales a wave's level, or multiplies two waves to make new tones."));
    operatorList.push_back (op ("/", "÷", "divide", 2, 5, false, { arg ("a", "1"), arg ("b", "1") }, "Divides A by B (dividing by zero gives 0)."));
    operatorList.push_back (op ("%", "%", "wrap", 2, 5, false, { arg ("a", "phase"), arg ("b", "1") }, "Wraps A into the range 0 to B, so a rising value repeats like a ramp."));
    operatorList.push_back (op ("^", "^", "power", 2, 7, true, { arg ("base", "phase"), arg ("exponent", "2") }, "Raises A to the power B. Bends curves: bigger powers make them sharper."));
    operatorList.push_back (op ("neg", "−", "negate", 1, 6, false, { arg ("x", "0") }, "Flips the wave upside down."));
    operatorList.push_back (op ("!", "not", "not", 1, 6, false, { arg ("x", "0") }, "1 where the input is 0, otherwise 0.", Category::Logic));

    // ---- Variables and constants --------------------------------------------------
    variableList.push_back ({ "phase", Category::Variable, "Position within one cycle of the wave, from 0 to 1. Almost every wave is built from this. Also written x.", false, 0.0 });
    variableList.push_back ({ "frame", Category::Variable, "Position across the wavetable, from 0 to 1. Use it to make the sound change as the frame position moves. Also written z.", false, 0.0 });
    variableList.push_back ({ "harmonic", Category::Variable, "Spectral mode: the harmonic number (1, 2, 3, ...). The formula's value is that harmonic's level.", false, 0.0 });
    variableList.push_back ({ "drawn", Category::Variable, "Harmonics you draw in the harmonics view while this node is selected, with their phases from the phase strip under it. Each drawn node keeps its own drawing: the wave it makes in waveform mode, its levels in spectral mode.", false, 0.0 });
    variableList.push_back ({ "curve", Category::Layer, "A curve you draw across the wavetable (first frame to last), from 0 to 1 unless you set its range. At each frame it plays the curve's value there: as a layer's strength it says where the layer is heard; in any other input it automates that input (right-click a number in the tree: Automate). Set the range (e.g. 1 to 8 cycles) by clicking the limits on its lane. Each curve node keeps its own curve; draw it in the Layers view.", false, 0.0 });
    variableList.push_back ({ "dry", Category::Layer, "Inside a layer's wave input: the sound underneath the layer (its base). fold(dry) is a folded copy of your sound, so a Blend layer becomes a dry/wet control drawn across the wavetable. Anywhere else it is 0.", false, 0.0 });
    variableList.push_back ({ "rand", Category::Variable, "A fixed random value (-1 to 1) for every point of the wave. Adds noise and grit.", false, 0.0 });
    variableList.push_back ({ "note", Category::Variable, "The MIDI note being played (60 = middle C). Follows the lead voice: in Mono mode the note you hear, in Poly mode the most recent note, shared by all notes.", false, 0.0, true });
    variableList.push_back ({ "velocity", Category::Variable, "How hard the note was played, 0 to 1. Follows the lead voice (see 'note').", false, 0.0, true });
    variableList.push_back ({ "env", Category::Variable, "The mod envelope, 0 to 1, as it moves through attack, decay, sustain and release. Follows the lead voice (see 'note').", false, 0.0, true });
    variableList.push_back ({ "lfo", Category::Variable, "The LFO, -1 to 1. Follows the lead voice when Retrig is on, otherwise it is free-running (see 'note').", false, 0.0, true });
    variableList.push_back ({ "wheel", Category::Variable, "The mod wheel, 0 to 1. Shared by all notes.", false, 0.0, true });
    variableList.push_back ({ "pi", Category::Constant, "pi = 3.14159..., half a turn in radians.", true, 3.14159265358979323846 });
    variableList.push_back ({ "tau", Category::Constant, "tau = 2 pi = 6.28318..., one full turn: sin(tau * phase) is exactly one wave per cycle.", true, 6.28318530717958647692 });
    variableList.push_back ({ "e", Category::Constant, "e = 2.71828..., the base of natural logarithms.", true, 2.71828182845904523536 });

    // ---- Indexes ------------------------------------------------------------------
    for (size_t i = 0; i < functionList.size(); ++i)
        functionIndex[functionList[i].name] = i;

    for (size_t i = 0; i < operatorList.size(); ++i)
    {
        if (operatorList[i].arity == 2)
            binaryIndex[operatorList[i].symbol] = i;
        else
            unaryIndex[operatorList[i].symbol] = i;
    }

    for (size_t i = 0; i < variableList.size(); ++i)
        variableIndex[variableList[i].name] = i;

    // Aliases: x is phase, z is frame (the parser turns them into the real variable).
    variableIndex["x"] = variableIndex.at ("phase");
    variableIndex["z"] = variableIndex.at ("frame");

    // ---- Parse block bodies and argument defaults (needs the indexes above) --------
    auto parseOrThrow = [this] (const std::string& text, const std::string& context)
    {
        auto r = parseFormula (text, *this);
        if (! r.ok())
            throw std::logic_error ("Library formula failed to parse (" + context + "): " + r.error);
        return r.root;
    };

    for (auto& f : functionList)
    {
        if (! f.body.empty())
            f.bodyTree = parseOrThrow (f.body, f.name);

        for (auto& a : f.args)
            a.defaultTree = parseOrThrow (a.defaultExpr, f.name + "." + a.name);
    }

    for (auto& o : operatorList)
        for (auto& a : o.args)
            a.defaultTree = parseOrThrow (a.defaultExpr, o.symbol + "." + a.name);
}

const Library& Library::instance()
{
    static const Library lib;
    return lib;
}

const FunctionDef* Library::function (const std::string& name) const
{
    auto it = functionIndex.find (name);
    return it != functionIndex.end() ? &functionList[it->second] : nullptr;
}

const OperatorDef* Library::binaryOperator (const std::string& symbol) const
{
    auto it = binaryIndex.find (symbol);
    return it != binaryIndex.end() ? &operatorList[it->second] : nullptr;
}

const OperatorDef* Library::unaryOperator (const std::string& symbol) const
{
    auto it = unaryIndex.find (symbol);
    return it != unaryIndex.end() ? &operatorList[it->second] : nullptr;
}

const OperatorDef* Library::operatorFor (const Node& n) const
{
    if (n.kind != NodeKind::Operator)
        return nullptr;

    return n.children.size() == 1 ? unaryOperator (n.name) : binaryOperator (n.name);
}

const VariableDef* Library::variable (const std::string& name) const
{
    auto it = variableIndex.find (name);
    return it != variableIndex.end() ? &variableList[it->second] : nullptr;
}

const ArgSpec* Library::argSpecFor (const Node& parent, size_t index) const
{
    if (parent.kind == NodeKind::Call)
    {
        if (auto* f = function (parent.name))
            if (index < f->args.size())
                return &f->args[index];
    }
    else if (parent.kind == NodeKind::Operator)
    {
        if (auto* o = operatorFor (parent))
            if (index < o->args.size())
                return &o->args[index];
    }

    return nullptr;
}

bool Library::isReserved (const std::string& name) const
{
    return function (name) != nullptr || variable (name) != nullptr || name == "_";
}

std::string Library::displayName (const Node& n) const
{
    switch (n.kind)
    {
        case NodeKind::Number:   return formatNumber (n.number);
        case NodeKind::Variable:
        case NodeKind::Param:
        case NodeKind::Call:     return n.name;
        case NodeKind::Empty:    return "_";
        case NodeKind::Operator:
            if (auto* o = operatorFor (n))
                return o->display;
            return n.name;
    }
    return n.name;
}

std::string Library::describe (const Node& n) const
{
    switch (n.kind)
    {
        case NodeKind::Number:   return "A fixed number. Double-click to type a new value, or right-click > Make parameter to get a knob.";
        case NodeKind::Param:    return "Parameter '" + n.name + "': controlled by its knob in the Parameters panel.";
        case NodeKind::Empty:    return "An empty input. Drop or insert something here; until then it uses the input's default.";
        case NodeKind::Variable:
            if (auto* v = variable (n.name))
                return v->description;
            return "Unknown variable.";
        case NodeKind::Operator:
            if (auto* o = operatorFor (n))
                return o->description;
            return "Unknown operator.";
        case NodeKind::Call:
            if (auto* f = function (n.name))
                return f->description;
            return "Unknown function.";
    }
    return {};
}

} // namespace fd2
