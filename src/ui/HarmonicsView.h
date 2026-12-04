#pragma once

#include "plugin/PluginProcessor.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace fd2
{

/**
    The harmonic editor strips above the wave view (as in Serum's FFT area). There are two:

    - Levels: the level of each harmonic.
    - Phases: the phase of each harmonic (0 to 360 degrees). This strip can be folded away
      (click its title) and resized with the splitter under it.

    Each has two looks:

    - Derived (green): what the selected node's formula produces at the current frame,
      following the frame slider and the playing note's frame modulation.
    - Drawn (orange): when a 'drawn' node (or a layer that plays one) is selected, that node's own drawing, which you edit by
      dragging. Every drawn node has its own levels and phases, shared by every frame.

    Clicking while no drawn node is selected offers Copy Harmonics (a new drawn node holding the shown
    harmonics, at the same heights) or Draw New (an empty one); either is added ('+ drawn') and selected.

    Both strips share a grid (the multiplier under the title, or Ctrl + wheel): 8x shows every 8th harmonic,
    1/4x a bar every quarter harmonic, so in-between harmonics such as 1.25 can be drawn. The wheel scrolls
    through the harmonics, and zooming keeps the harmonic last drawn or clicked where it is. A drawn harmonic
    between the grid's bars shows as a thin pin at its exact place; the formula's harmonics show only on the grid.
    Right-click for Serum's harmonic editor commands (clear, generate saw, randomize, shift octave, ...),
    Enter Harmonics... (type the numbers, e.g. "1-6 9", to sound at full level) and drawing options
    (even/odd harmonics only, snap to quarters, scale by harmonic).
*/
class HarmonicsView : public juce::Component,
                      public juce::SettableTooltipClient,
                      private FD2Processor::Listener,
                      private juce::Timer
{
public:
    HarmonicsView (FD2Processor&, HarmonicChannel channel = HarmonicChannel::Levels);
    ~HarmonicsView() override;

    /** The phase strip folds away to a title bar this tall. */
    static constexpr int kCollapsedHeight = 22;
    static int collapsedHeight();

    bool isPhaseView() const noexcept { return channel == HarmonicChannel::Phases; }
    bool isCollapsed() const noexcept { return isPhaseView() && proc.uiPhaseCollapsed.load(); }
    void setCollapsed (bool shouldCollapse);
    /** Called after the phase strip is folded or unfolded, so the editor can lay itself out again. */
    std::function<void()> onCollapsedChanged;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    /** The grid multipliers on offer, as steps in 1/kHarmonicTicks of a harmonic: 8x down to 1/32x. */
    static constexpr int kGridSteps[] = { 256, 128, 64, 32, 16, 8, 4, 2, 1 };
    /** A grid position as text: "3", "1.25". */
    static juce::String positionText (int tick);
    /** A grid step as its multiplier: "8x", "1x", "1/4x". */
    static juce::String stepText (int step);

    /** Harmonic numbers typed by the user: "4", "2 5 7", "1-6" (each 1 to kDrawnHarmonics, no repeats). */
    static std::vector<int> parseHarmonicList (const juce::String& text);
    /** Drawn levels as the harmonics that sound, in that form: "1-6 9" (in-between harmonics are left out). */
    static juce::String harmonicListText (const std::vector<float>& levels);

private:
    void renderUpdated() override { repaint(); }
    void documentChanged() override { repaint(); }
    void timerCallback() override;
    float displayPosition() const;
    void paintCollapsed (juce::Graphics&);
    void paintTitle (juce::Graphics&, juce::Rectangle<int>& labels);
    void paintGridControl (juce::Graphics&, juce::Rectangle<int>& labels);
    void paintAxis (juce::Graphics&);
    /** Drawn harmonics off the grid: a thin pin at each one's exact place. */
    void paintBetween (juce::Graphics&, const Node& drawnNode);
    void paintGrid (juce::Graphics&);
    void paintDerived (juce::Graphics&, float position);
    void paintDrawn (juce::Graphics&, const Node& drawnNode);
    void showMenu (int bar);
    void showNewMenu();
    /** "Enter Harmonics...": type the harmonic numbers to sound (full level; every other harmonic off). */
    void promptForHarmonics();
    /** The harmonic under the mouse: its column lit, and its number and value in a tag under it. */
    void paintHover (juce::Graphics&);
    void setHoverBar (int bar);

    void drawAt (juce::Point<int> p);
    bool canDrawAt (int tick) const noexcept;
    float storedValue (int tick, float shown) const noexcept;
    float shownValue (int tick, float stored) const noexcept;
    int barAt (int x) const;

    // The grid, shared with the other strip through the processor.
    int gridStep() const noexcept;
    int gridStart() const noexcept;
    int tickAt (int bar) const noexcept { return gridStart() + bar * gridStep(); }
    float xForTick (int tick) const noexcept;
    /** How many whole harmonics the "whole spectrum" operations fill: up to the last one in view. */
    int harmonicsInView() const noexcept;
    void setGrid (int step, int start);
    void setGridStep (int step);
    void scrollBars (int bars);
    void setAnchor (int bar);
    void showGridMenu();
    float valueAt (int y) const;

    FD2Processor& proc;
    const HarmonicChannel channel;
    juce::Rectangle<int> barsArea, labelArea, titleArea;
    juce::Rectangle<int> gridMinus, gridChip, gridPlus;  // the grid control under the title (empty when it doesn't fit)
    int shownFrame = -1, shownStep = -1, shownStart = -1;
    float wheelZoom = 0.0f, wheelScroll = 0.0f;           // wheel movement not yet turned into a step
    static constexpr int kBars = 64;                      // bars across the strip
    bool drawing = false;
    int lastBar = -1;
    float lastValue = 0.0f;
    int hoverBar = -1;               // the harmonic under the mouse (0-based), or -1
    juce::String hoverValue;         // its value, as the last paint showed it ("-12 dB", "90 deg")

    // Drawing options from the right-click menu (as in Serum).
    bool evenOnly = false, oddOnly = false, snapQuarters = false, scaleByHarmonic = false;
};

} // namespace fd2
