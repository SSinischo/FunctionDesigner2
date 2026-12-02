#include "Palette.h"

#include "core/Library.h"
#include "core/Parser.h"
#include "core/Printer.h"
#include "ui/Theme.h"

#include <map>

namespace fd2
{

namespace
{
    const juce::String sep = juce::String::charToString (0x1f);

    juce::String inputsText (const std::vector<ArgSpec>& args)
    {
        juce::String s;
        for (auto& a : args)
        {
            s << "\n  " << toJuce (a.name);
            if (! a.description.empty())
                s << ": " << toJuce (a.description);
            s << "  (default " << toJuce (a.defaultExpr) << ")";
        }
        return s;
    }

    const juce::String usageHint = "\n\nClick: apply to the selected node.  Drag: drop onto any node.\n"
                                   "Functions wrap what they land on; values replace it. Hold Alt to replace instead of wrap.";
} // namespace

juce::String encodeItem (const InsertItem& item)
{
    return "item" + sep + juce::String ((int) item.kind) + sep + toJuce (item.name) + sep
         + juce::String (item.value, 10) + sep + (item.snippet ? toJuce (toText (*item.snippet)) : juce::String());
}

namespace
{
    const juce::String nodeDragPrefix = "node|";
}

juce::String encodeNodeDrag (uint64_t nodeId)
{
    return nodeDragPrefix + juce::String ((juce::int64) nodeId);
}

uint64_t parseNodeDrag (const juce::var& description)
{
    const auto s = description.toString();
    if (! s.startsWith (nodeDragPrefix))
        return 0;
    return (uint64_t) s.substring (nodeDragPrefix.length()).getLargeIntValue();
}

std::optional<InsertItem> decodeItem (const juce::var& description)
{
    auto parts = juce::StringArray::fromTokens (description.toString(), sep, "");
    if (parts.size() < 5 || parts[0] != "item")
        return std::nullopt;

    InsertItem item;
    item.kind = (InsertItem::Kind) parts[1].getIntValue();
    item.name = toStd (parts[2]);
    item.value = parts[3].getDoubleValue();

    if (item.kind == InsertItem::Kind::Snippet)
    {
        auto parsed = parseFormula (toStd (parts[4]));
        if (! parsed.ok())
            return std::nullopt;
        item.snippet = parsed.root;
    }

    return item;
}

std::vector<PaletteEntry> buildPaletteEntries (const Document& doc)
{
    const auto& lib = Library::instance();
    std::vector<PaletteEntry> out;

    auto addFunction = [&] (const FunctionDef& f, const juce::String& group)
    {
        PaletteEntry e;
        e.label = toJuce (f.name);
        e.group = group;
        e.colour = theme::forCategory (f.category);
        e.item = InsertItem::function (f.name);
        e.sound = isSoundCategory (f.category);
        e.tooltip << toJuce (f.signature()) << "\n" << toJuce (f.description);
        if (! f.args.empty())
            e.tooltip << "\n\nInputs:" << inputsText (f.args);
        if (f.isBlock())
            e.tooltip << "\n\nInside: " << toJuce (f.body);
        e.tooltip << usageHint;
        out.push_back (e);
    };

    for (auto cat : { Category::Oscillator, Category::Shaper, Category::Combiner, Category::Motion, Category::Phase, Category::Spectral,
                      Category::Effect, Category::Layer })
        for (auto& f : lib.functions())
            if (f.category == cat && ! f.isSample) // sample() comes from importing audio
                addFunction (f, categoryName (cat));

    for (auto& v : lib.variables())
    {
        PaletteEntry e;
        e.label = toJuce (v.name);
        e.group = v.isConstant ? "Numbers" : (v.live ? "Playing" : (v.category == Category::Layer ? categoryName (Category::Layer) : "Variables"));
        e.sound = v.category == Category::Layer;
        e.colour = theme::forCategory (v.category);
        e.item = InsertItem::variable (v.name);
        e.tooltip = toJuce (v.name) + "\n" + toJuce (v.description) + usageHint;
        out.push_back (e);
    }

    for (double n : { 1.0, 0.5, 2.0, 0.25 })
    {
        PaletteEntry e;
        e.label = toJuce (formatNumber (n));
        e.group = "Numbers";
        e.colour = theme::numberColour;
        e.item = InsertItem::number (n);
        e.tooltip = "The number " + e.label + ". Double-click it in the tree to type another value; right-click > Make parameter to give it a knob." + usageHint;
        out.push_back (e);
    }

    for (auto& o : lib.operators())
    {
        if (o.category == Category::Logic)
            continue;

        PaletteEntry e;
        e.label = o.arity == 1 ? toJuce (o.display) + "x" : toJuce (o.display);
        e.group = "Operators";
        e.colour = theme::forCategory (o.category);
        e.item = InsertItem::op (o.symbol);
        e.tooltip = toJuce (o.label) + "\n" + toJuce (o.description) + usageHint;
        out.push_back (e);
    }

    for (auto& f : lib.functions())
        if (f.category == Category::Math)
            addFunction (f, "Functions");

    for (auto& f : lib.functions())
        if (f.category == Category::Logic)
            addFunction (f, "Logic");

    for (auto& o : lib.operators())
    {
        if (o.category != Category::Logic)
            continue;

        PaletteEntry e;
        e.label = toJuce (o.display);
        e.group = "Logic";
        e.colour = theme::forCategory (o.category);
        e.item = InsertItem::op (o.symbol);
        e.tooltip = toJuce (o.label) + "\n" + toJuce (o.description) + usageHint;
        out.push_back (e);
    }

    for (auto& s : doc.state.slots)
    {
        if (! s.inUse())
            continue;

        PaletteEntry e;
        e.label = toJuce (s.name);
        e.group = "Parameters";
        e.colour = theme::paramColour;
        e.item = InsertItem::param (s.name);
        e.tooltip = "Parameter '" + e.label + "' (" + toJuce (formatNumber (s.minValue)) + " to " + toJuce (formatNumber (s.maxValue))
                  + "), controlled by its knob in the Parameters panel." + usageHint;
        out.push_back (e);
    }

    {
        PaletteEntry e;
        e.label = "+ new";
        e.group = "Parameters";
        e.colour = theme::paramColour;
        e.newParameter = true;
        e.tooltip = "Create a new parameter with a knob. Tip: right-click any number in the tree > Make parameter.";
        out.push_back (e);
    }

    for (size_t i = 0; i < doc.userBlocks.size(); ++i)
    {
        auto parsed = parseFormula (doc.userBlocks[i].formula);
        if (! parsed.ok())
            continue;

        PaletteEntry e;
        e.label = toJuce (doc.userBlocks[i].name);
        e.group = "My blocks";
        e.colour = theme::myBlocksColour;
        e.item = InsertItem::fromSnippet (parsed.root);
        e.userBlock = (int) i;
        e.tooltip = e.label + " = " + toJuce (doc.userBlocks[i].formula)
                  + (firstEmpty (*parsed.root) != nullptr ? "\nWraps what you drop it on (fills its first _)." : "\nReplaces what you drop it on.")
                  + "\nRight-click to delete.";
        out.push_back (e);
    }

    return out;
}

//==============================================================================
const std::vector<PaletteGroup>& paletteGroups()
{
    using I = PaletteGroup::Icon;
    // Rebuilt when the theme changes, since each group carries its colour.
    static std::vector<PaletteGroup> groups;
    static juce::String builtFor;
    if (builtFor == theme::style.id && ! groups.empty())
        return groups;
    builtFor = theme::style.id;
    groups = {
        { categoryName (Category::Oscillator), "Basic wave shapes to start from.", theme::forCategory (Category::Oscillator), I::Sine, 0 },
        { categoryName (Category::Shaper), "Bend, fold, clip and crush a wave to add harmonics.", theme::forCategory (Category::Shaper), I::Shaper, 0 },
        { categoryName (Category::Combiner), "Blend, multiply or morph between two waves.", theme::forCategory (Category::Combiner), I::Combine, 0 },
        { categoryName (Category::Motion), "Make the wave move across the frames of the wavetable.", theme::forCategory (Category::Motion), I::Motion, 0 },
        { categoryName (Category::Phase), "Change how the wave travels through its cycle: FM, sync, warp.", theme::forCategory (Category::Phase), I::Phase, 0 },
        { categoryName (Category::Spectral), "Shape the harmonics: filters, formants and falloff.", theme::forCategory (Category::Spectral), I::Spectral, 0 },
        { categoryName (Category::Effect), "Filters, phaser and flanger on each frame of the wave. Plug frame into their cutoff, "
                                           "center or time and they sweep as each note moves through the wavetable.",
          theme::forCategory (Category::Effect), I::Filter, 0 },
        { categoryName (Category::Layer), "Put a harmonic, wave or effect on your sound only where you want it across the wavetable, "
                                          "with a curve you draw (add, subtract, blend, multiply, FM). Easiest from the Layers view.",
          theme::forCategory (Category::Layer), I::Layers, 0 },
        { "Variables", "The inputs every formula reads from: where you are in the wave, the frame, the harmonic.", theme::forCategory (Category::Variable), I::Ramp, 1 },
        { "Playing", "Live values that follow what you play: note, velocity, envelope, LFO and mod wheel.", theme::playingColour, I::Keys, 1 },
        { "Numbers", "Constants (pi, tau, e) and handy numbers.", theme::forCategory (Category::Constant), I::Hash, 1 },
        { "Operators", "Add, subtract, multiply, divide, wrap and power.", theme::forCategory (Category::Operator), I::Plus, 1 },
        { "Functions", "Math functions: trig, rounding, logs, min and max, clamp, smoothstep, noise.", theme::forCategory (Category::Math), I::Curve, 1 },
        { "Logic", "Comparisons and conditions: if, and, or, odd, even.", theme::forCategory (Category::Logic), I::Diamond, 1 },
        { "Parameters", "Your knobs. Drag one into the formula to control that part with its knob.", theme::paramColour, I::Knob, 2 },
        { "My blocks", "Parts of formulas you saved with Save... in the inspector.", theme::myBlocksColour, I::Star, 2 },
    };
    return groups;
}

const PaletteGroup* findPaletteGroup (const juce::String& name)
{
    for (auto& g : paletteGroups())
        if (g.name == name)
            return &g;
    return nullptr;
}

void drawPaletteIcon (juce::Graphics& g, PaletteGroup::Icon icon, juce::Rectangle<float> area, juce::Colour colour)
{
    using I = PaletteGroup::Icon;
    const float side = juce::jmin (area.getWidth(), area.getHeight());
    const auto r = area.withSizeKeepingCentre (side, side);
    auto pt = [&r] (float x, float y) { return juce::Point<float> (r.getX() + x * r.getWidth(), r.getY() + y * r.getHeight()); };
    auto box = [&pt] (float x0, float y0, float x1, float y1) { return juce::Rectangle<float> (pt (x0, y0), pt (x1, y1)); };

    juce::Path stroke, fill;
    auto poly = [&] (std::initializer_list<juce::Point<float>> points, bool close = false)
    {
        bool first = true;
        for (auto q : points)
        {
            if (first)
                stroke.startNewSubPath (pt (q.x, q.y));
            else
                stroke.lineTo (pt (q.x, q.y));
            first = false;
        }
        if (close)
            stroke.closeSubPath();
    };

    switch (icon)
    {
        case I::Sine:
            for (int i = 0; i <= 24; ++i)
            {
                const float t = (float) i / 24.0f;
                const auto p = pt (0.08f + 0.84f * t, 0.5f - 0.32f * std::sin (juce::MathConstants<float>::twoPi * t));
                if (i == 0)
                    stroke.startNewSubPath (p);
                else
                    stroke.lineTo (p);
            }
            break;

        case I::Shaper:
            // A transfer curve (soft clipping) through the origin of its axes.
            poly ({ { 0.1f, 0.5f }, { 0.9f, 0.5f } });
            poly ({ { 0.5f, 0.1f }, { 0.5f, 0.9f } });
            for (int i = 0; i <= 20; ++i)
            {
                const float x = -1.0f + 2.0f * (float) i / 20.0f;
                const auto q = pt (0.5f + 0.4f * x, 0.5f - 0.36f * std::tanh (2.4f * x));
                if (i == 0) stroke.startNewSubPath (q); else stroke.lineTo (q);
            }
            break;

        case I::Combine:
            // The direct sum: a circled plus.
            stroke.addEllipse (box (0.12f, 0.12f, 0.88f, 0.88f));
            poly ({ { 0.5f, 0.28f }, { 0.5f, 0.72f } });
            poly ({ { 0.28f, 0.5f }, { 0.72f, 0.5f } });
            break;

        case I::Motion:
            // Frames of a wave, stepping back through the table.
            for (int f = 0; f < 3; ++f)
            {
                const float ox = 0.08f + 0.12f * (float) f, oy = 0.66f - 0.18f * (float) f;
                stroke.startNewSubPath (pt (ox, oy));
                stroke.cubicTo (pt (ox + 0.16f, oy - 0.3f), pt (ox + 0.36f, oy + 0.12f), pt (ox + 0.56f, oy - 0.08f));
            }
            break;

        case I::Phase:
            // The unit circle, a radius, and its angle.
            stroke.addEllipse (box (0.12f, 0.12f, 0.88f, 0.88f));
            poly ({ { 0.5f, 0.5f }, { 0.88f, 0.5f } });
            poly ({ { 0.5f, 0.5f }, { 0.77f, 0.23f } });
            stroke.addCentredArc (pt (0.5f, 0.5f).x, pt (0.5f, 0.5f).y, side * 0.2f, side * 0.2f, 0.0f,
                                  juce::MathConstants<float>::halfPi * 0.5f, juce::MathConstants<float>::halfPi, true);
            break;

        case I::Spectral:
        {
            const float heights[] { 0.72f, 0.52f, 0.36f, 0.2f };
            for (int i = 0; i < 4; ++i)
            {
                const float x = 0.1f + 0.215f * (float) i;
                fill.addRoundedRectangle (box (x, 0.86f - heights[i], x + 0.15f, 0.86f), side * 0.04f);
            }
            break;
        }

        case I::Filter:
            // A resonant lowpass response.
            stroke.startNewSubPath (pt (0.08f, 0.42f));
            stroke.lineTo (pt (0.42f, 0.42f));
            stroke.cubicTo (pt (0.54f, 0.42f), pt (0.54f, 0.16f), pt (0.6f, 0.16f));
            stroke.cubicTo (pt (0.68f, 0.16f), pt (0.7f, 0.84f), pt (0.92f, 0.86f));
            break;

        case I::Layers:
            // Stacked planes, seen at an angle.
            poly ({ { 0.5f, 0.12f }, { 0.9f, 0.32f }, { 0.5f, 0.52f }, { 0.1f, 0.32f } }, true);
            poly ({ { 0.1f, 0.5f }, { 0.5f, 0.7f }, { 0.9f, 0.5f } });
            poly ({ { 0.1f, 0.68f }, { 0.5f, 0.88f }, { 0.9f, 0.68f } });
            break;

        case I::Ramp:
            poly ({ { 0.08f, 0.8f }, { 0.6f, 0.2f }, { 0.6f, 0.8f }, { 0.92f, 0.43f } });
            break;

        case I::Keys:
            stroke.addRoundedRectangle (box (0.1f, 0.2f, 0.9f, 0.8f), side * 0.06f);
            poly ({ { 0.367f, 0.55f }, { 0.367f, 0.8f } });
            poly ({ { 0.633f, 0.55f }, { 0.633f, 0.8f } });
            fill.addRectangle (box (0.3f, 0.2f, 0.43f, 0.56f));
            fill.addRectangle (box (0.57f, 0.2f, 0.7f, 0.56f));
            break;

        case I::Hash:
            // Pi.
            poly ({ { 0.12f, 0.3f }, { 0.88f, 0.26f } });
            stroke.startNewSubPath (pt (0.36f, 0.28f));
            stroke.quadraticTo (pt (0.36f, 0.66f), pt (0.24f, 0.86f));
            stroke.startNewSubPath (pt (0.64f, 0.27f));
            stroke.lineTo (pt (0.64f, 0.74f));
            stroke.quadraticTo (pt (0.66f, 0.86f), pt (0.8f, 0.8f));
            break;

        case I::Plus:
            poly ({ { 0.5f, 0.14f }, { 0.5f, 0.86f } });
            poly ({ { 0.14f, 0.5f }, { 0.86f, 0.5f } });
            break;

        case I::Curve:
            // A function sign: f.
            stroke.startNewSubPath (pt (0.78f, 0.16f));
            stroke.cubicTo (pt (0.66f, 0.06f), pt (0.52f, 0.12f), pt (0.5f, 0.3f));
            stroke.lineTo (pt (0.44f, 0.72f));
            stroke.cubicTo (pt (0.42f, 0.9f), pt (0.28f, 0.94f), pt (0.2f, 0.84f));
            poly ({ { 0.3f, 0.42f }, { 0.7f, 0.42f } });
            break;

        case I::Diamond:
            poly ({ { 0.5f, 0.1f }, { 0.9f, 0.5f }, { 0.5f, 0.9f }, { 0.1f, 0.5f } }, true);
            break;

        case I::Knob:
            stroke.addEllipse (box (0.14f, 0.14f, 0.86f, 0.86f));
            poly ({ { 0.5f, 0.5f }, { 0.73f, 0.27f } });
            break;

        case I::Star:
            fill.addStar (pt (0.5f, 0.54f), 5, side * 0.19f, side * 0.45f);
            break;
    }

    g.setColour (colour);
    if (! stroke.isEmpty())
        g.strokePath (stroke, juce::PathStrokeType (juce::jmax (1.2f, side * 0.09f), juce::PathStrokeType::curved,
                                                    juce::PathStrokeType::rounded));
    if (! fill.isEmpty())
        g.fillPath (fill);
}

namespace
{
    void drawSearchIcon (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour colour)
    {
        r = r.withSizeKeepingCentre (juce::jmin (r.getWidth(), r.getHeight()), juce::jmin (r.getWidth(), r.getHeight()));
        juce::Path p;
        p.addEllipse (r.getX() + r.getWidth() * 0.12f, r.getY() + r.getHeight() * 0.12f, r.getWidth() * 0.52f, r.getHeight() * 0.52f);
        p.startNewSubPath (r.getX() + r.getWidth() * 0.56f, r.getY() + r.getHeight() * 0.56f);
        p.lineTo (r.getX() + r.getWidth() * 0.88f, r.getY() + r.getHeight() * 0.88f);
        g.setColour (colour);
        g.strokePath (p, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    int groupIndex (const juce::String& name)
    {
        const auto& groups = paletteGroups();
        for (size_t i = 0; i < groups.size(); ++i)
            if (groups[i].name == name)
                return (int) i;
        return -1;
    }
} // namespace

//==============================================================================
/** The blocks of the open group (or the search results, under a heading per group). */
class Palette::List : public juce::Component
{
public:
    explicit List (FD2Processor& p) : proc (p) {}

    std::function<void (const PaletteEntry&, juce::Rectangle<int>)> onHover;
    std::function<void()> onHoverEnd;

    void setEntries (std::vector<PaletteEntry> newEntries, bool withHeaders, const juce::String& introText, const juce::String& hint)
    {
        entries = std::move (newEntries);
        showHeaders = withHeaders;
        intro = introText;
        emptyHint = hint;
        hovered = pressed = -1;
        if (onHoverEnd)
            onHoverEnd();
        layout (getWidth());
    }

    bool findPlacedByLabel (const juce::String& label, PaletteEntry& outEntry, juce::Rectangle<int>& outBounds) const
    {
        for (auto& pl : placed)
        {
            if (entries[pl.entry].label == label)
            {
                outEntry = entries[pl.entry];
                outBounds = pl.bounds;
                return true;
            }
        }
        return false;
    }

    const std::vector<PaletteEntry>& getEntries() const noexcept { return entries; }

    /** The group description takes room from the blocks, so it is left out when the list is short. */
    void setShowIntro (bool shouldShow) { showIntro = shouldShow; }

    void setHint (const juce::String& hint)
    {
        if (hint != emptyHint)
        {
            emptyHint = hint;
            repaint();
        }
    }

    /** The y position of a group's heading in the search results, or -1. */
    int sectionTop (const juce::String& group) const
    {
        for (auto& h : headers)
            if (h.group == group)
                return juce::jmax (0, h.bounds.getY() - 4);
        return -1;
    }

    void layout (int width)
    {
        placed.clear();
        headers.clear();
        width = juce::jmax (120, width);

        int y = 4;
        introHeight = 0;
        if (showIntro && intro.isNotEmpty())
        {
            juce::AttributedString as;
            as.append (intro, theme::font (11.5f), theme::textDim);
            as.setWordWrap (juce::AttributedString::byWord);
            introLayout.createLayout (as, (float) (width - 8));
            introHeight = (int) std::ceil (introLayout.getHeight());
            y += introHeight + 8;
        }

        const auto pillFont = theme::font (13.0f);
        const int pillH = theme::scaled (25);
        const int pillPad = theme::scaled (18);
        const int hdrH = theme::scaled (18);
        const int top = y;
        int x = 4;
        juce::String currentGroup;

        for (size_t i = 0; i < entries.size(); ++i)
        {
            const auto& e = entries[i];

            if (showHeaders && (i == 0 || e.group != currentGroup))
            {
                if (i > 0)
                    y += pillH + 9;
                headers.push_back ({ e.group, { 4, y, width - 8, hdrH } });
                y += hdrH + 4;
                x = 4;
            }
            currentGroup = e.group;

            juce::GlyphArrangement ga;
            ga.addLineOfText (pillFont, e.label, 0.0f, 0.0f);
            const int w = juce::jmin (width - 8, (int) std::ceil (ga.getBoundingBox (0, -1, true).getWidth()) + pillPad);

            if (x + w > width - 4 && x > 4)
            {
                x = 4;
                y += pillH + 4;
            }

            placed.push_back ({ i, { x, y, w, pillH } });
            x += w + 5;
        }

        setSize (width, entries.empty() ? top + 120 : y + pillH + 8);
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        if (introHeight > 0)
            introLayout.draw (g, { 4.0f, 4.0f, (float) getWidth() - 8.0f, (float) introHeight });

        const int iconW = theme::scaled (16);
        for (auto& h : headers)
        {
            const auto* group = findPaletteGroup (h.group);
            const auto colour = group != nullptr ? group->colour : theme::textDim;
            auto r = h.bounds;
            if (group != nullptr)
                drawPaletteIcon (g, group->icon, r.removeFromLeft (iconW).toFloat().reduced (1.5f), colour);
            r.removeFromLeft (6);
            g.setColour (colour);
            g.setFont (theme::font (11.5f, true));
            g.drawText (h.group, r, juce::Justification::centredLeft, true);
            g.setColour (colour.withAlpha (0.25f));
            g.drawHorizontalLine (h.bounds.getBottom(), (float) h.bounds.getX(), (float) h.bounds.getRight());
        }

        g.setFont (theme::font (13.0f));
        for (auto& p : placed)
        {
            const auto& e = entries[p.entry];
            const bool over = (int) p.entry == hovered;
            const auto r = p.bounds.toFloat().reduced (0.5f);

            g.setColour (e.colour.withAlpha (over ? 0.34f : 0.17f));
            theme::fillBox (g, r, 6.0f);
            g.setColour (e.colour.withAlpha (over ? 0.95f : 0.5f));
            theme::strokeBox (g, r, 6.0f, 1.0f);
            g.setColour (e.colour.brighter (over ? 0.6f : 0.35f));
            g.drawText (e.label, p.bounds.reduced (4, 0), juce::Justification::centred, true);
        }

        if (entries.empty() && emptyHint.isNotEmpty())
        {
            g.setColour (theme::textFaint);
            g.setFont (theme::font (12.5f));
            g.drawFittedText (emptyHint, getLocalBounds().withTrimmedTop (introHeight > 0 ? introHeight + 12 : 8).reduced (10, 4),
                              juce::Justification::centredTop, 8, 1.0f);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const int i = entryAt (e.getPosition());
        if (i != hovered)
        {
            hovered = i;
            setMouseCursor (i >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
            repaint();
            if (i >= 0)
            {
                if (onHover)
                    onHover (entries[(size_t) i], boundsForEntry (i));
            }
            else if (onHoverEnd)
            {
                onHoverEnd();
            }
        }
    }

    void mouseExit (const juce::MouseEvent&) override
    {
        hovered = -1;
        repaint();
        if (onHoverEnd)
            onHoverEnd();
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (onHoverEnd)
            onHoverEnd();
        pressed = entryAt (e.getPosition());
        dragStarted = false;

        if (pressed >= 0 && e.mods.isPopupMenu())
        {
            const auto& entry = entries[(size_t) pressed];
            if (entry.userBlock >= 0)
            {
                juce::PopupMenu m;
                m.addItem (1, "Delete block '" + entry.label + "'");
                const int index = entry.userBlock;
                m.showMenuAsync (juce::PopupMenu::Options(), [this, index] (int r) { if (r == 1) proc.deleteUserBlock ((size_t) index); });
            }
            pressed = -1;
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (pressed < 0 || dragStarted || e.getDistanceFromDragStart() < 5)
            return;

        const auto& entry = entries[(size_t) pressed];
        if (entry.newParameter)
            return;

        if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this))
        {
            dragStarted = true;

            juce::Rectangle<int> bounds;
            for (auto& p : placed)
                if ((int) p.entry == pressed)
                    bounds = p.bounds;

            juce::Image img (juce::Image::ARGB, juce::jmax (1, bounds.getWidth()), juce::jmax (1, bounds.getHeight()), true);
            {
                juce::Graphics g (img);
                const auto r = bounds.withZeroOrigin().toFloat().reduced (0.5f);
                g.setColour (entry.colour.withAlpha (0.85f));
                theme::fillBox (g, r, 6.0f);
                g.setColour (theme::background);
                g.setFont (theme::font (13.0f, true));
                g.drawText (entry.label, bounds.withZeroOrigin(), juce::Justification::centred, false);
            }

            container->startDragging (encodeItem (entry.item), this, juce::ScaledImage (img));
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (pressed >= 0 && ! dragStarted && entryAt (e.getPosition()) == pressed)
        {
            const auto entry = entries[(size_t) pressed];

            if (entry.newParameter)
                proc.createParameter ("p");
            else
                proc.applyItem (0, entry.item, e.mods.isAltDown());
        }

        pressed = -1;
        dragStarted = false;
    }

private:
    struct Placed
    {
        size_t entry;
        juce::Rectangle<int> bounds;
    };

    struct Header
    {
        juce::String group;
        juce::Rectangle<int> bounds;
    };

    int entryAt (juce::Point<int> p) const
    {
        for (auto& pl : placed)
            if (pl.bounds.contains (p))
                return (int) pl.entry;
        return -1;
    }

    juce::Rectangle<int> boundsForEntry (int index) const
    {
        for (auto& pl : placed)
            if ((int) pl.entry == index)
                return pl.bounds;
        return {};
    }

    FD2Processor& proc;
    std::vector<PaletteEntry> entries;
    std::vector<Placed> placed;
    std::vector<Header> headers;
    bool showHeaders = false, showIntro = true;
    juce::String intro, emptyHint;
    juce::TextLayout introLayout;
    int introHeight = 0;
    int hovered = -1, pressed = -1;
    bool dragStarted = false;
};

//==============================================================================
/** One tile per group, all always visible: named in two columns when there is room, icons only when space is tight. */
class Palette::Tiles : public juce::Component,
                       public juce::TooltipClient
{
public:
    struct State
    {
        int count = 0; // matching the search (or all, when not searching)
        juce::String tooltip;
    };

    std::function<void (int)> onClick;
    std::function<void (int)> onHover; // -1 when the mouse leaves the tiles

    bool isCompact() const noexcept { return compact; }

    void setState (std::vector<State> newStates, int openIndex, bool isSearching)
    {
        states = std::move (newStates);
        open = openIndex;
        searching = isSearching;
        repaint();
    }

    void setCompact (bool shouldBeCompact)
    {
        compact = shouldBeCompact;
        rects = computeLayout (getWidth(), compact);
        repaint();
    }

    int heightFor (int width, bool compactLayout) const
    {
        int h = 0;
        for (auto& r : computeLayout (width, compactLayout))
            h = juce::jmax (h, r.getBottom());
        return h;
    }

    void resized() override { setCompact (compact); }

    void paint (juce::Graphics& g) override
    {
        const auto& groups = paletteGroups();

        for (size_t i = 0; i < rects.size() && i < groups.size(); ++i)
        {
            const auto& group = groups[i];
            const int count = i < states.size() ? states[i].count : 0;
            const bool isOpen = (int) i == open;
            const bool over = (int) i == hovered;
            const bool dim = searching && count == 0;
            const auto bounds = rects[i];
            const auto r = bounds.toFloat().reduced (0.5f);

            if (dim)
                g.beginTransparencyLayer (0.35f);

            g.setColour (isOpen ? group.colour.withAlpha (0.24f) : theme::panelRaised.brighter (over && ! dim ? 0.15f : 0.0f));
            theme::fillBox (g, r, 5.0f);
            g.setColour (isOpen ? group.colour.withAlpha (0.9f) : over && ! dim ? group.colour.withAlpha (0.6f) : theme::outline);
            theme::strokeBox (g, r, 5.0f, isOpen ? 1.4f : 1.0f);

            if (compact)
            {
                const float iconSz = theme::scaled (16.0f);
                drawPaletteIcon (g, group.icon, bounds.toFloat().withSizeKeepingCentre (iconSz, iconSz), group.colour);
                if (searching && count > 0)
                {
                    g.setColour (theme::text);
                    g.setFont (theme::font (9.5f, true));
                    g.drawText (juce::String (count), bounds.reduced (3, 1), juce::Justification::topRight, false);
                }
            }
            else
            {
                auto inner = bounds.reduced (3);
                auto iconBox = inner.removeFromLeft (inner.getHeight()).toFloat();
                g.setColour (group.colour.withAlpha (0.16f));
                theme::fillBox (g, iconBox, 3.5f);
                drawPaletteIcon (g, group.icon, iconBox.reduced (2.5f), group.colour);
                inner.removeFromLeft (6);

                if (searching && count > 0)
                {
                    const auto badgeText = juce::String (count);
                    auto badge = inner.removeFromRight (badgeText.length() * theme::scaled (7) + theme::scaled (8)).reduced (0, 2).toFloat();
                    g.setColour (group.colour.withAlpha (0.35f));
                    theme::fillBox (g, badge, badge.getHeight() * 0.5f);
                    g.setColour (theme::text);
                    g.setFont (theme::font (10.5f, true));
                    g.drawText (badgeText, badge, juce::Justification::centred, false);
                    inner.removeFromRight (3);
                }

                g.setColour (isOpen ? theme::text : theme::text.withAlpha (0.82f));
                g.setFont (theme::font (12.0f, isOpen));
                g.drawFittedText (group.name, inner, juce::Justification::centredLeft, 1, 0.8f);
            }

            if (dim)
                g.endTransparencyLayer();
        }
    }

    juce::String getTooltip() override
    {
        const int i = tileAt (getMouseXYRelative());
        return i >= 0 && i < (int) states.size() ? states[(size_t) i].tooltip : juce::String();
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const int i = tileAt (e.getPosition());
        if (i != hovered)
        {
            hovered = i;
            setMouseCursor (i >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
            repaint();
            if (onHover)
                onHover (i);
        }
    }

    void mouseExit (const juce::MouseEvent&) override
    {
        hovered = -1;
        repaint();
        if (onHover)
            onHover (-1);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        const int i = tileAt (e.getPosition());
        if (i >= 0 && ! e.mouseWasDraggedSinceMouseDown() && onClick)
            onClick (i);
    }

private:
    static std::vector<juce::Rectangle<int>> computeLayout (int width, bool compactLayout)
    {
        const auto& groups = paletteGroups();
        constexpr int gap = 3;
        const int cellH = compactLayout ? theme::scaled (24) : theme::scaled (22);
        const int tierGap = compactLayout ? 2 : 5;
        const int cols = compactLayout ? juce::jmax (1, (width + gap) / (theme::scaled (26) + gap)) : 2;
        const int cellW = juce::jmax (1, (width - (cols - 1) * gap) / cols);

        // Each tier (sound, math, yours) starts its own row, unless as icons that would take more rows than letting them flow.
        bool tierRows = true;
        if (compactLayout)
        {
            std::map<int, int> perTier;
            for (auto& g : groups)
                ++perTier[g.tier];

            int tierRowCount = 0;
            for (auto& t : perTier)
                tierRowCount += (t.second + cols - 1) / cols;

            tierRows = tierRowCount <= ((int) groups.size() + cols - 1) / cols;
        }

        std::vector<juce::Rectangle<int>> out;
        int col = 0, y = 0;
        int tier = groups.empty() ? 0 : groups.front().tier;

        for (auto& g : groups)
        {
            if (tierRows && g.tier != tier)
            {
                tier = g.tier;
                col = 0;
                y += cellH + gap + tierGap;
            }
            else if (col == cols)
            {
                col = 0;
                y += cellH + gap;
            }

            const int x = col * (cellW + gap);
            out.push_back ({ x, y, col == cols - 1 ? width - x : cellW, cellH });
            ++col;
        }

        return out;
    }

    int tileAt (juce::Point<int> p) const
    {
        for (size_t i = 0; i < rects.size(); ++i)
        {
            if (rects[i].contains (p))
            {
                if (searching && (i >= states.size() || states[i].count == 0))
                    return -1;
                return (int) i;
            }
        }
        return -1;
    }

    std::vector<State> states;
    std::vector<juce::Rectangle<int>> rects;
    int open = -1, hovered = -1;
    bool searching = false, compact = false;
};

//==============================================================================
namespace
{
    int drawerHeaderHeight() { return theme::scaled (24); }
    constexpr int kMinDrawerHeight = 150; // below this, the tiles shrink to icons to leave room for the blocks
    constexpr int kMinIntroListHeight = 140;

    const juce::String closedHint = "Pick a group above to see its blocks, or search.\n\n"
                                    "Click a block to apply it to the selected node, or drag it onto any node in the tree.";
} // namespace

Palette::Palette (FD2Processor& p) : proc (p)
{
    list = std::make_unique<List> (p);
    list->onHover = [this] (const PaletteEntry& entry, juce::Rectangle<int> boundsInList)
    {
        if (onHoverEntry)
            onHoverEntry (entry, getLocalArea (list.get(), boundsInList), false);
    };
    list->onHoverEnd = [this]
    {
        if (onHoverEnd)
            onHoverEnd();
    };
    tiles = std::make_unique<Tiles>();
    tiles->onClick = [this] (int i) { tileClicked (i); };
    tiles->onHover = [this] (int i) { tileHovered (i); };
    addAndMakeVisible (*tiles);

    search.setTextToShowWhenEmpty ("Search (try 'bright')", theme::textFaint);
    search.setFont (theme::font (13.0f));
    search.setTooltip ("Search every group by name or description. Enter applies the first match to the selected node; Escape clears.");
    search.addListener (this);
    addAndMakeVisible (search);

    viewport.setViewedComponent (list.get(), false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (8);
    addAndMakeVisible (viewport);

    proc.addListener (this);
    documentChanged();
}

Palette::~Palette()
{
    proc.removeListener (this);
}

void Palette::lookAndFeelChanged()
{
    const auto f = theme::font (13.0f);
    search.setFont (f);
    search.applyFontToAllText (f);
    resized();
    repaint();
}

bool Palette::searching() const
{
    return search.getText().trim().isNotEmpty();
}

void Palette::documentChanged()
{
    allEntries = buildPaletteEntries (proc.document());
    refresh();
}

void Palette::refresh()
{
    const auto& groups = paletteGroups();
    const auto filter = search.getText().trim().toLowerCase();
    const bool isSearching = filter.isNotEmpty();

    std::vector<std::vector<const PaletteEntry*>> matches (groups.size());
    std::vector<juce::StringArray> labels (groups.size());

    for (auto& e : allEntries)
    {
        const int gi = groupIndex (e.group);
        if (gi < 0)
            continue;

        labels[(size_t) gi].add (e.label);
        if (! isSearching || e.label.toLowerCase().contains (filter) || e.group.toLowerCase().contains (filter)
            || e.tooltip.toLowerCase().contains (filter))
            matches[(size_t) gi].push_back (&e);
    }

    std::vector<Tiles::State> states (groups.size());
    for (size_t i = 0; i < groups.size(); ++i)
    {
        states[i].count = (int) matches[i].size();
        auto& names = labels[i];
        if (names.size() > 14)
        {
            names.removeRange (14, names.size());
            names.add ("...");
        }
        states[i].tooltip = groups[i].name + "\n" + groups[i].description
                          + (names.isEmpty() ? juce::String() : "\n\n" + names.joinIntoString (", "))
                          + (isSearching ? "\n\nClick to jump to its matches." : "\n\nClick to open or close.");
    }

    std::vector<PaletteEntry> shown;
    if (isSearching)
    {
        for (auto& group : matches)
            for (auto* e : group)
                shown.push_back (*e);

        resultCount = (int) shown.size();
        list->setEntries (std::move (shown), true, {}, "Nothing matches '" + search.getText().trim() + "'.");
    }
    else if (openGroup >= 0 && openGroup < (int) groups.size())
    {
        for (auto* e : matches[(size_t) openGroup])
            shown.push_back (*e);

        const auto& group = groups[(size_t) openGroup];
        const auto hint = group.name == "My blocks"
                            ? "Nothing saved yet.\n\nSelect part of the formula in the tree and click Save... in the inspector to keep it here."
                            : "Nothing here yet.";
        list->setEntries (std::move (shown), false, group.description, hint);
    }
    else
    {
        openGroup = -1;
        list->setEntries ({}, false, {}, closedHint);
    }

    tiles->setState (std::move (states), isSearching ? -1 : openGroup, isSearching);
    resized();
    repaint();
}

void Palette::showGroup (const juce::String& name)
{
    if (onHoverEnd)
        onHoverEnd();
    search.setText ({}, false);
    openGroup = groupIndex (name);
    refresh();
    viewport.setViewPosition (0, 0);
}

bool Palette::previewEntry (const juce::String& label, bool immediate)
{
    if (label.isEmpty())
    {
        if (onHoverEnd)
            onHoverEnd();
        return false;
    }

    PaletteEntry entry;
    juce::Rectangle<int> boundsInList;
    if (! list->findPlacedByLabel (label, entry, boundsInList))
        return false;

    if (onHoverEntry)
        onHoverEntry (entry, getLocalArea (list.get(), boundsInList), immediate);
    return true;
}

void Palette::tileClicked (int index)
{
    if (searching())
    {
        const int y = list->sectionTop (paletteGroups()[(size_t) index].name);
        if (y >= 0)
            viewport.setViewPosition (0, y);
        return;
    }

    openGroup = openGroup == index ? -1 : index;
    refresh();
    viewport.setViewPosition (0, 0);
}

void Palette::tileHovered (int index)
{
    hoveredTile = index;
    if (searching())
        return;

    // Icons alone can be hard to tell apart, so name the group under the mouse straight away (tooltips take a moment).
    if (openGroup < 0)
    {
        const auto* group = index >= 0 ? &paletteGroups()[(size_t) index] : nullptr;
        list->setHint (group != nullptr ? group->name + "\n" + group->description + "\n\nClick to open it." : closedHint);
    }
    else
    {
        repaint (drawerHeader);
    }
}

void Palette::textEditorTextChanged (juce::TextEditor&)
{
    refresh();
    viewport.setViewPosition (0, 0);
}

void Palette::textEditorReturnKeyPressed (juce::TextEditor&)
{
    if (! searching())
        return;

    for (auto& e : list->getEntries())
    {
        if (! e.newParameter)
        {
            proc.applyItem (0, e.item, false);
            return;
        }
    }
}

void Palette::textEditorEscapeKeyPressed (juce::TextEditor&)
{
    search.setText ({}, true);
}

void Palette::mouseUp (const juce::MouseEvent& e)
{
    if (! drawerHeader.contains (e.getPosition()))
        return;

    if (searching())
    {
        search.setText ({}, true);
    }
    else
    {
        openGroup = -1;
        refresh();
    }
}

void Palette::paint (juce::Graphics& g)
{
    theme::drawPanel (g, getLocalBounds());
    g.setColour (theme::outline);
    g.drawVerticalLine (getWidth() - 1, 0.0f, (float) getHeight());
    theme::drawSectionTitle (g, getLocalBounds().reduced (10, 6).removeFromTop (theme::scaled (26)).removeFromLeft (theme::sectionTitleWidth ("Blocks") + 2), "Blocks");

    if (drawerHeader.isEmpty())
        return;

    const bool isSearching = searching();
    // With icon tiles, the header names the group under the mouse until it leaves the tiles.
    const bool preview = ! isSearching && tiles->isCompact() && hoveredTile >= 0 && hoveredTile != openGroup;
    const int shownGroup = preview ? hoveredTile : openGroup;
    const auto* group = ! isSearching && shownGroup >= 0 ? &paletteGroups()[(size_t) shownGroup] : nullptr;
    const auto colour = group != nullptr ? group->colour : theme::accentBlue;

    const auto r = drawerHeader.toFloat().reduced (0.5f);
    g.setColour (colour.withAlpha (preview ? 0.07f : 0.14f));
    theme::fillBox (g, r, 5.0f);
    g.setColour (colour.withAlpha (preview ? 0.3f : 0.45f));
    theme::strokeBox (g, r, 5.0f, 1.0f);

    auto area = drawerHeader.reduced (6, 0);
    const float iconSz = theme::scaled (14.0f);
    const auto iconArea = area.removeFromLeft (theme::scaled (16)).toFloat().withSizeKeepingCentre (iconSz, iconSz);
    area.removeFromLeft (6);

    auto action = area.removeFromRight (theme::scaled (42));
    g.setColour (theme::textDim);
    g.setFont (theme::font (11.0f));
    g.drawText (isSearching ? "clear" : preview ? "open" : "close", action, juce::Justification::centredRight, false);

    if (group != nullptr)
    {
        drawPaletteIcon (g, group->icon, iconArea, colour);
        g.setColour (preview ? colour : colour.brighter (0.3f));
        g.setFont (theme::font (12.5f, ! preview));
        g.drawText (preview ? group->name : group->name + "  (" + juce::String ((int) list->getEntries().size()) + ")", area,
                    juce::Justification::centredLeft, true);
    }
    else
    {
        drawSearchIcon (g, iconArea, colour);
        g.setColour (theme::text);
        g.setFont (theme::font (12.5f, true));
        g.drawText (juce::String (resultCount) + (resultCount == 1 ? " match" : " matches"), area, juce::Justification::centredLeft, true);
    }
}

void Palette::resized()
{
    auto area = getLocalBounds().reduced (8, 6);
    auto top = area.removeFromTop (theme::scaled (26));
    top.removeFromLeft (theme::sectionTitleWidth ("Blocks") + 10);
    search.setBounds (top);
    area.removeFromTop (6);

    const bool drawerOpen = searching() || openGroup >= 0;
    const int width = area.getWidth();
    const int namedHeight = tiles->heightFor (width, false);
    const int compactHeight = tiles->heightFor (width, true);
    const int hdrH = drawerHeaderHeight();

    // The tiles always stay fully on screen; with a group open they shrink to icons if the blocks would get too little room.
    const bool compact = drawerOpen ? area.getHeight() - namedHeight - 6 - hdrH - 4 < kMinDrawerHeight
                                    : namedHeight > area.getHeight();

    tiles->setBounds (area.removeFromTop (compact ? compactHeight : namedHeight));
    tiles->setCompact (compact);
    area.removeFromTop (6);

    if (drawerOpen)
    {
        drawerHeader = area.removeFromTop (hdrH);
        area.removeFromTop (4);
    }
    else
    {
        drawerHeader = {};
    }

    viewport.setBounds (area);
    list->setShowIntro (area.getHeight() >= kMinIntroListHeight);
    list->layout (viewport.getMaximumVisibleWidth());
}

} // namespace fd2
