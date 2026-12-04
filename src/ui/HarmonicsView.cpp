#include "HarmonicsView.h"

#include "ui/Prompt.h"
#include "ui/Theme.h"

#include <algorithm>

namespace fd2
{

std::vector<int> HarmonicsView::parseHarmonicList (const juce::String& text)
{
    std::vector<int> out;
    auto add = [&out] (int h)
    {
        if (h >= 1 && h <= kDrawnHarmonics && std::find (out.begin(), out.end(), h) == out.end())
            out.push_back (h);
    };

    for (auto token : juce::StringArray::fromTokens (text, " ,;", ""))
    {
        token = token.trim();
        if (token.isEmpty())
            continue;

        // A range: "1-6" is 1, 2, 3, 4, 5 and 6.
        if (const int dash = token.indexOfChar ('-'); dash > 0)
        {
            const int a = token.substring (0, dash).getIntValue(), b = token.substring (dash + 1).getIntValue();
            if (a >= 1 && b >= a)
                for (int h = a; h <= juce::jmin (b, kDrawnHarmonics); ++h)
                    add (h);
            continue;
        }

        if (token.containsOnly ("0123456789"))
            add (token.getIntValue());
    }

    return out;
}

juce::String HarmonicsView::harmonicListText (const std::vector<float>& levels)
{
    // Runs of three or more as ranges: "1-6 9 12".
    juce::StringArray parts;
    const int n = (int) levels.size();
    for (int h = 0; h < n; )
    {
        if (levels[(size_t) h] <= 0.0f)
        {
            ++h;
            continue;
        }
        int end = h;
        while (end + 1 < n && levels[(size_t) end + 1] > 0.0f)
            ++end;
        if (end - h >= 2)
            parts.add (juce::String (h + 1) + "-" + juce::String (end + 1));
        else
            for (int k = h; k <= end; ++k)
                parts.add (juce::String (k + 1));
        h = end + 1;
    }
    return parts.joinIntoString (" ");
}

HarmonicsView::HarmonicsView (FD2Processor& p, HarmonicChannel ch) : proc (p), channel (ch)
{
    if (isPhaseView())
        setTooltip ("Harmonic phase (0-360 deg): formula, or the selected drawn node. Wheel: scroll. Ctrl+wheel: grid.");
    else
        setTooltip ("Harmonic levels: formula, or the selected drawn node. Wheel: scroll. Ctrl+wheel: grid.");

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

    // The other strip changed the shared grid.
    if (gridStep() != shownStep || gridStart() != shownStart)
    {
        repaint();
        return;
    }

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

    // The grid control: a row under the title, when there's room for it.
    gridMinus = gridChip = gridPlus = {};
    auto labels = labelArea.withTrimmedTop (theme::scaled (18) + 1);
    if (! isCollapsed() && labels.getHeight() >= theme::scaled (16))
    {
        auto row = labels.removeFromTop (theme::scaled (16)).withWidth (juce::jmin (labels.getWidth(), theme::scaled (96)));
        gridMinus = row.removeFromLeft (theme::scaled (18));
        gridPlus = row.removeFromRight (theme::scaled (18));
        gridChip = row.reduced (2, 0);
    }
}

int HarmonicsView::barAt (int x) const
{
    const float w = (float) barsArea.getWidth() / kBars;
    return juce::jlimit (0, kBars - 1, (int) ((float) (x - barsArea.getX()) / w));
}

namespace
{
    bool isGridStep (int step) noexcept
    {
        for (int s : HarmonicsView::kGridSteps)
            if (s == step)
                return true;
        return false;
    }

