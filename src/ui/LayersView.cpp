#include "LayersView.h"

#include "core/Compiler.h"
#include "core/Library.h"
#include "core/Parser.h"
#include "core/Printer.h"
#include "ui/Palette.h"
#include "ui/Prompt.h"
#include "ui/Theme.h"

namespace fd2
{

Curve LayersView::clipboard;
bool LayersView::clipboardFull = false;

namespace
{
    constexpr int kHeaderMin = 210, kHeaderMax = 300, kGap = 8;
    constexpr int kStartEverywhere = 9001, kStartAroundHere = 9002, kStartNowhere = 9003;

    /** Sets where new layers' curves start from a menu result (kStartEverywhere...kStartNowhere). */
    void setNewLayerStart (FD2Processor& proc, int menuResult)
    {
        proc.uiNewLayerStart = menuResult - kStartEverywhere;
        proc.setStatus (menuResult == kStartEverywhere ? "New layers: everywhere"
                        : menuResult == kStartAroundHere ? "New layers: around current frame"
                                                         : "New layers: nowhere");
    }

    /** A typed number; only plain numbers count ("abc" isn't 0). */
    std::optional<double> plainNumber (const juce::String& text)
    {
        const auto t = text.trim().toStdString();
        char* end = nullptr;
        const double x = std::strtod (t.c_str(), &end);
        return ! t.empty() && end != nullptr && *end == 0 && std::isfinite (x) ? std::optional<double> (x) : std::nullopt;
    }

    juce::String rangeMessage (const CurveRange& range)
    {
        return "Range " + toJuce (curveValueText (range, range.low)) + " to " + toJuce (curveValueText (range, range.high));
    }

    juce::String shortText (const Node& n, size_t max = 30)
    {
        auto t = toText (n);
        if (t.size() > max)
            t = t.substr (0, max - 3) + "...";
        return toJuce (t);
    }

    NodePtr formula (const char* text)
    {
        auto r = parseFormula (text);
        return r.ok() ? r.root : makeEmpty();
    }

    void drawSmallButton (juce::Graphics& g, juce::Rectangle<int> r, bool lit, juce::Colour litColour)
    {
        const auto box = r.toFloat().reduced (0.5f);
        g.setColour (lit ? litColour.withAlpha (0.28f) : theme::background.withAlpha (0.6f));
        theme::fillBox (g, box, 3.0f);
        g.setColour (lit ? litColour : theme::outline.brighter (0.2f));
        theme::strokeBox (g, box, 3.0f, 1.0f);
    }

    void drawTriangle (juce::Graphics& g, juce::Rectangle<int> r, bool up, juce::Colour c)
    {
        const auto b = r.toFloat().reduced ((float) r.getWidth() * 0.3f, (float) r.getHeight() * 0.32f);
        juce::Path p;
        if (up)
            p.addTriangle (b.getX(), b.getBottom(), b.getRight(), b.getBottom(), b.getCentreX(), b.getY());
        else
            p.addTriangle (b.getX(), b.getY(), b.getRight(), b.getY(), b.getCentreX(), b.getBottom());
        g.setColour (c);
        g.fillPath (p);
    }

    void drawCross (juce::Graphics& g, juce::Rectangle<int> r, juce::Colour c)
    {
        const auto b = r.toFloat().reduced ((float) r.getWidth() * 0.32f);
        g.setColour (c);
        g.drawLine (b.getX(), b.getY(), b.getRight(), b.getBottom(), 1.5f);
        g.drawLine (b.getRight(), b.getY(), b.getX(), b.getBottom(), 1.5f);
    }

