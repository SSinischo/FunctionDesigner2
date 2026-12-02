#include "Sample.h"

#include "FFT.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <complex>
#include <cstring>
#include <sstream>

namespace fd2
{

namespace
{
    using Complex = std::complex<double>;
    constexpr double kPi = 3.14159265358979323846;
    constexpr double kTwoPi = 2.0 * kPi;

    std::atomic<uint64_t> serialCounter { 1 };

    int nextPowerOfTwo (int v)
    {
        int p = 1;
        while (p < v)
            p <<= 1;
        return p;
    }

    uint32_t hash32 (uint32_t x)
    {
        x ^= x >> 16; x *= 0x7feb352du;
        x ^= x >> 15; x *= 0x846ca68bu;
        x ^= x >> 16;
        return x;
    }

    /** x read at a fractional position through a windowed sinc, low-passed at `cutoff` (1 = the source's
        Nyquist). At whole positions with cutoff 1 it returns the samples exactly. Outside the audio is 0. */
    double readSinc (const float* x, int len, double pos, double cutoff)
    {
        constexpr int kZeroCrossings = 8;
        const double half = kZeroCrossings / cutoff;
        const int lo = std::max (0, (int) std::ceil (pos - half));
        const int hi = std::min (len - 1, (int) std::floor (pos + half));

        double sum = 0.0;
        for (int k = lo; k <= hi; ++k)
        {
            const double t = pos - k;
            const double arg = kPi * cutoff * t;
            const double sinc = std::abs (arg) < 1.0e-9 ? 1.0 : std::sin (arg) / arg;
            const double window = 0.5 + 0.5 * std::cos (kPi * t / half);
            sum += (double) x[k] * cutoff * sinc * window;
        }

        return sum;
    }

    /**
        Stretches source samples [start, start + length) to one kTableSize cycle. With fadeEdges the cycle's
        end is crossfaded into the audio just before its start (or its start into the audio just after its
        end), so it loops without a click.
    */
    void stretchCycle (const SampleSource& src, double start, double length, float* out, bool fadeEdges)
    {
        const float* x = src.audio.data();
        const int len = (int) src.audio.size();
        const double step = length / kTableSize;
        const double cutoff = std::min (1.0, 1.0 / step);
        auto read = [&] (double p) { return readSinc (x, len, p, cutoff); };

        for (int i = 0; i < kTableSize; ++i)
            out[i] = (float) read (start + i * step);

        if (! fadeEdges)
            return;

        constexpr int fade = kTableSize / 32;
        auto ease = [] (double lin) { return 0.5 - 0.5 * std::cos (kPi * lin); };

        if (start >= fade * step)
        {
            for (int i = kTableSize - fade; i < kTableSize; ++i)
            {
                const double u = ease ((double) (i - (kTableSize - fade)) / fade);
                out[i] = (float) ((1.0 - u) * out[i] + u * read (start + i * step - length));
            }
        }
        else if (start + length + fade * step < len)
        {
            for (int i = 0; i < fade; ++i)
            {
                const double u = ease (1.0 - (double) i / fade);
                out[i] = (float) ((1.0 - u) * out[i] + u * read (start + i * step + length));
            }
        }
    }

    struct Span
    {
        int begin = 0, end = 0;
        float peak = 0.0f;
    };

    /** The part of the audio louder than -40 dB of its peak. */
    Span audibleSpan (const std::vector<float>& x)
    {
        Span s;
        for (auto v : x)
            s.peak = std::max (s.peak, std::abs (v));

        if (s.peak <= 0.0f)
            return s;

        const float gate = s.peak * 0.01f;
        int first = 0, last = (int) x.size() - 1;
        while (first < last && std::abs (x[(size_t) first]) <= gate)
            ++first;
        while (last > first && std::abs (x[(size_t) last]) <= gate)
            --last;

        s.begin = first;
        s.end = last + 1;
        return s;
    }

    //==========================================================================
    // Pitch: YIN (cumulative mean normalized difference), with the correlation done by FFT.

    struct PitchFrame
    {
        double centre = 0.0; // sample position of the analysis window's centre
        double period = 0.0; // in samples
        bool voiced = false;
    };

