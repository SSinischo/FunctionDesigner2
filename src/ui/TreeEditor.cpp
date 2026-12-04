#include "TreeEditor.h"

#include "core/Library.h"
#include "core/Parser.h"
#include "core/Printer.h"
#include "ui/Palette.h"
#include "ui/Prompt.h"
#include "ui/Theme.h"

namespace fd2
{

namespace
{
    int textWidth (const juce::Font& f, const juce::String& s)
    {
        if (s.isEmpty())
            return 0;

        juce::GlyphArrangement ga;
        ga.addLineOfText (f, s, 0.0f, 0.0f);
        return (int) std::ceil (ga.getBoundingBox (0, -1, true).getWidth());
    }

    juce::Font titleFont() { return theme::font (15.0f, true); }
    juce::Font subtitleFont() { return theme::font (13.0f); }
    juce::Font labelFont() { return theme::font (13.0f); }
    juce::Font chipFont() { return theme::mono (14.0f); }

    juce::String chipText (const Node& n, const ArgSpec* spec)
    {
        switch (n.kind)
        {
            case NodeKind::Number:   return toJuce (formatNumber (n.number));
            case NodeKind::Variable:
            case NodeKind::Param:    return toJuce (n.name);
            case NodeKind::Empty:    return spec != nullptr ? toJuce (spec->defaultExpr) : juce::String ("_");
            default:                 return toJuce (toText (n));
        }
    }

    // Just the top of a subtree: "fold(…)" for a call, the symbol for an operator.
    juce::String headText (const Node& n)
    {
        if (n.kind == NodeKind::Call)
            return toJuce (n.name) + juce::String::fromUTF8 ("(\xe2\x80\xa6)");

        if (n.kind == NodeKind::Operator)
        {
            const auto* def = Library::instance().operatorFor (n);
            return def != nullptr ? toJuce (def->display) : toJuce (n.name);
        }

        return chipText (n, nullptr);
    }

    // A small picture of a curve across the wavetable, inside `box`.
    void drawCurvePicture (juce::Graphics& g, juce::Rectangle<float> box, const Curve& curve, juce::Colour colour)
    {
        juce::Path line;
        for (int i = 0; i <= 44; ++i)
        {
            const float f = (float) i / 44.0f;
            const auto px = box.getX() + 2.0f + f * (box.getWidth() - 4.0f);
            const auto py = box.getBottom() - 2.0f - (float) curveValue (curve, f) * (box.getHeight() - 4.0f);
            if (i == 0)
                line.startNewSubPath (px, py);
            else
                line.lineTo (px, py);
        }
        g.setColour (colour);
        g.strokePath (line, juce::PathStrokeType (1.4f));
    }

