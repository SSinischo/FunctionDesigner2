#include "HarmonicsView.h"

#include "ui/Theme.h"

namespace fd2
{

HarmonicsView::HarmonicsView (FD2Processor& p, HarmonicChannel ch) : proc (p), channel (ch)
{
    if (isPhaseView())
        setTooltip ("Harmonic phase (0-360 deg). Green: formula. Orange: selected drawn node.");
    else
        setTooltip ("Harmonic levels (dB). Green: formula. Orange: selected drawn node.");

    setMouseCursor (juce::MouseCursor::CrosshairCursor);
    proc.addListener (this);
    startTimerHz (30);
}

HarmonicsView::~HarmonicsView()
{
    proc.removeListener (this);
}

void HarmonicsView::setCollapsed (bool shouldCollapse)
{
    if (! isPhaseView() || shouldCollapse == isCollapsed())
        return;

    proc.uiPhaseCollapsed = shouldCollapse;
    if (onCollapsedChanged)
        onCollapsedChanged();
    resized();
    repaint();
}

float HarmonicsView::displayPosition() const
{
    const float live = proc.synth().liveFramePosition();
    return live >= 0.0f ? live : (float) proc.parameters().getRawParameterValue (ids::frame)->load();
}

void HarmonicsView::timerCallback()
{
    // Follow the frame slider and the playing note's frame modulation.
    if (isCollapsed())
        return;

    if (const auto r = proc.latestRender())
    {
        const int frame = r->frameIndex (displayPosition());
        if (frame != shownFrame)
            repaint();
    }
}

int HarmonicsView::collapsedHeight()
{
    return theme::scaled (kCollapsedHeight);
}

void HarmonicsView::resized()
{
    auto area = getLocalBounds().reduced (10, isCollapsed() ? 0 : 6);
    labelArea = area.removeFromLeft (juce::jmin (theme::scaled (120), area.getWidth() / 4));
    titleArea = isCollapsed() ? getLocalBounds() : labelArea.withHeight (theme::scaled (18)).expanded (4, 2);
    area.removeFromLeft (8);
    barsArea = area.withTrimmedTop (2).withTrimmedBottom (theme::scaled (13));
}

int HarmonicsView::barAt (int x) const
{
    const float w = (float) barsArea.getWidth() / kBars;
    return juce::jlimit (0, kBars - 1, (int) ((float) (x - barsArea.getX()) / w));
}

float HarmonicsView::valueAt (int y) const
{
    const float v = juce::jlimit (0.0f, 1.0f, (float) (barsArea.getBottom() - y) / (float) barsArea.getHeight());
    return snapQuarters ? std::round (v * 4.0f) / 4.0f : v;
}

bool HarmonicsView::canDrawBar (int bar) const noexcept
{
    // Harmonic numbers start at 1, so bar 0 (the fundamental) is odd.
    const bool evenHarmonic = (bar + 1) % 2 == 0;
    return ! ((evenOnly && ! evenHarmonic) || (oddOnly && evenHarmonic));
}

float HarmonicsView::storedValue (int bar, float shown) const noexcept
{
    return scaleByHarmonic && ! isPhaseView() ? shown / (float) (bar + 1) : shown;
}

float HarmonicsView::shownValue (int bar, float stored) const noexcept
{
    return scaleByHarmonic && ! isPhaseView() ? juce::jmin (1.0f, stored * (float) (bar + 1)) : stored;
}

namespace
{
    // Derived harmonics (computed from the formula) and drawn harmonics (a drawn node's drawing).
    juce::Colour derivedColour() { return theme::accent; }
    juce::Colour drawnColour() { return theme::warning; }

    juce::String degreeSign() { return juce::String::fromUTF8 ("\xc2\xb0"); }

    void drawLegendSwatch (juce::Graphics& g, juce::Rectangle<int> row, juce::Colour colour, const juce::String& text)
    {
        const int sz = theme::scaled (8);
        g.setColour (colour);
        theme::fillBox (g, row.removeFromLeft (sz).withSizeKeepingCentre (sz, sz).toFloat(), 2.0f);
        row.removeFromLeft (5);
        g.setFont (theme::font (11.0f));
        g.drawText (text, row, juce::Justification::centredLeft, true);
    }