    // The first bar is at 0 (the DC, never drawn) only on grids coarser than 1x, so harmonic 1 still shows.
    int minGridStart (int step) noexcept { return step > kHarmonicTicks ? 0 : step; }
    int maxGridStart (int step, int bars) noexcept
    {
        return juce::jmax (minGridStart (step), (kMaxHarmonicTick - (bars - 1) * step) / step * step);
    }
}

juce::String HarmonicsView::positionText (int tick)
{
    if (tick % kHarmonicTicks == 0)
        return juce::String (tick / kHarmonicTicks);

    auto text = juce::String ((double) tick / kHarmonicTicks, 5);
    while (text.endsWithChar ('0'))
        text = text.dropLastCharacters (1);
    return text;
}

juce::String HarmonicsView::stepText (int step)
{
    return step >= kHarmonicTicks ? juce::String (step / kHarmonicTicks) + "x" : "1/" + juce::String (kHarmonicTicks / step) + "x";
}

int HarmonicsView::gridStep() const noexcept
{
    const int step = proc.uiHarmonicStep.load();
    return isGridStep (step) ? step : kHarmonicTicks;
}

int HarmonicsView::gridStart() const noexcept
{
    const int step = gridStep();
    const int start = proc.uiHarmonicStart.load() / step * step;
    return juce::jlimit (minGridStart (step), maxGridStart (step, kBars), start);
}

float HarmonicsView::xForTick (int tick) const noexcept
{
    const float barW = (float) barsArea.getWidth() / kBars;
    return (float) barsArea.getX() + ((float) (tick - gridStart()) / (float) gridStep() + 0.5f) * barW;
}

int HarmonicsView::harmonicsInView() const noexcept
{
    return juce::jlimit (1, kDrawnHarmonics, tickAt (kBars - 1) / kHarmonicTicks);
}

void HarmonicsView::setGrid (int step, int start)
{
    if (! isGridStep (step))
        return;

    start = juce::jlimit (minGridStart (step), maxGridStart (step, kBars), start / step * step);
    proc.uiHarmonicStep = step;
    proc.uiHarmonicStart = start;
    repaint();
}

void HarmonicsView::setGridStep (int step)
{
    const int oldStep = gridStep(), oldStart = gridStart();
    if (step == oldStep || ! isGridStep (step))
        return;

    // Keep the harmonic last drawn or clicked where it is on screen; if it's out of view, keep the middle.
    int anchor = proc.uiHarmonicAnchor.load();
    float bar = (float) (anchor - oldStart) / (float) oldStep;
    if (bar < 0.0f || bar > (float) (kBars - 1))
    {
        bar = (float) (kBars / 2);
        anchor = oldStart + (kBars / 2) * oldStep;
    }

    setGrid (step, juce::roundToInt (((float) anchor - bar * (float) step) / (float) step) * step);
    proc.setStatus ("Grid " + stepText (step));
}

void HarmonicsView::scrollBars (int bars)
{
    if (bars != 0)
        setGrid (gridStep(), gridStart() + bars * gridStep());
}

void HarmonicsView::setAnchor (int bar)
{
    proc.uiHarmonicAnchor = tickAt (juce::jlimit (0, kBars - 1, bar));
}

void HarmonicsView::showGridMenu()
{
    juce::PopupMenu m;
    m.addSectionHeader ("Grid");
    for (int i = 0; i < (int) std::size (kGridSteps); ++i)
        m.addItem (i + 1, stepText (kGridSteps[i]), true, kGridSteps[i] == gridStep());

    juce::Component::SafePointer<HarmonicsView> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [safe] (int r)
    {
        if (safe != nullptr && r >= 1 && r <= (int) std::size (kGridSteps))
            safe->setGridStep (kGridSteps[r - 1]);
    });
}

float HarmonicsView::valueAt (int y) const
{
    const float v = juce::jlimit (0.0f, 1.0f, (float) (barsArea.getBottom() - y) / (float) barsArea.getHeight());
    return snapQuarters ? std::round (v * 4.0f) / 4.0f : v;
}