    float currentFrame (FD2Processor& proc)
    {
        const float live = proc.synth().liveFramePosition();
        return live >= 0.0f ? live : proc.parameters().getRawParameterValue (ids::frame)->load();
    }
} // namespace

//==============================================================================
TreeEditor::TreeEditor (FD2Processor& p) : proc (p)
{
    setWantsKeyboardFocus (true);
    proc.addListener (this);
    rebuild();
}

TreeEditor::~TreeEditor()
{
    proc.removeListener (this);
}

int TreeEditor::rowHeight()
{
    return theme::scaled (kRowHeight);
}

void TreeEditor::lookAndFeelChanged()
{
    rebuild();
}

void TreeEditor::setShowThumbnails (bool on)
{
    showThumbnails = on;
    repaint();
}

void TreeEditor::setAvailableSize (int width, int minHeight)
{
    availableWidth = juce::jmax (200, width);
    minimumHeight = minHeight;
    rebuild();
}

void TreeEditor::documentChanged()
{
    rebuild();

    const auto sel = proc.document().state.selectedId;
    if (sel != lastSelection)
    {
        newSketchSelected = false; // whatever changed the selection (a paste included) shows it again
        lastSelection = sel;
        scrollToSelection();
    }
}

void TreeEditor::renderUpdated()
{
    // Parameter rows show their current value, which changes with the knobs (each change re-renders).
    if (inlineEditor == nullptr)
        rebuild();
    else if (showThumbnails)
        repaint();
}

void TreeEditor::rebuild()
{
    rows.clear();
    order.clear();

    const auto& doc = proc.document();
    const bool hasSketches = ! doc.state.sketches.empty();

    if (hasSketches)
        addHeader (-1, doc.state.root->id);

    if (doc.state.root)
        addRows (*doc.state.root, 0, {});

    for (size_t i = 0; i < doc.state.sketches.size(); ++i)
    {
        addHeader ((int) i, doc.state.sketches[i]->id);
        const size_t first = rows.size();
        addRows (*doc.state.sketches[i], 0, {});
        for (size_t r = first; r < rows.size(); ++r)
            rows[r].tree = (int) i;
    }

    {
        Row zone;
        zone.type = Row::Type::NewSketch;
        zone.id = kNewSketchId;
        zone.title = "+  New sketch";
        rows.push_back (zone);
    }

    // Layout
    const auto tf = titleFont();
    const auto sf = subtitleFont();
    const auto lf = labelFont();
    const auto cf = chipFont();
    const int rh = rowHeight();
    const int indent = juce::jmin (28, theme::scaled (20));
    const int toggleSz = theme::scaled (14);
    const int chipPad = theme::scaled (16);

    int y = 6;
    for (auto& r : rows)
    {
        if (r.type != Row::Type::Node)
        {
            if (r.type == Row::Type::Header && &r != &rows.front())
                y += 10; // a little air between sections
            r.bounds = { 6, y, availableWidth - 12, rh - 4 };
            y += rh;
            continue;
        }

        r.bounds = { 6, y, availableWidth - 12, rh - 4 };
        int x = r.bounds.getX() + 8 + r.depth * indent;

        r.toggleBounds = r.expandable ? juce::Rectangle<int> (x, r.bounds.getCentreY() - toggleSz / 2, toggleSz, toggleSz) : juce::Rectangle<int>();
        x += toggleSz + 4;

        if (r.slotLabel.isNotEmpty())
            x += textWidth (lf, r.slotLabel + ":") + 6;

        int titleW = textWidth (tf, r.title);
        if (r.subtitle.isNotEmpty())
            titleW += 6 + textWidth (sf, r.subtitle);
        r.titleBounds = { x, r.bounds.getY(), titleW + 4, r.bounds.getHeight() };
        x = r.titleBounds.getRight() + 12;

        for (auto& c : r.chips)
        {
            if (c.slotLabel.isNotEmpty())
                x += textWidth (lf, c.slotLabel + ":") + 4;

            const int w = c.curve ? theme::scaled (56) : textWidth (cf, c.text) + chipPad;
            c.bounds = { x, r.bounds.getY() + 3, w, r.bounds.getHeight() - 6 };
            x = c.bounds.getRight() + 10;
        }

        y += rh;
    }

    setSize (availableWidth, juce::jmax (y + 40, minimumHeight));
    repaint();
}

void TreeEditor::addHeader (int tree, uint64_t rootId)
{
    Row h;
    h.type = Row::Type::Header;
    h.tree = tree;
    h.id = rootId;
    h.title = tree < 0 ? "FORMULA" : "SKETCH " + juce::String (tree + 1);
    h.subtitle = tree < 0 ? "output" : "muted";
    rows.push_back (h);
}

const TreeEditor::Row* TreeEditor::rowAt (juce::Point<int> p) const
{
    for (auto& r : rows)
        if (r.bounds.contains (p))
            return &r;
    return nullptr;
}

void TreeEditor::addRows (const Node& node, int depth, const juce::String& slotLabel)
{
    const auto& lib = Library::instance();

    Row r;
    r.id = node.id;
    r.depth = depth;
    r.slotLabel = slotLabel;
    r.colour = theme::forNode (node);
    r.bypassed = node.bypassed;
    r.empty = node.kind == NodeKind::Empty;
    r.collapsed = node.collapsed;

    switch (node.kind)
    {
        case NodeKind::Number:   r.title = toJuce (formatNumber (node.number)); r.subtitle = "number"; break;
        case NodeKind::Variable: r.title = toJuce (node.name); r.subtitle = lib.variable (node.name) != nullptr && lib.variable (node.name)->isConstant ? "constant" : "variable"; break;
        case NodeKind::Param:
        {
            r.title = toJuce (node.name);
            const int slot = proc.document().slotIndex (node.name);
            r.subtitle = slot >= 0 ? "= " + toJuce (formatNumber (std::round (proc.parameterValue (slot) * 1000.0) / 1000.0)) : "(no free slot: 0)";
            break;
        }
        case NodeKind::Empty:    r.title = "empty"; r.subtitle = "drop something here"; break;
        case NodeKind::Operator:
        {
            const auto* def = lib.operatorFor (node);
            r.title = def != nullptr ? toJuce (def->display) : toJuce (node.name);
            r.subtitle = def != nullptr ? toJuce (def->label) : juce::String();
            break;
        }
        case NodeKind::Call:
        {
            const auto* def = lib.function (node.name);
            r.title = toJuce (node.name);
            r.block = def != nullptr && def->isBlock();
            r.subtitle = def != nullptr ? juce::String (r.block ? "block" : "") : "unknown";
            break;
        }
    }

    if (node.bypassed)
        r.subtitle = "bypassed";

    bool inlineChildren = ! node.children.empty() && ! node.bypassed && node.children.size() <= 3;
    for (auto& c : node.children)
        if (c == nullptr || ! c->isLeaf())
            inlineChildren = false;

    if (inlineChildren)
    {
        for (size_t i = 0; i < node.children.size(); ++i)
        {
            const auto& child = *node.children[i];
            const auto* spec = lib.argSpecFor (node, i);

            Chip c;
            c.id = child.id;
            c.slotLabel = node.kind == NodeKind::Call && spec != nullptr ? toJuce (spec->name) : juce::String();
            c.text = chipText (child, spec);
            c.colour = theme::forNode (child);
            c.empty = child.kind == NodeKind::Empty;
            c.curve = child.isCurve();
            r.chips.push_back (c);
        }
    }

    r.expandable = ! node.children.empty() && ! inlineChildren;

    // A collapsed node summarises its arguments: each one's top node, as a chip.
    if (r.expandable && node.collapsed)
    {
        for (size_t i = 0; i < node.children.size(); ++i)
        {
            if (node.children[i] == nullptr)
                continue;

            const auto& child = *node.children[i];
            const auto* spec = lib.argSpecFor (node, i);

            Chip c;
            c.id = child.id;
            c.slotLabel = node.kind == NodeKind::Call && spec != nullptr ? toJuce (spec->name) : juce::String();
            c.text = child.isLeaf() ? chipText (child, spec) : headText (child);
            c.colour = theme::forNode (child);
            c.empty = child.kind == NodeKind::Empty;
            c.curve = child.isCurve();
            r.chips.push_back (c);
        }
    }

    rows.push_back (r);
    order.push_back (r.id);
    for (auto& c : rows.back().chips)
        order.push_back (c.id);

    if (r.expandable && ! node.collapsed)
    {
        for (size_t i = 0; i < node.children.size(); ++i)
        {
            const auto* spec = lib.argSpecFor (node, i);
            const juce::String label = node.kind == NodeKind::Call && spec != nullptr ? toJuce (spec->name) : juce::String();
            const auto& child = *node.children[i];

            if (child.kind == NodeKind::Empty)
            {
                // Empty slots show the default they fall back to.
                Row er;
                er.id = child.id;
                er.depth = depth + 1;
                er.slotLabel = label;
                er.colour = theme::forNode (child);
                er.empty = true;
                er.title = "empty";
                er.subtitle = spec != nullptr ? "uses " + toJuce (spec->defaultExpr) : juce::String ("uses 0");
                rows.push_back (er);
                order.push_back (er.id);
                continue;
            }

            addRows (child, depth + 1, label);
        }
    }
}

uint64_t TreeEditor::idAt (juce::Point<int> p, bool* onToggle) const
{
    if (onToggle != nullptr)
        *onToggle = false;

    for (auto& r : rows)
    {
        if (! r.bounds.contains (p))
            continue;

        if (r.type != Row::Type::Node)
            return r.id;

        if (r.expandable && r.toggleBounds.expanded (4).contains (p))
        {
            if (onToggle != nullptr)
                *onToggle = true;
            return r.id;
        }

        for (auto& c : r.chips)
            if (c.bounds.expanded (3, 0).contains (p))
                return c.id;

        return r.id;
    }

    return 0;
}

juce::Rectangle<int> TreeEditor::boundsFor (uint64_t id) const
{
    for (auto& r : rows)
    {
        if (r.id == id && r.type == Row::Type::Node)
            return r.bounds;

        for (auto& c : r.chips)
            if (c.id == id)
                return c.bounds;
    }

    return {};
}

void TreeEditor::setNewSketchSelected (bool on)
{
    if (on)
        lastSelection = proc.document().state.selectedId; // so only a change from here on ends it

    newSketchSelected = on;
    repaint();
}

void TreeEditor::scrollToSelection()
{
    auto* viewport = findParentComponentOfClass<juce::Viewport>();
    const auto b = boundsFor (proc.document().state.selectedId);
    if (viewport == nullptr || b.isEmpty())
        return;

    const auto view = viewport->getViewArea();
    if (b.getY() < view.getY())
        viewport->setViewPosition (view.getX(), juce::jmax (0, b.getY() - 10));
    else if (b.getBottom() > view.getBottom())
        viewport->setViewPosition (view.getX(), b.getBottom() - view.getHeight() + 10);
}

//==============================================================================
void TreeEditor::paint (juce::Graphics& g)
{
    g.fillAll (theme::background);

    const auto& doc = proc.document();
    const auto selected = newSketchSelected ? (uint64_t) 0 : doc.state.selectedId;
    const auto result = proc.latestRender();
    const int frame = result != nullptr ? result->frameIndex (currentFrame (proc)) : 0;

    for (auto& r : rows)
    {
        if (r.type == Row::Type::Header)
        {
            const bool drop = r.id == dropTargetId;
            auto area = r.bounds.reduced (2, 0);
            if (drop)
            {
                g.setColour (theme::accent.withAlpha (0.18f));
                theme::fillBox (g, area.toFloat(), 4.0f);
            }
            g.setColour (r.tree < 0 ? theme::accent : theme::accentBlue);
            g.setFont (theme::font (13.0f, true));
            const int tw = textWidth (theme::font (13.0f, true), r.title);
            g.drawText (r.title, area.removeFromLeft (tw + 12).withTrimmedLeft (6), juce::Justification::centredLeft, false);
            g.setColour (theme::textFaint);
            g.setFont (theme::font (12.5f));
            g.drawText (r.subtitle, area, juce::Justification::centredLeft, true);
            g.setColour (theme::outline);
            g.drawHorizontalLine (r.bounds.getBottom(), (float) r.bounds.getX(), (float) r.bounds.getRight());
            continue;
        }

        if (r.type == Row::Type::NewSketch)
        {
            const bool drop = r.id == dropTargetId;
            const auto rect = r.bounds.toFloat().reduced (2.0f, 1.0f);
            if (drop)
            {
                g.setColour (theme::accentBlue.withAlpha (0.15f));
                theme::fillBox (g, rect, 5.0f);
            }
            const float dashes[] = { 5.0f, 4.0f };
            juce::Path outlinePath;
            outlinePath = theme::boxPath (rect, 5.0f);
            juce::Path dashed;
            juce::PathStrokeType (1.0f).createDashedStroke (dashed, outlinePath, dashes, 2);
            g.setColour (drop ? theme::accentBlue : theme::outline.brighter (0.3f));
            g.fillPath (dashed);
            if (newSketchSelected)
            {
                g.setColour (theme::selection);
                theme::strokeBox (g, rect.reduced (0.5f), 5.0f, 1.5f);
            }
            g.setColour (drop ? theme::accentBlue : newSketchSelected ? theme::text : theme::textFaint);
            g.setFont (theme::font (13.5f));
            g.drawText (r.title, r.bounds, juce::Justification::centred, true);
            continue;
        }

        // Indent guides
        const int indent = juce::jmin (28, theme::scaled (20));
        g.setColour (theme::outline.withAlpha (0.6f));
        for (int d = 0; d < r.depth; ++d)
        {
            const int x = r.bounds.getX() + 8 + d * indent + 7;
            g.drawVerticalLine (x, (float) r.bounds.getY() - 4.0f, (float) r.bounds.getBottom() + 4.0f);
        }

        const bool isSelected = r.id == selected && r.type == Row::Type::Node;
        const bool isHover = r.id == hoverId;
        const bool isDrop = r.id == dropTargetId;
        const float alpha = r.bypassed ? 0.45f : 1.0f;

        auto rowRect = r.bounds.toFloat().withLeft ((float) (r.bounds.getX() + 4 + r.depth * indent));
        g.setColour (isSelected ? theme::panelRaised.brighter (0.12f) : (isHover ? theme::panelRaised.brighter (0.05f) : theme::panelRaised));
        theme::fillBox (g, rowRect, 5.0f);

        g.setColour (r.colour.withAlpha (0.9f * alpha));
        theme::fillBox (g, rowRect.withWidth (3.0f), 1.5f);

        if (r.empty)
        {
            g.setColour (theme::textFaint);
            const float dashes[] = { 4.0f, 3.0f };
            juce::Path outlinePath;
            outlinePath = theme::boxPath (rowRect.reduced (0.5f), 5.0f);
            juce::Path dashed;
            juce::PathStrokeType (1.0f).createDashedStroke (dashed, outlinePath, dashes, 2);
            g.fillPath (dashed);
        }

        if (isSelected)
        {
            g.setColour (theme::selection);
            theme::strokeBox (g, rowRect.reduced (0.5f), 5.0f, 1.5f);
        }

        if (isDrop)
        {
            g.setColour (theme::accent);
            theme::strokeBox (g, rowRect.reduced (0.5f), 5.0f, 2.0f);
        }

        if (r.expandable)
        {
            juce::Path arrow;
            const auto tb = r.toggleBounds.toFloat().reduced (3.0f);
            if (r.collapsed)
                arrow.addTriangle (tb.getX(), tb.getY(), tb.getRight(), tb.getCentreY(), tb.getX(), tb.getBottom());
            else
                arrow.addTriangle (tb.getX(), tb.getY() + 1.0f, tb.getRight(), tb.getY() + 1.0f, tb.getCentreX(), tb.getBottom());
            g.setColour (theme::textDim);
            g.fillPath (arrow);
        }

        // Slot label, title, subtitle
        int x = r.titleBounds.getX();
        if (r.slotLabel.isNotEmpty())
        {
            const auto label = r.slotLabel + ":";
            const int w = textWidth (labelFont(), label);
            g.setColour (theme::textDim.withAlpha (alpha));
            g.setFont (labelFont());
            g.drawText (label, x - w - 6, r.bounds.getY(), w + 2, r.bounds.getHeight(), juce::Justification::centredLeft, false);
        }

        g.setFont (titleFont());
        g.setColour ((r.empty ? theme::textFaint : r.colour.brighter (0.2f)).withAlpha (alpha));
        const int tw = textWidth (titleFont(), r.title);
        g.drawText (r.title, x, r.bounds.getY(), tw + 2, r.bounds.getHeight(), juce::Justification::centredLeft, false);

        if (r.subtitle.isNotEmpty())
        {
            g.setFont (subtitleFont());
            g.setColour (r.bypassed ? theme::warning : theme::textFaint);
            g.drawText (r.subtitle, x + tw + 6, r.bounds.getY(), textWidth (subtitleFont(), r.subtitle) + 4, r.bounds.getHeight(),
                        juce::Justification::centredLeft, false);
        }

        // A curve node: a small picture of its curve across the wavetable.
        if (auto* node = doc.findAnywhere (r.id); node != nullptr && node->isCurve())
        {
            const int left = x + textWidth (titleFont(), r.title) + 6 + textWidth (subtitleFont(), r.subtitle) + 12;
            const auto box = juce::Rectangle<float> ((float) left, (float) r.bounds.getY() + 5.0f, 90.0f, (float) r.bounds.getHeight() - 10.0f);
            if (box.getRight() < (float) r.bounds.getRight() - 4.0f)
            {
                g.setColour (theme::background);
                theme::fillBox (g, box, 3.0f);
                drawCurvePicture (g, box, node->curve, r.colour.withAlpha (0.9f * alpha));
            }
        }

        // Inline chips
        for (auto& c : r.chips)
        {
            if (c.slotLabel.isNotEmpty())
            {
                const auto label = c.slotLabel + ":";
                const int w = textWidth (labelFont(), label);
                g.setFont (labelFont());
                g.setColour (theme::textDim);
                g.drawText (label, c.bounds.getX() - w - 4, r.bounds.getY(), w + 2, r.bounds.getHeight(), juce::Justification::centredLeft, false);
            }

            const auto cr = c.bounds.toFloat();
            g.setColour (c.empty ? theme::background : c.colour.withAlpha (0.14f));
            theme::fillBox (g, cr, 4.0f);

            if (c.empty)
            {
                const float dashes[] = { 3.0f, 2.0f };
                juce::Path outlinePath;
                outlinePath = theme::boxPath (cr.reduced (0.5f), 4.0f);
                juce::Path dashed;
                juce::PathStrokeType (1.0f).createDashedStroke (dashed, outlinePath, dashes, 2);
                g.setColour (theme::textFaint);
                g.fillPath (dashed);
            }
            else
            {
                g.setColour (c.colour.withAlpha (0.55f));
                theme::strokeBox (g, cr.reduced (0.5f), 4.0f, 1.0f);
            }

            if (c.id == selected)
            {
                g.setColour (theme::selection);
                theme::strokeBox (g, cr.reduced (0.5f), 4.0f, 2.0f);
            }

            if (c.id == dropTargetId)
            {
                g.setColour (theme::accent);
                theme::strokeBox (g, cr.reduced (0.5f), 4.0f, 2.0f);
            }

            // A curve chip shows the curve itself, as a curve's own row does.
            if (auto* node = c.curve ? doc.findAnywhere (c.id) : nullptr; node != nullptr && node->isCurve())
            {
                drawCurvePicture (g, cr.reduced (3.0f, 2.0f), node->curve, c.colour.brighter (0.3f));
                continue;
            }

            g.setFont (chipFont());
            g.setColour (c.empty ? theme::textFaint : c.colour.brighter (0.3f));
            g.drawText (c.text, c.bounds, juce::Justification::centred, false);
        }

        // Per-node waveform thumbnail (optional)
        if (showThumbnails && result != nullptr)
        {
            auto it = result->thumbnails.find (r.id);
            if (it != result->thumbnails.end() && it->second.size() >= (size_t) result->numFrames * kThumbSize)
            {
                const float* data = it->second.data() + (size_t) frame * kThumbSize;
                float peak = 1.0e-6f;
                for (int i = 0; i < kThumbSize; ++i)
                    peak = juce::jmax (peak, std::abs (data[i]));

                const auto box = juce::Rectangle<float> ((float) r.bounds.getRight() - 96.0f, (float) r.bounds.getY() + 3.0f,
                                                         88.0f, (float) r.bounds.getHeight() - 6.0f);
                g.setColour (theme::background);
                theme::fillBox (g, box, 3.0f);
                theme::drawWave (g, box.reduced (3.0f, 2.0f), data, kThumbSize, peak, r.colour.withAlpha (0.9f * alpha), 1.2f);
            }
        }
    }

    if (dropTargetId != 0 && dropHint.isNotEmpty())
    {
        g.setFont (theme::font (12.0f, true));
        const int w = textWidth (theme::font (12.0f, true), dropHint) + theme::scaled (16);
        const int h = theme::scaled (20);
        auto bubble = juce::Rectangle<int> (dropPos.x + 14, dropPos.y - h - 6, w, h);
        bubble = bubble.constrainedWithin (getLocalBounds());
        g.setColour (theme::accent);
        theme::fillBox (g, bubble.toFloat(), 4.0f);
        g.setColour (theme::background);
        g.drawText (dropHint, bubble, juce::Justification::centred, false);
    }

    if (rows.size() == 2 && rows[0].empty)
    {
        g.setColour (theme::textFaint);
        g.setFont (theme::font (14.0f));
        const int topY = rows.back().bounds.getBottom() + 10;
        g.drawText ("Empty", getLocalBounds().withTrimmedTop (topY).withHeight (theme::scaled (30)),
                    juce::Justification::centred);
    }
}

//==============================================================================
void TreeEditor::mouseDown (const juce::MouseEvent& e)
{
    if (inlineEditor != nullptr)
        commitInlineEdit();

    grabKeyboardFocus();

    bool onToggle = false;
    const auto id = idAt (e.getPosition(), &onToggle);
    dragStarted = false;
    mouseDownId = 0;
    numberDownId = 0;

    // "New sketch", and the blank area under it.
    if (id == kNewSketchId || (id == 0 && ! rows.empty() && e.getPosition().y >= rows.back().bounds.getY()))
    {
        setNewSketchSelected (true);
        if (e.mods.isPopupMenu())
            showNewSketchMenu();
        return;
    }

    if (id == 0)
        return;

    if (onToggle)
    {
        proc.toggleCollapsed (id);
        return;
    }

    mouseDownId = id;

    if (e.mods.isPopupMenu())
    {
        setNewSketchSelected (false);
        proc.select (id);
        mouseDownId = 0;
        showContextMenu (id);
        return;
    }

    if (numberValueAt (e.getPosition()) == id)
    {
        // Pressing or dragging a constant leaves the selection as it is, so the views keep
        // showing what was active. A plain click selects the constant on release.
        numberDownId = id;
        return;
    }

    setNewSketchSelected (false);
    proc.select (id);
}

uint64_t TreeEditor::numberValueAt (juce::Point<int> p) const
{
    // Numbers, and empty slots whose default is a number.
    const auto isNumber = [this] (uint64_t id) { return proc.draggableNumber (id).has_value(); };

    for (auto& r : rows)
    {
        if (r.type != Row::Type::Node || ! r.bounds.contains (p))
            continue;

        for (auto& c : r.chips)
            if (c.bounds.expanded (3, 0).contains (p))
                return isNumber (c.id) ? c.id : 0;

        return r.titleBounds.contains (p) && isNumber (r.id) ? r.id : 0;
    }

    return 0;
}

void TreeEditor::updateNumberDrag (const juce::MouseEvent& e)
{
    const int y = e.getPosition().y;
    const bool fine = e.mods.isShiftDown();

    // Pressing or letting go of Shift mid-drag carries on from the current value.
    if (fine != numberDragFine)
    {
        if (auto* n = proc.document().findAnywhere (numberDownId))
            numberDragAnchor = n->number;
        numberDragAnchorY = y;
        numberDragFine = fine;
    }

    const int up = numberDragAnchorY - y;
    double value = fine ? numberDragAnchor + up * 0.01
                        : numberDragAnchor + (double) (up / kPixelsPerStep);
    value = std::round (value * 1.0e9) / 1.0e9; // keep 0.1 + 0.01 steps from showing float noise
    proc.updateNumberDrag (value);
}

void TreeEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (numberDragging)
    {
        updateNumberDrag (e);
        return;
    }