    std::vector<PitchFrame> trackPitch (const std::vector<float>& x, double sampleRate, Span span, int maxWindows)
    {
        std::vector<PitchFrame> frames;

        const int minPeriod = std::max (2, (int) std::floor (sampleRate / 2000.0));
        int maxPeriod = std::max (minPeriod + 4, (int) std::ceil (sampleRate / 20.0));
        int window = std::max (1024, nextPowerOfTwo (maxPeriod));

        const int avail = span.end - span.begin;
        if (avail < window + maxPeriod)
        {
            maxPeriod = std::min (maxPeriod, avail / 2);
            window = avail - maxPeriod;
            if (maxPeriod < 2 * minPeriod || window < 64)
                return frames;
        }

        const int n = nextPowerOfTwo (window + maxPeriod);
        const FFT fft (n);
        const int room = avail - window - maxPeriod;
        const int hop = std::max (window / 4, room / std::max (1, maxWindows) + 1);
        const double gateRms = span.peak * 0.01;

        std::vector<Complex> a ((size_t) n), b ((size_t) n);
        std::vector<double> prefix ((size_t) (window + maxPeriod + 1));
        std::vector<double> cmnd ((size_t) maxPeriod + 1);

        for (int t = span.begin; t <= span.begin + room; t += hop)
        {
            std::fill (a.begin(), a.end(), Complex {});
            std::fill (b.begin(), b.end(), Complex {});
            double e1 = 0.0;
            for (int j = 0; j < window; ++j)
            {
                const double v = x[(size_t) (t + j)];
                a[(size_t) j] = v;
                e1 += v * v;
            }
            prefix[0] = 0.0;
            for (int j = 0; j < window + maxPeriod; ++j)
            {
                const double v = x[(size_t) (t + j)];
                b[(size_t) j] = v;
                prefix[(size_t) j + 1] = prefix[(size_t) j] + v * v;
            }

            fft.transform (a.data(), false);
            fft.transform (b.data(), false);
            for (int k = 0; k < n; ++k)
                a[(size_t) k] = std::conj (a[(size_t) k]) * b[(size_t) k];
            fft.transform (a.data(), true);

            // d(tau) = sum (x[j] - x[j + tau])^2; cmnd(tau) = d(tau) * tau / sum of d(1..tau)
            double running = 0.0;
            cmnd[0] = 1.0;
            for (int tau = 1; tau <= maxPeriod; ++tau)
            {
                const double r = a[(size_t) tau].real() / n;
                const double d = std::max (0.0, e1 + (prefix[(size_t) (tau + window)] - prefix[(size_t) tau]) - 2.0 * r);
                running += d;
                cmnd[(size_t) tau] = running > 0.0 ? d * tau / running : 1.0;
            }

            int best = -1;
            for (int tau = minPeriod; tau < maxPeriod; ++tau)
            {
                if (cmnd[(size_t) tau] < 0.15)
                {
                    while (tau + 1 < maxPeriod && cmnd[(size_t) tau + 1] < cmnd[(size_t) tau])
                        ++tau;
                    best = tau;
                    break;
                }
            }
            if (best < 0)
            {
                best = minPeriod;
                for (int tau = minPeriod; tau < maxPeriod; ++tau)
                    if (cmnd[(size_t) tau] < cmnd[(size_t) best])
                        best = tau;
            }

            double period = best;
            if (best > 1 && best < maxPeriod)
            {
                const double p = cmnd[(size_t) best - 1], q = cmnd[(size_t) best], r = cmnd[(size_t) best + 1];
                const double denom = p - 2.0 * q + r;
                if (denom > 1.0e-12)
                    period += std::clamp (0.5 * (p - r) / denom, -1.0, 1.0);
            }

            PitchFrame f;
            f.centre = t + window * 0.5;
            f.period = period;
            f.voiced = cmnd[(size_t) best] < 0.35 && std::sqrt (e1 / window) > gateRms;
            frames.push_back (f);
        }

        return frames;
    }

    double median (std::vector<double> v)
    {
        if (v.empty())
            return 0.0;
        std::sort (v.begin(), v.end());
        const size_t m = v.size() / 2;
        return v.size() % 2 == 1 ? v[m] : 0.5 * (v[m - 1] + v[m]);
    }

