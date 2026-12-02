#include "Node.h"

#include <algorithm>
#include <atomic>

namespace fd2
{

uint64_t newNodeId()
{
    static std::atomic<uint64_t> counter { 1 };
    return counter.fetch_add (1);
}

static NodePtr makeNode (NodeKind kind)
{
    auto n = std::make_shared<Node>();
    n->kind = kind;
    n->id = newNodeId();
    return n;
}

NodePtr makeNumber (double value)
{
    auto n = makeNode (NodeKind::Number);
    n->number = value;
    return n;
}

NodePtr makeVariable (const std::string& name)
{
    auto n = makeNode (NodeKind::Variable);
    n->name = name;
    return n;
}

NodePtr makeParam (const std::string& name)
{
    auto n = makeNode (NodeKind::Param);
    n->name = name;
    return n;
}

NodePtr makeOperator (const std::string& symbol, std::vector<NodePtr> children)
{
    auto n = makeNode (NodeKind::Operator);
    n->name = symbol;
    n->children = std::move (children);
    return n;
}

NodePtr makeCall (const std::string& function, std::vector<NodePtr> children)
{
    auto n = makeNode (NodeKind::Call);
    n->name = function;
    n->children = std::move (children);
    return n;
}

NodePtr makeEmpty()
{
    return makeNode (NodeKind::Empty);
}

NodePtr cloneTree (const Node& node, bool freshIds)
{
    auto copy = std::make_shared<Node>();
    copy->kind = node.kind;
    copy->number = node.number;
    copy->name = node.name;
    copy->bypassed = node.bypassed;
    copy->collapsed = node.collapsed;
    copy->id = freshIds ? newNodeId() : node.id;
    copy->levels = node.levels;
    copy->phases = node.phases;
    copy->partialLevels = node.partialLevels;
    copy->partialPhases = node.partialPhases;
    copy->curve = node.curve;
    copy->sample = node.sample;
    copy->children.reserve (node.children.size());

    for (auto& c : node.children)
        copy->children.push_back (c ? cloneTree (*c, freshIds) : makeEmpty());

    return copy;
}

NodePtr* findSlot (NodePtr& root, uint64_t id)
{
    if (! root)
        return nullptr;

    if (root->id == id)
        return &root;

    for (auto& c : root->children)
        if (auto* s = findSlot (c, id))
            return s;

    return nullptr;
}

static Node* findNodeImpl (Node* n, uint64_t id)
{
    if (n == nullptr)
        return nullptr;

    if (n->id == id)
        return n;

    for (auto& c : n->children)
        if (auto* found = findNodeImpl (c.get(), id))
            return found;

    return nullptr;
}

Node* findNode (const NodePtr& root, uint64_t id)
{
    return findNodeImpl (root.get(), id);
}

static Node* findParentImpl (Node* n, uint64_t id, size_t* indexOut)
{
    if (n == nullptr)
        return nullptr;

    for (size_t i = 0; i < n->children.size(); ++i)
    {
        if (n->children[i] && n->children[i]->id == id)
        {
            if (indexOut != nullptr)
                *indexOut = i;
            return n;
        }

        if (auto* p = findParentImpl (n->children[i].get(), id, indexOut))
            return p;
    }

    return nullptr;
}

Node* findParent (const NodePtr& root, uint64_t id, size_t* indexOut)
{
    return findParentImpl (root.get(), id, indexOut);
}

bool containsId (const Node& subtree, uint64_t id)
{
    if (subtree.id == id)
        return true;

    for (auto& c : subtree.children)
        if (c && containsId (*c, id))
            return true;

    return false;
}

void visitTree (const Node& node, const std::function<void (const Node&, const Node*, int)>& fn,
                const Node* parent, int depth)
{
    fn (node, parent, depth);

    for (auto& c : node.children)
        if (c)
            visitTree (*c, fn, &node, depth + 1);
}

int countNodes (const Node& node)
{
    int total = 1;

    for (auto& c : node.children)
        if (c)
            total += countNodes (*c);

    return total;
}

Node* firstEmpty (Node& node)
{
    if (node.kind == NodeKind::Empty)
        return &node;

    for (auto& c : node.children)
        if (c)
            if (auto* e = firstEmpty (*c))
                return e;

    return nullptr;
}

static void collectDrawn (Node& n, std::vector<Node*>& out)
{
    if (n.isDrawn())
        out.push_back (&n);

    for (auto& c : n.children)
        if (c)
            collectDrawn (*c, out);
}

std::vector<Node*> drawnNodes (Node& root)
{
    std::vector<Node*> out;
    collectDrawn (root, out);
    return out;
}

std::vector<const Node*> drawnNodes (const Node& root)
{
    std::vector<const Node*> out;
    visitTree (root, [&out] (const Node& n, const Node*, int) { if (n.isDrawn()) out.push_back (&n); });
    return out;
}

std::vector<Node*> curveNodes (Node& root)
{
    std::vector<Node*> out;
    std::function<void (Node&)> collect = [&] (Node& n)
    {
        if (n.isCurve())
            out.push_back (&n);
        for (auto& c : n.children)
            if (c)
                collect (*c);
    };
    collect (root);
    return out;
}

std::vector<const Node*> curveNodes (const Node& root)
{
    std::vector<const Node*> out;
    visitTree (root, [&out] (const Node& n, const Node*, int) { if (n.isCurve()) out.push_back (&n); });
    return out;
}

std::vector<Node*> sampleNodes (Node& root)
{
    std::vector<Node*> out;
    std::function<void (Node&)> collect = [&] (Node& n)
    {
        if (n.isSample())
            out.push_back (&n);
        for (auto& c : n.children)
            if (c)
                collect (*c);
    };
    collect (root);
    return out;
}

std::vector<const Node*> sampleNodes (const Node& root)
{
    std::vector<const Node*> out;
    visitTree (root, [&out] (const Node& n, const Node*, int) { if (n.isSample()) out.push_back (&n); });
    return out;
}

NodePtr makeSampleNode (SampleTablePtr table)
{
    auto n = makeCall ("sample", { makeEmpty(), makeEmpty() });
    n->sample = std::move (table);
    return n;
}

void transferDrawings (const Node& from, Node& to)
{
    const auto source = drawnNodes (from);
    auto dest = drawnNodes (to);

    for (size_t i = 0; i < source.size() && i < dest.size(); ++i)
    {
        if (dest[i]->levels.empty() && dest[i]->partialLevels.empty())
        {
            dest[i]->levels = source[i]->levels;
            dest[i]->partialLevels = source[i]->partialLevels;
        }
        if (dest[i]->phases.empty() && dest[i]->partialPhases.empty())
        {
            dest[i]->phases = source[i]->phases;
            dest[i]->partialPhases = source[i]->partialPhases;
        }
    }

    const auto sourceCurves = curveNodes (from);
    auto destCurves = curveNodes (to);

    for (size_t i = 0; i < sourceCurves.size() && i < destCurves.size(); ++i)
        if (destCurves[i]->curve.points.empty())
            destCurves[i]->curve = sourceCurves[i]->curve;

    const auto sourceSamples = sampleNodes (from);
    auto destSamples = sampleNodes (to);

    for (size_t i = 0; i < sourceSamples.size() && i < destSamples.size(); ++i)
        if (destSamples[i]->sample == nullptr)
            destSamples[i]->sample = sourceSamples[i]->sample;
}

std::string curvesToString (const Node& root)
{
    std::string s;
    bool first = true;
    for (auto* n : curveNodes (root))
    {
        if (! first)
            s += '|';
        s += curveToString (n->curve);
        first = false;
    }
    return s;
}

void curvesFromString (Node& root, const std::string& text)
{
    auto nodes = curveNodes (root);
    size_t start = 0;

    for (size_t i = 0; i < nodes.size() && start <= text.size(); ++i)
    {
        const auto end = std::min (text.find ('|', start), text.size());
        Curve c;
        if (curveFromString (text.substr (start, end - start), c))
            nodes[i]->curve = std::move (c);
        start = end + 1;
    }
}

void setAllDrawings (Node& root, const std::vector<float>& levels)
{
    for (auto* n : drawnNodes (root))
        n->levels = levels;
}

} // namespace fd2