    // On a number, an up-or-down drag changes it; a sideways one moves it like any node.
    if (numberDownId != 0 && ! dragStarted)
    {
        const auto d = e.getOffsetFromDragStart();
        if (std::abs (d.y) >= 3 && std::abs (d.y) >= std::abs (d.x))
        {
            if (const auto start = proc.draggableNumber (numberDownId))
            {
                numberDragging = true;
                numberDragFine = e.mods.isShiftDown();
                numberDragAnchor = *start;
                numberDragAnchorY = e.getMouseDownY();
                e.source.enableUnboundedMouseMovement (true);
                proc.beginNumberDrag (numberDownId);
                updateNumberDrag (e);
                return;
            }
        }
    }

    if (mouseDownId == 0 || dragStarted || e.getDistanceFromDragStart() < 6)
        return;

    if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this))
    {
        dragStarted = true;
        auto b = boundsFor (mouseDownId);
        b = b.withWidth (juce::jmin (b.getWidth(), 360));
        auto image = createComponentSnapshot (b, true);
        container->startDragging (encodeNodeDrag (mouseDownId), this, juce::ScaledImage (image));
    }
}

void TreeEditor::mouseUp (const juce::MouseEvent& e)
{
    const bool plainNumberClick = numberDownId != 0 && ! numberDragging && ! dragStarted;
    const auto clickedNumber = numberDownId;

    if (numberDragging)
    {
        numberDragging = false;
        e.source.enableUnboundedMouseMovement (false);
        proc.endNumberDrag();
    }

    if (plainNumberClick)
    {
        setNewSketchSelected (false);
        proc.select (clickedNumber);
    }

    numberDownId = 0;
    mouseDownId = 0;
    dragStarted = false;
}

