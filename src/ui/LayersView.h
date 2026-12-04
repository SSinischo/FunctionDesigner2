#pragma once

#include "core/Layers.h"
#include "plugin/PluginProcessor.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace fd2
{

/**
    The Layers view: the formula's layer stack as lanes across the wavetable (see core/Layers.h).

    - A ruler at the top runs from the first frame to the last, with the current frame marked.
      Click or drag it to move the frame slider.
    - BASE is the sound under every layer. While it (or the outermost layer) is selected, two buttons pick
      what the preview shows: Base only, or Base + layers (selects the outermost layer: everything mixed).
    - Each layer has a lane: its blend mode and its source (each a button: click to change), mute,
      earlier / later and remove, and its strength curve across the wavetable.
    - Paint a lane to draw its curve (high = strong, low = off). Shift-drag draws a straight line,
      a dot can be dragged, double-click adds or removes a dot (while drawing, a readout shows the frame
      and the value). Ctrl-drag (Cmd on a Mac) erases every
      dot it sweeps across; Delete removes the dot under the mouse. Right-click for ready-made shapes,
      interpolation, smoothing, invert, copy and paste (on a dot: remove it).
    - Snap (next to "+ Layer") puts dots on a grid: columns across the wavetable, rows of strength.
      Alt-drag does the opposite of the Snap setting.
    - Smooth (next to Snap) irons the wobble out of freehand strokes as they are painted.
    - A lane can be made taller for precise drawing: its expand button, or drag its bottom edge.
    - Clicking a lane selects its layer; Delete removes it (the sound under it stays).
    - Automation: every 'curve' node that drives an input other than a layer's strength (e.g. sine's
      cycles) gets a lane below the layers, named for what it drives ("sine › cycles"). Right-click a
      number in the tree and Automate to make one; the lane's remove button puts a number back.
    - A curve's range is what the bottom and top of its lane stand for: 0-100% for a strength, any two
      values otherwise. Lanes with a range show its limits at the right of the header, beside the curve's
      top and bottom: drag one up or down to change it (Shift: fine), or double-click it to type a value
      (the drawing keeps its values). Right-click: Range..., Whole numbers (the value steps from one whole
      number to the next, and dots snap to them).
    - "+ Layer" adds a blank layer (muted, silent until it has a source) and selects it; right-click it
      for where new layers' curves start. A blank lane asks for its source: click it for drawn harmonics
      (type their numbers in the harmonic bars' right-click menu), waves, effects on your sound (with a
      dry/wet curve), sketches or the selected part, or drop any palette block or tree node on it.
      FM and Multiply are blend modes: pick them on the layer's mode chip.
    - Ctrl+C / Ctrl+X / Ctrl+V (or the lane's right-click menu) copy, cut and paste the selected layer:
      its blend mode, source and curve, drawn harmonics included (with a layer selected whose source is
      drawn, the harmonic bars edit that drawing). A pasted layer goes right after the
      selected one, or on top of the stack. The clipboard is the tree's too: a copied layer pastes over
      a tree node, and a copied tree node pastes here as a new layer playing it.
    - Any palette block or tree node (a copy) can be dropped here: between or below lanes it adds a layer
      playing it there (shapers as dry/wet, layer blocks as that blend mode); on a lane's header, or
      anywhere on a blank lane, it becomes the layer's source (shapers wrap a source it already has,
      layer blocks change the blend mode); on BASE, waves replace it and shapers wrap it. Motion blocks,
      parameters and live values dropped on a lane's curve drive its strength; 'curve' turns a formula
      strength back into a curve.

    Everything here is an edit of the formula, so it is undoable and shows in the tree and the text.
*/
class LayersView : public juce::Component,
                   public juce::DragAndDropTarget,
                   public juce::SettableTooltipClient,
                   private FD2Processor::Listener,
                   private juce::Timer
{
public:
    explicit LayersView (FD2Processor&);
    ~LayersView() override;

    /** Width to lay out to, and the minimum height (the view fills its viewport). */
    void setAvailableSize (int width, int minimumHeight);

    /** Adds a blank layer ("+ Layer"). With a target, it goes around that node instead of on top of the stack. */
    void addLayer (uint64_t targetId = 0);

    /** Where the n-th layer's curve is drawn (0 = applied first), in this component; empty if there is none. For tests. */
    juce::Rectangle<int> layerCurveArea (int layerIndex) const;
    /** The n-th layer's expand button, in this component; empty if there is none. For tests. */
    juce::Rectangle<int> layerExpandButton (int layerIndex) const;

    /** Called with the number of layers whenever it changes (for the tab's label). */
    std::function<void (int)> onLayerCountChanged;

    void lookAndFeelChanged() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragEnter (const SourceDetails&) override;
    void itemDragMove (const SourceDetails&) override;
    void itemDragExit (const SourceDetails&) override;
    void itemDropped (const SourceDetails&) override;

    /** Where the base lane is drawn, in this component. For tests. */
    juce::Rectangle<int> baseLaneBounds() const;
    /** Where the n-th layer's header is drawn (0 = applied first), in this component. For tests. */
    juce::Rectangle<int> layerHeaderBounds (int layerIndex) const;
    /** Where the n-th layer's source button is drawn (0 = applied first), in this component. For tests. */
    juce::Rectangle<int> layerSourceBounds (int layerIndex) const;
    /** Where the n-th automation lane's curve is drawn, in this component; empty if there is none. For tests. */
    juce::Rectangle<int> automationCurveArea (int index) const;
    /** Where the n-th automation lane's range limit (top or bottom) is drawn, in this component. For tests. */
    juce::Rectangle<int> automationLimitBounds (int index, bool high) const;

    /** How close (in pixels) the mouse must be to grab a dot; half the eraser's width. */
    static constexpr int kPointReach = 9, kEraserReach = 6;

    static constexpr int kRulerHeight = 30, kBaseHeight = 34, kLaneHeight = 50, kTallLaneHeight = 160, kMaxLaneHeight = 480;
    static int rulerHeight();
    static int baseHeight();
    static int defaultLaneHeight();
    static int tallLaneHeight();

    /** The base lane's preview buttons (Base only, or the base with every layer), shown while the base or the
        whole stack is selected; empty when they aren't shown. For tests. */
    juce::Rectangle<int> basePreviewButton (bool withLayers) const;

private:
    struct Lane
    {
        enum class Kind { Base, Layer, Automation };

        Kind kind = Kind::Layer;
        uint64_t nodeId = 0;   // the layer, the base, or the automation curve node
        uint64_t curveId = 0;  // the curve node this lane edits (0 = none)
        uint64_t waveId = 0;   // a layer's wave
        uint64_t topId = 0;    // the base's: the outermost layer (the base with every layer applied)
        BlendMode mode = BlendMode::Add;
        bool muted = false;
        bool selected = false;
        bool blank = false;    // a layer with no source yet
        bool removable = false; // an automation lane whose curve can be turned back into a number
        bool baseOnly = false;  // the base's: the base itself is selected (its preview is the base alone)
        bool withLayers = false; // the base's: the outermost layer is selected (the preview is the whole stack)
        juce::String label;    // what it plays, e.g. "harmonic 4"
        juce::String detail;   // e.g. "strength: sweep()" for a layer whose strength isn't a curve
        Curve curve;           // a copy, for painting
        std::vector<float> computed; // strength sampled across the wavetable, when it isn't a curve

        juce::Rectangle<int> bounds, header, area;
        juce::Rectangle<int> modeChip, waveLabel, detailArea, muteButton, upButton, downButton, removeButton, actionButton;
        juce::Rectangle<int> expandButton, resizeHandle;
        juce::Rectangle<int> soloButton, mixButton; // the base's preview buttons: Base only, Base + layers
        juce::Rectangle<int> highLabel, lowLabel; // the range's limits, at the right of the header (drag, or double-click to type)

        /** What its height is kept under (0 = it can't be resized). */
        uint64_t heightKey() const noexcept { return kind == Kind::Layer ? nodeId : (kind == Kind::Automation ? curveId : 0); }
    };

    enum class Drag { None, Paint, Line, Point, Erase, Ruler, Resize, Limit };

    struct DropTarget
    {
        enum class Kind { None, InsertLayer, SetWave, WrapWave, SetMode, SetStrength, ConvertToCurve, ReplaceBase, WrapBase };

        Kind kind = Kind::None;
        uint64_t nodeId = 0;
        BlendMode mode = BlendMode::Add;
        juce::Rectangle<int> highlight;
        bool isLine = false;
        juce::String hint;
        juce::Point<int> pos;
    };

    /** What a drop of a palette item or tree node (a drag description) at p does. */
    DropTarget resolveDropTarget (const juce::var& description, juce::Point<int> p) const;
    void updateDropTarget (const SourceDetails& d);
    void paintDropOverlay (juce::Graphics&);

    void documentChanged() override;
    void timerCallback() override;

    void rebuild();
    void layoutLanes();
    int contentHeight() const;

    Lane* laneAt (juce::Point<int> p);
    Lane* resizeHandleAt (juce::Point<int> p);
    int laneHeight (const Lane&) const;
    void setLaneHeight (uint64_t key, int height);
    /** Whether a lane is taller than the default (its expand button is lit). */
    bool isTall (const Lane&) const;
    /** Expands a lane to tallLaneHeight(), or back to the default. */
    void toggleTall (const Lane&);
    int pointAt (const Lane& lane, juce::Point<int> p) const;
    float xToFrame (const Lane& lane, int x) const;
    /** The height (0..1) at y; on a whole-numbers curve, the nearest whole number's height. */
    float yToValue (const Lane& lane, int y) const;
    /** Whether a lane shows its range's limits (automation, or a strength with a range of its own). */
    static bool showsLimits (const Lane&);
    /** Asks for a curve's new limits. */
    void editRange (const Lane&);
    /** Asks for one of a curve's limits (double-click on it). */
    void editLimit (const Lane&, bool high);
    /** Moves the dragged limit by dy pixels (up = more; Shift: fine steps) and shows the curve with it. */
    void dragLimit (int dy, bool fine);
    float frameToX (const juce::Rectangle<int>& area, float frame) const;

    void paintRuler (juce::Graphics&);
    void paintBase (juce::Graphics&, const Lane&);
    void paintLane (juce::Graphics&, const Lane&);
    void paintCurveArea (juce::Graphics&, const Lane&, juce::Colour colour);
    void paintEmptyHint (juce::Graphics&, juce::Rectangle<int> area);

    void showModeMenu (const Lane&);
    void showLaneMenu (const Lane&, float frameAtMouse, int pointAtMouse);
    void showWaveMenu (const Lane&);
    void showNewLayerStartMenu();
    /** Scrolls the viewport holding this view so the selected layer's lane shows. */
    void revealSelectedLayer();
    void applyPaint (Lane&);
    void applySnappedPaint();
    void applyErase (const Lane&);
    /** Whether a dot is under the eraser: hovering with Ctrl held, or during a Ctrl-drag. */
    bool underEraser (const Lane&, const CurvePoint&) const;
    bool removePoint (const Lane&, int point);

    // Snapping to the grid
    bool snapActive (const juce::ModifierKeys&) const;
    float snapFrame (float frame) const;
    float snapValue (const Lane&, float value) const;
    void showSnapMenu();
    void updateSnapButton();

    // Smoothing freehand strokes
    static double smoothAmount (int level);
    void showSmoothMenu();
    void updateSmoothButton();
    juce::PopupMenu buildSourceMenu (std::vector<FD2Processor::NewLayer>& sources, int idOffset = 0);

    // Copy, cut and paste layers. The clipboard is shared with the tree (see copyNodeToClipboard).
    void copyLayer (uint64_t layerId);
    void cutLayer (uint64_t layerId);
    /** Pastes over targetId (a layer: the pasted one applies right after it), or on top of the stack with 0. */
    void pasteLayer (uint64_t targetId);
    std::vector<float> sampleStrength (const Node& strength) const;

    static juce::Colour colourFor (BlendMode m);

    FD2Processor& proc;
    std::vector<Lane> lanes;
    /** A TextButton that remembers the mouse buttons of its last click (right-click opens a menu). */
    struct MenuButton : public juce::TextButton
    {
        using juce::TextButton::TextButton;
        juce::ModifierKeys clickMods;
        void clicked (const juce::ModifierKeys& mods) override { clickMods = mods; }
    };

    MenuButton addButton { "+ Layer" };
    juce::TextButton snapButton { "Snap" };
    juce::TextButton smoothButton { "Smooth" };
    int shownSnapState = -1, shownSmoothLevel = -1;
    juce::Rectangle<int> rulerArea, rulerHeader;
    int availableWidth = 600, minimumHeight = 200;
    int lastLayerCount = -1;
    float shownFrame = -1.0f;

    // Painting
    Drag drag = Drag::None;
    uint64_t dragCurveId = 0;
    int dragPoint = -1;
    Curve strokeStart;
    std::vector<float> cells;
    int cellMin = 0, cellMax = 0, lastCell = -1;
    float lastValue = 0.0f;
    juce::Point<float> lineStart; // frame, value
    bool strokeMoved = false;
    bool strokeSnapped = false;          // this paint stroke puts dots on the grid
    std::vector<float> gridValues;       // per grid column edge: the painted value, or < 0 if not painted
    int gridMin = 0, gridMax = 0, lastGrid = -1;
    float eraseFrom = 0.0f, eraseTo = 0.0f, eraseAt = 0.0f; // frames the eraser has swept, and where it is now

    // Dragging a range limit (strokeStart holds the curve as it was)
    bool limitHigh = false;   // the top limit is dragged (else the bottom one)
    double limitValue = 0.0;  // where the drag has taken it, before rounding
    int limitLastY = 0;

    // Making a lane taller
    uint64_t resizeKey = 0;
    int resizeStartHeight = 0;

    // Hover
    uint64_t hoverCurveId = 0;
    int hoverPoint = -1;
    uint64_t hoverResizeKey = 0;
    uint64_t hoverSourceId = 0; // the layer whose source button is under the mouse
    bool hoverErase = false;  // Ctrl held over hoverCurveId's lane
    bool hoverLimit = false;  // over a range limit (they light up)
    float hoverFrame = 0.0f;
    juce::Point<int> lastMousePos;
    bool deletedPointHere = false; // Delete just removed the dot under the mouse: a second press doesn't remove the layer

    // The value under the mouse while a curve is drawn
    juce::Point<int> readoutPos;
    float readoutHeight = 0.0f;
    float readoutFrame = 0.0f;

    // Drag-and-drop from the palette
    DropTarget dropTarget;

    static Curve clipboard;
    static bool clipboardFull;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LayersView)
};

} // namespace fd2
