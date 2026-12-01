#include "Renderer.h"

#include "FFT.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <thread>

namespace fd2
{

void Wavetable::allocate (int frames)
{
    numFrames = frames;
    size_t offset = 0;

    for (int level = 0; level < kNumMipLevels; ++level)
    {
        levelOffset[(size_t) level] = offset;
        offset += (size_t) frames * (size_t) (size (level) + 1);
    }

    data.assign (offset, 0.0f);
}

int Wavetable::levelForFrequency (double frequency, double sampleRate) noexcept
{
    if (frequency <= 0.0 || sampleRate <= 0.0)
        return 0;

    const double ratio = (double) kMaxHarmonic * frequency / (0.5 * sampleRate);
    if (ratio <= 1.0)
        return 0;

    const int level = (int) std::ceil (std::log2 (ratio));
    return std::clamp (level, 0, kNumMipLevels - 1);
}

namespace
{
    using Complex = std::complex<double>;

    inline double sanitize (double v) noexcept
    {
        if (! std::isfinite (v))
            return 0.0;
        return std::clamp (v, -1.0e4, 1.0e4);
    }

    /** One FFT per power-of-two size from 64 to kTableSize, built once and shared (transform is const). */
    const FFT& fftFor (int size)
    {
        static const std::vector<FFT> ffts = []
        {
            std::vector<FFT> v;
            for (int s = 64; s <= kTableSize; s *= 2)
                v.emplace_back (s);
            return v;
        }();

        int index = 0;
        for (int s = 64; s < size; s *= 2)
            ++index;
        return ffts[(size_t) index];
    }

    /** Runs fn (begin, end) over [0, count) split across a few threads. */
    template <typename Fn>
    void parallelFor (int count, Fn&& fn)
    {
        const unsigned hardware = std::thread::hardware_concurrency();
        int threads = std::clamp ((int) (hardware > 1 ? hardware - 1 : 1), 1, 8);
        threads = std::min (threads, std::max (1, count / 8));

        if (threads <= 1)
        {
            fn (0, count);
            return;
        }

        std::vector<std::thread> pool;
        const int chunk = (count + threads - 1) / threads;

        for (int t = 0; t < threads; ++t)
        {
            const int begin = t * chunk;
            const int end = std::min (count, begin + chunk);
            if (begin < end)
                pool.emplace_back ([&fn, begin, end] { fn (begin, end); });
        }

        for (auto& th : pool)
            th.join();
    }

    constexpr double twoPi = 6.283185307179586;

    inline double wrapPhase (double p) noexcept
    {
        return p - std::floor (p);
    }

    /** Sum of sines: wave[i] = sum over h of amps[h-1] * sin(2 pi (h i / kTableSize + phases[h-1])).
        phases (kDrawnHarmonics values) may be null: all 0. */
    void synthesize (std::vector<Complex>& buf, const double* amps, int numAmps, double* wave, const double* phases)
    {
        std::fill (buf.begin(), buf.end(), Complex {});
        const int limit = std::min (numAmps, kMaxHarmonic - 1);

        for (int h = 1; h <= limit; ++h)
        {
            const double a = sanitize (amps[h - 1]);
            Complex c (0.0, -0.5 * a);
            if (phases != nullptr && h <= kDrawnHarmonics && phases[h - 1] != 0.0)
                c *= std::polar (1.0, twoPi * phases[h - 1]);
            buf[(size_t) h] = c;
            buf[(size_t) (kTableSize - h)] = std::conj (c);
        }

        fftFor (kTableSize).transform (buf.data(), true);

        for (int i = 0; i < kTableSize; ++i)
            wave[i] = buf[(size_t) i].real();
    }

    /** Magnitude and phase (0..1, 0 = a sine starting at 0) of the first `count` harmonics. */
    void analyse (std::vector<Complex>& buf, const double* wave, float* mags, float* phases, int count)
    {
        for (int i = 0; i < kTableSize; ++i)
            buf[(size_t) i] = Complex (wave[i], 0.0);

        fftFor (kTableSize).transform (buf.data(), false);

        for (int h = 1; h <= count; ++h)
        {
            const auto bin = buf[(size_t) h];
            mags[h - 1] = (float) (2.0 * std::abs (bin) / kTableSize);
            // a sin(x + p) shows up in the bin as (a/2) e^{i (p - pi/2)}
            const double p = std::abs (bin) > 1.0e-9 ? wrapPhase (std::arg (bin) / twoPi + 0.25) : 0.0;
            phases[h - 1] = p > 0.99999 ? 0.0f : (float) p; // rounding error just below 360 degrees is 0
        }
    }

    struct WaveStats
    {
        float gain = 1.0f, dc = 0.0f, rawPeak = 0.0f;
    };