void TreeEditor::mouseDoubleClick (const juce::MouseEvent& e)
{
    bool onToggle = false;
    const auto id = idAt (e.getPosition(), &onToggle);
    if (id == 0 || id == kNewSketchId || onToggle)
        return;

    // A curve is drawn, not typed: show it in the Layers view.
    if (auto* n = proc.document().findAnywhere (id); n != nullptr && n->isCurve() && onShowLayers)
    {
        proc.select (id);
        onShowLayers();
        return;
    }

    startInlineEdit (id);
}

void TreeEditor::mouseMove (const juce::MouseEvent& e)
{
    const auto id = idAt (e.getPosition());
    if (id != hoverId)
    {
        hoverId = id;
        repaint();
    }

    setMouseCursor (numberValueAt (e.getPosition()) != 0 ? juce::MouseCursor::UpDownResizeCursor
                                                         : juce::MouseCursor::NormalCursor);
}

void TreeEditor::mouseExit (const juce::MouseEvent&)
{
    hoverId = 0;
    repaint();
}

juce::String TreeEditor::getTooltip()
{
    if (auto* row = rowAt (getMouseXYRelative()))
    {
        if (row->type == Row::Type::NewSketch)
            return "Drop or paste to start a sketch";
        if (row->type == Row::Type::Header)
            return row->tree < 0 ? "Formula" : "Sketch (muted). Drag onto the formula to combine.";
    }

    const auto id = idAt (getMouseXYRelative());
    if (id == 0)
        return {};

    auto* n = proc.document().findAnywhere (id);
    if (n == nullptr)
        return {};

    const auto& lib = Library::instance();
    juce::String tip = toJuce (lib.describe (*n));

    if (n->kind == NodeKind::Empty)
    {
        size_t index = 0;
        if (auto* parent = proc.document().parentAnywhere (id, &index))
            if (auto* spec = lib.argSpecFor (*parent, index))
                tip << "\nDefault: " << toJuce (spec->defaultExpr);
    }

    if (n->kind == NodeKind::Call)
        if (auto* f = lib.function (n->name); f != nullptr && f->isBlock())
            tip << "\n\n" << toJuce (f->body);

    return tip;
}