    /** Taller (arrows pointing out) or back to normal (arrows pointing in). */
    void drawExpandArrows (juce::Graphics& g, juce::Rectangle<int> r, bool expanded, juce::Colour c)
    {
        const auto b = r.toFloat().reduced ((float) r.getWidth() * 0.3f, (float) r.getHeight() * 0.2f);
        const float cx = b.getCentreX(), half = b.getWidth() / 2.0f, mid = b.getCentreY();
        juce::Path p;
        if (expanded)
        {
            p.addTriangle (cx - half, b.getY(), cx + half, b.getY(), cx, mid - 1.0f);
            p.addTriangle (cx - half, b.getBottom(), cx + half, b.getBottom(), cx, mid + 1.0f);
        }
        else
        {
            p.addTriangle (cx - half, mid - 1.5f, cx + half, mid - 1.5f, cx, b.getY());
            p.addTriangle (cx - half, mid + 1.5f, cx + half, mid + 1.5f, cx, b.getBottom());
        }
        g.setColour (c);
        g.fillPath (p);
    }
} // namespace

juce::Colour LayersView::colourFor (BlendMode m)
{
    switch (m)
    {
        case BlendMode::Add:      return theme::accent;
        case BlendMode::Subtract: return theme::danger;
        case BlendMode::Blend:    return theme::accentBlue;
        case BlendMode::Multiply: return theme::forCategory (Category::Combiner);
        case BlendMode::FM:       return theme::forCategory (Category::Phase);
    }
    return theme::accent;
}

//==============================================================================
LayersView::LayersView (FD2Processor& p) : proc (p)
{
    addButton.setTooltip ("Add blank layer. Right-click: new layer start");
    addButton.setWantsKeyboardFocus (false);
    addButton.onClick = [this]
    {
        if (addButton.clickMods.isPopupMenu())
            showNewLayerStartMenu();
        else
            addLayer();
    };
    addAndMakeVisible (addButton);

    snapButton.setWantsKeyboardFocus (false);
    snapButton.onClick = [this] { showSnapMenu(); };
    addAndMakeVisible (snapButton);
    updateSnapButton();

    smoothButton.setWantsKeyboardFocus (false);
    smoothButton.onClick = [this] { showSmoothMenu(); };
    addAndMakeVisible (smoothButton);
    updateSmoothButton();

    setWantsKeyboardFocus (true); // Delete removes the selected layer

    proc.addListener (this);
    startTimerHz (30);
    rebuild();
}

LayersView::~LayersView()
{
    proc.removeListener (this);
}

int LayersView::rulerHeight() { return theme::scaled (kRulerHeight); }
int LayersView::baseHeight() { return theme::scaled (kBaseHeight); }
int LayersView::defaultLaneHeight() { return juce::jmax (kLaneHeight, theme::scaled (kLaneHeight)); }
int LayersView::tallLaneHeight() { return juce::jmax (kTallLaneHeight, theme::scaled (kTallLaneHeight)); }

void LayersView::lookAndFeelChanged()
{
    setSize (availableWidth, juce::jmax (minimumHeight, contentHeight()));
    layoutLanes();
    repaint();
}

void LayersView::setAvailableSize (int width, int minHeight)
{
    availableWidth = width;
    minimumHeight = minHeight;
    setSize (width, juce::jmax (minHeight, contentHeight()));
}

int LayersView::contentHeight() const
{
    int h = 8 + rulerHeight() + 6;
    for (auto& l : lanes)
        h += laneHeight (l) + 4;
    const bool hasLayers = std::any_of (lanes.begin(), lanes.end(), [] (const Lane& l) { return l.kind == Lane::Kind::Layer; });
    return h + (hasLayers ? 16 : 150);
}

void LayersView::documentChanged()
{
    rebuild();
}

void LayersView::timerCallback()
{
    // Follow the snap setting (it can change with a loaded project).
    const int snapState = (proc.uiCurveSnap.load() ? 1 : 0) + proc.uiCurveGridColumns.load() * 2 + proc.uiCurveGridRows.load() * 1000;
    if (snapState != shownSnapState)
    {
        shownSnapState = snapState;
        updateSnapButton();
    }
    if (proc.uiCurveSmooth.load() != shownSmoothLevel)
    {
        shownSmoothLevel = proc.uiCurveSmooth.load();
        updateSmoothButton();
    }

    // Follow the frame slider and the playing note's frame position.
    const float f = proc.displayFramePosition();
    if (std::abs (f - shownFrame) > 0.0005f)
    {
        shownFrame = f;
        repaint();
    }
}

//==============================================================================
std::vector<float> LayersView::sampleStrength (const Node& strength) const
{
    // A strength that isn't a curve (a number, sweep(), a parameter...) is shown as what it does across the wavetable.
    auto prog = compileProgram (strength, proc.effectiveParameterValues());
    std::vector<double> regs ((size_t) prog.numRegisters, 0.0);
    std::vector<float> out;

    for (int i = 0; i < 64; ++i)
    {
        std::fill (regs.begin(), regs.end(), 0.0);
        regs[RegFrame] = i / 63.0;
        regs[RegHarmonic] = 1.0;
        runProgram (prog, regs.data(), 1);
        const double v = regs[(size_t) prog.outRegister];
        out.push_back (std::isfinite (v) ? (float) juce::jlimit (0.0, 1.0, v) : 0.0f);
    }

    return out;
}

void LayersView::rebuild()
{
    lanes.clear();

    const auto& doc = proc.document();
    const Node* root = proc.selectedTreeRoot();
    if (root == nullptr)
        return;

    const auto stack = proc.currentLayerStack();
    const auto selected = doc.state.selectedId;
    const auto mode = doc.state.mode;
    const auto& lib = Library::instance();

    // The base: the sound under every layer.
    {
        Lane base;
        base.kind = Lane::Kind::Base;
        base.nodeId = stack.baseId;
        base.topId = stack.hasLayers() ? stack.topId : 0;
        if (auto* n = doc.findAnywhere (stack.baseId))
        {
            base.label = n->kind == NodeKind::Empty ? juce::String ("silence") : shortText (*n, 40);
            base.selected = containsId (*n, selected);
        }
        base.baseOnly = selected == stack.baseId;
        base.withLayers = base.topId != 0 && selected == base.topId;
        lanes.push_back (base);
    }

    for (auto id : stack.layerIds)
    {
        const Node* n = doc.findAnywhere (id);
        if (n == nullptr)
            continue;

        Lane l;
        l.kind = Lane::Kind::Layer;
        l.nodeId = id;
        l.mode = blendModeOf (*n).value_or (BlendMode::Add);
        l.muted = n->bypassed;

        const Node* wave = n->children.size() > 1 ? n->children[1].get() : nullptr;
        l.waveId = wave != nullptr ? wave->id : 0;
        l.blank = isBlankLayer (*n);
        l.label = l.blank ? juce::String ("Choose source") : toJuce (describeLayerWave (wave, mode));

        if (auto* c = strengthCurveNode (*n))
        {
            l.curveId = c->id;
            l.curve = c->curve;
        }
        else if (n->children.size() > 2 && n->children[2])
        {
            const auto& strength = *n->children[2];
            l.computed = sampleStrength (strength);
            l.detail = "strength: " + (strength.kind == NodeKind::Empty ? juce::String ("1 (empty)") : shortText (strength, 24));
        }

        const Node* base = n->children.empty() ? nullptr : n->children[0].get();
        l.selected = containsId (*n, selected) && ! (base != nullptr && containsId (*base, selected));
        lanes.push_back (l);
    }

    // Automation: every curve that drives an input other than a layer's strength (e.g. sine's cycles), below
    // the layers. A selected curve that is the strength of a layer in another stack gets a lane too.
    auto addAutomationLane = [&] (const Node& curveNode, bool removable)
    {
        Lane c;
        c.kind = Lane::Kind::Automation;
        c.nodeId = c.curveId = curveNode.id;
        c.curve = curveNode.curve;
        c.selected = curveNode.id == selected;
        c.removable = removable;

        size_t index = 0;
        if (auto* parent = doc.parentAnywhere (curveNode.id, &index))
        {
            const auto* spec = lib.argSpecFor (*parent, index);
            c.label = toJuce (lib.displayName (*parent))
                    + (spec != nullptr ? " " + juce::String::charToString (0x203A) + " " + toJuce (spec->name) : juce::String());
        }
        else
        {
            c.label = "formula";
        }

        if (c.selected)
            lanes.front().selected = false; // the curve's own lane shows the selection
        lanes.push_back (c);
    };

    for (auto* c : automationCurves (*root))
        addAutomationLane (*c, true);

    if (auto* sel = doc.selectedNode(); sel != nullptr && sel->isCurve()
        && std::none_of (lanes.begin(), lanes.end(), [sel] (const Lane& l) { return l.curveId == sel->id; }))
        addAutomationLane (*sel, false);

    const int count = (int) stack.layerIds.size();
    if (count != lastLayerCount)
    {
        lastLayerCount = count;
        if (onLayerCountChanged)
            onLayerCountChanged (count);
    }

    const int wanted = juce::jmax (minimumHeight, contentHeight());
    if (getHeight() != wanted)
        setSize (availableWidth, wanted);
    else
        layoutLanes();

    repaint();
}

void LayersView::resized()
{
    layoutLanes();
}

juce::Rectangle<int> LayersView::layerCurveArea (int layerIndex) const
{
    int i = 0;
    for (auto& l : lanes)
        if (l.kind == Lane::Kind::Layer && i++ == layerIndex)
            return l.area;
    return {};
}

juce::Rectangle<int> LayersView::layerExpandButton (int layerIndex) const
{
    int i = 0;
    for (auto& l : lanes)
        if (l.kind == Lane::Kind::Layer && i++ == layerIndex)
            return l.expandButton;
    return {};
}

juce::Rectangle<int> LayersView::baseLaneBounds() const
{
    for (auto& l : lanes)
        if (l.kind == Lane::Kind::Base)
            return l.bounds;
    return {};
}

juce::Rectangle<int> LayersView::layerHeaderBounds (int layerIndex) const
{
    int i = 0;
    for (auto& l : lanes)
        if (l.kind == Lane::Kind::Layer && i++ == layerIndex)
            return l.header;
    return {};
}

juce::Rectangle<int> LayersView::layerSourceBounds (int layerIndex) const
{
    int i = 0;
    for (auto& l : lanes)
        if (l.kind == Lane::Kind::Layer && i++ == layerIndex)
            return l.waveLabel;
    return {};
}

juce::Rectangle<int> LayersView::automationCurveArea (int index) const
{
    int i = 0;
    for (auto& l : lanes)
        if (l.kind == Lane::Kind::Automation && i++ == index)
            return l.area;
    return {};
}

juce::Rectangle<int> LayersView::basePreviewButton (bool withLayers) const
{
    for (auto& l : lanes)
        if (l.kind == Lane::Kind::Base)
            return withLayers ? l.mixButton : l.soloButton;
    return {};
}

juce::Rectangle<int> LayersView::automationLimitBounds (int index, bool high) const
{
    int i = 0;
    for (auto& l : lanes)
        if (l.kind == Lane::Kind::Automation && i++ == index)
            return high ? l.highLabel : l.lowLabel;
    return {};
}

bool LayersView::showsLimits (const Lane& l)
{
    return l.curveId != 0 && (l.kind == Lane::Kind::Automation || ! l.curve.range.isDefault());
}

int LayersView::laneHeight (const Lane& l) const
{
    if (l.kind == Lane::Kind::Base)
        return baseHeight();

    const int defH = defaultLaneHeight();
    const auto it = proc.uiLaneHeights.find (l.heightKey());
    return it != proc.uiLaneHeights.end() ? juce::jlimit (defH, kMaxLaneHeight, it->second) : defH;
}

bool LayersView::isTall (const Lane& l) const
{
    return laneHeight (l) > defaultLaneHeight();
}

void LayersView::toggleTall (const Lane& l)
{
    const auto key = l.heightKey();
    setLaneHeight (key, isTall (l) ? defaultLaneHeight() : tallLaneHeight());
}

void LayersView::setLaneHeight (uint64_t key, int height)
{
    if (key == 0)
        return;

    const int defH = defaultLaneHeight();
    height = juce::jlimit (defH, kMaxLaneHeight, height);
    if (height == defH)
        proc.uiLaneHeights.erase (key);
    else
        proc.uiLaneHeights[key] = height;

    const int wanted = juce::jmax (minimumHeight, contentHeight());
    if (getHeight() != wanted)
        setSize (availableWidth, wanted);
    else
        layoutLanes();
    repaint();
}

void LayersView::layoutLanes()
{
    const bool hasLayers = std::any_of (lanes.begin(), lanes.end(), [] (const Lane& l) { return l.kind == Lane::Kind::Layer; });
    auto area = getLocalBounds().reduced (6, 4);
    const int headerMin = juce::jmin (area.getWidth() * 45 / 100, theme::scaled (kHeaderMin));
    const int headerMax = juce::jmax (headerMin, juce::jmin (area.getWidth() * 48 / 100, theme::scaled (kHeaderMax)));
    const int headerW = juce::jlimit (headerMin, headerMax, area.getWidth() * 32 / 100);

    auto top = area.removeFromTop (rulerHeight());
    rulerHeader = top.removeFromLeft (headerW);
    auto buttons = rulerHeader.reduced (0, 2);
    const int buttonW = (buttons.getWidth() - 2 * 6) / 3;
    addButton.setBounds (buttons.removeFromLeft (juce::jmin (theme::scaled (88), buttonW)));
    buttons.removeFromLeft (6);
    snapButton.setBounds (buttons.removeFromLeft (juce::jmin (theme::scaled (88), buttonW)));
    buttons.removeFromLeft (6);
    smoothButton.setBounds (buttons.removeFromLeft (juce::jmin (theme::scaled (96), buttonW)));
    top.removeFromLeft (kGap);
    rulerArea = top;
    area.removeFromTop (6);

    const int defH = defaultLaneHeight();
    for (auto& l : lanes)
    {
        const int h = laneHeight (l);
        l.bounds = area.removeFromTop (h);
        area.removeFromTop (4);

        l.header = l.bounds.withWidth (headerW);
        l.area = l.bounds.withTrimmedLeft (headerW + kGap).reduced (0, 3);
        l.resizeHandle = l.kind == Lane::Kind::Base ? juce::Rectangle<int>()
                                                    : l.bounds.withTop (l.bounds.getBottom() - 4).withHeight (8);

        // The range's limits, at the right of the header beside the curve's top and bottom; the rows make room.
        l.highLabel = l.lowLabel = {};
        int limitsW = 0;
        if (showsLimits (l))
        {
            const auto font = theme::font (10.5f, true);
            for (const double value : { (double) l.curve.range.high, (double) l.curve.range.low })
                limitsW = juce::jmax (limitsW, (int) std::ceil (juce::GlyphArrangement::getStringWidth (font, toJuce (curveValueText (l.curve.range, value)))) + 10);
            limitsW = juce::jlimit (theme::scaled (30), theme::scaled (64), limitsW);
            const int lh = theme::scaled (14);
            const int x = l.header.getRight() - 4 - limitsW;
            l.highLabel = { x, l.area.getY() + 2, limitsW, lh };
            l.lowLabel = { x, l.area.getBottom() - 2 - lh, limitsW, lh };
        }

        // Row 1: the mode (or BASE / CURVE) and what it plays. Row 2: strength here, and the layer's buttons.
        // A taller lane keeps them at its top.
        auto row = l.header.withHeight (l.kind == Lane::Kind::Base ? h : defH).withTrimmedRight (limitsW > 0 ? limitsW + 4 : 0)
                       .reduced (8, 4).withTrimmedLeft (4);
        auto firstRow = l.kind == Lane::Kind::Base ? row.reduced (0, 2) : row.removeFromTop (row.getHeight() / 2 + 1);
        auto secondRow = row;

        l.modeChip = firstRow.removeFromLeft (theme::scaled (l.kind == Lane::Kind::Layer ? 74 : 52)).reduced (0, 1);
        firstRow.removeFromLeft (6);
        l.waveLabel = l.kind == Lane::Kind::Layer ? firstRow.reduced (0, 1) : firstRow; // a layer's is a button

        l.muteButton = l.upButton = l.downButton = l.removeButton = l.expandButton = {};
        if (l.kind != Lane::Kind::Base)
        {
            const int b = juce::jmin (theme::scaled (18), secondRow.getHeight());
            if (l.kind == Lane::Kind::Automation && l.removable)
            {
                l.removeButton = secondRow.removeFromRight (b).withSizeKeepingCentre (b, b);
                secondRow.removeFromRight (4);
            }
            if (l.kind == Lane::Kind::Layer)
            {
                l.removeButton = secondRow.removeFromRight (b).withSizeKeepingCentre (b, b);
                secondRow.removeFromRight (4);
                l.downButton = secondRow.removeFromRight (b).withSizeKeepingCentre (b, b);
                secondRow.removeFromRight (2);
                l.upButton = secondRow.removeFromRight (b).withSizeKeepingCentre (b, b);
                secondRow.removeFromRight (4);
                l.muteButton = secondRow.removeFromRight (b).withSizeKeepingCentre (b, b);
                secondRow.removeFromRight (4);
            }
            l.expandButton = secondRow.removeFromRight (b).withSizeKeepingCentre (b, b);
            secondRow.removeFromRight (6);
        }
        l.detailArea = l.kind == Lane::Kind::Base ? juce::Rectangle<int>() : secondRow;

        l.actionButton = l.soloButton = l.mixButton = {};
        if (l.kind == Lane::Kind::Base && hasLayers)
        {
            // Make layer at the right; while the base (or the whole stack) is selected, the preview buttons at the left.
            auto strip = l.area.withTrimmedRight (theme::scaled (8));
            const int ah = juce::jmin (strip.getHeight(), theme::scaled (26));
            const int aw = juce::jmin (theme::scaled (130), strip.getWidth());
            l.actionButton = strip.removeFromRight (aw).withSizeKeepingCentre (aw, ah);
            if (l.selected || l.withLayers)
            {
                strip.removeFromRight (8);
                const int bw = juce::jmax (0, juce::jmin (theme::scaled (130), (strip.getWidth() - 6) / 2));
                l.soloButton = strip.removeFromLeft (bw).withSizeKeepingCentre (bw, ah);
                strip.removeFromLeft (6);
                l.mixButton = strip.removeFromLeft (bw).withSizeKeepingCentre (bw, ah);
            }
        }
    }
}

//==============================================================================
float LayersView::frameToX (const juce::Rectangle<int>& area, float frame) const
{
    return (float) area.getX() + frame * (float) juce::jmax (1, area.getWidth() - 1);
}

float LayersView::xToFrame (const Lane& lane, int x) const
{
    return juce::jlimit (0.0f, 1.0f, (float) (x - lane.area.getX()) / (float) juce::jmax (1, lane.area.getWidth() - 1));
}

float LayersView::yToValue (const Lane& lane, int y) const
{
    const float top = (float) lane.area.getY() + 3.0f, bottom = (float) lane.area.getBottom() - 3.0f;
    float v = juce::jlimit (0.0f, 1.0f, (bottom - (float) y) / juce::jmax (1.0f, bottom - top));
    // Easy to paint fully on or fully off.
    v = v < 0.03f ? 0.0f : (v > 0.97f ? 1.0f : v);

    // Whole numbers: the nearest whole number's height.
    const auto& range = lane.curve.range;
    return range.whole ? (float) range.heightOf (range.valueAt (v)) : v;
}

LayersView::Lane* LayersView::laneAt (juce::Point<int> p)
{
    for (auto& l : lanes)
        if (l.bounds.contains (p))
            return &l;
    return nullptr;
}

LayersView::Lane* LayersView::resizeHandleAt (juce::Point<int> p)
{
    for (auto& l : lanes)
        if (l.heightKey() != 0 && l.resizeHandle.contains (p))
            return &l;
    return nullptr;
}

//==============================================================================
bool LayersView::snapActive (const juce::ModifierKeys& mods) const
{
    // Alt does the opposite of the Snap setting, for one gesture.
    return proc.uiCurveSnap.load() != mods.isAltDown();
}

float LayersView::snapFrame (float frame) const
{
    const float columns = (float) juce::jmax (1, proc.uiCurveGridColumns.load());
    return juce::jlimit (0.0f, 1.0f, std::round (frame * columns) / columns);
}

float LayersView::snapValue (const Lane& lane, float value) const
{
    // A whole-numbers curve snaps to whole numbers, whatever the grid's steps.
    const auto& range = lane.curve.range;
    if (range.whole)
        return (float) range.heightOf (range.valueAt (value));

    const float rows = (float) juce::jmax (1, proc.uiCurveGridRows.load());
    return juce::jlimit (0.0f, 1.0f, std::round (value * rows) / rows);
}

void LayersView::updateSnapButton()
{
    const bool on = proc.uiCurveSnap.load();
    snapButton.setButtonText (on ? "Snap " + juce::String (proc.uiCurveGridColumns.load()) + "x" + juce::String (proc.uiCurveGridRows.load())
                                 : juce::String ("Snap off"));
    snapButton.setColour (juce::TextButton::buttonColourId, on ? theme::accent.withAlpha (0.25f) : theme::panelRaised);
    snapButton.setTooltip ("Grid snap (Alt inverts while drawing)");
    repaint();
}

void LayersView::showSnapMenu()
{
    enum { kToggle = 1, kColumns = 100, kRows = 200 };
    const int columns = proc.uiCurveGridColumns.load(), rows = proc.uiCurveGridRows.load();
    const bool on = proc.uiCurveSnap.load();

    juce::PopupMenu m;
    m.addItem (kToggle, "Snap to grid", true, on);
    m.addSectionHeader ("Columns");
    for (int c : { 4, 8, 16, 32 })
        m.addItem (kColumns + c, juce::String (c) + " columns", true, on && c == columns);
    m.addSectionHeader ("Value steps");
    for (int r : { 2, 4, 5, 8, 10 })
        m.addItem (kRows + r, juce::String (r) + " steps  (" + juce::String (100 / r) + "%)", true, on && r == rows);

    juce::Component::SafePointer<LayersView> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&snapButton), [safe] (int r)
    {
        if (safe == nullptr || r == 0)
            return;
        auto& p = safe->proc;

        if (r == kToggle)
            p.uiCurveSnap = ! p.uiCurveSnap.load();
        else if (r > kRows)
            { p.uiCurveGridRows = r - kRows; p.uiCurveSnap = true; }
        else if (r > kColumns)
            { p.uiCurveGridColumns = r - kColumns; p.uiCurveSnap = true; }

        p.setStatus (p.uiCurveSnap.load()
                         ? "Snap " + juce::String (p.uiCurveGridColumns.load()) + "x" + juce::String (p.uiCurveGridRows.load())
                         : juce::String ("Snap off"));
        safe->updateSnapButton();
    });
}

//==============================================================================
double LayersView::smoothAmount (int level)
{
    // The blur's width as a fraction of the wavetable (256 frames: about 2, 5 and 12 frames).
    switch (level)
    {
        case 1:  return 0.008;
        case 2:  return 0.02;
        case 3:  return 0.045;
        default: return 0.0;
    }
}

static const char* smoothLevelName (int level)
{
    switch (level)
    {
        case 1:  return "Low";
        case 2:  return "Medium";
        case 3:  return "High";
        default: return "Off";
    }
}

void LayersView::updateSmoothButton()
{
    const int level = proc.uiCurveSmooth.load();
    static const char* const shortNames[] = { "off", "low", "med", "high" };
    smoothButton.setButtonText (juce::String ("Smooth ") + shortNames[juce::jlimit (0, 3, level)]);
    smoothButton.setColour (juce::TextButton::buttonColourId, level > 0 ? theme::accent.withAlpha (0.25f) : theme::panelRaised);
    smoothButton.setTooltip ("Stroke smoothing");
    repaint();
}

