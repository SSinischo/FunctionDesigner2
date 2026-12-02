#include "PreviewPanel.h"

#include "core/Printer.h"
#include "ui/Theme.h"

namespace fd2
{

namespace
{
    struct ModSource
    {
        const char* key;
        const char* paramId;
        const char* label;
    };

    const ModSource modSources[] = {
        { "env", ids::envToFrame, "Mod envelope" },
        { "lfo", ids::lfoToFrame, "LFO" },
        { "vel", ids::velToFrame, "Velocity" },
        { "note", ids::noteToFrame, "Note (keyboard position)" },
        { "wheel", ids::wheelToFrame, "Mod wheel" },
    };

    const ModSource* modSourceFor (const juce::var& description)
    {
        const auto s = description.toString();
        if (! s.startsWith ("mod|"))
            return nullptr;

        const auto key = s.fromFirstOccurrenceOf ("|", false, false);
        for (auto& m : modSources)
            if (key == m.key)
                return &m;

        return nullptr;
    }

    /** The wave view shows half a cycle | one cycle | half a cycle, with the main cycle centred.
        Phase 0..1 is the main cycle; -0.5..0 and 1..1.5 are the neighbouring cycles. */
    float xForPhase (juce::Rectangle<float> a, float phase) noexcept
    {
        return a.getX() + a.getWidth() * (phase + 0.5f) * 0.5f;
    }

    juce::Path cyclePath (juce::Rectangle<float> a, const float* data, int count, float scale, float fromPhase, float toPhase)
    {
        const float midY = a.getCentreY();
        const float halfH = a.getHeight() * 0.5f;
        const int first = (int) std::round (fromPhase * (float) count);
        const int last = (int) std::round (toPhase * (float) count);

        juce::Path p;
        for (int i = first; i <= last; ++i)
        {
            const float v = data[((i % count) + count) % count];
            const float x = xForPhase (a, (float) i / (float) count);
            const float y = midY - juce::jlimit (-1.2f, 1.2f, v / scale) * halfH;
            if (i == first)
                p.startNewSubPath (x, y);
            else
                p.lineTo (x, y);
        }
        return p;
    }

    void drawCycles (juce::Graphics& g, juce::Rectangle<float> a, const float* data, int count, float scale,
                     float fromPhase, float toPhase, juce::Colour colour, float thickness)
    {
        if (data == nullptr || count < 2 || scale <= 0.0f)
            return;

        const auto p = cyclePath (a, data, count, scale, fromPhase, toPhase);
        theme::strokeGlow (g, p, colour, thickness, thickness >= 2.0f ? 1.0f : 0.0f);
    }