//==============================================================================
void TreeEditor::moveSelection (int delta)
{
    const auto sel = proc.document().state.selectedId;
    auto it = std::find (order.begin(), order.end(), sel);
    int index = it != order.end() ? (int) (it - order.begin()) : 0;
    index = juce::jlimit (0, (int) order.size() - 1, index + delta);
    if (! order.empty())
        proc.select (order[(size_t) index]);
}

bool TreeEditor::keyPressed (const juce::KeyPress& key)
{
    if (inlineEditor != nullptr)
        return false;

    const auto& doc = proc.document();
    const auto sel = doc.state.selectedId;
    const auto mods = key.getModifiers();
    const int code = key.getKeyCode();

    // With "New sketch" selected, keys that act on a node have none to act on.
    if (newSketchSelected)
    {
        if (mods.isCommandDown() && code == 'V')
        {
            pasteOverSelection();
            return true;
        }

        if (code == juce::KeyPress::upKey && ! order.empty()) // back up into the tree
        {
            setNewSketchSelected (false);
            proc.select (order.back());
            scrollToSelection();
        }

        return code == juce::KeyPress::upKey || code == juce::KeyPress::downKey
            || code == juce::KeyPress::deleteKey || code == juce::KeyPress::backspaceKey;
    }

    if (code == juce::KeyPress::upKey)   { moveSelection (-1); return true; }
    if (code == juce::KeyPress::downKey) { moveSelection (1); return true; }

    if (code == juce::KeyPress::leftKey)
    {
        auto* n = doc.findAnywhere (sel);
        const bool expandableRow = std::any_of (rows.begin(), rows.end(), [sel] (const Row& r) { return r.id == sel && r.expandable; });
        if (n != nullptr && expandableRow && ! n->collapsed)
            proc.toggleCollapsed (sel);
        else if (auto* parent = doc.parentAnywhere (sel))
            proc.select (parent->id);
        return true;
    }

    if (code == juce::KeyPress::rightKey)
    {
        if (auto* n = doc.findAnywhere (sel))
        {
            if (n->collapsed)
                proc.toggleCollapsed (sel);
            else if (! n->children.empty())
                proc.select (n->children.front()->id);
        }
        return true;
    }

    if (code == juce::KeyPress::deleteKey || code == juce::KeyPress::backspaceKey)
    {
        proc.editTree (sel, [sel] (NodePtr& root) { return deleteNode (root, sel); });
        return true;
    }

    if (code == juce::KeyPress::returnKey || code == juce::KeyPress::F2Key)
    {
        startInlineEdit (sel);
        return true;
    }

    if (mods.isCommandDown())
    {
        switch (code)
        {
            case 'B': proc.editTree (sel, [sel] (NodePtr& root) { return toggleBypass (root, sel); }); return true;
            case 'C': copySelection(); return true;
            case 'V': pasteOverSelection(); return true;
            case 'X':
                copySelection();
                proc.editTree (sel, [sel] (NodePtr& root) { return deleteNode (root, sel); });
                return true;
            case 'E': proc.openBox (sel); return true;
            default: break;
        }
        return false;
    }

    // Typing starts the quick-insert box (e.g. type "fold" + Enter to wrap the selection in fold).
    const auto ch = key.getTextCharacter();
    if (ch > 32 && ch != 127 && ! mods.isAltDown() && onTypeToInsert) // space is left for the editor (drone in standalone) or host
    {
        onTypeToInsert (ch);
        return true;
    }

    return false;
}

void TreeEditor::copySelection()
{
    // The node itself is kept too, so its drawings (drawn harmonics, curves) paste with it.
    if (auto* n = proc.document().selectedNode())
    {
        const auto text = toJuce (copyNodeToClipboard (*n));
        juce::SystemClipboard::copyTextToClipboard (text);
        proc.setStatus ("Copied " + text);
    }
}

void TreeEditor::pasteOverSelection()
{
    std::string error;
    auto node = nodeFromClipboard (toStd (juce::SystemClipboard::getTextFromClipboard()), error);

    if (node == nullptr)
    {
        proc.setStatus ("Paste failed: " + toJuce (error));
        return;
    }

    if (newSketchSelected)
        proc.newSketch (node, "Pasted into a new sketch"); // which selects it
    else
        proc.applyItem (0, InsertItem::fromSnippet (node), false);
}

void TreeEditor::showNewSketchMenu()
{
    juce::PopupMenu m;
    m.addItem (1, "Paste   (Ctrl+V)");

    juce::Component::SafePointer<TreeEditor> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options(), [safe] (int result)
    {
        if (safe != nullptr && result == 1)
            safe->pasteOverSelection();
    });
}

//==============================================================================
void TreeEditor::startInlineEdit (uint64_t id)
{
    auto* n = proc.document().findAnywhere (id);
    if (n == nullptr)
        return;

    cancelInlineEdit();

    juce::Rectangle<int> b;
    for (auto& r : rows)
    {
        if (r.id == id && r.type == Row::Type::Node)
            b = r.titleBounds.withY (r.bounds.getY()).withHeight (r.bounds.getHeight());
        for (auto& c : r.chips)
            if (c.id == id)
                b = c.bounds;
    }

    if (b.isEmpty())
        return;

    editingId = id;
    inlineEditor = std::make_unique<juce::TextEditor>();
    inlineEditor->setFont (theme::mono (14.0f));
    inlineEditor->setText (n->kind == NodeKind::Empty ? juce::String() : toJuce (toText (*n)), false);
    inlineEditor->setTextToShowWhenEmpty ("type a number or formula", theme::textFaint);
    inlineEditor->onReturnKey = [this] { commitInlineEdit(); };
    inlineEditor->onEscapeKey = [this] { cancelInlineEdit(); };
    inlineEditor->onFocusLost = [this] { commitInlineEdit(); };
    addAndMakeVisible (*inlineEditor);
    inlineAutocomplete = std::make_unique<FormulaAutocomplete> (*inlineEditor, proc);
    inlineEditor->setBounds (b.withWidth (juce::jmax (b.getWidth() + 40, theme::scaled (220))).constrainedWithin (getLocalBounds()));
    inlineEditor->grabKeyboardFocus();
    inlineEditor->selectAll();
}