void LayersView::showSmoothMenu()
{
    const int level = proc.uiCurveSmooth.load();
    juce::PopupMenu m;
    m.addSectionHeader ("Stroke smoothing");
    for (int i = 0; i <= 3; ++i)
        m.addItem (i + 1, smoothLevelName (i), true, i == level);

    juce::Component::SafePointer<LayersView> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&smoothButton), [safe] (int r)
    {
        if (safe == nullptr || r == 0)
            return;
        safe->proc.uiCurveSmooth = r - 1;
        safe->proc.setStatus (juce::String ("Smooth ") + juce::String (smoothLevelName (r - 1)).toLowerCase());
        safe->updateSmoothButton();
    });
}

int LayersView::pointAt (const Lane& lane, juce::Point<int> p) const
{
    if (lane.curveId == 0)
        return -1;

    const float top = (float) lane.area.getY() + 3.0f, bottom = (float) lane.area.getBottom() - 3.0f;
    int best = -1;
    float bestDistance = (float) kPointReach;

    for (size_t i = 0; i < lane.curve.points.size(); ++i)
    {
        const auto& q = lane.curve.points[i];
        const juce::Point<float> at (frameToX (lane.area, q.x), bottom - q.y * (bottom - top));
        const float d = at.getDistanceFrom (p.toFloat());
        if (d < bestDistance)
        {
            bestDistance = d;
            best = (int) i;
        }
    }

    return best;
}

//==============================================================================
void LayersView::paint (juce::Graphics& g)
{
    g.fillAll (theme::background);
    paintRuler (g);

    bool hasLayers = false;
    for (auto& l : lanes)
    {
        if (l.kind == Lane::Kind::Base)
            paintBase (g, l);
        else
            paintLane (g, l);
        hasLayers = hasLayers || l.kind == Lane::Kind::Layer;
    }

    if (! hasLayers && ! lanes.empty())
    {
        auto hint = getLocalBounds().reduced (10, 0).withTop (lanes.back().bounds.getBottom() + 10).withHeight (130);
        paintEmptyHint (g, hint);
    }

    paintDropOverlay (g);
}

void LayersView::paintRuler (juce::Graphics& g)
{
    const auto r = rulerArea.toFloat();
    g.setColour (theme::panel);
    theme::fillBox (g, r, 4.0f);

    const float markerX = frameToX (rulerArea, proc.displayFramePosition());
    g.setFont (theme::font (10.5f));
    for (int i = 0; i <= 4; ++i)
    {
        const float f = (float) i / 4.0f;
        const float x = frameToX (rulerArea, f);
        const bool underMarker = i > 0 && i < 4 && std::abs (x - markerX) < 48.0f; // the marker's label is there
        g.setColour (theme::outline.brighter (0.25f));
        g.drawVerticalLine ((int) x, r.getBottom() - 7.0f, r.getBottom());
        if (underMarker)
            continue;
        g.setColour (theme::textFaint);
        const juce::String label = i == 0 ? "first frame" : (i == 4 ? "last frame" : juce::String (f, 2));
        const int w = theme::scaled (i == 0 || i == 4 ? 70 : 34);
        const auto just = i == 0 ? juce::Justification::centredLeft : (i == 4 ? juce::Justification::centredRight : juce::Justification::centred);
        const float left = i == 0 ? x + 3.0f : (i == 4 ? x - (float) w - 3.0f : x - (float) w / 2.0f);
        g.drawText (label, juce::Rectangle<float> (left, r.getY() + 2.0f, (float) w, r.getHeight() - 9.0f), just, false);
    }

    // The frame position notes play from (or the newest playing note's).
    const float f = proc.displayFramePosition();
    const float x = frameToX (rulerArea, f);
    juce::Path marker;
    marker.addTriangle (x - 5.0f, r.getY() + 1.0f, x + 5.0f, r.getY() + 1.0f, x, r.getY() + 8.0f);
    g.setColour (theme::accent);
    g.fillPath (marker);
    g.drawVerticalLine ((int) x, r.getY() + 6.0f, r.getBottom());

    g.setFont (theme::font (11.0f, true));
    const auto label = "frame " + juce::String (f, 2);
    const float lw = theme::scaled (70.0f);
    const float lx = juce::jlimit (r.getX() + 2.0f, r.getRight() - lw - 2.0f, x + 6.0f);
    g.drawText (label, juce::Rectangle<float> (lx, r.getY() + 1.0f, lw, theme::scaled (12.0f)), juce::Justification::centredLeft, false);
}

void LayersView::paintBase (juce::Graphics& g, const Lane& l)
{
    const auto b = l.bounds.toFloat();
    g.setColour (l.selected ? theme::panelRaised.brighter (0.1f) : theme::panelRaised);
    theme::fillBox (g, b, 5.0f);
    if (l.selected)
    {
        g.setColour (theme::selection);
        theme::strokeBox (g, b.reduced (0.5f), 5.0f, 1.5f);
    }

    // BASE tag and what it is.
    g.setColour (theme::textDim.withAlpha (0.18f));
    theme::fillBox (g, l.modeChip.toFloat(), 4.0f);
    g.setColour (theme::textDim);
    g.setFont (theme::font (11.0f, true));
    g.drawText ("BASE", l.modeChip, juce::Justification::centred, false);

    g.setFont (theme::mono (12.5f));
    g.setColour (theme::text);
    g.drawText (l.label, l.waveLabel, juce::Justification::centredLeft, true);

    // Across the wavetable: it plays everywhere, under the layers.
    auto a = l.area;
    g.setColour (theme::textFaint);
    g.setFont (theme::font (11.5f));
    const bool hasLayers = ! l.actionButton.isEmpty();
    if (! l.soloButton.isEmpty())
    {
        // What the preview shows: the base alone, or the base with every layer applied.
        for (const bool all : { false, true })
        {
            const auto box = all ? l.mixButton : l.soloButton;
            const bool lit = all ? l.withLayers : l.baseOnly;
            drawSmallButton (g, box, lit, theme::accentBlue);
            g.setColour (lit ? theme::text : theme::textDim);
            g.setFont (theme::font (12.0f, lit));
            g.drawText (all ? "Base + layers" : "Base only", box, juce::Justification::centred, true);
        }
    }
    else
    {
        g.drawText (hasLayers ? "base, under all layers" : "full wavetable",
                    a.withTrimmedRight (l.actionButton.isEmpty() ? 0 : l.actionButton.getWidth() + 16), juce::Justification::centredLeft, true);
    }

    if (! l.actionButton.isEmpty())
    {
        drawSmallButton (g, l.actionButton, false, theme::accent);
        g.setColour (theme::textDim);
        g.setFont (theme::font (11.5f));
        g.drawText ("Make layer", l.actionButton, juce::Justification::centred, false);
    }
}

void LayersView::paintLane (juce::Graphics& g, const Lane& l)
{
    const bool loose = l.kind == Lane::Kind::Automation;
    const auto colour = loose ? theme::forCategory (Category::Layer) : colourFor (l.mode);
    const float alpha = l.muted ? 0.45f : 1.0f;

    const auto b = l.bounds.toFloat();
    g.setColour (l.selected ? theme::panelRaised.brighter (0.1f) : theme::panelRaised);
    theme::fillBox (g, b, 5.0f);
    g.setColour (colour.withAlpha (0.9f * alpha));
    theme::fillBox (g, b.withWidth (3.0f), 1.5f);
    if (l.selected)
    {
        g.setColour (theme::selection);
        theme::strokeBox (g, b.reduced (0.5f), 5.0f, 1.5f);
    }

    // Mode chip (or CURVE tag).
    {
        const auto chip = l.modeChip.toFloat();
        g.setColour (colour.withAlpha (0.2f * alpha));
        theme::fillBox (g, chip, 4.0f);
        g.setColour (colour.withAlpha (0.7f * alpha));
        theme::strokeBox (g, chip.reduced (0.5f), 4.0f, 1.0f);
        g.setColour (colour.brighter (0.3f).withAlpha (alpha));
        g.setFont (theme::font (12.0f, true));
        if (loose)
        {
            g.drawText ("AUTO", l.modeChip, juce::Justification::centred, false);
        }
        else
        {
            g.drawText (blendModeName (l.mode), l.modeChip.withTrimmedRight (12), juce::Justification::centred, false);
            drawTriangle (g, l.modeChip.withTrimmedLeft (l.modeChip.getWidth() - 16).withTrimmedRight (4), false, colour.withAlpha (0.8f * alpha));
        }
    }

    // What it plays: a button (a dropdown) for a layer, asking for a source while it is blank.
    if (loose)
    {
        g.setFont (theme::font (13.5f, true));
        g.setColour (theme::text);
        g.drawText (l.label, l.waveLabel, juce::Justification::centredLeft, true);
    }
    else
    {
        const auto chip = l.waveLabel.toFloat();
        const bool hot = hoverSourceId == l.nodeId;
        const auto ink = l.blank ? theme::accent : (l.muted ? theme::textFaint : theme::text);

        g.setColour (l.blank ? theme::accent.withAlpha (hot ? 0.3f : 0.16f) : theme::textDim.withAlpha (hot ? 0.18f : 0.07f));
        theme::fillBox (g, chip, 4.0f);
        if (l.blank)
        {
            const float dashes[] = { 4.0f, 3.0f };
            juce::Path dashed;
            juce::PathStrokeType (1.2f).createDashedStroke (dashed, theme::boxPath (chip.reduced (0.6f), 4.0f), dashes, 2);
            g.setColour (theme::accent);
            g.fillPath (dashed);
        }
        else
        {
            g.setColour (hot ? theme::textDim : theme::outline.brighter (0.2f));
            theme::strokeBox (g, chip.reduced (0.5f), 4.0f, 1.0f);
        }

        g.setFont (theme::font (13.5f, true));
        g.setColour (ink);
        g.drawText (l.label, l.waveLabel.withTrimmedLeft (6).withTrimmedRight (16), juce::Justification::centredLeft, true);
        drawTriangle (g, l.waveLabel.withTrimmedLeft (l.waveLabel.getWidth() - 16).withTrimmedRight (4), false,
                      l.blank ? theme::accent : theme::textDim);
    }

    if (loose && ! l.removeButton.isEmpty())
    {
        drawSmallButton (g, l.removeButton, false, theme::danger);
        drawCross (g, l.removeButton, theme::textDim);
    }

    if (! loose)
    {
        drawSmallButton (g, l.muteButton, l.muted, theme::warning);
        g.setColour (l.muted ? theme::warning : theme::textDim);
        g.setFont (theme::font (10.0f, true));
        g.drawText ("M", l.muteButton, juce::Justification::centred, false);

        drawSmallButton (g, l.upButton, false, theme::accent);
        drawTriangle (g, l.upButton, true, theme::textDim);
        drawSmallButton (g, l.downButton, false, theme::accent);
        drawTriangle (g, l.downButton, false, theme::textDim);
        drawSmallButton (g, l.removeButton, false, theme::danger);
        drawCross (g, l.removeButton, theme::textDim);
    }

    const bool tall = l.bounds.getHeight() > defaultLaneHeight();
    if (! l.expandButton.isEmpty())
    {
        drawSmallButton (g, l.expandButton, tall, theme::accentBlue);
        drawExpandArrows (g, l.expandButton, tall, tall ? theme::accentBlue : theme::textDim);
    }

    // A taller lane shows the scale beside its curve (in the limits' column, between them, when it has them).
    const bool limits = ! l.highLabel.isEmpty();
    if (tall)
    {
        const float top = (float) l.area.getY() + 3.0f, bottom = (float) l.area.getBottom() - 3.0f;
        const auto column = limits ? l.highLabel.withTop (l.header.getY()).withBottom (l.header.getBottom())
                                   : l.header.withTrimmedRight (6).withTrimmedLeft (l.header.getWidth() - 40);
        g.setFont (theme::font (10.0f));
        g.setColour (theme::textFaint);
        const int steps = l.bounds.getHeight() >= 120 ? 4 : 2;
        for (int i = 0; i <= steps; ++i)
        {
            const float v = (float) i / (float) steps;
            const float y = bottom - v * (bottom - top);
            if (limits ? (i == 0 || i == steps) : y < (float) (l.bounds.getY() + defaultLaneHeight()) - 4.0f)
                continue; // the limits, or the header's rows, are there
            g.drawText (toJuce (curveValueText (l.curve.range, l.curve.range.valueAt (v))),
                        juce::Rectangle<float> ((float) column.getX(), y - 6.0f, (float) column.getWidth(), 12.0f),
                        limits ? juce::Justification::centred : juce::Justification::centredRight, false);
        }
    }

    // The range's limits: drag one to change it, double-click to type it.
    if (limits)
    {
        const auto& range = l.curve.range;
        g.setFont (theme::font (10.5f, true));
        for (const bool high : { true, false })
        {
            const auto box = high ? l.highLabel : l.lowLabel;
            const bool dragged = drag == Drag::Limit && dragCurveId == l.curveId && limitHigh == high;
            const bool hot = dragged || (box.contains (lastMousePos) && isMouseOverOrDragging() && drag == Drag::None);
            g.setColour (theme::background.withAlpha (hot ? 0.9f : 0.6f));
            theme::fillBox (g, box.toFloat(), 3.0f);
            g.setColour (dragged ? theme::accentBlue : (hot ? theme::textDim : theme::outline.brighter (0.2f)));
            theme::strokeBox (g, box.toFloat().reduced (0.5f), 3.0f, 1.0f);
            g.setColour (hot ? theme::text : theme::textDim);
            g.drawText (toJuce (curveValueText (range, high ? range.high : range.low)), box, juce::Justification::centred, false);
        }
    }

    // The bottom edge can be dragged to make the lane taller.
    if (l.heightKey() != 0 && l.heightKey() == hoverResizeKey)
    {
        g.setColour (theme::accentBlue.withAlpha (0.8f));
        theme::fillBox (g, l.area.toFloat().withY ((float) l.bounds.getBottom() - 2.0f).withHeight (3.0f), 1.5f);
    }

    // Second line: where it is used / strength right now.
    const auto second = l.detailArea;
    g.setFont (theme::font (11.5f));
    g.setColour (theme::textFaint);
    juce::String detail = l.detail;
    if (l.blank)
        detail = "or drop a node";
    else if (l.curveId != 0)
    {
        const auto here = toJuce (curveValueText (l.curve.range, curveOutput (l.curve, proc.displayFramePosition())));
        const auto before = detail.isEmpty() ? juce::String() : detail + "   ";
        detail = before + "here: " + here + (l.muted ? "   (muted)" : juce::String());

        // Muted and too narrow: say it shorter rather than cut it off.
        auto fits = [&] { return juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), detail) <= (float) second.getWidth(); };
        if (l.muted && ! fits())
        {
            detail = before + here + " (muted)";
            if (! fits())
                detail = "muted";
        }
    }
    g.drawText (detail, second, juce::Justification::centredLeft, true);

    paintCurveArea (g, l, colour.withAlpha (alpha));

    // A blank layer's whole lane takes a dropped source.
    if (l.blank && dropTarget.kind == DropTarget::Kind::None)
    {
        const auto font = theme::font (12.0f, true);
        const juce::String text ("Drop source here");
        const int w = juce::jmin (l.area.getWidth() - 8, (int) std::ceil (juce::GlyphArrangement::getStringWidth (font, text)) + 20);
        const auto pill = l.area.withSizeKeepingCentre (w, juce::jmin (l.area.getHeight() - 6, 22)).toFloat();
        g.setColour (theme::panelRaised.withAlpha (0.9f));
        theme::fillBox (g, pill, 4.0f);
        const float dashes[] = { 4.0f, 3.0f };
        juce::Path dashed;
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, theme::boxPath (pill.reduced (0.5f), 4.0f), dashes, 2);
        g.setColour (theme::accent.withAlpha (0.8f));
        g.fillPath (dashed);
        g.setFont (font);
        g.drawText (text, pill, juce::Justification::centred, true);
    }
}