    WaveStats applySafeOutput (std::vector<double>& waves, int frames, bool safe)
    {
        WaveStats s;
        double peak = 0.0;
        for (auto v : waves)
            peak = std::max (peak, std::abs (v));
        s.rawPeak = (float) peak;

        if (! safe)
            return s;

        double dcSum = 0.0;
        for (int f = 0; f < frames; ++f)
        {
            double* w = waves.data() + (size_t) f * kTableSize;
            double mean = 0.0;
            for (int i = 0; i < kTableSize; ++i)
                mean += w[i];
            mean /= kTableSize;
            for (int i = 0; i < kTableSize; ++i)
                w[i] -= mean;
            dcSum += std::abs (mean);
        }
        s.dc = (float) (dcSum / frames);

        peak = 0.0;
        for (auto v : waves)
            peak = std::max (peak, std::abs (v));

        if (peak > 1.0e-9)
        {
            const double g = 1.0 / peak;
            for (auto& v : waves)
                v *= g;
            s.gain = (float) g;
        }

        return s;
    }

    void decimate (const std::vector<double>& waves, std::vector<float>& out, int frames)
    {
        constexpr int step = kTableSize / kDisplaySize;
        out.resize ((size_t) frames * kDisplaySize);

        for (int f = 0; f < frames; ++f)
            for (int i = 0; i < kDisplaySize; ++i)
                out[(size_t) f * kDisplaySize + (size_t) i] = (float) waves[(size_t) f * kTableSize + (size_t) (i * step)];
    }

    /** Fills the frame-independent variable registers (phase, harmonic, rand). Drawn nodes are filled per program. */
    std::vector<double> variableRegisters (int n, bool spectral)
    {
        std::vector<double> regs ((size_t) kNumVarRegisters * (size_t) n, 0.0);
        double* phase = regs.data() + (size_t) RegPhase * n;
        double* harmonic = regs.data() + (size_t) RegHarmonic * n;
        double* rnd = regs.data() + (size_t) RegRand * n;

        for (int i = 0; i < n; ++i)
        {
            phase[i] = (double) i / n;
            harmonic[i] = spectral ? (double) (i + 1) : 1.0;
            rnd[i] = randomForIndex ((uint32_t) i);
        }

        return regs;
    }

    int registerFor (const Program& prog, uint64_t id)
    {
        if (id == 0)
            return prog.outRegister;

        auto it = prog.nodeRegister.find (id);
        return it != prog.nodeRegister.end() ? it->second : prog.outRegister;
    }