bool HarmonicsView::canDrawAt (int tick) const noexcept
{
    if (tick <= 0 || tick > kMaxHarmonicTick)
        return false;
    if (! evenOnly && ! oddOnly)
        return true;

    // Even or odd only: whole harmonics only.
    const bool whole = tick % kHarmonicTicks == 0;
    const bool evenHarmonic = whole && (tick / kHarmonicTicks) % 2 == 0;
    return whole && ! ((evenOnly && ! evenHarmonic) || (oddOnly && evenHarmonic));
}

float HarmonicsView::storedValue (int tick, float shown) const noexcept
{
    const float harmonic = (float) tick / kHarmonicTicks;
    return scaleByHarmonic && ! isPhaseView() ? juce::jmin (1.0f, shown / harmonic) : shown;
}

float HarmonicsView::shownValue (int tick, float stored) const noexcept
{
    const float harmonic = (float) tick / kHarmonicTicks;
    return scaleByHarmonic && ! isPhaseView() ? juce::jmin (1.0f, stored * harmonic) : stored;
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

    /** The line under the legend: it takes a second line only when it needs one, leaving the help below its room. */
    void drawStateLine (juce::Graphics& g, juce::Rectangle<int>& labels, const juce::String& text)
    {
        const bool wraps = labels.getHeight() >= theme::scaled (26)
                        && juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), text) * 0.85f > (float) labels.getWidth();
        g.drawFittedText (text, labels.removeFromTop (juce::jmin (labels.getHeight(), theme::scaled (wraps ? 28 : 14))),
                          juce::Justification::topLeft, wraps ? 2 : 1, 0.85f);
    }

    /** The help at the bottom of the labels: only the lines that fit whole. */
    void drawHelpLines (juce::Graphics& g, juce::Rectangle<int> labels, std::initializer_list<const char*> lines)
    {
        const int lineHeight = theme::scaled (11);
        for (auto* line : lines)
        {
            if (labels.getHeight() < lineHeight)
                break;
            g.drawFittedText (line, labels.removeFromTop (lineHeight), juce::Justification::centredLeft, 1, 0.85f);
        }
    }

    /** The loudest harmonic in the whole wavetable: the view's full height, so moving the frame shows real level changes. */
    float viewPeak (const RenderResult& r)
    {
        float peak = 1.0e-9f;
        const size_t n = juce::jmin (r.viewHarmonics.size(), (size_t) r.numFrames * kViewHarmonics);
        for (size_t i = 0; i < n; ++i)
            peak = juce::jmax (peak, r.viewHarmonics[i]);
        return peak;
    }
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

void HarmonicsView::paintGridControl (juce::Graphics& g, juce::Rectangle<int>& labels)
{
    if (gridChip.isEmpty())
        return;

    labels.removeFromTop (gridChip.getBottom() - labels.getY() + 2);
    const int step = gridStep();
    const auto dim = theme::textDim;

    auto drawArrow = [&] (juce::Rectangle<int> r, const juce::String& text, bool enabled)
    {
        g.setColour (enabled ? dim : theme::textFaint.withAlpha (0.4f));
        g.setFont (theme::font (13.0f, true));
        g.drawText (text, r, juce::Justification::centred, false);
    };
    drawArrow (gridMinus, juce::String::fromUTF8 ("\xe2\x88\x92"), step != kGridSteps[std::size (kGridSteps) - 1]);
    drawArrow (gridPlus, "+", step != kGridSteps[0]);

    g.setColour (theme::outline.withAlpha (0.8f));
    theme::strokeBox (g, gridChip.toFloat().reduced (0.5f), (float) gridChip.getHeight() * 0.5f, 1.0f);
    g.setColour (step == kHarmonicTicks ? dim : theme::accentBlue);
    g.setFont (theme::mono (10.5f));
    g.drawText (stepText (step), gridChip, juce::Justification::centred, false);
}