    /** The cycle length across the file: voiced frames, median-filtered against octave jumps. */
    struct PitchMap
    {
        std::vector<double> centres, periods;

        bool empty() const noexcept { return periods.empty(); }

        double periodAt (double pos) const
        {
            if (pos <= centres.front())
                return periods.front();
            if (pos >= centres.back())
                return periods.back();

            const auto it = std::upper_bound (centres.begin(), centres.end(), pos);
            const size_t i = (size_t) (it - centres.begin());
            const double t = (pos - centres[i - 1]) / (centres[i] - centres[i - 1]);
            return periods[i - 1] + (periods[i] - periods[i - 1]) * t;
        }
    };

    PitchMap buildPitchMap (const std::vector<PitchFrame>& frames)
    {
        PitchMap map;
        std::vector<double> raw;
        for (auto& f : frames)
            if (f.voiced)
            {
                map.centres.push_back (f.centre);
                raw.push_back (f.period);
            }

        for (size_t i = 0; i < raw.size(); ++i)
        {
            const size_t lo = i >= 2 ? i - 2 : 0, hi = std::min (raw.size(), i + 3);
            map.periods.push_back (median (std::vector<double> (raw.begin() + (long) lo, raw.begin() + (long) hi)));
        }

        return map;
    }

    //==========================================================================
    struct Segment
    {
        double start = 0.0, length = 0.0;
    };

    /** Back-to-back cycles of one length from the start of the span. With `fileEnd`, the last cycle may run
        into the quiet tail of the file (it just has to start before the span ends). */
    std::vector<Segment> constantSegments (Span span, double period, int fileEnd = -1)
    {
        std::vector<Segment> out;
        const double limit = fileEnd >= 0 ? (double) fileEnd : span.end + 0.5;
        for (double s = span.begin; s + period <= limit && s < span.end; s += period)
            out.push_back ({ s, period });
        if (out.empty())
            out.push_back ({ (double) span.begin, period });
        return out;
    }

    std::vector<Segment> followSegments (Span span, const PitchMap& map)
    {
        std::vector<Segment> out;
        for (double s = span.begin;;)
        {
            double p = map.periodAt (s);
            p = map.periodAt (s + 0.5 * p);
            if (s + p > span.end + 0.5 || p < 2.0)
                break;
            out.push_back ({ s, p });
            s += p;
        }
        if (out.empty())
            out.push_back ({ (double) span.begin, map.periodAt (span.begin) });
        return out;
    }

    /** Fractional position of the upward zero crossing nearest `target` within +-radius, or -1. */
    double nearestUpwardCrossing (const std::vector<float>& x, double target, double radius)
    {
        const int lo = std::max (1, (int) std::floor (target - radius));
        const int hi = std::min ((int) x.size() - 1, (int) std::ceil (target + radius));
        double best = -1.0, bestDistance = 1.0e300;

        for (int i = lo; i <= hi; ++i)
        {
            const float p = x[(size_t) i - 1], q = x[(size_t) i];
            if (p < 0.0f && q >= 0.0f)
            {
                const double pos = (i - 1) + (double) -p / ((double) q - p);
                const double distance = std::abs (pos - target);
                if (distance < bestDistance)
                {
                    bestDistance = distance;
                    best = pos;
                }
            }
        }

        return best;
    }

    std::vector<Segment> zeroSnapSegments (const std::vector<float>& x, Span span, const PitchMap& map)
    {
        std::vector<Segment> out;
        const double firstPeriod = map.periodAt (span.begin);
        double s = nearestUpwardCrossing (x, span.begin + 0.5 * firstPeriod, 0.5 * firstPeriod);
        if (s < 0.0)
            s = span.begin;

        while (true)
        {
            const double p = map.periodAt (s + 0.5 * map.periodAt (s));
            if (p < 2.0)
                break;
            const double target = s + p;
            double next = nearestUpwardCrossing (x, target, 0.25 * p);
            if (next < 0.0 || next - s < 0.5 * p)
                next = target;
            if (next > span.end + 0.5)
                break;
            out.push_back ({ s, next - s });
            s = next;
        }

        if (out.empty())
            out.push_back ({ s, firstPeriod });
        return out;
    }