void TreeEditor::commitInlineEdit()
{
    if (inlineEditor == nullptr)
        return;

    const auto text = inlineEditor->getText().trim();
    const auto id = editingId;
    auto* n = proc.document().findAnywhere (id);

    if (n == nullptr || text.isEmpty() || text == toJuce (toText (*n)))
    {
        cancelInlineEdit();
        return;
    }

    auto parsed = parseFormula (toStd (text));
    if (! parsed.ok())
    {
        proc.setStatus ("Can't use that: " + toJuce (parsed.error));
        inlineEditor->setColour (juce::TextEditor::outlineColourId, theme::danger);
        inlineEditor->setColour (juce::TextEditor::focusedOutlineColourId, theme::danger);
        if (! inlineEditor->hasKeyboardFocus (false))
            cancelInlineEdit();
        return;
    }

    cancelInlineEdit();
    proc.editTree (id, [id, t = toStd (text)] (NodePtr& root) { return replaceWithExpression (root, id, t); });
    grabKeyboardFocus();
}

void TreeEditor::cancelInlineEdit()
{
    if (inlineEditor == nullptr)
        return;

    // The editor may be calling us from one of its own callbacks, so delete it asynchronously.
    inlineAutocomplete.reset();
    auto* raw = inlineEditor.release();
    raw->onFocusLost = nullptr;
    raw->onReturnKey = nullptr;
    raw->onEscapeKey = nullptr;
    removeChildComponent (raw);
    editingId = 0;
    juce::MessageManager::callAsync ([raw] { delete raw; });
}

//==============================================================================
void TreeEditor::showContextMenu (uint64_t id)
{
    auto* n = proc.document().findAnywhere (id);
    if (n == nullptr)
        return;

    const int tree = proc.document().treeIndexOf (id);
    const bool sketchRoot = tree >= 0 && proc.document().state.sketches[(size_t) tree]->id == id;

    const auto& lib = Library::instance();
    const auto* f = n->kind == NodeKind::Call ? lib.function (n->name) : nullptr;
    const bool isBlock = f != nullptr && f->isBlock();
    const bool expandableRow = std::any_of (rows.begin(), rows.end(), [id] (const Row& r) { return r.id == id && r.expandable; });
    const auto& doc = proc.document();

    juce::PopupMenu m;
    m.addItem (1, "Edit as text   (Enter)");
    if (n->canBypass())
        m.addItem (2, n->bypassed ? "Turn back on   (Ctrl+B)" : "Bypass   (Ctrl+B)");
    if (! n->children.empty())
        m.addItem (3, "Unwrap");
    if (isBlock)
        m.addItem (4, "Open block   (Ctrl+E)");
    if (n->kind == NodeKind::Number)
        m.addItem (5, "Make parameter");
    if (proc.automatableValue (id).has_value())
        m.addItem (20, "Automate");
    m.addSeparator();
    m.addItem (6, "Copy formula   (Ctrl+C)");
    m.addItem (7, "Paste over   (Ctrl+V)");
    m.addItem (8, "Save as block...");
    m.addItem (13, "Copy to new sketch");
    m.addItem (18, "Add layer");
    if (n->isCurve())
    {
        m.addItem (19, "Edit curve");
        if (! isLayerStrength (*n, doc.parentAnywhere (id)))
            m.addItem (21, "Remove automation");
    }
    m.addItem (9, "Mutate...   (Ctrl+M)");
    m.addItem (10, "Hear selection", true, doc.hearSelection);
    if (expandableRow)
        m.addItem (11, n->collapsed ? "Expand" : "Collapse");
    if (sketchRoot)
    {
        m.addSeparator();
        m.addSectionHeader ("Sketch " + juce::String (tree + 1));
        m.addItem (14, "Morph formula to sketch");
        m.addItem (15, "Blend formula with sketch");
        m.addItem (16, "Swap with formula");
        m.addItem (17, "Delete sketch");
    }
    m.addSeparator();
    m.addItem (12, "Delete   (Del)");

    juce::Component::SafePointer<TreeEditor> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options(), [safe, id] (int result)
    {
        if (safe == nullptr || result == 0)
            return;

        auto& self = *safe;
        auto& proc = self.proc;

        switch (result)
        {
            case 1:  self.startInlineEdit (id); break;
            case 2:  proc.editTree (id, [id] (NodePtr& root) { return toggleBypass (root, id); }); break;
            case 3:  proc.editTree (id, [id] (NodePtr& root) { return unwrapNode (root, id); }); break;
            case 4:  proc.openBox (id); break;
            case 5:  proc.makeParameter (id); break;
            case 6:  self.copySelection(); break;
            case 7:  self.pasteOverSelection(); break;
            case 8:
                TextPrompt::show (self, self.boundsFor (id), "Save as block", { "Name" }, { "myblock" },
                                  [&proc] (const juce::StringArray& v) { proc.saveSelectionAsBlock (v[0]); });
                break;
            case 9:  if (self.onMutate) self.onMutate(); break;
            case 10: proc.setHearSelection (! proc.document().hearSelection); break;
            case 11: proc.toggleCollapsed (id); break;
            case 12: proc.editTree (id, [id] (NodePtr& root) { return deleteNode (root, id); }); break;
            case 13: proc.copyToNewSketch (id); break;
            case 14: proc.dropNodeOnto (id, proc.document().state.root->id, NodeDropAction::Morph); break;
            case 15: proc.dropNodeOnto (id, proc.document().state.root->id, NodeDropAction::Blend); break;
            case 16: proc.useSketchAsOutput (proc.document().treeIndexOf (id)); break;
            case 17: proc.deleteSketch (proc.document().treeIndexOf (id)); break;
            case 18: if (self.onAddLayerTo) self.onAddLayerTo (id); break;
            case 19: proc.select (id); if (self.onShowLayers) self.onShowLayers(); break;
            case 20: proc.automate (id); if (self.onShowLayers) self.onShowLayers(); break;
            case 21: proc.removeAutomation (id); break;
            default: break;
        }
    });
}

//==============================================================================
bool TreeEditor::isInterestedInDragSource (const SourceDetails& d)
{
    return parseNodeDrag (d.description) != 0 || decodeItem (d.description).has_value();
}

juce::String TreeEditor::describeDrop (const SourceDetails& d, uint64_t target) const
{
    const auto mods = juce::ModifierKeys::getCurrentModifiersRealtime();
    const auto& doc = proc.document();

    if (target == kNewSketchId)
        return parseNodeDrag (d.description) != 0 ? "Copy into a new sketch" : "Start a new sketch";

    if (auto src = parseNodeDrag (d.description))
    {
        if (src == target)
            return {};

        auto* tgt = doc.findAnywhere (target);
        if (tgt == nullptr)
            return {};

        if (mods.isCommandDown())
            return "Copy here";

        if (tgt->kind == NodeKind::Empty)
            return canDropNode (doc, src, target, NodeDropAction::Swap) ? "Move here" : "Can't move into own branch";

        return "Drop for options";
    }

    if (auto item = decodeItem (d.description))
        if (auto* root = doc.treeRootFor (target))
            return toJuce (describeInsert (*root, target, *item, mods.isAltDown()));

    return {};
}

