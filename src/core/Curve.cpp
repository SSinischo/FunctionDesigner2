#include "Curve.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace fd2
{

const char* curveShapeName (CurveShape s)
{
    switch (s)
    {
        case CurveShape::Steps:       return "Steps";
        case CurveShape::Linear:      return "Linear";
        case CurveShape::Smooth:      return "Smooth";
        case CurveShape::Exponential: return "Exponential";
        case CurveShape::Logarithmic: return "Logarithmic";
    }
    return "";
}

const char* curveShapeDescription (CurveShape s)
{
    switch (s)
    {
        case CurveShape::Steps:       return "Hold until next point";
        case CurveShape::Linear:      return "Straight segments";
        case CurveShape::Smooth:      return "S-curve ease in/out";
        case CurveShape::Exponential: return "Slow rise, fast fall";
        case CurveShape::Logarithmic: return "Fast rise, slow fall";
    }
    return "";
}

double CurveRange::valueAt (double y) const noexcept
{
    const double v = (double) low + y * ((double) high - (double) low);
    return whole ? std::round (v) : v;
}

double CurveRange::heightOf (double value) const noexcept
{
    const double span = (double) high - (double) low;
    if (! std::isfinite (value) || std::abs (span) < 1.0e-12)
        return 0.0;
    return std::clamp ((value - (double) low) / span, 0.0, 1.0);
}

std::optional<CurveRange> makeCurveRange (double low, double high, bool whole)
{
    if (! std::isfinite (low) || ! std::isfinite (high) || std::abs (high - low) < 1.0e-6)
        return std::nullopt;
    if (low > high)
        std::swap (low, high);

    CurveRange r;
    r.low = (float) low;
    r.high = (float) high;
    r.whole = whole;
    return r;
}

Curve Curve::full (CurveShape shape)
{
    Curve c;
    c.points = { { 0.0f, 1.0f }, { 1.0f, 1.0f } };
    c.shape = shape;
    return c;
}

namespace
{
    /** 0..1 -> 0..1, slow start and fast finish. */
    double expRise (double t)
    {
        constexpr double k = 4.5;
        static const double denominator = std::exp (k) - 1.0;
        return (std::exp (k * t) - 1.0) / denominator;
    }

    double shaped (CurveShape shape, double t, bool rising)
    {
        switch (shape)
        {
            case CurveShape::Steps:       return 0.0;
            case CurveShape::Linear:      return t;
            case CurveShape::Smooth:      return t * t * (3.0 - 2.0 * t);
            case CurveShape::Exponential: return rising ? expRise (t) : 1.0 - expRise (1.0 - t);
            case CurveShape::Logarithmic: return rising ? 1.0 - expRise (1.0 - t) : expRise (t);
        }
        return t;
    }

    float clamp01 (float v) { return std::isfinite (v) ? std::clamp (v, 0.0f, 1.0f) : 0.0f; }

    /** Douglas-Peucker on a polyline, measuring how far each point is above or below the chord. */
    void simplifyRange (const std::vector<CurvePoint>& pts, size_t first, size_t last, double tolerance, std::vector<bool>& keep)
    {
        if (last <= first + 1)
            return;

        const auto a = pts[first], b = pts[last];
        const double dx = (double) b.x - a.x;
        double worst = -1.0;
        size_t index = first;

        for (size_t i = first + 1; i < last; ++i)
        {
            const double t = dx > 1.0e-9 ? ((double) pts[i].x - a.x) / dx : 0.0;
            const double onChord = a.y + t * ((double) b.y - a.y);
            const double d = std::abs ((double) pts[i].y - onChord);
            if (d > worst)
            {
                worst = d;
                index = i;
            }
        }

        if (worst > tolerance)
        {
            keep[index] = true;
            simplifyRange (pts, first, index, tolerance, keep);
            simplifyRange (pts, index, last, tolerance, keep);
        }
    }

    std::vector<CurvePoint> simplify (const std::vector<CurvePoint>& pts, double tolerance)
    {
        if (pts.size() <= 2)
            return pts;

        std::vector<bool> keep (pts.size(), false);
        keep.front() = keep.back() = true;
        simplifyRange (pts, 0, pts.size() - 1, tolerance, keep);

        std::vector<CurvePoint> out;
        for (size_t i = 0; i < pts.size(); ++i)
            if (keep[i])
                out.push_back (pts[i]);
        return out;
    }

    char shapeLetter (CurveShape s)
    {
        switch (s)
        {
            case CurveShape::Steps:       return 't';
            case CurveShape::Linear:      return 'l';
            case CurveShape::Smooth:      return 's';
            case CurveShape::Exponential: return 'e';
            case CurveShape::Logarithmic: return 'g';
        }
        return 's';
    }
} // namespace

double curveValue (const Curve& curve, double x)
{
    const auto& p = curve.points;
    if (p.empty())
        return 1.0;

    // Points are floats; x within a hair of a point counts as on it.
    constexpr double onPoint = 1.0e-6;
    if (x <= p.front().x + onPoint)
        return p.front().y;
    if (x >= p.back().x - onPoint)
        return p.back().y;

    // The segment that holds x (the points are sorted; there are at most kMaxCurvePoints).
    size_t i = 0;
    while (i + 2 < p.size() && x >= p[i + 1].x)
        ++i;

    const double x0 = p[i].x, x1 = p[i + 1].x, y0 = p[i].y, y1 = p[i + 1].y;
    const double dx = x1 - x0;
    if (dx <= 1.0e-9 || x >= x1 - onPoint)
        return y1;

    const double t = std::clamp ((x - x0) / dx, 0.0, 1.0);
    return y0 + (y1 - y0) * shaped (curve.shape, t, y1 >= y0);
}

double curveOutput (const Curve& curve, double x)
{
    return curve.range.valueAt (curveValue (curve, x));
}

Curve withRange (const Curve& curve, const CurveRange& range)
{
    Curve c = curve;
    if (c.points.empty())
        c.points = { { 0, 1 }, { 1, 1 } };

    // Each point keeps its value; with whole numbers, the nearest whole one (so the dots sit on the steps).
    const CurveRange old { curve.range.low, curve.range.high, false };
    for (auto& p : c.points)
    {
        const double v = old.valueAt (p.y);
        p.y = (float) range.heightOf (range.whole ? std::round (v) : v);
    }
    c.range = range;
    tidyCurve (c);
    return c;
}

Curve flatCurve (double value, const CurveRange& range)
{
    Curve c;
    const float y = (float) range.heightOf (value);
    c.points = { { 0.0f, y }, { 1.0f, y } };
    c.range = range;
    return c;
}

std::string curveValueText (const CurveRange& range, double value)
{
    char buf[48];
    if (range.isDefault())
    {
        std::snprintf (buf, sizeof (buf), "%d%%", (int) std::lround (value * 100.0));
        return buf;
    }

    if (range.whole)
        std::snprintf (buf, sizeof (buf), "%lld", (long long) std::llround (value));
    else
        std::snprintf (buf, sizeof (buf), "%.2f", value);

    // Trim trailing zeros ("2.50" -> "2.5", "4.00" -> "4") and a minus sign on zero.
    std::string s = buf;
    if (s.find ('.') != std::string::npos)
    {
        while (s.back() == '0')
            s.pop_back();
        if (s.back() == '.')
            s.pop_back();
    }
    if (s == "-0")
        s = "0";
    return s;
}

void tidyCurve (Curve& curve)
{
    auto& p = curve.points;
    for (auto& q : p)
    {
        q.x = clamp01 (q.x);
        q.y = clamp01 (q.y);
    }

    std::stable_sort (p.begin(), p.end(), [] (const CurvePoint& a, const CurvePoint& b) { return a.x < b.x; });

    // Points at (nearly) the same x: the later one wins, except that a vertical jump keeps both ends
    // (two points a hair apart), so steps stay possible.
    std::vector<CurvePoint> merged;
    for (const auto& q : p)
    {
        if (merged.size() >= 2 && std::abs (q.x - merged.back().x) < 1.0e-4f
            && std::abs (merged[merged.size() - 2].x - q.x) < 1.0e-4f)
            merged.back() = q;
        else
            merged.push_back (q);
    }
    p = std::move (merged);

    double tolerance = 0.004;
    while ((int) p.size() > kMaxCurvePoints && tolerance < 1.0)
    {
        p = simplify (p, tolerance);
        tolerance *= 1.6;
    }

    // Still too many (a zig-zag no simplification can shorten): keep evenly spaced points and both ends.
    if ((int) p.size() > kMaxCurvePoints)
    {
        std::vector<CurvePoint> kept;
        for (int i = 0; i < kMaxCurvePoints; ++i)
            kept.push_back (p[(size_t) std::llround ((double) i * (double) (p.size() - 1) / (kMaxCurvePoints - 1))]);
        p = std::move (kept);
    }
}

const char* curvePresetName (CurvePreset p)
{
    switch (p)
    {
        case CurvePreset::Full:       return "Full (everywhere)";
        case CurvePreset::Off:        return "Off (nowhere)";
        case CurvePreset::FadeIn:     return "Fade in (start to end)";
        case CurvePreset::FadeOut:    return "Fade out (start to end)";
        case CurvePreset::Edges:      return "Start and end, not the middle";
        case CurvePreset::Middle:     return "Middle only";
        case CurvePreset::AroundHere: return "Around here";
        case CurvePreset::ExceptHere: return "Everywhere except here";
        case CurvePreset::FromHere:   return "From here on";
        case CurvePreset::UpToHere:   return "Up to here";
    }
    return "";
}

Curve curvePreset (CurvePreset preset, double anchor, CurveShape shape, double width)
{
    const float a = clamp01 ((float) anchor);
    const float w = (float) std::clamp (width, 0.02, 0.5);
    Curve c;
    c.shape = shape;

    switch (preset)
    {
        case CurvePreset::Full:    c.points = { { 0, 1 }, { 1, 1 } }; break;
        case CurvePreset::Off:     c.points = { { 0, 0 }, { 1, 0 } }; break;
        case CurvePreset::FadeIn:  c.points = { { 0, 0 }, { 1, 1 } }; break;
        case CurvePreset::FadeOut: c.points = { { 0, 1 }, { 1, 0 } }; break;
        case CurvePreset::Edges:
            c.points = { { 0, 1 }, { 0.22f, 1 }, { 0.38f, 0 }, { 0.62f, 0 }, { 0.78f, 1 }, { 1, 1 } };
            break;
        case CurvePreset::Middle:
            c.points = { { 0, 0 }, { 0.22f, 0 }, { 0.38f, 1 }, { 0.62f, 1 }, { 0.78f, 0 }, { 1, 0 } };
            break;
        case CurvePreset::AroundHere:
        case CurvePreset::ExceptHere:
        {
            const float in = preset == CurvePreset::AroundHere ? 1.0f : 0.0f, out = 1.0f - in;
            c.points.push_back ({ 0.0f, out });
            if (a - 1.5f * w > 0.0f) c.points.push_back ({ a - 1.5f * w, out });
            c.points.push_back ({ std::max (0.0f, a - 0.5f * w), in });
            c.points.push_back ({ std::min (1.0f, a + 0.5f * w), in });
            if (a + 1.5f * w < 1.0f) c.points.push_back ({ a + 1.5f * w, out });
            c.points.push_back ({ 1.0f, out });
            // At the edges the plateau reaches the ends; drop the edge point that would undo it.
            if (a - 0.5f * w <= 0.0f) c.points.erase (c.points.begin());
            if (a + 0.5f * w >= 1.0f) c.points.pop_back();
            break;
        }
        case CurvePreset::FromHere:
            c.points = { { 0, 0 }, { a, 0 }, { std::min (1.0f, a + w), 1 }, { 1, 1 } };
            break;
        case CurvePreset::UpToHere:
            c.points = { { 0, 1 }, { std::max (0.0f, a - w), 1 }, { a, 0 }, { 1, 0 } };
            break;
    }

    tidyCurve (c);
    return c;
}

Curve invertCurve (const Curve& curve)
{
    Curve c = curve;
    if (c.points.empty())
        c.points = { { 0, 1 }, { 1, 1 } };
    for (auto& p : c.points)
        p.y = 1.0f - p.y;
    return c;
}

Curve mirrorCurve (const Curve& curve)
{
    Curve c = curve;
    for (auto& p : c.points)
        p.x = 1.0f - p.x;
    std::reverse (c.points.begin(), c.points.end());
    return c;
}

Curve paintCurve (const Curve& before, double x0, double x1, const std::vector<float>& samples, double tolerance)
{
    Curve c = before;
    if (c.points.empty())
    {
        c = Curve::full (before.shape);
        c.range = before.range;
    }

    if (samples.empty())
        return c;

    std::vector<float> values = samples;
    if (x1 < x0)
    {
        std::swap (x0, x1);
        std::reverse (values.begin(), values.end());
    }

    // A stroke that starts or ends right at an edge paints the edge too.
    x0 = std::clamp (x0, 0.0, 1.0);
    x1 = std::clamp (x1, 0.0, 1.0);
    if (x0 < 0.01) x0 = 0.0;
    if (x1 > 0.99) x1 = 1.0;

    std::vector<CurvePoint> stroke;
    const size_t n = values.size();
    for (size_t i = 0; i < n; ++i)
    {
        const double x = n > 1 ? x0 + (x1 - x0) * (double) i / (double) (n - 1) : x0;
        stroke.push_back ({ (float) x, clamp01 (values[i]) });
    }
    stroke = simplify (stroke, tolerance);

    // Keep the old curve outside the stroke, then add the stroke. Painting overwrites only where you
    // paint: the old curve is pinned just outside each end, so it doesn't ramp into the stroke.
    constexpr float eps = 1.0e-4f;
    constexpr double edge = 0.006; // how far outside the stroke the old curve is pinned (1.5 frames of 256)
    std::vector<CurvePoint> result;
    for (const auto& p : c.points)
        if (p.x < (float) (x0 - edge) - eps)
            result.push_back (p);
    if (x0 - edge > 0.0)
        result.push_back ({ (float) (x0 - edge), (float) curveValue (c, x0 - edge) });
    result.insert (result.end(), stroke.begin(), stroke.end());
    if (x1 + edge < 1.0)
        result.push_back ({ (float) (x1 + edge), (float) curveValue (c, x1 + edge) });
    for (const auto& p : c.points)
        if (p.x > (float) (x1 + edge) + eps)
            result.push_back (p);

    c.points = std::move (result);
    tidyCurve (c);
    return c;
}

Curve curveFromSamples (const std::vector<float>& values, CurveShape shape, double tolerance)
{
    Curve c;
    c.shape = shape;
    c.points = { { 0, 0 }, { 1, 0 } };
    return paintCurve (c, 0.0, 1.0, values, tolerance);
}

std::vector<float> smoothSamples (const std::vector<float>& values, double radius)
{
    if (! (radius > 0.0) || values.size() < 3)
        return values;

    const int n = (int) values.size();
    const int reach = std::max (1, (int) std::ceil (3.0 * radius));
    std::vector<double> kernel ((size_t) reach + 1);
    for (int k = 0; k <= reach; ++k)
        kernel[(size_t) k] = std::exp (-0.5 * (double) k * (double) k / (radius * radius));

    std::vector<float> out ((size_t) n);
    for (int i = 0; i < n; ++i)
    {
        double sum = 0.0, weight = 0.0;
        for (int k = -reach; k <= reach; ++k)
        {
            const double w = kernel[(size_t) std::abs (k)];
            sum += w * values[(size_t) std::clamp (i + k, 0, n - 1)]; // the ends are held
            weight += w;
        }
        out[(size_t) i] = (float) (sum / weight);
    }
    return out;
}

Curve smoothCurve (const Curve& curve, double amount)
{
    if (! (amount > 0.0) || curve.points.size() < 2)
        return curve;

    constexpr int n = 512;
    std::vector<float> values ((size_t) n);
    for (int i = 0; i < n; ++i)
        values[(size_t) i] = (float) curveValue (curve, (double) i / (n - 1));

    values = smoothSamples (values, amount * (n - 1));
    auto c = curveFromSamples (values, curve.shape == CurveShape::Steps ? CurveShape::Linear : curve.shape);
    c.range = curve.range;
    return c;
}

std::string curveToString (const Curve& curve)
{
    std::string s;
    s += shapeLetter (curve.shape);

    char buf[48];
    if (! curve.range.isDefault())
    {
        std::snprintf (buf, sizeof (buf), "(%.7g,%.7g%s)", (double) curve.range.low, (double) curve.range.high,
                       curve.range.whole ? ",w" : "");
        s += buf;
    }
    s += ':';

    for (size_t i = 0; i < curve.points.size(); ++i)
    {
        std::snprintf (buf, sizeof (buf), "%s%.4g,%.4g", i > 0 ? ";" : "", (double) curve.points[i].x, (double) curve.points[i].y);
        s += buf;
    }
    return s;
}

bool curveFromString (const std::string& text, Curve& out)
{
    if (text.size() < 2)
        return false;

    Curve c;
    size_t colon = 1;
    if (text[1] == '(')
    {
        // The range: "(low,high)" or "(low,high,w)".
        const auto close = text.find (')');
        if (close == std::string::npos)
            return false;
        const std::string inside = text.substr (2, close - 2);
        char* end = nullptr;
        const double low = std::strtod (inside.c_str(), &end);
        if (end == inside.c_str() || *end != ',')
            return false;
        const char* q = end + 1;
        const double high = std::strtod (q, &end);
        if (end == q)
            return false;
        const bool whole = std::string (end) == ",w";
        if (! whole && *end != 0)
            return false;
        auto range = makeCurveRange (low, high, whole);
        if (! range)
            return false;
        c.range = *range;
        colon = close + 1;
    }
    if (colon >= text.size() || text[colon] != ':')
        return false;

    switch (text[0])
    {
        case 't': c.shape = CurveShape::Steps; break;
        case 'l': c.shape = CurveShape::Linear; break;
        case 's': c.shape = CurveShape::Smooth; break;
        case 'e': c.shape = CurveShape::Exponential; break;
        case 'g': c.shape = CurveShape::Logarithmic; break;
        default:  return false;
    }

    const char* p = text.c_str() + colon + 1;
    while (*p != '\0')
    {
        char* end = nullptr;
        const double x = std::strtod (p, &end);
        if (end == p || *end != ',')
            return false;
        p = end + 1;
        const double y = std::strtod (p, &end);
        if (end == p)
            return false;
        c.points.push_back ({ (float) x, (float) y });
        p = end;
        if (*p == ';')
            ++p;
        else if (*p != '\0')
            return false;
    }

    tidyCurve (c);
    out = std::move (c);
    return true;
}

} // namespace fd2