    /** Keeps `count` evenly spaced items (the first and the last among them). */
    template <typename T>
    std::vector<T> thinOut (const std::vector<T>& items, int count)
    {
        if ((int) items.size() <= count || count <= 0)
            return items;

        std::vector<T> out;
        out.reserve ((size_t) count);
        for (int k = 0; k < count; ++k)
        {
            const double pos = count > 1 ? (double) k * (double) (items.size() - 1) / (count - 1) : 0.0;
            out.push_back (items[(size_t) std::llround (pos)]);
        }
        return out;
    }

    /** One cycle from the harmonics at the local pitch: a Hann window over two cycles, stretched to 2 * kTableSize. */
    void resynthesizeCycle (const SampleSource& src, const Segment& seg, float* out, const FFT& fft2, const FFT& fft1,
                            std::vector<Complex>& buf2, std::vector<Complex>& buf1)
    {
        const int len = (int) src.audio.size();
        const double windowLength = 2.0 * seg.length;
        double start = seg.start;
        if (start + windowLength > len)
            start = std::max (0.0, seg.start - seg.length);

        constexpr int n2 = 2 * kTableSize;
        const double step = windowLength / n2;
        const double cutoff = std::min (1.0, 1.0 / step);

        for (int j = 0; j < n2; ++j)
        {
            const double hann = 0.5 - 0.5 * std::cos (kTwoPi * j / n2);
            buf2[(size_t) j] = readSinc (src.audio.data(), len, start + j * step, cutoff) * hann;
        }

        fft2.transform (buf2.data(), false);

        // With the window over exactly two cycles, harmonic h sits in bin 2h with no leakage from its neighbours,
        // and the window's gain of 1/2 makes that bin equal to the h-th bin of one cycle's transform.
        std::fill (buf1.begin(), buf1.end(), Complex {});
        for (int h = 1; h < kTableSize / 2; ++h)
        {
            buf1[(size_t) h] = buf2[(size_t) (2 * h)];
            buf1[(size_t) (kTableSize - h)] = std::conj (buf2[(size_t) (2 * h)]);
        }

        fft1.transform (buf1.data(), true);
        for (int i = 0; i < kTableSize; ++i)
            out[i] = (float) (buf1[(size_t) i].real() / kTableSize);
    }

    /** One frame from a snippet's magnitude spectrum: bin k becomes harmonic k, with fixed phases per harmonic. */
    void spectralFrame (const SampleSource& src, int start, int size, float* out, const FFT& fftN, const FFT& fft1,
                        std::vector<Complex>& bufN, std::vector<Complex>& buf1)
    {
        const int len = (int) src.audio.size();
        for (int j = 0; j < size; ++j)
        {
            const int i = start + j;
            const double hann = 0.5 - 0.5 * std::cos (kTwoPi * j / size);
            bufN[(size_t) j] = (i >= 0 && i < len ? (double) src.audio[(size_t) i] : 0.0) * hann;
        }

        fftN.transform (bufN.data(), false);

        std::fill (buf1.begin(), buf1.end(), Complex {});
        const int limit = std::min (size / 2 - 1, kTableSize / 2 - 1);
        for (int k = 1; k <= limit; ++k)
        {
            // Phases are the same in every frame, so neighbouring frames blend smoothly.
            const double phase = kTwoPi * (hash32 ((uint32_t) k * 2654435761u) / 4294967296.0);
            const Complex c = std::polar (std::abs (bufN[(size_t) k]), phase);
            buf1[(size_t) k] = c;
            buf1[(size_t) (kTableSize - k)] = std::conj (c);
        }

        fft1.transform (buf1.data(), true);
        for (int i = 0; i < kTableSize; ++i)
            out[i] = (float) (buf1[(size_t) i].real() / kTableSize);
    }

    //==========================================================================
    const char kBase64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

    std::string toBase64 (const uint8_t* data, size_t size)
    {
        std::string out;
        out.reserve ((size + 2) / 3 * 4);
        for (size_t i = 0; i < size; i += 3)
        {
            const uint32_t b0 = data[i];
            const uint32_t b1 = i + 1 < size ? data[i + 1] : 0;
            const uint32_t b2 = i + 2 < size ? data[i + 2] : 0;
            const uint32_t v = (b0 << 16) | (b1 << 8) | b2;
            out += kBase64[(v >> 18) & 63];
            out += kBase64[(v >> 12) & 63];
            out += i + 1 < size ? kBase64[(v >> 6) & 63] : '=';
            out += i + 2 < size ? kBase64[v & 63] : '=';
        }
        return out;
    }

