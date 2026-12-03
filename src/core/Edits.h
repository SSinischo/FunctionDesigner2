#pragma once

#include "Node.h"

#include <string>

namespace fd2
{

/** Something the user can insert from the palette or the quick-insert box. */
struct InsertItem
{
    enum class Kind { Function, Operator, Variable, Number, Param, Snippet };

    Kind kind = Kind::Number;
    std::string name;     // function / operator symbol / variable / parameter name
    double value = 0.0;   // for numbers
    NodePtr snippet;      // for snippets (user blocks, typed expressions)

    static InsertItem function (const std::string& n)  { InsertItem i; i.kind = Kind::Function; i.name = n; return i; }
    static InsertItem op (const std::string& sym)      { InsertItem i; i.kind = Kind::Operator; i.name = sym; return i; }
    static InsertItem variable (const std::string& n)  { InsertItem i; i.kind = Kind::Variable; i.name = n; return i; }
    static InsertItem number (double v)                { InsertItem i; i.kind = Kind::Number; i.value = v; return i; }
    static InsertItem param (const std::string& n)     { InsertItem i; i.kind = Kind::Param; i.name = n; return i; }
    static InsertItem fromSnippet (NodePtr tree)       { InsertItem i; i.kind = Kind::Snippet; i.snippet = std::move (tree); return i; }

    /** Function-like items (they have an input slot) wrap the target by default; values replace it. */
    bool wrapsByDefault() const;

    /** A fresh node (or subtree) for this item, with empty input slots. */
    NodePtr instantiate() const;

    std::string label() const;
};

struct EditResult
{
    bool changed = false;
    uint64_t selection = 0;
    std::string message;

    static EditResult none (std::string msg = {}) { EditResult r; r.message = std::move (msg); return r; }
    static EditResult done (uint64_t sel, std::string msg) { EditResult r; r.changed = true; r.selection = sel; r.message = std::move (msg); return r; }
};

/** What dropping/applying an item onto a target will do: "Wrap", "Replace" or "Fill". */
std::string describeInsert (const NodePtr& root, uint64_t targetId, const InsertItem& item, bool invert);

EditResult applyInsert (NodePtr& root, uint64_t targetId, const InsertItem& item, bool invert);

/** Node-to-node drag: swap (default), copy onto the target (copy = true), or move into an empty slot. */
std::string describeNodeDrop (const NodePtr& root, uint64_t sourceId, uint64_t targetId, bool copy);
EditResult dropNode (NodePtr& root, uint64_t sourceId, uint64_t targetId, bool copy);

/** Delete leaves an empty slot behind (the slot keeps working with its default). */
EditResult deleteNode (NodePtr& root, uint64_t id);
EditResult unwrapNode (NodePtr& root, uint64_t id);
EditResult toggleBypass (NodePtr& root, uint64_t id);

/** "Open the box": replaces a sound block call with the math inside it. */
EditResult expandBlock (NodePtr& root, uint64_t id);

/** Replaces the node with a typed expression. */
EditResult replaceWithExpression (NodePtr& root, uint64_t id, const std::string& text);

EditResult numberToParam (NodePtr& root, uint64_t id, const std::string& paramName);

/** Renames every reference to a parameter. Returns how many nodes changed. */
int renameParamInTree (Node& root, const std::string& from, const std::string& to);

/** Replaces Empty nodes in a block body clone with argument trees, used by expandBlock. */
NodePtr substituteArgs (const Node& body, const std::vector<std::pair<std::string, NodePtr>>& args);

// ---- Copy and paste --------------------------------------------------------------------
/**
    Copied nodes go to the system clipboard as text, but text loses what a node holds besides its formula
    (drawn harmonics, curves, samples). So the copied node is kept too, and pasting that same text gives it
    back whole: a pasted drawn node has its own copy of the drawing.
*/
/** Keeps a copy of the node and returns its text, for the system clipboard. */
std::string copyNodeToClipboard (const Node& n);

/** What pasting this text gives: the kept copy (with fresh ids) when the text is what was copied last (or empty,
    when the system clipboard can't be read), else the text parsed. nullptr, with `error` set, if it isn't a formula. */
NodePtr nodeFromClipboard (const std::string& text, std::string& error);

} // namespace fd2
