#pragma once

#include "Curve.h"
#include "Sample.h"

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace fd2
{

/** The kinds of node in a formula tree (the AST). */
enum class NodeKind
{
    Number,    // a literal value, e.g. 0.5
    Variable,  // a built-in variable or constant: phase, frame, harmonic, drawn, curve, dry, rand, pi, tau, e
    Param,     // a user parameter (bound to a knob)
    Operator,  // + - * / % ^ comparisons, logic, and the unary operators "neg" and "!"
    Call,      // a function or sound block call, e.g. sin(x), fold(input, amount)
    Empty      // an empty input slot ("_" in text); evaluates to the slot's default
};

struct Node;
using NodePtr = std::shared_ptr<Node>;

struct Node
{
    NodeKind kind = NodeKind::Empty;
    double number = 0.0;
    std::string name;               // variable / parameter name, operator symbol, or function name
    std::vector<NodePtr> children;  // operands or call arguments
    bool bypassed = false;          // a bypassed node passes its first input through unchanged
    bool collapsed = false;         // UI state only
    uint64_t id = 0;
    std::vector<float> levels;      // a 'drawn' variable's own harmonic levels (0..1, index 0 = harmonic 1); empty = none
    std::vector<float> phases;      // a 'drawn' variable's harmonic phases (0..1 = 0..360 degrees, index 0 = harmonic 1); empty = all 0
    std::map<int, float> partialLevels; // a 'drawn' variable's in-between harmonics: tick (1/kHarmonicTicks of a harmonic,
    std::map<int, float> partialPhases; // never a whole harmonic) -> level or phase, as above; nonzero entries only
    Curve curve;                    // a 'curve' variable's own curve across the wavetable; no points = 1 everywhere
    SampleTablePtr sample;          // a sample() call's imported wavetable (shared by copies); null = silent

    bool isDrawn() const noexcept { return kind == NodeKind::Variable && name == "drawn"; }
    bool isCurve() const noexcept { return kind == NodeKind::Variable && name == "curve"; }
    bool isSample() const noexcept { return kind == NodeKind::Call && name == "sample"; }

    bool isLeaf() const noexcept
    {
        return kind == NodeKind::Number || kind == NodeKind::Variable
            || kind == NodeKind::Param || kind == NodeKind::Empty;
    }

    bool canBypass() const noexcept
    {
        return (kind == NodeKind::Operator || kind == NodeKind::Call) && ! children.empty();
    }
};

uint64_t newNodeId();

NodePtr makeNumber (double value);
NodePtr makeVariable (const std::string& name);
NodePtr makeParam (const std::string& name);
NodePtr makeOperator (const std::string& symbol, std::vector<NodePtr> children);
NodePtr makeCall (const std::string& function, std::vector<NodePtr> children);
NodePtr makeEmpty();

/** Deep copy. With freshIds the copy gets new ids (use when the copy will live beside the original). */
NodePtr cloneTree (const Node& node, bool freshIds);

/** Finds the shared_ptr that holds the node with this id (the root pointer itself, or a parent's child slot). */
NodePtr* findSlot (NodePtr& root, uint64_t id);

Node* findNode (const NodePtr& root, uint64_t id);

/** Returns the parent of the node with this id, or nullptr if it is the root or absent. */
Node* findParent (const NodePtr& root, uint64_t id, size_t* indexOut = nullptr);

bool containsId (const Node& subtree, uint64_t id);

/** Pre-order traversal. */
void visitTree (const Node& node, const std::function<void (const Node&, const Node* parent, int depth)>& fn,
                const Node* parent = nullptr, int depth = 0);

int countNodes (const Node& node);

/** First Empty node in pre-order, or nullptr. */
Node* firstEmpty (Node& node);

/** The 'drawn' variable nodes in pre-order. Each one holds its own drawing. */
std::vector<Node*> drawnNodes (Node& root);
std::vector<const Node*> drawnNodes (const Node& root);

/** The 'curve' variable nodes in pre-order. Each one holds its own curve. */
std::vector<Node*> curveNodes (Node& root);
std::vector<const Node*> curveNodes (const Node& root);

/** The sample() call nodes in pre-order. Each one holds its own imported wavetable. */
std::vector<Node*> sampleNodes (Node& root);
std::vector<const Node*> sampleNodes (const Node& root);

/** A sample() call playing this table, with its inputs empty (phase and frame). */
NodePtr makeSampleNode (SampleTablePtr table);

/**
    Copies hand-made data from one tree to another, in pre-order, so text edits keep it: each 'drawn'
    node's levels and phases, each 'curve' node's curve and each sample() node's wavetable. Only fills
    nodes that have none yet.
*/
void transferDrawings (const Node& from, Node& to);

/** Every curve node's curve (curveToString), in pre-order, separated by '|'. */
std::string curvesToString (const Node& root);
/** Gives the tree's curve nodes the curves curvesToString wrote, in order. */
void curvesFromString (Node& root, const std::string& text);

/** Gives every 'drawn' node in the tree these levels. */
void setAllDrawings (Node& root, const std::vector<float>& levels);

} // namespace fd2
