#pragma once

#include "ui/Palette.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <optional>
#include <vector>

namespace fd2
{

/**
    Rich floating preview card shown when hovering over a block in the palette.
    Displays formatted metadata (title, category badge, signature, description, inputs,
    internal formula, usage hint) alongside a live-computed example plot illustrating
    the block's behavior.
*/
class PalettePreviewCard : public juce::Component,
                           private juce::Timer
{
public:
    explicit PalettePreviewCard (FD2Processor& proc);

    /** Schedules (or immediately shows) the preview card for `entry`, positioned next to `anchorInParent`. */
    void showFor (const PaletteEntry& entry, juce::Rectangle<int> anchorInParent, int paletteRightX, bool immediate = false);

    /** Hides the card and cancels any pending hover timer. */
    void clear();

    void paint (juce::Graphics& g) override;

private:
    struct Curve
    {
        std::vector<float> y;
        juce::Colour colour;
        float thickness = 2.0f;
        bool dashed = false;
        bool stepped = false;
        bool fillUnder = false;
        juce::String label;
    };

    struct RefLine
    {
        bool horizontal = true;
        float value = 0.0f; // y value if horizontal, normalized x (0..1) if vertical
        juce::Colour colour;
        juce::String label;
    };

    struct PlotSpec
    {
        enum class Kind { None, Curves, Bars, RangeGauge };

        Kind kind = Kind::None;
        juce::String caption;
        juce::String xLabelLeft, xLabelRight;
        juce::String yLabelTop, yLabelBottom;
        float yMin = -1.15f, yMax = 1.15f;

        std::vector<Curve> curves;
        std::vector<RefLine> refs;

        std::vector<float> bars;
        int barMarker = -1; // 0-based index of highlighted/cutoff harmonic

        double rangeMin = 0.0, rangeMax = 1.0, rangeValue = 0.5;
    };

    struct InputRow
    {
        juce::String name;
        juce::String defaultExpr;
        juce::String description;
    };

    struct CardContent
    {
        juce::String key;
        juce::String title;
        juce::String signature;
        juce::String groupName;
        juce::Colour colour;
        PaletteGroup::Icon icon = PaletteGroup::Icon::Sine;
        bool hasIcon = false;

        juce::String description;
        std::vector<InputRow> inputs;
        juce::String formulaLabel;
        juce::String formula;
        juce::String usageHint;
        PlotSpec plot;
    };

    void timerCallback() override;
    void applyPending();
    CardContent buildContent (const PaletteEntry& entry) const;
    PlotSpec buildPlot (const PaletteEntry& entry) const;
    int computeHeight (int width) const;
    void positionCard (int width, int height);

    void drawPlot (juce::Graphics& g, juce::Rectangle<float> area) const;
    void drawCurvesPlot (juce::Graphics& g, juce::Rectangle<float> plotArea) const;
    void drawBarsPlot (juce::Graphics& g, juce::Rectangle<float> plotArea) const;
    void drawRangeGauge (juce::Graphics& g, juce::Rectangle<float> plotArea) const;

    FD2Processor& proc;
    std::optional<PaletteEntry> pendingEntry;
    juce::Rectangle<int> pendingAnchor;
    int pendingPaletteRight = 0;

    CardContent content;
    bool hasContent = false;
};

} // namespace fd2