    using theme::drawDisclosure;
}

void HarmonicsView::paintTitle (juce::Graphics& g, juce::Rectangle<int>& labels)
{
    auto row = labels.removeFromTop (theme::scaled (18));
    if (isPhaseView())
    {
        drawDisclosure (g, row.removeFromLeft (theme::scaled (12)).toFloat(), true, theme::textDim);
        row.removeFromLeft (3);
        theme::drawSectionTitle (g, row, "Phase", {}, false);
    }
    else
    {
        theme::drawSectionTitle (g, row, "Harmonics");
    }
}

void HarmonicsView::paintCollapsed (juce::Graphics& g)
{
    auto row = getLocalBounds().reduced (10, 0);
    drawDisclosure (g, row.removeFromLeft (theme::scaled (12)).toFloat(), false, theme::textDim);
    row.removeFromLeft (3);
    theme::drawSectionTitle (g, row.removeFromLeft (theme::sectionTitleWidth ("Phase", false) + theme::scaled (4)), "Phase", {}, false);
    g.setColour (theme::textFaint);
    g.setFont (theme::font (10.5f));
    g.drawText ("click to expand", row, juce::Justification::centredLeft, true);
}

void HarmonicsView::paint (juce::Graphics& g)
{
    theme::drawPanel (g, getLocalBounds());

    if (isCollapsed())
    {
        paintCollapsed (g);
        return;
    }

    if (const auto* drawnNode = proc.selectedDrawnNode())
        paintDrawn (g, *drawnNode);
    else
        paintDerived (g, displayPosition());

    const float barW = (float) barsArea.getWidth() / kBars;
    g.setColour (theme::textFaint);
    g.setFont (theme::font (10.0f));
    const float numW = theme::scaled (24.0f), numH = theme::scaled (12.0f);
    for (int h : { 1, 8, 16, 24, 32, 40, 48, 56, 64 })
        g.drawText (juce::String (h), juce::Rectangle<float> (barsArea.getX() + (h - 1) * barW, (float) barsArea.getBottom() + 1.0f, numW, numH),
                    juce::Justification::centredLeft);

    paintHover (g);
}

void HarmonicsView::paintHover (juce::Graphics& g)
{
    if (hoverBar < 0 || hoverBar >= kBars)
        return;

    const float barW = (float) barsArea.getWidth() / kBars;
    const auto column = juce::Rectangle<float> (barsArea.getX() + (float) hoverBar * barW, (float) barsArea.getY(),
                                                barW, (float) barsArea.getHeight());
    const auto active = theme::accentBlue;

    // The column, lit.
    g.setColour (active.withAlpha (drawing ? 0.16f : 0.1f));
    g.fillRect (column);
    g.setColour (active.withAlpha (0.7f));
    g.fillRect (column.getX(), column.getBottom() - 1.0f, column.getWidth(), 2.0f);

    // The tag under it: harmonic number and value, over the axis numbers.
    const auto numberFont = theme::font (11.0f, true);
    const auto valueFont = theme::mono (10.5f);
    const juce::String number (hoverBar + 1);
    const float numberW = juce::GlyphArrangement::getStringWidth (numberFont, number);
    const float valueW = hoverValue.isEmpty() ? 0.0f : juce::GlyphArrangement::getStringWidth (valueFont, hoverValue) + 6.0f;
    const float pad = theme::scaled (10.0f);
    const float w = numberW + valueW + (valueW > 0.0f ? theme::scaled (14.0f) : pad), h = theme::scaled (13.0f);
    const float x = juce::jlimit ((float) barsArea.getX() - 4.0f, (float) barsArea.getRight() + 4.0f - w, column.getCentreX() - (numberW + pad) * 0.5f);
    const auto tag = juce::Rectangle<float> (x, (float) barsArea.getBottom() + 1.0f, w, h);

    g.setColour (theme::panel);
    g.fillRect (tag.expanded (2.0f, 0.0f));
    g.setColour (active);
    theme::fillBox (g, tag, h * 0.5f);
    g.setColour (active.contrasting (0.85f));
    g.setFont (numberFont);
    g.drawText (number, tag.withWidth (numberW + pad), juce::Justification::centred, false);
    if (valueW > 0.0f)
    {
        g.setColour (active.contrasting (0.85f).withAlpha (0.85f));
        g.setFont (valueFont);
        g.drawText (hoverValue, tag.withTrimmedLeft (numberW + theme::scaled (13.0f)).withTrimmedRight (4.0f), juce::Justification::centredLeft, false);
    }
}

void HarmonicsView::setHoverBar (int bar)
{
    if (bar != hoverBar)
    {
        hoverBar = bar;
        repaint();
    }
}

void HarmonicsView::paintGrid (juce::Graphics& g)
{
    if (! isPhaseView())
        return;

    // 90, 180 and 270 degrees.
    g.setFont (theme::font (9.5f));
    for (int q = 1; q <= 3; ++q)
    {
        const float y = (float) barsArea.getBottom() - (float) barsArea.getHeight() * (float) q / 4.0f;
        g.setColour (theme::outline.withAlpha (q == 2 ? 0.9f : 0.5f));
        g.drawHorizontalLine ((int) y, (float) barsArea.getX(), (float) barsArea.getRight());
        if (barsArea.getHeight() >= 44)
        {
            g.setColour (theme::textFaint.withAlpha (0.8f));
            const float dw = theme::scaled (32.0f), dh = theme::scaled (10.0f);
            g.drawText (juce::String (q * 90) + degreeSign(),
                        juce::Rectangle<float> ((float) barsArea.getRight() - dw - 2.0f, y - dh - 1.0f, dw, dh),
                        juce::Justification::centredRight);
        }
    }
}

void HarmonicsView::paintDerived (juce::Graphics& g, float position)
{
    const auto r = proc.latestRender();

    // Labels on the left: title, what the bars are, frame, how to draw.
    {
        auto labels = labelArea;
        paintTitle (g, labels);
        if (labels.getHeight() >= theme::scaled (12))
            drawLegendSwatch (g, labels.removeFromTop (theme::scaled (15)), derivedColour(), "from the formula");

        if (labels.getHeight() >= theme::scaled (13))
        {
            g.setFont (theme::font (11.0f));
            g.setColour (theme::textDim);
            juce::String where = "frame " + juce::String (position, 2);
            if (r != nullptr && ! r->usesFrame)
                where << " (all frames alike)";
            const int frameLines = labels.getHeight() >= theme::scaled (26) ? 2 : 1;
            g.drawFittedText (where, labels.removeFromTop (juce::jmin (labels.getHeight(), theme::scaled (frameLines == 2 ? 28 : 14))),
                              juce::Justification::topLeft, frameLines);
        }

        if (labels.getHeight() >= theme::scaled (13))
        {
            g.setColour (theme::textFaint);
            g.setFont (theme::font (10.5f));
            g.drawFittedText ("click: copy / draw new\nright-click: options",
                              labels, juce::Justification::topLeft, juce::jmax (1, labels.getHeight() / juce::jmax (1, theme::scaled (12))));
        }
    }

    theme::drawPlotBackground (g, barsArea.toFloat().expanded (4.0f, 3.0f), 5.0f);
    paintGrid (g);

    if (r == nullptr || r->viewHarmonics.size() < (size_t) r->numFrames * kViewHarmonics
        || r->viewPhases.size() < (size_t) r->numFrames * kViewHarmonics)
        return;

    const float barW = (float) barsArea.getWidth() / kBars;
    const int frame = r->frameIndex (position);
    shownFrame = frame;
    const float* mags = r->viewHarmonics.data() + (size_t) frame * kViewHarmonics;
    const float* phases = r->viewPhases.data() + (size_t) frame * kViewHarmonics;

    // One scale for the whole wavetable, so moving the frame shows real level changes.
    float peak = 1.0e-9f;
    for (int f = 0; f < r->numFrames; ++f)
    {
        const float* m = r->viewHarmonics.data() + (size_t) f * kViewHarmonics;
        for (int h = 0; h < kBars; ++h)
            peak = juce::jmax (peak, m[h]);
    }

    juce::ignoreUnused (barW);
    std::vector<theme::SpectrumBar> bars ((size_t) kBars);
    for (int h = 0; h < kBars; ++h)
    {
        const float db = juce::Decibels::gainToDecibels (mags[h] / peak, -60.0f);
        const float loudness = (db + 60.0f) / 60.0f;
        if (loudness <= 0.01f)
            continue;

        // Phases: the bar's height is the phase; quiet harmonics (whose phase hardly matters) are dimmer.
        const float height = isPhaseView() ? juce::jmax (1.5f / (float) barsArea.getHeight(), phases[h]) : loudness;
        const float alpha = h % 2 == 0 ? 0.85f : 0.65f;
        bars[(size_t) h] = { height, loudness, isPhaseView() ? alpha * (0.35f + 0.65f * loudness) : alpha };
    }
    if (hoverBar >= 0 && hoverBar < kBars)
    {
        const float db = juce::Decibels::gainToDecibels (mags[hoverBar] / peak, -60.0f);
        hoverValue = isPhaseView() ? juce::String (juce::roundToInt (phases[hoverBar] * 360.0f)) + degreeSign()
                                   : (db <= -59.9f ? juce::String ("off") : juce::String (db, 1) + " dB");
    }
    theme::drawSpectrum (g, barsArea.toFloat(), bars, derivedColour());
}

void HarmonicsView::paintDrawn (juce::Graphics& g, const Node& drawnNode)
{
    const auto& values = isPhaseView() ? drawnNode.phases : drawnNode.levels;

    // Labels on the left: title, what the bars are, how to edit.
    {
        auto labels = labelArea;
        paintTitle (g, labels);
        if (labels.getHeight() >= theme::scaled (12))
            drawLegendSwatch (g, labels.removeFromTop (theme::scaled (15)), drawnColour(), "drawn (this node)");

        if (labels.getHeight() >= theme::scaled (13))
        {
            g.setFont (theme::font (11.0f));
            g.setColour (theme::textDim);
            const int descLines = labels.getHeight() >= theme::scaled (26) ? 2 : 1;
            g.drawFittedText (isPhaseView() ? juce::String ("0 to 360") + degreeSign() + ", every frame"
                                            : juce::String ("same at every frame"),
                              labels.removeFromTop (juce::jmin (labels.getHeight(), theme::scaled (descLines == 2 ? 28 : 14))),
                              juce::Justification::topLeft, descLines);
        }

        if (labels.getHeight() >= theme::scaled (13))
        {
            g.setColour (theme::textFaint);
            g.setFont (theme::font (10.5f));
            g.drawFittedText ("drag: draw\nright-click: options", labels, juce::Justification::topLeft,
                              juce::jmax (1, labels.getHeight() / juce::jmax (1, theme::scaled (12))));
        }
    }

    // A warm-tinted, outlined field so it's clear you are editing a drawing, not looking at the formula's output.
    const auto field = barsArea.toFloat().expanded (4.0f, 3.0f);
    theme::drawPlotBackground (g, field, 5.0f);
    g.setColour (drawnColour().withAlpha (0.06f));
    theme::fillBox (g, field, 5.0f);
    g.setColour (drawnColour().withAlpha (0.45f));
    theme::strokeBox (g, field.reduced (0.5f), 5.0f, 1.0f);
    paintGrid (g);

    // Bars you can't draw on (even/odd only) are shaded.
    const float barW = (float) barsArea.getWidth() / kBars;
    if (evenOnly || oddOnly)
    {
        g.setColour (theme::background.withAlpha (0.55f));
        for (int h = 0; h < kBars; ++h)
            if (! canDrawBar (h))
                g.fillRect (juce::Rectangle<float> (barsArea.getX() + h * barW, (float) barsArea.getY(), barW, (float) barsArea.getHeight()));
    }

    bool any = false;

    std::vector<theme::SpectrumBar> bars ((size_t) kBars);
    for (int h = 0; h < kBars; ++h)
    {
        const float stored = h < (int) values.size() ? values[(size_t) h] : 0.0f;
        const bool audible = h < (int) drawnNode.levels.size() && drawnNode.levels[(size_t) h] > 0.0f;
        any = any || stored > 0.0f;

        float height = shownValue (h, stored);
        if (isPhaseView())
        {
            // Show every harmonic the node plays, even at 0 degrees, so you can see where to draw.
            if (! audible && stored <= 0.0f)
                continue;
            height = juce::jmax (1.5f / (float) barsArea.getHeight(), height);
        }
        else if (stored <= 0.0f)
        {
            continue;
        }

        const float alpha = (h % 2 == 0 ? 0.85f : 0.65f) * (isPhaseView() && ! audible ? 0.4f : 1.0f);
        bars[(size_t) h] = { height, height, alpha };
    }
    if (hoverBar >= 0 && hoverBar < kBars)
    {
        const float stored = hoverBar < (int) values.size() ? values[(size_t) hoverBar] : 0.0f;
        hoverValue = isPhaseView() ? juce::String (juce::roundToInt (stored * 360.0f)) + degreeSign()
                                   : (stored <= 0.0f ? juce::String ("off")
                                                     : juce::String (juce::Decibels::gainToDecibels (stored, -96.0f), 1) + " dB");
    }
    theme::drawSpectrum (g, barsArea.toFloat(), bars, drawnColour(), false);

    if (! any && barsArea.getHeight() >= 24)
    {
        g.setColour (drawnColour().withAlpha (0.7f));
        g.setFont (theme::font (12.0f));
        g.drawText (isPhaseView() ? "All phases 0" + degreeSign() : juce::String ("Nothing drawn"),
                    barsArea, juce::Justification::centred, true);
    }
}

void HarmonicsView::drawAt (juce::Point<int> p)
{
    const int bar = barAt (p.x);
    const float value = valueAt (p.y);

    auto set = [this] (int b, float v)
    {
        if (canDrawBar (b))
            proc.setDrawn (b, storedValue (b, v));
    };

    if (lastBar < 0)
    {
        set (bar, value);
    }
    else
    {
        // Fill every bar between the last point and this one so fast drags leave no gaps.
        const int step = bar >= lastBar ? 1 : -1;
        for (int b = lastBar; ; b += step)
        {
            const float t = bar == lastBar ? 1.0f : (float) (b - lastBar) / (float) (bar - lastBar);
            const float v = lastValue + t * (value - lastValue);
            set (b, snapQuarters ? std::round (v * 4.0f) / 4.0f : v);
            if (b == bar)
                break;
        }
    }

    lastBar = bar;
    lastValue = value;
}

void HarmonicsView::showMenu (int bar)
{
    const bool phases = isPhaseView();
    const bool hasNode = proc.selectedDrawnNode() != nullptr;
    const juce::String n (bar + 1);

    // Without a drawn node, level commands that make something add a new drawn node (as drawing does).
    auto enabled = [&] (HarmonicOp op) { return hasNode || (! phases && harmonicOpGenerates (op)); };

    struct Entry { HarmonicOp op; juce::String label; };
    const Entry entries[] = {
        { HarmonicOp::ClearAll, phases ? "Clear All (all phases to 0" + degreeSign() + ")" : "Clear All" },
        { HarmonicOp::ClearHigh, "Clear HF (Harmonic " + n + " to End)" },
        { HarmonicOp::ClearLow, "Clear LF (Start to Harmonic " + n + ")" },
        { HarmonicOp::GenerateSaw, "Generate Saw" },
        { HarmonicOp::RandomizeLow, "Randomize Low " + n + " Bins" },
        { HarmonicOp::RandomizeLowHalf, "Randomize Low " + n + " Bins (with Half)" },
        { HarmonicOp::RandomizeAll, "Randomize All" },
        { HarmonicOp::RandomGaps, "Create Random Series Gaps" },
        { HarmonicOp::ProgressiveFade, "Progressive Fade" },
        { HarmonicOp::OctaveUp, "Shift Octave Up" },
        { HarmonicOp::OctaveDown, "Shift Octave Down" },
        { HarmonicOp::RepeatGroup, "Repeat Bin Group (Start to Harmonic " + n + ")" },
    };

    juce::PopupMenu m;
    if (! hasNode)
        m.addSectionHeader (phases ? "No drawn node selected" : "No drawn node: creates one");

    for (size_t i = 0; i < std::size (entries); ++i)
    {
        m.addItem ((int) i + 1, entries[i].label, enabled (entries[i].op));
        if (entries[i].op == HarmonicOp::ClearLow || entries[i].op == HarmonicOp::GenerateSaw
            || entries[i].op == HarmonicOp::RandomGaps || entries[i].op == HarmonicOp::OctaveDown)
            m.addSeparator();
    }

    m.addSeparator();
    m.addItem (101, "Draw Even Harmonics Only", true, evenOnly);
    m.addItem (102, "Draw Odd Harmonics Only", true, oddOnly);
    m.addItem (103, "Snap Vertical Draw to Quarters", true, snapQuarters);
    if (! phases)
        m.addItem (104, "Scale Freq Values by Bin Index", true, scaleByHarmonic);

    if (phases)
    {
        m.addSeparator();
        m.addItem (110, "Hide Phase Strip");
    }

    juce::Component::SafePointer<HarmonicsView> safe (this);
    std::vector<HarmonicOp> ops;
    for (auto& e : entries)
        ops.push_back (e.op);

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [safe, ops, bar] (int r)
    {
        if (safe == nullptr || r == 0)
            return;

        auto& self = *safe;
        switch (r)
        {
            case 101: self.evenOnly = ! self.evenOnly; if (self.evenOnly) self.oddOnly = false; break;
            case 102: self.oddOnly = ! self.oddOnly; if (self.oddOnly) self.evenOnly = false; break;
            case 103: self.snapQuarters = ! self.snapQuarters; break;
            case 104: self.scaleByHarmonic = ! self.scaleByHarmonic; break;
            case 110: self.setCollapsed (true); break;
            default:
                if (r >= 1 && r <= (int) ops.size())
                    self.proc.applyHarmonicOperation (self.channel, ops[(size_t) r - 1], bar,
                                                      (uint32_t) juce::Random::getSystemRandom().nextInt());
                break;
        }
        self.repaint();
    });
}