    /** A tint between the wave and the zero line (themes with a wave fill). */
    void fillCycle (juce::Graphics& g, juce::Rectangle<float> a, const float* data, int count, float scale, juce::Colour colour)
    {
        if (theme::style.waveFill <= 0.0f || data == nullptr || count < 2 || scale <= 0.0f)
            return;

        auto p = cyclePath (a, data, count, scale, 0.0f, 1.0f);
        p.lineTo (xForPhase (a, 1.0f), a.getCentreY());
        p.lineTo (xForPhase (a, 0.0f), a.getCentreY());
        p.closeSubPath();

        const float a0 = theme::style.waveFill;
        juce::ColourGradient grad (colour.withAlpha (a0), 0.0f, a.getY(), colour.withAlpha (a0), 0.0f, a.getBottom(), false);
        grad.addColour (0.5, colour.withAlpha (a0 * 0.08f));
        g.setGradientFill (grad);
        g.fillPath (p);
    }
} // namespace

void FrameSlider::paintOverChildren (juce::Graphics& g)
{
    const auto track = getLocalBounds().toFloat().reduced (10.0f, 0.0f);

    if (dropHighlight)
    {
        g.setColour (theme::accent.withAlpha (0.25f));
        theme::fillBox (g, getLocalBounds().toFloat(), 4.0f);
    }

    if (liveFrame >= 0.0f)
    {
        const float x = track.getX() + liveFrame * track.getWidth();
        juce::Path tri;
        tri.addTriangle (x - 5.0f, 0.0f, x + 5.0f, 0.0f, x, 7.0f);
        g.setColour (theme::accent);
        g.fillPath (tri);
        g.drawVerticalLine ((int) x, 6.0f, (float) getHeight() - 2.0f);
    }
}

//==============================================================================
PreviewPanel::PreviewPanel (FD2Processor& p) : proc (p)
{
    addAndMakeVisible (waveTab);
    addAndMakeVisible (tab3D);
    addChildComponent (axisBox);
    addAndMakeVisible (framesBox);
    for (int c : kFrameCountChoices)
        framesBox.addItem (juce::String (c) + " frames", c);
    framesBox.setTooltip ("Frame count");
    framesBox.setSelectedId (proc.document().state.frameCount, juce::dontSendNotification);
    framesBox.onChange = [this] { proc.setFrameCount (framesBox.getSelectedId()); };
    addAndMakeVisible (frameSlider);

    waveTab.setConnectedEdges (juce::Button::ConnectedOnRight);
    tab3D.setConnectedEdges (juce::Button::ConnectedOnLeft);
    waveTab.setToggleState (true, juce::dontSendNotification);
    waveTab.setWantsKeyboardFocus (false);
    tab3D.setWantsKeyboardFocus (false);
    waveTab.setColour (juce::TextButton::buttonColourId, theme::background.withAlpha (0.75f));
    tab3D.setColour (juce::TextButton::buttonColourId, theme::background.withAlpha (0.75f));
    framesBox.setColour (juce::ComboBox::backgroundColourId, theme::background.withAlpha (0.75f));
    axisBox.setColour (juce::ComboBox::backgroundColourId, theme::background.withAlpha (0.75f));
    waveTab.setTooltip ("Selected node at current frame. Grey: full output.");
    tab3D.setTooltip ("All frames in 3D");

    waveTab.onClick = [this] { setShow3D (false); };
    tab3D.onClick = [this] { setShow3D (true); };

    axisBox.setTooltip ("3D depth axis");
    axisBox.onChange = [this]
    {
        const auto text = axisBox.getText();
        if (text.isNotEmpty())
            proc.set3DAxis (text == "frame" ? "frame" : toStd (text));
    };

    frameSlider.setTooltip ("Frame position (drop a mod source to modulate)");
    frameAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.parameters(), ids::frame, frameSlider);
    frameSlider.onValueChange = [this] { repaint(); };

    proc.addListener (this);
    startTimerHz (30);
}

PreviewPanel::~PreviewPanel()
{
    proc.removeListener (this);
}

void PreviewPanel::setShow3D (bool on)
{
    if (show3D == on)
        return;

    show3D = on;
    hoverX = -1.0f;
    waveTab.setToggleState (! show3D, juce::dontSendNotification);
    tab3D.setToggleState (show3D, juce::dontSendNotification);
    axisBox.setVisible (show3D);
    if (show3D)
        refreshAxisChoices();
    resized();
    repaint();
}

void PreviewPanel::documentChanged()
{
    framesBox.setSelectedId (proc.document().state.frameCount, juce::dontSendNotification);
    if (show3D)
        refreshAxisChoices();
    repaint();
}

void PreviewPanel::refreshAxisChoices()
{
    juce::StringArray items { "frame" };
    for (auto& s : proc.document().state.slots)
        if (s.inUse())
            items.add (toJuce (s.name));

    juce::StringArray current;
    for (int i = 0; i < axisBox.getNumItems(); ++i)
        current.add (axisBox.getItemText (i));

    if (current != items)
    {
        axisBox.clear (juce::dontSendNotification);
        axisBox.addItemList (items, 1);
    }

    const auto axis = toJuce (proc.document().axis3D);
    const int index = items.indexOf (axis);
    axisBox.setSelectedItemIndex (index >= 0 ? index : 0, juce::dontSendNotification);
}