void TreeEditor::showNodeDropMenu (uint64_t source, uint64_t target)
{
    const auto& doc = proc.document();
    auto* src = doc.findAnywhere (source);
    auto* tgt = doc.findAnywhere (target);
    if (src == nullptr || tgt == nullptr)
        return;

    auto label = [] (const Node& n)
    {
        auto t = toJuce (toText (n));
        return t.length() > 24 ? t.substring (0, 22) + juce::String::charToString (0x2026) : t;
    };

    const auto dragged = label (*src);
    const auto onto = label (*tgt);
    const auto& lib = Library::instance();

    juce::PopupMenu m;
    m.addSectionHeader ("Drop " + dragged + " onto " + onto);
    m.addItem (1, "Swap", canDropNode (doc, source, target, NodeDropAction::Swap));
    m.addItem (2, "Replace with copy");
    m.addItem (3, "Put inside " + toJuce (lib.displayName (*src)),
               canDropNode (doc, source, target, NodeDropAction::PutInside));
    m.addSeparator();
    m.addSectionHeader ("Combine");
    m.addItem (4, "Morph  " + onto + " " + juce::String::charToString (0x2192) + " " + dragged);
    m.addItem (5, "Blend (knob)");
    m.addItem (6, "Add");
    m.addItem (7, "Multiply (ring)");

    juce::Component::SafePointer<TreeEditor> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [safe, source, target] (int r)
    {
        if (safe == nullptr || r == 0)
            return;

        static const NodeDropAction actions[] = { NodeDropAction::Swap, NodeDropAction::CopyHere, NodeDropAction::PutInside,
                                                  NodeDropAction::Morph, NodeDropAction::Blend, NodeDropAction::Add,
                                                  NodeDropAction::Multiply };
        safe->proc.dropNodeOnto (source, target, actions[r - 1]);
    });
}

void TreeEditor::updateDragHover (const SourceDetails& d)
{
    auto id = idAt (d.localPosition);

    // The empty area below the rows starts a new sketch (a second top-level formula).
    if (id == 0 && ! rows.empty() && d.localPosition.y > rows.back().bounds.getY())
        id = kNewSketchId;

    dropTargetId = id;
    dropHint = id != 0 ? describeDrop (d, id) : juce::String();
    dropPos = d.localPosition;

    if (auto* viewport = findParentComponentOfClass<juce::Viewport>())
    {
        const auto p = viewport->getLocalPoint (this, d.localPosition);
        viewport->autoScroll (p.x, p.y, 24, 8);
    }

    repaint();
}

void TreeEditor::itemDragEnter (const SourceDetails& d) { updateDragHover (d); }
void TreeEditor::itemDragMove (const SourceDetails& d) { updateDragHover (d); }

void TreeEditor::itemDragExit (const SourceDetails&)
{
    dropTargetId = 0;
    dropHint.clear();
    repaint();
}

void TreeEditor::itemDropped (const SourceDetails& d)
{
    updateDragHover (d);
    const auto target = dropTargetId;
    dropTargetId = 0;
    dropHint.clear();
    repaint();

    if (target == 0)
        return;

    const auto mods = juce::ModifierKeys::getCurrentModifiersRealtime();

    if (target == kNewSketchId)
    {
        if (auto src = parseNodeDrag (d.description))
            proc.copyToNewSketch (src);
        else if (auto item = decodeItem (d.description))
            proc.newSketch (item->instantiate(), "New sketch: " + item->label());
        return;
    }

    if (auto src = parseNodeDrag (d.description))
    {
        if (src == target)
            return;

        auto* tgt = proc.document().findAnywhere (target);
        if (tgt == nullptr)
            return;

        if (mods.isCommandDown())
            proc.dropNodeOnto (src, target, NodeDropAction::CopyHere);
        else if (tgt->kind == NodeKind::Empty)
            proc.dropNodeOnto (src, target, NodeDropAction::Swap); // moves into the empty slot
        else
            showNodeDropMenu (src, target);
        return;
    }

    if (auto item = decodeItem (d.description))
        proc.applyItem (target, *item, mods.isAltDown());
}

//==============================================================================
class TreePanel::Suggestions : public juce::Component
{
public:
    std::vector<PaletteEntry> entries;
    int selected = 0;
    std::function<void (int)> onChoose;