    /** The node a register shows (the same fallback as registerFor): in the formula or a sketch, else the root. */
    const Node& nodeFor (const Program& prog, const RenderRequest& rq, const NodePtr& root, uint64_t id)
    {
        if (id == 0 || prog.nodeRegister.count (id) == 0)
            return *root;

        if (auto* n = findNode (root, id))
            return *n;

        for (auto& extra : rq.extraRoots)
            if (auto* n = findNode (extra, id))
                return *n;

        return *root;
    }
} // namespace

std::vector<double> spectralPhases (const Node& subtree)
{
    std::vector<double> phases ((size_t) kDrawnHarmonics, 0.0);
    std::vector<float> loudest ((size_t) kDrawnHarmonics, -1.0f);

    for (auto* n : drawnNodes (subtree))
    {
        for (size_t h = 0; h < (size_t) kDrawnHarmonics; ++h)
        {
            const float level = h < n->levels.size() ? n->levels[h] : 0.0f;
            if (level > loudest[h])
            {
                loudest[h] = level;
                phases[h] = h < n->phases.size() ? (double) n->phases[h] : 0.0;
            }
        }
    }

    return phases;
}

std::shared_ptr<Wavetable> buildWavetable (const std::vector<double>& waves, int numFrames, bool framesDiffer)
{
    auto table = std::make_shared<Wavetable>();
    table->allocate (numFrames);

    const int framesToBuild = framesDiffer ? numFrames : 1;

    parallelFor (framesToBuild, [&] (int begin, int end)
    {
        std::vector<Complex> spectrum ((size_t) kTableSize), tmp ((size_t) kTableSize);

        for (int f = begin; f < end; ++f)
        {
            const double* w = waves.data() + (size_t) f * kTableSize;
            for (int i = 0; i < kTableSize; ++i)
                spectrum[(size_t) i] = Complex (w[i], 0.0);

            fftFor (kTableSize).transform (spectrum.data(), false);

            for (int level = 0; level < kNumMipLevels; ++level)
            {
                // Keep the harmonics this level allows, then resynthesize at the level's (smaller) size.
                const int size = Wavetable::size (level);
                const int limit = std::min (kMaxHarmonic >> level, size / 2 - 1);

                std::fill (tmp.begin(), tmp.begin() + size, Complex {});
                tmp[0] = spectrum[0];
                for (int h = 1; h <= limit; ++h)
                {
                    tmp[(size_t) h] = spectrum[(size_t) h];
                    tmp[(size_t) (size - h)] = spectrum[(size_t) (kTableSize - h)];
                }

                fftFor (size).transform (tmp.data(), true);

                float* dst = table->frame (level, f);
                for (int i = 0; i < size; ++i)
                    dst[i] = (float) (tmp[(size_t) i].real() / kTableSize);
                dst[size] = dst[0];
            }
        }
    });

    if (! framesDiffer)
        for (int level = 0; level < kNumMipLevels; ++level)
            for (int f = 1; f < numFrames; ++f)
                std::copy_n (table->frame (level, 0), Wavetable::size (level) + 1, table->frame (level, f));

    return table;
}

RenderResult render (const RenderRequest& rq)
{
    const auto startTime = std::chrono::steady_clock::now();

    RenderResult out;
    out.serial = rq.serial;
    out.mode = rq.mode;
    out.live = rq.live;

    const int frames = clampFrameCount (rq.numFrames);
    out.numFrames = frames;

    NodePtr rootPtr = rq.root ? rq.root : makeEmpty();
    const Node& root = *rootPtr;

    const Program prog = compileProgram (root, rq.params, rq.live, &rq.extraRoots);
    const bool spectral = rq.mode == Mode::Spectral;
    const int n = spectral ? kSpectralBins : kTableSize;
    const auto varRegs = variableRegisters (n, spectral);

    const int outReg = prog.outRegister;
    const int audioReg = registerFor (prog, rq.audioNodeId);
    const int viewReg = registerFor (prog, rq.viewNodeId);

    out.viewNodeId = (rq.viewNodeId != 0 && prog.nodeRegister.count (rq.viewNodeId) > 0) ? rq.viewNodeId : root.id;
    out.usesFrame = prog.usesFrame;
    out.liveMask = prog.liveMask;

    for (auto& [id, reg] : prog.nodeRegister)
        out.thumbnails[id].assign ((size_t) frames * kThumbSize, 0.0f);

    std::vector<double> audioWaves ((size_t) frames * kTableSize, 0.0);
    std::vector<double> outputWaves ((size_t) frames * kTableSize, 0.0);
    std::vector<double> viewWaves ((size_t) frames * kTableSize, 0.0);
    out.viewHarmonics.assign ((size_t) frames * kViewHarmonics, 0.0f);
    out.viewPhases.assign ((size_t) frames * kViewHarmonics, 0.0f);

    // Spectral mode: the phase of each harmonic comes from the drawn nodes (see spectralPhases).
    std::vector<double> audioPhases, outputPhases, viewPhaseTable;
    if (spectral)
    {
        audioPhases = spectralPhases (nodeFor (prog, rq, rootPtr, rq.audioNodeId));
        outputPhases = spectralPhases (root);
        viewPhaseTable = spectralPhases (nodeFor (prog, rq, rootPtr, rq.viewNodeId));
    }

    const int framesToCompute = prog.usesFrame ? frames : 1;

    parallelFor (framesToCompute, [&] (int begin, int end)
    {
        std::vector<double> regs ((size_t) prog.numRegisters * (size_t) n, 0.0);
        std::copy (varRegs.begin(), varRegs.end(), regs.begin());
        fillDrawnRegisters (prog, regs.data(), n, spectral);
        std::vector<Complex> buf ((size_t) kTableSize);

        auto extract = [&] (int reg, double* dest, const std::vector<double>& phases)
        {
            const double* src = regs.data() + (size_t) reg * n;

            if (spectral)
                synthesize (buf, src, n, dest, phases.data());
            else
                for (int i = 0; i < kTableSize; ++i)
                    dest[i] = sanitize (src[i]);
        };

        for (int f = begin; f < end; ++f)
        {
            const double frameValue = frames > 1 ? (double) f / (frames - 1) : 0.0;
            std::fill_n (regs.data() + (size_t) RegFrame * n, n, frameValue);

            runProgram (prog, regs.data(), n, spectral);

            double* audio = audioWaves.data() + (size_t) f * kTableSize;
            double* output = outputWaves.data() + (size_t) f * kTableSize;
            double* view = viewWaves.data() + (size_t) f * kTableSize;

            extract (audioReg, audio, audioPhases);
            if (outReg == audioReg && outputPhases == audioPhases) std::copy_n (audio, kTableSize, output); else extract (outReg, output, outputPhases);
            if (viewReg == audioReg && viewPhaseTable == audioPhases) std::copy_n (audio, kTableSize, view);
            else if (viewReg == outReg && viewPhaseTable == outputPhases) std::copy_n (output, kTableSize, view);
            else extract (viewReg, view, viewPhaseTable);

            float* harm = out.viewHarmonics.data() + (size_t) f * kViewHarmonics;
            float* phase = out.viewPhases.data() + (size_t) f * kViewHarmonics;
            if (spectral)
            {
                const double* amps = regs.data() + (size_t) viewReg * n;
                for (int h = 1; h <= kViewHarmonics; ++h)
                {
                    const double a = sanitize (amps[h - 1]);
                    harm[h - 1] = (float) std::abs (a);
                    const double p = h <= kDrawnHarmonics ? viewPhaseTable[(size_t) (h - 1)] : 0.0;
                    phase[h - 1] = (float) wrapPhase (a < 0.0 ? p + 0.5 : p);
                }
            }
            else
            {
                analyse (buf, view, harm, phase, kViewHarmonics);
            }

            for (auto& [id, reg] : prog.nodeRegister)
            {
                const double* src = regs.data() + (size_t) reg * n;
                float* thumb = out.thumbnails.at (id).data() + (size_t) f * kThumbSize;
                const int span = spectral ? kDrawnHarmonics : n;

                for (int i = 0; i < kThumbSize; ++i)
                    thumb[i] = (float) sanitize (src[(size_t) (i * span / kThumbSize)]);
            }
        }
    });

    if (framesToCompute == 1)
    {
        for (int f = 1; f < frames; ++f)
        {
            std::copy_n (audioWaves.data(), kTableSize, audioWaves.data() + (size_t) f * kTableSize);
            std::copy_n (outputWaves.data(), kTableSize, outputWaves.data() + (size_t) f * kTableSize);
            std::copy_n (viewWaves.data(), kTableSize, viewWaves.data() + (size_t) f * kTableSize);
            std::copy_n (out.viewHarmonics.data(), kViewHarmonics, out.viewHarmonics.data() + (size_t) f * kViewHarmonics);
            std::copy_n (out.viewPhases.data(), kViewHarmonics, out.viewPhases.data() + (size_t) f * kViewHarmonics);

            for (auto& [id, thumb] : out.thumbnails)
                std::copy_n (thumb.data(), kThumbSize, thumb.data() + (size_t) f * kThumbSize);
        }
    }

    const auto stats = applySafeOutput (audioWaves, frames, rq.safeOutput);
    out.outputGain = stats.gain;
    out.outputDc = stats.dc;
    out.rawPeak = stats.rawPeak;
    out.silent = stats.rawPeak < 1.0e-6f;

    if (outReg == audioReg)
        outputWaves = audioWaves;
    else
        applySafeOutput (outputWaves, frames, rq.safeOutput);

    decimate (viewWaves, out.viewFrames, frames);
    decimate (outputWaves, out.outputFrames, frames);

    for (auto v : out.viewFrames)
        out.viewPeak = std::max (out.viewPeak, std::abs (v));

    if (rq.buildTable)
        out.table = buildWavetable (audioWaves, frames, prog.usesFrame);

    if (! rq.sweepParam.empty())
    {
        std::vector<double> sweepWaves ((size_t) kSweepSteps * kTableSize, 0.0);

        parallelFor (kSweepSteps, [&] (int begin, int end)
        {
            std::vector<Complex> buf ((size_t) kTableSize);

            for (int s = begin; s < end; ++s)
            {
                auto params = rq.params;
                params[rq.sweepParam] = rq.sweepMin + (rq.sweepMax - rq.sweepMin) * s / (kSweepSteps - 1);

                const Program sweepProg = compileProgram (root, params, rq.live, &rq.extraRoots);
                std::vector<double> sweepRegs ((size_t) sweepProg.numRegisters * (size_t) n, 0.0);
                std::copy (varRegs.begin(), varRegs.end(), sweepRegs.begin());
                fillDrawnRegisters (sweepProg, sweepRegs.data(), n, spectral);
                std::fill_n (sweepRegs.data() + (size_t) RegFrame * n, n, rq.sweepFrame);
                runProgram (sweepProg, sweepRegs.data(), n, spectral);

                const int reg = registerFor (sweepProg, rq.viewNodeId);
                const double* src = sweepRegs.data() + (size_t) reg * n;
                double* dest = sweepWaves.data() + (size_t) s * kTableSize;

                if (spectral)
                    synthesize (buf, src, n, dest, viewPhaseTable.data());
                else
                    for (int i = 0; i < kTableSize; ++i)
                        dest[i] = sanitize (src[i]);
            }
        });

        decimate (sweepWaves, out.sweepFrames, kSweepSteps);
    }

    out.renderMilliseconds = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - startTime).count();
    return out;
}

} // namespace fd2