void PreviewPanel::timerCallback()
{
    const float live = proc.synth().liveFramePosition();
    frameSlider.setLiveFrame (live);

    if (std::abs (live - lastLiveFrame) > 0.002f)
    {
        lastLiveFrame = live;
        repaint (viewArea);
    }
}

float PreviewPanel::displayFrame() const
{
    const float live = proc.synth().liveFramePosition();
    return live >= 0.0f ? live : (float) frameSlider.getValue();
}

void PreviewPanel::resized()
{
    auto area = getLocalBounds().reduced (10, 8);

    auto footer = area.removeFromBottom (theme::scaled (26));
    footerLabelArea = footer.removeFromLeft (theme::scaled (84));
    frameSlider.setBounds (footer);

    area.removeFromBottom (4);
    viewArea = area;

    auto overlay = viewArea.reduced (8, 6).removeFromTop (theme::scaled (22));
    tab3D.setBounds (overlay.removeFromRight (theme::scaled (40)));
    waveTab.setBounds (overlay.removeFromRight (theme::scaled (52)));
    overlay.removeFromRight (6);
    if (show3D)
    {
        axisBox.setBounds (overlay.removeFromRight (theme::scaled (118)));
        overlay.removeFromRight (6);
    }
    framesBox.setBounds (overlay.removeFromRight (theme::scaled (104)));
    hearingArea = overlay;
}

void PreviewPanel::paint (juce::Graphics& g)
{
    theme::drawPanel (g, getLocalBounds());

    g.setColour (theme::textDim);
    g.setFont (theme::font (11.0f, true));
    g.drawText ("FRAME " + juce::String (displayFrame(), 2), footerLabelArea, juce::Justification::centredLeft);

    // View
    theme::drawPlotBackground (g, viewArea.toFloat(), 6.0f);

    if (auto r = proc.latestRender())
    {
        if (show3D)
            paint3D (g, viewArea, *r);
        else
            paintWave (g, viewArea, *r);
    }
    theme::drawPlotOverlay (g, viewArea.toFloat());

    // Hearing indicator inside the top-left of the plot display.
    const auto& doc = proc.document();
    const bool hearingOther = proc.isAuditioning() || doc.hearSelection;
    const juce::String hearing = proc.isAuditioning()
        ? "variation"
        : (doc.hearSelection ? (doc.treeIndexOf (doc.state.selectedId) >= 0 ? "selected (sketch)" : "selected node")
                             : "whole formula");
    auto hArea = hearingArea;
    g.setFont (theme::mono (11.0f));
    g.setColour (theme::textFaint);
    g.drawText ("hearing", hArea.removeFromLeft (theme::scaled (56)), juce::Justification::centredLeft);
    g.setColour (hearingOther ? theme::warning : theme::accent.withAlpha (0.85f));
    g.drawText (hearing, hArea, juce::Justification::centredLeft, true);
}