void HarmonicsView::showNewMenu()
{
    // The selected node's harmonics at the shown frame, as a drawn node's levels and phases.
    std::vector<float> levels, phases;
    if (const auto r = proc.latestRender();
        r != nullptr && r->viewHarmonics.size() >= (size_t) r->numFrames * kViewHarmonics
            && r->viewPhases.size() >= (size_t) r->numFrames * kViewHarmonics)
    {
        const int frame = r->frameIndex (displayPosition());
        const float* mags = r->viewHarmonics.data() + (size_t) frame * kViewHarmonics;
        const float* phs = r->viewPhases.data() + (size_t) frame * kViewHarmonics;

        // Drawn levels top out at 1: scale down (keeping the shape) when louder.
        float peak = 0.0f;
        for (int h = 0; h < kDrawnHarmonics; ++h)
            peak = juce::jmax (peak, mags[h]);

        if (peak > 1.0e-6f)
        {
            const float scale = peak > 1.0f ? 1.0f / peak : 1.0f;
            levels.assign ((size_t) kDrawnHarmonics, 0.0f);
            phases.assign ((size_t) kDrawnHarmonics, 0.0f);
            for (int h = 0; h < kDrawnHarmonics; ++h)
            {
                if (mags[h] < peak * 1.0e-5f) // below -100 dB: silence
                    continue;
                levels[(size_t) h] = juce::jlimit (0.0f, 1.0f, mags[h] * scale);
                phases[(size_t) h] = phs[h];
            }
        }
    }

    const bool canCopy = ! levels.empty();
    juce::PopupMenu m;
    m.addItem (1, "Copy Harmonics", canCopy);
    m.addItem (2, "Draw New");

    juce::Component::SafePointer<HarmonicsView> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(),
                     [safe, levels = std::move (levels), phases = std::move (phases)] (int r) mutable
    {
        if (safe == nullptr || r == 0)
            return;

        if (r == 1)
            safe->proc.addDrawnNodeWith (std::move (levels), std::move (phases));
        else
            safe->proc.addDrawnNodeWith ({}, {});
        safe->repaint();
    });
}

