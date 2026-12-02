#include "PalettePreview.h"

#include "core/Compiler.h"
#include "core/Library.h"
#include "core/Parser.h"
#include "core/Printer.h"
#include "ui/Theme.h"

#include <algorithm>
#include <cmath>

namespace fd2
{

namespace
{
    constexpr int kCardWidth = 356;
    constexpr int kPadX = 14;
    constexpr int kPadY = 12;
    constexpr int kPlotHeight = 104;
    constexpr int kGaugeHeight = 52;
    constexpr int kHoverDelayMs = 170;
    constexpr int kCurveSamples = 160;

    juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }

    /** Evaluates `expr` over `count` samples. If `overFrame` is true, frame sweeps 0..1; otherwise phase sweeps 0..1. */
    std::vector<float> evalExpr (const std::string& expr, int count, bool overFrame = false, double fixedFrame = 0.0)
    {
        auto parsed = parseFormula (expr);
        if (! parsed.ok() || ! parsed.root)
            return {};

        auto prog = compileProgram (*parsed.root, {});
        std::vector<double> regs ((size_t) prog.numRegisters * (size_t) count, 0.0);

        for (int i = 0; i < count; ++i)
        {
            const double t = count > 1 ? (double) i / (double) (count - 1) : 0.0;
            regs[(size_t) RegPhase * (size_t) count + (size_t) i] = overFrame ? 0.0 : t;
            regs[(size_t) RegFrame * (size_t) count + (size_t) i] = overFrame ? t : fixedFrame;
            regs[(size_t) RegHarmonic * (size_t) count + (size_t) i] = 1.0;
            regs[(size_t) RegRand * (size_t) count + (size_t) i] = randomForIndex ((uint32_t) i);
        }

        if (prog.usesDrawn)
            fillDrawnRegisters (prog, regs.data(), count, false);

        runProgram (prog, regs.data(), count);

        std::vector<float> out ((size_t) count, 0.0f);
        const double* src = regs.data() + (size_t) prog.outRegister * (size_t) count;
        for (int i = 0; i < count; ++i)
            out[(size_t) i] = std::isfinite (src[i]) ? (float) src[i] : std::numeric_limits<float>::quiet_NaN();

        return out;
    }

    /** Evaluates a 1-arg math expression written in terms of `phase` where `phase` is mapped linearly to [x0, x1]. */
    std::vector<float> evalMathCurve (const std::string& exprWithX, double x0, double x1, int count)
    {
        // Map `phase` in 0..1 to x in [x0, x1] using a lightweight parameter `x`.
        auto parsed = parseFormula (exprWithX);
        if (! parsed.ok() || ! parsed.root)
            return {};

        std::vector<float> out ((size_t) count, 0.0f);
        for (int i = 0; i < count; ++i)
        {
            const double t = count > 1 ? (double) i / (double) (count - 1) : 0.0;
            const double x = x0 + (x1 - x0) * t;
            ParamValues pv;
            pv["x"] = x;
            auto prog = compileProgram (*parsed.root, pv);
            std::vector<double> regs ((size_t) prog.numRegisters, 0.0);
            regs[RegPhase] = t;
            regs[RegHarmonic] = 1.0;
            runProgram (prog, regs.data(), 1);
            const double v = regs[(size_t) prog.outRegister];
            out[(size_t) i] = std::isfinite (v) ? (float) v : std::numeric_limits<float>::quiet_NaN();
        }
        return out;
    }

    /** Evaluates a spectral expression for harmonics 1..count. */
    std::vector<float> evalHarmonics (const std::string& expr, int count)
    {
        auto parsed = parseFormula (expr);
        if (! parsed.ok() || ! parsed.root)
            return {};

        auto prog = compileProgram (*parsed.root, {});
        std::vector<double> regs ((size_t) prog.numRegisters * (size_t) count, 0.0);

        for (int i = 0; i < count; ++i)
        {
            regs[(size_t) RegPhase * (size_t) count + (size_t) i] = count > 1 ? (double) i / (double) (count - 1) : 0.0;
            regs[(size_t) RegFrame * (size_t) count + (size_t) i] = 0.0;
            regs[(size_t) RegHarmonic * (size_t) count + (size_t) i] = (double) (i + 1);
            regs[(size_t) RegRand * (size_t) count + (size_t) i] = randomForIndex ((uint32_t) i);
        }

        runProgram (prog, regs.data(), count, true);

        std::vector<float> out ((size_t) count, 0.0f);
        const double* src = regs.data() + (size_t) prog.outRegister * (size_t) count;
        for (int i = 0; i < count; ++i)
            out[(size_t) i] = std::isfinite (src[i]) ? juce::jlimit (0.0f, 1.5f, (float) src[i]) : 0.0f;

        return out;
    }

    /** Replaces all Empty nodes in a cloned snippet with `sine()` so user blocks preview cleanly. */
    void fillEmptiesWithSine (NodePtr& node)
    {
        if (! node)
            return;

        if (node->kind == NodeKind::Empty)
        {
            auto s = parseFormula ("sine()");
            if (s.ok() && s.root)
                node = s.root;
            return;
        }

        for (auto& c : node->children)
            fillEmptiesWithSine (c);
    }

    juce::TextLayout makeWrappedText (const juce::String& text, const juce::Font& f, juce::Colour c, float width, float lineSpacing = 2.0f)
    {
        juce::AttributedString as;
        as.setJustification (juce::Justification::topLeft);
        as.setLineSpacing (lineSpacing);
        as.setWordWrap (juce::AttributedString::byWord);
        as.append (text, f, c);
        juce::TextLayout tl;
        tl.createLayout (as, width);
        return tl;
    }

    juce::String entryKey (const PaletteEntry& e)
    {
        return e.group + "|" + e.label + "|" + juce::String ((int) e.item.kind) + "|" + toJuce (e.item.name) + "|" + juce::String (e.userBlock);
    }
} // namespace

//==============================================================================
PalettePreviewCard::PalettePreviewCard (FD2Processor& p) : proc (p)
{
    setInterceptsMouseClicks (false, false);
    setAlwaysOnTop (false);
    setVisible (false);
}

void PalettePreviewCard::showFor (const PaletteEntry& entry, juce::Rectangle<int> anchorInParent, int paletteRightX, bool immediate)
{
    const auto newKey = entryKey (entry);
    const bool alreadyVisible = isVisible();
    const bool sameItem = hasContent && content.key == newKey;

    pendingEntry = entry;
    pendingAnchor = anchorInParent;
    pendingPaletteRight = paletteRightX;

    if (immediate || alreadyVisible)
    {
        stopTimer();
        if (! sameItem || ! alreadyVisible)
            applyPending();
        else
            positionCard (getWidth(), getHeight());
        return;
    }

    startTimer (kHoverDelayMs);
}

void PalettePreviewCard::clear()
{
    stopTimer();
    pendingEntry.reset();
    if (isVisible())
        setVisible (false);
}

void PalettePreviewCard::timerCallback()
{
    stopTimer();
    applyPending();
}

void PalettePreviewCard::applyPending()
{
    if (! pendingEntry.has_value())
        return;

    content = buildContent (*pendingEntry);
    hasContent = true;

    const int cardW = theme::scaled (kCardWidth);
    const int h = computeHeight (cardW);
    positionCard (cardW, h);
    setVisible (true);
    toFront (false);
    repaint();
}

void PalettePreviewCard::positionCard (int width, int height)
{
    auto* parent = getParentComponent();
    if (parent == nullptr)
    {
        setBounds (0, 0, width, height);
        return;
    }

    const int margin = 8;
    const int maxW = juce::jmax (240, parent->getWidth() - margin * 2);
    const int w = juce::jmin (width, maxW);
    const int h = juce::jmin (height, juce::jmax (120, parent->getHeight() - margin * 2));

    int x = pendingPaletteRight + 8;
    if (x + w > parent->getWidth() - margin)
        x = juce::jmax (margin, pendingAnchor.getX() - w - 8);

    int y = pendingAnchor.getCentreY() - h / 2;
    y = juce::jlimit (margin, juce::jmax (margin, parent->getHeight() - h - margin), y);

    setBounds (x, y, w, h);
}