void PreviewPanel::paintWave (juce::Graphics& g, juce::Rectangle<int> area, const RenderResult& r)
{
    const auto a = waveArea();

    // Layout: half a cycle | one cycle | half a cycle. The main cycle is centred; the faint halves
    // either side preview the end of the previous cycle and the start of the next one, so you can
    // see how the wave joins up when it repeats (a jump there is a click).
    const float x0 = xForPhase (a, 0.0f), x1 = xForPhase (a, 1.0f);

    g.setColour (theme::screen.getPerceivedBrightness() < theme::panel.getPerceivedBrightness() - 0.2f && theme::screen != theme::background
                    ? juce::Colours::black.withAlpha (0.25f) : theme::panel.withAlpha (0.55f));
    g.fillRect (juce::Rectangle<float> (a.getX(), a.getY(), x0 - a.getX(), a.getHeight()));
    g.fillRect (juce::Rectangle<float> (x1, a.getY(), a.getRight() - x1, a.getHeight()));

    // Grid: zero line, +-0.5, quarter-cycle marks in the main cycle, dashed cycle boundaries.
    g.setColour (theme::outline.withAlpha (0.6f));
    g.drawHorizontalLine ((int) a.getCentreY(), a.getX(), a.getRight());
    g.setColour (theme::outline.withAlpha (0.3f));
    g.drawHorizontalLine ((int) (a.getY() + a.getHeight() * 0.25f), a.getX(), a.getRight());
    g.drawHorizontalLine ((int) (a.getY() + a.getHeight() * 0.75f), a.getX(), a.getRight());
    for (int i = 1; i < 4; ++i)
        g.drawVerticalLine ((int) xForPhase (a, (float) i / 4.0f), a.getY(), a.getBottom());

    const float dashes[] = { 4.0f, 4.0f };
    g.setColour (theme::textFaint.withAlpha (0.7f));
    for (float x : { x0, x1 })
        g.drawDashedLine (juce::Line<float> (x, a.getY(), x, a.getBottom()), dashes, 2, 1.0f);

    const float cycleLabelY = (float) hearingArea.getBottom() + 2.0f;
    const float cycleLabelH = theme::scaled (12.0f);
    g.setFont (theme::font (10.0f));
    g.setColour (theme::textFaint);
    g.drawText ("previous", juce::Rectangle<float> (a.getX() + 4.0f, cycleLabelY, x0 - a.getX() - 8.0f, cycleLabelH), juce::Justification::centredLeft, true);
    g.drawText ("next cycle", juce::Rectangle<float> (x1 + 4.0f, cycleLabelY, a.getRight() - x1 - 8.0f, cycleLabelH), juce::Justification::centredRight, true);

    const int frames = r.numFrames;
    const int frame = r.frameIndex (displayFrame());
    const auto& doc = proc.document();
    const bool viewingPart = ! proc.isAuditioning() && r.viewNodeId != doc.state.root->id;

    if (viewingPart && r.outputFrames.size() >= (size_t) frames * kDisplaySize)
        drawCycles (g, a, r.outputFrames.data() + (size_t) frame * kDisplaySize, kDisplaySize, 1.0f, 0.0f, 1.0f,
                    theme::textDim.withAlpha (0.35f), 1.2f);

    if (r.viewFrames.size() >= (size_t) frames * kDisplaySize)
    {
        const float scale = juce::jmax (1.0f, r.viewPeak);
        const float* wave = r.viewFrames.data() + (size_t) frame * kDisplaySize;
        const auto colour = proc.isAuditioning() ? theme::warning : theme::accent;
        drawCycles (g, a, wave, kDisplaySize, scale, -0.5f, 0.0f, colour.withAlpha (0.35f), 1.2f);
        drawCycles (g, a, wave, kDisplaySize, scale, 1.0f, 1.5f, colour.withAlpha (0.35f), 1.2f);
        fillCycle (g, a, wave, kDisplaySize, scale, colour);
        if (theme::style.bars == theme::Bars::Gradient && ! proc.isAuditioning())
        {
            // The prismatic themes draw the trace as a sweep across the accent gradient.
            const auto p = cyclePath (a, wave, kDisplaySize, scale, 0.0f, 1.0f);
            theme::strokeGlow (g, p, theme::accent, 2.0f, 1.0f);
            g.setGradientFill (juce::ColourGradient (theme::accent, xForPhase (a, 0.0f), 0.0f, theme::accent2, xForPhase (a, 1.0f), 0.0f, false));
            g.strokePath (p, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        else
        {
            theme::TraceData td;
            td.wave = wave;
            td.count = kDisplaySize;
            td.scale = scale;
            td.frames = r.viewFrames.data();
            td.numFrames = frames;
            td.frame = frame;
            theme::drawTrace (g, juce::Rectangle<float> (x0, a.getY(), x1 - x0, a.getHeight()), td, colour);
        }

        g.setFont (theme::mono (11.0f));
        g.setColour (theme::textFaint);
        juce::String note = r.viewPeak > 1.001f ? "peak " + juce::String (r.viewPeak, 2) + " (scaled)" : "-1..1";
        if (r.mode == Mode::Spectral)
            note += "   spectral";
        if (! r.usesFrame)
            note += "   static (no 'frame')";
        if (r.liveMask != 0)
        {
            note += "   live:";
            if (r.liveMask & LiveNote)     note += " note " + juce::String ((int) r.live.note);
            if (r.liveMask & LiveVelocity) note += " vel " + juce::String (r.live.velocity, 2);
            if (r.liveMask & LiveEnv)      note += " env " + juce::String (r.live.env, 2);
            if (r.liveMask & LiveLfo)      note += " lfo " + juce::String (r.live.lfo, 2);
            if (r.liveMask & LiveWheel)    note += " wheel " + juce::String (r.live.wheel, 2);
            note += proc.isMonoMode() ? " (mono)" : " (poly)";
        }
        g.drawText (note, area.reduced (10, 4), juce::Justification::bottomLeft, true);

        paintCrosshair (g, a, wave, scale);
    }

    if (r.silent)
    {
        g.setColour (theme::warning);
        g.setFont (theme::font (14.0f));
        g.drawText ("Silent",
                    juce::Rectangle<float> ((float) area.getX(), a.getCentreY() - 28.0f, (float) area.getWidth(), 20.0f),
                    juce::Justification::centred);
    }
}

void PreviewPanel::paintCrosshair (juce::Graphics& g, juce::Rectangle<float> a, const float* wave, float scale)
{
    if (hoverX < a.getX() || hoverX > a.getRight())
        return;

    // The phase under the pointer (-0.5..1.5 across the view) and the wave's value there,
    // interpolated between samples the same way the trace joins them.
    const float phase = (hoverX - a.getX()) / a.getWidth() * 2.0f - 0.5f;
    const float pos = phase * (float) kDisplaySize;
    const int i0 = (int) std::floor (pos);
    auto sample = [wave] (int i) { return wave[((i % kDisplaySize) + kDisplaySize) % kDisplaySize]; };
    const float v0 = sample (i0);
    const float value = v0 + (sample (i0 + 1) - v0) * (pos - (float) i0);
    const float y = a.getCentreY() - juce::jlimit (-1.2f, 1.2f, value / scale) * a.getHeight() * 0.5f;

    g.setColour (theme::text.withAlpha (0.4f));
    g.drawVerticalLine ((int) hoverX, a.getY(), a.getBottom());
    g.drawHorizontalLine ((int) y, a.getX(), a.getRight());
    g.setColour (theme::text.withAlpha (0.85f));
    g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre ({ hoverX, y }));

    // The readout sits above and right of the centre, flipping sides to stay inside the plot.
    const juce::String readout = "x " + juce::String (phase, 3) + "  y " + juce::String (value, 3);
    const auto font = theme::mono (10.0f);
    const float w = std::ceil (juce::GlyphArrangement::getStringWidth (font, readout)) + 8.0f, h = theme::scaled (14.0f);
    constexpr float gap = 6.0f;
    const float tx = hoverX + gap + w <= a.getRight() ? hoverX + gap : hoverX - gap - w;
    const float ty = y - gap - h >= a.getY() ? y - gap - h : y + gap;
    const juce::Rectangle<float> tag (tx, ty, w, h);

    g.setColour (theme::screen.withAlpha (0.85f));
    theme::fillBox (g, tag, 3.0f);
    g.setColour (theme::textDim);
    g.setFont (font);
    g.drawText (readout, tag, juce::Justification::centred, false);
}

void PreviewPanel::paint3D (juce::Graphics& g, juce::Rectangle<int> area, const RenderResult& r)
{
    const bool sweep = proc.document().axis3D != "frame" && r.sweepFrames.size() == (size_t) kSweepSteps * kDisplaySize;
    const float* data = sweep ? r.sweepFrames.data() : r.viewFrames.data();
    const int slices = sweep ? kSweepSteps : r.numFrames;

    if ((! sweep && r.viewFrames.size() < (size_t) r.numFrames * kDisplaySize) || data == nullptr)
        return;

    // Draw at most ~96 slices so 256-frame tables stay readable; the highlighted slice is always drawn.
    const int stride = juce::jmax (1, (slices + 95) / 96);

    float peak = 1.0e-6f;
    for (int i = 0; i < slices * kDisplaySize; ++i)
        peak = juce::jmax (peak, std::abs (data[i]));

    float highlight = displayFrame();
    if (sweep)
    {
        const int slot = proc.document().slotIndex (proc.document().axis3D);
        if (slot >= 0)
        {
            const auto& s = proc.document().state.slots[(size_t) slot];
            const double v = proc.effectiveParameterValues()[s.name];
            highlight = (float) juce::jlimit (0.0, 1.0, s.toNormalized (v));
        }
    }
    const int highlightSlice = juce::jlimit (0, slices - 1, (int) std::round (highlight * (slices - 1)));

    // World space: x = phase (0 at -1.2, 1 at 1.2), z = depth (first slice -1, last 1), y = level (baseline at -0.55).
    // An orbit camera rotates by yaw (around y) then pitch (around x); the projection is orthographic.
    constexpr int points = 128;
    constexpr float halfWidth = 1.2f, baseline = -0.55f, height = 0.5f;

    const float cy = std::cos (yaw), sy = std::sin (yaw), cp = std::cos (pitch), sp = std::sin (pitch);

    // The plot sits below the overlay controls, leaving room underneath for the axis labels and,
    // unless the view is short, the gesture hint.
    const bool showHint = area.getHeight() >= 200;
    const float hintHeight = showHint ? theme::scaled (16.0f) : 0.0f;
    const auto a = area.toFloat().reduced (12.0f, 0.0f).withTrimmedTop (theme::scaled (28.0f)).withTrimmedBottom (hintHeight + theme::scaled (20.0f));

    // Screen extents of the box around the stack, in world units.
    float extentX = 1.0e-3f, top = -10.0f, bottom = 10.0f;
    for (float x : { -halfWidth, halfWidth })
        for (float y : { baseline, height })
            for (float z : { -1.0f, 1.0f })
            {
                const float screenY = y * cp + (-x * sy + z * cy) * sp;
                extentX = juce::jmax (extentX, std::abs (x * cy + z * sy));
                top = juce::jmax (top, screenY);
                bottom = juce::jmin (bottom, screenY);
            }

    // At zoom 1 the scale shrinks as needed to keep the whole box, and the labels beside it, inside the view.
    constexpr float labelMarginX = 48.0f;
    const float fit = juce::jmin (a.getWidth() / 3.2f, a.getHeight() / juce::jmax (1.0e-3f, top - bottom),
                                  (a.getWidth() * 0.5f - labelMarginX) / extentX);
    const float scale = zoom * juce::jmax (1.0f, fit);
    const auto centre = a.getCentre().translated (0.0f, (top + bottom) * 0.5f * scale);

    auto project = [&] (float x, float y, float z, float* depth = nullptr)
    {
        const float x1 = x * cy + z * sy;
        const float z1 = -x * sy + z * cy;
        const float y2 = y * cp + z1 * sp;   // further away = higher on screen
        if (depth != nullptr)
            *depth = z1 * cp - y * sp;
        return juce::Point<float> (centre.x + x1 * scale, centre.y - y2 * scale);
    };

    juce::Graphics::ScopedSaveState clip (g);
    g.reduceClipRegion (area); // zooming in can push the stack past the view

    // Painter's algorithm: draw the slices furthest from the camera first.
    std::vector<std::pair<float, int>> order;
    for (int s = 0; s < slices; ++s)
    {
        if (s % stride != 0 && s != highlightSlice && s != slices - 1)
            continue;
        float depth = 0.0f;
        project (0.0f, 0.0f, slices > 1 ? (float) s / (slices - 1) * 2.0f - 1.0f : 0.0f, &depth);
        order.emplace_back (depth, s);
    }
    std::sort (order.begin(), order.end(), [] (auto& l, auto& r) { return l.first > r.first; });

    for (auto& [depth, s] : order)
    {
        const float t = slices > 1 ? (float) s / (slices - 1) : 0.0f;
        const float z = t * 2.0f - 1.0f;
        const float* w = data + (size_t) s * kDisplaySize;

        juce::Path curve, fill;
        for (int i = 0; i <= points; ++i)
        {
            const float x = -halfWidth + 2.0f * halfWidth * (float) i / points;
            const float v = w[(i * kDisplaySize / points) % kDisplaySize] / peak;
            const auto p = project (x, v * height, z);
            if (i == 0) { curve.startNewSubPath (p); fill.startNewSubPath (p); }
            else        { curve.lineTo (p); fill.lineTo (p); }
        }
        fill.lineTo (project (halfWidth, baseline, z));
        fill.lineTo (project (-halfWidth, baseline, z));
        fill.closeSubPath();

        g.setColour (theme::background.withAlpha (0.9f));
        g.fillPath (fill);

        const bool isHighlight = s == highlightSlice;
        const auto colour = isHighlight ? theme::accent : theme::accentBlue.interpolatedWith (theme::textFaint, t).withAlpha (0.35f + 0.5f * (1.0f - t));
        g.setColour (colour);
        g.strokePath (curve, juce::PathStrokeType (isHighlight ? 2.0f : 1.0f));
    }

    // Each axis is labelled along the floor edge nearest the camera: its name at the middle, its range at the ends.
    const auto floorCentre = project (0.0f, baseline, 0.0f);
    const auto labelArea = area.toFloat().reduced (4.0f).withTrimmedTop (26.0f).withTrimmedBottom (hintHeight);

    // Places text beside a point on a floor edge, pushed away from the floor and kept inside the view.
    auto label = [&] (const juce::String& text, juce::Point<float> anchor, juce::Point<float> edgeMiddle, juce::Colour colour)
    {
        auto out = edgeMiddle - floorCentre;
        const float length = out.getDistanceFromOrigin();
        out = length > 0.5f ? out / length : juce::Point<float> (0.0f, 1.0f);

        const auto font = g.getCurrentFont();
        const float w = std::ceil (juce::GlyphArrangement::getStringWidth (font, text)) + 4.0f, h = theme::scaled (14.0f);
        const auto position = anchor + juce::Point<float> (out.x * (w * 0.5f + 5.0f), out.y * (h * 0.5f + 5.0f));

        g.setColour (colour);
        g.drawText (text, juce::Rectangle<float> (w, h).withCentre (position).constrainedWithin (labelArea),
                    juce::Justification::centred, false);
    };

    // The end of an axis is nudged inwards along it, so the two labels meeting at a corner stay apart.
    auto axisLabels = [&] (juce::Point<float> from, juce::Point<float> to, const juce::String& name,
                           const juce::String& startText, const juce::String& endText)
    {
        const auto middle = (from + to) * 0.5f;
        g.setColour (theme::outline);
        g.drawLine ({ from, to }, 1.0f);

        // An axis seen end-on has no room for three labels.
        if (from.getDistanceFrom (to) >= 70.0f)
        {
            label (startText, from + (to - from) * 0.04f, middle, theme::textFaint);
            label (endText, to + (from - to) * 0.04f, middle, theme::textFaint);
        }

        label (name, middle, middle, theme::textDim);
    };

    g.setFont (theme::mono (11.0f));

    const float nearZ = cy > 0.0f ? -1.0f : 1.0f; // depth of an edge at z is z * cos (yaw) at its middle
    axisLabels (project (-halfWidth, baseline, nearZ), project (halfWidth, baseline, nearZ), "phase", "0", "1");

    const float nearX = sy > 0.0f ? halfWidth : -halfWidth;
    juce::String depthName ("frame"), first ("0"), last ("1");
    if (sweep)
    {
        const int slot = proc.document().slotIndex (proc.document().axis3D);
        if (slot >= 0)
        {
            const auto& s = proc.document().state.slots[(size_t) slot];
            depthName = toJuce (s.name);
            first = toJuce (formatNumber (s.minValue));
            last = toJuce (formatNumber (s.maxValue));
        }
    }
    axisLabels (project (nearX, baseline, -1.0f), project (nearX, baseline, 1.0f), depthName, first, last);

    if (showHint)
    {
        g.setFont (theme::font (11.0f));
        g.setColour (theme::textFaint);
        g.drawText ("drag: rotate   scroll: zoom   double-click: reset", area.reduced (10, 4), juce::Justification::bottomRight, true);
    }
}

void PreviewPanel::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (show3D && viewArea.contains (e.getPosition()) ? juce::MouseCursor::DraggingHandCursor
                                                                  : juce::MouseCursor::NormalCursor);
    setHoverX (! show3D && waveArea().contains (e.position) ? e.position.x : -1.0f);
}