void HarmonicsView::mouseMove (const juce::MouseEvent& e)
{
    const bool overTitle = isPhaseView() && titleArea.contains (e.getPosition());
    setMouseCursor (overTitle ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::CrosshairCursor);
    const bool overBars = ! isCollapsed() && barsArea.expanded (4, 4).withTrimmedBottom (-10).contains (e.getPosition());
    setHoverBar (overBars ? barAt (e.x) : -1);
}

void HarmonicsView::mouseExit (const juce::MouseEvent&)
{
    if (! drawing)
        setHoverBar (-1);
}

void HarmonicsView::mouseDown (const juce::MouseEvent& e)
{
    if (isCollapsed())
    {
        setCollapsed (false);
        return;
    }

    if (e.mods.isPopupMenu())
    {
        showMenu (barAt (e.x));
        return;
    }

    if (isPhaseView() && titleArea.contains (e.getPosition()))
    {
        setCollapsed (true);
        return;
    }

    // No drawn node to draw on: offer to copy these harmonics into a new one, or start an empty one.
    if (proc.selectedDrawnNode() == nullptr)
    {
        if (barsArea.expanded (4, 4).contains (e.getPosition()))
            showNewMenu();
        return;
    }

    drawing = true;
    lastBar = -1;
    proc.beginDrawing (channel);
    drawAt (e.getPosition());
    setHoverBar (barAt (e.x));
    repaint();
}

void HarmonicsView::mouseDrag (const juce::MouseEvent& e)
{
    if (drawing)
    {
        drawAt (e.getPosition());
        setHoverBar (barAt (e.x));
    }
}

void HarmonicsView::mouseUp (const juce::MouseEvent&)
{
    if (! drawing)
        return;

    drawing = false;
    lastBar = -1;
    proc.endDrawing();
    if (! getLocalBounds().contains (getMouseXYRelative()))
        setHoverBar (-1);
    repaint();
}

} // namespace fd2
