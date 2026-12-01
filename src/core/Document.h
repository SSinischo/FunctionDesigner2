#pragma once

#include "Edits.h"
#include "Node.h"
#include "Types.h"

#include <array>
#include <deque>
#include <string>
#include <vector>

namespace fd2
{

/**
    A user parameter bound to one of the fixed, host-automatable slots. The host sees a normalized
    0..1 value; the formula sees minValue..maxValue.
*/
struct ParamSlot
{
    std::string name;          // empty = slot unused
    double minValue = 0.0;
    double maxValue = 1.0;
    double wheelDepth = 0.0;   // how far the mod wheel pushes the knob (-1..1 of the range)

    bool inUse() const noexcept { return ! name.empty(); }
    double toValue (double normalized) const noexcept { return minValue + normalized * (maxValue - minValue); }
    double toNormalized (double value) const noexcept
    {
        return maxValue != minValue ? (value - minValue) / (maxValue - minValue) : 0.0;
    }
};

struct UserBlock
{
    std::string name;
    std::string formula; // may contain _ holes; the first hole is filled when wrapping
};

/** Everything undo/redo restores. */
struct DocState
{
    NodePtr root;                    // the formula you hear
    std::vector<NodePtr> sketches;   // extra top-level trees: visible and editable, not heard
    Mode mode = Mode::Waveform;
    int frameCount = kDefaultFrames;
    bool safeOutput = true;
    std::array<ParamSlot, kNumParamSlots> slots {};
    uint64_t selectedId = 0;
};

class Document
{
public:
    Document();

    DocState state;
    std::vector<UserBlock> userBlocks;
    bool hearSelection = false; // when on, you hear the selected node instead of the whole formula
    std::string axis3D = "frame"; // "frame" or a parameter name

    // ---- History -----------------------------------------------------------------
    /** Call before every change. */
    void pushUndo();
    bool canUndo() const noexcept { return ! undoStack.empty(); }
    bool canRedo() const noexcept { return ! redoStack.empty(); }
    bool undo();
    bool redo();
    /** Drops the last pushUndo (when the change turned out to do nothing). */
    void discardLastUndo();
    void clearHistory();

    // ---- Formula -----------------------------------------------------------------
    std::string formulaText() const;
    bool setFormulaText (const std::string& text, std::string& error);

    /** Applies an edit result: updates selection and binds new parameter names. Returns newly bound slots. */
    std::vector<int> applied (const EditResult& r);

    // ---- Trees (the output formula plus sketches) ---------------------------------
    /** The root slot of the tree containing this node (the output or a sketch), or nullptr. */
    NodePtr* treeRootFor (uint64_t id);
    const NodePtr* treeRootFor (uint64_t id) const;
    /** -1 for the output formula, the sketch index for a sketch, -2 if the node doesn't exist. */
    int treeIndexOf (uint64_t id) const;
    Node* findAnywhere (uint64_t id) const;
    Node* parentAnywhere (uint64_t id, size_t* indexOut = nullptr) const;
    /** Removes sketches that became empty. */
    void dropEmptySketches();

    Node* selectedNode() const;
    uint64_t selectedOrRoot() const;
    void select (uint64_t id);
    void ensureValidSelection();

    // ---- Parameters --------------------------------------------------------------
    /** Gives every parameter name used in the tree a slot. Returns the slots that were newly assigned. */
    std::vector<int> bindParams();
    int slotIndex (const std::string& name) const;
    int firstFreeSlot() const;
    std::string uniqueParamName (const std::string& base) const;
    std::vector<std::string> paramNamesInTree() const;
    bool paramUsedInTree (const std::string& name) const;
    bool renameParam (int slot, const std::string& newName, std::string& error);

private:
    std::deque<DocState> undoStack, redoStack;
    static constexpr size_t kMaxHistory = 200;

    DocState snapshot() const;
};

DocState cloneState (const DocState& s);

/** What happens when one node is dropped onto another. */
enum class NodeDropAction
{
    Swap,       // exchange the two (moves into an empty slot)
    CopyHere,   // replace the target with a copy of the dragged node
    PutInside,  // the dragged node becomes the target's parent (the target fills its first empty input)
    Morph,      // morph(target, copy of dragged): target at frame 0, dragged at frame 1
    Blend,      // mix(target, copy of dragged, <parameter>)
    Add,        // target + copy of dragged
    Multiply    // target * copy of dragged
};

/** Whether the action makes sense for these two nodes (and why not, if it doesn't). */
bool canDropNode (const Document& d, uint64_t source, uint64_t target, NodeDropAction action, std::string* reason = nullptr);

/** Performs a node-onto-node drop, across the output formula and sketches. `blendParam` names the knob for Blend. */
EditResult dropNode (Document& d, uint64_t source, uint64_t target, NodeDropAction action, const std::string& blendParam = {});

} // namespace fd2