void LayersView::paintCurveArea (juce::Graphics& g, const Lane& l, juce::Colour colour)
{
    const auto a = l.area.toFloat();
    g.setColour (theme::background);
    theme::fillBox (g, a, 4.0f);

    const float top = a.getY() + 3.0f, bottom = a.getBottom() - 3.0f;
    auto yFor = [top, bottom] (double v) { return bottom - (float) v * (bottom - top); };

    const auto& range = l.curve.range;
    const int wholeSteps = range.whole ? (int) std::lround ((double) range.high - (double) range.low) : 0;

    if (proc.uiCurveSnap.load())
    {
        // The snap grid: every column, quarters stronger; every step of strength (every whole number).
        const int columns = juce::jmax (1, proc.uiCurveGridColumns.load()), rows = juce::jmax (1, proc.uiCurveGridRows.load());
        for (int i = 1; i < columns; ++i)
        {
            const bool quarter = (i * 4) % columns == 0;
            g.setColour (theme::outline.brighter (0.6f).withAlpha (quarter ? 0.9f : 0.55f));
            g.drawVerticalLine ((int) frameToX (l.area, (float) i / (float) columns), top, bottom);
        }
        g.setColour (theme::outline.brighter (0.6f).withAlpha (0.5f));
        if (wholeSteps <= 0 || wholeSteps > 24)
            for (int j = 1; j < rows; ++j)
                g.drawHorizontalLine ((int) yFor ((double) j / rows), a.getX(), a.getRight());
    }
    else
    {
        // Quarters across the wavetable, half strength.
        g.setColour (theme::outline.withAlpha (0.5f));
        for (int i = 1; i < 4; ++i)
            g.drawVerticalLine ((int) frameToX (l.area, (float) i / 4.0f), top, bottom);
        g.setColour (theme::outline.withAlpha (0.3f));
        if (wholeSteps <= 0 || wholeSteps > 24)
            g.drawHorizontalLine ((int) yFor (0.5), a.getX(), a.getRight());
    }

    // Whole numbers: a line at each one (when they aren't too close together).
    if (wholeSteps > 0 && wholeSteps <= 24 && (bottom - top) / (float) wholeSteps >= 3.0f)
    {
        g.setColour (theme::outline.brighter (0.4f).withAlpha (0.45f));
        for (int j = 1; j < wholeSteps; ++j)
            g.drawHorizontalLine ((int) yFor ((double) j / wholeSteps), a.getX(), a.getRight());
    }

    const bool editing = drag != Drag::None && drag != Drag::Ruler && dragCurveId == l.curveId && l.curveId != 0;

    if (l.curveId != 0)
    {
        juce::Path line, fill;
        const int w = l.area.getWidth();
        for (int px = 0; px <= w; px += 2)
        {
            const float x = a.getX() + (float) juce::jmin (px, w - 1);
            const double v = range.heightOf (curveOutput (l.curve, (double) juce::jmin (px, w - 1) / juce::jmax (1, w - 1)));
            if (px == 0)
            {
                line.startNewSubPath (x, yFor (v));
                fill.startNewSubPath (x, bottom);
            }
            else
            {
                line.lineTo (x, yFor (v));
            }
            fill.lineTo (x, yFor (v));
        }
        fill.lineTo (a.getRight() - 1.0f, bottom);
        fill.closeSubPath();

        g.setColour (colour.withAlpha (colour.getFloatAlpha() * 0.22f));
        g.fillPath (fill);
        g.setColour (colour);
        g.strokePath (line, juce::PathStrokeType (editing ? 2.2f : 1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // The eraser: the band it covers (hovering with Ctrl) or has swept (Ctrl-drag).
        const bool erasing = drag == Drag::Erase && dragCurveId == l.curveId;
        if (erasing || (hoverErase && hoverCurveId == l.curveId && drag == Drag::None))
        {
            const float from = erasing ? juce::jmin (eraseFrom, eraseTo) : hoverFrame;
            const float to = erasing ? juce::jmax (eraseFrom, eraseTo) : hoverFrame;
            const float x0 = frameToX (l.area, from) - (float) kEraserReach, x1 = frameToX (l.area, to) + (float) kEraserReach;
            g.setColour (theme::danger.withAlpha (0.14f));
            g.fillRect (juce::Rectangle<float> (x0, top, x1 - x0, bottom - top).getIntersection (a));
        }

        // The points (dots you can drag).
        for (size_t i = 0; i < l.curve.points.size(); ++i)
        {
            const auto& q = l.curve.points[i];
            const bool doomed = underEraser (l, q);
            const bool hot = l.curveId == hoverCurveId && (int) i == hoverPoint;
            const float rad = hot || doomed ? 4.5f : 3.0f;
            const juce::Point<float> c (frameToX (l.area, q.x), yFor (q.y));
            g.setColour (doomed ? theme::danger : (hot ? theme::text : colour.brighter (0.4f)));
            g.fillEllipse (c.x - rad, c.y - rad, rad * 2.0f, rad * 2.0f);
        }
    }
    else if (! l.computed.empty())
    {
        // A strength that isn't a curve: show what it does, dashed, and offer to make it a curve.
        juce::Path line;
        for (size_t i = 0; i < l.computed.size(); ++i)
        {
            const float x = frameToX (l.area, (float) i / (float) (l.computed.size() - 1));
            if (i == 0)
                line.startNewSubPath (x, yFor (l.computed[i]));
            else
                line.lineTo (x, yFor (l.computed[i]));
        }
        juce::Path dashed;
        const float dashes[] = { 5.0f, 4.0f };
        juce::PathStrokeType (1.5f).createDashedStroke (dashed, line, dashes, 2);
        g.setColour (colour.withAlpha (0.7f));
        g.fillPath (dashed);

        g.setColour (theme::textDim);
        g.setFont (theme::font (11.5f));
        g.drawText ("formula - click to convert to curve", l.area.reduced (6, 2), juce::Justification::centredRight, true);
    }

    // The current frame.
    const float fx = frameToX (l.area, proc.displayFramePosition());
    g.setColour (theme::accent.withAlpha (0.55f));
    g.drawVerticalLine ((int) fx, a.getY(), a.getBottom());

    // Where the mouse is while drawing: the frame and the value.
    if (editing && (drag == Drag::Paint || drag == Drag::Line || drag == Drag::Point))
    {
        const auto text = "frame " + juce::String (readoutFrame, 2) + juce::String::fromUTF8 ("  \xc2\xb7  ")
                        + toJuce (curveValueText (range, range.valueAt (readoutHeight)));
        const auto font = theme::font (11.0f, true);
        const int w = (int) std::ceil (juce::GlyphArrangement::getStringWidth (font, text)) + 12;
        const int h = theme::scaled (16);
        auto pill = juce::Rectangle<int> (readoutPos.x + 12, readoutPos.y - h - 6, w, h);
        if (pill.getRight() > l.area.getRight() - 2)
            pill.setX (readoutPos.x - 12 - w);
        pill = pill.constrainedWithin (l.area);
        g.setColour (theme::text.withAlpha (0.92f));
        theme::fillBox (g, pill.toFloat(), 3.0f);
        g.setColour (theme::background);
        g.setFont (font);
        g.drawText (text, pill, juce::Justification::centred, false);
    }
}

void LayersView::paintEmptyHint (juce::Graphics& g, juce::Rectangle<int> area)
{
    const auto r = area.toFloat();
    const float dashes[] = { 5.0f, 4.0f };
    juce::Path outlinePath;
    outlinePath = theme::boxPath (r, 6.0f);
    juce::Path dashed;
    juce::PathStrokeType (1.0f).createDashedStroke (dashed, outlinePath, dashes, 2);
    g.setColour (theme::outline.brighter (0.3f));
    g.fillPath (dashed);

    g.setColour (theme::textDim);
    g.setFont (theme::font (13.5f, true));
    auto text = area.reduced (16, 12);
    g.drawText ("No layers", text.removeFromTop (22), juce::Justification::centredLeft, false);
}

//==============================================================================
void LayersView::mouseMove (const juce::MouseEvent& e)
{
    const auto p = e.getPosition();
    if (p != lastMousePos)
    {
        lastMousePos = p;
        deletedPointHere = false;
    }
    auto* l = laneAt (p);

    uint64_t newHoverCurve = 0, newHoverResize = 0, newHoverSource = 0;
    int newHoverPoint = -1;
    bool newHoverErase = false, newHoverLimit = false;
    float newHoverFrame = hoverFrame;
    juce::String tip;
    auto mouseCursor = juce::MouseCursor::NormalCursor;

    if (auto* r = resizeHandleAt (p))
    {
        newHoverResize = r->heightKey();
        mouseCursor = juce::MouseCursor::UpDownResizeCursor;
        tip = "Drag to resize. Double-click to reset.";
    }
    else if (rulerArea.contains (p))
    {
        tip = "Frame position";
        mouseCursor = juce::MouseCursor::PointingHandCursor;
    }
    else if (l != nullptr)
    {
        if (l->highLabel.contains (p) || l->lowLabel.contains (p))
        {
            newHoverLimit = true;
            mouseCursor = juce::MouseCursor::UpDownResizeCursor;
            tip = juce::String (l->highLabel.contains (p) ? "Max" : "Min") + ": drag (Shift: fine). Double-click: type.";
        }
        else if (l->area.contains (p) && l->curveId != 0)
        {
            newHoverCurve = l->curveId;
            newHoverErase = e.mods.isCommandDown() && ! e.mods.isShiftDown();
            newHoverPoint = newHoverErase ? -1 : pointAt (*l, p);
            newHoverFrame = xToFrame (*l, p.x);
            mouseCursor = newHoverPoint >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::CrosshairCursor;
            tip = newHoverPoint >= 0 ? juce::String ("Drag to move. Double-click or Del: remove. Ctrl-drag: erase.")
                                     : juce::String ("Shift: line. Ctrl: erase. Double-click: add point. Alt: ")
                                           + (proc.uiCurveSnap.load() ? "free draw" : "snap");
        }
        else if (l->area.contains (p) && ! l->computed.empty())
        {
            mouseCursor = juce::MouseCursor::PointingHandCursor;
            tip = "Formula strength. Click to convert to curve.";
        }
        else if (l->modeChip.contains (p) && l->kind == Lane::Kind::Layer)
        {
            mouseCursor = juce::MouseCursor::PointingHandCursor;
            tip = juce::String (blendModeName (l->mode)) + ": " + blendModeDescription (l->mode);
        }
        else if (l->waveLabel.contains (p) && l->kind == Lane::Kind::Layer)
        {
            mouseCursor = juce::MouseCursor::PointingHandCursor;
            newHoverSource = l->nodeId;
            tip = l->blank ? "Choose source, or drop a node" : "Source: click to change, or drop a node";
        }
        else if (l->muteButton.contains (p))   { mouseCursor = juce::MouseCursor::PointingHandCursor; tip = "Mute"; }
        else if (l->upButton.contains (p))     { mouseCursor = juce::MouseCursor::PointingHandCursor; tip = "Move earlier"; }
        else if (l->downButton.contains (p))   { mouseCursor = juce::MouseCursor::PointingHandCursor; tip = "Move later"; }
        else if (l->removeButton.contains (p))
        {
            mouseCursor = juce::MouseCursor::PointingHandCursor;
            tip = l->kind == Lane::Kind::Automation ? "Remove automation (Del)" : "Remove (Del)";
        }
        else if (l->expandButton.contains (p))
        {
            mouseCursor = juce::MouseCursor::PointingHandCursor;
            tip = isTall (*l) ? "Collapse lane" : "Expand lane";
        }
        else if (l->actionButton.contains (p))
        {
            mouseCursor = juce::MouseCursor::PointingHandCursor;
            tip = "Convert base to layer";
        }
        else if (l->soloButton.contains (p) || l->mixButton.contains (p))
        {
            mouseCursor = juce::MouseCursor::PointingHandCursor;
            tip = l->soloButton.contains (p) ? "Preview the base alone" : "Preview the base with every layer";
        }
        else if (l->kind == Lane::Kind::Base)
        {
            mouseCursor = juce::MouseCursor::PointingHandCursor;
            tip = "Base";
        }
        else if (l->kind == Lane::Kind::Automation)
        {
            tip = l->removable ? "Automation" : "Curve";
        }
    }

    if (newHoverCurve != hoverCurveId || newHoverPoint != hoverPoint || newHoverResize != hoverResizeKey
        || newHoverSource != hoverSourceId || newHoverErase != hoverErase || (newHoverErase && newHoverFrame != hoverFrame)
        || newHoverLimit != hoverLimit || newHoverLimit)
    {
        hoverLimit = newHoverLimit;
        hoverSourceId = newHoverSource;
        hoverCurveId = newHoverCurve;
        hoverPoint = newHoverPoint;
        hoverResizeKey = newHoverResize;
        hoverErase = newHoverErase;
        hoverFrame = newHoverFrame;
        repaint();
    }

    setMouseCursor (mouseCursor);
    setTooltip (tip);
}

void LayersView::mouseExit (const juce::MouseEvent&)
{
    if (hoverCurveId != 0 || hoverResizeKey != 0 || hoverSourceId != 0 || hoverLimit)
    {
        hoverLimit = false;
        hoverCurveId = 0;
        hoverSourceId = 0;
        hoverPoint = -1;
        hoverResizeKey = 0;
        hoverErase = false;
        repaint();
    }
}

bool LayersView::underEraser (const Lane& lane, const CurvePoint& q) const
{
    if (! hoverErase || drag != Drag::None || lane.curveId == 0 || lane.curveId != hoverCurveId)
        return false;
    return std::abs (frameToX (lane.area, q.x) - frameToX (lane.area, hoverFrame)) <= (float) kEraserReach;
}

bool LayersView::removePoint (const Lane& lane, int point)
{
    // The last dot stays: a curve with none is full everywhere.
    if (lane.curveId == 0 || point < 0 || point >= (int) lane.curve.points.size() || lane.curve.points.size() < 2)
        return false;

    Curve c = lane.curve;
    c.points.erase (c.points.begin() + point);
    hoverPoint = -1;
    proc.setCurve (lane.curveId, c, "Point removed");
    return true;
}

bool LayersView::keyPressed (const juce::KeyPress& key)
{
    const Lane* selectedLayer = nullptr;
    for (auto& l : lanes)
        if (l.kind == Lane::Kind::Layer && l.selected)
            selectedLayer = &l;

    // Copy, cut and paste layers (Ctrl, or Cmd on a Mac).
    if (key.getModifiers().isCommandDown())
    {
        const auto code = key.getKeyCode();
        if (code == 'V')
        {
            pasteLayer (selectedLayer != nullptr ? selectedLayer->nodeId : 0);
            return true;
        }
        if (code == 'C' || code == 'X')
        {
            if (selectedLayer == nullptr)
                proc.setStatus ("No layer selected");
            else if (code == 'C')
                copyLayer (selectedLayer->nodeId);
            else
                cutLayer (selectedLayer->nodeId);
            return true;
        }
        return false;
    }

    if (key.getKeyCode() != juce::KeyPress::deleteKey && key.getKeyCode() != juce::KeyPress::backspaceKey)
        return false;

    // The dot under the mouse goes first (it is highlighted); otherwise the selected layer.
    if (hoverCurveId != 0 && hoverPoint >= 0)
        for (auto& l : lanes)
            if (l.curveId == hoverCurveId)
            {
                const auto lane = l; // setCurve rebuilds the lanes
                if (removePoint (lane, hoverPoint))
                    deletedPointHere = true;
                else
                    proc.setStatus ("Last point");
                return true;
            }

    // Pressed again where a dot was just removed: the mouse hasn't moved, so this isn't meant for the layer.
    if (deletedPointHere)
    {
        proc.setStatus ("No point");
        return true;
    }

    // A selected automation lane: its curve goes back to a number.
    for (auto& l : lanes)
        if (l.kind == Lane::Kind::Automation && l.selected && l.removable)
        {
            proc.removeAutomation (l.curveId);
            return true;
        }

    if (selectedLayer != nullptr)
    {
        proc.removeLayer (selectedLayer->nodeId);
        return true;
    }

    proc.setStatus ("No layer selected");
    return true;
}

void LayersView::copyLayer (uint64_t layerId)
{
    const auto* n = proc.document().findAnywhere (layerId);
    if (n == nullptr || ! isLayer (*n))
        return;

    // Without the sound under it: pasted, it goes over whatever it is pasted onto (here or in the tree).
    juce::SystemClipboard::copyTextToClipboard (toJuce (copyNodeToClipboard (*copyOfLayer (*n))));
    proc.setStatus ("Layer copied");
}

void LayersView::cutLayer (uint64_t layerId)
{
    copyLayer (layerId);
    proc.removeLayer (layerId);
    proc.setStatus ("Layer cut");
}

void LayersView::pasteLayer (uint64_t targetId)
{
    std::string error;
    auto node = nodeFromClipboard (toStd (juce::SystemClipboard::getTextFromClipboard()), error);
    if (node == nullptr)
    {
        proc.setStatus ("Paste failed: " + toJuce (error));
        return;
    }

    // A copied layer keeps its blend mode, source and curve; anything else becomes a new layer playing it.
    if (isLayer (*node))
        proc.pasteLayer (*node, targetId);
    else
        proc.addLayers ({ { BlendMode::Add, node, toStd (shortText (*node)) } }, targetId);
    revealSelectedLayer();
}

void LayersView::mouseDown (const juce::MouseEvent& e)
{
    const auto p = e.getPosition();
    drag = Drag::None;
    strokeMoved = false;
    deletedPointHere = false;
    grabKeyboardFocus(); // so Delete removes the selected layer

    if (auto* r = resizeHandleAt (p); r != nullptr && ! e.mods.isPopupMenu())
    {
        drag = Drag::Resize;
        resizeKey = r->heightKey();
        resizeStartHeight = laneHeight (*r);
        return;
    }

    if (rulerArea.contains (p))
    {
        drag = Drag::Ruler;
        proc.setFrameSliderPosition ((float) (p.x - rulerArea.getX()) / (float) juce::jmax (1, rulerArea.getWidth() - 1));
        repaint();
        return;
    }

    auto* l = laneAt (p);
    if (l == nullptr)
        return;

    const auto lane = *l; // proc calls below rebuild the lanes

    if (e.mods.isPopupMenu())
    {
        const bool inArea = lane.area.contains (p);
        showLaneMenu (lane, inArea ? xToFrame (lane, p.x) : proc.frameSliderPosition(), inArea ? pointAt (lane, p) : -1);
        return;
    }

    if (lane.expandButton.contains (p))
    {
        toggleTall (lane);
        return;
    }

    if (lane.highLabel.contains (p) || lane.lowLabel.contains (p))
    {
        // Drag a limit up or down (one undo step).
        drag = Drag::Limit;
        dragCurveId = lane.curveId;
        strokeStart = lane.curve;
        limitHigh = lane.highLabel.contains (p);
        limitValue = limitHigh ? lane.curve.range.high : lane.curve.range.low;
        limitLastY = p.y;
        proc.beginCurveEdit (dragCurveId);
        repaint();
        return;
    }

    if (lane.kind == Lane::Kind::Automation && lane.removeButton.contains (p))
    {
        proc.removeAutomation (lane.curveId);
        return;
    }

    if (lane.kind == Lane::Kind::Layer)
    {
        if (lane.modeChip.contains (p))     { showModeMenu (lane); return; }
        if (lane.muteButton.contains (p))   { proc.toggleLayerMute (lane.nodeId); return; }
        if (lane.upButton.contains (p))     { proc.moveLayer (lane.nodeId, -1); return; }
        if (lane.downButton.contains (p))   { proc.moveLayer (lane.nodeId, +1); return; }
        if (lane.removeButton.contains (p)) { proc.removeLayer (lane.nodeId); return; }
        if (lane.waveLabel.contains (p))    { showWaveMenu (lane); return; }

        // Clicking a lane selects its layer (unless the selection is already inside it), so Delete removes it.
        if (! lane.selected)
            proc.select (lane.nodeId);
    }

    if (lane.kind == Lane::Kind::Base)
    {
        if (lane.actionButton.contains (p))
            proc.layerTheBase (lane.nodeId);
        else if (lane.mixButton.contains (p))
            proc.select (lane.topId);
        else
            proc.select (lane.nodeId); // Base only, or anywhere else on the lane
        return;
    }

    if (! lane.area.contains (p))
    {
        proc.select (lane.nodeId);
        return;
    }

    if (lane.curveId == 0)
    {
        if (lane.kind == Lane::Kind::Layer && ! lane.computed.empty())
            proc.makeStrengthACurve (lane.nodeId, curveFromSamples (lane.computed, CurveShape::Smooth));
        return;
    }

    // Start editing the curve: erase dots (Ctrl), move a dot, draw a straight line (Shift) or paint freehand.
    dragCurveId = lane.curveId;
    strokeStart = lane.curve;
    proc.beginCurveEdit (dragCurveId);

    const float f = xToFrame (lane, p.x), v = yToValue (lane, p.y);
    const int point = pointAt (lane, p);
    readoutPos = p;
    readoutHeight = point >= 0 ? lane.curve.points[(size_t) point].y : v;
    readoutFrame = point >= 0 ? lane.curve.points[(size_t) point].x : f;

    if (e.mods.isCommandDown() && ! e.mods.isShiftDown())
    {
        drag = Drag::Erase;
        eraseFrom = eraseTo = eraseAt = f;
        applyErase (lane);
        repaint();
    }
    else if (point >= 0 && ! e.mods.isShiftDown())
    {
        drag = Drag::Point;
        dragPoint = point;
    }
    else if (e.mods.isShiftDown())
    {
        drag = Drag::Line;
        lineStart = { f, v };
    }
    else
    {
        drag = Drag::Paint;
        strokeSnapped = snapActive (e.mods);

        if (strokeSnapped)
        {
            // One dot per grid column edge the stroke passes, at a step of strength.
            const int columns = juce::jmax (1, proc.uiCurveGridColumns.load());
            gridValues.assign ((size_t) columns + 1, -1.0f);
            const int c = juce::jlimit (0, columns, juce::roundToInt (f * (float) columns));
            gridMin = gridMax = lastGrid = c;
            lastValue = v;
            gridValues[(size_t) c] = snapValue (lane, v);
        }
        else
        {
            cells.assign ((size_t) juce::jlimit (32, 1024, lane.area.getWidth()), 0.0f);
            const int c = juce::jlimit (0, (int) cells.size() - 1, juce::roundToInt (f * (float) (cells.size() - 1)));
            cellMin = cellMax = lastCell = c;
            lastValue = v;
            cells[(size_t) c] = v;
        }
    }
}

void LayersView::applySnappedPaint()
{
    // One dot per painted column edge. The old curve is kept outside, pinned at the next column edge
    // on each side, so painting changes only the columns you painted.
    const int columnCount = (int) gridValues.size() - 1;
    const float columns = (float) juce::jmax (1, columnCount);
    Curve old = strokeStart;
    if (old.points.empty())
        old = Curve::full (strokeStart.shape);

    const float lo = gridMin > 0 ? (float) (gridMin - 1) / columns : -1.0f;
    const float hi = gridMax < columnCount ? (float) (gridMax + 1) / columns : 2.0f;

    Curve c = old;
    c.points.erase (std::remove_if (c.points.begin(), c.points.end(),
                                    [lo, hi] (const CurvePoint& q) { return q.x > lo + 1.0e-4f && q.x < hi - 1.0e-4f; }),
                    c.points.end());

    auto pin = [&c, &old] (float x)
    {
        if (x < 0.0f || x > 1.0f)
            return;
        const bool hasPoint = std::any_of (c.points.begin(), c.points.end(), [x] (const CurvePoint& q) { return std::abs (q.x - x) <= 1.0e-4f; });
        if (! hasPoint)
            c.points.push_back ({ x, (float) curveValue (old, x) });
    };
    pin (lo);
    pin (hi);

    for (int i = gridMin; i <= gridMax; ++i)
        if (gridValues[(size_t) i] >= 0.0f)
            c.points.push_back ({ (float) i / columns, gridValues[(size_t) i] });

    tidyCurve (c);
    proc.updateCurveEdit (c);
}

void LayersView::applyPaint (Lane& lane)
{
    std::vector<float> samples (cells.begin() + cellMin, cells.begin() + cellMax + 1);
    const double n = (double) (cells.size() - 1);
    // Smoothing irons out the hand's wobble; the blur's width is a fraction of the wavetable, whatever the lane's width.
    samples = smoothSamples (samples, smoothAmount (proc.uiCurveSmooth.load()) * n);
    proc.updateCurveEdit (paintCurve (strokeStart, cellMin / n, cellMax / n, samples));
    juce::ignoreUnused (lane);
}

void LayersView::applyErase (const Lane& lane)
{
    // Every dot the eraser has swept goes (a band across the lane, so the curve needn't be traced).
    const float reach = (float) kEraserReach / (float) juce::jmax (1, lane.area.getWidth() - 1);
    const float lo = juce::jmin (eraseFrom, eraseTo) - reach, hi = juce::jmax (eraseFrom, eraseTo) + reach;

    Curve c = strokeStart;
    std::vector<CurvePoint> kept;
    for (const auto& q : c.points)
        if (q.x < lo || q.x > hi)
            kept.push_back (q);

    // The last dot stays (a curve with none is full everywhere): the one nearest the eraser.
    if (kept.empty() && ! c.points.empty())
        kept.push_back (*std::min_element (c.points.begin(), c.points.end(), [this] (const CurvePoint& a, const CurvePoint& b)
                                           { return std::abs (a.x - eraseAt) < std::abs (b.x - eraseAt); }));

    c.points = std::move (kept);
    proc.updateCurveEdit (c);
}

void LayersView::mouseDrag (const juce::MouseEvent& e)
{
    if (drag == Drag::Ruler)
    {
        proc.setFrameSliderPosition ((float) (e.x - rulerArea.getX()) / (float) juce::jmax (1, rulerArea.getWidth() - 1));
        repaint();
        return;
    }

    if (drag == Drag::Resize)
    {
        setLaneHeight (resizeKey, resizeStartHeight + e.getDistanceFromDragStartY());
        return;
    }

    if (drag == Drag::Limit)
    {
        dragLimit (limitLastY - e.y, e.mods.isShiftDown());
        limitLastY = e.y;
        return;
    }

    if (drag == Drag::None)
        return;

    Lane* lane = nullptr;
    for (auto& l : lanes)
        if (l.curveId == dragCurveId)
            lane = &l;
    if (lane == nullptr)
        return;

    if (drag == Drag::Erase)
    {
        eraseAt = xToFrame (*lane, e.x);
        eraseFrom = juce::jmin (eraseFrom, eraseAt);
        eraseTo = juce::jmax (eraseTo, eraseAt);
        applyErase (*lane);
        repaint();
        return;
    }

    if (! strokeMoved && e.getDistanceFromDragStart() < 3)
        return;
    strokeMoved = true;

    const bool snap = snapActive (e.mods);
    float f = xToFrame (*lane, e.x), v = yToValue (*lane, e.y);
    if (snap && drag != Drag::Paint)
    {
        f = snapFrame (f);
        v = snapValue (*lane, v);
    }
    readoutPos = e.getPosition();
    readoutHeight = drag == Drag::Paint && strokeSnapped ? snapValue (*lane, v) : v;
    readoutFrame = f;

    switch (drag)
    {
        case Drag::Point:
        {
            Curve c = strokeStart;
            auto& pts = c.points;
            if (dragPoint < 0 || dragPoint >= (int) pts.size())
                return;
            const size_t i = (size_t) dragPoint;
            const float lo = i > 0 ? pts[i - 1].x + 0.001f : 0.0f;
            const float hi = i + 1 < pts.size() ? pts[i + 1].x - 0.001f : 1.0f;
            pts[i].x = juce::jlimit (lo, juce::jmax (lo, hi), f);
            pts[i].y = v;
            readoutFrame = pts[i].x;
            proc.updateCurveEdit (c);
            break;
        }

        case Drag::Line:
        {
            const auto from = snap ? juce::Point<float> (snapFrame (lineStart.x), snapValue (*lane, lineStart.y)) : lineStart;
            proc.updateCurveEdit (paintCurve (strokeStart, from.x, f, { from.y, v }));
            break;
        }

        case Drag::Paint:
        {
            if (strokeSnapped)
            {
                // Set every column edge between the last position and this one, so fast strokes leave no gaps.
                const int columns = (int) gridValues.size() - 1;
                const int c = juce::jlimit (0, columns, juce::roundToInt (f * (float) columns));
                const int step = c >= lastGrid ? 1 : -1;
                for (int i = lastGrid; ; i += step)
                {
                    const float t = c == lastGrid ? 1.0f : (float) (i - lastGrid) / (float) (c - lastGrid);
                    gridValues[(size_t) i] = snapValue (*lane, lastValue + t * (v - lastValue));
                    if (i == c)
                        break;
                }
                gridMin = juce::jmin (gridMin, c);
                gridMax = juce::jmax (gridMax, c);
                lastGrid = c;
                lastValue = v;
                applySnappedPaint();
                break;
            }

            // Fill every cell between the last position and this one, so fast strokes leave no gaps.
            const int c = juce::jlimit (0, (int) cells.size() - 1, juce::roundToInt (f * (float) (cells.size() - 1)));
            const int step = c >= lastCell ? 1 : -1;
            for (int i = lastCell; ; i += step)
            {
                const float t = c == lastCell ? 1.0f : (float) (i - lastCell) / (float) (c - lastCell);
                cells[(size_t) i] = lastValue + t * (v - lastValue);
                if (i == c)
                    break;
            }
            cellMin = juce::jmin (cellMin, c);
            cellMax = juce::jmax (cellMax, c);
            lastCell = c;
            lastValue = v;
            applyPaint (*lane);
            break;
        }

        case Drag::None:
        case Drag::Erase:
        case Drag::Ruler:
        case Drag::Resize:
            break;
    }
}

void LayersView::mouseUp (const juce::MouseEvent& e)
{
    const auto was = drag;
    drag = Drag::None;
    if (was == Drag::Paint || was == Drag::Line || was == Drag::Point || was == Drag::Erase || was == Drag::Limit)
        proc.endCurveEdit();
    if (was == Drag::Limit)
        if (const auto* n = proc.document().findAnywhere (dragCurveId); n != nullptr && n->curve.range != strokeStart.range)
            proc.setStatus (rangeMessage (n->curve.range));
    if (was == Drag::Erase)
        mouseMove (e); // the eraser's band follows the mouse again
    repaint();
}

void LayersView::mouseDoubleClick (const juce::MouseEvent& e)
{
    // The second click started a stroke; it changed nothing, so end it first (it leaves no undo step).
    const auto was = drag;
    if (was == Drag::Paint || was == Drag::Line || was == Drag::Point || was == Drag::Erase || was == Drag::Limit)
        proc.endCurveEdit();
    drag = Drag::None;

    // Ctrl double-click is two erasing clicks, not a new dot.
    if (was == Drag::Erase || e.mods.isCommandDown())
        return;

    const auto p = e.getPosition();
    if (auto* r = resizeHandleAt (p))
    {
        setLaneHeight (r->heightKey(), defaultLaneHeight());
        return;
    }

    auto* l = laneAt (p);
    if (l == nullptr)
        return;
    const auto lane = *l;

    if (lane.highLabel.contains (p) || lane.lowLabel.contains (p))
    {
        editLimit (lane, lane.highLabel.contains (p));
        return;
    }

    if (lane.area.contains (p) && lane.curveId != 0)
    {
        Curve c = lane.curve;
        const int point = pointAt (lane, p);
        if (point >= 0)
        {
            removePoint (lane, point);
            return;
        }

        const bool snap = snapActive (e.mods);
        const float f = xToFrame (lane, p.x), v = yToValue (lane, p.y);
        c.points.push_back ({ snap ? snapFrame (f) : f, snap ? snapValue (lane, v) : v });
        tidyCurve (c);
        proc.setCurve (lane.curveId, c, "Point added");
        return;
    }
}

//==============================================================================
juce::PopupMenu LayersView::buildSourceMenu (std::vector<FD2Processor::NewLayer>& sources, int idOffset)
{
    const auto& doc = proc.document();
    const auto mode = doc.state.mode;
    const bool spectral = mode == Mode::Spectral;

    // Item ids are idOffset + 1-based index into `sources`.
    auto add = [&sources, idOffset] (juce::PopupMenu& menu, const juce::String& text, BlendMode bm, NodePtr wave, const std::string& label)
    {
        sources.push_back ({ bm, std::move (wave), label });
        menu.addItem (idOffset + (int) sources.size(), text);
    };

    juce::PopupMenu m;

    // Harmonics are drawn (or typed: right-click the harmonic bars, Enter Harmonics...).
    add (m, "Drawn harmonics", BlendMode::Add, makeVariable ("drawn"), "drawn harmonics");

    juce::PopupMenu waves;
    if (spectral)
    {
        add (waves, "Bright slope: falloff(1)", BlendMode::Add, formula ("falloff(1)"), "falloff(1)");
        add (waves, "Dark slope: falloff(2)", BlendMode::Add, formula ("falloff(2)"), "falloff(2)");
        add (waves, "Odd harmonics (square-like)", BlendMode::Add, formula ("hollow(1) * falloff(1)"), "odd harmonics");
        add (waves, "A formant around harmonic 8", BlendMode::Add, formula ("formant(8, 3)"), "formant(8, 3)");
        add (waves, "Airy top: highpass(8)", BlendMode::Add, formula ("highpass(8) * falloff(1)"), "airy top");
    }
    else
    {
        add (waves, "Saw", BlendMode::Add, formula ("saw()"), "saw");
        add (waves, "Square", BlendMode::Add, formula ("square()"), "square");
        add (waves, "Triangle", BlendMode::Add, formula ("triangle()"), "triangle");
        add (waves, "Saw, an octave up", BlendMode::Add, formula ("saw(phase, 2)"), "saw an octave up");
        add (waves, "Random steps", BlendMode::Add, formula ("steps()"), "random steps");
        add (waves, "Noise (rand)", BlendMode::Add, formula ("rand * 0.5"), "noise");
    }
    m.addSubMenu ("Wave", waves);

    if (! spectral)
    {
        juce::PopupMenu fx;
        add (fx, "Fold (metallic)", BlendMode::Blend, formula ("fold(dry, 0.7)"), "folded (dry/wet)");
        add (fx, "Saturate (warm)", BlendMode::Blend, formula ("softclip(dry, 0.6)"), "saturated (dry/wet)");
        add (fx, "Clip (harsh)", BlendMode::Blend, formula ("clip(dry, 0.6)"), "clipped (dry/wet)");
        add (fx, "Bend thinner", BlendMode::Blend, formula ("bend(dry, 0.2)"), "bent thinner (dry/wet)");
        add (fx, "Bend fatter", BlendMode::Blend, formula ("bend(dry, 0.8)"), "bent fatter (dry/wet)");
        add (fx, "Bitcrush", BlendMode::Blend, formula ("crush(dry, 3)"), "bitcrushed (dry/wet)");
        add (fx, "Rectify (octave-up feel)", BlendMode::Blend, formula ("rectify(dry)"), "rectified (dry/wet)");
        m.addSubMenu ("Effect (dry/wet)", fx);
    }

    if (! doc.state.sketches.empty())
    {
        juce::PopupMenu sk;
        for (size_t i = 0; i < doc.state.sketches.size(); ++i)
            add (sk, "Sketch " + juce::String ((int) i + 1) + ":  " + shortText (*doc.state.sketches[i]),
                 BlendMode::Add, cloneTree (*doc.state.sketches[i], true), "sketch " + std::to_string (i + 1));
        m.addSubMenu ("Sketch", sk);
    }

    if (auto* sel = doc.selectedNode(); sel != nullptr && sel->kind != NodeKind::Empty && ! isLayer (*sel))
        add (m, "Selection:  " + shortText (*sel, 26), BlendMode::Add, cloneTree (*sel, true), toStd (shortText (*sel, 26)));

    return m;
}

void LayersView::addLayer (uint64_t targetId)
{
    proc.addBlankLayer (targetId); // selects it; the lanes are rebuilt before this returns
    revealSelectedLayer();
}

void LayersView::revealSelectedLayer()
{
    auto* viewport = findParentComponentOfClass<juce::Viewport>();
    if (viewport == nullptr)
        return;

    for (auto& l : lanes)
        if (l.kind == Lane::Kind::Layer && l.selected)
        {
            const int top = viewport->getViewPositionY(), height = viewport->getViewHeight();
            int y = top;
            if (l.bounds.getBottom() + 4 > y + height)
                y = l.bounds.getBottom() + 4 - height;
            if (l.bounds.getY() < y)
                y = l.bounds.getY();
            if (y != top)
                viewport->setViewPosition (viewport->getViewPositionX(), juce::jmax (0, y));
            return;
        }
}

void LayersView::showNewLayerStartMenu()
{
    juce::PopupMenu m;
    m.addSectionHeader ("New layers start");
    const int start = proc.uiNewLayerStart.load();
    m.addItem (kStartEverywhere, "Everywhere", true, start == 0);
    m.addItem (kStartAroundHere, "Around current frame", true, start == 1);
    m.addItem (kStartNowhere, "Nowhere", true, start == 2);

    juce::Component::SafePointer<LayersView> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&addButton), [safe] (int r)
    {
        if (safe == nullptr || r < kStartEverywhere || r > kStartNowhere)
            return;

        setNewLayerStart (safe->proc, r);
    });
}