//==============================================================================
PalettePreviewCard::CardContent PalettePreviewCard::buildContent (const PaletteEntry& entry) const
{
    const auto& lib = Library::instance();
    const auto& doc = proc.document();

    CardContent c;
    c.key = entryKey (entry);
    c.title = entry.label;
    c.groupName = entry.group;
    c.colour = entry.colour;

    if (auto* grp = findPaletteGroup (entry.group))
    {
        c.icon = grp->icon;
        c.hasIcon = true;
    }

    if (entry.newParameter)
    {
        c.title = "New Parameter";
        c.signature = "Adds a controllable knob";
        c.description = "Create a named parameter with a knob in the Parameters panel (automatable by your DAW as Param 1..16). "
                        "Tip: right-click any number in the tree and choose Make parameter.";
        c.usageHint = "Click to create a new parameter knob";
        c.plot.kind = PlotSpec::Kind::None;
        return c;
    }

    if (entry.userBlock >= 0 && entry.userBlock < (int) doc.userBlocks.size())
    {
        const auto& ub = doc.userBlocks[(size_t) entry.userBlock];
        c.title = toJuce (ub.name);
        c.signature = entry.item.wrapsByDefault() ? "Saved block (wraps selection)" : "Saved block (replaces selection)";
        c.description = entry.item.wrapsByDefault()
                            ? "Your custom block. Dropping it onto a node fills its first empty slot (_) with that node."
                            : "Your custom saved formula snippet. Dropping it onto a node replaces it.";
        c.formulaLabel = "FORMULA";
        c.formula = toJuce (ub.formula);
        c.usageHint = entry.item.wrapsByDefault()
                          ? u8 ("Click: wrap selected  •  Drag: drop  •  Right-click: delete")
                          : u8 ("Click: replace selected  •  Drag: drop  •  Right-click: delete");
        c.plot = buildPlot (entry);
        return c;
    }

    switch (entry.item.kind)
    {
        case InsertItem::Kind::Function:
            if (auto* f = lib.function (entry.item.name))
            {
                c.title = toJuce (f->name);
                c.signature = toJuce (f->signature());
                c.description = toJuce (f->description);
                for (auto& a : f->args)
                    c.inputs.push_back ({ toJuce (a.name), toJuce (a.defaultExpr), toJuce (a.description) });
                if (f->isBlock())
                {
                    c.formulaLabel = "INSIDE THE BOX";
                    c.formula = toJuce (f->body);
                }
            }
            break;

        case InsertItem::Kind::Operator:
        {
            const OperatorDef* o = lib.binaryOperator (entry.item.name);
            if (o == nullptr)
                o = lib.unaryOperator (entry.item.name);

            if (o != nullptr)
            {
                c.title = toJuce (o->label);
                c.signature = o->arity == 1
                                  ? toJuce (o->display) + " x"
                                  : "a " + toJuce (o->display) + " b";
                c.description = toJuce (o->description);
                for (auto& a : o->args)
                    c.inputs.push_back ({ toJuce (a.name), toJuce (a.defaultExpr), toJuce (a.description) });
            }
            break;
        }

        case InsertItem::Kind::Variable:
            if (auto* v = lib.variable (entry.item.name))
            {
                c.title = toJuce (v->name);
                if (v->isConstant)
                    c.signature = u8 ("Constant  ≈  ") + juce::String (v->value, 5);
                else if (v->live)
                    c.signature = "Live input (follows MIDI)";
                else
                    c.signature = "Built-in variable";
                c.description = toJuce (v->description);
            }
            break;

        case InsertItem::Kind::Number:
            c.title = entry.label;
            c.signature = "Constant number";
            c.description = "A fixed numeric value (" + entry.label + "). Double-click it in the tree to edit the number, "
                            "or right-click > Make parameter to turn it into a knob.";
            break;

        case InsertItem::Kind::Param:
        {
            const int slotIdx = doc.slotIndex (entry.item.name);
            c.title = entry.label;
            if (slotIdx >= 0)
            {
                const auto& s = doc.state.slots[(size_t) slotIdx];
                c.signature = "Range " + toJuce (formatNumber (s.minValue)) + " to " + toJuce (formatNumber (s.maxValue))
                            + "   (Param " + juce::String (slotIdx + 1) + ")";
            }
            else
            {
                c.signature = "User parameter";
            }
            c.description = "Controlled by its knob in the Parameters panel. Drag it into any input to modulate that part of your formula.";
            break;
        }

        case InsertItem::Kind::Snippet:
            break;
    }

    c.usageHint = entry.item.wrapsByDefault()
                      ? u8 ("Click: wrap selected  •  Drag: drop on node  •  Alt: replace")
                      : u8 ("Click: replace selected  •  Drag: drop on node");

    c.plot = buildPlot (entry);
    return c;
}