    void paint (juce::Graphics& g) override
    {
        g.setColour (theme::panelRaised);
        theme::fillBox (g, getLocalBounds().toFloat(), 5.0f);
        g.setColour (theme::outline);
        theme::strokeBox (g, getLocalBounds().toFloat().reduced (0.5f), 5.0f, 1.0f);

        const int rh = rowHeight();
        for (size_t i = 0; i < entries.size(); ++i)
        {
            auto row = juce::Rectangle<int> (4, 4 + (int) i * rh, getWidth() - 8, rh);
            if ((int) i == selected)
            {
                g.setColour (theme::selection.withAlpha (0.35f));
                theme::fillBox (g, row.toFloat(), 3.0f);
            }

            g.setColour (entries[i].colour);
            g.setFont (theme::mono (13.0f));
            g.drawText (entries[i].label, row.withTrimmedLeft (6), juce::Justification::centredLeft);
            g.setColour (theme::textFaint);
            g.setFont (theme::font (11.0f));
            g.drawText (entries[i].group, row.withTrimmedRight (6), juce::Justification::centredRight);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = (e.y - 4) / rowHeight();
        if (i >= 0 && i < (int) entries.size() && onChoose)
            onChoose (i);
    }

    static int rowHeight() { return theme::scaled (22); }
    int preferredHeight() const { return 8 + (int) entries.size() * rowHeight(); }
};

TreePanel::TreePanel (FD2Processor& p) : proc (p), tree (p), layers (p)
{
    treeTab.setTooltip ("Formula tree");
    layersTab.setTooltip ("Layers across the wavetable");
    for (auto* b : { &treeTab, &layersTab })
    {
        b->setClickingTogglesState (false);
        b->setWantsKeyboardFocus (false);
        b->setConnectedEdges (b == &treeTab ? juce::Button::ConnectedOnRight : juce::Button::ConnectedOnLeft);
        addAndMakeVisible (b);
    }
    treeTab.onClick = [this] { showTab (0); };
    layersTab.onClick = [this]
    {
        showTab (1);
        proc.showTip ("layers");
    };

    layersViewport.setViewedComponent (&layers, false);
    layersViewport.setScrollBarsShown (true, false);
    layersViewport.setScrollBarThickness (8);
    addChildComponent (layersViewport);
    layers.onLayerCountChanged = [this] (int count)
    {
        layersTab.setButtonText (count > 0 ? "Layers " + juce::String (count) : juce::String ("Layers"));
    };

    tree.onShowLayers = [this] { showTab (1); };
    tree.onAddLayerTo = [this] (uint64_t id)
    {
        showTab (1);
        layers.addLayer (id);
    };

    suggestions = std::make_unique<Suggestions>();
    addChildComponent (*suggestions);
    suggestions->onChoose = [this] (int i)
    {
        suggestions->selected = i;
        insertFromQuickBox();
    };

    quickInsert.setTextToShowWhenEmpty ("Insert at selection  (_ = selection)", theme::textFaint);
    quickInsert.setFont (theme::mono (13.0f));
    quickInsert.addListener (this);
    quickInsert.addKeyListener (this);
    quickInsert.setTooltip ("Function: wrap. Value: replace. _ = selection.");
    addAndMakeVisible (quickInsert);

    // A lone word is completed by the suggestions above (choosing one wraps the selection); the autocomplete
    // takes over for anything longer, and shows a function's inputs inside its parentheses.
    quickAutocomplete = std::make_unique<FormulaAutocomplete> (quickInsert, proc);
    quickAutocomplete->setCompletesLoneWord (false);

    thumbsButton.setClickingTogglesState (true);
    thumbsButton.setTooltip ("Node thumbnails");
    thumbsButton.onClick = [this] { tree.setShowThumbnails (thumbsButton.getToggleState()); };
    thumbsButton.setWantsKeyboardFocus (false);
    addAndMakeVisible (thumbsButton);

    mutateButton.setTooltip ("Mutate selection (Ctrl+M)");
    mutateButton.setWantsKeyboardFocus (false);
    mutateButton.onClick = [this] { if (onMutate) onMutate(); };
    addAndMakeVisible (mutateButton);

    viewport.setViewedComponent (&tree, false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (8);
    addAndMakeVisible (viewport);

    tree.onTypeToInsert = [this] (juce::juce_wchar ch)
    {
        quickInsert.grabKeyboardFocus();
        quickInsert.setText (juce::String::charToString (ch), true);
        quickInsert.moveCaretToEnd();
    };
    tree.onMutate = [this] { if (onMutate) onMutate(); };

    showTab (proc.uiCentreTab.load());
}

TreePanel::~TreePanel() = default;

void TreePanel::lookAndFeelChanged()
{
    const auto f = theme::mono (13.0f);
    quickInsert.setFont (f);
    quickInsert.applyFontToAllText (f);
    resized();
    repaint();
}

void TreePanel::showTab (int newTab)
{
    tab = newTab == 1 ? 1 : 0;
    proc.uiCentreTab = tab;

    viewport.setVisible (tab == 0);
    layersViewport.setVisible (tab == 1);
    thumbsButton.setVisible (tab == 0);

    // The selected tab looks pressed.
    treeTab.setColour (juce::TextButton::buttonColourId, tab == 0 ? theme::selection.withAlpha (0.55f) : theme::panelRaised);
    layersTab.setColour (juce::TextButton::buttonColourId, tab == 1 ? theme::selection.withAlpha (0.55f) : theme::panelRaised);

    resized();
    repaint();
}

void TreePanel::paint (juce::Graphics& g)
{
    theme::drawPanel (g, getLocalBounds());
}

void TreePanel::resized()
{
    auto area = getLocalBounds().reduced (8, 6);
    auto header = area.removeFromTop (theme::scaled (26));
    int treeTabW = theme::scaled (56), layersTabW = theme::scaled (76);
    int mutateW = theme::scaled (124), thumbsW = theme::scaled (64);
    const int fixedNeed = treeTabW + layersTabW + 8 + mutateW + 6 + (tab == 0 ? thumbsW + 8 : 0) + theme::scaled (90);
    if (fixedNeed > header.getWidth() && fixedNeed > 0)
    {
        const float fit = (float) header.getWidth() / (float) fixedNeed;
        auto sc = [fit] (int v) { return juce::jmax (1, juce::roundToInt ((float) v * fit)); };
        treeTabW = sc (treeTabW);
        layersTabW = sc (layersTabW);
        mutateW = sc (mutateW);
        thumbsW = sc (thumbsW);
    }

    auto tabs = header.removeFromLeft (treeTabW + layersTabW);
    treeTab.setBounds (tabs.removeFromLeft (treeTabW));
    layersTab.setBounds (tabs);
    header.removeFromLeft (8);
    mutateButton.setBounds (header.removeFromRight (mutateW));
    header.removeFromRight (6);
    if (tab == 0)
    {
        thumbsButton.setBounds (header.removeFromRight (thumbsW));
        header.removeFromRight (8);
    }
    quickInsert.setBounds (header);

    area.removeFromTop (6);
    viewport.setBounds (area);
    tree.setAvailableSize (viewport.getMaximumVisibleWidth(), viewport.getMaximumVisibleHeight());
    layersViewport.setBounds (area);
    layers.setAvailableSize (layersViewport.getMaximumVisibleWidth(), layersViewport.getMaximumVisibleHeight());

    updateSuggestions();
}

void TreePanel::updateSuggestions()
{
    const auto text = quickInsert.getText().trim().toLowerCase();

    if (text.isEmpty() || ! quickInsert.hasKeyboardFocus (true) || ! isValidIdentifier (toStd (text)))
    {
        suggestions->setVisible (false);
        return;
    }

    std::vector<PaletteEntry> starts, contains;
    for (auto& e : buildPaletteEntries (proc.document()))
    {
        if (e.newParameter)
            continue;
        const auto label = e.label.toLowerCase();
        if (label.startsWith (text))
            starts.push_back (e);
        else if (label.contains (text))
            contains.push_back (e);
    }

    starts.insert (starts.end(), contains.begin(), contains.end());
    if (starts.size() > 8)
        starts.resize (8);

    suggestions->entries = std::move (starts);
    suggestions->selected = 0;

    if (suggestions->entries.empty())
    {
        suggestions->setVisible (false);
        return;
    }

    suggestions->setBounds (quickInsert.getX(), quickInsert.getBottom() + 2, quickInsert.getWidth(), suggestions->preferredHeight());
    suggestions->setVisible (true);
    suggestions->toFront (false);
    suggestions->repaint();
}

void TreePanel::textEditorTextChanged (juce::TextEditor&)
{
    updateSuggestions();
}

void TreePanel::insertFromQuickBox()
{
    const auto text = quickInsert.getText().trim();
    if (text.isEmpty())
        return;

    // A single word picks the highlighted suggestion; anything else is parsed as a formula.
    if (suggestions->isVisible() && isValidIdentifier (toStd (text)) && suggestions->selected < (int) suggestions->entries.size())
    {
        const auto entry = suggestions->entries[(size_t) suggestions->selected];
        proc.applyItem (0, entry.item, false);
    }
    else
    {
        auto parsed = parseFormula (toStd (text));
        if (! parsed.ok())
        {
            proc.setStatus ("Can't insert that: " + toJuce (parsed.error));
            return;
        }

        proc.applyItem (0, InsertItem::fromSnippet (parsed.root), false);
    }

    quickInsert.clear();
    suggestions->setVisible (false);
    tree.grabKeyboardFocus();
}

void TreePanel::textEditorReturnKeyPressed (juce::TextEditor&)
{
    insertFromQuickBox();
}

void TreePanel::textEditorEscapeKeyPressed (juce::TextEditor&)
{
    quickInsert.clear();
    suggestions->setVisible (false);
    tree.grabKeyboardFocus();
}

void TreePanel::textEditorFocusLost (juce::TextEditor&)
{
    // Delay so a click on a suggestion still registers.
    juce::Component::SafePointer<TreePanel> safe (this);
    juce::Timer::callAfterDelay (150, [safe]
    {
        if (safe != nullptr && ! safe->quickInsert.hasKeyboardFocus (true))
            safe->suggestions->setVisible (false);
    });
}

bool TreePanel::keyPressed (const juce::KeyPress& key, juce::Component*)
{
    if (! suggestions->isVisible())
        return false;

    if (key == juce::KeyPress::downKey || key == juce::KeyPress::tabKey)
    {
        suggestions->selected = juce::jmin (suggestions->selected + 1, (int) suggestions->entries.size() - 1);
        suggestions->repaint();
        return true;
    }

    if (key == juce::KeyPress::upKey)
    {
        suggestions->selected = juce::jmax (suggestions->selected - 1, 0);
        suggestions->repaint();
        return true;
    }

    return false;
}

} // namespace fd2