void LayersView::showModeMenu (const Lane& lane)
{
    juce::PopupMenu m;
    m.addSectionHeader ("Blend mode");
    for (int i = 0; i < kNumBlendModes; ++i)
    {
        const auto bm = (BlendMode) i;
        m.addItem (i + 1, juce::String (blendModeName (bm)) + "   " + blendModeDescription (bm), true, bm == lane.mode);
    }

    const auto id = lane.nodeId;
    juce::Component::SafePointer<LayersView> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (lane.modeChip)), [safe, id] (int r)
    {
        if (safe != nullptr && r > 0)
            safe->proc.setLayerBlendMode (id, (BlendMode) (r - 1));
    });
}

void LayersView::showWaveMenu (const Lane& lane)
{
    auto sources = std::make_shared<std::vector<FD2Processor::NewLayer>>();
    auto m = buildSourceMenu (*sources);
    const auto id = lane.nodeId;
    juce::Component::SafePointer<LayersView> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (lane.waveLabel)), [safe, sources, id] (int r)
    {
        if (safe != nullptr && r >= 1 && r <= (int) sources->size())
            safe->proc.setLayerWave (id, (*sources)[(size_t) r - 1]);
    });
}

void LayersView::showLaneMenu (const Lane& lane, float frameAtMouse, int pointAtMouse)
{
    juce::ignoreUnused (frameAtMouse);
    enum
    {
        kShape = 100, kPreset = 200, kInvert = 300, kMirror, kCopy, kPaste, kToAll,
        kMode = 400, kMute = 600, kEarlier, kLater, kSelect, kRemove, kGiveCurve, kMakeCurve, kTaller,
        kSmooth = 700, kRemovePoint = 800, kSelectSource = 900, kCopyLayer, kCutLayer, kPasteLayer,
        kRange = 1000, kWhole, kRemoveAutomation,
        kChangeWave = 10000 // + the wave's index
    };

    const bool hasCurve = lane.curveId != 0;
    const float here = proc.frameSliderPosition();
    juce::PopupMenu m;

    if (lane.kind == Lane::Kind::Base)
    {
        m.addItem (kSelect, "Select the base");
        m.addItem (kGiveCurve, "Convert to layer",
                   std::any_of (lanes.begin(), lanes.end(), [] (const Lane& x) { return x.kind == Lane::Kind::Layer; }));
        m.addItem (kPasteLayer, "Paste layer  (Ctrl+V)");
    }

    if (hasCurve)
    {
        m.addSectionHeader ("Curve");
        if (pointAtMouse >= 0)
            m.addItem (kRemovePoint, "Remove point  (Del)", lane.curve.points.size() > 1);

        juce::PopupMenu shapes;
        for (int i = 0; i < kNumCurveShapes; ++i)
        {
            const auto s = (CurveShape) i;
            shapes.addItem (kShape + i, juce::String (curveShapeName (s)) + "   " + curveShapeDescription (s), true, lane.curve.shape == s);
        }
        m.addSubMenu ("Interpolation", shapes);

        juce::PopupMenu smooth;
        for (int level = 1; level <= 3; ++level)
            smooth.addItem (kSmooth + level, smoothLevelName (level));
        m.addSubMenu ("Smooth", smooth, lane.curve.points.size() >= 2);

        juce::PopupMenu presets;
        for (int i = 0; i < kNumCurvePresets; ++i)
        {
            const auto pr = (CurvePreset) i;
            juce::String text = curvePresetName (pr);
            if (pr == CurvePreset::AroundHere || pr == CurvePreset::ExceptHere || pr == CurvePreset::FromHere || pr == CurvePreset::UpToHere)
                text << "   (frame " << juce::String (here, 2) << ")";
            presets.addItem (kPreset + i, text);
        }
        m.addSubMenu ("Ready-made shapes", presets);
        m.addItem (kInvert, "Invert");
        m.addItem (kMirror, "Reverse");
        m.addSeparator();
        m.addItem (kRange, "Range...");
        m.addItem (kWhole, "Whole numbers", true, lane.curve.range.whole);
        m.addSeparator();
        m.addItem (kCopy, "Copy curve");
        m.addItem (kPaste, "Paste curve", clipboardFull);
        if (lane.kind == Lane::Kind::Layer)
            m.addItem (kToAll, "Apply to all layers");
    }

    std::shared_ptr<std::vector<FD2Processor::NewLayer>> sources;

    if (lane.kind == Lane::Kind::Layer)
    {
        m.addSectionHeader ("Layer");
        juce::PopupMenu modes;
        for (int i = 0; i < kNumBlendModes; ++i)
            modes.addItem (kMode + i, juce::String (blendModeName ((BlendMode) i)) + "   " + blendModeDescription ((BlendMode) i),
                           true, lane.mode == (BlendMode) i);
        m.addSubMenu ("Blend mode", modes);

        sources = std::make_shared<std::vector<FD2Processor::NewLayer>>();
        m.addSubMenu ("Change source", buildSourceMenu (*sources, kChangeWave));

        if (! hasCurve)
            m.addItem (kMakeCurve, "Convert to curve");
        m.addItem (kMute, lane.muted ? "Unmute" : "Mute");
        m.addItem (kEarlier, "Apply earlier");
        m.addItem (kLater, "Apply later");
        m.addItem (kSelect, "Select in tree");
        m.addItem (kSelectSource, "Select source in tree", ! lane.blank);
        m.addItem (kTaller, "Expand lane", true, isTall (lane));
        juce::PopupMenu start;
        const int startNow = proc.uiNewLayerStart.load();
        start.addItem (kStartEverywhere, "Everywhere", true, startNow == 0);
        start.addItem (kStartAroundHere, "Around current frame", true, startNow == 1);
        start.addItem (kStartNowhere, "Nowhere", true, startNow == 2);
        m.addSubMenu ("New layers start", start);
        m.addSeparator();
        m.addItem (kCopyLayer, "Copy layer  (Ctrl+C)");
        m.addItem (kCutLayer, "Cut layer  (Ctrl+X)");
        m.addItem (kPasteLayer, "Paste layer  (Ctrl+V)");
        m.addItem (kRemove, "Remove layer  (Del)");
    }
    else if (lane.kind == Lane::Kind::Automation)
    {
        m.addSectionHeader ("Automation");
        m.addItem (kSelect, "Select in tree");
        m.addItem (kTaller, "Expand lane", true, isTall (lane));
        if (lane.removable)
        {
            m.addSeparator();
            m.addItem (kRemoveAutomation, "Remove automation  (Del)");
        }
    }

    const auto copyOfLane = lane;
    std::vector<uint64_t> otherCurves;
    for (auto& l : lanes)
        if (l.kind == Lane::Kind::Layer && l.curveId != 0 && l.curveId != lane.curveId)
            otherCurves.push_back (l.curveId);

    juce::Component::SafePointer<LayersView> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [safe, copyOfLane, here, otherCurves, sources, pointAtMouse] (int r)
    {
        if (safe == nullptr || r == 0)
            return;
        auto& proc = safe->proc;
        const auto& l = copyOfLane;

        if (r == kRemovePoint) safe->removePoint (l, pointAtMouse);
        else if (r > kSmooth && r <= kSmooth + 3)
            proc.setCurve (l.curveId, smoothCurve (l.curve, smoothAmount (r - kSmooth)), "Curve smoothed");
        else if (r >= kShape && r < kShape + kNumCurveShapes)
        {
            Curve c = l.curve;
            c.shape = (CurveShape) (r - kShape);
            proc.setCurve (l.curveId, c, juce::String ("Interpolation: ") + curveShapeName (c.shape));
        }
        else if (r >= kPreset && r < kPreset + kNumCurvePresets)
        {
            const auto pr = (CurvePreset) (r - kPreset);
            auto c = curvePreset (pr, here, l.curve.shape);
            c.range = l.curve.range;
            proc.setCurve (l.curveId, c, juce::String ("Curve: ") + curvePresetName (pr));
        }
        else if (r == kInvert)  proc.setCurve (l.curveId, invertCurve (l.curve), "Curve inverted");
        else if (r == kMirror)  proc.setCurve (l.curveId, mirrorCurve (l.curve), "Curve reversed");
        else if (r == kCopy)
        {
            clipboard = l.curve;
            clipboardFull = true;
            proc.setStatus ("Curve copied");
        }
        else if (r == kPaste && clipboardFull)
        {
            // The drawing, in this curve's range.
            auto c = clipboard;
            c.range = l.curve.range;
            proc.setCurve (l.curveId, c, "Curve pasted");
        }
        else if (r == kRange) safe->editRange (l);
        else if (r == kWhole)
        {
            auto range = l.curve.range;
            range.whole = ! range.whole;
            proc.setCurveRange (l.curveId, range);
        }
        else if (r == kRemoveAutomation) proc.removeAutomation (l.curveId);
        else if (r == kToAll)
        {
            const auto curve = l.curve;
            proc.edit ([&] (Document& d)
            {
                for (auto id : otherCurves)
                    if (auto* n = d.findAnywhere (id))
                    {
                        const auto range = n->curve.range; // each keeps its own range
                        n->curve = curve;
                        n->curve.range = range;
                    }
                return otherCurves.empty() ? EditResult::none ("No other layers")
                                           : EditResult::done (0, "Curve applied to all layers");
            });
        }
        else if (r >= kMode && r < kMode + kNumBlendModes) proc.setLayerBlendMode (l.nodeId, (BlendMode) (r - kMode));
        else if (sources != nullptr && r > kChangeWave && r <= kChangeWave + (int) sources->size())
            proc.setLayerWave (l.nodeId, (*sources)[(size_t) (r - kChangeWave - 1)]);
        else if (r == kMakeCurve && ! l.computed.empty()) proc.makeStrengthACurve (l.nodeId, curveFromSamples (l.computed, CurveShape::Smooth));
        else if (r == kMute)     proc.toggleLayerMute (l.nodeId);
        else if (r == kEarlier)  proc.moveLayer (l.nodeId, -1);
        else if (r == kLater)    proc.moveLayer (l.nodeId, +1);
        else if (r == kSelect)   proc.select (l.nodeId);
        else if (r == kSelectSource && l.waveId != 0) proc.select (l.waveId);
        else if (r >= kStartEverywhere && r <= kStartNowhere)
            setNewLayerStart (proc, r);
        else if (r == kRemove)   proc.removeLayer (l.nodeId);
        else if (r == kCopyLayer) safe->copyLayer (l.nodeId);
        else if (r == kCutLayer)  safe->cutLayer (l.nodeId);
        else if (r == kPasteLayer) safe->pasteLayer (l.nodeId);
        else if (r == kGiveCurve) proc.layerTheBase (l.nodeId);
        else if (r == kTaller)    safe->toggleTall (l);
    });
}

