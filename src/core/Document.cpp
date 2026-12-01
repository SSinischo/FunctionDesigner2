#include "Document.h"

#include "Library.h"
#include "Parser.h"
#include "Printer.h"

#include <algorithm>
#include <set>

namespace fd2
{

DocState cloneState (const DocState& s)
{
    DocState c = s;
    c.root = s.root ? cloneTree (*s.root, false) : makeEmpty();
    c.sketches.clear();
    for (auto& sk : s.sketches)
        if (sk)
            c.sketches.push_back (cloneTree (*sk, false));
    return c;
}

NodePtr* Document::treeRootFor (uint64_t id)
{
    if (state.root && containsId (*state.root, id))
        return &state.root;

    for (auto& sk : state.sketches)
        if (sk && containsId (*sk, id))
            return &sk;

    return nullptr;
}

const NodePtr* Document::treeRootFor (uint64_t id) const
{
    return const_cast<Document*> (this)->treeRootFor (id);
}

int Document::treeIndexOf (uint64_t id) const
{
    if (state.root && containsId (*state.root, id))
        return -1;

    for (size_t i = 0; i < state.sketches.size(); ++i)
        if (state.sketches[i] && containsId (*state.sketches[i], id))
            return (int) i;

    return -2;
}

Node* Document::findAnywhere (uint64_t id) const
{
    if (auto* r = treeRootFor (id))
        return findNode (*r, id);
    return nullptr;
}

Node* Document::parentAnywhere (uint64_t id, size_t* indexOut) const
{
    if (auto* r = treeRootFor (id))
        return findParent (*r, id, indexOut);
    return nullptr;
}

void Document::dropEmptySketches()
{
    auto& v = state.sketches;
    v.erase (std::remove_if (v.begin(), v.end(), [] (const NodePtr& n) { return ! n || n->kind == NodeKind::Empty; }), v.end());
}

Document::Document()
{
    state.root = parseFormula ("saw()").root;
    state.selectedId = state.root->id;
}

DocState Document::snapshot() const
{
    return cloneState (state);
}

void Document::pushUndo()
{
    undoStack.push_back (snapshot());
    if (undoStack.size() > kMaxHistory)
        undoStack.pop_front();
    redoStack.clear();
}

void Document::discardLastUndo()
{
    if (! undoStack.empty())
        undoStack.pop_back();
}

bool Document::undo()
{
    if (undoStack.empty())
        return false;

    redoStack.push_back (snapshot());
    state = std::move (undoStack.back());
    undoStack.pop_back();
    ensureValidSelection();
    return true;
}

bool Document::redo()
{
    if (redoStack.empty())
        return false;

    undoStack.push_back (snapshot());
    state = std::move (redoStack.back());
    redoStack.pop_back();
    ensureValidSelection();
    return true;
}

void Document::clearHistory()
{
    undoStack.clear();
    redoStack.clear();
}

std::string Document::formulaText() const
{
    return state.root ? toText (*state.root) : "_";
}

bool Document::setFormulaText (const std::string& text, std::string& error)
{
    auto r = parseFormula (text);
    if (! r.ok())
    {
        error = r.error;
        return false;
    }

    if (state.root)
        transferDrawings (*state.root, *r.root); // retyping the formula keeps each drawn node's drawing
    state.root = r.root;
    state.selectedId = state.root->id;
    bindParams();
    return true;
}

std::vector<int> Document::applied (const EditResult& r)
{
    if (r.selection != 0)
        state.selectedId = r.selection;

    auto bound = bindParams();
    ensureValidSelection();
    return bound;
}

Node* Document::selectedNode() const
{
    return findAnywhere (state.selectedId);
}

uint64_t Document::selectedOrRoot() const
{
    return selectedNode() != nullptr ? state.selectedId : (state.root ? state.root->id : 0);
}

void Document::select (uint64_t id)
{
    if (findAnywhere (id) != nullptr)
        state.selectedId = id;
}

void Document::ensureValidSelection()
{
    if (! state.root)
        state.root = makeEmpty();

    if (findAnywhere (state.selectedId) == nullptr)
        state.selectedId = state.root->id;
}

std::vector<std::string> Document::paramNamesInTree() const
{
    std::vector<std::string> names;
    std::set<std::string> seen;

    auto collect = [&] (const Node& n, const Node*, int)
    {
        if (n.kind == NodeKind::Param && seen.insert (n.name).second)
            names.push_back (n.name);
    };

    if (state.root)
        visitTree (*state.root, collect);
    for (auto& sk : state.sketches)
        if (sk)
            visitTree (*sk, collect);

    return names;
}

bool Document::paramUsedInTree (const std::string& name) const
{
    auto names = paramNamesInTree();
    return std::find (names.begin(), names.end(), name) != names.end();
}

int Document::slotIndex (const std::string& name) const
{
    for (int i = 0; i < kNumParamSlots; ++i)
        if (state.slots[(size_t) i].name == name)
            return i;

    return -1;
}

int Document::firstFreeSlot() const
{
    for (int i = 0; i < kNumParamSlots; ++i)
        if (! state.slots[(size_t) i].inUse())
            return i;

    return -1;
}

std::vector<int> Document::bindParams()
{
    std::vector<int> assigned;

    for (auto& name : paramNamesInTree())
    {
        if (slotIndex (name) >= 0)
            continue;

        const int free = firstFreeSlot();
        if (free < 0)
            break; // out of slots: the parameter evaluates to 0 (shown as unbound in the UI)

        auto& s = state.slots[(size_t) free];
        s = ParamSlot {};
        s.name = name;
        assigned.push_back (free);
    }

    return assigned;
}

std::string Document::uniqueParamName (const std::string& base) const
{
    const auto& lib = Library::instance();

    for (int i = 1; i < 1000; ++i)
    {
        auto candidate = base + std::to_string (i);
        if (! lib.isReserved (candidate) && slotIndex (candidate) < 0 && ! paramUsedInTree (candidate))
            return candidate;
    }

    return base;
}

bool Document::renameParam (int slot, const std::string& newName, std::string& error)
{
    if (slot < 0 || slot >= kNumParamSlots)
        return false;

    if (! isValidIdentifier (newName))
    {
        error = "Invalid name (letters, digits, _)";
        return false;
    }

    if (Library::instance().isReserved (newName))
    {
        error = "'" + newName + "' is reserved";
        return false;
    }

    auto& s = state.slots[(size_t) slot];
    if (s.name == newName)
        return true;

    if (slotIndex (newName) >= 0)
    {
        error = "'" + newName + "' already exists";
        return false;
    }

    if (state.root && s.inUse())
        renameParamInTree (*state.root, s.name, newName);
    for (auto& sk : state.sketches)
        if (sk && s.inUse())
            renameParamInTree (*sk, s.name, newName);

    s.name = newName;
    return true;
}

//==============================================================================
namespace
{
    std::string shortText (const Node& n)
    {
        auto t = toText (n);
        return t.size() > 28 ? t.substr (0, 25) + "..." : t;
    }

