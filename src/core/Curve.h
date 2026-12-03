#pragma once

#include <optional>
#include <string>
#include <vector>

namespace fd2
{

/**
    A curve drawn across the wavetable: x is the frame position (0 = first frame, 1 = last), y is the
    height of the drawing from 0 (bottom) to 1 (top). It is held by a 'curve' node, which plays the
    curve's value at each frame, so it can drive any input. Its main use is the strength of a layer
    (see Layers.h): where in the wavetable a layer is heard, and how much. In any other input it
    automates that input across the wavetable.

    The curve's range says what the bottom and the top stand for: 0 and 1 (a strength, shown as
    0-100%) unless set otherwise, e.g. 1 to 8 for a 'cycles' input. With whole numbers on, the value
    is rounded to a whole number, so it steps from one to the next.

    The curve is a list of points joined by one of a few smoothing shapes. Before the first point and
    after the last, it holds their values. A curve with no points is 1 everywhere.
*/
enum class CurveShape
{
    Steps,       // holds each point's value until the next point (hard switches)
    Linear,      // straight lines
    Smooth,      // S-shaped joins (eases in and out of every point)
    Exponential, // bowed toward the lower value: slow rises, quick drops (fades that sound even)
    Logarithmic  // bowed toward the higher value: quick rises, slow drops
};

constexpr int kNumCurveShapes = 5;
constexpr int kMaxCurvePoints = 64;

const char* curveShapeName (CurveShape s);        // "Smooth"
const char* curveShapeDescription (CurveShape s); // plain language, for menus and tooltips

struct CurvePoint
{
    float x = 0.0f; // 0..1 across the wavetable
    float y = 0.0f; // 0..1 strength

    bool operator== (const CurvePoint&) const = default;
};

/** What the bottom (y = 0) and the top (y = 1) of a curve stand for. */
struct CurveRange
{
    float low = 0.0f, high = 1.0f;
    bool whole = false; // round the value to a whole number

    bool operator== (const CurveRange&) const = default;

    /** 0 to 1, not rounded: a strength, shown as a percentage. */
    bool isDefault() const noexcept { return *this == CurveRange {}; }

    /** The value at height y (0..1), rounded when whole. */
    double valueAt (double y) const noexcept;
    /** The height (0..1) of a value, clamped to the range. */
    double heightOf (double value) const noexcept;
};

/** Low and high, swapped if they are the wrong way round; nullopt if they are equal or not numbers. */
std::optional<CurveRange> makeCurveRange (double low, double high, bool whole);

struct Curve
{
    std::vector<CurvePoint> points; // sorted by x
    CurveShape shape = CurveShape::Smooth;
    CurveRange range;

    bool operator== (const Curve&) const = default;

    /** Full strength everywhere: the curve a new layer starts with. */
    static Curve full (CurveShape shape = CurveShape::Smooth);
};

/** The height of the drawing at x (0..1): 0 at the bottom, 1 at the top. */
double curveValue (const Curve& curve, double x);

/** What the curve plays at x (0..1): its height mapped onto its range. */
double curveOutput (const Curve& curve, double x);

/** The same curve with a new range: the points keep their values (clamped to it; whole numbers when it has them). */
Curve withRange (const Curve& curve, const CurveRange& range);

/** A curve held at `value` everywhere, with this range. */
Curve flatCurve (double value, const CurveRange& range);

/** A value as the curve's labels show it: "62%" for a strength, otherwise a short number ("2.5", "4"). */
std::string curveValueText (const CurveRange& range, double value);

/** Sorts the points, clamps them to 0..1, merges points at the same x and caps their number. */
void tidyCurve (Curve& curve);

/** Ready-made shapes, from the lanes' right-click menu. The anchor ("here") is a frame position. */
enum class CurvePreset
{
    Full,       // 1 everywhere
    Off,        // 0 everywhere
    FadeIn,     // 0 at the start to 1 at the end
    FadeOut,    // 1 at the start to 0 at the end
    Edges,      // 1 at the start and the end, 0 in the middle
    Middle,     // 0 at the start and the end, 1 in the middle
    AroundHere, // 1 around the anchor, 0 elsewhere
    ExceptHere, // 0 around the anchor, 1 elsewhere
    FromHere,   // 0 up to the anchor, then 1
    UpToHere    // 1 up to the anchor, then 0
};

constexpr int kNumCurvePresets = 10;
const char* curvePresetName (CurvePreset p);

Curve curvePreset (CurvePreset preset, double anchor, CurveShape shape, double width = 0.15);

/** 1 - y everywhere. */
Curve invertCurve (const Curve& curve);
/** Plays the curve backwards (end to start). */
Curve mirrorCurve (const Curve& curve);

/**
    Freehand painting: replaces the part of `before` between x0 and x1 with `samples` (evenly spaced
    from x0 to x1), simplified to as few points as keep within `tolerance`. The rest of the curve is kept.
*/
Curve paintCurve (const Curve& before, double x0, double x1, const std::vector<float>& samples, double tolerance = 0.012);

/** A curve that follows `values` (evenly spaced over 0..1), simplified. Used to turn any strength into a curve. */
Curve curveFromSamples (const std::vector<float>& values, CurveShape shape, double tolerance = 0.012);

/**
    Gaussian blur of evenly spaced values; `radius` is the blur's width (standard deviation) in samples.
    Beyond the ends the end values are held, so the ends stay where they were drawn. Radius <= 0: unchanged.
*/
std::vector<float> smoothSamples (const std::vector<float>& values, double radius);

/**
    Irons out wiggles: blurs the whole curve by `amount` (the blur's width, as a fraction of the wavetable)
    and refits it with as few points as it needs. A Steps curve becomes Linear (steps can't show a smooth line).
*/
Curve smoothCurve (const Curve& curve, double amount);

/**
    Text form for saving: "s:0,1;0.5,0;1,1" (the shape's letter, then x,y pairs). Empty curve: "s:".
    A range other than 0 to 1 follows the letter: "s(1,8,w):..." (low, high, and w for whole numbers).
*/
std::string curveToString (const Curve& curve);
/** Reads curveToString's text. Returns false (and leaves `out` alone) if it isn't one. */
bool curveFromString (const std::string& text, Curve& out);

} // namespace fd2