//==============================================================================
PalettePreviewCard::PlotSpec PalettePreviewCard::buildPlot (const PaletteEntry& entry) const
{
    PlotSpec p;
    const auto col = entry.colour;
    const auto dimRef = theme::textDim.withAlpha (0.45f);
    const auto altCol = col.withRotatedHue (0.12f).brighter (0.15f);
    const auto zeroCol = theme::outline.brighter (0.18f);

    auto addZero = [&]
    {
        p.refs.push_back ({ true, 0.0f, zeroCol, {} });
    };

    auto addWaveCurve = [&] (const std::string& expr, juce::Colour c, float thick, bool dashed, bool stepped, bool fill, const juce::String& label, bool overFrame = false, double fixedFrame = 0.0)
    {
        Curve cv;
        cv.y = evalExpr (expr, kCurveSamples, overFrame, fixedFrame);
        cv.colour = c;
        cv.thickness = thick;
        cv.dashed = dashed;
        cv.stepped = stepped;
        cv.fillUnder = fill;
        cv.label = label;
        if (! cv.y.empty())
            p.curves.push_back (std::move (cv));
    };

    auto addMath = [&] (const std::string& expr, double x0, double x1, juce::Colour c, float thick, bool dashed, bool stepped, bool fill, const juce::String& label)
    {
        Curve cv;
        cv.y = evalMathCurve (expr, x0, x1, kCurveSamples);
        cv.colour = c;
        cv.thickness = thick;
        cv.dashed = dashed;
        cv.stepped = stepped;
        cv.fillUnder = fill;
        cv.label = label;
        if (! cv.y.empty())
            p.curves.push_back (std::move (cv));
    };

    auto setWaveAxes = [&] (const juce::String& caption, float yLo = -1.18f, float yHi = 1.18f)
    {
        p.kind = PlotSpec::Kind::Curves;
        p.caption = caption;
        p.xLabelLeft = "0";
        p.xLabelRight = "phase 1";
        const bool standardBipolar = std::abs (yHi - 1.18f) < 0.05f && std::abs (yLo + 1.18f) < 0.05f;
        p.yLabelTop = standardBipolar ? "+1" : "+" + juce::String (yHi, 1);
        p.yLabelBottom = standardBipolar ? "-1" : juce::String (yLo, 1);
        p.yMin = yLo;
        p.yMax = yHi;
        addZero();
    };

    // ---- User blocks ------------------------------------------------------------
    if (entry.userBlock >= 0 && entry.item.snippet != nullptr)
    {
        auto cloned = cloneTree (*entry.item.snippet, true);
        fillEmptiesWithSine (cloned);
        auto expr = toText (*cloned);
        setWaveAxes (entry.item.wrapsByDefault() ? "Applied to sine()" : "Waveform preview");
        if (entry.item.wrapsByDefault())
            addWaveCurve ("sine()", dimRef, 1.3f, true, false, false, "in");
        addWaveCurve (expr, col, 2.2f, false, false, true, entry.label);
        return p;
    }

    // ---- Parameters -------------------------------------------------------------
    if (entry.item.kind == InsertItem::Kind::Param)
    {
        const auto& doc = proc.document();
        const int idx = doc.slotIndex (entry.item.name);
        if (idx >= 0)
        {
            const auto& s = doc.state.slots[(size_t) idx];
            p.kind = PlotSpec::Kind::RangeGauge;
            p.rangeMin = s.minValue;
            p.rangeMax = s.maxValue;
            p.rangeValue = proc.parameterValue (idx);
            p.caption = "Current value";
        }
        return p;
    }

    // ---- Numbers ----------------------------------------------------------------
    if (entry.item.kind == InsertItem::Kind::Number)
    {
        const float v = (float) entry.item.value;
        const float top = v > 1.0f ? 2.5f : 1.2f;
        p.kind = PlotSpec::Kind::Curves;
        p.caption = "Constant level = " + entry.label;
        p.xLabelLeft = "0";
        p.xLabelRight = "1";
        p.yLabelTop = v > 1.0f ? "2.5" : "1.2";
        p.yLabelBottom = "0";
        p.yMin = -0.15f;
        p.yMax = top;
        addZero();
        if (v > 1.0f)
            p.refs.push_back ({ true, 1.0f, dimRef, {} });
        Curve cv;
        cv.y.assign ((size_t) kCurveSamples, v);
        cv.colour = col;
        cv.thickness = 2.2f;
        cv.fillUnder = true;
        cv.label = entry.label;
        p.curves.push_back (std::move (cv));
        return p;
    }

    const auto& name = entry.item.name;

    // ---- Variables & Constants --------------------------------------------------
    if (entry.item.kind == InsertItem::Kind::Variable)
    {
        if (name == "phase")
        {
            p.kind = PlotSpec::Kind::Curves;
            p.caption = u8 ("Ramps 0 → 1 across one cycle");
            p.xLabelLeft = "start";
            p.xLabelRight = "end";
            p.yLabelTop = "1";
            p.yLabelBottom = "0";
            p.yMin = -0.12f;
            p.yMax = 1.15f;
            addZero();
            addWaveCurve ("phase", col, 2.2f, false, false, true, "phase");
        }
        else if (name == "frame")
        {
            p.kind = PlotSpec::Kind::Curves;
            p.caption = u8 ("Ramps 0 → 1 across wavetable frames");
            p.xLabelLeft = "frame 0";
            p.xLabelRight = "frame 1";
            p.yLabelTop = "1";
            p.yLabelBottom = "0";
            p.yMin = -0.12f;
            p.yMax = 1.15f;
            addZero();
            for (float m : { 0.25f, 0.5f, 0.75f })
                p.refs.push_back ({ false, m, zeroCol.withAlpha (0.5f), {} });
            addWaveCurve ("frame", col, 2.2f, false, false, true, "frame", true);
        }
        else if (name == "harmonic")
        {
            p.kind = PlotSpec::Kind::Bars;
            p.caption = "Harmonic index: 1, 2, 3, ...";
            p.xLabelLeft = "h1";
            p.xLabelRight = "h16";
            p.yLabelTop = "16";
            p.yLabelBottom = "0";
            for (int i = 1; i <= 16; ++i)
                p.bars.push_back ((float) i / 16.0f);
        }
        else if (name == "drawn")
        {
            p.kind = PlotSpec::Kind::Bars;
            p.caption = "Your hand-drawn harmonic levels";
            p.xLabelLeft = "h1";
            p.xLabelRight = "h16";
            p.yLabelTop = "1";
            p.yLabelBottom = "0";
            p.bars = { 0.95f, 0.45f, 0.75f, 0.20f, 0.62f, 0.12f, 0.42f, 0.08f, 0.30f, 0.15f, 0.22f, 0.05f, 0.18f, 0.0f, 0.10f, 0.04f };
        }
        else if (name == "curve")
        {
            p.kind = PlotSpec::Kind::Curves;
            p.caption = "A curve you draw: here, the start and end but not the middle";
            p.xLabelLeft = "frame 0";
            p.xLabelRight = "frame 1";
            p.yLabelTop = "1";
            p.yLabelBottom = "0";
            p.yMin = -0.12f;
            p.yMax = 1.15f;
            addZero();
            const auto example = curvePreset (CurvePreset::Edges, 0.5, CurveShape::Smooth);
            Curve cv;
            for (int i = 0; i < kCurveSamples; ++i)
                cv.y.push_back ((float) curveValue (example, (double) i / (kCurveSamples - 1)));
            cv.colour = col;
            cv.thickness = 2.2f;
            cv.fillUnder = true;
            cv.label = "curve";
            p.curves.push_back (std::move (cv));
        }
        else if (name == "dry")
        {
            setWaveAxes ("In layer_mix(saw(), fold(dry), 1), dry is the saw");
            addWaveCurve ("saw()", dimRef, 1.3f, true, false, false, "dry");
            addWaveCurve ("layer_mix(saw(), fold(dry), 1)", col, 2.2f, false, false, true, "fold(dry)");
        }
        else if (name == "rand")
        {
            setWaveAxes ("Fixed deterministic noise (-1 to 1)");
            addWaveCurve ("rand", col, 1.5f, false, false, false, "rand");
        }
        else if (name == "note")
        {
            p.kind = PlotSpec::Kind::Curves;
            p.caption = "MIDI note number of the played key (C3 = 48 .. C4 = 60)";
            p.xLabelLeft = "C3";
            p.xLabelRight = "C4";
            p.yLabelTop = "60";
            p.yLabelBottom = "48";
            p.yMin = 47.0f;
            p.yMax = 61.0f;
            const float scaleNotes[] { 48.0f, 50.0f, 52.0f, 53.0f, 55.0f, 57.0f, 59.0f, 60.0f };
            Curve cv;
            cv.y.resize ((size_t) kCurveSamples);
            for (int i = 0; i < kCurveSamples; ++i)
            {
                const int idx = juce::jmin (7, (i * 8) / kCurveSamples);
                cv.y[(size_t) i] = scaleNotes[idx];
            }
            cv.colour = col;
            cv.thickness = 2.2f;
            cv.stepped = true;
            cv.fillUnder = true;
            cv.label = "note";
            p.curves.push_back (std::move (cv));
        }
        else if (name == "velocity")
        {
            p.kind = PlotSpec::Kind::Bars;
            p.caption = "Key strike strength (0 to 1)";
            p.xLabelLeft = "soft";
            p.xLabelRight = "hard";
            p.yLabelTop = "1";
            p.yLabelBottom = "0";
            p.bars = { 0.125f, 0.25f, 0.375f, 0.50f, 0.625f, 0.75f, 0.875f, 1.0f };
        }
        else if (name == "env")
        {
            p.kind = PlotSpec::Kind::Curves;
            p.caption = "Modulation ADSR envelope (0 to 1)";
            p.xLabelLeft = "note on";
            p.xLabelRight = "release";
            p.yLabelTop = "1";
            p.yLabelBottom = "0";
            p.yMin = -0.1f;
            p.yMax = 1.15f;
            addZero();
            Curve cv;
            cv.y.resize ((size_t) kCurveSamples);
            for (int i = 0; i < kCurveSamples; ++i)
            {
                const float t = (float) i / (float) (kCurveSamples - 1);
                if (t < 0.18f)
                    cv.y[(size_t) i] = t / 0.18f;
                else if (t < 0.42f)
                    cv.y[(size_t) i] = 0.58f + 0.42f * std::exp (-6.0f * (t - 0.18f) / 0.24f);
                else if (t < 0.72f)
                    cv.y[(size_t) i] = 0.58f;
                else
                    cv.y[(size_t) i] = 0.58f * std::exp (-5.5f * (t - 0.72f) / 0.28f);
            }
            cv.colour = col;
            cv.thickness = 2.2f;
            cv.fillUnder = true;
            cv.label = "ADSR";
            p.curves.push_back (std::move (cv));
        }
        else if (name == "lfo")
        {
            p.kind = PlotSpec::Kind::Curves;
            p.caption = "Low-frequency oscillator (-1 to 1)";
            p.xLabelLeft = "time";
            p.xLabelRight = "";
            p.yLabelTop = "+1";
            p.yLabelBottom = "-1";
            p.yMin = -1.18f;
            p.yMax = 1.18f;
            addZero();
            addWaveCurve ("sine(phase, 3)", col, 2.2f, false, false, true, "LFO");
        }
        else if (name == "wheel")
        {
            p.kind = PlotSpec::Kind::Curves;
            p.caption = "Mod wheel position (0 to 1)";
            p.xLabelLeft = "down";
            p.xLabelRight = "up";
            p.yLabelTop = "1";
            p.yLabelBottom = "0";
            p.yMin = -0.1f;
            p.yMax = 1.15f;
            addZero();
            addWaveCurve ("phase", col, 2.2f, false, false, true, "wheel");
        }
        else if (name == "pi" || name == "tau")
        {
            setWaveAxes (name == "pi" ? u8 ("pi = half a cycle (180°)") : u8 ("tau = 2π = one full cycle (360°)"));
            p.xLabelLeft = "0";
            p.xLabelRight = u8 ("τ (2π)");
            addWaveCurve ("sin(tau * phase)", col, 2.0f, false, false, true, "sin");
            p.refs.push_back ({ false, name == "pi" ? 0.5f : 0.995f, theme::warning, name == "pi" ? u8 ("π") : u8 ("τ") });
        }
        else if (name == "e")
        {
            p.kind = PlotSpec::Kind::Curves;
            p.caption = u8 ("e^x (at x = 1, y = e ≈ 2.718)");
            p.xLabelLeft = "-1";
            p.xLabelRight = "1.5";
            p.yLabelTop = "4.5";
            p.yLabelBottom = "0";
            p.yMin = -0.2f;
            p.yMax = 4.6f;
            addZero();
            p.refs.push_back ({ false, 2.0f / 2.5f, theme::warning.withAlpha (0.8f), "x=1" });
            addMath ("exp(x)", -1.0, 1.5, col, 2.2f, false, false, true, "e^x");
        }
        return p;
    }

    // ---- Operators --------------------------------------------------------------
    if (entry.item.kind == InsertItem::Kind::Operator)
    {
        if (name == "+")
        {
            setWaveAxes (u8 ("sine() + 0.5 × sine(phase, 2)"), -1.55f, 1.55f);
            addWaveCurve ("sine()", dimRef, 1.3f, true, false, false, "A");
            addWaveCurve ("0.5 * sine(phase, 2)", altCol.withAlpha (0.45f), 1.3f, true, false, false, "B");
            addWaveCurve ("sine() + 0.5 * sine(phase, 2)", col, 2.2f, false, false, true, "A + B");
        }
        else if (name == "-")
        {
            setWaveAxes (u8 ("sine() − 0.5 × saw()"), -1.55f, 1.55f);
            addWaveCurve ("sine()", dimRef, 1.3f, true, false, false, "A");
            addWaveCurve ("sine() - 0.5 * saw()", col, 2.2f, false, false, true, u8 ("A − B"));
        }
        else if (name == "*")
        {
            setWaveAxes (u8 ("sine() × sine(phase, 3)"));
            addWaveCurve ("sine()", dimRef, 1.3f, true, false, false, "A");
            addWaveCurve ("sine() * sine(phase, 3)", col, 2.2f, false, false, true, u8 ("A × B"));
        }
        else if (name == "/")
        {
            setWaveAxes (u8 ("sine() ÷ 2"));
            addWaveCurve ("sine()", dimRef, 1.3f, true, false, false, "A");
            addWaveCurve ("sine() / 2", col, 2.2f, false, false, true, u8 ("A ÷ 2"));
        }
        else if (name == "%")
        {
            p.kind = PlotSpec::Kind::Curves;
            p.caption = u8 ("(phase × 3) % 1  (repeating ramp)");
            p.xLabelLeft = "0";
            p.xLabelRight = "1";
            p.yLabelTop = "1";
            p.yLabelBottom = "0";
            p.yMin = -0.12f;
            p.yMax = 1.15f;
            addZero();
            addWaveCurve ("(phase * 3) % 1", col, 2.1f, false, false, true, "% 1");
        }
        else if (name == "^")
        {
            p.kind = PlotSpec::Kind::Curves;
            p.caption = "phase^0.4 (curved up) vs phase^3 (curved down)";
            p.xLabelLeft = "0";
            p.xLabelRight = "1";
            p.yLabelTop = "1";
            p.yLabelBottom = "0";
            p.yMin = -0.1f;
            p.yMax = 1.15f;
            addZero();
            addWaveCurve ("phase", dimRef, 1.2f, true, false, false, "x^1");
            addWaveCurve ("phase ^ 0.4", altCol, 1.8f, false, false, false, "x^0.4");
            addWaveCurve ("phase ^ 3", col, 2.2f, false, false, false, "x^3");
        }
        else if (name == "neg")
        {
            setWaveAxes (u8 ("−saw()  (flipped upside down)"));
            addWaveCurve ("saw()", dimRef, 1.3f, true, false, false, "x");
            addWaveCurve ("-saw()", col, 2.2f, false, false, true, u8 ("−x"));
        }
        else if (name == "<" || name == ">" || name == "<=" || name == ">=")
        {
            p.kind = PlotSpec::Kind::Curves;
            p.caption = "phase " + toJuce (name) + " 0.5  (1 where true, 0 where false)";
            p.xLabelLeft = "0";
            p.xLabelRight = "1";
            p.yLabelTop = "1";
            p.yLabelBottom = "0";
            p.yMin = -0.15f;
            p.yMax = 1.18f;
            addZero();
            p.refs.push_back ({ true, 0.5f, dimRef, "0.5" });
            addWaveCurve ("phase", dimRef, 1.2f, true, false, false, "phase");
            addWaveCurve ("phase " + name + " 0.5", col, 2.2f, false, true, true, "result");
        }
        else if (name == "==" || name == "!=")
        {
            p.kind = PlotSpec::Kind::Bars;
            p.caption = name == "==" ? "h == 4  (1 only where equal)" : "h != 4  (1 everywhere except 4)";
            p.xLabelLeft = "h1";
            p.xLabelRight = "h8";
            p.yLabelTop = "1";
            p.yLabelBottom = "0";
            for (int h = 1; h <= 8; ++h)
                p.bars.push_back ((name == "==" ? (h == 4) : (h != 4)) ? 1.0f : 0.0f);
            p.barMarker = 3;
        }
        else if (name == "&&" || name == "||" || name == "!")
        {
            p.kind = PlotSpec::Kind::Curves;
            p.xLabelLeft = "0";
            p.xLabelRight = "1";
            p.yLabelTop = "1";
            p.yLabelBottom = "0";
            p.yMin = -0.15f;
            p.yMax = 1.18f;
            addZero();

            if (name == "!")
            {
                p.caption = "not (phase < 0.5)  (inverts 0 and 1)";
                addWaveCurve ("phase < 0.5", dimRef, 1.3f, true, true, false, "in");
                addWaveCurve ("!(phase < 0.5)", col, 2.2f, false, true, true, "not");
            }
            else if (name == "&&")
            {
                p.caption = "True only where BOTH inputs are true";
                addWaveCurve ("phase > 0.25", dimRef, 1.2f, true, true, false, "A");
                addWaveCurve ("phase < 0.75", altCol.withAlpha (0.5f), 1.2f, true, true, false, "B");
                addWaveCurve ("(phase > 0.25) && (phase < 0.75)", col, 2.2f, false, true, true, "A and B");
            }
            else
            {
                p.caption = "True where EITHER input is true";
                addWaveCurve ("phase < 0.3", dimRef, 1.2f, true, true, false, "A");
                addWaveCurve ("phase > 0.7", altCol.withAlpha (0.5f), 1.2f, true, true, false, "B");
                addWaveCurve ("(phase < 0.3) || (phase > 0.7)", col, 2.2f, false, true, true, "A or B");
            }
        }
        return p;
    }

    // ---- Functions & Sound Blocks -----------------------------------------------
    if (entry.item.kind == InsertItem::Kind::Function)
    {
        // Oscillators
        if (name == "sine")
        {
            setWaveAxes ("Pure sine wave  (cycles = 1 vs 2)");
            addWaveCurve ("sine(phase, 2)", altCol.withAlpha (0.45f), 1.3f, true, false, false, "cycles=2");
            addWaveCurve ("sine()", col, 2.2f, false, false, true, "cycles=1");
        }
        else if (name == "saw")
        {
            setWaveAxes ("Sawtooth ramp  (cycles = 1 vs 2)");
            addWaveCurve ("saw(phase, 2)", altCol.withAlpha (0.45f), 1.3f, true, false, false, "cycles=2");
            addWaveCurve ("saw()", col, 2.2f, false, false, true, "cycles=1");
        }
        else if (name == "square")
        {
            setWaveAxes ("Pulse wave  (width = 0.5 vs 0.25)");
            addWaveCurve ("square(phase, 1, 0.25)", altCol.withAlpha (0.55f), 1.4f, true, true, false, "w=0.25");
            addWaveCurve ("square(phase, 1, 0.5)", col, 2.2f, false, true, true, "w=0.5");
        }
        else if (name == "triangle")
        {
            setWaveAxes ("Triangle wave  (cycles = 1 vs 2)");
            addWaveCurve ("triangle(phase, 2)", altCol.withAlpha (0.45f), 1.3f, true, false, false, "cycles=2");
            addWaveCurve ("triangle()", col, 2.2f, false, false, true, "cycles=1");
        }
        else if (name == "steps")
        {
            setWaveAxes ("16 random stepped levels per cycle");
            addWaveCurve ("steps(phase, 16)", col, 2.0f, false, true, true, "count=16");
        }
        // Shapers
        else if (name == "fold")
        {
            setWaveAxes (u8 ("sine()  →  fold(sine(), 0.5)"));
            addWaveCurve ("sine()", dimRef, 1.3f, true, false, false, "in");
            addWaveCurve ("fold(sine(), 0.5)", col, 2.2f, false, false, true, "folded");
        }
        else if (name == "softclip")
        {
            setWaveAxes (u8 ("sine()  →  softclip(sine(), 0.5)"));
            addWaveCurve ("sine()", dimRef, 1.3f, true, false, false, "in");
            addWaveCurve ("softclip(sine(), 0.5)", col, 2.2f, false, false, true, "saturated");
        }
        else if (name == "clip")
        {
            setWaveAxes (u8 ("sine()  →  clip(sine(), 0.5)"));
            addWaveCurve ("sine()", dimRef, 1.3f, true, false, false, "in");
            addWaveCurve ("clip(sine(), 0.5)", col, 2.2f, false, false, true, "clipped");
        }
        else if (name == "bend")
        {
            setWaveAxes ("bend(sine(), 0.15) thin  vs  bend(sine(), 0.85) fat");
            addWaveCurve ("sine()", dimRef, 1.2f, true, false, false, "0.5");
            addWaveCurve ("bend(sine(), 0.15)", altCol, 1.8f, false, false, false, "0.15");
            addWaveCurve ("bend(sine(), 0.85)", col, 2.2f, false, false, false, "0.85");
        }
        else if (name == "crush")
        {
            setWaveAxes (u8 ("sine()  →  crush(sine(), 2)  (quantized levels)"));
            addWaveCurve ("sine()", dimRef, 1.3f, true, false, false, "in");
            addWaveCurve ("crush(sine(), 2)", col, 2.1f, false, true, true, "bits=2");
        }
        else if (name == "rectify")
        {
            setWaveAxes (u8 ("sine()  →  rectify(sine())"));
            addWaveCurve ("sine()", dimRef, 1.3f, true, false, false, "in");
            addWaveCurve ("rectify(sine())", col, 2.2f, false, false, true, "rectified");
        }
        // Combiners
        else if (name == "mix")
        {
            setWaveAxes ("mix(sine(), saw(), 0.5)");
            addWaveCurve ("sine()", dimRef, 1.2f, true, false, false, "A");
            addWaveCurve ("saw()", altCol.withAlpha (0.45f), 1.2f, true, false, false, "B");
            addWaveCurve ("mix(sine(), saw(), 0.5)", col, 2.2f, false, false, true, "50%");
        }
        else if (name == "ring")
        {
            setWaveAxes ("ring(sine(), sine(phase, 3))");
            addWaveCurve ("sine()", dimRef, 1.2f, true, false, false, "A");
            addWaveCurve ("ring(sine(), sine(phase, 3))", col, 2.2f, false, false, true, u8 ("A × B"));
        }
        else if (name == "morph")
        {
            setWaveAxes (u8 ("morph(sine(), saw()) across frames 0 → 1"));
            const float frames[] { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f };
            for (int i = 0; i < 5; ++i)
            {
                const float alpha = 0.22f + 0.195f * (float) i;
                const juce::String lbl = i == 0 ? "f=0" : (i == 4 ? "f=1" : juce::String());
                addWaveCurve ("morph(sine(), saw())", col.withAlpha (alpha), i == 4 ? 2.2f : 1.4f, i == 0, false, false, lbl, false, frames[i]);
            }
        }
        // Motion
        else if (name == "sweep")
        {
            p.kind = PlotSpec::Kind::Curves;
            p.caption = u8 ("sweep(0, 1): from 0 → to 1 across frames");
            p.xLabelLeft = "frame 0";
            p.xLabelRight = "frame 1";
            p.yLabelTop = "1";
            p.yLabelBottom = "0";
            p.yMin = -0.12f;
            p.yMax = 1.15f;
            addZero();
            addWaveCurve ("sweep(0, 1)", col, 2.2f, false, false, true, "sweep", true);
        }
        else if (name == "peak")
        {
            p.kind = PlotSpec::Kind::Curves;
            p.caption = u8 ("peak(0, 1, 0.5, 0.25): rises to 1 in the middle and returns");
            p.xLabelLeft = "frame 0";
            p.xLabelRight = "frame 1";
            p.yLabelTop = "1";
            p.yLabelBottom = "0";
            p.yMin = -0.12f;
            p.yMax = 1.15f;
            addZero();
            addWaveCurve ("peak(0, 1, 0.5, 0.25)", col, 2.2f, false, false, true, "peak", true);
        }
        else if (name == "fade")
        {
            p.kind = PlotSpec::Kind::Curves;
            p.caption = u8 ("fade(0, 1, 0.5, 1): holds 0, then moves to 1 from frame 0.5");
            p.xLabelLeft = "frame 0";
            p.xLabelRight = "frame 1";
            p.yLabelTop = "1";
            p.yLabelBottom = "0";
            p.yMin = -0.12f;
            p.yMax = 1.15f;
            addZero();
            addWaveCurve ("fade(0, 1, 0.5, 1)", col, 2.2f, false, false, true, "fade", true);
        }
        else if (name == "wobble")
        {
            p.kind = PlotSpec::Kind::Curves;
            p.caption = "wobble(0.5, 0.35, 2) across wavetable frames";
            p.xLabelLeft = "frame 0";
            p.xLabelRight = "frame 1";
            p.yLabelTop = "1";
            p.yLabelBottom = "0";
            p.yMin = -0.1f;
            p.yMax = 1.12f;
            addZero();
            p.refs.push_back ({ true, 0.5f, dimRef, "center" });
            addWaveCurve ("wobble(0.5, 0.35, 2)", col, 2.2f, false, false, true, "wobble", true);
        }
        // Phase
        else if (name == "fm")
        {
            setWaveAxes ("sine(fm(phase, sine(), 0.25))");
            addWaveCurve ("sine()", dimRef, 1.3f, true, false, false, "plain");
            addWaveCurve ("sine(fm(phase, sine(), 0.25))", col, 2.2f, false, false, true, "FM");
        }
        else if (name == "sync")
        {
            setWaveAxes ("sine(sync(phase, 2.5))");
            addWaveCurve ("sine()", dimRef, 1.3f, true, false, false, "plain");
            addWaveCurve ("sine(sync(phase, 2.5))", col, 2.2f, false, false, true, "sync");
        }
        else if (name == "quantize")
        {
            setWaveAxes ("sine(quantize(phase, 10))");
            addWaveCurve ("sine()", dimRef, 1.3f, true, false, false, "plain");
            addWaveCurve ("sine(quantize(phase, 10))", col, 2.1f, false, true, true, "stepped");
        }
        else if (name == "warp")
        {
            setWaveAxes ("sine(warp(phase, 0.78))");
            addWaveCurve ("sine()", dimRef, 1.3f, true, false, false, "plain");
            addWaveCurve ("sine(warp(phase, 0.78))", col, 2.2f, false, false, true, "warped");
        }
        // Spectral
        else if (name == "falloff")
        {
            p.kind = PlotSpec::Kind::Bars;
            p.caption = "Harmonic spectrum: falloff(1) = 1 / h";
            p.xLabelLeft = "h1";
            p.xLabelRight = "h24";
            p.yLabelTop = "1";
            p.yLabelBottom = "0";
            p.bars = evalHarmonics ("falloff(1)", 24);
        }
        else if (name == "lowpass")
        {
            p.kind = PlotSpec::Kind::Bars;
            p.caption = "Harmonic response: lowpass(10, 2)";
            p.xLabelLeft = "h1";
            p.xLabelRight = "h24";
            p.yLabelTop = "1";
            p.yLabelBottom = "0";
            p.bars = evalHarmonics ("lowpass(10, 2)", 24);
            p.barMarker = 9;
        }
        else if (name == "highpass")
        {
            p.kind = PlotSpec::Kind::Bars;
            p.caption = "Harmonic response: highpass(8, 2)";
            p.xLabelLeft = "h1";
            p.xLabelRight = "h24";
            p.yLabelTop = "1";
            p.yLabelBottom = "0";
            p.bars = evalHarmonics ("highpass(8, 2)", 24);
            p.barMarker = 7;
        }
        else if (name == "formant")
        {
            p.kind = PlotSpec::Kind::Bars;
            p.caption = "Resonant peak: formant(8, 3)";
            p.xLabelLeft = "h1";
            p.xLabelRight = "h24";
            p.yLabelTop = "1";
            p.yLabelBottom = "0";
            p.bars = evalHarmonics ("formant(8, 3)", 24);
            p.barMarker = 7;
        }
        else if (name == "hollow")
        {
            p.kind = PlotSpec::Kind::Bars;
            p.caption = "Removes even harmonics: hollow(1)";
            p.xLabelLeft = "h1";
            p.xLabelRight = "h16";
            p.yLabelTop = "1";
            p.yLabelBottom = "0";
            p.bars = evalHarmonics ("hollow(1)", 16);
        }
        // Effects: the gain each harmonic gets (the same in both modes; in waveform mode the phases shift too)
        else if (const auto* fx = Library::instance().function (name); fx != nullptr && fx->cycleFx != CycleFx::None)
        {
            const char* expr = "lpf(1, 0.4, 0.5)";
            const char* caption = "Harmonic response: lpf(_, 0.4, 0.5), cutoff at h16";
            int marker = 15;
            switch (fx->cycleFx)
            {
                case CycleFx::Highpass: expr = "hpf(1, 0.4, 0.5)"; caption = "Harmonic response: hpf(_, 0.4, 0.5), cutoff at h16"; break;
                case CycleFx::Bandpass: expr = "bpf(1, 0.4, 0.5)"; caption = "Harmonic response: bpf(_, 0.4, 0.5), centred on h16"; break;
                case CycleFx::Notch:    expr = "notch(1, 0.4, 0.5)"; caption = "Harmonic response: notch(_, 0.4, 0.5), gap at h16"; break;
                case CycleFx::Phaser:   expr = "phaser(1, 0.4, 0.5, 1)"; caption = "Harmonic response: phaser(_, 0.4), notches around h16"; break;
                case CycleFx::Flanger:  expr = "flanger(1, 0.6, 0.3, 1)"; caption = "Harmonic response: flanger(_, 0.6), a comb of notches"; marker = -1; break;
                default: break;
            }

            p.kind = PlotSpec::Kind::Bars;
            p.caption = caption;
            p.xLabelLeft = "h1";
            p.xLabelRight = "h32";
            p.yLabelTop = "1";
            p.yLabelBottom = "0";
            p.bars = evalHarmonics (expr, 32);
            if (marker >= 0)
                p.barMarker = marker;
        }
        // Layers (strength fixed here; in use it is a curve drawn across the wavetable)
        else if (name == "layer_add")
        {
            setWaveAxes ("saw() with the 4th harmonic added (strength 0.5)", -1.6f, 1.6f);
            addWaveCurve ("saw()", dimRef, 1.3f, true, false, false, "base");
            addWaveCurve ("layer_add(saw(), sine(phase, 4), 0.5)", col, 2.2f, false, false, true, "+ layer");
        }
        else if (name == "layer_sub")
        {
            setWaveAxes ("sine() with its own harmonic taken away (strength 0.7)");
            addWaveCurve ("sine()", dimRef, 1.3f, true, false, false, "base");
            addWaveCurve ("layer_sub(sine(), sine(), 0.7)", col, 2.2f, false, false, true, u8 ("− layer"));
        }
        else if (name == "layer_mix")
        {
            setWaveAxes ("saw() blended halfway to fold(dry): dry/wet");
            addWaveCurve ("saw()", dimRef, 1.3f, true, false, false, "dry");
            addWaveCurve ("layer_mix(saw(), fold(dry, 1), 0.5)", col, 2.2f, false, false, true, "50% wet");
        }
        else if (name == "layer_ring")
        {
            setWaveAxes ("saw() multiplied by harmonic 3 (strength 1)");
            addWaveCurve ("saw()", dimRef, 1.3f, true, false, false, "base");
            addWaveCurve ("layer_ring(saw(), sine(phase, 3), 1)", col, 2.2f, false, false, true, u8 ("× layer"));
        }
        else if (name == "layer_fm")
        {
            setWaveAxes ("sine() with its phase pushed by harmonic 2 (depth 0.25)");
            addWaveCurve ("sine()", dimRef, 1.3f, true, false, false, "base");
            addWaveCurve ("layer_fm(sine(), sine(phase, 2), 1, 0.25)", col, 2.2f, false, false, true, "FM");
        }
        // Logic functions
        else if (name == "if")
        {
            setWaveAxes ("if(phase < 0.5, sine(), saw())");
            p.refs.push_back ({ false, 0.5f, dimRef, "0.5" });
            addWaveCurve ("if(phase < 0.5, sine(), saw())", col, 2.2f, false, false, true, "if");
        }
        else if (name == "odd" || name == "even")
        {
            p.kind = PlotSpec::Kind::Bars;
            p.caption = name == "odd" ? "1 on odd integers (1, 3, 5, ...)" : "1 on even integers (2, 4, 6, ...)";
            p.xLabelLeft = "1";
            p.xLabelRight = "12";
            p.yLabelTop = "1";
            p.yLabelBottom = "0";
            p.bars = evalHarmonics (name + "(harmonic)", 12);
        }
        // Math functions
        else if (name == "sin" || name == "cos")
        {
            p.kind = PlotSpec::Kind::Curves;
            p.caption = toJuce (name) + u8 ("(x)  for x in 0..τ");
            p.xLabelLeft = "0";
            p.xLabelRight = u8 ("τ");
            p.yLabelTop = "+1";
            p.yLabelBottom = "-1";
            p.yMin = -1.18f;
            p.yMax = 1.18f;
            addZero();
            addWaveCurve (name + "(tau * phase)", col, 2.2f, false, false, true, toJuce (name));
        }
        else if (name == "tan")
        {
            p.kind = PlotSpec::Kind::Curves;
            p.caption = u8 ("tan(x)  for x in −π..π  (clipped at ±4)");
            p.xLabelLeft = u8 ("-π");
            p.xLabelRight = u8 ("+π");
            p.yLabelTop = "+4";
            p.yLabelBottom = "-4";
            p.yMin = -4.2f;
            p.yMax = 4.2f;
            addZero();
            p.refs.push_back ({ false, 0.5f, zeroCol, {} });
            addMath ("tan(x)", -3.14159, 3.14159, col, 2.0f, false, false, false, "tan");
        }
        else if (name == "asin" || name == "acos")
        {
            p.kind = PlotSpec::Kind::Curves;
            p.caption = toJuce (name) + u8 ("(x)  for x in −1..1");
            p.xLabelLeft = "-1";
            p.xLabelRight = "+1";
            p.yLabelTop = name == "asin" ? u8 ("+π/2") : u8 ("π");
            p.yLabelBottom = name == "asin" ? u8 ("-π/2") : "0";
            p.yMin = name == "asin" ? -1.75f : -0.2f;
            p.yMax = name == "asin" ? 1.75f : 3.35f;
            addZero();
            p.refs.push_back ({ false, 0.5f, zeroCol, {} });
            addMath (name + "(x)", -1.0, 1.0, col, 2.2f, false, false, true, toJuce (name));
        }
        else if (name == "atan" || name == "tanh")
        {
            const float lim = name == "atan" ? 1.5708f : 1.0f;
            p.kind = PlotSpec::Kind::Curves;
            p.caption = toJuce (name) + u8 ("(x)  for x in −4..4");
            p.xLabelLeft = "-4";
            p.xLabelRight = "+4";
            p.yLabelTop = name == "atan" ? u8 ("+π/2") : "+1";
            p.yLabelBottom = name == "atan" ? u8 ("-π/2") : "-1";
            p.yMin = -lim * 1.22f;
            p.yMax = lim * 1.22f;
            addZero();
            p.refs.push_back ({ false, 0.5f, zeroCol, {} });
            p.refs.push_back ({ true, lim, dimRef, {} });
            p.refs.push_back ({ true, -lim, dimRef, {} });
            addMath (name + "(x)", -4.0, 4.0, col, 2.2f, false, false, true, toJuce (name));
        }
        else if (name == "sinh" || name == "cosh")
        {
            p.kind = PlotSpec::Kind::Curves;
            p.caption = toJuce (name) + u8 ("(x)  for x in −2..2");
            p.xLabelLeft = "-2";
            p.xLabelRight = "+2";
            p.yLabelTop = "+4";
            p.yLabelBottom = name == "sinh" ? "-4" : "0";
            p.yMin = name == "sinh" ? -4.0f : -0.2f;
            p.yMax = 4.0f;
            addZero();
            p.refs.push_back ({ false, 0.5f, zeroCol, {} });
            addMath (name + "(x)", -2.0, 2.0, col, 2.2f, false, false, true, toJuce (name));
        }
        else if (name == "abs" || name == "sign")
        {
            setWaveAxes (toJuce (name) + "(sine())");
            addWaveCurve ("sine()", dimRef, 1.3f, true, false, false, "in");
            addWaveCurve (name + "(sine())", col, 2.2f, false, name == "sign", true, toJuce (name));
        }
        else if (name == "floor" || name == "ceil" || name == "round")
        {
            p.kind = PlotSpec::Kind::Curves;
            p.caption = toJuce (name) + u8 ("(x)  for x in −2..2");
            p.xLabelLeft = "-2";
            p.xLabelRight = "+2";
            p.yLabelTop = "+2";
            p.yLabelBottom = "-2";
            p.yMin = -2.35f;
            p.yMax = 2.35f;
            addZero();
            p.refs.push_back ({ false, 0.5f, zeroCol, {} });
            addMath ("x", -2.0, 2.0, dimRef, 1.2f, true, false, false, "x");
            addMath (name + "(x)", -2.0, 2.0, col, 2.2f, false, true, false, toJuce (name));
        }
        else if (name == "frac")
        {
            p.kind = PlotSpec::Kind::Curves;
            p.caption = u8 ("frac(phase × 3)  (decimal part, 0..1)");
            p.xLabelLeft = "0";
            p.xLabelRight = "3";
            p.yLabelTop = "1";
            p.yLabelBottom = "0";
            p.yMin = -0.12f;
            p.yMax = 1.15f;
            addZero();
            addWaveCurve ("frac(phase * 3)", col, 2.2f, false, false, true, "frac");
        }
        else if (name == "sqrt")
        {
            p.kind = PlotSpec::Kind::Curves;
            p.caption = "sqrt(x)  for x in 0..4";
            p.xLabelLeft = "0";
            p.xLabelRight = "4";
            p.yLabelTop = "2";
            p.yLabelBottom = "0";
            p.yMin = -0.15f;
            p.yMax = 2.25f;
            addZero();
            addMath ("sqrt(x)", 0.0, 4.0, col, 2.2f, false, false, true, u8 ("√x"));
        }
        else if (name == "exp")
        {
            p.kind = PlotSpec::Kind::Curves;
            p.caption = u8 ("exp(x)  for x in −2..2");
            p.xLabelLeft = "-2";
            p.xLabelRight = "+2";
            p.yLabelTop = "7.4";
            p.yLabelBottom = "0";
            p.yMin = -0.3f;
            p.yMax = 7.8f;
            addZero();
            p.refs.push_back ({ false, 0.5f, zeroCol, {} });
            addMath ("exp(x)", -2.0, 2.0, col, 2.2f, false, false, true, "exp");
        }
        else if (name == "ln" || name == "log2" || name == "log10")
        {
            const float yHi = name == "log2" ? 2.3f : (name == "ln" ? 1.6f : 0.8f);
            const float yLo = name == "log2" ? -3.5f : (name == "ln" ? -2.6f : -1.4f);
            p.kind = PlotSpec::Kind::Curves;
            p.caption = toJuce (name) + "(x)  for x in 0.1..4";
            p.xLabelLeft = "0.1";
            p.xLabelRight = "4";
            p.yLabelTop = juce::String (yHi, 1);
            p.yLabelBottom = juce::String (yLo, 1);
            p.yMin = yLo;
            p.yMax = yHi;
            addZero();
            addMath (name + "(x)", 0.1, 4.0, col, 2.2f, false, false, false, toJuce (name));
        }
        else if (name == "noise")
        {
            setWaveAxes (u8 ("noise(phase × 12)  (random value per integer)"));
            addWaveCurve ("noise(phase * 12)", col, 2.0f, false, true, true, "noise");
        }
        else if (name == "pow")
        {
            p.kind = PlotSpec::Kind::Curves;
            p.caption = "pow(x, 0.4) vs pow(x, 3)  for x in 0..1";
            p.xLabelLeft = "0";
            p.xLabelRight = "1";
            p.yLabelTop = "1";
            p.yLabelBottom = "0";
            p.yMin = -0.1f;
            p.yMax = 1.15f;
            addZero();
            addWaveCurve ("phase", dimRef, 1.2f, true, false, false, "y=1");
            addWaveCurve ("pow(phase, 0.4)", altCol, 1.8f, false, false, false, "y=0.4");
            addWaveCurve ("pow(phase, 3)", col, 2.2f, false, false, false, "y=3");
        }
        else if (name == "min")
        {
            setWaveAxes ("min(sine(), 0.4)  (caps peaks at 0.4)");
            p.refs.push_back ({ true, 0.4f, theme::warning.withAlpha (0.7f), "0.4" });
            addWaveCurve ("sine()", dimRef, 1.3f, true, false, false, "in");
            addWaveCurve ("min(sine(), 0.4)", col, 2.2f, false, false, true, "min");
        }
        else if (name == "max")
        {
            setWaveAxes (u8 ("max(sine(), −0.4)  (lifts troughs to −0.4)"));
            p.refs.push_back ({ true, -0.4f, theme::warning.withAlpha (0.7f), "-0.4" });
            addWaveCurve ("sine()", dimRef, 1.3f, true, false, false, "in");
            addWaveCurve ("max(sine(), -0.4)", col, 2.2f, false, false, true, "max");
        }
        else if (name == "clamp")
        {
            setWaveAxes (u8 ("clamp(sine() × 1.6, −0.7, 0.7)"), -1.75f, 1.75f);
            p.refs.push_back ({ true, 0.7f, theme::warning.withAlpha (0.65f), "+0.7" });
            p.refs.push_back ({ true, -0.7f, theme::warning.withAlpha (0.65f), "-0.7" });
            addWaveCurve ("sine() * 1.6", dimRef, 1.3f, true, false, false, "in");
            addWaveCurve ("clamp(sine() * 1.6, -0.7, 0.7)", col, 2.2f, false, false, true, "clamped");
        }
        else if (name == "lerp")
        {
            p.kind = PlotSpec::Kind::Curves;
            p.caption = "lerp(a, b, t)  linear blend from a to b";
            p.xLabelLeft = "t = 0";
            p.xLabelRight = "t = 1";
            p.yLabelTop = "b";
            p.yLabelBottom = "a";
            p.yMin = -0.12f;
            p.yMax = 1.15f;
            addZero();
            addWaveCurve ("lerp(0, 1, phase)", col, 2.2f, false, false, true, "lerp");
        }
        else if (name == "smoothstep")
        {
            p.kind = PlotSpec::Kind::Curves;
            p.caption = "smoothstep(0, 1, x)  smooth S-curve";
            p.xLabelLeft = "edge0";
            p.xLabelRight = "edge1";
            p.yLabelTop = "1";
            p.yLabelBottom = "0";
            p.yMin = -0.12f;
            p.yMax = 1.15f;
            addZero();
            addWaveCurve ("phase", dimRef, 1.2f, true, false, false, "linear");
            addWaveCurve ("smoothstep(0, 1, phase)", col, 2.2f, false, false, true, "smooth");
        }
        else if (name == "atan2")
        {
            p.kind = PlotSpec::Kind::Curves;
            p.caption = u8 ("atan2(sin(θ), cos(θ))  angle from −π to +π");
            p.xLabelLeft = "0";
            p.xLabelRight = u8 ("τ");
            p.yLabelTop = u8 ("+π");
            p.yLabelBottom = u8 ("-π");
            p.yMin = -3.45f;
            p.yMax = 3.45f;
            addZero();
            addWaveCurve ("atan2(sin(tau * phase), cos(tau * phase))", col, 2.2f, false, false, false, "atan2");
        }
    }

    return p;
}