void HarmonicsView::paintAxis (juce::Graphics& g)
{
    const float barW = (float) barsArea.getWidth() / kBars;
    const int step = gridStep();
    g.setColour (theme::textFaint);
    g.setFont (theme::font (10.0f));
    const float numW = theme::scaled (40.0f), numH = theme::scaled (12.0f);

    // The first bar, then every 8th grid position (1x: 1, 8, 16, ...), never crowded.
    int lastLabelled = -100;
    for (int b = 0; b < kBars; ++b)
    {
        const int tick = tickAt (b);
        if ((b != 0 && (tick / step) % 8 != 0) || b - lastLabelled < 5)
            continue;
        g.drawText (positionText (tick), juce::Rectangle<float> (barsArea.getX() + (float) b * barW, (float) barsArea.getBottom() + 1.0f, numW, numH),
                    juce::Justification::centredLeft);
        lastLabelled = b;
    }

    // Where the view is among all the harmonics, when it can scroll.
    const int minStart = minGridStart (step), maxStart = maxGridStart (step, kBars);
    if (maxStart > minStart)
    {
        const float span = (float) (kMaxHarmonicTick - minStart);
        const auto track = juce::Rectangle<float> ((float) barsArea.getX(), (float) barsArea.getY() - 3.0f, (float) barsArea.getWidth(), 2.0f);
        const float x0 = (float) (gridStart() - minStart) / span, x1 = (float) (tickAt (kBars - 1) - minStart) / span;
        g.setColour (theme::outline.withAlpha (0.5f));
        g.fillRect (track);
        g.setColour (theme::accentBlue.withAlpha (0.7f));
        g.fillRect (track.withX (track.getX() + x0 * track.getWidth()).withWidth (juce::jmax (3.0f, (x1 - x0) * track.getWidth())));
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

    shownStep = gridStep();
    shownStart = gridStart();
    paintAxis (g);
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
    const auto number = positionText (tickAt (hoverBar));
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
        paintGridControl (g, labels);
        if (labels.getHeight() >= theme::scaled (12))
            drawLegendSwatch (g, labels.removeFromTop (theme::scaled (15)), derivedColour(), "from the formula");

        if (labels.getHeight() >= theme::scaled (13))
        {
            g.setFont (theme::font (11.0f));
            g.setColour (theme::textDim);
            juce::String where = "frame " + juce::String (position, 2);
            if (r != nullptr && ! r->usesFrame)
                where << " (all frames alike)";
            drawStateLine (g, labels, where);
        }

        g.setColour (theme::textFaint);
        g.setFont (theme::font (10.5f));
        drawHelpLines (g, labels, { "click: copy / draw new", "right-click: options" });
    }

    theme::drawPlotBackground (g, barsArea.toFloat().expanded (4.0f, 3.0f), 5.0f);
    paintGrid (g);

    if (r == nullptr || r->viewHarmonics.size() < (size_t) r->numFrames * kViewHarmonics
        || r->viewPhases.size() < (size_t) r->numFrames * kViewHarmonics)
        return;

    const int frame = r->frameIndex (position);
    shownFrame = frame;
    const float* mags = r->viewHarmonics.data() + (size_t) frame * kViewHarmonics;
    const float* phases = r->viewPhases.data() + (size_t) frame * kViewHarmonics;
    const float peak = viewPeak (*r);

    // The whole harmonic at a bar (0-based), or -1 where the bar is between harmonics: those show nothing.
    auto harmonicAt = [this] (int bar)
    {
        const int tick = tickAt (bar);
        return tick > 0 && tick % kHarmonicTicks == 0 && tick / kHarmonicTicks <= kViewHarmonics ? tick / kHarmonicTicks - 1 : -1;
    };

    // Levels are linear (as in Serum): Copy Harmonics gives a drawing with exactly these heights.
    std::vector<theme::SpectrumBar> bars ((size_t) kBars);
    for (int b = 0; b < kBars; ++b)
    {
        const int h = harmonicAt (b);
        if (h < 0)
            continue;

        const float level = mags[h] / peak;
        const float loudness = (juce::Decibels::gainToDecibels (level, -60.0f) + 60.0f) / 60.0f;
        if (loudness <= 0.01f)
            continue;

        // Phases: the bar's height is the phase; quiet harmonics (whose phase hardly matters) are dimmer.
        const float height = isPhaseView() ? juce::jmax (1.5f / (float) barsArea.getHeight(), phases[h]) : level;
        const float alpha = h % 2 == 0 ? 0.85f : 0.65f;
        bars[(size_t) b] = { height, loudness, isPhaseView() ? alpha * (0.35f + 0.65f * loudness) : alpha };
    }
    if (hoverBar >= 0 && hoverBar < kBars)
    {
        const int h = harmonicAt (hoverBar);
        const float db = h < 0 ? -60.0f : juce::Decibels::gainToDecibels (mags[h] / peak, -60.0f);
        hoverValue = h < 0 ? juce::String()
                   : isPhaseView() ? juce::String (juce::roundToInt (phases[h] * 360.0f)) + degreeSign()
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
        paintGridControl (g, labels);
        if (labels.getHeight() >= theme::scaled (12))
            drawLegendSwatch (g, labels.removeFromTop (theme::scaled (15)), drawnColour(), "drawn (this node)");

        if (labels.getHeight() >= theme::scaled (13))
        {
            g.setFont (theme::font (11.0f));
            g.setColour (theme::textDim);
            drawStateLine (g, labels, isPhaseView() ? juce::String ("0 to 360") + degreeSign() + ", every frame"
                                                    : juce::String ("same at every frame"));
        }

        g.setColour (theme::textFaint);
        g.setFont (theme::font (10.5f));
        drawHelpLines (g, labels, { "drag: draw", "right-click: options" });
    }

    // A warm-tinted, outlined field so it's clear you are editing a drawing, not looking at the formula's output.
    const auto field = barsArea.toFloat().expanded (4.0f, 3.0f);
    theme::drawPlotBackground (g, field, 5.0f);
    g.setColour (drawnColour().withAlpha (0.06f));
    theme::fillBox (g, field, 5.0f);
    g.setColour (drawnColour().withAlpha (0.45f));
    theme::strokeBox (g, field.reduced (0.5f), 5.0f, 1.0f);
    paintGrid (g);

    // Bars you can't draw on (even/odd only, the DC) are shaded.
    const float barW = (float) barsArea.getWidth() / kBars;
    g.setColour (theme::background.withAlpha (0.55f));
    for (int b = 0; b < kBars; ++b)
        if (! canDrawAt (tickAt (b)))
            g.fillRect (juce::Rectangle<float> (barsArea.getX() + (float) b * barW, (float) barsArea.getY(), barW, (float) barsArea.getHeight()));

    const bool any = isPhaseView() ? ! drawnNode.partialPhases.empty() || std::any_of (values.begin(), values.end(), [] (float x) { return x > 0.0f; })
                                   : hasDrawnLevels (drawnNode);

    paintBetween (g, drawnNode);

    std::vector<theme::SpectrumBar> bars ((size_t) kBars);
    for (int b = 0; b < kBars; ++b)
    {
        const int tick = tickAt (b);
        const int h = tick / kHarmonicTicks - 1; // for odd / even shading
        const float stored = drawnValueAt (drawnNode, channel, tick);
        const bool audible = drawnValueAt (drawnNode, HarmonicChannel::Levels, tick) > 0.0f;

        float height = shownValue (tick, stored);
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
        bars[(size_t) b] = { height, height, alpha };
    }
    if (hoverBar >= 0 && hoverBar < kBars)
    {
        const float stored = drawnValueAt (drawnNode, channel, tickAt (hoverBar));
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

void HarmonicsView::paintBetween (juce::Graphics& g, const Node& drawnNode)
{
    const int step = gridStep();
    const bool phases = isPhaseView();
    const float floorY = (float) barsArea.getBottom(), h = (float) barsArea.getHeight();

    // Every drawn harmonic off the grid and in view, the tallest per pixel column.
    std::vector<float> tallest ((size_t) juce::jmax (1, barsArea.getWidth()), -1.0f);
    auto add = [&] (int tick)
    {
        if (tick % step == 0)
            return; // on the grid: it has its bar
        const float level = drawnValueAt (drawnNode, HarmonicChannel::Levels, tick);
        const float value = drawnValueAt (drawnNode, channel, tick);
        if (phases ? (level <= 0.0f && value <= 0.0f) : value <= 0.0f)
            return;

        const int x = (int) std::floor (xForTick (tick)) - barsArea.getX();
        if (x < 0 || x >= (int) tallest.size())
            return;
        const float height = phases ? juce::jmax (1.5f / h, value) : shownValue (tick, value);
        tallest[(size_t) x] = juce::jmax (tallest[(size_t) x], height);
    };

    const auto& whole = phases ? drawnNode.phases : drawnNode.levels;
    for (int i = 0; i < (int) juce::jmax (whole.size(), drawnNode.levels.size()); ++i)
        add ((i + 1) * kHarmonicTicks);
    for (auto& [tick, v] : drawnNode.partialLevels)
        add (tick);
    if (phases)
        for (auto& [tick, v] : drawnNode.partialPhases)
            if (drawnNode.partialLevels.count (tick) == 0)
                add (tick);

    // A thin pin per harmonic: a faint stem and a dot at its height.
    const auto colour = drawnColour();
    const float dot = theme::scaled (2.0f);
    for (int x = 0; x < (int) tallest.size(); ++x)
    {
        if (tallest[(size_t) x] < 0.0f)
            continue;
        const float px = (float) (barsArea.getX() + x) + 0.5f;
        const float y = floorY - juce::jlimit (0.0f, 1.0f, tallest[(size_t) x]) * h;
        g.setColour (colour.withAlpha (0.35f));
        g.drawVerticalLine (barsArea.getX() + x, y, floorY);
        g.setColour (colour.withAlpha (0.9f));
        g.fillEllipse (px - dot, y - dot, dot * 2.0f, dot * 2.0f);
    }
}

void HarmonicsView::drawAt (juce::Point<int> p)
{
    const int bar = barAt (p.x);
    const float value = valueAt (p.y);

    auto set = [this] (int b, float v)
    {
        const int tick = tickAt (b);
        if (canDrawAt (tick))
            proc.setDrawnAt (tick, storedValue (tick, v));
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
    setAnchor (bar);
}

void HarmonicsView::showMenu (int bar)
{
    const bool phases = isPhaseView();
    const bool hasNode = proc.selectedDrawnNode() != nullptr;
    const int tick = tickAt (bar);
    const auto n = positionText (tick);
    const int count = harmonicsInView();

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

    if (! phases)
    {
        m.addSeparator();
        m.addItem (105, "Enter Harmonics...");
    }

    m.addSeparator();
    m.addItem (101, "Draw Even Harmonics Only", true, evenOnly);
    m.addItem (102, "Draw Odd Harmonics Only", true, oddOnly);
    m.addItem (103, "Snap Vertical Draw to Quarters", true, snapQuarters);
    if (! phases)
        m.addItem (104, "Scale Freq Values by Bin Index", true, scaleByHarmonic);

    juce::PopupMenu grid;
    for (int i = 0; i < (int) std::size (kGridSteps); ++i)
        grid.addItem (201 + i, stepText (kGridSteps[i]), true, kGridSteps[i] == gridStep());
    m.addSeparator();
    m.addSubMenu ("Grid", grid);

    if (phases)
    {
        m.addSeparator();
        m.addItem (110, "Hide Phase Strip");
    }

    juce::Component::SafePointer<HarmonicsView> safe (this);
    std::vector<HarmonicOp> ops;
    for (auto& e : entries)
        ops.push_back (e.op);

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [safe, ops, tick, count] (int r)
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
            case 105: self.promptForHarmonics(); break;
            case 110: self.setCollapsed (true); break;
            default:
                if (r >= 1 && r <= (int) ops.size())
                    self.proc.applyHarmonicOperation (self.channel, ops[(size_t) r - 1], tick,
                                                      (uint32_t) juce::Random::getSystemRandom().nextInt(), count);
                else if (r >= 201 && r < 201 + (int) std::size (kGridSteps))
                    self.setGridStep (kGridSteps[r - 201]);
                break;
        }
        self.repaint();
    });
}

