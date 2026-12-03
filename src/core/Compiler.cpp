#include "Compiler.h"

#include "FFT.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace fd2
{

double randomForIndex (uint32_t index)
{
    uint32_t x = index * 747796405u + 2891336453u;
    x ^= x >> 16; x *= 0x7feb352du;
    x ^= x >> 15; x *= 0x846ca68bu;
    x ^= x >> 16;
    return x / 4294967295.0 * 2.0 - 1.0;
}

namespace
{
    using Env = std::vector<std::pair<std::string, int>>;

    class Compiler
    {
    public:
        Compiler (Program& p, const ParamValues& pv, const LiveValues& lv) : prog (p), params (pv), live (lv), lib (Library::instance()) {}

        int compile (const Node& n, const ArgSpec* slot, const Env* env, bool record, int depth = 0)
        {
            const int reg = compileInner (n, slot, env, record, depth);

            if (record)
                prog.nodeRegister[n.id] = reg;

            return reg;
        }

    private:
        Program& prog;
        const ParamValues& params;
        const LiveValues& live;
        const Library& lib;
        std::map<double, int> constRegs;

        // What 'phase' reads (layer_fm plays its base at a pushed phase) and what 'dry' reads
        // (inside a layer's wave input, the layer's base; -1 = not inside one, so 0).
        int phaseReg = RegPhase;
        int dryReg = -1;

        static bool usesVariable (const Node& n, const char* name)
        {
            if (n.kind == NodeKind::Variable && n.name == name)
                return true;
            for (auto& c : n.children)
                if (c && usesVariable (*c, name))
                    return true;
            return false;
        }

        int newRegister() { return prog.numRegisters++; }

        int constant (double v)
        {
            if (! std::isfinite (v))
                v = 0.0;

            auto it = constRegs.find (v);
            if (it != constRegs.end())
                return it->second;

            Instr i;
            i.op = OpCode::Const;
            i.dst = newRegister();
            i.k = v;
            prog.code.push_back (i);
            constRegs[v] = i.dst;
            return i.dst;
        }

        int emit (OpCode op, int a, int b = 0, int c = 0)
        {
            Instr i;
            i.op = op;
            i.dst = newRegister();
            i.a = a;
            i.b = b;
            i.c = c;
            prog.code.push_back (i);
            return i.dst;
        }

        static const int* lookup (const Env* env, const std::string& name)
        {
            if (env != nullptr)
                for (auto& e : *env)
                    if (e.first == name)
                        return &e.second;

            return nullptr;
        }

        int compileDefault (const ArgSpec* slot, int depth)
        {
            if (slot != nullptr && slot->defaultTree != nullptr)
                return compile (*slot->defaultTree, nullptr, nullptr, false, depth + 1);

            return constant (0.0);
        }

        int compileChild (const Node& parent, size_t index, const Env* env, bool record, int depth)
        {
            const auto* slot = lib.argSpecFor (parent, index);

            if (index >= parent.children.size() || ! parent.children[index])
                return compileDefault (slot, depth);

            return compile (*parent.children[index], slot, env, record, depth + 1);
        }

        /** layer_fm(base, mod, strength, depth): the base, played at phase + strength * depth * mod. */
        int compilePhaseModulation (const Node& n, const Env* env, bool record, int depth)
        {
            // 'dry' in the modulator is the base at the unmodulated phase (self-FM), so that needs its own copy.
            const bool selfModulates = n.children.size() > 1 && n.children[1] && usesVariable (*n.children[1], "dry");
            const int outerDry = dryReg;
            if (selfModulates)
                dryReg = compileChild (n, 0, env, false, depth);
            const int mod = compileChild (n, 1, env, record, depth);
            dryReg = outerDry;

            const int strength = compileChild (n, 2, env, record, depth);
            const int amount = compileChild (n, 3, env, record, depth);
            const int push = emit (OpCode::Mul, emit (OpCode::Mul, strength, amount), mod);

            prog.usesPhase = true;
            const int outerPhase = phaseReg;
            phaseReg = emit (OpCode::Add, phaseReg, push);
            const int out = compileChild (n, 0, env, record, depth);
            phaseReg = outerPhase;
            return out;
        }

        int compileInner (const Node& n, const ArgSpec* slot, const Env* env, bool record, int depth)
        {
            if (depth > 200)
                return constant (0.0);

            if (n.bypassed && n.canBypass())
                return compileChild (n, 0, env, record, depth);

            switch (n.kind)
            {
                case NodeKind::Empty:
                    return compileDefault (slot, depth);

                case NodeKind::Number:
                    return constant (n.number);

                case NodeKind::Variable:
                case NodeKind::Param:
                {
                    if (auto* r = lookup (env, n.name))
                        return *r;

                    if (n.kind == NodeKind::Variable)
                    {
                        if (n.name == "phase")    { prog.usesPhase = true; return phaseReg; }
                        if (n.name == "frame")    { prog.usesFrame = true; return RegFrame; }
                        if (n.name == "harmonic") { prog.usesHarmonic = true; return RegHarmonic; }
                        if (n.name == "drawn")
                        {
                            // Every drawn node gets its own register, so each keeps its own drawing.
                            prog.usesDrawn = true;
                            DrawnInput input;
                            input.reg = newRegister();
                            input.levels = n.levels;
                            input.phases = n.phases;
                            input.partialLevels = n.partialLevels;
                            input.partialPhases = n.partialPhases;
                            prog.drawnInputs.push_back (std::move (input));
                            return prog.drawnInputs.back().reg;
                        }
                        if (n.name == "curve")
                        {
                            // The curve's value at each frame: one instruction reading the frame register.
                            prog.usesFrame = true;
                            auto data = std::make_shared<const fd2::Curve> (n.curve);
                            const int r = emit (OpCode::Curve, RegFrame);
                            prog.code.back().curve = data.get();
                            prog.curves.push_back (std::move (data));
                            return r;
                        }
                        if (n.name == "dry")      return dryReg >= 0 ? dryReg : constant (0.0);
                        if (n.name == "rand")     return RegRand;
                        if (n.name == "note")     { prog.liveMask |= LiveNote; return constant (live.note); }
                        if (n.name == "velocity") { prog.liveMask |= LiveVelocity; return constant (live.velocity); }
                        if (n.name == "env")      { prog.liveMask |= LiveEnv; return constant (live.env); }
                        if (n.name == "lfo")      { prog.liveMask |= LiveLfo; return constant (live.lfo); }
                        if (n.name == "wheel")    { prog.liveMask |= LiveWheel; return constant (live.wheel); }

                        if (auto* v = lib.variable (n.name))
                            return constant (v->value);
                    }

                    auto it = params.find (n.name);
                    return constant (it != params.end() ? it->second : 0.0);
                }

                case NodeKind::Operator:
                {
                    if (n.children.size() == 1)
                    {
                        const int a = compileChild (n, 0, env, record, depth);
                        return emit (n.name == "!" ? OpCode::Not : OpCode::Neg, a);
                    }

                    const int a = compileChild (n, 0, env, record, depth);
                    const int b = compileChild (n, 1, env, record, depth);

                    static const std::pair<const char*, OpCode> table[] = {
                        { "+", OpCode::Add }, { "-", OpCode::Sub }, { "*", OpCode::Mul }, { "/", OpCode::Div },
                        { "%", OpCode::Mod }, { "^", OpCode::Pow }, { "<", OpCode::Lt }, { ">", OpCode::Gt },
                        { "<=", OpCode::Le }, { ">=", OpCode::Ge }, { "==", OpCode::Eq }, { "!=", OpCode::Ne },
                        { "&&", OpCode::And }, { "||", OpCode::Or } };

                    for (auto& [sym, code] : table)
                        if (n.name == sym)
                            return emit (code, a, b);

                    return constant (0.0);
                }

                case NodeKind::Call:
                {
                    const auto* f = lib.function (n.name);
                    if (f == nullptr)
                        return constant (0.0);

                    if (f->modulatesPhase && f->args.size() >= 4)
                        return compilePhaseModulation (n, env, record, depth);

                    if (f->cycleFx != CycleFx::None)
                    {
                        int regs[4] {};
                        for (size_t i = 0; i < 4; ++i)
                            regs[i] = i < f->args.size() ? compileChild (n, i, env, record, depth) : constant (0.0);

                        const int r = emit (OpCode::CycleFx, regs[0], regs[1], regs[2]);
                        prog.code.back().e = regs[3];
                        prog.code.back().fx = f->cycleFx;
                        return r;
                    }

                    std::vector<int> argRegs;
                    argRegs.reserve (f->args.size());

                    for (size_t i = 0; i < f->args.size(); ++i)
                    {
                        // A layer's wave input sees its base as 'dry'.
                        const int outerDry = dryReg;
                        if ((int) i == f->dryInput && ! argRegs.empty())
                            dryReg = argRegs[0];
                        argRegs.push_back (compileChild (n, i, env, record, depth));
                        dryReg = outerDry;
                    }

                    if (f->isBlock())
                    {
                        Env blockEnv;
                        for (size_t i = 0; i < f->args.size(); ++i)
                            blockEnv.emplace_back (f->args[i].name, argRegs[i]);

                        return compile (*f->bodyTree, nullptr, &blockEnv, false, depth + 1);
                    }

                    if (f->isSample)
                    {
                        const int r = emit (OpCode::Sample, argRegs[0], argRegs[1]);
                        if (n.sample != nullptr)
                        {
                            prog.code.back().sample = n.sample.get();
                            prog.samples.push_back (n.sample);
                        }
                        return r;
                    }

                    if (f->isSelect)
                        return emit (OpCode::Select, argRegs[0], argRegs[1], argRegs[2]);

                    if (f->fn1 != nullptr)
                    {
                        const int r = emit (OpCode::Fn1, argRegs[0]);
                        prog.code.back().f1 = f->fn1;
                        return r;
                    }

                    if (f->fn2 != nullptr)
                    {
                        const int r = emit (OpCode::Fn2, argRegs[0], argRegs[1]);
                        prog.code.back().f2 = f->fn2;
                        return r;
                    }

                    if (f->fn3 != nullptr)
                    {
                        const int r = emit (OpCode::Fn3, argRegs[0], argRegs[1], argRegs[2]);
                        prog.code.back().f3 = f->fn3;
                        return r;
                    }

                    return constant (0.0);
                }
            }

            return constant (0.0);
        }
    };
} // namespace

Program compileProgram (const Node& root, const ParamValues& params, const LiveValues& live,
                        const std::vector<NodePtr>* extraRoots)
{
    Program p;
    Compiler c (p, params, live);
    p.outRegister = c.compile (root, nullptr, nullptr, true);

    // Sketches are compiled too, so their nodes can be previewed and heard, but they don't feed the output.
    if (extraRoots != nullptr)
        for (auto& extra : *extraRoots)
            if (extra)
                c.compile (*extra, nullptr, nullptr, true);

    return p;
}

unsigned liveVariablesUsed (const Node& root)
{
    unsigned mask = 0;
    visitTree (root, [&mask] (const Node& n, const Node*, int)
    {
        if (n.kind != NodeKind::Variable)
            return;
        if (n.name == "note") mask |= LiveNote;
        else if (n.name == "velocity") mask |= LiveVelocity;
        else if (n.name == "env") mask |= LiveEnv;
        else if (n.name == "lfo") mask |= LiveLfo;
        else if (n.name == "wheel") mask |= LiveWheel;
    });
    return mask;
}

void fillDrawnRegisters (const Program& program, double* regs, int n, bool spectral)
{
    if (program.drawnInputs.empty() || n <= 0)
        return;

    std::vector<double> sines, cosines;
    if (! spectral)
    {
        sines.resize ((size_t) n);
        cosines.resize ((size_t) n);
        for (int i = 0; i < n; ++i)
        {
            sines[(size_t) i] = std::sin (6.283185307179586 * i / n);
            cosines[(size_t) i] = std::cos (6.283185307179586 * i / n);
        }
    }

    for (const auto& input : program.drawnInputs)
    {
        double* d = regs + (size_t) input.reg * (size_t) n;
        std::fill_n (d, n, 0.0);
        const int count = std::min ((int) input.levels.size(), kDrawnHarmonics);

        if (spectral)
        {
            for (int i = 0; i < std::min (count, n); ++i)
                d[i] = input.levels[(size_t) i];

            // An in-between harmonic has no bin of its own: it is shared between the whole harmonics either side.
            for (const auto& [tick, a] : input.partialLevels)
            {
                const int below = tick / kHarmonicTicks;
                const double frac = (double) (tick % kHarmonicTicks) / kHarmonicTicks;
                if (below >= 1 && below <= n)
                    d[below - 1] += a * (1.0 - frac);
                if (below + 1 <= n)
                    d[below] += a * frac;
            }
            continue;
        }

        // In-between harmonics: sines that don't fit a whole number of times in the cycle, so they jump at its end.
        for (const auto& [tick, a] : input.partialLevels)
        {
            if (a == 0.0f || tick >= kHarmonicTicks * (n / 2))
                continue;

            const auto phase = input.partialPhases.find (tick);
            const double p = phase != input.partialPhases.end() ? 6.283185307179586 * phase->second : 0.0;
            const double cycles = (double) tick / kHarmonicTicks;
            for (int i = 0; i < n; ++i)
                d[i] += a * std::sin (6.283185307179586 * cycles * i / n + p);
        }

        // Harmonics at or above n / 2 can't be represented in n samples.
        for (int h = 1; h <= count && h < n / 2; ++h)
        {
            const double a = input.levels[(size_t) (h - 1)];
            if (a == 0.0)
                continue;

            // sin(x + p) = sin(x) cos(p) + cos(x) sin(p)
            const double p = (size_t) (h - 1) < input.phases.size() ? 6.283185307179586 * input.phases[(size_t) (h - 1)] : 0.0;
            const double sinWeight = a * std::cos (p), cosWeight = a * std::sin (p);

            for (int i = 0; i < n; ++i)
            {
                const auto index = (size_t) (((long long) h * i) % n);
                d[i] += sinWeight * sines[index] + cosWeight * cosines[index];
            }
        }
    }
}

namespace
{
    using Complex = std::complex<double>;
    constexpr double kTwoPiD = 6.283185307179586;

    /** One FFT per power-of-two size up to 8192, built once (transform is const, so threads can share them). */
    const FFT* fftOfSize (int n)
    {
        static const std::vector<FFT> ffts = []
        {
            std::vector<FFT> v;
            for (int s = 2; s <= 8192; s *= 2)
                v.emplace_back (s);
            return v;
        }();

        if (n < 2 || (n & (n - 1)) != 0)
            return nullptr;
        for (auto& f : ffts)
            if (f.size() == n)
                return &f;
        return nullptr;
    }

    double average (const double* x, int n) noexcept
    {
        double sum = 0.0;
        for (int i = 0; i < n; ++i)
            sum += x[i];
        const double mean = n > 0 ? sum / n : 0.0;
        return std::isfinite (mean) ? mean : 0.0;
    }
} // namespace

double cycleFxHarmonic (double control) noexcept
{
    return std::pow (2.0, std::clamp (control, 0.0, 1.0) * 10.0);
}

Complex cycleFxResponse (CycleFx fx, double h, double c1, double c2, double c3)
{
    switch (fx)
    {
        case CycleFx::Lowpass:
        case CycleFx::Highpass:
        case CycleFx::Bandpass:
        case CycleFx::Notch:
        {
            // Analog 2-pole responses at w = h / cutoff. Lowpass and highpass add a Butterworth stage (24 dB).
            const double w = h / cycleFxHarmonic (c1);
            const double q = 0.70710678 * std::pow (16.0, std::clamp (c2, 0.0, 1.0));
            const Complex resonant (1.0 - w * w, w / q);
            const Complex flat (1.0 - w * w, w * 1.41421356);

            switch (fx)
            {
                case CycleFx::Lowpass:  return 1.0 / (resonant * flat);
                case CycleFx::Highpass: return (w * w) * (w * w) / (resonant * flat);
                case CycleFx::Bandpass: return Complex (0.0, w / q) / resonant;
                default:                return (1.0 - w * w) / resonant;
            }
        }

        case CycleFx::Phaser:
        case CycleFx::Flanger:
        {
            Complex path;
            if (fx == CycleFx::Phaser)
            {
                // Six first-order all-pass stages around the center, like the phaser in the effects chain.
                const double w = h / cycleFxHarmonic (c1);
                path = std::pow (Complex (1.0, -w) / Complex (1.0, w), 6);
            }
            else
            {
                // A copy delayed by 1/256 of a cycle (time 0) up to half a cycle (time 1).
                const double delay = 0.5 * std::pow (2.0, -(1.0 - std::clamp (c1, 0.0, 1.0)) * 7.0);
                path = std::polar (1.0, -kTwoPiD * h * delay);
            }

            const double feedback = std::clamp (c2, -0.9, 0.9);
            const double mix = std::clamp (c3, 0.0, 1.0);
            const Complex wet = path / (1.0 - feedback * path);
            return (1.0 - 0.5 * mix) + 0.5 * mix * wet;
        }

        case CycleFx::None:
            break;
    }

    return 1.0;
}

void applyCycleFx (CycleFx fx, const double* in, double* out, int n, bool spectral, double c1, double c2, double c3)
{
    if (n <= 0)
        return;

    auto safe = [] (double v) { return std::isfinite (v) ? v : 0.0; };

    if (spectral)
    {
        for (int i = 0; i < n; ++i)
            out[i] = safe (in[i]) * std::abs (cycleFxResponse (fx, (double) (i + 1), c1, c2, c3));
        return;
    }

    // Waveform: to the harmonics and back. Harmonic k and its mirror n - k get conjugate gains, so the result stays real.
    std::vector<Complex> bins ((size_t) n);
    for (int i = 0; i < n; ++i)
        bins[(size_t) i] = Complex (safe (in[i]), 0.0);

    const FFT* fft = fftOfSize (n);
    if (fft != nullptr)
    {
        fft->transform (bins.data(), false);
    }
    else
    {
        const std::vector<Complex> x (bins);
        for (int k = 0; k < n; ++k)
        {
            Complex sum;
            for (int i = 0; i < n; ++i)
                sum += x[(size_t) i] * std::polar (1.0, -kTwoPiD * (double) ((long long) k * i % n) / n);
            bins[(size_t) k] = sum;
        }
    }

    for (int k = 0; k <= n / 2; ++k)
    {
        const Complex gain = cycleFxResponse (fx, (double) k, c1, c2, c3);
        if (k == 0 || 2 * k == n)
        {
            // DC and Nyquist are real: keep the gain's size and its sign.
            bins[(size_t) k] *= std::abs (gain) * (gain.real() < 0.0 ? -1.0 : 1.0);
            continue;
        }
        bins[(size_t) k] *= gain;
        bins[(size_t) (n - k)] *= std::conj (gain);
    }

    if (fft != nullptr)
    {
        fft->transform (bins.data(), true);
        for (int i = 0; i < n; ++i)
            out[i] = bins[(size_t) i].real() / n;
    }
    else
    {
        for (int i = 0; i < n; ++i)
        {
            Complex sum;
            for (int k = 0; k < n; ++k)
                sum += bins[(size_t) k] * std::polar (1.0, kTwoPiD * (double) ((long long) k * i % n) / n);
            out[i] = sum.real() / n;
        }
    }
}

void runProgram (const Program& program, double* regs, int n, bool spectral)
{
    for (const auto& in : program.code)
    {
        double* d = regs + (size_t) in.dst * (size_t) n;
        const double* a = regs + (size_t) in.a * (size_t) n;
        const double* b = regs + (size_t) in.b * (size_t) n;
        const double* c = regs + (size_t) in.c * (size_t) n;
        const double* e = regs + (size_t) in.e * (size_t) n;

        switch (in.op)
        {
            case OpCode::Const: for (int i = 0; i < n; ++i) d[i] = in.k; break;
            case OpCode::Add:   for (int i = 0; i < n; ++i) d[i] = a[i] + b[i]; break;
            case OpCode::Sub:   for (int i = 0; i < n; ++i) d[i] = a[i] - b[i]; break;
            case OpCode::Mul:   for (int i = 0; i < n; ++i) d[i] = a[i] * b[i]; break;
            case OpCode::Div:   for (int i = 0; i < n; ++i) d[i] = b[i] != 0.0 ? a[i] / b[i] : 0.0; break;
            case OpCode::Mod:   for (int i = 0; i < n; ++i) d[i] = b[i] != 0.0 ? a[i] - b[i] * std::floor (a[i] / b[i]) : 0.0; break;
            case OpCode::Pow:   for (int i = 0; i < n; ++i) d[i] = std::pow (a[i], b[i]); break;
            case OpCode::Neg:   for (int i = 0; i < n; ++i) d[i] = -a[i]; break;
            case OpCode::Not:   for (int i = 0; i < n; ++i) d[i] = a[i] == 0.0 ? 1.0 : 0.0; break;
            case OpCode::Lt:    for (int i = 0; i < n; ++i) d[i] = a[i] < b[i] ? 1.0 : 0.0; break;
            case OpCode::Gt:    for (int i = 0; i < n; ++i) d[i] = a[i] > b[i] ? 1.0 : 0.0; break;
            case OpCode::Le:    for (int i = 0; i < n; ++i) d[i] = a[i] <= b[i] ? 1.0 : 0.0; break;
            case OpCode::Ge:    for (int i = 0; i < n; ++i) d[i] = a[i] >= b[i] ? 1.0 : 0.0; break;
            case OpCode::Eq:    for (int i = 0; i < n; ++i) d[i] = a[i] == b[i] ? 1.0 : 0.0; break;
            case OpCode::Ne:    for (int i = 0; i < n; ++i) d[i] = a[i] != b[i] ? 1.0 : 0.0; break;
            case OpCode::And:   for (int i = 0; i < n; ++i) d[i] = (a[i] != 0.0 && b[i] != 0.0) ? 1.0 : 0.0; break;
            case OpCode::Or:    for (int i = 0; i < n; ++i) d[i] = (a[i] != 0.0 || b[i] != 0.0) ? 1.0 : 0.0; break;
            case OpCode::Fn1:   for (int i = 0; i < n; ++i) d[i] = in.f1 (a[i]); break;
            case OpCode::Fn2:   for (int i = 0; i < n; ++i) d[i] = in.f2 (a[i], b[i]); break;
            case OpCode::Fn3:   for (int i = 0; i < n; ++i) d[i] = in.f3 (a[i], b[i], c[i]); break;
            case OpCode::Select: for (int i = 0; i < n; ++i) d[i] = a[i] != 0.0 ? b[i] : c[i]; break;
            case OpCode::CycleFx:
                applyCycleFx (in.fx, a, d, n, spectral, average (b, n), average (c, n), average (e, n));
                break;
            case OpCode::Curve:
            {
                // The frame is the same for every sample of a frame, so this is usually one evaluation.
                double lastX = std::nan (""), lastY = 0.0;
                for (int i = 0; i < n; ++i)
                {
                    if (a[i] != lastX)
                    {
                        lastX = a[i];
                        lastY = in.curve != nullptr ? curveOutput (*in.curve, a[i]) : 1.0;
                    }
                    d[i] = lastY;
                }
                break;
            }
            case OpCode::Sample:
                if (in.sample == nullptr)
                    std::fill_n (d, n, 0.0);
                else if (spectral)
                    for (int i = 0; i < n; ++i) d[i] = in.sample->level (i, b[i]);
                else
                    for (int i = 0; i < n; ++i) d[i] = in.sample->value (a[i], b[i]);
                break;
        }
    }
}

} // namespace fd2