    bool related (const Node& a, const Node& b)
    {
        return containsId (a, b.id) || containsId (b, a.id);
    }
} // namespace

bool canDropNode (const Document& d, uint64_t source, uint64_t target, NodeDropAction action, std::string* reason)
{
    auto fail = [reason] (const char* why) { if (reason != nullptr) *reason = why; return false; };

    auto* src = d.findAnywhere (source);
    auto* tgt = d.findAnywhere (target);
    if (src == nullptr || tgt == nullptr || source == target)
        return fail ("");

    switch (action)
    {
        case NodeDropAction::Swap:
            return related (*src, *tgt) ? fail ("Can't move into own branch") : true;

        case NodeDropAction::CopyHere:
            return true;

        case NodeDropAction::PutInside:
            if (src->kind != NodeKind::Call && src->kind != NodeKind::Operator)
                return fail ("Can't hold another node");
            if (related (*src, *tgt))
                return fail ("Can't move into own branch");
            if (firstEmpty (*src) == nullptr)
                return fail ("No empty input");
            return true;

        default: // Morph, Blend, Add, Multiply use a copy of the dragged node, so anything goes
            return tgt->kind != NodeKind::Empty ? true : fail ("Nothing to combine with");
    }
}

EditResult dropNode (Document& d, uint64_t source, uint64_t target, NodeDropAction action, const std::string& blendParam)
{
    std::string reason;
    if (! canDropNode (d, source, target, action, &reason))
        return EditResult::none (reason);

    auto* srcRoot = d.treeRootFor (source);
    auto* tgtRoot = d.treeRootFor (target);
    NodePtr* srcSlot = findSlot (*srcRoot, source);
    NodePtr* tgtSlot = findSlot (*tgtRoot, target);

    EditResult result;

    switch (action)
    {
        case NodeDropAction::Swap:
            if ((*tgtSlot)->kind == NodeKind::Empty)
            {
                NodePtr moved = *srcSlot;
                *srcSlot = makeEmpty();
                *tgtSlot = moved;
                result = EditResult::done (moved->id, "Moved " + shortText (*moved) + ".");
            }
            else
            {
                std::swap (*srcSlot, *tgtSlot);
                result = EditResult::done (source, "Swapped them.");
            }
            break;

        case NodeDropAction::CopyHere:
        {
            auto copy = cloneTree (**srcSlot, true);
            *tgtSlot = copy;
            result = EditResult::done (copy->id, "Copied " + shortText (*copy) + ".");
            break;
        }

        case NodeDropAction::PutInside:
        {
            NodePtr parent = *srcSlot;
            NodePtr child = *tgtSlot;
            *srcSlot = makeEmpty();                 // the dragged node leaves its old place...
            tgtSlot = findSlot (*tgtRoot, target);  // (re-find: the old place may have been above the target)
            auto* hole = firstEmpty (*parent);
            *findSlot (parent, hole->id) = child;   // ...takes the target as its input...
            *tgtSlot = parent;                      // ...and stands where the target was.
            result = EditResult::done (parent->id, "Put " + shortText (*child) + " inside " + parent->name + ".");
            break;
        }

        case NodeDropAction::Morph:
        case NodeDropAction::Blend:
        case NodeDropAction::Add:
        case NodeDropAction::Multiply:
        {
            NodePtr a = *tgtSlot;
            NodePtr b = cloneTree (**srcSlot, true);
            NodePtr combined;
            std::string msg;

            if (action == NodeDropAction::Morph)
            {
                combined = makeCall ("morph", { a, b });
                msg = "Morph: " + shortText (*a) + " to dropped part";
            }
            else if (action == NodeDropAction::Blend)
            {
                combined = makeCall ("mix", { a, b, blendParam.empty() ? makeNumber (0.5) : makeParam (blendParam) });
                msg = "Blend knob: '" + blendParam + "'";
            }
            else if (action == NodeDropAction::Add)
            {
                combined = makeOperator ("+", { a, b });
                msg = "Added";
            }
            else
            {
                combined = makeOperator ("*", { a, b });
                msg = "Multiplied";
            }

            *tgtSlot = combined;
            result = EditResult::done (combined->id, msg);
            break;
        }
    }

    d.dropEmptySketches();
    return result;
}

} // namespace fd2
