#pragma once

#include "Library.h"
#include "Node.h"
#include "Types.h"

#include <complex>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace fd2
{

/** Registers 0..3 hold the built-in variables; the caller fills them before running. */
enum VarRegister
{
    RegPhase = 0,
    RegFrame,
    RegHarmonic,
    RegRand,
    kNumVarRegisters
};

enum class OpCode : uint8_t
{
    Const, Add, Sub, Mul, Div, Mod, Pow, Neg, Not,
    Lt, Gt, Le, Ge, Eq, Ne, And, Or,
    Fn1, Fn2, Fn3, Select,
    Curve,  // d = the curve's value at a (a is the frame register)
    CycleFx, // d = effect 'fx' applied over the whole cycle of a; b, c, e are its controls (averaged over the cycle)
    Sample   // d = the imported wavetable at phase a, position b (spectral: its harmonic levels at position b)
};

struct Instr
{
    OpCode op = OpCode::Const;
    int dst = 0, a = 0, b = 0, c = 0, e = 0;
    double k = 0.0;
    CycleFx fx = CycleFx::None;
    Fn1 f1 = nullptr;
    Fn2 f2 = nullptr;
    Fn3 f3 = nullptr;
    const fd2::Curve* curve = nullptr; // for OpCode::Curve; owned by Program::curves
    const SampleTable* sample = nullptr; // for OpCode::Sample; owned by Program::samples (null = silence)
};

using ParamValues = std::map<std::string, double>;

/** Values of the live variables (what is being played). Constant for one render. */
struct LiveValues
{
    double note = 60.0;
    double velocity = 0.8;
    double env = 0.0;
    double lfo = 0.0;
    double wheel = 0.0;
};

enum LiveMask : unsigned
{
    LiveNote = 1, LiveVelocity = 2, LiveEnv = 4, LiveLfo = 8, LiveWheel = 16
};

/** A 'drawn' node's register, levels and phases. Filled by fillDrawnRegisters; no instruction writes it. */
struct DrawnInput
{
    int reg = 0;
    std::vector<float> levels; // index 0 = harmonic 1
    std::vector<float> phases; // index 0 = harmonic 1, 0..1 of a cycle; empty = all 0
    std::map<int, float> partialLevels, partialPhases; // in-between harmonics, by tick (see Node)
};

struct Program
{
    std::vector<Instr> code;
    int numRegisters = kNumVarRegisters;
    int outRegister = 0;
    std::unordered_map<uint64_t, int> nodeRegister; // every node of the user's tree -> the register holding its output
    bool usesFrame = false;
    bool usesHarmonic = false;
    bool usesDrawn = false;
    std::vector<DrawnInput> drawnInputs; // one per 'drawn' node, each with its own drawing
    std::vector<std::shared_ptr<const fd2::Curve>> curves; // one per 'curve' node (the Curve instructions point here)
    std::vector<SampleTablePtr> samples; // one per sample() node with a table (the Sample instructions point here)
    bool usesPhase = false;
    unsigned liveMask = 0; // which live variables the formula reads (LiveMask bits)
};

/** Compiles a tree. Parameters missing from `params` evaluate to 0. Never fails: unknown names compile to 0. */
Program compileProgram (const Node& root, const ParamValues& params, const LiveValues& live = {},
                        const std::vector<NodePtr>* extraRoots = nullptr);

/** Which live variables a tree reads (LiveMask bits), without compiling it. */
unsigned liveVariablesUsed (const Node& root);

/**
    Runs the program over n samples. `registers` must hold numRegisters * n values, laid out
    register-major (register r occupies [r*n, r*n + n)). Variable registers must be filled first.
    In waveform mode the n samples are one cycle; in spectral mode (`spectral`) they are harmonics 1..n.
    Only effect blocks (CycleFx) care which.
*/
void runProgram (const Program& program, double* registers, int n, bool spectral = false);

/**
    An effect block's frequency response at harmonic h (h = 0 is DC), as a complex gain. Its controls
    are the block's inputs after the first, e.g. (cutoff, resonance) or (center, feedback, wet).
*/
std::complex<double> cycleFxResponse (CycleFx fx, double h, double control1, double control2, double control3);

/** The harmonic a 0..1 cutoff (or phaser center) means: 2 ^ (10 x), so 0 = 1, 0.5 = 32, 1 = 1024. */
double cycleFxHarmonic (double control) noexcept;

/**
    Applies an effect to one cycle (waveform) or to harmonic levels 1..n (spectral, where only the gain
    is used, so a level's sign is kept). `in` and `out` may be the same.
*/
void applyCycleFx (CycleFx fx, const double* in, double* out, int n, bool spectral,
                   double control1, double control2, double control3);

/**
    Fills the registers of the program's 'drawn' nodes (frame-independent, so once per buffer).
    Spectral: the levels themselves, one per harmonic (phases are applied when the spectrum is turned
    into a wave; see spectralPhases). Waveform: the wave the levels and phases make
    (the sum of sin(2 pi (h i / n + phase)) * level), over n samples.
*/
void fillDrawnRegisters (const Program& program, double* registers, int n, bool spectral);

/** Deterministic per-index random value in [-1, 1], used for the rand variable. */
double randomForIndex (uint32_t index);

} // namespace fd2
