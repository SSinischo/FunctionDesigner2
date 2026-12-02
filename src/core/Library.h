#pragma once

#include "Node.h"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace fd2
{

enum class Category
{
    Operator,
    Math,
    Logic,
    Oscillator,
    Shaper,
    Combiner,
    Motion,
    Phase,
    Spectral,
    Layer,
    Effect,
    Variable,
    Constant
};

const char* categoryName (Category c);

/** Sound blocks are the musical tier of the palette; everything else is the math tier. */
bool isSoundCategory (Category c);

/**
    Effects that process a whole cycle at once, through its harmonics, instead of one sample at a time:
    the input's spectrum is multiplied by the effect's frequency response at each harmonic.
*/
enum class CycleFx : uint8_t
{
    None,
    Lowpass,  // lpf(input, cutoff, resonance)
    Highpass, // hpf(input, cutoff, resonance)
    Bandpass, // bpf(input, cutoff, resonance)
    Notch,    // notch(input, cutoff, resonance)
    Phaser,   // phaser(input, center, feedback, wet)
    Flanger   // flanger(input, time, feedback, wet)
};

using Fn1 = double (*) (double);
using Fn2 = double (*) (double, double);
using Fn3 = double (*) (double, double, double);

/** One input of a function, block or operator. An empty input evaluates to its default. */
struct ArgSpec
{
    std::string name;
    std::string defaultExpr;
    std::string description;
    NodePtr defaultTree; // parsed defaultExpr
};

struct FunctionDef
{
    std::string name;
    Category category = Category::Math;
    std::vector<ArgSpec> args;
    std::string description; // plain language, in sound terms
    std::string body;        // formula for sound blocks (written in terms of the arg names); empty for natives
    NodePtr bodyTree;

    Fn1 fn1 = nullptr;
    Fn2 fn2 = nullptr;
    Fn3 fn3 = nullptr;
    bool isSelect = false; // if(cond, a, b)

    /** Layers: the input in which the variable 'dry' means this block's first input (the sound underneath). -1 = none. */
    int dryInput = -1;
    /** layer_fm: plays its first input at a phase pushed around by its second (strength x depth x mod). */
    bool modulatesPhase = false;
    /** Effect blocks (lpf, phaser...): processed over the whole cycle; see CycleFx. */
    CycleFx cycleFx = CycleFx::None;
    /** sample(phase, position): plays the node's imported wavetable. Made by importing audio, so not in the palette. */
    bool isSample = false;

    bool isBlock() const noexcept { return bodyTree != nullptr; }
    std::string signature() const;
};

struct OperatorDef
{
    std::string symbol;   // "+", "neg", "!" ...
    std::string display;  // what the user sees, e.g. "×" or "−"
    std::string label;    // "multiply"
    int arity = 2;
    int precedence = 0;
    bool rightAssoc = false;
    std::vector<ArgSpec> args;
    std::string description;
    Category category = Category::Operator;
};

struct VariableDef
{
    std::string name;
    Category category = Category::Variable;
    std::string description;
    bool isConstant = false;
    double value = 0.0;
    bool live = false; // follows what is being played (lead voice); re-renders the table as it changes
};

class Library
{
public:
    static const Library& instance();

    const FunctionDef* function (const std::string& name) const;
    const OperatorDef* binaryOperator (const std::string& symbol) const;
    const OperatorDef* unaryOperator (const std::string& symbol) const;
    const OperatorDef* operatorFor (const Node& n) const;
    const VariableDef* variable (const std::string& name) const;

    /** The spec for input `index` of `parent` (a call or operator), or nullptr. */
    const ArgSpec* argSpecFor (const Node& parent, size_t index) const;

    /** Names that cannot be used for user parameters. */
    bool isReserved (const std::string& name) const;

    const std::vector<FunctionDef>& functions() const noexcept { return functionList; }
    const std::vector<OperatorDef>& operators() const noexcept { return operatorList; }
    const std::vector<VariableDef>& variables() const noexcept { return variableList; }

    /** A short human description of any node, used by tooltips and the inspector. */
    std::string describe (const Node& n) const;

    /** The name shown on a node in the tree (e.g. "×" for "*"). */
    std::string displayName (const Node& n) const;

private:
    Library();

    std::vector<FunctionDef> functionList;
    std::vector<OperatorDef> operatorList;
    std::vector<VariableDef> variableList;
    std::unordered_map<std::string, size_t> functionIndex, binaryIndex, unaryIndex, variableIndex;
};

bool isValidIdentifier (const std::string& s);

} // namespace fd2
