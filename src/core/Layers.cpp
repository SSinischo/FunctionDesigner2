#include "Layers.h"

#include "Library.h"
#include "Printer.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace fd2
{

const char* blendFunction (BlendMode m)
{
    switch (m)
    {
        case BlendMode::Add:      return "layer_add";
        case BlendMode::Subtract: return "layer_sub";
        case BlendMode::Blend:    return "layer_mix";
        case BlendMode::Multiply: return "layer_ring";
        case BlendMode::FM:       return "layer_fm";
    }
    return "layer_add";
}

const char* blendModeName (BlendMode m)
{
    switch (m)
    {
        case BlendMode::Add:      return "Add";
        case BlendMode::Subtract: return "Subtract";
        case BlendMode::Blend:    return "Blend";
        case BlendMode::Multiply: return "Multiply";
        case BlendMode::FM:       return "FM";
    }
    return "";
}

const char* blendModeDescription (BlendMode m)
{
    switch (m)
    {
        case BlendMode::Add:      return "Sum with sound";
        case BlendMode::Subtract: return "Subtract from sound";
        case BlendMode::Blend:    return "Crossfade (dry/wet)";
        case BlendMode::Multiply: return "Ring modulation";
        case BlendMode::FM:       return "Phase modulation (waveform mode)";
    }
    return "";
}

std::optional<BlendMode> blendModeOf (const Node& n)
{
    if (n.kind != NodeKind::Call)
        return std::nullopt;

    for (int i = 0; i < kNumBlendModes; ++i)
        if (n.name == blendFunction ((BlendMode) i))
            return (BlendMode) i;

    return std::nullopt;
}

//==============================================================================
namespace
{
    bool pathTo (const Node& n, uint64_t id, std::vector<const Node*>& path)
    {
        path.push_back (&n);
        if (n.id == id)
            return true;

        for (auto& c : n.children)
            if (c && pathTo (*c, id, path))
                return true;

        path.pop_back();
        return false;
    }

    const Node* firstLayer (const Node& n)
    {
        if (isLayer (n))
            return &n;

        for (auto& c : n.children)
            if (c)
                if (auto* found = firstLayer (*c))
                    return found;

        return nullptr;
    }

    const Node* baseOf (const Node& layer)
    {
        return ! layer.children.empty() && layer.children[0] ? layer.children[0].get() : nullptr;
    }

    LayerStack stackFrom (const Node& top)
    {
        LayerStack s;
        s.topId = top.id;

        const Node* n = &top;
        while (n != nullptr && isLayer (*n))
        {
            s.layerIds.push_back (n->id);
            const Node* below = baseOf (*n);
            if (below == nullptr)
                break;
            n = below;
        }

        s.baseId = n != nullptr ? n->id : top.id;
        std::reverse (s.layerIds.begin(), s.layerIds.end());
        return s;
    }

    bool wholeNumber (double v) { return std::abs (v - std::round (v)) < 1.0e-9 && v >= 1.0 && v <= 4096.0; }

    /** Exchanges two adjacent layers of a stack (`inner` is `outer`'s base), keeping the chain itself in place. */
    void swapLayers (Node& outer, Node& inner)
    {
        std::swap (outer.id, inner.id);
        std::swap (outer.name, inner.name);
        std::swap (outer.bypassed, inner.bypassed);
        std::swap (outer.collapsed, inner.collapsed);

        std::vector<NodePtr> outerRest (outer.children.begin() + 1, outer.children.end());
        std::vector<NodePtr> innerRest (inner.children.begin() + 1, inner.children.end());
        outer.children.resize (1);
        inner.children.resize (1);
        outer.children.insert (outer.children.end(), innerRest.begin(), innerRest.end());
        inner.children.insert (inner.children.end(), outerRest.begin(), outerRest.end());
    }
} // namespace

LayerStack findLayerStack (const Node& root, uint64_t focusId)
{
    std::vector<const Node*> path;
    if (focusId != 0 && pathTo (root, focusId, path))
    {
        for (int i = (int) path.size() - 1; i >= 0; --i)
        {
            if (! isLayer (*path[(size_t) i]))
                continue;

            // Climb to the outermost layer of this chain (layers stack through their base input).
            while (i > 0 && isLayer (*path[(size_t) i - 1]) && baseOf (*path[(size_t) i - 1]) == path[(size_t) i])
                --i;
            return stackFrom (*path[(size_t) i]);
        }
    }

    if (auto* first = firstLayer (root))
        return stackFrom (*first);

    LayerStack none;
    none.topId = none.baseId = root.id;
    return none;
}

const Node* strengthCurveNode (const Node& layer)
{
    if (! isLayer (layer) || layer.children.size() < 3 || ! layer.children[2])
        return nullptr;
    return layer.children[2]->isCurve() ? layer.children[2].get() : nullptr;
}

Node* strengthCurveNode (Node& layer)
{
    return const_cast<Node*> (strengthCurveNode (static_cast<const Node&> (layer)));
}

const Node* drawnNodeToEdit (const Node& n)
{
    if (n.isDrawn())
        return &n;
    if (isLayer (n) && n.children.size() > 1 && n.children[1] && n.children[1]->isDrawn())
        return n.children[1].get();
    return nullptr;
}

Node* drawnNodeToEdit (Node& n)
{
    return const_cast<Node*> (drawnNodeToEdit (static_cast<const Node&> (n)));
}

NodePtr makeCurveNode (const Curve& curve)
{
    auto n = makeVariable ("curve");
    n->curve = curve;
    return n;
}

bool isLayerStrength (const Node& curveNode, const Node* parent)
{
    return parent != nullptr && isLayer (*parent) && parent->children.size() > 2 && parent->children[2].get() == &curveNode;
}

std::vector<const Node*> automationCurves (const Node& root)
{
    std::vector<const Node*> out;
    visitTree (root, [&out] (const Node& n, const Node* parent, int)
    {
        if (n.isCurve() && ! isLayerStrength (n, parent))
            out.push_back (&n);
    });
    return out;
}

bool inputWantsWholeNumbers (const std::string& inputName)
{
    return inputName == "cycles" || inputName == "count" || inputName == "bits";
}

namespace
{
    /** The nearest of 1, 2, 5, 10, 20, 50... at or above v. */
    double niceCeiling (double v)
    {
        if (v <= 0.0)
            return 1.0;

        const double magnitude = std::pow (10.0, std::floor (std::log10 (v)));
        for (double step : { 1.0, 2.0, 5.0, 10.0 })
            if (v <= step * magnitude * (1.0 + 1.0e-9))
                return step * magnitude;

        return 10.0 * magnitude;
    }
} // namespace

CurveRange automationRange (double value, bool whole)
{
    if (! std::isfinite (value))
        value = 0.0;

    double lo = 0.0, hi = 1.0;
    if (whole)
    {
        // Counts: from 1 (or the value, if it is lower) up to at least 8.
        lo = std::min (1.0, std::floor (value));
        hi = std::max ({ lo + 7.0, 8.0, niceCeiling (value * 2.0) });
    }
    else if (value > 1.0)                  { lo = 0.0; hi = niceCeiling (value * 2.0); }
    else if (value < 0.0 && value >= -1.0) { lo = -1.0; hi = 1.0; }
    else if (value < -1.0)                 { hi = niceCeiling (-value * 2.0); lo = -hi; }

    return makeCurveRange (lo, hi, whole).value_or (CurveRange {});
}

EditResult automateNode (NodePtr& root, uint64_t targetId, const Curve& curve)
{
    auto* slot = findSlot (root, targetId);
    if (slot == nullptr)
        return EditResult::none();

    auto n = makeCurveNode (curve);
    const auto id = n->id;
    *slot = std::move (n);
    return EditResult::done (id, "Automated");
}

EditResult removeAutomation (NodePtr& root, uint64_t curveId, double value)
{
    auto* slot = findSlot (root, curveId);
    if (slot == nullptr || ! (*slot)->isCurve())
        return EditResult::none();

    auto n = makeNumber (std::isfinite (value) ? std::round (value * 1000.0) / 1000.0 : 0.0);
    const auto id = n->id;
    *slot = std::move (n);
    return EditResult::done (id, "Automation removed");
}

NodePtr makeLayer (BlendMode mode, NodePtr base, NodePtr wave, const Curve& strength)
{
    std::vector<NodePtr> kids { base ? base : makeEmpty(), wave ? wave : makeEmpty(), makeCurveNode (strength) };
    if (mode == BlendMode::FM)
        kids.push_back (makeEmpty()); // depth: its default
    return makeCall (blendFunction (mode), std::move (kids));
}

NodePtr harmonicWave (int harmonic, Mode mode)
{
    harmonic = std::max (1, harmonic);
    if (mode == Mode::Spectral)
        return makeOperator ("==", { makeVariable ("harmonic"), makeNumber (harmonic) });
    return makeCall ("sine", { makeVariable ("phase"), makeNumber (harmonic) });
}

std::string describeLayerWave (const Node* wave, Mode mode)
{
    if (wave == nullptr || wave->kind == NodeKind::Empty)
        return mode == Mode::Spectral ? "empty (uses sine(phase, 2))" : "harmonic 2 (the default)";

    const auto& w = *wave;

    if (w.isDrawn())
        return "drawn harmonics";

    if (w.kind == NodeKind::Variable && w.name == "dry")
        return "your sound (dry)";

    // sine(phase, n) or sine(_, n): harmonic n.
    if (w.kind == NodeKind::Call && w.name == "sine" && ! w.bypassed)
    {
        const Node* ph = w.children.size() > 0 ? w.children[0].get() : nullptr;
        const Node* cy = w.children.size() > 1 ? w.children[1].get() : nullptr;
        const bool plainPhase = ph == nullptr || ph->kind == NodeKind::Empty || (ph->kind == NodeKind::Variable && ph->name == "phase");
        if (plainPhase && (cy == nullptr || cy->kind == NodeKind::Empty))
            return "harmonic 1";
        if (plainPhase && cy->kind == NodeKind::Number && wholeNumber (cy->number))
            return "harmonic " + formatNumber (cy->number);
    }

    // harmonic == n (spectral mode).
    if (w.kind == NodeKind::Operator && w.name == "==" && w.children.size() == 2 && w.children[0] && w.children[1])
    {
        const auto& a = *w.children[0];
        const auto& b = *w.children[1];
        if (a.kind == NodeKind::Variable && a.name == "harmonic" && b.kind == NodeKind::Number && wholeNumber (b.number))
            return "harmonic " + formatNumber (b.number) + (mode == Mode::Spectral ? "" : " (spectral)");
    }

    // An effect on the sound under the layer: fold(dry, 0.7) is "fold of your sound".
    if (w.kind == NodeKind::Call && ! w.children.empty() && w.children[0]
        && w.children[0]->kind == NodeKind::Variable && w.children[0]->name == "dry")
        return w.name + " of your sound";

    auto t = toText (w);
    return t.size() > 34 ? t.substr (0, 31) + "..." : t;
}

//==============================================================================
EditResult wrapInLayer (NodePtr& root, uint64_t targetId, BlendMode mode, NodePtr wave, const Curve& strength,
                        const std::string& waveLabel)
{
    auto* slot = findSlot (root, targetId);
    if (slot == nullptr)
        return EditResult::none ("Nothing selected");

    NodePtr base = *slot;
    auto layer = makeLayer (mode, base->kind == NodeKind::Empty ? makeEmpty() : base, std::move (wave), strength);
    *slot = layer;

    std::string msg = std::string (blendModeName (mode)) + " layer: " + waveLabel;
    return EditResult::done (layer->id, msg);
}

EditResult setBlendMode (NodePtr& root, uint64_t layerId, BlendMode mode)
{
    auto* n = findNode (root, layerId);
    if (n == nullptr || ! isLayer (*n))
        return EditResult::none ("Select a layer first.");

    const auto old = *blendModeOf (*n);
    if (old == mode)
        return EditResult::none();

    n->name = blendFunction (mode);
    if (mode == BlendMode::FM && n->children.size() < 4)
        n->children.resize (4);
    if (mode != BlendMode::FM && n->children.size() > 3)
        n->children.resize (3);
    for (auto& c : n->children)
        if (! c)
            c = makeEmpty();

    return EditResult::done (layerId, std::string ("Blend mode: ") + blendModeName (mode));
}

EditResult removeLayer (NodePtr& root, uint64_t layerId)
{
    auto* slot = findSlot (root, layerId);
    if (slot == nullptr || ! isLayer (**slot))
        return EditResult::none ("Select a layer first.");

    NodePtr base = ! (*slot)->children.empty() && (*slot)->children[0] ? (*slot)->children[0] : makeEmpty();
    *slot = base;
    return EditResult::done (base->id, "Layer removed");
}

EditResult moveLayer (NodePtr& root, uint64_t layerId, int direction)
{
    auto* n = findNode (root, layerId);
    if (n == nullptr || ! isLayer (*n) || direction == 0)
        return EditResult::none();

    if (direction > 0)
    {
        // Later: swap with the layer it is the base of.
        size_t index = 0;
        auto* parent = findParent (root, layerId, &index);
        if (parent == nullptr || index != 0 || ! isLayer (*parent))
            return EditResult::none ("Already last");
        swapLayers (*parent, *n);
    }
    else
    {
        Node* below = n->children.empty() || ! n->children[0] ? nullptr : n->children[0].get();
        if (below == nullptr || ! isLayer (*below))
            return EditResult::none ("Already first");
        swapLayers (*n, *below);
    }

    return EditResult::done (layerId, direction > 0 ? "Layer moved later" : "Layer moved earlier");
}

EditResult layerTheBase (NodePtr& root, uint64_t baseId, const Curve& strength)
{
    auto* slot = findSlot (root, baseId);
    if (slot == nullptr)
        return EditResult::none();

    if ((*slot)->kind == NodeKind::Empty)
        return EditResult::none ("Base is empty");

    auto layer = makeLayer (BlendMode::Add, makeEmpty(), *slot, strength);
    *slot = layer;
    return EditResult::done (layer->id, "Base converted to layer");
}

NodePtr copyOfLayer (const Node& layer)
{
    auto copy = cloneTree (layer, true);
    if (! copy->children.empty())
        copy->children[0] = makeEmpty();
    return copy;
}

EditResult pasteLayer (NodePtr& root, uint64_t targetId, const Node& layer)
{
    if (! isLayer (layer))
        return EditResult::none ("Not a layer");

    auto* slot = findSlot (root, targetId);
    if (slot == nullptr)
        return EditResult::none ("Nothing selected");

    auto fresh = cloneTree (layer, true);
    if (fresh->children.empty())
        fresh->children.push_back (makeEmpty());
    fresh->children[0] = (*slot)->kind == NodeKind::Empty ? makeEmpty() : *slot;
    *slot = fresh;

    return EditResult::done (fresh->id, "Layer pasted");
}

} // namespace fd2