//==============================================================================
int PalettePreviewCard::computeHeight (int width) const
{
    const float innerW = (float) (width - kPadX * 2 - 4); // 4px for left accent bar
    float y = (float) kPadY;

    // Header: title + group pill + signature
    y += theme::scaled (22.0f);
    if (content.signature.isNotEmpty())
        y += theme::scaled (18.0f);
    y += 6.0f;

    // Plot (plot height itself stays fixed)
    if (content.plot.kind == PlotSpec::Kind::RangeGauge)
        y += (float) kGaugeHeight + 10.0f;
    else if (content.plot.kind != PlotSpec::Kind::None)
        y += (float) kPlotHeight + 10.0f;

    // Description
    if (content.description.isNotEmpty())
    {
        auto tl = makeWrappedText (content.description, theme::font (12.5f), theme::text, innerW, 2.0f);
        y += tl.getHeight() + 10.0f;
    }

    // Inputs
    if (! content.inputs.empty())
    {
        y += theme::scaled (16.0f); // "INPUTS" micro-header
        for (auto& inp : content.inputs)
        {
            y += theme::scaled (16.0f); // name + default line
            if (inp.description.isNotEmpty())
            {
                auto tl = makeWrappedText (inp.description, theme::font (11.5f), theme::textDim, innerW - 10.0f, 1.5f);
                y += tl.getHeight() + 2.0f;
            }
            y += 4.0f;
        }
        y += 4.0f;
    }

    // Formula box
    if (content.formula.isNotEmpty())
    {
        y += theme::scaled (15.0f); // label
        auto tl = makeWrappedText (content.formula, theme::mono (11.5f), theme::text, innerW - 14.0f, 1.5f);
        y += tl.getHeight() + 12.0f + 8.0f;
    }

    // Usage hint footer
    if (content.usageHint.isNotEmpty())
        y += theme::scaled (22.0f);

    y += (float) kPadY - 2.0f;
    return (int) std::ceil (y);
}