    bool fromBase64 (const std::string& text, std::vector<uint8_t>& out)
    {
        int table[256];
        std::fill (std::begin (table), std::end (table), -1);
        for (int i = 0; i < 64; ++i)
            table[(unsigned char) kBase64[i]] = i;

        out.clear();
        out.reserve (text.size() / 4 * 3);
        uint32_t acc = 0;
        int bits = 0;
        for (char ch : text)
        {
            if (ch == '=')
                break;
            const int v = table[(unsigned char) ch];
            if (v < 0)
                return false;
            acc = (acc << 6) | (uint32_t) v;
            bits += 6;
            if (bits >= 8)
            {
                bits -= 8;
                out.push_back ((uint8_t) ((acc >> bits) & 0xff));
            }
        }
        return true;
    }

    std::vector<std::string> split (const std::string& s, char sep)
    {
        std::vector<std::string> parts;
        size_t start = 0;
        while (true)
        {
            const auto end = s.find (sep, start);
            parts.push_back (s.substr (start, end == std::string::npos ? std::string::npos : end - start));
            if (end == std::string::npos)
                break;
            start = end + 1;
        }
        return parts;
    }
} // namespace

//==============================================================================
const char* importModeName (ImportMode m)
{
    switch (m)
    {
        case ImportMode::PitchAverage:      return "Pitch average";
        case ImportMode::PitchFollow:       return "Pitch follow";
        case ImportMode::ZeroSnap:          return "Zero snap";
        case ImportMode::FrequencyEstimate: return "Frequency estimate";
        case ImportMode::Fixed:             return "Fixed";
        case ImportMode::Fft256:            return "FFT 256";
        case ImportMode::Fft512:            return "FFT 512";
        case ImportMode::Fft1024:           return "FFT 1024";
        case ImportMode::Fft2048:           return "FFT 2048";
        case ImportMode::SingleCycle:       return "Single cycle";
    }
    return "";
}

const char* importModeShortName (ImportMode m)
{
    switch (m)
    {
        case ImportMode::PitchAverage:      return "pitch avg";
        case ImportMode::PitchFollow:       return "pitch follow";
        case ImportMode::ZeroSnap:          return "zero snap";
        case ImportMode::FrequencyEstimate: return "freq est";
        case ImportMode::Fixed:             return "fixed";
        case ImportMode::Fft256:            return "FFT 256";
        case ImportMode::Fft512:            return "FFT 512";
        case ImportMode::Fft1024:           return "FFT 1024";
        case ImportMode::Fft2048:           return "FFT 2048";
        case ImportMode::SingleCycle:       return "single cycle";
    }
    return "";
}

const char* importModeKey (ImportMode m)
{
    switch (m)
    {
        case ImportMode::PitchAverage:      return "pitchavg";
        case ImportMode::PitchFollow:       return "pitchfollow";
        case ImportMode::ZeroSnap:          return "zerosnap";
        case ImportMode::FrequencyEstimate: return "freqest";
        case ImportMode::Fixed:             return "fixed";
        case ImportMode::Fft256:            return "fft256";
        case ImportMode::Fft512:            return "fft512";
        case ImportMode::Fft1024:           return "fft1024";
        case ImportMode::Fft2048:           return "fft2048";
        case ImportMode::SingleCycle:       return "single";
    }
    return "";
}

bool importModeFromKey (const std::string& key, ImportMode& out)
{
    for (int i = 0; i < kNumImportModes; ++i)
        if (key == importModeKey ((ImportMode) i))
        {
            out = (ImportMode) i;
            return true;
        }
    return false;
}

bool isFftMode (ImportMode m) noexcept
{
    return fftSizeOf (m) > 0;
}

int fftSizeOf (ImportMode m) noexcept
{
    switch (m)
    {
        case ImportMode::Fft256:  return 256;
        case ImportMode::Fft512:  return 512;
        case ImportMode::Fft1024: return 1024;
        case ImportMode::Fft2048: return 2048;
        default:                  return 0;
    }
}

//==============================================================================
double SampleTable::value (double phase, double position) const noexcept
{
    if (numFrames <= 0 || ! std::isfinite (phase) || ! std::isfinite (position))
        return 0.0;

    const double p = (phase - std::floor (phase)) * kTableSize;
    int i0 = (int) p;
    const double t = p - i0;
    i0 &= kTableSize - 1;
    const int i1 = (i0 + 1) & (kTableSize - 1);

    const double fpos = std::clamp (position, 0.0, 1.0) * (numFrames - 1);
    const int f0 = std::min ((int) fpos, numFrames - 1);
    const int f1 = std::min (f0 + 1, numFrames - 1);
    const double u = fpos - f0;

    const float* a = frame (f0);
    const double va = a[i0] + (a[i1] - a[i0]) * t;
    if (f1 == f0 || u <= 0.0)
        return va;

    const float* b = frame (f1);
    const double vb = b[i0] + (b[i1] - b[i0]) * t;
    return va + (vb - va) * u;
}

double SampleTable::level (int harmonicIndex, double position) const noexcept
{
    if (numFrames <= 0 || harmonicIndex < 0 || harmonicIndex >= kSpectralBins || ! std::isfinite (position))
        return 0.0;

    const double fpos = std::clamp (position, 0.0, 1.0) * (numFrames - 1);
    const int f0 = std::min ((int) fpos, numFrames - 1);
    const int f1 = std::min (f0 + 1, numFrames - 1);
    const double u = fpos - f0;

    const double a = spectra[(size_t) f0 * kSpectralBins + (size_t) harmonicIndex];
    const double b = spectra[(size_t) f1 * kSpectralBins + (size_t) harmonicIndex];
    return a + (b - a) * u;
}

//==============================================================================
std::shared_ptr<SampleTable> makeSampleTable (std::vector<float> waves, int numFrames)
{
    auto table = std::make_shared<SampleTable>();
    numFrames = std::max (1, numFrames);
    waves.resize ((size_t) numFrames * kTableSize, 0.0f);

    double peak = 0.0;
    for (int f = 0; f < numFrames; ++f)
    {
        float* w = waves.data() + (size_t) f * kTableSize;
        double mean = 0.0;
        for (int i = 0; i < kTableSize; ++i)
            mean += std::isfinite (w[i]) ? w[i] : 0.0f;
        mean /= kTableSize;
        for (int i = 0; i < kTableSize; ++i)
        {
            w[i] = std::isfinite (w[i]) ? (float) (w[i] - mean) : 0.0f;
            peak = std::max (peak, (double) std::abs (w[i]));
        }
    }

    if (peak > 1.0e-9)
        for (auto& v : waves)
            v = (float) (v / peak);

    table->numFrames = numFrames;
    table->waves = std::move (waves);
    table->spectra.assign ((size_t) numFrames * kSpectralBins, 0.0f);
    table->serial = serialCounter.fetch_add (1);

    const FFT fft (kTableSize);
    std::vector<Complex> buf ((size_t) kTableSize);
    for (int f = 0; f < numFrames; ++f)
    {
        const float* w = table->frame (f);
        for (int i = 0; i < kTableSize; ++i)
            buf[(size_t) i] = Complex (w[i], 0.0);
        fft.transform (buf.data(), false);

        float* amps = table->spectra.data() + (size_t) f * kSpectralBins;
        for (int h = 1; h <= kSpectralBins; ++h)
            amps[h - 1] = (float) (2.0 * std::abs (buf[(size_t) h]) / kTableSize);
    }

    return table;
}

double estimatePeriod (const std::vector<float>& audio, double sampleRate)
{
    const auto span = audibleSpan (audio);
    if (span.end <= span.begin)
        return 0.0;

    std::vector<double> periods;
    for (auto& f : trackPitch (audio, sampleRate, span, 400))
        if (f.voiced)
            periods.push_back (f.period);

    return median (periods);
}

double samplesForNoteName (const std::string& text, double sampleRate)
{
    std::string s;
    for (char ch : text)
        if (ch != ' ')
            s += ch;
    if (s.size() < 2 || sampleRate <= 0.0)
        return 0.0;

    static const int semitones[] = { 9, 11, 0, 2, 4, 5, 7 }; // A B C D E F G
    const char letter = (char) std::toupper ((unsigned char) s[0]);
    if (letter < 'A' || letter > 'G')
        return 0.0;

    int semitone = semitones[letter - 'A'];
    size_t i = 1;
    if (s[i] == '#') { ++semitone; ++i; }
    else if (s[i] == 'b') { --semitone; ++i; }

    if (i >= s.size())
        return 0.0;

    bool negative = false;
    if (s[i] == '-') { negative = true; ++i; }
    if (i >= s.size())
        return 0.0;

    int octave = 0;
    for (; i < s.size(); ++i)
    {
        if (! std::isdigit ((unsigned char) s[i]))
            return 0.0;
        octave = octave * 10 + (s[i] - '0');
    }
    if (negative)
        octave = -octave;

    const int midi = (octave + 2) * 12 + semitone; // middle C (C3) = 60
    const double frequency = 440.0 * std::pow (2.0, (midi - 69) / 12.0);
    return sampleRate / frequency;
}

ImportResult importSample (SampleSourcePtr source, const ImportSettings& settings)
{
    ImportResult result;
    if (source == nullptr || source->audio.empty())
    {
        result.error = "No audio";
        return result;
    }

    const auto& src = *source;
    const auto& x = src.audio;
    const int maxFrames = std::clamp (settings.maxFrames, 1, kMaxFrames);
    const ImportMode mode = settings.mode;

    std::vector<float> waves;
    int frames = 0;
    double cycleSum = 0.0;

    auto addSegments = [&] (const std::vector<Segment>& all, bool fadeEdges, bool resynthesize)
    {
        const auto segs = thinOut (all, maxFrames);
        frames = (int) segs.size();
        waves.assign ((size_t) frames * kTableSize, 0.0f);

        const FFT fft2 (2 * kTableSize), fft1 (kTableSize);
        std::vector<Complex> buf2 ((size_t) (2 * kTableSize)), buf1 ((size_t) kTableSize);

        for (int f = 0; f < frames; ++f)
        {
            float* out = waves.data() + (size_t) f * kTableSize;
            if (resynthesize)
                resynthesizeCycle (src, segs[(size_t) f], out, fft2, fft1, buf2, buf1);
            else
                stretchCycle (src, segs[(size_t) f].start, segs[(size_t) f].length, out, fadeEdges);
            cycleSum += segs[(size_t) f].length;
        }
    };

    if (mode == ImportMode::SingleCycle)
    {
        frames = 1;
        waves.assign ((size_t) kTableSize, 0.0f);
        stretchCycle (src, 0.0, (double) x.size(), waves.data(), false);
        cycleSum = (double) x.size();
    }
    else
    {
        auto span = audibleSpan (x);
        if (span.end <= span.begin)
        {
            result.error = "Silent";
            return result;
        }

        if (mode == ImportMode::Fixed)
        {
            const int size = std::clamp (settings.fixedSize, 16, 16384);
            span.begin = span.begin / size * size; // keep the file's own cycle alignment
            addSegments (constantSegments (span, (double) size, (int) x.size()), false, false);
        }
        else if (isFftMode (mode))
        {
            const int size = fftSizeOf (mode);
            std::vector<int> starts;
            for (int s = span.begin / size * size; s + size <= (int) x.size() && s < span.end; s += size)
                starts.push_back (s);
            if (starts.empty())
                starts.push_back (span.begin);
            starts = thinOut (starts, maxFrames);

            frames = (int) starts.size();
            waves.assign ((size_t) frames * kTableSize, 0.0f);
            const FFT fftN (size), fft1 (kTableSize);
            std::vector<Complex> bufN ((size_t) size), buf1 ((size_t) kTableSize);
            for (int f = 0; f < frames; ++f)
                spectralFrame (src, starts[(size_t) f], size, waves.data() + (size_t) f * kTableSize, fftN, fft1, bufN, buf1);
            cycleSum = (double) size * frames;
        }
        else
        {
            // Pitch modes. Averaging needs fewer windows than a map that follows the pitch.
            const auto track = trackPitch (x, src.sampleRate, span, mode == ImportMode::PitchAverage ? 400 : 1500);
            const auto map = buildPitchMap (track);
            if (map.empty())
            {
                result.error = "No pitch detected";
                return result;
            }

            switch (mode)
            {
                case ImportMode::PitchAverage:
                    addSegments (constantSegments (span, median (map.periods)), true, false);
                    break;
                case ImportMode::PitchFollow:
                    addSegments (followSegments (span, map), true, false);
                    break;
                case ImportMode::ZeroSnap:
                    addSegments (zeroSnapSegments (x, span, map), false, false);
                    break;
                case ImportMode::FrequencyEstimate:
                    addSegments (followSegments (span, map), false, true);
                    break;
                default:
                    break;
            }
        }
    }

    if (frames <= 0)
    {
        result.error = "Nothing to import";
        return result;
    }

    auto table = makeSampleTable (std::move (waves), frames);
    table->name = src.name;
    table->mode = mode;
    table->samplesPerCycle = cycleSum / frames;
    table->fixedSize = std::clamp (settings.fixedSize, 16, 16384);
    table->source = std::move (source);
    result.table = std::move (table);
    return result;
}

ImportResult importSingleCycles (const std::vector<SampleSourcePtr>& sources, const std::string& name)
{
    ImportResult result;
    std::vector<float> waves;
    int frames = 0;
    double cycleSum = 0.0;

    for (auto& s : sources)
    {
        if (s == nullptr || s->audio.empty() || frames >= kMaxFrames)
            continue;
        waves.resize ((size_t) (frames + 1) * kTableSize);
        stretchCycle (*s, 0.0, (double) s->audio.size(), waves.data() + (size_t) frames * kTableSize, false);
        cycleSum += (double) s->audio.size();
        ++frames;
    }

    if (frames == 0)
    {
        result.error = "No audio";
        return result;
    }

    auto table = makeSampleTable (std::move (waves), frames);
    table->name = name;
    table->mode = ImportMode::SingleCycle;
    table->samplesPerCycle = cycleSum / frames;
    result.table = std::move (table);
    return result;
}

//==============================================================================
std::string sampleTableToString (const SampleTable& table)
{
    std::vector<uint8_t> bytes ((size_t) table.numFrames * kTableSize * 2);
    for (size_t i = 0; i < table.waves.size() && 2 * i + 1 < bytes.size(); ++i)
    {
        const auto v = (int16_t) std::lround (std::clamp (table.waves[i], -1.0f, 1.0f) * 32767.0f);
        bytes[2 * i] = (uint8_t) (v & 0xff);
        bytes[2 * i + 1] = (uint8_t) ((v >> 8) & 0xff);
    }

    std::ostringstream s;
    s << "FD2S1|" << table.numFrames << '|' << importModeKey (table.mode) << '|' << table.samplesPerCycle << '|'
      << table.fixedSize << '|' << toBase64 ((const uint8_t*) table.name.data(), table.name.size()) << '|'
      << toBase64 (bytes.data(), bytes.size());
    return s.str();
}

SampleTablePtr sampleTableFromString (const std::string& text)
{
    const auto parts = split (text, '|');
    if (parts.size() != 7 || parts[0] != "FD2S1")
        return nullptr;

    const int frames = std::atoi (parts[1].c_str());
    if (frames < 1 || frames > kMaxFrames)
        return nullptr;

    std::vector<uint8_t> bytes, nameBytes;
    if (! fromBase64 (parts[6], bytes) || bytes.size() != (size_t) frames * kTableSize * 2 || ! fromBase64 (parts[5], nameBytes))
        return nullptr;

    std::vector<float> waves ((size_t) frames * kTableSize);
    for (size_t i = 0; i < waves.size(); ++i)
    {
        const auto v = (int16_t) (bytes[2 * i] | (bytes[2 * i + 1] << 8));
        waves[i] = (float) v / 32767.0f;
    }

    auto table = makeSampleTable (std::move (waves), frames);
    ImportMode mode = ImportMode::PitchAverage;
    importModeFromKey (parts[2], mode);
    table->mode = mode;
    table->samplesPerCycle = std::atof (parts[3].c_str());
    table->fixedSize = std::clamp (std::atoi (parts[4].c_str()), 16, 16384);
    table->name.assign (nameBytes.begin(), nameBytes.end());
    return table;
}

} // namespace fd2