void PreviewPanel::mouseExit (const juce::MouseEvent&)
{
    setHoverX (-1.0f);
}

void PreviewPanel::setHoverX (float x)
{
    if (x != hoverX)
    {
        hoverX = x;
        repaint (viewArea);
    }
}

void PreviewPanel::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() && viewArea.contains (e.getPosition()))
    {
        rotating = false;
        setShow3D (! show3D);
        setMouseCursor (show3D ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
        return;
    }

    rotating = show3D && e.mods.isLeftButtonDown() && viewArea.contains (e.getPosition());
    dragYaw = yaw;
    dragPitch = pitch;
}

void PreviewPanel::mouseDrag (const juce::MouseEvent& e)
{
    if (! rotating)
    {
        setHoverX (! show3D && waveArea().contains (e.position) ? e.position.x : -1.0f);
        return;
    }

    yaw = dragYaw + (float) e.getDistanceFromDragStartX() * 0.01f;
    pitch = juce::jlimit (0.0f, 1.5f, dragPitch + (float) e.getDistanceFromDragStartY() * 0.01f);
    repaint (viewArea);
}

void PreviewPanel::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (show3D && ! e.mods.isPopupMenu() && viewArea.contains (e.getPosition()))
    {
        yaw = kDefaultYaw;
        pitch = kDefaultPitch;
        zoom = 1.0f;
        repaint (viewArea);
    }
}

void PreviewPanel::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (! show3D || ! viewArea.contains (e.getPosition()))
        return;

    zoom = juce::jlimit (0.4f, 3.0f, zoom * (1.0f + wheel.deltaY * 0.6f));
    repaint (viewArea);
}

//==============================================================================
bool PreviewPanel::isInterestedInDragSource (const SourceDetails& d)
{
    return modSourceFor (d.description) != nullptr;
}

void PreviewPanel::itemDragEnter (const SourceDetails&) { frameSlider.setDropHighlight (true); }
void PreviewPanel::itemDragExit (const SourceDetails&) { frameSlider.setDropHighlight (false); }

void PreviewPanel::itemDropped (const SourceDetails& d)
{
    frameSlider.setDropHighlight (false);

    auto* src = modSourceFor (d.description);
    if (src == nullptr)
        return;

    if (auto* p = proc.parameters().getParameter (src->paramId))
    {
        if (std::abs (p->convertFrom0to1 (p->getValue())) < 0.01f)
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (0.5f));
            p->endChangeGesture();
        }
    }

    proc.setStatus (juce::String (src->label) + " assigned to frame");
}

} // namespace fd2