//==============================================================================
void PalettePreviewCard::paint (juce::Graphics& g)
{
    if (! hasContent)
        return;

    const auto bounds = getLocalBounds().toFloat();
    const auto card = bounds.reduced (2.0f);

    // Subtle elevation shadow
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    theme::fillBox (g, card.translated (0.0f, 2.0f).expanded (1.5f), 9.0f);

    // Card background + tinted outline
    g.setColour (theme::panelRaised.brighter (0.05f));
    theme::fillBox (g, card, 8.0f);
    g.setColour (content.colour.withAlpha (0.55f));
    theme::strokeBox (g, card, 8.0f, 1.25f);

    // Left category accent bar
    g.setColour (content.colour.withAlpha (0.9f));
    theme::fillBox (g, card.withWidth (3.5f).reduced (0.0f, 10.0f), 2.0f);

    const float leftX = (float) kPadX + 4.0f;
    const float innerW = (float) getWidth() - leftX - (float) kPadX;
    float y = (float) kPadY;

    // ---- Header row: Title + Group Badge ---------------------------------------
    {
        const float titleH = theme::scaled (22.0f);
        const float badgeH = theme::scaled (19.0f);
        const auto badgeFont = theme::font (10.5f, true);
        juce::GlyphArrangement ga;
        ga.addLineOfText (badgeFont, content.groupName.toUpperCase(), 0.0f, 0.0f);
        const float badgeTextW = std::ceil (ga.getBoundingBox (0, -1, true).getWidth());
        const float badgeW = badgeTextW + (content.hasIcon ? theme::scaled (34.0f) : theme::scaled (18.0f));
        const auto badgeRect = juce::Rectangle<float> (leftX + innerW - badgeW, y + 1.0f, badgeW, badgeH);

        g.setColour (content.colour.withAlpha (0.16f));
        theme::fillBox (g, badgeRect, badgeH * 0.5f);
        g.setColour (content.colour.withAlpha (0.45f));
        theme::strokeBox (g, badgeRect, badgeH * 0.5f, 0.9f);

        auto badgeInner = badgeRect.reduced (6.0f, 0.0f);
        if (content.hasIcon)
        {
            const float ic = theme::scaled (11.0f);
            drawPaletteIcon (g, content.icon, badgeInner.removeFromLeft (ic).withSizeKeepingCentre (ic, ic), content.colour);
            badgeInner.removeFromLeft (4.0f);
        }
        g.setColour (content.colour.brighter (0.35f));
        g.setFont (badgeFont);
        g.drawText (content.groupName.toUpperCase(), badgeInner, juce::Justification::centredLeft, false);

        // Title
        g.setColour (content.colour.brighter (0.45f));
        g.setFont (theme::font (16.5f, true));
        g.drawText (content.title, juce::Rectangle<float> (leftX, y - 1.0f, innerW - badgeW - 8.0f, titleH),
                    juce::Justification::centredLeft, true);
        y += titleH;
    }

    // ---- Signature / Subtitle --------------------------------------------------
    if (content.signature.isNotEmpty())
    {
        const float sigH = theme::scaled (18.0f);
        g.setColour (theme::text.withAlpha (0.78f));
        g.setFont (theme::mono (12.0f));
        g.drawText (content.signature, juce::Rectangle<float> (leftX, y, innerW, sigH - 1.0f),
                    juce::Justification::centredLeft, true);
        y += sigH;
    }

    y += 6.0f;

    // ---- Example Plot ----------------------------------------------------------
    if (content.plot.kind == PlotSpec::Kind::RangeGauge)
    {
        drawPlot (g, { leftX, y, innerW, (float) kGaugeHeight });
        y += (float) kGaugeHeight + 10.0f;
    }
    else if (content.plot.kind != PlotSpec::Kind::None)
    {
        drawPlot (g, { leftX, y, innerW, (float) kPlotHeight });
        y += (float) kPlotHeight + 10.0f;
    }

    // ---- Description -----------------------------------------------------------
    if (content.description.isNotEmpty())
    {
        auto tl = makeWrappedText (content.description, theme::font (12.5f), theme::text.withAlpha (0.92f), innerW, 2.0f);
        tl.draw (g, { leftX, y, innerW, tl.getHeight() + 2.0f });
        y += tl.getHeight() + 10.0f;
    }

    // ---- Inputs ----------------------------------------------------------------
    if (! content.inputs.empty())
    {
        const float lineH = theme::scaled (16.0f);
        g.setColour (theme::textDim);
        g.setFont (theme::font (10.5f, true));
        g.drawText ("INPUTS", juce::Rectangle<float> (leftX, y, innerW, lineH - 2.0f), juce::Justification::centredLeft, false);
        y += lineH;

        for (auto& inp : content.inputs)
        {
            const auto nameFont = theme::mono (12.0f);
            juce::GlyphArrangement ga;
            ga.addLineOfText (nameFont, inp.name, 0.0f, 0.0f);
            const float nameW = ga.getBoundingBox (0, -1, true).getWidth() + 6.0f;

            g.setColour (content.colour.brighter (0.4f));
            g.setFont (nameFont);
            g.drawText (inp.name, juce::Rectangle<float> (leftX, y, nameW + 4.0f, lineH - 1.0f), juce::Justification::centredLeft, false);

            g.setColour (theme::textFaint.brighter (0.2f));
            g.setFont (theme::mono (11.0f));
            g.drawText ("= " + inp.defaultExpr, juce::Rectangle<float> (leftX + nameW + 4.0f, y + 0.5f, innerW - nameW - 4.0f, lineH - 1.0f),
                        juce::Justification::centredLeft, true);
            y += lineH;

            if (inp.description.isNotEmpty())
            {
                auto tl = makeWrappedText (inp.description, theme::font (11.5f), theme::textDim, innerW - 10.0f, 1.5f);
                tl.draw (g, { leftX + 10.0f, y, innerW - 10.0f, tl.getHeight() + 2.0f });
                y += tl.getHeight() + 2.0f;
            }
            y += 4.0f;
        }
        y += 4.0f;
    }

    // ---- Formula box ("Inside the box") ----------------------------------------
    if (content.formula.isNotEmpty())
    {
        const float lblH = theme::scaled (15.0f);
        g.setColour (theme::textDim);
        g.setFont (theme::font (10.5f, true));
        g.drawText (content.formulaLabel, juce::Rectangle<float> (leftX, y, innerW, lblH - 1.0f), juce::Justification::centredLeft, false);
        y += lblH;

        auto tl = makeWrappedText (content.formula, theme::mono (11.5f), content.colour.brighter (0.35f), innerW - 14.0f, 1.5f);
        const float boxH = tl.getHeight() + 12.0f;
        const auto box = juce::Rectangle<float> (leftX, y, innerW, boxH);
        g.setColour (theme::background);
        theme::fillBox (g, box, 5.0f);
        g.setColour (theme::outline);
        theme::strokeBox (g, box, 5.0f, 0.9f);
        tl.draw (g, box.reduced (7.0f, 6.0f));
        y += boxH + 8.0f;
    }

    // ---- Footer usage hint -----------------------------------------------------
    if (content.usageHint.isNotEmpty())
    {
        g.setColour (theme::outline.withAlpha (0.8f));
        g.drawHorizontalLine ((int) y, leftX, leftX + innerW);
        y += 5.0f;

        g.setColour (theme::textFaint.brighter (0.18f));
        g.setFont (theme::font (10.5f));
        g.drawText (content.usageHint, juce::Rectangle<float> (leftX, y, innerW, theme::scaled (15.0f)),
                    juce::Justification::centredLeft, true);
    }
}

