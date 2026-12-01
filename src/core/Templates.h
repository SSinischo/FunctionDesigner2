#pragma once

#include "Curve.h"
#include "Types.h"

#include <string>
#include <vector>

namespace fd2
{

struct Template
{
    std::string name;
    std::string formula;
    Mode mode = Mode::Waveform;
    std::string note;           // what to try first
    std::vector<float> drawn;   // initial drawn harmonics (optional)
    std::vector<Curve> curves;  // the curve nodes' curves, in order (optional)
};

/** Curve helper for templates: points as {x, y} pairs. */
inline Curve templateCurve (std::vector<CurvePoint> points, CurveShape shape = CurveShape::Smooth)
{
    Curve c;
    c.points = std::move (points);
    c.shape = shape;
    return c;
}

inline const std::vector<Template>& templates()
{
    static const std::vector<Template> list = {
        { "Sine", "sine()", Mode::Waveform,
          "pure sine" },
        { "Saw", "saw()", Mode::Waveform,
          "plain saw" },
        { "Square (PWM)", "square(_, _, sweep(0.5, 0.95))", Mode::Waveform,
          "pulse width sweeps across frames" },
        { "Folded sine", "fold(sine(), sweep(0, 1))", Mode::Waveform,
          "fold depth sweeps across frames" },
        { "FM growl", "sine(fm(phase, sine(_, 2), sweep(0, 0.8)))", Mode::Waveform,
          "FM depth sweeps across frames" },
        { "Sync sweep", "saw(sync(phase, sweep(1, 6)))", Mode::Waveform,
          "sync ratio sweeps across frames" },
        { "Bitcrushed", "crush(sine(_, 1), sweep(8, 2))", Mode::Waveform,
          "bit depth falls across frames" },
        { "Morph sine to square", "morph(sine(), square())", Mode::Waveform,
          "sine to square across frames" },
        { "Harmonic layers", "layer_add(layer_add(layer_add(sine(), sine(phase, 2), curve), sine(phase, 5), curve), sine(phase, 7), curve)",
          Mode::Waveform,
          "harmonics 2, 5, 7 at start, middle, end", {},
          { templateCurve ({ { 0.0f, 1.0f }, { 0.25f, 1.0f }, { 0.45f, 0.0f }, { 1.0f, 0.0f } }),
            templateCurve ({ { 0.0f, 0.0f }, { 0.25f, 0.0f }, { 0.45f, 1.0f }, { 0.6f, 1.0f }, { 0.8f, 0.0f }, { 1.0f, 0.0f } }),
            templateCurve ({ { 0.0f, 0.0f }, { 0.6f, 0.0f }, { 0.85f, 1.0f }, { 1.0f, 1.0f } }) } },
        { "Bright to dark (spectral)", "falloff(sweep(0.6, 2.5))", Mode::Spectral,
          "spectral slope sweeps bright to dark" },
        { "Hollow (spectral)", "hollow() * falloff(1)", Mode::Spectral,
          "odd harmonics only" },
        { "Vowel (spectral)", "falloff(1) * (0.2 + formant(sweep(4, 9), 2) + 0.8 * formant(sweep(18, 11), 3))", Mode::Spectral,
          "two formants sweep 'ah' to 'ee'" },
        { "Draw your own (spectral)", "drawn", Mode::Spectral,
          "editable drawn harmonics", { 1.0f, 0.5f, 0.33f, 0.25f, 0.2f } },
    };

    return list;
}

} // namespace fd2
