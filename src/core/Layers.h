#pragma once

#include "Curve.h"
#include "Edits.h"
#include "Node.h"
#include "Types.h"

#include <optional>
#include <string>
#include <vector>

namespace fd2
{

/**
    Layers across the wavetable.

    A layer applies a wave to a base sound with a strength that changes across the wavetable:
    layer_add(base, wave, strength), where strength is usually a 'curve' node the user draws.
    Layers stack by nesting through their base input, so

        layer_add(layer_add(saw(), sine(phase, 2), curve), sine(phase, 5), curve)

    is saw() with the 2nd harmonic added where the first curve says, then the 5th where the second
    one says. The Layers view shows such a chain as a base plus one lane per layer. Because the
    stack is ordinary formula, everything else (undo, Mutate, sketches, saving) works with it.
*/
enum class BlendMode
{
    Add,      // layer_add:  base + wave * strength
    Subtract, // layer_sub:  base - wave * strength
    Blend,    // layer_mix:  crossfade from base to wave
    Multiply, // layer_ring: ring modulation, faded in by strength
    FM        // layer_fm:   the base played at a phase pushed by the wave
};

constexpr int kNumBlendModes = 5;

const char* blendFunction (BlendMode m);        // "layer_add"
const char* blendModeName (BlendMode m);        // "Add"
const char* blendModeDescription (BlendMode m); // one line, plain language
std::optional<BlendMode> blendModeOf (const Node& n);
inline bool isLayer (const Node& n) { return blendModeOf (n).has_value(); }

/** A layer whose wave input is still empty: added with "+ Layer", waiting for its source. */
inline bool isBlankLayer (const Node& n)
{
    return isLayer (n) && (n.children.size() < 2 || ! n.children[1] || n.children[1]->kind == NodeKind::Empty);
}

/** What the Layers view shows: a base sound and the layers on top of it, in the order they apply. */
struct LayerStack
{
    uint64_t topId = 0;             // the outermost layer, or the tree's root when there are none
    uint64_t baseId = 0;            // the sound under every layer
    std::vector<uint64_t> layerIds; // applied first (innermost) to last (outermost)

    bool hasLayers() const noexcept { return ! layerIds.empty(); }
};

/**
    The stack to show for a tree: the one holding `focusId` (usually the selection), otherwise the
    tree's first one, otherwise none (the base is the whole tree).
*/
LayerStack findLayerStack (const Node& root, uint64_t focusId);

/** The layer's strength node when it is a curve, else nullptr. */
const Node* strengthCurveNode (const Node& layer);
Node* strengthCurveNode (Node& layer);

/** The drawing the harmonic editor edits while n is selected: n itself when it is a drawn node, or a layer's
    source when that is one (so a layer's harmonics can be drawn with the layer selected); else nullptr. */
const Node* drawnNodeToEdit (const Node& n);
Node* drawnNodeToEdit (Node& n);

/** A 'curve' node holding this curve. */
NodePtr makeCurveNode (const Curve& curve);

// ---- Automation ------------------------------------------------------------------------
/**
    A curve node that drives an input other than a layer's strength automates that input across the
    wavetable: sine(phase, curve) with the curve's range set to 1..4 plays 1 to 4 cycles, following the
    drawing. The Layers view shows each one as an automation lane, below the layers.
*/
bool isLayerStrength (const Node& curveNode, const Node* parent);

/** The tree's automation curves (curve nodes that aren't a layer's strength), in pre-order. */
std::vector<const Node*> automationCurves (const Node& root);

/** Inputs that count something (cycles, steps, bits...): their automation plays whole numbers. */
bool inputWantsWholeNumbers (const std::string& inputName);

/** A range for automating an input that holds `value`: it holds the value with room either side. */
CurveRange automationRange (double value, bool whole);

/** Replaces the node with a curve node (automating that input). Selects the curve. */
EditResult automateNode (NodePtr& root, uint64_t targetId, const Curve& curve);

/** Puts a number back in an automation curve's place. Selects the number. */
EditResult removeAutomation (NodePtr& root, uint64_t curveId, double value);

/** A new layer around `base` with a curve node as its strength. */
NodePtr makeLayer (BlendMode mode, NodePtr base, NodePtr wave, const Curve& strength);

/** The wave for "harmonic n": sine(phase, n) in waveform mode, harmonic == n in spectral mode. */
NodePtr harmonicWave (int harmonic, Mode mode);

/** A short name for what a layer's wave is: "harmonic 4", "drawn harmonics", "fold(dry)", ... */
std::string describeLayerWave (const Node* wave, Mode mode);

// ---- Edits (each one is a single undo step in the app) ---------------------------------
/** Wraps `targetId` in a new layer: the target becomes the layer's base. Selects the new layer. */
EditResult wrapInLayer (NodePtr& root, uint64_t targetId, BlendMode mode, NodePtr wave, const Curve& strength,
                        const std::string& waveLabel);

/** Changes a layer's blend mode, keeping its base, wave and strength. */
EditResult setBlendMode (NodePtr& root, uint64_t layerId, BlendMode mode);

/** Removes a layer and puts its base in its place. */
EditResult removeLayer (NodePtr& root, uint64_t layerId);

/** Moves a layer one place later (+1, applied after the next one) or earlier (-1) in its stack. */
EditResult moveLayer (NodePtr& root, uint64_t layerId, int direction);

/** Gives a stack's base its own curve: the base becomes a layer added onto silence. */
EditResult layerTheBase (NodePtr& root, uint64_t baseId, const Curve& strength);

/** A copy of a layer for the clipboard: its blend mode, source and strength (drawings included), its base left empty. */
NodePtr copyOfLayer (const Node& layer);

/** Puts a copy of a layer over `targetId`, which becomes its base (the layer's own base is dropped). Selects it. */
EditResult pasteLayer (NodePtr& root, uint64_t targetId, const Node& layer);

} // namespace fd2