//==============================================================================
void PalettePreviewCard::drawPlot (juce::Graphics& g, juce::Rectangle<float> area) const
{
    g.setColour (theme::background);
    theme::fillBox (g, area, 6.0f);
    g.setColour (theme::outline);
    theme::strokeBox (g, area, 6.0f, 1.0f);

    if (content.plot.kind == PlotSpec::Kind::RangeGauge)
    {
        drawRangeGauge (g, area.reduced (10.0f, 6.0f));
        return;
    }

    // Caption bar at top of plot (draw compact legend on the right first so caption never overlaps it)
    auto inner = area.reduced (8.0f, 5.0f);
    auto topBar = inner.removeFromTop (theme::scaled (14.0f));
    float captionRight = topBar.getRight();

    if (content.plot.kind == PlotSpec::Kind::Curves)
    {
        float rx = topBar.getRight();
        const auto legFont = theme::font (9.5f);
        for (int i = (int) content.plot.curves.size() - 1; i >= 0; --i)
        {
            const auto& cv = content.plot.curves[(size_t) i];
            if (cv.label.isEmpty())
                continue;

            juce::GlyphArrangement ga;
            ga.addLineOfText (legFont, cv.label, 0.0f, 0.0f);
            const float tw = ga.getBoundingBox (0, -1, true).getWidth();
            const float itemW = tw + 14.0f;
            if (rx - itemW < topBar.getX() + 150.0f)
                break;

            rx -= itemW;
            const float ly = topBar.getCentreY();
            g.setColour (cv.colour);
            if (cv.dashed)
            {
                const float dash[] { 3.0f, 2.0f };
                g.drawDashedLine ({ rx, ly, rx + 9.0f, ly }, dash, 2, 1.4f);
            }
            else
            {
                g.drawLine (rx, ly, rx + 9.0f, ly, 2.0f);
            }
            g.setColour (theme::textDim);
            g.setFont (legFont);
            g.drawText (cv.label, juce::Rectangle<float> (rx + 11.0f, topBar.getY(), tw + 3.0f, topBar.getHeight()),
                        juce::Justification::centredLeft, false);
            rx -= 6.0f;
            captionRight = rx;
        }
    }

    g.setColour (theme::textDim);
    g.setFont (theme::font (10.5f));
    g.drawText (content.plot.caption, topBar.withRight (juce::jmax (topBar.getX() + 40.0f, captionRight)),
                juce::Justification::centredLeft, true);

    inner.removeFromTop (3.0f);

    // Bottom axis labels
    auto bottomBar = inner.removeFromBottom (theme::scaled (12.0f));
    g.setColour (theme::textFaint);
    g.setFont (theme::font (9.5f));
    if (content.plot.xLabelLeft.isNotEmpty())
        g.drawText (content.plot.xLabelLeft, bottomBar, juce::Justification::centredLeft, false);
    if (content.plot.xLabelRight.isNotEmpty())
        g.drawText (content.plot.xLabelRight, bottomBar, juce::Justification::centredRight, false);

    // Left y-axis labels
    const bool hasYLabels = content.plot.yLabelTop.isNotEmpty() || content.plot.yLabelBottom.isNotEmpty();
    if (hasYLabels)
    {
        auto yCol = inner.removeFromLeft (theme::scaled (28.0f));
        const float yLblH = theme::scaled (11.0f);
        g.setColour (theme::textFaint);
        g.setFont (theme::font (9.0f));
        if (content.plot.yLabelTop.isNotEmpty())
            g.drawText (content.plot.yLabelTop, yCol.withHeight (yLblH), juce::Justification::topRight, false);
        if (content.plot.yLabelBottom.isNotEmpty())
            g.drawText (content.plot.yLabelBottom, yCol.withTop (yCol.getBottom() - yLblH), juce::Justification::bottomRight, false);
        inner.removeFromLeft (4.0f);
    }

    if (content.plot.kind == PlotSpec::Kind::Curves)
        drawCurvesPlot (g, inner);
    else if (content.plot.kind == PlotSpec::Kind::Bars)
        drawBarsPlot (g, inner);
}