void LayersView::editRange (const Lane& lane)
{
    if (lane.curveId == 0)
        return;

    const auto range = lane.curve.range;
    const auto id = lane.curveId;
    const auto anchor = lane.highLabel.isEmpty() ? lane.area.withWidth (juce::jmin (40, lane.area.getWidth())) : lane.highLabel;

    juce::Component::SafePointer<LayersView> safe (this);
    TextPrompt::show (*this, anchor, "Range", { "Min", "Max" },
                      { toJuce (formatNumber (range.low)), toJuce (formatNumber (range.high)) },
                      [safe, id, range] (const juce::StringArray& v)
    {
        if (safe == nullptr)
            return;

        const auto low = plainNumber (v[0]), high = plainNumber (v[1]);
        const auto r = low && high ? makeCurveRange (*low, *high, range.whole) : std::nullopt;
        if (! r)
        {
            safe->proc.setStatus ("Invalid range");
            return;
        }
        safe->proc.setCurveRange (id, *r);
    });
}

void LayersView::editLimit (const Lane& lane, bool high)
{
    if (lane.curveId == 0)
        return;

    const auto range = lane.curve.range;
    const auto id = lane.curveId;
    const auto name = high ? "Max" : "Min";

    juce::Component::SafePointer<LayersView> safe (this);
    TextPrompt::show (*this, high ? lane.highLabel : lane.lowLabel, "Range", { name },
                      { toJuce (formatNumber (high ? range.high : range.low)) },
                      [safe, id, range, high] (const juce::StringArray& v)
    {
        if (safe == nullptr)
            return;

        // Typed past the other limit, the two swap.
        const auto value = plainNumber (v[0]);
        const auto r = value ? makeCurveRange (high ? range.low : *value, high ? *value : range.high, range.whole) : std::nullopt;
        if (! r)
        {
            safe->proc.setStatus ("Invalid range");
            return;
        }
        safe->proc.setCurveRange (id, *r);
    });
}