void HarmonicsView::promptForHarmonics()
{
    // Starts from the selected drawn node's harmonics, so they can be edited as text.
    juce::String current;
    if (const auto* n = proc.selectedDrawnNode())
        current = harmonicListText (n->levels);

    const auto mouse = getMouseXYRelative();
    juce::Component::SafePointer<HarmonicsView> safe (this);
    TextPrompt::show (*this, { mouse.x - 4, mouse.y - 4, 8, 8 }, "Harmonics", { "Harmonics (9, 2 5 7, 1-6)" }, { current },
                      [safe] (const juce::StringArray& v)
    {
        if (safe == nullptr)
            return;

        const auto numbers = parseHarmonicList (v[0]);
        if (numbers.empty())
        {
            safe->proc.setStatus ("Invalid harmonics (1-" + juce::String (kDrawnHarmonics) + ")");
            return;
        }
        safe->proc.setDrawnHarmonics (numbers);
        safe->repaint();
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

        // The levels the view shows (relative to the loudest harmonic in the wavetable), so the copy looks the same.
        const float peak = viewPeak (*r);

        if (peak > 1.0e-6f)
        {
            const float scale = 1.0f / peak;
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
    const bool overGrid = gridMinus.contains (e.getPosition()) || gridChip.contains (e.getPosition()) || gridPlus.contains (e.getPosition());
    setMouseCursor (overTitle || overGrid ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::CrosshairCursor);
    const bool overBars = ! isCollapsed() && barsArea.expanded (4, 4).withTrimmedBottom (-10).contains (e.getPosition());
    setHoverBar (overBars ? barAt (e.x) : -1);
}

void HarmonicsView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (isCollapsed())
        return;

    // Ctrl + wheel: a finer or coarser grid. Wheel: scroll through the harmonics.
    if (e.mods.isCtrlDown() || e.mods.isCommandDown())
    {
        wheelZoom += wheel.deltaY;
        if (std::abs (wheelZoom) < 0.2f)
            return;

        const int dir = wheelZoom > 0.0f ? 1 : -1; // up: finer
        wheelZoom = 0.0f;
        for (int i = 0; i < (int) std::size (kGridSteps); ++i)
            if (kGridSteps[i] == gridStep() && i + dir >= 0 && i + dir < (int) std::size (kGridSteps))
                setGridStep (kGridSteps[i + dir]);
        return;
    }

    wheelScroll += (std::abs (wheel.deltaX) > std::abs (wheel.deltaY) ? -wheel.deltaX : -wheel.deltaY) * 16.0f;
    const int bars = (int) wheelScroll;
    wheelScroll -= (float) bars;
    scrollBars (bars);
    if (barsArea.expanded (4, 4).contains (e.getPosition()))
        setHoverBar (barAt (e.x));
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

    // The grid control: finer, coarser, or pick one.
    if (gridMinus.contains (e.getPosition()) || gridPlus.contains (e.getPosition()))
    {
        const int dir = gridMinus.contains (e.getPosition()) ? 1 : -1;
        for (int i = 0; i < (int) std::size (kGridSteps); ++i)
            if (kGridSteps[i] == gridStep() && i + dir >= 0 && i + dir < (int) std::size (kGridSteps))
            {
                setGridStep (kGridSteps[i + dir]);
                break;
            }
        return;
    }
    if (gridChip.contains (e.getPosition()))
    {
        showGridMenu();
        return;
    }

    if (e.mods.isPopupMenu())
    {
        setAnchor (barAt (e.x));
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
        {
            setAnchor (barAt (e.x));
            showNewMenu();
        }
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