void PalettePreviewCard::drawCurvesPlot (juce::Graphics& g, juce::Rectangle<float> plotArea) const
{
    const auto& pl = content.plot;
    const float span = juce::jmax (1e-4f, pl.yMax - pl.yMin);
    auto toY = [&] (float v)
    {
        const float norm = (v - pl.yMin) / span;
        return plotArea.getBottom() - norm * plotArea.getHeight();
    };

    // Subtle grid box
    g.setColour (theme::outline.withAlpha (0.35f));
    g.drawRect (plotArea, 0.75f);

    // Reference lines
    for (auto& ref : pl.refs)
    {
        g.setColour (ref.colour);
        const float dash[] { 3.0f, 3.0f };
        if (ref.horizontal)
        {
            const float ry = toY (ref.value);
            if (ry >= plotArea.getY() - 1.0f && ry <= plotArea.getBottom() + 1.0f)
            {
                if (ref.value == 0.0f && ref.label.isEmpty())
                    g.drawHorizontalLine ((int) std::round (ry), plotArea.getX(), plotArea.getRight());
                else
                    g.drawDashedLine ({ plotArea.getX(), ry, plotArea.getRight(), ry }, dash, 2, 1.0f);
            }
        }
        else
        {
            const float rx = plotArea.getX() + ref.value * plotArea.getWidth();
            g.drawDashedLine ({ rx, plotArea.getY(), rx, plotArea.getBottom() }, dash, 2, 1.0f);
            if (ref.label.isNotEmpty())
            {
                g.setFont (theme::font (9.5f, true));
                const float lx = juce::jlimit (plotArea.getX(), plotArea.getRight() - 22.0f, rx - 11.0f);
                g.drawText (ref.label, juce::Rectangle<float> (lx, plotArea.getY() + 1.0f, 22.0f, 11.0f),
                            juce::Justification::centred, false);
            }
        }
    }

    // Clip curves to plotArea
    juce::Graphics::ScopedSaveState clipState (g);
    g.reduceClipRegion (plotArea.toNearestInt().expanded (1));

    const float zeroY = juce::jlimit (plotArea.getY(), plotArea.getBottom(), toY (0.0f));

    for (auto& cv : pl.curves)
    {
        const int n = (int) cv.y.size();
        if (n < 2)
            continue;

        juce::Path strokePath;
        bool inSeg = false;
        float prevYVal = 0.0f;

        for (int i = 0; i < n; ++i)
        {
            const float v = cv.y[(size_t) i];
            if (! std::isfinite (v) || v < pl.yMin - span * 4.0f || v > pl.yMax + span * 4.0f)
            {
                inSeg = false;
                continue;
            }

            // Break across steep vertical asymptotes (e.g. tan) or sawtooth wrap-arounds for non-stepped curves
            if (inSeg && ! cv.stepped && std::abs (v - prevYVal) > span * 0.95f)
                inSeg = false;

            const float px = plotArea.getX() + plotArea.getWidth() * (float) i / (float) (n - 1);
            const float py = toY (v);

            if (! inSeg)
            {
                strokePath.startNewSubPath (px, py);
                inSeg = true;
            }
            else
            {
                if (cv.stepped)
                {
                    const float prevPy = toY (prevYVal);
                    strokePath.lineTo (px, prevPy);
                }
                strokePath.lineTo (px, py);
            }

            prevYVal = v;
        }

        if (cv.fillUnder && ! strokePath.isEmpty())
        {
            juce::Path fillPath (strokePath);
            fillPath.lineTo (plotArea.getRight(), zeroY);
            fillPath.lineTo (plotArea.getX(), zeroY);
            fillPath.closeSubPath();
            g.setColour (cv.colour.withAlpha (0.14f));
            g.fillPath (fillPath);
        }

        g.setColour (cv.colour);
        if (cv.dashed)
        {
            juce::Path dashed;
            const float dashes[] { 4.0f, 3.0f };
            juce::PathStrokeType (cv.thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)
                .createDashedStroke (dashed, strokePath, dashes, 2);
            g.fillPath (dashed);
        }
        else
        {
            g.strokePath (strokePath, juce::PathStrokeType (cv.thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }
}

void PalettePreviewCard::drawBarsPlot (juce::Graphics& g, juce::Rectangle<float> plotArea) const
{
    const auto& pl = content.plot;
    const int n = (int) pl.bars.size();
    if (n <= 0)
        return;

    g.setColour (theme::outline.withAlpha (0.35f));
    g.drawRect (plotArea, 0.75f);

    float maxVal = 1.0f;
    for (float v : pl.bars)
        maxVal = juce::jmax (maxVal, v);

    const float slotW = plotArea.getWidth() / (float) n;
    const float barW = juce::jmax (2.0f, slotW * 0.68f);

    for (int i = 0; i < n; ++i)
    {
        const float v = juce::jlimit (0.0f, maxVal, pl.bars[(size_t) i]);
        const float bh = (v / maxVal) * (plotArea.getHeight() - 4.0f);
        const float bx = plotArea.getX() + ((float) i + 0.5f) * slotW - barW * 0.5f;
        const bool isMarker = i == pl.barMarker;

        if (bh > 0.5f)
        {
            const auto barRect = juce::Rectangle<float> (bx, plotArea.getBottom() - bh, barW, bh);
            g.setColour (isMarker ? content.colour.brighter (0.4f) : content.colour.withAlpha (0.82f));
            theme::fillBox (g, barRect, juce::jmin (2.0f, barW * 0.35f));
        }
        else
        {
            // Tiny baseline tick for zeroed harmonics
            g.setColour (theme::outline.brighter (0.1f));
            g.fillRect (bx, plotArea.getBottom() - 1.5f, barW, 1.5f);
        }

        if (isMarker)
        {
            const float cx = bx + barW * 0.5f;
            const float dash[] { 2.5f, 2.5f };
            g.setColour (theme::warning.withAlpha (0.75f));
            g.drawDashedLine ({ cx, plotArea.getY(), cx, plotArea.getBottom() }, dash, 2, 1.0f);
        }
    }
}

void PalettePreviewCard::drawRangeGauge (juce::Graphics& g, juce::Rectangle<float> area) const
{
    const auto& pl = content.plot;
    const double span = std::abs (pl.rangeMax - pl.rangeMin) > 1e-9 ? (pl.rangeMax - pl.rangeMin) : 1.0;
    const float norm = (float) juce::jlimit (0.0, 1.0, (pl.rangeValue - pl.rangeMin) / span);

    auto top = area.removeFromTop (15.0f);
    g.setColour (theme::textDim);
    g.setFont (theme::font (10.5f));
    g.drawText (pl.caption, top, juce::Justification::centredLeft, false);
    g.setColour (content.colour.brighter (0.4f));
    g.setFont (theme::mono (11.5f));
    g.drawText (toJuce (formatNumber (pl.rangeValue)), top, juce::Justification::centredRight, false);

    auto track = area.removeFromTop (14.0f).withSizeKeepingCentre (area.getWidth(), 5.0f);
    g.setColour (theme::outline);
    theme::fillBox (g, track, 2.5f);

    auto filled = track.withWidth (track.getWidth() * norm);
    g.setColour (content.colour);
    theme::fillBox (g, filled, 2.5f);

    const float thumbX = track.getX() + track.getWidth() * norm;
    g.setColour (content.colour.brighter (0.6f));
    g.fillEllipse (thumbX - 4.5f, track.getCentreY() - 4.5f, 9.0f, 9.0f);

    g.setColour (theme::textFaint);
    g.setFont (theme::mono (10.0f));
    g.drawText (toJuce (formatNumber (pl.rangeMin)), area, juce::Justification::bottomLeft, false);
    g.drawText (toJuce (formatNumber (pl.rangeMax)), area, juce::Justification::bottomRight, false);
}

} // namespace fd2