void LayersView::dragLimit (int dy, bool fine)
{
    const auto& start = strokeStart.range;
    const double span = std::abs ((double) start.high - (double) start.low);

    // A drag of 100 pixels moves a limit by the range's width (Shift: a tenth of that); whole numbers move
    // at least one per 8 pixels (Shift: 20).
    double perPixel = juce::jmax (span, 1.0e-6) / (fine ? 1000.0 : 100.0);
    if (start.whole)
        perPixel = juce::jmax (perPixel, fine ? 0.05 : 0.125);
    limitValue += dy * perPixel;

    // Rounded to the step a pixel makes, and kept clear of the other limit.
    const double step = start.whole ? 1.0 : std::pow (10.0, std::floor (std::log10 (perPixel)));
    double value = std::round (limitValue / step) * step;
    const double kept = limitHigh ? juce::jmax (value, (double) start.low + step) : juce::jmin (value, (double) start.high - step);
    if (kept != value)
        limitValue = value = kept; // dragging back moves it at once

    auto range = start;
    (limitHigh ? range.high : range.low) = (float) value;
    proc.updateCurveEdit (withRange (strokeStart, range));
    repaint();
}

//==============================================================================
namespace
{
    // Generic: any other block, or a node dragged from the tree; it can be a layer's source.
    enum class DragRole { None, Wave, Shaper, SpectralAdd, SpectralFilter, LayerBlock, Strength, Curve, Generic };

    std::optional<BlendMode> blendModeForName (const std::string& name)
    {
        for (int i = 0; i < kNumBlendModes; ++i)
            if (name == blendFunction ((BlendMode) i))
                return (BlendMode) i;
        return std::nullopt;
    }

