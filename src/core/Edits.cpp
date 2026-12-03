#include "Edits.h"

#include "Library.h"
#include "Parser.h"
#include "Printer.h"

namespace fd2
{

namespace
{
    std::string shortText (const Node& n)
    {
        auto t = toText (n);
        if (t.size() > 28)
            t = t.substr (0, 25) + "...";
        return t;
    }
} // namespace

bool InsertItem::wrapsByDefault() const
{
    switch (kind)
    {
        case Kind::Function:
        case Kind::Operator: return true;
        case Kind::Snippet:  return snippet != nullptr && firstEmpty (*snippet) != nullptr;
        default:             return false;
    }
}

NodePtr InsertItem::instantiate() const
{
    const auto& lib = Library::instance();

    switch (kind)
    {
        case Kind::Function:
        {
            std::vector<NodePtr> kids;
            if (auto* f = lib.function (name))
            {
                for (size_t i = 0; i < f->args.size(); ++i)
                    kids.push_back (makeEmpty());

                // A layer starts with a curve to draw its strength with (full everywhere until you paint it).
                if (f->category == Category::Layer && kids.size() >= 3)
                {
                    kids[2] = makeVariable ("curve");
                    kids[2]->curve = Curve::full();
                }
            }
            return makeCall (name, std::move (kids));
        }

        case Kind::Operator:
            if (lib.unaryOperator (name) != nullptr && lib.binaryOperator (name) == nullptr)
                return makeOperator (name, { makeEmpty() });
            return makeOperator (name, { makeEmpty(), makeEmpty() });

        case Kind::Variable:
        {
            auto v = makeVariable (name);
            if (v->isCurve())
                v->curve = Curve::full();
            return v;
        }
        case Kind::Number:   return makeNumber (value);
        case Kind::Param:    return makeParam (name);
        case Kind::Snippet:  return snippet ? cloneTree (*snippet, true) : makeEmpty();
    }

    return makeEmpty();
}

std::string InsertItem::label() const
{
    const auto& lib = Library::instance();

    switch (kind)
    {
        case Kind::Function: return name + "()";
        case Kind::Operator:
            if (auto* o = lib.binaryOperator (name)) return o->display + " (" + o->label + ")";
            if (auto* o = lib.unaryOperator (name))  return o->label;
            return name;
        case Kind::Variable:
        case Kind::Param:    return name;
        case Kind::Number:   return formatNumber (value);
        case Kind::Snippet:  return snippet ? shortText (*snippet) : "snippet";
    }

    return {};
}

std::string describeInsert (const NodePtr& root, uint64_t targetId, const InsertItem& item, bool invert)
{
    auto* target = findNode (root, targetId);
    if (target == nullptr)
        return {};

    if (target->kind == NodeKind::Empty)
        return "Fill with " + item.label();

    if (item.wrapsByDefault() && ! invert)
        return "Wrap in " + item.label();

    return "Replace with " + item.label();
}

EditResult applyInsert (NodePtr& root, uint64_t targetId, const InsertItem& item, bool invert)
{
    auto* slot = findSlot (root, targetId);
    if (slot == nullptr)
        return EditResult::none ("Nothing selected");

    NodePtr target = *slot;
    NodePtr fresh = item.instantiate();

    if (target->kind == NodeKind::Empty)
    {
        *slot = fresh;
        return EditResult::done (fresh->id, "Inserted " + item.label() + ".");
    }

    if (item.wrapsByDefault() && ! invert)
    {
        auto* hole = firstEmpty (*fresh);
        auto* holeSlot = hole != nullptr ? findSlot (fresh, hole->id) : nullptr;

        if (holeSlot != nullptr)
        {
            *holeSlot = target;
            *slot = fresh;
            return EditResult::done (fresh->id, "Wrapped " + shortText (*target) + " in " + item.label() + ".");
        }
    }

    *slot = fresh;
    return EditResult::done (fresh->id, "Replaced " + shortText (*target) + " with " + item.label() + ".");
}

std::string describeNodeDrop (const NodePtr& root, uint64_t sourceId, uint64_t targetId, bool copy)
{
    if (sourceId == targetId)
        return {};

    auto* src = findNode (root, sourceId);
    auto* tgt = findNode (root, targetId);
    if (src == nullptr || tgt == nullptr)
        return {};

    if (copy)
        return tgt->kind == NodeKind::Empty ? "Copy here" : "Replace with a copy";

    if (containsId (*src, targetId) || containsId (*tgt, sourceId))
        return "Can't move into own branch";

    return tgt->kind == NodeKind::Empty ? "Move here" : "Swap";
}

EditResult dropNode (NodePtr& root, uint64_t sourceId, uint64_t targetId, bool copy)
{
    if (sourceId == targetId)
        return EditResult::none();

    auto* src = findNode (root, sourceId);
    auto* tgt = findNode (root, targetId);
    if (src == nullptr || tgt == nullptr)
        return EditResult::none();

    if (copy)
    {
        auto clone = cloneTree (*src, true);
        auto* slot = findSlot (root, targetId);
        *slot = clone;
        return EditResult::done (clone->id, "Copied " + shortText (*clone) + ".");
    }

    if (containsId (*src, targetId) || containsId (*tgt, sourceId))
        return EditResult::none ("Can't move into own branch");

    if (tgt->kind == NodeKind::Empty)
    {
        auto* srcSlot = findSlot (root, sourceId);
        NodePtr moved = *srcSlot;
        *srcSlot = makeEmpty();
        auto* tgtSlot = findSlot (root, targetId);
        *tgtSlot = moved;
        return EditResult::done (moved->id, "Moved " + shortText (*moved) + ".");
    }

    auto* a = findSlot (root, sourceId);
    auto* b = findSlot (root, targetId);
    std::swap (*a, *b);
    return EditResult::done (sourceId, "Swapped two branches.");
}

EditResult deleteNode (NodePtr& root, uint64_t id)
{
    auto* slot = findSlot (root, id);
    if (slot == nullptr || (*slot)->kind == NodeKind::Empty)
        return EditResult::none();

    auto empty = makeEmpty();
    *slot = empty;
    return EditResult::done (empty->id, "Deleted");
}

EditResult unwrapNode (NodePtr& root, uint64_t id)
{
    auto* slot = findSlot (root, id);
    if (slot == nullptr || (*slot)->children.empty())
        return EditResult::none ("Can't unwrap this node");

    NodePtr keep;
    for (auto& c : (*slot)->children)
    {
        if (c && c->kind != NodeKind::Empty)
        {
            keep = c;
            break;
        }
    }

    if (! keep)
        keep = makeEmpty();

    const auto name = Library::instance().displayName (**slot);
    *slot = keep;
    return EditResult::done (keep->id, "Removed " + name + " and kept its input.");
}

EditResult toggleBypass (NodePtr& root, uint64_t id)
{
    auto* n = findNode (root, id);
    if (n == nullptr || ! n->canBypass())
        return EditResult::none ("Can't bypass this node");

    n->bypassed = ! n->bypassed;
    const auto name = Library::instance().displayName (*n);
    return EditResult::done (id, n->bypassed ? "Bypassed " + name
                                             : "Enabled " + name);
}

NodePtr substituteArgs (const Node& body, const std::vector<std::pair<std::string, NodePtr>>& args)
{
    if (body.kind == NodeKind::Variable || body.kind == NodeKind::Param)
        for (auto& [name, tree] : args)
            if (name == body.name && tree)
                return cloneTree (*tree, true);

    auto copy = std::make_shared<Node>();
    copy->kind = body.kind;
    copy->number = body.number;
    copy->name = body.name;
    copy->bypassed = body.bypassed;
    copy->levels = body.levels;
    copy->phases = body.phases;
    copy->partialLevels = body.partialLevels;
    copy->partialPhases = body.partialPhases;
    copy->curve = body.curve;
    copy->sample = body.sample;
    copy->id = newNodeId();

    for (auto& c : body.children)
        copy->children.push_back (c ? substituteArgs (*c, args) : makeEmpty());

    return copy;
}

namespace
{
    /** 'dry' inside a layer's wave input means the layer's base; opening the box writes that out.
        A nested layer's own wave input keeps its 'dry' (that one is its own base). */
    void replaceDry (NodePtr& slot, const Node& base)
    {
        if (! slot)
            return;

        if (slot->kind == NodeKind::Variable && slot->name == "dry")
        {
            slot = cloneTree (base, true);
            return;
        }

        const auto* f = slot->kind == NodeKind::Call ? Library::instance().function (slot->name) : nullptr;
        for (size_t i = 0; i < slot->children.size(); ++i)
            if (f == nullptr || f->dryInput != (int) i)
                replaceDry (slot->children[i], base);
    }
} // namespace

EditResult expandBlock (NodePtr& root, uint64_t id)
{
    auto* slot = findSlot (root, id);
    if (slot == nullptr)
        return EditResult::none();

    const auto& node = **slot;
    const auto* def = node.kind == NodeKind::Call ? Library::instance().function (node.name) : nullptr;

    if (def == nullptr || ! def->isBlock())
        return EditResult::none ("Not a block");

    if (node.bypassed)
        return EditResult::none ("Unbypass the block first");

    std::vector<std::pair<std::string, NodePtr>> args;
    for (size_t i = 0; i < def->args.size(); ++i)
    {
        NodePtr a = i < node.children.size() ? node.children[i] : nullptr;
        if (! a || a->kind == NodeKind::Empty)
            a = def->args[i].defaultTree;
        args.emplace_back (def->args[i].name, a);
    }

    if (def->dryInput > 0 && (size_t) def->dryInput < args.size() && args[(size_t) def->dryInput].second)
    {
        auto wave = cloneTree (*args[(size_t) def->dryInput].second, true);
        replaceDry (wave, *args[0].second);
        args[(size_t) def->dryInput].second = wave;
    }

    auto expanded = substituteArgs (*def->bodyTree, args);
    const auto name = node.name;
    *slot = expanded;
    return EditResult::done (expanded->id, "Opened " + name);
}

EditResult replaceWithExpression (NodePtr& root, uint64_t id, const std::string& text)
{
    auto* slot = findSlot (root, id);
    if (slot == nullptr)
        return EditResult::none();

    auto parsed = parseFormula (text);
    if (! parsed.ok())
        return EditResult::none (parsed.error);

    transferDrawings (**slot, *parsed.root); // retyping a part keeps its drawings
    *slot = parsed.root;
    return EditResult::done (parsed.root->id, "Changed to " + shortText (*parsed.root) + ".");
}

EditResult numberToParam (NodePtr& root, uint64_t id, const std::string& paramName)
{
    auto* slot = findSlot (root, id);
    if (slot == nullptr || (*slot)->kind != NodeKind::Number)
        return EditResult::none ("Not a number");

    auto p = makeParam (paramName);
    *slot = p;
    return EditResult::done (p->id, "Made parameter '" + paramName + "'");
}

int renameParamInTree (Node& root, const std::string& from, const std::string& to)
{
    int count = 0;

    if (root.kind == NodeKind::Param && root.name == from)
    {
        root.name = to;
        ++count;
    }

    for (auto& c : root.children)
        if (c)
            count += renameParamInTree (*c, from, to);

    return count;
}

//==============================================================================
namespace
{
    NodePtr copiedNode;
    std::string copiedText;

    std::string trimmed (const std::string& s)
    {
        const auto a = s.find_first_not_of (" \t\r\n");
        if (a == std::string::npos)
            return {};
        const auto b = s.find_last_not_of (" \t\r\n");
        return s.substr (a, b - a + 1);
    }
} // namespace

std::string copyNodeToClipboard (const Node& n)
{
    copiedNode = cloneTree (n, false);
    copiedText = toText (n);
    return copiedText;
}

NodePtr nodeFromClipboard (const std::string& text, std::string& error)
{
    const auto t = trimmed (text);
    if (copiedNode != nullptr && (t.empty() || t == trimmed (copiedText)))
        return cloneTree (*copiedNode, true);

    auto parsed = parseFormula (t);
    if (! parsed.ok())
    {
        error = parsed.error;
        return nullptr;
    }
    return parsed.root;
}

} // namespace fd2