    DragRole classifyDragItem (const InsertItem& item, Mode mode)
    {
        const auto& lib = Library::instance();

        switch (item.kind)
        {
            case InsertItem::Kind::Function:
            {
                const auto* f = lib.function (item.name);
                if (f == nullptr)
                    return DragRole::None;

                switch (f->category)
                {
                    case Category::Oscillator: return mode == Mode::Waveform ? DragRole::Wave : DragRole::None;
                    case Category::Shaper:     return mode == Mode::Waveform ? DragRole::Shaper : DragRole::None;
                    case Category::Motion:     return DragRole::Strength;
                    case Category::Spectral:
                        if (mode != Mode::Spectral)
                            return DragRole::None;
                        return (f->name == "lowpass" || f->name == "highpass" || f->name == "hollow")
                                   ? DragRole::SpectralFilter
                                   : DragRole::SpectralAdd;
                    case Category::Layer:
                        if (f->name == "layer_fm" && mode == Mode::Spectral)
                            return DragRole::None;
                        return blendModeForName (f->name).has_value() ? DragRole::LayerBlock : DragRole::Generic;
                    default:
                        return DragRole::Generic;
                }
            }

            case InsertItem::Kind::Variable:
            {
                if (item.name == "drawn" || item.name == "rand")
                    return DragRole::Wave;
                if (item.name == "curve")
                    return DragRole::Curve;
                if (item.name == "frame")
                    return DragRole::Strength;
                // Live values in a 0..1 (or -1..1) range; 'note' is a MIDI number, far outside a strength's range.
                if (const auto* v = lib.variable (item.name); v != nullptr && v->live && item.name != "note")
                    return DragRole::Strength;
                return item.name == "note" ? DragRole::None : DragRole::Generic;
            }

            case InsertItem::Kind::Param:
                return DragRole::Strength;

            case InsertItem::Kind::Snippet:
                if (item.snippet == nullptr)
                    return DragRole::None;
                return firstEmpty (*item.snippet) != nullptr ? DragRole::Shaper : DragRole::Wave;

            case InsertItem::Kind::Operator:
            case InsertItem::Kind::Number:
                return DragRole::Generic;
        }

        return DragRole::None;
    }

    NodePtr instantiateWithDry (const InsertItem& item)
    {
        auto node = item.instantiate();
        if (auto* hole = firstEmpty (*node))
            if (auto* slot = findSlot (node, hole->id))
                *slot = makeVariable ("dry");
        return node;
    }

    FD2Processor::NewLayer makeNewLayerForDrag (const InsertItem& item, DragRole role, Mode mode)
    {
        switch (role)
        {
            case DragRole::Shaper:
                return { BlendMode::Blend, instantiateWithDry (item), item.label() + " (dry/wet)" };

            case DragRole::SpectralFilter:
                return { BlendMode::Multiply, item.instantiate(), item.label() };

            case DragRole::LayerBlock:
            {
                const auto bm = blendModeForName (item.name).value_or (BlendMode::Add);
                return { bm, harmonicWave (2, mode), "harmonic 2" };
            }

            case DragRole::Wave:
            case DragRole::SpectralAdd:
            default:
                return { BlendMode::Add, item.instantiate(), item.label() };
        }
    }
} // namespace

bool LayersView::isInterestedInDragSource (const SourceDetails& d)
{
    if (parseNodeDrag (d.description) != 0)
        return ! lanes.empty();

    auto item = decodeItem (d.description);
    return item && classifyDragItem (*item, proc.document().state.mode) != DragRole::None;
}

LayersView::DropTarget LayersView::resolveDropTarget (const juce::var& description, juce::Point<int> p) const
{
    DropTarget t;
    t.pos = p;

    // A palette item, or a node dragged from the tree (dropped as a copy).
    const auto item = decodeItem (description);
    const auto nodeId = item ? 0 : parseNodeDrag (description);
    const Node* node = nodeId != 0 ? proc.document().findAnywhere (nodeId) : nullptr;
    if (! item && node == nullptr)
        return t;

    const auto mode = proc.document().state.mode;
    const auto role = item ? classifyDragItem (*item, mode) : DragRole::Generic;
    if (role == DragRole::None || lanes.empty())
        return t;

    const bool canInsert = role != DragRole::Curve;
    const auto itemLabel = item ? toJuce (item->label()) : shortText (*node, 24);

    std::vector<const Lane*> stackLanes;
    for (auto& l : lanes)
        if (l.kind == Lane::Kind::Base || l.kind == Lane::Kind::Layer)
            stackLanes.push_back (&l);

    if (stackLanes.empty())
        return t;

    auto insertHint = [&] () -> juce::String
    {
        switch (role)
        {
            case DragRole::Shaper:         return "Add Blend layer: " + itemLabel + " (dry/wet)";
            case DragRole::SpectralFilter: return "Add Multiply layer: " + itemLabel;
            case DragRole::LayerBlock:
            {
                const auto bm = blendModeForName (item->name).value_or (BlendMode::Add);
                return juce::String ("Add ") + blendModeName (bm) + " layer";
            }
            default:                       return "Add layer: " + itemLabel;
        }
    };

    // 1. Insertion gap between adjacent stack lanes.
    if (canInsert)
    {
        for (size_t i = 0; i + 1 < stackLanes.size(); ++i)
        {
            const int midY = (stackLanes[i]->bounds.getBottom() + stackLanes[i + 1]->bounds.getY()) / 2;
            if (std::abs (p.y - midY) <= 7)
            {
                t.kind = DropTarget::Kind::InsertLayer;
                t.nodeId = stackLanes[i]->nodeId;
                t.highlight = { stackLanes[i]->bounds.getX(), midY - 1, stackLanes[i]->bounds.getWidth(), 3 };
                t.isLine = true;
                t.hint = insertHint();
                return t;
            }
        }
    }

    // 2. Directly over a lane.
    for (auto& l : lanes)
    {
        if (! l.bounds.contains (p))
            continue;

        if (l.kind == Lane::Kind::Layer)
        {
            if (role == DragRole::LayerBlock)
            {
                t.kind = DropTarget::Kind::SetMode;
                t.nodeId = l.nodeId;
                t.mode = blendModeForName (item->name).value_or (BlendMode::Add);
                t.highlight = l.header;
                t.hint = juce::String ("Mode: ") + blendModeName (t.mode);
                return t;
            }

            // A layer's curve takes what drives its strength; its header (or a whole blank lane) takes its source.
            const bool onCurve = l.area.contains (p) && ! l.blank;

            if (onCurve && role == DragRole::Strength)
            {
                t.kind = DropTarget::Kind::SetStrength;
                t.nodeId = l.nodeId;
                t.highlight = l.area;
                t.hint = "Strength: " + itemLabel;
                return t;
            }

            if (onCurve && role == DragRole::Curve)
            {
                if (l.curveId == 0 && ! l.computed.empty())
                {
                    t.kind = DropTarget::Kind::ConvertToCurve;
                    t.nodeId = l.nodeId;
                    t.highlight = l.area;
                    t.hint = "Convert strength to curve";
                }
                return t;
            }

            if (role == DragRole::Shaper && ! l.blank)
            {
                t.kind = DropTarget::Kind::WrapWave;
                t.nodeId = l.waveId;
                t.highlight = l.header;
                t.hint = "Wrap source in " + itemLabel;
                return t;
            }

            t.kind = DropTarget::Kind::SetWave;
            t.nodeId = l.nodeId;
            t.highlight = l.blank ? l.bounds : l.header;
            t.hint = (l.blank ? "Source: " : "Replace source: ") + itemLabel;
            return t;
        }

        if (l.kind == Lane::Kind::Base && item)
        {
            if (role == DragRole::Wave || role == DragRole::SpectralAdd || role == DragRole::SpectralFilter)
            {
                t.kind = DropTarget::Kind::ReplaceBase;
                t.nodeId = l.nodeId;
                t.highlight = l.bounds;
                t.hint = "Replace base with " + itemLabel;
                return t;
            }

            if (role == DragRole::Shaper)
            {
                t.kind = DropTarget::Kind::WrapBase;
                t.nodeId = l.nodeId;
                t.highlight = l.bounds;
                t.hint = "Wrap base in " + itemLabel;
                return t;
            }

            if (role == DragRole::LayerBlock)
            {
                t.kind = DropTarget::Kind::InsertLayer;
                t.nodeId = l.nodeId;
                t.highlight = { l.bounds.getX(), l.bounds.getBottom() + 1, l.bounds.getWidth(), 3 };
                t.isLine = true;
                t.hint = insertHint();
                return t;
            }
        }

        return t;
    }

    // 3. Empty space below the stack lanes: append a new layer on top.
    if (canInsert && p.y > rulerArea.getBottom())
    {
        const auto* last = stackLanes.back();
        t.kind = DropTarget::Kind::InsertLayer;
        t.nodeId = last->nodeId;
        t.highlight = { last->bounds.getX(), last->bounds.getBottom() + 2, last->bounds.getWidth(), 3 };
        t.isLine = true;
        t.hint = insertHint();
    }

    return t;
}

void LayersView::updateDropTarget (const SourceDetails& d)
{
    const auto next = resolveDropTarget (d.description, d.localPosition);

    if (next.kind != dropTarget.kind || next.nodeId != dropTarget.nodeId
        || next.highlight != dropTarget.highlight || next.pos != dropTarget.pos)
    {
        dropTarget = next;
        repaint();
    }
}

void LayersView::itemDragEnter (const SourceDetails& d) { updateDropTarget (d); }
void LayersView::itemDragMove  (const SourceDetails& d) { updateDropTarget (d); }

void LayersView::itemDragExit (const SourceDetails&)
{
    if (dropTarget.kind != DropTarget::Kind::None)
    {
        dropTarget = {};
        repaint();
    }
}

void LayersView::itemDropped (const SourceDetails& d)
{
    const auto target = resolveDropTarget (d.description, d.localPosition);
    dropTarget = {};
    repaint();

    if (target.kind == DropTarget::Kind::None)
        return;

    const auto mode = proc.document().state.mode;
    const auto item = decodeItem (d.description);
    const Node* node = item ? nullptr : proc.document().findAnywhere (parseNodeDrag (d.description));
    if (! item && node == nullptr)
        return;

    const auto role = item ? classifyDragItem (*item, mode) : DragRole::Generic;

    // What a new layer (or a new source) plays: the item, or a copy of the dragged node.
    const auto source = item ? makeNewLayerForDrag (*item, role, mode)
                             : FD2Processor::NewLayer { BlendMode::Add, cloneTree (*node, true), toStd (shortText (*node, 24)) };

    switch (target.kind)
    {
        case DropTarget::Kind::InsertLayer:
            proc.addLayers ({ source }, target.nodeId);
            break;

        case DropTarget::Kind::SetWave:
            if (item)
                proc.setLayerWave (target.nodeId,
                                   { BlendMode::Add, role == DragRole::Shaper ? instantiateWithDry (*item) : item->instantiate(), item->label() });
            else
                proc.setLayerWave (target.nodeId, source);
            break;

        case DropTarget::Kind::WrapWave:
            if (item)
                proc.applyItem (target.nodeId, *item, false);
            break;

        case DropTarget::Kind::SetMode:
            proc.setLayerBlendMode (target.nodeId, target.mode);
            break;

        case DropTarget::Kind::SetStrength:
            if (item)
                proc.setLayerStrength (target.nodeId, item->instantiate(), item->label());
            break;

        case DropTarget::Kind::ConvertToCurve:
            for (auto& l : lanes)
                if (l.nodeId == target.nodeId && ! l.computed.empty())
                {
                    proc.makeStrengthACurve (l.nodeId, curveFromSamples (l.computed, CurveShape::Smooth));
                    break;
                }
            break;

        case DropTarget::Kind::ReplaceBase:
            if (item)
                proc.applyItem (target.nodeId, *item, true);
            break;

        case DropTarget::Kind::WrapBase:
            if (item)
                proc.applyItem (target.nodeId, *item, false);
            break;

        case DropTarget::Kind::None:
            break;
    }
}

void LayersView::paintDropOverlay (juce::Graphics& g)
{
    if (dropTarget.kind == DropTarget::Kind::None)
        return;

    if (dropTarget.isLine)
    {
        const auto r = dropTarget.highlight.toFloat();
        g.setColour (theme::accent);
        theme::fillBox (g, r, 1.5f);
        g.fillEllipse (r.getX() - 2.0f, r.getCentreY() - 3.5f, 7.0f, 7.0f);
        g.fillEllipse (r.getRight() - 5.0f, r.getCentreY() - 3.5f, 7.0f, 7.0f);
    }
    else
    {
        const auto r = dropTarget.highlight.toFloat().reduced (0.5f);
        g.setColour (theme::accent.withAlpha (0.14f));
        theme::fillBox (g, r, 5.0f);
        g.setColour (theme::accent);
        theme::strokeBox (g, r, 5.0f, 2.0f);
    }

    if (dropTarget.hint.isNotEmpty())
    {
        const auto font = theme::font (12.0f, true);
        g.setFont (font);
        const int w = (int) std::ceil (juce::GlyphArrangement::getStringWidth (font, dropTarget.hint)) + 16;
        auto bubble = juce::Rectangle<int> (dropTarget.pos.x + 14, dropTarget.pos.y - 26, w, 20);
        bubble = bubble.constrainedWithin (getLocalBounds());
        g.setColour (theme::accent);
        theme::fillBox (g, bubble.toFloat(), 4.0f);
        g.setColour (theme::background);
        g.drawText (dropTarget.hint, bubble, juce::Justification::centred, false);
    }
}

} // namespace fd2
